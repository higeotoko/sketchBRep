// See WoodJoints.h.
#include "sbr/doc/WoodJoints.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "sbr/FrameJoints.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StandardSpecs.h"
#include "sbr/doc/WoodJointPlaces.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr char kKey[] = "wood_joints";
bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }
bool ends(const std::string& s, const char* tail) {
  const std::string t = tail;
  return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0;
}
std::size_t letters(const std::string& s) {
  return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }));
}
std::string figure(double v) {
  char out[32];
  std::snprintf(out, sizeof out, "%g", std::round(v * 100) / 100);
  return out;
}
std::optional<double> numberOf(const std::string& s) {
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  return s.empty() || end != s.c_str() + s.size() || !std::isfinite(v) ? std::nullopt : std::optional<double>(v);
}
std::string trimmed(const std::string& s) {
  const auto from = s.find_first_not_of(" \t");
  return from == std::string::npos ? std::string() : s.substr(from, s.find_last_not_of(" \t") - from + 1);
}
// The forms words tell of; a hardware's own way counts as one.
std::vector<const char*> formsIn(const std::string& words, bool splice) {
  using Form = std::pair<const char*, std::vector<const char*>>;  // as it is told, as it is written
  static const std::vector<Form> splices{{"鎌継ぎ", {"鎌継", "かま継"}}, {"蟻継ぎ", {"蟻継", "あり継"}}, {"追掛け", {"追掛", "追っ掛"}}, {"台持ち", {"台持"}}, {"金物", {"金物工法"}}},
      seats{{"蟻掛け", {"蟻掛", "あり掛"}}, {"大入れ", {"大入"}}, {"金物", {"受け金物", "金物工法"}}};
  std::vector<const char*> out;
  for (const auto& [name, ways] : splice ? splices : seats)
    if (std::any_of(ways.begin(), ways.end(), [&](const char* w) { return has(words, w); })) out.push_back(name);
  return out;
}
bool isSplice(const std::string& group) { return group == "sill_splice" || group == "beam_splice"; }
// The kind chosen for the whole of the group's members (set_frame_joints), "" none.
std::string ofRoles(const Document& document, const std::string& group) {
  if (!isSplice(group) || document.settings().frameJoints.empty()) return {};
  const json input = construction::frameJointsInput(document);
  if (!input.is_object() || !input.contains("roles") || !input.at("roles").is_object()) return {};
  const json specs = construction::jointSpecs(document);
  std::vector<std::string> names;
  const std::vector<std::string> roles = group == "sill_splice" ? std::vector<std::string>{"sill"} : std::vector<std::string>{"floor_girder", "rim_beam", "floor_beam", "eave_beam", "roof_beam"};
  for (const std::string& role : roles) {
    if (!input.at("roles").contains(role) || !input.at("roles").at(role).is_object()) continue;
    const std::string id = input.at("roles").at(role).value("spec", std::string());
    for (const json& e : specs)
      if (e.value("id", std::string()) == id && e.value("use", std::string()) == "splice")
        if (std::string name = e.value("name", std::string()); std::find(names.begin(), names.end(), name) == names.end()) names.push_back(std::move(name));
  }
  std::string out;
  for (const std::string& n : names) out += (out.empty() ? "" : "・") + n;
  return out;
}
bool ofKind(const WoodJointField& f, const std::string& kind) {
  const bool bow = woodJointBow(kind), tail = woodJointTail(kind, isSplice(f.group)), housed = has(kind, "大入"), tenon = has(kind, "ほぞ"), lapped = woodJointLapped(kind);
  if (ends(f.key, "_kind")) return true;
  if (ends(f.key, "_neck") || ends(f.key, "_head")) return bow;
  if (isSplice(f.group) && (ends(f.key, "_seat") || ends(f.key, "_depth"))) return bow || tail;
  if (ends(f.key, "_upper")) return bow || tail || lapped;
  if (isSplice(f.group) && (ends(f.key, "_lap") || ends(f.key, "_pin"))) return lapped;
  if (has(f.key, "_tail")) return tail;
  if (ends(f.key, "_waist_depth")) return tail || housed;
  if (ends(f.key, "_housing")) return housed;
  if (f.group == "through") return tenon;
  return true;
}
}  // namespace

