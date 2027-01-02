// Lane structview1 (docs/lanes/structurecalc.md): see MemberFixes.h.
#include "sbr/MemberFixes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

#include "sbr/BearingWall.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionGuide.h"
#include "sbr/ConstructionWall.h"
#include "sbr/StructureFixes.h"
#include "sbr/WallPlan.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/FoundationBeam.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralSteps.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;

std::string ratioWords(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.2f", v);
  return buf;
}
// The member again after the frame was made again: its objects are new ones, its frame_key is the same.
// A 耐力壁 and a part of the 基礎 are told by their names (the 間柱 of a bay change with the frame).
const doc::MemberResult* sameMember(const doc::Document& after, const doc::MemberResults& results, const std::set<std::string>& keys, const doc::MemberResult& was) {
  if (was.group == "wall" || was.group == "foundation") {
    for (const auto& m : results.members)
      if (m.kind == was.kind && m.storey == was.storey && m.name == was.name && m.place == was.place) return &m;
    return nullptr;
  }
  if (keys.empty()) return results.find(was.id);
  for (const auto& m : results.members)
    for (const auto& id : m.ids)
      if (const doc::Object* o = after.find(id))
        if (const auto k = o->attributes.find("frame_key"); k != o->attributes.end() && keys.count(k->second)) return &m;
  return nullptr;
}
// (a piece whose section the frame decides; set_frame_member_sections says so itself: 「断面が効きません」)
std::string fixedWords(const std::string& group) {
  if (group == "column") return "この柱の断面は架構が決めていて、1 本だけ変えられません。「木造架構」の窓で、柱の断面を変えます";
  return "この梁の断面は架構が決めていて、1 本だけ変えられません。「木造架構」の窓で、同じ役の梁の断面を変えます";
}
// How the ratio of a finding falls with the depth: the bending by its square, the shear by itself, the たわみ by its cube.
double powerOf(const std::string& what) {
  if (what.find("たわみ") != std::string::npos) return 3;
  if (what.find("せん断") != std::string::npos || what.find("仕口が受ける力") != std::string::npos) return 1;
  return 2;
}

