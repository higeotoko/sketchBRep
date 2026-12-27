// Lane roofmat1 (docs/lanes/roofmat1.md): the 野地板・鼻隠し・けらばの腕木 of a frame, given roof by roof: their 材料・厚さ・仕上げ・留め方
// (ConstructionRoofParts.h). Kept in the frame's inputs (roof_parts, roof_parts.by_roof), so a frame made again keeps them; written on
// the parts, which every sheet, the take-off and the IFC read. Nothing is put in that the person did not give.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>

#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionRoofParts.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofBoards.h"  // lane panelfix2
#include "sbr/doc/Schedules.h"

namespace sbr::construction {
namespace {
using nlohmann::json;

struct PartKind {
  const char* key;
  const char* role;
  const char* name;
  std::vector<const char*> shape;                         // keys that change its shape
  std::vector<std::pair<const char*, const char*>> words;  // key -> the part's attribute
  std::vector<const char*> needed;                        // to be made at all
};
const std::vector<PartKind>& partKinds() {
  static const std::vector<PartKind> kinds = {
      {"sheathing", "roof_sheathing", "野地板", {"thickness"}, {{"material", "part_material"}, {"finish", "part_finish"}, {"fixing", "part_fixing"}}, {}},
      {"fascia", "fascia", "鼻隠し", {"thickness", "depth"}, {{"material", "part_material"}, {"finish", "part_finish"}, {"fixing", "part_fixing"}}, {"thickness", "depth"}},
      {"verge_arms", "verge_arm", "けらばの腕木", {"section", "spacing", "back"}, {{"hardware", "arm_hardware"}}, {"section", "spacing"}}};
  return kinds;
}
const char* keyWord(const std::string& key) {
  static const std::map<std::string, const char*> words = {{"thickness", "厚さ"}, {"depth", "せい"}, {"material", "材料"}, {"finish", "仕上げ"}, {"fixing", "留め方"},
                                                           {"section", "断面"}, {"spacing", "間隔"}, {"back", "引き込み"}, {"hardware", "留め方"}};
  const auto it = words.find(key);
  return it == words.end() ? "" : it->second;
}
std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
// A part's values without the empty ones; null: not made.
json tidy(const json& part) {
  if (!part.is_object()) return nullptr;
  json out = json::object();
  for (const auto& [key, value] : part.items())
    if (!value.is_null() && !(value.is_string() && value.get<std::string>().empty())) out[key] = value;
  return out;
}
bool sameValue(const json& a, const json& b) {
  if (a.is_number() && b.is_number()) return std::abs(a.get<double>() - b.get<double>()) < 1e-6;
  return a == b;
}
bool samePart(const json& a, const json& b) {
  if (a.is_null() || b.is_null()) return a.is_null() && b.is_null();
  if (a.size() != b.size()) return false;
  for (const auto& [key, value] : a.items())
    if (!b.contains(key) || !sameValue(value, b.at(key))) return false;
  return true;
}

struct FrameRoofs {
  std::string group;                // its id (a pointer would not outlive an edit)
  json manifest;
  json given;                       // inputs.roof_parts ({} when none)
  std::vector<std::string> roofs;   // those it is made to, in the model
  json values(const std::string& roof, const PartKind& kind) const {
    if (given.contains("by_roof") && given.at("by_roof").is_object() && given.at("by_roof").contains(roof) && given.at("by_roof").at(roof).contains(kind.key))
      return tidy(given.at("by_roof").at(roof).at(kind.key));
    return given.contains(kind.key) ? tidy(given.at(kind.key)) : json(nullptr);
  }
  bool own(const std::string& roof, const PartKind& kind) const {
    return given.contains("by_roof") && given.at("by_roof").is_object() && given.at("by_roof").contains(roof) && given.at("by_roof").at(roof).contains(kind.key);
  }
};
std::vector<FrameRoofs> framesOverRoofs(const doc::Document& document) {
  std::vector<FrameRoofs> out;
  for (const doc::Object& o : document.objects()) {
    const auto* group = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (!group || group->constructionFrame.empty()) continue;
    FrameRoofs f;
    f.group = o.id;
    f.manifest = json::parse(group->constructionFrame, nullptr, false);
    if (!f.manifest.is_object()) continue;
    const json inputs = f.manifest.value("inputs", json::object());
    f.given = inputs.contains("roof_parts") && inputs.at("roof_parts").is_object() ? inputs.at("roof_parts") : json::object();
    std::set<std::string> ids;
    if (f.manifest.contains("roofs_followed") && f.manifest.at("roofs_followed").is_object())
      for (const auto& r : f.manifest.at("roofs_followed").value("roofs", json::array())) ids.insert(r.value("id", std::string()));
    else if (f.manifest.contains("keys") && f.manifest.at("keys").is_object())  // a frame of before that was kept: from its parts
      for (const auto& [id, key] : f.manifest.at("keys").items())
        if (key.is_string()) ids.insert(roofOfFramePart(key.get<std::string>()));
    for (const doc::Object& roof : document.objects())  // in the model's order
      if (ids.count(roof.id)) f.roofs.push_back(roof.id);
    out.push_back(std::move(f));
  }
  return out;
}
bool isRoof(const doc::Object& o) { return attribute(o, "kind") == "roof"; }
std::string nameOf(const doc::Document& document, const std::string& id) {
  const auto* o = document.find(id);
  return o ? doc::shownName(o->name) : id;
}

// The merge patch that makes `from` into `to` (generate_frame merges its inputs into the kept ones).
json patchTo(const json& from, const json& to) {
  if (!from.is_object() || !to.is_object()) return to;
  json out = json::object();
  for (const auto& [key, value] : from.items())
    if (!to.contains(key)) out[key] = nullptr;
  for (const auto& [key, value] : to.items())
    if (!from.contains(key)) out[key] = value;
    else if (from.at(key) != value) out[key] = patchTo(from.at(key), value);
  return out;
}

// The parts of `frame` written with their words, and its record: one step, no shape changed.
void writeWords(doc::Modeler& modeler, const FrameRoofs& frame, const json& roofParts) {
  const doc::Document& document = modeler.document();
  const doc::Object before = *document.find(frame.group);
  const RoofPartsChoice choice = roofPartsChoice({{"roof_parts", roofParts}});
  json manifest = frame.manifest;
  manifest["inputs"]["roof_parts"] = roofParts;
  doc::Command command;
  command.name = "Roof Members";
  for (const auto& id : document.subtree(frame.group)) {
    const doc::Object* was = document.find(id);
    if (!was) continue;
    const std::string role = attribute(*was, "kind"), roof = roofOfFramePart(attribute(*was, "frame_key"));
    if (roof.empty() || std::find(frame.roofs.begin(), frame.roofs.end(), roof) == frame.roofs.end()) continue;
    const RoofPartsChoice& own = choice.of(roof);
    std::map<std::string, std::string> words;
    if (role == "roof_sheathing" && own.sheathing) words = {{"part_material", own.sheathing->material}, {"part_finish", own.sheathing->finish}, {"part_fixing", own.sheathing->fixing}};
    else if (role == "fascia" && own.fascia) words = {{"part_material", own.fascia->material}, {"part_finish", own.fascia->finish}, {"part_fixing", own.fascia->fixing}};
    else if (role == "verge_arm" && own.vergeArms) words = {{"arm_hardware", own.vergeArms->hardware}};
    doc::Object now = *was;
    for (const auto& [key, value] : words)
      if (value.empty()) now.attributes.erase(key);
      else now.attributes[key] = value;
    if (now.attributes == was->attributes) continue;
    // A part as generated stays one (its stamp goes with it); one edited by hand stays edited.
    if (auto& stamps = manifest["objects"]; stamps.contains(id) && stamps.at(id) == frameFingerprint(*was)) stamps[id] = frameFingerprint(now);
    command.deltas.push_back({id, *was, now, document.indexOf(id)});
  }
  doc::Object group = before;
  std::get<doc::GroupNode>(group.recipe.base).constructionFrame = manifest.dump();
  command.deltas.push_back({group.id, before, group, document.indexOf(group.id)});
  modeler.history().execute(std::move(command));
}
}  // namespace

const std::vector<std::string>& roofMemberCandidates(const std::string& part, const std::string& key) {
  // Words and sizes often written; no recommendation and no value of a law (the 標準仕様書 leaves them to the 特記).
  static const std::map<std::string, std::vector<std::string>> list = {
      {"sheathing/thickness", {"9", "12", "15", "24", "28", "30"}},
      {"sheathing/material", {"構造用合板 特類", "構造用パネル（OSB）", "すぎ 製材の板", "硬質木片セメント板"}},
      {"sheathing/finish", {"化粧野地板（素地）", "木材保護塗料塗り"}},
      {"sheathing/fixing", {"N50 @150", "N50 @200", "N65 @150", "N75 @150"}},
      {"fascia/thickness", {"15", "18", "21", "24", "30"}},
      {"fascia/depth", {"150", "180", "210", "240"}},
      {"fascia/material", {"すぎ", "ひのき", "べいまつ", "窯業系 破風板"}},
      {"fascia/finish", {"木材保護塗料塗り", "合成樹脂調合ペイント塗り", "ガルバリウム鋼板 包み", "工場塗装（既製品）"}},
      {"fascia/fixing", {"N65 平打ち 2 本", "N75 平打ち 2 本", "ステンレスビス 65"}},
      {"verge_arms/hardware", {"パネリード等の長ビス", "ひねり金物", "N75 斜め打ち"}}};
  static const std::vector<std::string> none;
  const auto it = list.find(part + "/" + key);
  return it == list.end() ? none : it->second;
}

nlohmann::json roofMembers(const doc::Document& document, const std::string& only) {
  json out = {{"roofs", json::array()}, {"without_frame", json::array()}};
  std::set<std::string> framed;
  for (const FrameRoofs& f : framesOverRoofs(document)) {
    std::map<std::string, std::map<std::string, int>> made;  // roof -> role
    for (const auto& id : document.subtree(f.group))
      if (const auto* o = document.find(id))
        if (const std::string roof = roofOfFramePart(attribute(*o, "frame_key")); !roof.empty()) ++made[roof][attribute(*o, "kind")];
    for (const std::string& roof : f.roofs) {
      framed.insert(roof);
      if (!only.empty() && roof != only) continue;
      json row = {{"id", roof}, {"name", nameOf(document, roof)}, {"frame", f.group}, {"frame_name", nameOf(document, f.group)},
                  {"made", json::object()}, {"own", json::array()}, {"open", json::array()}};
      for (const PartKind& kind : partKinds()) {
        const json values = f.values(roof, kind);
        row[kind.key] = values;
        const auto roles = made.find(roof);
        row["made"][kind.role] = roles == made.end() || !roles->second.count(kind.role) ? 0 : roles->second.at(kind.role);
        if (f.own(roof, kind)) row["own"].push_back(kind.key);
        if (values.is_null()) continue;
        for (const auto& [key, unused] : kind.words)
          if (!values.contains(key)) row["open"].push_back(std::string(kind.name) + "の" + keyWord(key));
      }
      out["roofs"].push_back(std::move(row));
    }
  }
  for (const doc::Object& o : document.objects())
    if (isRoof(o) && !framed.count(o.id) && (only.empty() || o.id == only)) out["without_frame"].push_back({{"id", o.id}, {"name", doc::shownName(o.name)}});
  return out;
}

nlohmann::json setRoofMembers(doc::Modeler& modeler, const nlohmann::json& args) {
  const auto fail = [](const std::string& why) { throw std::runtime_error(why); };
  const doc::Document& document = modeler.document();
  static const std::set<std::string> known = {"roof", "roofs", "all", "sheathing", "fascia", "verge_arms", "like", "on_modified", "expected_revision"};
  for (const auto& [key, value] : args.items())
    if (!known.count(key)) fail(key + " という入力はありません（roof・roofs・all・sheathing・fascia・verge_arms・like・on_modified）");
  if (args.contains("expected_revision") && args.at("expected_revision") != modeler.history().revision()) fail("モデルが変わりました。roof_members を読み直してから、もう一度入れます");
  const std::vector<FrameRoofs> frames = framesOverRoofs(document);
  std::set<std::string> every;
  for (const auto& f : frames) every.insert(f.roofs.begin(), f.roofs.end());
  if (every.empty()) fail("屋根に合わせて作った木造架構がありません。屋根を描いて、木造架構を作って（作り直して）から入れます");
  // Which roofs.
  std::set<std::string> wanted;
  const bool all = args.contains("all") && args.at("all").is_boolean() && args.at("all").get<bool>();
  if (args.contains("roof")) {
    if (!args.at("roof").is_string()) fail("roof は屋根の id です");
    wanted.insert(args.at("roof").get<std::string>());
  }
  if (args.contains("roofs")) {
    if (!args.at("roofs").is_array()) fail("roofs は屋根の id の並びです");
    for (const auto& r : args.at("roofs")) {
      if (!r.is_string()) fail("roofs は屋根の id の並びです");
      wanted.insert(r.get<std::string>());
    }
  }
  if (all && !wanted.empty()) fail("all と、屋根の id（roof・roofs）は、どちらか 1 つだけ入れます");
  if (all || (wanted.empty() && every.size() == 1)) wanted = every;
  if (wanted.empty()) {
    std::string names;
    for (const auto& f : frames)
      for (const auto& r : f.roofs) names += (names.empty() ? "" : "、") + nameOf(document, r) + "（" + r + "）";
    fail("屋根が " + std::to_string(every.size()) + " つあります。roof で 1 つ選ぶか、all: true で全部そろえます：" + names);
  }
  for (const auto& r : wanted)
    if (!every.count(r)) fail(document.find(r) ? "屋根「" + nameOf(document, r) + "」に合わせた木造架構がありません。架構を作り直してから入れます" : "屋根が見つかりません：" + r);
  // What to change: the keys given, or everything of another roof.
  json change = json::object();
  if (args.contains("like") && !args.at("like").is_null()) {
    const std::string like = args.at("like").is_string() ? args.at("like").get<std::string>() : std::string();
    const auto from = std::find_if(frames.begin(), frames.end(), [&](const FrameRoofs& f) { return std::find(f.roofs.begin(), f.roofs.end(), like) != f.roofs.end(); });
    if (from == frames.end()) fail("like の屋根が見つかりません：" + like);
    for (const PartKind& kind : partKinds()) {
      json values = from->values(like, kind);
      if (values.is_object()) {  // whole: what that roof has not is emptied
        for (const char* key : kind.shape) if (!values.contains(key)) values[key] = nullptr;
        for (const auto& [key, unused] : kind.words) if (!values.contains(key)) values[key] = nullptr;
      }
      change[kind.key] = values;
    }
  }
  for (const PartKind& kind : partKinds()) {
    if (!args.contains(kind.key)) continue;
    const json& given = args.at(kind.key);
    if (given.is_null() || (given.is_boolean() && !given.get<bool>())) {
      change[kind.key] = nullptr;
      continue;
    }
    if (!given.is_object()) fail(std::string(kind.key) + " は {材料・厚さなど} か null（作らない）です");
    for (const auto& [key, value] : given.items()) {
      const bool shape = std::any_of(kind.shape.begin(), kind.shape.end(), [&, k = key](const char* s) { return k == s; });
      const bool word = std::any_of(kind.words.begin(), kind.words.end(), [&, k = key](const auto& w) { return k == w.first; });
      if (!shape && !word) fail(std::string(kind.key) + "." + key + " という欄はありません");
      if (word && value.is_string()) {
        const std::string text = value.get<std::string>();
        if (text.size() > 300 || text.find_first_of("\r\n") != std::string::npos) fail(std::string(kind.name) + "の" + keyWord(key) + "は 1 行、100 字までです");
      }
    }
    if (change.contains(kind.key) && change.at(kind.key).is_object()) change[kind.key].update(given);
    else change[kind.key] = given;
  }
  if (change.empty()) fail("替える部材（sheathing 野地板・fascia 鼻隠し・verge_arms けらばの腕木）が要ります");

  struct Work {
    const FrameRoofs* frame;
    json parts;
    bool shape = false;
  };
  std::vector<Work> work;
  std::vector<std::string> changed;
  for (const FrameRoofs& f : frames) {
    const bool touched = std::any_of(f.roofs.begin(), f.roofs.end(), [&](const std::string& r) { return wanted.count(r) > 0; });
    if (!touched) continue;
    Work w{&f, f.given, false};
    std::set<std::string> differs;
    for (const PartKind& kind : partKinds()) {
      if (!change.contains(kind.key)) continue;
      const json& asked = change.at(kind.key);
      const auto applied = [&](const json& was) -> json {
        if (asked.is_null()) return nullptr;
        json now = was.is_object() ? was : json::object();
        now.update(asked);
        return tidy(now);
      };
      std::map<std::string, json> now;
      bool alike = true;
      for (const std::string& r : f.roofs) {
        const json was = f.values(r, kind);
        now[r] = wanted.count(r) ? applied(was) : was;
        if (now[r].is_object())
          for (const char* key : kind.needed)
            if (!now[r].contains(key)) fail(std::string(kind.name) + "の" + keyWord(key) + "を入れます（決まった値はありません。標準仕様書では「特記による」）");
        alike = alike && samePart(now.begin()->second, now[r]);
        if (samePart(was, now[r])) continue;
        differs.insert(r);
        const auto value = [&](const json& part, const char* key) { return part.is_object() && part.contains(key) ? part.at(key) : json(nullptr); };
        w.shape = w.shape || was.is_null() != now[r].is_null();
        for (const char* key : kind.shape) w.shape = w.shape || !sameValue(value(was, key), value(now[r], key));
      }
      // The one for all, and those of their own beside it.
      json common = alike ? now.begin()->second : f.given.contains(kind.key) ? tidy(f.given.at(kind.key)) : json(nullptr);
      if (!alike && all && common.is_object()) common = applied(common);  // a roof drawn later is like the rest
      if (common.is_null()) w.parts.erase(kind.key);
      else w.parts[kind.key] = common;
      for (const std::string& r : f.roofs) {
        json& each = w.parts["by_roof"];
        if (each.is_object() && each.contains(r)) each[r].erase(kind.key);
        if (!samePart(now[r], common)) each[r][kind.key] = now[r].is_null() ? json(false) : now[r];
      }
    }
    if (w.parts.contains("by_roof")) {  // nothing left behind: empty ones, and those of roofs that are gone
      json kept = json::object();
      if (w.parts.at("by_roof").is_object())
        for (const auto& [r, parts] : w.parts.at("by_roof").items())
          if (parts.is_object() && !parts.empty() && document.find(r)) kept[r] = parts;
      if (kept.empty()) w.parts.erase("by_roof");
      else w.parts["by_roof"] = kept;
    }
    if (differs.empty()) continue;
    roofPartsChoice({{"roof_parts", w.parts}});  // checked before anything is changed
    for (const std::string& r : f.roofs)
      if (differs.count(r)) changed.push_back(r);
    work.push_back(std::move(w));
  }

  json warnings = json::array(), notMade = json::array();
  bool remade = false;
  if (!work.empty()) {
    struct Step {  // back to what it was when a frame could not be made again
      doc::CommandStack& history;
      int depth;
      bool done = false;
      ~Step() {
        if (!done) history.abortTo(depth);
      }
    } step{modeler.history(), modeler.history().groupDepth()};
    const std::vector<Work> todo = std::move(work);
    std::vector<std::pair<std::string, json>> remake;
    modeler.history().beginGroup("Roof Members");
    for (const Work& w : todo) {
      if (!w.shape) {
        writeWords(modeler, *w.frame, w.parts);
        continue;
      }
      json inputs = {{"roof_parts", w.parts.empty() ? json(nullptr) : w.frame->given.empty() ? w.parts : patchTo(w.frame->given, w.parts)}};
      remake.emplace_back(w.frame->group, json{{"replace", w.frame->group}, {"inputs", inputs}});
    }
    for (auto& [id, request] : remake) {
      if (args.contains("on_modified")) request["on_modified"] = args.at("on_modified");
      const auto made = modeler.generateFrame(request.dump());
      if (!made) fail(made.error());
      remade = true;
      const json result = json::parse(*made, nullptr, false);
      if (result.is_object())
        for (const auto& text : result.value("warnings", json::array())) warnings.push_back(text);
      for (const auto& note : result.is_object() ? result.value("roof_parts", json::array()) : json::array())  // asked for, and not standing: why
        for (const PartKind& kind : partKinds()) {
          if (!wanted.count(note.value("roof", std::string())) || !change.contains(kind.key) || change.at(kind.key).is_null() || !note.contains(kind.key)) continue;
          const json& at = note.at(kind.key);
          if (at.value("status", std::string("made")) != "made")
            notMade.push_back({{"roof", note.at("roof")}, {"part", kind.name}, {"reason", at.value("reason", std::string("この屋根の形には作れる所がありません"))}});
        }
    }
    modeler.history().endGroup();
    step.done = true;
  }
  // Lane panelfix2: the 野地板 against the roof's own layer, also when only words changed (the frame's own line of it left off).
  if (change.contains("sheathing"))
    for (const doc::RoofBoardIssue& i : doc::roofBoardIssues(document)) {
      if (!wanted.count(i.roof)) continue;
      const std::string own = "屋根「" + nameOf(document, i.roof) + "」の野地板の厚さが、屋根の構成";
      json others = json::array();
      for (const auto& w : warnings)
        if (!w.is_string() || w.get<std::string>().find(own) == std::string::npos) others.push_back(w);
      others.push_back("要確認：" + i.text);
      warnings = std::move(others);
    }
  json out = {{"changed", changed}, {"frame_made_again", remade}, {"not_made", notMade}, {"warnings", warnings}};
  const json now = roofMembers(document);
  out["roofs"] = json::array();
  for (const auto& r : now.at("roofs"))
    if (wanted.count(r.at("id").get<std::string>())) out["roofs"].push_back(r);
  return out;
}

std::string fasciaFinishWords(const doc::Document& document) {
  std::map<std::string, std::set<std::string>> finishes;  // -> roofs
  std::set<std::string> roofs;
  bool open = false;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "fascia" || attribute(o, "frame_key").empty()) continue;  // (shown or hidden: lane lowerfix2)
    const std::string roof = roofOfFramePart(attribute(o, "frame_key")), finish = attribute(o, "part_finish");
    roofs.insert(roof);
    open = open || finish.empty();
    if (!finish.empty()) finishes[finish].insert(roof);
  }
  if (finishes.empty()) return {};
  std::string out;
  for (const auto& [finish, at] : finishes) {
    std::string which;
    if (finishes.size() + (open ? 1 : 0) > 1)
      for (const auto& r : at) which += (which.empty() ? "" : "・") + nameOf(document, r);
    out += (out.empty() ? "" : "／") + (which.empty() ? std::string() : "［" + which + "］") + finish;
  }
  return "鼻隠し：" + out + (open ? "／ほかの屋根の鼻隠しは未入力" : "") + "（破風は未入力）";
}