bool woodJointBow(const std::string& words) { return has(words, "鎌継") || has(words, "かま継"); }
bool woodJointTail(const std::string& words, bool splice) { return splice ? has(words, "蟻継") || has(words, "あり継") : has(words, "蟻掛") || has(words, "あり掛"); }

bool woodJointLapped(const std::string& words) { return has(words, "追掛") || has(words, "追っ掛") || has(words, "台持"); }
bool woodJointFormTold(const std::string& words, bool splice) { return !formsIn(words, splice).empty(); }
bool woodJointFormsDiffer(const std::string& a, const std::string& b, bool splice) {
  const auto mine = formsIn(a, splice), theirs = formsIn(b, splice);
  return !mine.empty() && !theirs.empty() && std::none_of(mine.begin(), mine.end(), [&](const char* m) { return std::find(theirs.begin(), theirs.end(), m) != theirs.end(); });
}
bool woodJointFieldOf(const WoodJointField& field, const std::string& kind) { return ofKind(field, kind); }
std::size_t woodJointLetters(const std::string& words) { return letters(words); }
Result<std::string> woodJointValue(const WoodJointField& f, const std::string& given) {
  std::string v = trimmed(given);
  if (v.empty()) return v;
  const std::string name = std::string(woodJointGroupLabel(f.group)) + "：" + f.label;
  if (f.number) {
    const auto n = numberOf(v);
    if (!n || *n < f.least || *n > f.most) return Result<std::string>::failure("「" + name + "」は " + figure(f.least) + "〜" + figure(f.most) + " mm の数です");
    return figure(*n);
  }
  if (v.find_first_of("\r\n") != std::string::npos || letters(v) > 60) return Result<std::string>::failure("「" + name + "」は 1 行、60 字までです");
  return v;
}

const std::vector<WoodJointGroup>& woodJointGroups() {
  static const std::vector<WoodJointGroup> groups = {{"post", "柱・束のほぞ"}, {"sill_splice", "土台の継手"}, {"beam_splice", "梁・桁の継手"}, {"beam_end", "梁の端の仕口（受け材の梁）"}, {"through", "胴差・梁の端の仕口（通し柱）"}};
  return groups;
}
const char* woodJointGroupLabel(const std::string& group) {
  for (const WoodJointGroup& g : woodJointGroups())
    if (group == g.key) return g.label;
  return "";
}