// Lane structfig1 (docs/406 その 41): what holds the foundation beams that are over: thicker 主筋, a foundation beam that crosses them, a deeper section.
// Each is put in the foundation itself (its bars and its depth, the frame's 土台), so the drawings have it too.
template <class Try, class Why, class Told, class Step>
void foundationBeamFixes(const doc::Modeler& m, doc::StructuralChain& chain, const doc::MemberResult& was, const Try& tried, const Why& lastWhy, const Told& told, const Step& step) {
  const char* const kChapter = "foundation_beams";
  const json answer = json::parse(chain.answer(kChapter), nullptr, false);
  struct Beam {
    std::string name;
    bool outer = false;
    std::pair<double, double> from, to;
    double top = 0, bottom = 0, shear = 0, d = 0, depth = 0;  // the greatest ratios of its whole section; mm
    bool cantilever = false;
  };
  std::vector<Beam> over;
  std::vector<std::array<double, 4>> all;
  std::string plan;
  double restRatio = 0;  // of what is left at an opening
  bool slabs = false;
  const auto isMine = [&](const json& row) {
    const doc::Object* root = m.document().find(row.value("foundation", std::string()));
    return root && std::any_of(was.ids.begin(), was.ids.end(), [&](const auto& id) { return id == root->id || m.document().isAncestor(root->id, id); });
  };
  if (answer.is_object())
    for (const auto& row : answer.value("beams", json::array())) {
      const json s = row.at("start"), e = row.at("end");
      all.push_back({s[0].get<double>(), s[1].get<double>(), e[0].get<double>(), e[1].get<double>()});
      if (row.value("status", std::string()) != "over" || !isMine(row)) continue;
      Beam b;
      b.name = row.value("name", std::string()), b.outer = row.value("place", std::string()) == "外周", b.cantilever = row.value("cantilever", false);
      b.from = {all.back()[0], all.back()[1]}, b.to = {all.back()[2], all.back()[3]};
      for (const auto& c : row.at("checks")) {
        if (!c.at("ratio").is_number()) continue;
        const std::string id = c.at("id");
        double& to = id.find("_top") != std::string::npos ? b.top : id.find("_bottom") != std::string::npos ? b.bottom : b.shear;
        to = std::max(to, c.at("ratio").get<double>());
      }
      for (const auto& o : row.value("openings", json::array()))
        for (const auto& c : o.at("checks"))
          if (c.at("ratio").is_number()) restRatio = std::max(restRatio, c.at("ratio").get<double>());
      const json section = row.at("section");
      b.depth = section.at("depth_mm").get<double>();
      b.d = b.depth - std::max(section.at("top").value("face_mm", 0.0), section.at("bottom").value("face_mm", 0.0));
      plan = row.at("foundation").get<std::string>();
      over.push_back(b);
    }
  if (answer.is_object())
    for (const char* group : {"slabs", "footings"})
      for (const auto& row : answer.value(group, json::array()))
        for (const auto& c : row.value("checks", json::array())) slabs = slabs || (c.value("status", std::string()) == "over" && was.kind != "foundation_beam");
  if (slabs) told("底盤：厚さ・配筋を上げる案は、まだ作れません。ツール › 基礎 › べた基礎計画・布基礎計画 で、底盤の厚さと配筋を変えます", kChapter);
  if (over.empty()) return;
  const doc::Object* root = m.document().find(plan);
  const auto kept = root ? root->attributes.find("foundation_plan") : std::map<std::string, std::string>::const_iterator();
  const json manifest = root && kept != root->attributes.end() ? json::parse(kept->second, nullptr, false) : json();
  if (!manifest.is_object() || !manifest.contains("inputs")) return told("基礎梁：基礎の計画を読めません。ツール › 基礎 で配筋と寸法を変えます", kChapter);
  const json inputs = manifest.at("inputs"), rebar = inputs.value("rebar", json::object());
  const auto most = [&](double Beam::*what) {
    double v = 0;
    for (const Beam& b : over) v = std::max(v, b.*what);
    return v;
  };
  const auto remake = [&](const json& change) { return json{{"command", "generate_foundation"}, {"args", {{"replace", plan}, {"inputs", change}}}}; };

  // ---- 主筋 (and the 縦筋 where the shear is over): one diameter up at a time, then one bar more
  step(25, "主筋を増やす案を写しで試しています");
  {
    static constexpr double sizes[] = {10, 13, 16, 19, 22, 25};
    struct Bars {
      double dia = 0;
      int count = 0;
      std::string text() const { return std::to_string(count) + "-D" + std::to_string(static_cast<int>(dia)); }
    };
    std::string why;
    const auto larger = [&](const char* side, double ratio) {  // those with enough steel, the same count first
      std::vector<Bars> out;
      const json now = rebar.value(side, json::object());
      const auto bar = doc::parseRebarBar(now.value("bar", std::string()));
      const int count = now.value("count", 1);
      const auto area = bar && bar->deformed ? doc::barAreaMm2(true, bar->dia) : std::nullopt;
      if (!area) return out;
      if (ratio <= 1) return std::vector<Bars>{{bar->dia, count}};
      for (int more = 0; more <= 1; ++more)
        for (const double dia : sizes)
          if (const auto a = doc::barAreaMm2(true, dia); a && dia >= bar->dia && *a * (count + more) > *area * count * ratio * 1.005) out.push_back({dia, count + more});
      return out;
    };
    const auto top = larger("top", most(&Beam::top)), bottom = larger("bottom", most(&Beam::bottom));
    json ties = rebar.value("vertical", json::object());
    std::string tieWords;
    if (most(&Beam::shear) > 1) {
      const double pitch = ties.value("pitch", 0.0);
      double next = 0;
      for (const double p : {250., 200., 150., 100.})
        if (next == 0 && p < pitch - 1 && p <= pitch / most(&Beam::shear)) next = p;
      if (next > 0 && ties.value("hook", false)) tieWords = "・縦筋 @" + std::to_string(static_cast<int>(pitch)) + " → @" + std::to_string(static_cast<int>(next)), ties["pitch"] = next;
      else why = "せん断が超えていて、縦筋を細かくするだけでは足りません";
    }
    if (top.empty() || bottom.empty()) why = "主筋が未入力か、用意のある径（D25 まで）では足りません";
    bool made = false;
    for (std::size_t k = 0; why.empty() && !made && k < 2 && k < std::max(top.size(), bottom.size()); ++k) {
      const Bars t = top[std::min(k, top.size() - 1)], b = bottom[std::min(k, bottom.size() - 1)];
      json bars = {{"top", {{"bar", "D" + std::to_string(static_cast<int>(t.dia))}, {"count", t.count}}}, {"bottom", {{"bar", "D" + std::to_string(static_cast<int>(b.dia))}, {"count", b.count}}}};
      if (!tieWords.empty()) bars["vertical"] = {{"pitch", ties.at("pitch")}};
      const auto had = [&](const char* side) { return std::to_string(rebar.at(side).value("count", 1)) + "-" + rebar.at(side).value("bar", std::string()); };
      std::string words;
      if (had("top") != t.text()) words += "上端 " + had("top") + " → " + t.text();
      if (had("bottom") != b.text()) words += (words.empty() ? "" : "・") + std::string("下端 ") + had("bottom") + " → " + b.text();
      if (words.empty()) words = tieWords.empty() ? std::string() : tieWords.substr(std::string("・").size());
      else words += tieWords;
      if (words.empty()) {
        why = "超えているのは、人通口などで残る断面です。そこの補強筋を変えます";
        break;
      }
      made = tried({{"kind", "foundation_bars"}, {"title", "基礎梁の主筋を増やす（" + words + "）"}, {"note", "この基礎の全部の基礎梁の配筋が変わります。筋の間のあきと、かぶりが取れるかは、配筋の図で確かめます"}, {"commands", json::array({remake({{"rebar", bars}})})}});
      if (!made && k + 1 >= std::min<std::size_t>(2, std::max(top.size(), bottom.size()))) why = lastWhy();
    }
    if (!made) told("主筋を増やす：" + why, kChapter);
  }

  // ---- a foundation beam that crosses each of them, by a 土台 of the frame over it
  step(50, "交わる基礎梁を足す案を写しで試しています");
  {
    std::string why, names, frame;
    json sills = json::array();
    bool whole = true;
    std::set<std::string> put;
    for (const Beam& b : over) {
      const json places = b.cantilever ? json::array() : crossingSills(m, b.from, b.to, all);
      if (places.empty()) {
        whole = false, why = b.name + " に、交わる土台を通せる通り芯がありません（木造架構の窓の「内部の土台」で足せる所を確かめます）";
        break;
      }
      const json& at = places.front();
      frame = at.at("frame").get<std::string>();
      if (sills.empty()) sills = at.at("interior_sills");
      else if (!put.count(at.at("from").dump() + at.at("to").dump())) sills.push_back({{"from", at.at("from")}, {"to", at.at("to")}});
      if (put.insert(at.at("from").dump() + at.at("to").dump()).second) names += (names.empty() ? "" : "・") + at.at("from_name").get<std::string>() + "〜" + at.at("to_name").get<std::string>();
    }
    const bool byFrame = inputs.value("frame", std::string()) == frame && !frame.empty();
    if (whole && !byFrame) whole = false, why = "この基礎は架構の土台からでなく、選んだ土台から作られています。土台を足してから、基礎の計画に加えます";
    json commands = json::array({{{"command", "generate_frame"}, {"args", {{"replace", frame}, {"inputs", {{"interior_sills", sills}}}, {"on_modified", "preserve"}}}}, {{"command", "generate_foundation"}, {"args", {{"replace", plan}}}}});
    std::string more;
    if (whole) {  // the 人通口 of the beam put in, and those that moved for it: held as the person holds those there are
      try {
        const json in = json::parse(doc::foundationBeamInputs(m.document()), nullptr, false), given = in.is_object() ? in.value("openings", json::object()) : json::object();
        const auto rows = [&](const doc::Document& d) {
          std::vector<std::string> keys;
          const doc::Object* o = d.find(plan);
          for (const json& p : o ? doc::foundationPassageRows(json::parse(o->attributes.at("foundation_plan"))) : json::array()) {
            char text[64];
            std::snprintf(text, sizeof text, "%.0f,%.0f", p.at("at")[0].get<double>(), p.at("at")[1].get<double>());
            keys.push_back(text);
          }
          return keys;
        };
        json like;
        for (const auto& key : rows(m.document()))
          if (given.contains(key) && like.is_null()) like = given.at(key);
        if (like.is_object()) {
          doc::Modeler scratch;
          scratch.copyFrom(m);
          for (const auto& c : commands) runMemberFix(scratch, c);
          json openings = json::object();
          for (const auto& key : rows(scratch.document()))
            if (!given.contains(key)) openings[key] = like;
          if (!openings.empty()) commands.push_back({{"command", "set_foundation_beams"}, {"args", {{"openings", openings}}}}), more = "。位置の変わる人通口・新しい人通口には、今の人通口と同じ補強（入力の値）を入れます";
        }
      } catch (const std::exception& e) {
        whole = false, why = e.what();
      }
    }
    const bool made = whole && tried({{"kind", "foundation_crossing"}, {"title", "交わる基礎梁を足す（" + names + "）"}, {"note", std::string("上に土台も入ります。1 階の床の下の人通口・配管の通り道と重ならないかを確かめます") + more},
                                      {"commands", commands}});
    if (!made) told("交わる基礎梁を足す：" + (whole ? lastWhy() : why), kChapter);
  }

  // ---- a deeper section: down, the top stays
  step(70, "せいを上げる案を写しで試しています");
  {
    const bool strip = inputs.value("type", std::string("strip")) != "mat";
    double need = 0;
    bool outer = false, inner = false;
    for (const Beam& b : over) need = std::max(need, b.d * (std::max({b.top, b.bottom, b.shear, 1.0}) - 1)), (b.outer ? outer : inner) = true;
    std::string why = "400 mm を超えて深くしないと足りません";
    bool made = false;
    int tries = 0;
    for (double more = 50; more <= 400 + 1e-6 && !made; more += 50) {
      if (more < need * 0.95) continue;
      if (++tries > 2) break;
      json change = json::object();
      std::string words;
      const auto put = [&](const char* key, const char* name, double now) {
        change[key] = now + more;
        char text[96];
        std::snprintf(text, sizeof text, "%s %.0f → %.0f mm", name, now, now + more);
        words += (words.empty() ? "" : "・") + std::string(text);
      };
      if (strip) {
        put("stem_height", "立上りの高さ", inputs.value("stem_height", 400.0));
        if (inputs.contains("inner_stem_height")) put("inner_stem_height", "内部の立上りの高さ", inputs.at("inner_stem_height").get<double>());
      } else {
        if (outer) put("edge_depth", "外周の下がり", inputs.value("edge_depth", 0.0));
        if (inner) put("inner_depth", "内部の下がり", inputs.value("inner_depth", 0.0));
      }
      if (!(made = tried({{"kind", "foundation_depth"}, {"title", "基礎梁のせいを上げる（" + words + "）"}, {"note", "根切りも深くなります"}, {"commands", json::array({remake(change)})}}))) why = lastWhy();
    }
    if (!made) told("せいを上げる：" + why, kChapter);
  }
}
}  // namespace