std::vector<std::string> eaveBoardsFireLines(const doc::Document& document) {
  // 平成12年建設省告示第1358号 第5第2号ニ, read 2026-12-26 (docs/lanes/roofmat1.md): 「野地板（厚さが三十ミリメートル以上のものに限る。）及びたるきを
  // 木材で造り、これらと外壁（軒桁を含む。）とのすき間に厚さが四十五ミリメートル以上の木材の面戸板を設け、かつ、たるきと軒桁との取合い等の部分を、… たるき欠きを
  // 設ける等 …」. The one clause of a 軒裏 that asks anything of the 野地板 (告示1359号 第2 names none but through 準耐火構造).
  std::map<std::string, std::set<std::pair<double, std::string>>> found;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "roof_sheathing" || attribute(o, "frame_key").empty()) continue;  // (shown or hidden: lane lowerfix2)
    double thickness = 0;
    try {
      thickness = std::stod(attribute(o, "thickness_mm"));
    } catch (const std::exception&) {
    }
    found[roofOfFramePart(attribute(o, "frame_key"))].insert({thickness, attribute(o, "part_material")});
  }
  std::vector<std::string> out;
  if (found.empty()) return out;
  const auto has = [](const std::string& s, std::initializer_list<const char*> words) {
    return std::any_of(words.begin(), words.end(), [&](const char* w) { return s.find(w) != std::string::npos; });
  };
  for (const auto& [roof, boards] : found)
    for (const auto& [thickness, material] : boards) {
      char size[32];
      std::snprintf(size, sizeof size, "%g", thickness);
      std::string line = "屋根「" + nameOf(document, roof) + "」の野地板：厚 " + size + " mm、材料 " + (material.empty() ? std::string("未入力") : material) + " → ";
      if (thickness <= 0) line += "要確認（厚さを読めない）。";
      else if (thickness < 30 - 1e-6) line += "ニの野地板の条件（30 mm 以上）に足りない。ニ以外（防火被覆など）で確かめる。";
      else if (material.empty()) line += "厚さは 30 mm 以上。材料が未入力なので要確認。";
      else if (!has(material, {"合板", "集成", "単板", "LVL", "CLT", "OSB", "パネル", "ボード", "セメント"}) &&
               has(material, {"すぎ", "スギ", "杉", "ひのき", "ヒノキ", "桧", "檜", "まつ", "マツ", "松", "つが", "ツガ", "ひば", "ヒバ", "製材"}))
        line += "厚さ・材料は、ニの野地板の条件のとおり。面戸板とたるき欠きは入力が無いので要確認。";
      else line += "厚さは 30 mm 以上。この材料が「木材」に当たるかは要確認。";
      out.push_back(std::move(line));
    }
  return out;
}
}  // namespace sbr::construction