const std::vector<WoodJointField>& woodJointFields() {
  static const std::vector<WoodJointField> fields = [] {
    const std::vector<std::string> splices = {"腰掛け鎌継ぎ", "腰掛け蟻継ぎ", "追掛け大栓継ぎ", "台持ち継ぎ"};
    std::vector<WoodJointField> out = {
        {"post", "post_tenon", "短ほぞの長さ", "短ほぞの長さ", true, 20, 150, "横架材に入る長さ"},
        {"post", "post_long_tenon", "長ほぞの長さ", "長ほぞの長さ", true, 60, 240, "込み栓で留める柱の、横架材に入る長さ"},
        {"post", "post_tenon_thickness", "ほぞの厚さ", "ほぞの厚さ", true, 15, 60, "横架材の幅の向き"},
        {"post", "post_tenon_width", "ほぞの幅", "ほぞの幅", true, 30, 200, "横架材の長さの向き"},
        {"post", "post_dowel", "込み栓の形と太さ", "込み栓", false, 0, 0, "「18 角」「18 丸」のように、太さと角・丸で"},
    };
    for (const char* g : {"sill_splice", "beam_splice"}) {
      const std::string at = std::string(g) + "_";
      out.push_back({g, at + "kind", "種類", "", false, 0, 0, "形の名前で", splices});
      out.push_back({g, at + "neck", "鎌の首の長さ", "首", true, 20, 200, "腰掛けの面から頭まで"});
      out.push_back({g, at + "head", "鎌の頭の長さ", "頭", true, 20, 200, "頭の付け根から先まで"});
      out.push_back({g, at + "tail", "蟻の長さ", "蟻", true, 10, 150, "腰掛けの面から先まで"});
      out.push_back({g, at + "seat", "腰掛けの長さ", "腰掛け", true, 5, 100, "下木に載る長さ"});
      out.push_back({g, at + "depth", "鎌・蟻のせい", "せいは", false, 0, 0, "「男木のせいの 2/3 程度」か、mm の数で"});
      out.push_back({g, at + "lap", "追掛け・台持ちの重ねの長さ", "重ね", true, 100, 1500, "上木と下木が重なる長さ"});
      out.push_back({g, at + "pin", "大栓・だぼの形と太さと本数", "大栓・だぼは", false, 0, 0, "「15 角 2 本」のように、太さと角・丸、本数で"});
    }
    out.push_back({"beam_splice", "beam_splice_upper", "上木と下木の別", "上木は", false, 0, 0, "どちらの側を上木にするかの決まり"});
    out.push_back({"beam_end", "beam_end_kind", "種類", "", false, 0, 0, "形の名前で", {"大入れ蟻掛け", "大入れ", "蟻掛け", "梁受け金物"}});
    out.push_back({"beam_end", "beam_end_housing", "大入れの深さ", "大入れ", true, 5, 60, "受ける梁の面から"});
    out.push_back({"beam_end", "beam_end_tail", "蟻の長さ", "蟻", true, 10, 100, "大入れの底から先まで"});
    out.push_back({"beam_end", "beam_end_tail_width", "蟻の幅", "蟻の幅", true, 20, 200, "先の広い所で"});
    out.push_back({"beam_end", "beam_end_waist_depth", "大入れ（腰）のせい", "腰のせいは", false, 0, 0, "梁のせいからの式か、mm の数で"});
    out.push_back({"beam_end", "beam_end_tail_depth", "蟻のせい", "蟻のせいは", false, 0, 0, "式か、mm の数で"});
    out.push_back({"through", "through_kind", "種類", "", false, 0, 0, "形の名前で", {"大入れ短ほぞ差し", "大入れ", "傾ぎ大入れ短ほぞ差し", "梁受け金物"}});
    out.push_back({"through", "through_housing", "大入れの深さ", "大入れ", true, 5, 60, "通し柱の面から"});
    out.push_back({"through", "through_tenon", "ほぞの出", "ほぞの出", true, 10, 150, "大入れの底から先まで"});
    out.push_back({"through", "through_tenon_width", "ほぞの厚さ", "ほぞの厚さ", true, 15, 80, "梁の幅の向き"});
    return out;
  }();
  return fields;
}
const WoodJointField* woodJointField(const std::string& key) {
  const auto& all = woodJointFields();
  const auto it = std::find_if(all.begin(), all.end(), [&](const WoodJointField& f) { return f.key == key; });
  return it == all.end() ? nullptr : &*it;
}

std::string WoodJoints::words(const std::string& key) const {
  const auto it = values.find(key);
  return it == values.end() ? std::string() : it->second;
}
std::optional<double> WoodJoints::number(const std::string& key) const { return numberOf(words(key)); }
std::string WoodJoints::line(const std::string& group) const {
  std::string out;
  for (const WoodJointField& f : woodJointFields())
    if (const std::string v = words(f.key); f.group == group && !v.empty()) out += (out.empty() ? "" : "・") + (f.brief.empty() ? v : f.brief + " " + v);
  return out.empty() ? out : woodJointGroupLabel(group) + ("：" + out);
}

WoodJoints woodJointsOf(const Document& document) {
  WoodJoints out;
  const std::string& kept = document.settings().projectOutline;
  if (!has(kept, kKey)) return out;
  const json all = json::parse(kept, nullptr, false);
  if (!all.is_object() || !all.contains(kKey) || !all.at(kKey).is_object()) return out;
  const json& mine = all.at(kKey);
  for (const auto& [name, into] : {std::pair{"values", &out.values}, std::pair{"sources", &out.sources}})
    if (mine.contains(name) && mine.at(name).is_object())
      for (const auto& [key, v] : mine.at(name).items())
        if (v.is_string()) (*into)[key] = v.get<std::string>();
  return out;
}