void runMemberFix(doc::Modeler& m, const json& c) {
  const std::string command = c.at("command");
  json args = c.at("args");
  if (command == "add_frame_column") {
    args["preview"] = false, args["expected_revision"] = m.history().revision();
    addFrameColumn(m, args);
  } else if (command == "set_frame_member_sections") {
    std::vector<doc::ObjectId> ids;
    for (const auto& id : args.at("members")) ids.push_back(id.get<std::string>());
    const auto [frame, keys] = frameMemberKeys(m.document(), ids);
    json chosen = json::object();
    for (const auto& key : keys) chosen[key] = args.at("section");
    remakeFrame(m, frame, {{"member_sections", chosen}}, {{"on_modified", "preserve"}});
  } else if (command == "change_member") {
    doc::Modeler::MemberChange change;
    change.depth = args.at("depth").get<double>();
    if (args.contains("width")) change.width = args.at("width").get<double>();
    if (const auto done = m.changeMember(args.at("id").get<std::string>(), change); !done) throw std::runtime_error(done.error());
  } else if (command == "add_bearing_walls") {  // lane structview2: proposeStructureFixes's own, all of a proposal's at once
    addBearingWalls(m, {{"walls", args.value("walls", json::array())}, {"raise", args.value("raise", json::array())}, {"raise_joints", args.value("raise_joints", false)}, {"preview", false}, {"on_modified", "preserve"}, {"expected_revision", m.history().revision()}});
  } else if (command == "generate_frame") {  // lane structfig1: a 土台 put in; the foundation on it is made again by the command after
    args["preview"] = false, args.erase("expected_revision");
    json asked = {{"system", "timber"}, {"recipe", "post_beam_2storey"}, {"replace", args.at("replace")}, {"inputs", args.at("inputs")}, {"on_modified", "preserve"}};
    if (const auto done = m.generateFrame(asked.dump()); !done) throw std::runtime_error("架構を作り直せません：" + done.error());
  } else if (command == "generate_foundation") {
    json asked = {{"replace", args.at("replace")}, {"on_modified", "ask"}};
    if (args.contains("inputs")) asked["inputs"] = args.at("inputs");
    if (const auto done = m.generateFoundation(asked.dump()); !done) {
      if (done.error().find("requires_decision") != std::string::npos) throw std::runtime_error("手で直した基礎なので、作り直す案は入れられません。基礎の計画の窓で直します");
      throw std::runtime_error("基礎を作り直せません：" + done.error());
    }
  } else if (command == "set_foundation_beams") {
    if (const auto done = doc::setFoundationBeams(m, args.dump()); !done) throw std::runtime_error(done.message());
  } else if (command == "set_column_joints") {
    std::map<std::string, std::string> joints;
    for (const auto& it : args.at("items")) joints[it.at("key").get<std::string>()] = it.at("mark").get<std::string>();
    if (const auto done = m.setColumnJoints(joints); !done) throw std::runtime_error(done.message());
  } else {
    throw std::runtime_error("この案の命令 " + command + " は入れられません");
  }
}