Status setWoodJoints(Modeler& modeler, const WoodJoints& joints, const std::set<std::string>& standard) {
  json values = json::object(), sources = json::object();
  for (const auto& [group, given] : joints.sources) {
    const std::string label = woodJointGroupLabel(group), words = trimmed(given);
    if (label.empty()) return Status::failure("継手・仕口に「" + group + "」という所はありません");
    if (words.find_first_of("\r\n") != std::string::npos || letters(words) > 100) return Status::failure("「" + label + "」の根拠は 1 行、100 字までです");
    if (!words.empty()) sources[group] = words;
  }
  std::map<std::string, std::string> marked;
  for (const StandardMark& m : standardMarks(modeler.document())) marked[m.field] = m.value;
  for (const auto& [key, given] : joints.values) {
    const WoodJointField* f = woodJointField(key);
    if (!f) return Status::failure("継手・仕口に「" + key + "」という項目はありません");
    const auto fine = woodJointValue(*f, given);
    if (!fine) return Status::failure(fine.error());
    const std::string v = *fine;
    if (v.empty()) continue;
    const std::string name = std::string(woodJointGroupLabel(f->group)) + "：" + f->label;
    const auto mark = marked.find(std::string(kKey) + "." + key);
    if (!sources.contains(f->group) && !standard.count(key) && !(mark != marked.end() && mark->second == v))
      return Status::failure("「" + name + "」には、「" + woodJointGroupLabel(f->group) + "」の根拠（だれが決めたか、プレカット工場の加工図・仕様書の名前と版など）も入れます");
    values[key] = v;
  }
  json all = json::object();
  if (const json before = json::parse(modeler.document().settings().projectOutline, nullptr, false);  // lane jointsize1: those of single places stay
      before.is_object() && before.contains(kKey) && before.at(kKey).is_object() && before.at(kKey).contains("places"))
    all["places"] = before.at(kKey).at("places");
  if (!values.empty()) all["values"] = std::move(values);
  if (!sources.empty()) all["sources"] = std::move(sources);
  return modeler.setProjectOutlineData(kKey, all.dump(), "", "", "Timber Joints");
}

WoodJointKind woodJointKind(const Document& document, const std::string& group) {
  WoodJointKind out;
  const bool splice = isSplice(group);
  const std::string given = woodJointsOf(document).words(group + "_kind"), roles = ofRoles(document, group), specs = structuralSpecsOf(document).joints;
  if (group == "post") return out;
  if (!given.empty()) out.words = given, out.from = "given";
  else if (!roles.empty()) out.words = roles, out.from = "members";
  else if (!formsIn(specs, splice).empty()) out.words = specs, out.from = "specs";
  if (out.words.empty() || out.from == "specs") return out;
  // Told only when the other names a form, and none of them is this one's.
  const auto differs = [&](const std::string& other) { return woodJointFormsDiffer(out.words, other, splice); };
  if (out.from == "given" && differs(roles)) out.conflict = "部材に選んだ継手は「" + roles + "」";
  if (differs(specs)) out.conflict += (out.conflict.empty() ? "" : "、") + std::string("構造の仕様は「") + specs + "」";
  return out;
}

bool woodJointAsked(const Document& document, const std::string& key) {
  const WoodJointField* f = woodJointField(key);
  return f && woodJointsOf(document).words(key).empty() && ofKind(*f, woodJointKind(document, f->group).words);
}