void putMemberFix(doc::Modeler& m, const json& proposal) {
  const int openBefore = m.history().groupDepth();
  m.history().beginGroup("直し案：" + proposal.value("title", std::string()));
  try {
    for (const auto& c : proposal.at("commands")) runMemberFix(m, c);
    m.history().endGroup();
  } catch (...) {
    m.history().abortTo(openBefore);
    throw;
  }
}

json memberFixes(const doc::Modeler& m, const std::string& member, int most, const std::function<void(int, const std::string&)>& progress, const doc::MemberResults* known, const std::string& group, const std::string& askedSection) {
  const auto step = [&](int percent, const std::string& what) {
    if (progress) progress(percent, what);
  };
  step(5, "今の検定比を計算しています");
  const doc::Document& d = m.document();
  doc::StructuralChain chain(d);  // (worked out only as far as it is asked)
  std::map<std::string, doc::MemberResults> before;  // by group
  const auto resultsBefore = [&](const std::string& id) -> const doc::MemberResults& {
    auto it = before.find(id);
    if (it == before.end()) it = before.emplace(id, known && known->group == id ? *known : doc::memberResults(chain, id)).first;
    return it->second;
  };
  const doc::MemberResult* found = nullptr;
  const std::string wanted = known ? known->group : group;
  for (const auto& g : doc::memberResultGroups()) {
    if (!wanted.empty() && g.id != wanted) continue;
    const doc::MemberResult* here = resultsBefore(g.id).find(member);
    if (here && (!found || (found->status != "over" && here->status == "over"))) found = here;
    if (found && found->status == "over") break;
  }
  if (!found) throw std::runtime_error("この部材の検定の結果がありません（梁・柱・耐力壁・基礎を選びます）");
  const doc::MemberResult& was = *found;
  const doc::MemberResults& now = resultsBefore(was.group);
  const std::string groupTitle = now.title == "基礎" ? "基礎の物" : was.group == "wall" ? "壁" : now.title;  // 梁・柱・壁・基礎の物
  json out = {{"member", was.id}, {"group", was.group}, {"says", was.says}, {"status", was.status}, {"ratio", was.ratio ? json(*was.ratio) : json(nullptr)}, {"proposals", json::array()}, {"not_proposed", json::array()}};
  const auto told = [&](const std::string& why, const std::string& chapter = {}) {
    json n = {{"why", why}};
    if (!chapter.empty()) n["chapter"] = chapter;
    out["not_proposed"].push_back(std::move(n));
  };
  if (was.status != "over" && askedSection.empty()) {
    told(was.status == "within" ? "超えている所はありません" : "まだ「未評価」です。先に足りない入力を入れます");
    return out;
  }
  std::set<std::string> keys;
  bool ofFrame = !was.ids.empty();
  for (const auto& id : was.ids) {
    const doc::Object* o = d.find(id);
    const auto k = o ? o->attributes.find("frame_key") : std::map<std::string, std::string>::const_iterator();
    if (!o || k == o->attributes.end()) ofFrame = false;
    else keys.insert(k->second);
  }
  if (!ofFrame) keys.clear();
  std::map<std::string, std::set<std::string>> overKeys;  // by group, the members over already: one more is not a mend
  const auto keyOf = [](const doc::Document& of, const doc::MemberResult& r) {
    if (r.group == "wall" || r.group == "foundation") return r.storey + "/" + r.name + "/" + r.place;
    const doc::Object* o = of.find(r.id);
    const auto k = o ? o->attributes.find("frame_key") : std::map<std::string, std::string>::const_iterator();
    return o && k != o->attributes.end() ? k->second : r.id;
  };
  const auto overBefore = [&](const std::string& id) -> const std::set<std::string>& {
    auto it = overKeys.find(id);
    if (it != overKeys.end()) return it->second;
    std::set<std::string>& all = overKeys[id];
    for (const auto& r : resultsBefore(id).members)
      if (r.status == "over") all.insert(keyOf(d, r));
    return all;
  };

  // One proposal on a copy: true when the member is mended and nothing else is newly over.
  // Lane structgui3: `asked`, one the person chose to try: given with its numbers even when it does not mend (effect.mends false, and why).
  // Lane structwalk1: the one that came nearest of those that do not mend it alone: several are needed there, and a person was left with no way on.
  std::string lastWhy;
  json near;
  // Lane structfig1: the copy a proposal was tried on, with what was worked out of it (the chain reads the copy: it goes first).
  struct Tried {
    doc::Modeler copy;
    std::unique_ptr<doc::StructuralChain> chain;
    std::optional<doc::MemberResults> results;
  };
  std::unique_ptr<Tried> nearKept;  // that of `near`: looked at again, not worked out again
  double nearest = was.ratio.value_or(0) - 0.005;
  // A wall just put on a line that is still over is over with it: of a step it is the same shortfall, not another one.
  const auto ofTheLine = [&](const doc::MemberResult& r) {
    return was.group == "wall" && r.group == "wall" && r.storey == was.storey && !r.findings.empty() && r.findings.front().chapter == "wall_lines" && r.place.substr(0, r.place.find(' ')) == was.place.substr(0, was.place.find(' '));
  };
  const auto tried = [&](json p, bool asked = false, std::unique_ptr<Tried> on = nullptr) {
    if (!on) {
      on = std::make_unique<Tried>();
      on->copy.copyFrom(m);
      try {
        for (const auto& c : p.at("commands")) runMemberFix(on->copy, c);
      } catch (const std::exception& e) {
        lastWhy = e.what();
        return false;
      }
      on->chain = std::make_unique<doc::StructuralChain>(on->copy.document());
      on->results = doc::memberResults(*on->chain, was.group);
    }
    const doc::Modeler& scratch = on->copy;
    doc::StructuralChain& chainAfter = *on->chain;
    const doc::MemberResults& after = *on->results;
    const doc::MemberResult* again = sameMember(scratch.document(), after, keys, was);
    if (!again) {
      lastWhy = "作り直した後に、この" + groupTitle + "が見つかりません";
      return false;
    }
    if (p.at("kind") == "section" && again->section == was.section) {
      lastWhy = fixedWords(was.group);
      return false;
    }
    std::string fresh;
    json asks = json::array();  // lane structview2: inputs asked for only after it (a foundation is to be made again when the frame was)
    std::vector<doc::MemberState> statesBefore, statesAfter;
    if (again->status != "over" || asked)
      for (const auto& g : doc::memberResultGroups()) {
        if (!fresh.empty() && !asked) break;
        const doc::MemberResults others = g.id == was.group ? after : doc::memberResults(chainAfter, g.id);
        const auto& needed = resultsBefore(g.id).needs;
        for (auto& s : doc::memberStates(d, resultsBefore(g.id))) statesBefore.push_back(std::move(s));
        for (auto& s : doc::memberStates(scratch.document(), others)) statesAfter.push_back(std::move(s));
        for (const auto& n : others.needs)
          if (std::none_of(needed.begin(), needed.end(), [&](const auto& b) { return b.text == n.text; }) && std::find(asks.begin(), asks.end(), json(n.text)) == asks.end()) asks.push_back(n.text);
        for (const auto& r : others.members)
          if (r.status == "over" && !(g.id == was.group && r.id == again->id) && !overBefore(g.id).count(keyOf(scratch.document(), r)) && !(p.value("partial", false) && ofTheLine(r))) fresh = r.storey + " " + r.name + " " + r.place;
      }
    if (again->status == "over" || !fresh.empty()) {
      lastWhy = again->status == "over" ? "まだ足りません（" + (was.group == "foundation" ? again->says : "検定比 " + ratioWords(again->ratio.value_or(0))) + "）" : "ほかの部材（" + fresh + "）が新しく足りなくなります";
      if (!asked) {
        if (again->status == "over" && again->ratio && *again->ratio < nearest) nearest = *again->ratio, near = p, nearKept = std::move(on);
        return false;
      }
      if (p.value("partial", false) && !fresh.empty()) lastWhy += "。ほかの部材（" + fresh + "）も新しく足りなくなります";
    } else {
      lastWhy.clear();
    }
    p["member"] = was.id;
    p["effect"] = {{"ratio_before", was.ratio ? json(*was.ratio) : json(nullptr)}, {"ratio_after", again->ratio ? json(*again->ratio) : json(nullptr)}, {"status_before", was.status}, {"status_after", again->status},
                   {"says_after", again->says}, {"over_before", now.over}, {"over_after", after.over}, {"asks_after", asks},
                   {"mends", lastWhy.empty() && again->status == "within"}, {"changes", json::parse(doc::memberChangesJson(doc::memberChanges(statesBefore, statesAfter), 12))}};
    if (!lastWhy.empty()) p["effect"]["why_not"] = lastWhy;
    out["proposals"].push_back(std::move(p));
    return true;
  };
  // With no proposal that mends it, the nearest: with its numbers, never as one that mends; what it puts over is told with it.
  const auto nearer = [&] {
    if (!out["proposals"].empty() || near.is_null()) return;
    step(90, "いちばん近づく案を写しで確かめています");
    near["partial"] = true;
    tried(near, true, std::move(nearKept));
  };

  if (!askedSection.empty()) {  // lane structgui3: this section, tried on a copy
    step(40, "選んだ断面を写しで試しています");
    double width = 0, depth = 0;
    if (was.group != "beam" && was.group != "column") throw std::runtime_error("断面を選んで試せるのは、梁と柱です");
    if (std::sscanf(askedSection.c_str(), "TIMBER-%lfx%lf", &width, &depth) != 2 || !findSection(askedSection)) throw std::runtime_error("断面「" + askedSection + "」がありません（TIMBER-120x300 の形で、手引きにある断面）");
    json commands = json::array();
    if (ofFrame) commands.push_back({{"command", "set_frame_member_sections"}, {"args", {{"members", was.ids}, {"section", askedSection}}}});
    else
      for (const auto& one : was.ids) commands.push_back({{"command", "change_member"}, {"args", {{"id", one}, {"width", width}, {"depth", depth}}}});
    char size[64];
    std::snprintf(size, sizeof size, "%.0f×%.0f", width, depth);
    if (!tried({{"kind", "section"}, {"title", "断面を " + std::string(size) + " にする"}, {"commands", commands}}, true)) told("断面を " + std::string(size) + " にする：" + lastWhy);
    step(100, "終わりました");
    return out;
  }

  if (was.group != "beam") {
    const auto over = [&](const char* chapter) { return std::any_of(was.findings.begin(), was.findings.end(), [&](const auto& f) { return f.status == "over" && f.chapter == chapter; }); };
    // proposeStructureFixes's own (its 壁量・四分割法・N値 fails), those of `kind`, tried here with the whole calculation.
    const auto existing = [&](const std::function<json(const json&)>& commandsOf, const std::string& none, const std::string& line = {}) {
      step(30, "既にある直し案を写しで試しています");
      doc::Modeler copy;
      copy.copyFrom(m);
      std::string failed;
      json all = json::array();
      try {
        all = structureFixCandidates(copy, {{"max_per_ng", line.empty() ? 3 : 12}}).at("proposals");
      } catch (const std::exception& e) {
        failed = e.what();
      }
      // A wall on the line that is over comes first: only that one takes the most of its force.
      const auto alongIt = [&](const json& p) { return !line.empty() && ("/" + p.value("from", std::string()) + "/").find("/" + line + "/") != std::string::npos && ("/" + p.value("to", std::string()) + "/").find("/" + line + "/") != std::string::npos; };
      std::vector<json> order(all.begin(), all.end());
      std::stable_sort(order.begin(), order.end(), [&](const json& l, const json& r) { return alongIt(l) && !alongIt(r); });
      int tries = 0, made = 0;
      for (const auto& p : order) {
        const json commands = commandsOf(p);
        if (!commands.is_array() || commands.empty() || made >= most || tries >= 3) continue;
        ++tries;
        step(30 + 15 * tries, "既にある直し案を写しで試しています");
        made += tried({{"kind", p.at("kind")}, {"title", p.at("title")}, {"commands", commands}});
      }
      return made > 0 ? std::string() : !failed.empty() ? failed : tries > 0 ? lastWhy : none;
    };
    // Lane structgui3: over by this calculation alone (the N値 and the 壁量 are enough, so nothing there proposes): from the chapter's own numbers.
    // The 金物 of the column's ends that are over, each to the first mark whose 耐力 (the person's own values) holds the pull.
    const auto raisedJoints = [&]() -> std::string {
      const json answer = json::parse(chain.answer("joints"), nullptr, false);
      const auto& methods = jointMethods();
      const auto rank = [&](const std::string& mark) {
        for (std::size_t k = 0; k < methods.size(); ++k)
          if (methods[k].mark == mark) return static_cast<int>(k);
        return -1;
      };
      std::set<std::string> mine;  // (the frame's key, for a column told by its own object too)
      for (const auto& id : was.ids)
        if (const doc::Object* o = d.find(id))
          if (const auto k = o->attributes.find("frame_key"); k != o->attributes.end()) mine.insert(k->second);
      struct End {
        std::string key, have, words;
        int to = -1;
      };
      std::vector<End> ends;
      if (answer.is_object() && answer.contains("columns") && answer.at("columns").is_array())
        for (const auto& c : answer.at("columns")) {
          if (!c.contains("ends") || !c.at("ends").is_object()) continue;
          for (const char* end : {"head", "foot"}) {
            const json e = c.at("ends").value(end, json::object());
            if (!e.is_object() || !e.contains("key") || !e.at("key").is_string() || e.value("status", json()) != "over") continue;
            const std::string key = e.at("key"), column = key.substr(0, key.rfind('/'));
            // (a 通し柱's ends are named without a storey: column/0/6/head of column/0/6/1)
            if (std::none_of(mine.begin(), mine.end(), [&](const std::string& k) { return column == k || column == k.substr(0, k.rfind('/')); })) continue;
            const std::string have = e.contains("mark") && e.at("mark").is_string() ? e.at("mark").get<std::string>() : std::string();
            const std::string need = e.contains("needed_mark") && e.at("needed_mark").is_string() ? e.at("needed_mark").get<std::string>() : std::string();
            ends.push_back({key, have, std::string(end) == "head" ? "柱頭" : "柱脚", std::max(rank(need), rank(have) + 1)});
          }
        }
      if (ends.empty()) return "引抜きを受ける端を読めません";
      std::string why = "入れてある耐力の中に、足りる金物がありません（ツール › 木造 › 接合部の引抜き力 で、金物の耐力を足します）";
      for (int up = 0; up < 2; ++up) {
        json items = json::array();
        std::string title;
        for (const auto& e : ends) {
          const int to = e.to + up;
          if (e.to < 0 || to >= static_cast<int>(methods.size())) return why;
          items.push_back({{"key", e.key}, {"mark", methods[static_cast<std::size_t>(to)].mark}});
          title += (title.empty() ? "" : "・") + e.words + " " + e.have + " → " + methods[static_cast<std::size_t>(to)].mark;
        }
        step(60 + 15 * up, "金物を上げる案を写しで試しています");
        if (tried({{"kind", "joint"}, {"title", "金物を上げる（" + title + "）"}, {"commands", json::array({{{"command", "set_column_joints"}, {"args", {{"items", items}}}}})}})) return {};
        why = lastWhy;
      }
      return why;
    };
    // One more 耐力壁 of the same kind: on the line that is over first, then the other bays of its storey and direction.
    const auto moreWalls = [&](const std::string& line, int storey, bool alongX) -> std::string {
      const auto counted = checkWallQuantity(d);
      const json quantity = counted ? json::parse(*counted, nullptr, false) : json::object();
      std::string kind;
      std::map<std::string, int> used;
      if (quantity.is_object() && quantity.contains("walls"))
        for (const auto& w : quantity.at("walls")) {
          const std::string spec = w.contains("spec") && w.at("spec").is_string() ? w.at("spec").get<std::string>() : std::string();
          if (!bearingWallKinds().at("kinds").contains(spec)) continue;
          ++used[spec];
          if (w.contains("id") && w.at("id").is_string() && was.name == "耐力壁 " + w.at("id").get<std::string>()) kind = spec;
        }
      for (const auto& [spec, n] : used)
        if (kind.empty() || !used.count(kind)) kind = spec;
      if (kind.empty()) return "同じ種類の壁を、壁倍率の表から読めません。ツール › 木造 › 耐力壁を入れる... で足します";
      step(40, "耐力壁を足せる区間を探しています");
      struct Bay {
        json args;
        std::string from, to;
        double length = 0;
        bool on = false;
      };
      std::vector<Bay> bays;  // (lane structfig1: freeWallBays, shared with the plan of several walls)
      for (const FreeWallBay& b : freeWallBays(m, quantity)) {
        if (b.storey != storey || b.alongX != alongX) continue;
        bays.push_back({b.args, b.from, b.to, b.length, b.line == line});
        bays.back().args["kind"] = kind, bays.back().args["verified"] = true;
      }
      std::stable_sort(bays.begin(), bays.end(), [](const auto& l, const auto& r) { return l.on != r.on ? l.on : l.length > r.length; });
      if (bays.empty()) return "この階のこの向きに、耐力壁を足せる区間がありません（開口・今ある耐力壁の所を除いた）";
      const json kindRow = bearingWallKindRow(d, kind);
      const std::string name = kindRow.is_object() ? kindRow.value("name", kind) : kind;
      const std::size_t onLine = static_cast<std::size_t>(std::count_if(bays.begin(), bays.end(), [](const auto& b) { return b.on; }));
      std::vector<std::vector<std::size_t>> sets = {{0}};  // the best bay; two on the line; then the best one of another line
      if (onLine >= 2) sets.push_back({0, 1});
      if (onLine > 0 && onLine < bays.size()) sets.push_back({onLine});
      std::string why;
      int made = 0, tries = 0;
      for (const auto& set : sets) {
        json walls = json::array();
        std::string names;
        for (const auto k : set) walls.push_back(bays[k].args), names += (names.empty() ? "" : "・") + bays[k].from + "〜" + bays[k].to;
        step(45 + 15 * tries++, "耐力壁を足す案を写しで試しています");
        if (tried({{"kind", "bearing_wall"}, {"title", "耐力壁を足す（" + std::to_string(storey) + "階 " + names + "、" + name + "）"}, {"commands", json::array({{{"command", "add_bearing_walls"}, {"args", {{"walls", walls}}}}})}})) ++made;
        else why = lastWhy;
        if (made > 0) break;
      }
      return made ? std::string() : why;
    };
    if (was.group == "column") {
      if (over("joints")) {
        std::string why = existing(
            [&](const json& p) { return p.at("kind") == "joint" && std::find(was.ids.begin(), was.ids.end(), p.value("column", std::string())) != was.ids.end() ? json::array({p.at("command")}) : json::array(); },
            "N値計算では足りているので、上げる案がありません。柱のプロパティの「柱頭・柱脚の金物」で、引張耐力の大きい金物に替えます");
        if (!why.empty()) why = raisedJoints();
        if (!why.empty()) told("柱頭・柱脚の金物：" + why, "joints");
      }
      if (over("posts") || over("members") || over("wind_beams")) {
        double width = 0, depth = 0;
        std::sscanf(was.section.c_str(), "%lf×%lf", &width, &depth);
        std::vector<std::pair<double, double>> sizes;  // the guide's, no side thinner than now: the lightest first
        for (const double w : {90., 105., 120., 135., 150., 180., 210., 240.})
          for (const double h : {90., 105., 120., 135., 150., 180., 210., 240., 270., 300.}) {
            char id[48];
            std::snprintf(id, sizeof id, "TIMBER-%.0fx%.0f", w, h);
            if (width > 0 && w >= width - 0.5 && h >= depth - 0.5 && w * h > width * depth + 1 && findSection(id)) sizes.push_back({w, h});
          }
        std::stable_sort(sizes.begin(), sizes.end(), [](const auto& l, const auto& r) { return l.first * l.second < r.first * r.second; });
        int tries = 0;
        bool made = false;
        for (const auto& [w, h] : sizes) {
          // (the most a section can win: the ratio over by the cube of its sides; one that stays over even so is not tried)
          const double gain = std::pow(w / width, 3) * std::pow(h / depth, 3), ratio = was.ratio.value_or(1);
          if (ratio / gain > 1.0) continue;
          if (++tries > 3) break;
          step(50 + 12 * tries, "断面を上げる案を写しで試しています");
          char id[48], size[64];
          std::snprintf(id, sizeof id, "TIMBER-%.0fx%.0f", w, h);
          std::snprintf(size, sizeof size, "%.0f×%.0f → %.0f×%.0f", width, depth, w, h);
          json commands = json::array();
          if (ofFrame) commands.push_back({{"command", "set_frame_member_sections"}, {"args", {{"members", was.ids}, {"section", id}}}});
          else
            for (const auto& one : was.ids) commands.push_back({{"command", "change_member"}, {"args", {{"id", one}, {"width", w}, {"depth", h}}}});
          if ((made = tried({{"kind", "section"}, {"title", "柱の断面を上げる（" + std::string(size) + "）"}, {"commands", commands}}))) break;
          if (lastWhy == fixedWords(was.group)) break;
        }
        if (!made) told("断面を上げる：" + (tries == 0 ? "用意のある断面では足りません" : lastWhy), "posts");
      }
    } else if (was.group == "wall") {
      const bool alongX = was.place.find("・X ") != std::string::npos;
      const int storey = std::atoi(was.storey.c_str());
      if (over("wall_lines")) {
        std::string why = existing(
            [&](const json& p) {
              if ((p.at("kind") != "bearing_wall" && p.at("kind") != "set") || p.value("storey", 0) != storey || p.value("direction", std::string()) != (alongX ? "X" : "Y")) return json::array();
              json walls = json::array();
              for (const auto& c : p.contains("commands") ? p.at("commands") : json::array({p.at("command")})) walls.push_back(c.at("args"));
              return json::array({{{"command", "add_bearing_walls"}, {"args", {{"walls", walls}}}}});
            },
            "壁量計算と四分割法では足りているので、既にある案に当たる物がありません。ツール › 木造 › 耐力壁を入れる... で、この階のこの向きに壁を足すか、倍率の大きい壁に替えます", was.place.substr(0, was.place.find(' ')));
        if (!why.empty()) why = moreWalls(was.place.substr(0, was.place.find(' ')), storey, alongX);
        if (!why.empty()) told("耐力壁：" + why, "wall_lines");
      }
      if (over("joints")) told("両端の柱の金物・筋かいの端の金物：見る物を「柱」にして、その柱から直し案を出すか、柱のプロパティの「柱頭・柱脚の金物」で替えます", "joints");
    } else {
      if (over("foundation_beams")) foundationBeamFixes(m, chain, was, [&](json p) { return tried(std::move(p)); }, [&] { return lastWhy; }, told, step);
      if (over("pressure") || over("ground")) told("接地圧と転倒：底盤を広げる案・地盤を改良する案は、まだ作れません。ツール › 基礎 で底盤の広さを、「地盤・鉄筋・コンクリートの許容応力度と接地圧」で地盤の値を確かめます", over("pressure") ? "pressure" : "ground");
      if (over("sill")) told("土台とアンカーボルト：ボルトを足す案は、まだ作れません。「土台とアンカーボルトの検定」で、ボルトの太さ・定着・座金と、足りない通りを確かめます", "sill");
      if (over("posts")) told("土台へのめり込み：見る物を「柱」にして、上に載る柱の断面を上げる案を出します。土台の材を替える時は「土台とアンカーボルトの検定」", "posts");
    }
    nearer();
    step(100, "終わりました");
    return out;
  }

  // ---- a column under the span that is over: the free crossings on it, from the middle outward
  std::optional<doc::BeamSpanForces> wide;  // the longest span that carries something
  for (const auto& s : doc::beamSpanForces(d, std::nullopt))
    if (std::any_of(s.pieces.begin(), s.pieces.end(), [&](const auto& id) { return std::find(was.ids.begin(), was.ids.end(), id) != was.ids.end(); }) && (!wide || s.spanMm > wide->spanMm)) wide = s;
  if (wide) {
    step(20, "途中に柱を立てる案を写しで試しています");
    const auto end = [&](double at) { return wide->alongX ? std::pair<double, double>(at, wide->lineMm) : std::pair<double, double>(wide->lineMm, at); };
    std::vector<std::pair<double, json>> crossings;
    const json all = freeFrameCrossings(m, end(wide->fromMm), end(wide->toMm), wide->topMm);
    for (const auto& c : all) crossings.push_back({std::abs(c.at("along_mm").get<double>() - (wide->toMm - wide->fromMm) / 2), c});
    std::stable_sort(crossings.begin(), crossings.end(), [](const auto& l, const auto& r) { return l.first < r.first; });
    int tries = 0, made = 0;
    for (const auto& [off, c] : crossings) {
      if (made >= 1 || ++tries > 2) break;
      const std::string name = c.at("at");
      const int storey = c.at("storey");
      made += tried({{"kind", "column"}, {"title", "途中に柱を立てる（" + std::to_string(storey) + "階 " + name + "）"},
                     {"commands", json::array({{{"command", "add_frame_column"}, {"args", {{"at", name}, {"storey", storey}, {"on_modified", "preserve"}}}}})}});
    }
    if (!made) told("途中の柱：" + (crossings.empty() ? "支えの間に、柱を立てられる通り芯の交点がありません" : lastWhy));
  }

  // ---- a deeper section of the same width
  if (static_cast<int>(out["proposals"].size()) < most) {
    step(60, "せいを上げる案を写しで試しています");
    double width = 0, depth = 0;
    for (const auto& s : doc::beamSpanForces(d, std::nullopt))
      if (s.id == was.id || std::find(s.pieces.begin(), s.pieces.end(), was.id) != s.pieces.end()) width = s.widthMm, depth = s.depthMm;
    std::vector<double> depths;
    for (double h = std::floor(depth / 30) * 30 + 30; h <= 450 + 1e-6; h += 30) {
      char id[48];
      std::snprintf(id, sizeof id, "TIMBER-%.0fx%.0f", width, h);
      if (h > depth + 1 && (!ofFrame || findSection(id))) depths.push_back(h);
    }
    int tries = 0;
    bool made = false;
    for (const double h : depths) {
      const bool enough = std::all_of(was.findings.begin(), was.findings.end(), [&](const auto& f) { return !f.ratio || *f.ratio * std::pow(depth / h, powerOf(f.what)) <= 1.0; });
      if (!enough) continue;
      if (++tries > 3) break;
      char id[48], size[48];
      std::snprintf(id, sizeof id, "TIMBER-%.0fx%.0f", width, h);
      std::snprintf(size, sizeof size, "%.0f×%.0f → %.0f×%.0f", width, depth, width, h);
      json commands = json::array();
      if (ofFrame) commands.push_back({{"command", "set_frame_member_sections"}, {"args", {{"members", was.ids}, {"section", id}}}});
      else
        for (const auto& one : was.ids) commands.push_back({{"command", "change_member"}, {"args", {{"id", one}, {"depth", h}}}});
      if (lastWhy == fixedWords(was.group) || lastWhy.find("断面が効きません") != std::string::npos) break;
      if ((made = tried({{"kind", "section"}, {"title", "梁のせいを上げる（" + std::string(size) + "）"}, {"commands", commands}}))) break;
    }
    if (!made) told("せいを上げる：" + (tries == 0 ? "幅が同じ、用意のある断面では足りません" : lastWhy));
  }
  nearer();
  step(100, "終わりました");
  return out;
}
}  // namespace sbr::construction