std::string openJointForms(const Document& document) {
  const std::string joints = structuralSpecsOf(document).joints;
  const WoodJointKind sill = woodJointKind(document, "sill_splice"), end = woodJointKind(document, "beam_end");
  const std::string splice = sill.words.empty() ? joints : sill.words, seated = end.words.empty() ? joints : end.words;
  std::string out;
  const auto open = [&](const char* words) { out += (out.empty() ? "" : "・") + std::string(words); };
  // Lane jointsize1: of any splice there is, a beam's too; without one, the sills' as given.
  const std::vector<WoodJointPlace> places = woodJointPlaces(document);
  if (places.empty() ? sill.from != "given" && !woodJointBow(splice) && !woodJointTail(splice, true) : std::any_of(places.begin(), places.end(), [](const WoodJointPlace& p) { return p.kind.words.empty(); }))
    open("継手の形");
  if (end.from != "given" && seated.find("大入") == std::string::npos) open("仕口の形");
  else if (woodJointAsked(document, "beam_end_housing")) open("大入れの寸法");
  return out;
}
JointFormWords jointFormWords(const Document& document) {
  const std::string joints = structuralSpecsOf(document).joints, open = openJointForms(document);
  if (joints.empty()) {  // docs/lanes/codereview18.md: what is given by joint (set_frame_joints, the timbers' own) is given
    const WoodJointKind sill = woodJointKind(document, "sill_splice"), beam = woodJointKind(document, "beam_splice"), end = woodJointKind(document, "beam_end");
    std::string words = sill.words.empty() ? std::string() : "継手 " + sill.words;
    if (!beam.words.empty() && beam.words != sill.words) words += (words.empty() ? "梁の継手 " : "（梁は ") + beam.words + (words.empty() ? "" : "）");  // lane jointsize1
    if (!end.words.empty()) words += (words.empty() ? "" : "、") + ("仕口 " + end.words);
    if (words.empty()) return {"未入力", "未入力"};
    return {words + (open.empty() ? std::string() : "。未入力：" + open), open.empty() ? "入力済み" : "未入力"};
  }
  return {joints + (open.empty() ? std::string() : "。未入力：" + open), open.empty() ? "入力済み" : "未入力"};
}
bool woodJointSizesOpen(const Document& document, const std::string& group, const std::string& words) {
  const WoodJoints joints = woodJointsOf(document);
  return std::any_of(woodJointFields().begin(), woodJointFields().end(), [&](const WoodJointField& f) {
    return f.group == group && !ends(f.key, "_kind") && !ends(f.key, "_upper") && ofKind(f, words) && joints.words(f.key).empty();
  });
}

std::optional<double> woodJointDepth(const std::string& words, double member) {
  if (const auto whole = numberOf(words)) return *whole > 0 && *whole < member ? whole : std::nullopt;
  const auto slash = words.find('/');
  if (slash == std::string::npos || slash == 0 || slash + 1 >= words.size()) return std::nullopt;
  const auto digit = [](char c) { return c >= '0' && c <= '9'; };
  std::size_t from = slash, to = slash + 1;
  while (from > 0 && digit(words[from - 1])) --from;
  while (to < words.size() && digit(words[to])) ++to;
  const auto a = numberOf(words.substr(from, slash - from)), b = numberOf(words.substr(slash + 1, to - slash - 1));
  return a && b && *a > 0 && *b > *a ? std::optional<double>(member * *a / *b) : std::nullopt;
}

void addWoodJointRows(const Document& document, draw::Table& table) {
  if (table.headers.size() != 4) return;
  const WoodJoints joints = woodJointsOf(document);
  const std::vector<WoodJointPlace> places = woodJointPlaces(document);
  const auto told = [](const WoodJointPlace& p) { return p.kind.from == "place" || p.kind.from == "member" || p.kind.from == "members" || !p.own.values.empty(); };
  if (joints.values.empty() && std::none_of(places.begin(), places.end(), told)) return;  // (the row of 令第47条 says 未入力)
  std::string sources, standards;
  const auto by = [&](const std::string& what, const std::string& source) { sources += (sources.empty() ? "" : "、") + what + "＝" + source; };
  for (const WoodJointGroup& g : woodJointGroups()) {
    const std::string line = joints.line(g.key), label = g.label, head = label + "：";
    std::string open;
    const auto row = [&](const std::string& name, const std::string& content, const std::string& conflict) {
      table.rows.push_back({name, content + (open.empty() ? "" : "。未入力：" + open) + (conflict.empty() ? "" : "。要確認：" + conflict + "で、種類が違います"), "令第47条",
                            !conflict.empty() ? "要確認" : open.empty() ? "入力済み" : "未入力"});
    };
    const auto alike = woodJointsAlike(places, g.key);
    if (alike.empty()) {  // no such splice in the model, or not one: the building's alone
      if (line.empty()) continue;
      const WoodJointKind kind = woodJointKind(document, g.key);
      std::string content = line.substr(head.size());
      if (kind.from == "members") content = kind.words + "（部材に選んだ継手）・" + content;
      for (const WoodJointField& f : woodJointFields())
        if (f.group == g.key && woodJointAsked(document, f.key) && !(ends(f.key, "_kind") && !kind.words.empty())) open += (open.empty() ? "" : "・") + f.label;
      row(label, content, kind.conflict);
    } else {
      // Lane jointsize1: each way they are cut, with its places: the same counts as the plans' and the figures'.
      if (line.empty() && std::none_of(places.begin(), places.end(), [&](const WoodJointPlace& p) { return p.group == g.key && told(p); })) continue;
      std::size_t all = 0;
      for (const WoodJointAlike& a : alike) all += a.at.size();
      for (const WoodJointAlike& a : alike) {
        const WoodJointPlace& p = places[a.at[0]];
        open.clear();
        if (p.kind.words.empty()) open = "種類";
        for (const std::string& l : p.open) open += (open.empty() ? "" : "・") + l;
        if (std::string(g.key) == "beam_splice" && !p.kind.words.empty() && p.joints.words("beam_splice_upper").empty() && woodJointFieldOf(*woodJointField("beam_splice_upper"), p.kind.words))
          open += (open.empty() ? "" : "・") + std::string(woodJointField("beam_splice_upper")->label);
        std::string content = p.words();
        if (content.empty()) content = p.kind.from == "specs" ? "構造の仕様「継手・仕口の構造方法」による" : "まだ決めていない";
        content += alike.size() == 1 ? "（" + std::to_string(all) + " か所）" : "（" + std::to_string(all) + " か所のうち " + std::to_string(a.at.size()) + " か所" + (&a == &alike[0] ? "" : "：" + woodJointPlacesWords(places, a.at)) + "）";
        row(label, content, p.kind.conflict);
      }
      std::map<std::string, std::vector<std::size_t>> own;  // a source of single places -> them
      for (std::size_t k = 0; k < places.size(); ++k) {
        if (places[k].group != g.key) continue;
        const WoodJointOwn& o = places[k].own;
        if (!o.source.empty() && std::any_of(o.values.begin(), o.values.end(), [&](const auto& v) { return !o.marks.count(v.first); })) own[o.source].push_back(k);
      }
      for (const auto& [source, at] : own) by(label + "（場所ごとに変えた " + std::to_string(at.size()) + " か所）", source);
      const std::string marks = woodJointPlacesStandards(places, g.key);
      if (!marks.empty()) standards += (standards.empty() ? "" : "、") + marks;
    }
    if (const auto s = joints.sources.find(g.key); s != joints.sources.end() && !line.empty()) by(label, s->second);
  }
  table.notes.push_back("継手・仕口の寸法は mm。" + (sources.empty() ? std::string() : "人が入れた値の根拠：" + sources + "。") + "このソフトは、継手・仕口の強さを確かめていません。");
  if (!standards.empty()) table.notes.push_back("場所ごとに標準の仕様から入れた値：" + standards + "。");
  if (const auto gone = woodJointPlacesGone(document); !gone.empty())
    table.notes.push_back("要確認：場所ごとに入れた継手の寸法のうち " + std::to_string(gone.size()) + " 件は、その継手がモデルに無くなりました（架構を作り直した時など）。図には出ていません。");
}

json woodJointsJson(const Document& document) {
  const WoodJoints joints = woodJointsOf(document);
  json groups = json::array();
  for (const WoodJointGroup& g : woodJointGroups()) {
    json j = {{"key", g.key}, {"label", g.label}, {"source", joints.sources.count(g.key) ? joints.sources.at(g.key) : std::string()}, {"fields", json::array()}};
    if (const WoodJointKind kind = woodJointKind(document, g.key); !kind.words.empty()) {
      j["kind"] = {{"words", kind.words}, {"from", kind.from}};
      if (!kind.conflict.empty()) j["kind"]["conflict"] = kind.conflict;
    }
    for (const WoodJointField& f : woodJointFields()) {
      if (f.group != g.key) continue;
      json one = {{"key", f.key}, {"label", f.label}, {"value", joints.words(f.key)}, {"hint", f.hint}, {"asked", woodJointAsked(document, f.key)}};
      if (f.number) one["unit"] = "mm", one["range"] = {f.least, f.most};
      if (!f.choices.empty()) one["often"] = f.choices;
      j["fields"].push_back(std::move(one));
    }
    groups.push_back(std::move(j));
  }
  return {{"groups", std::move(groups)}};
}
}  // namespace sbr::doc
