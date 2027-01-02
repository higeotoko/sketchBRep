// Lane stdspec1 (docs/lanes/stdspec1.md). See StandardSpecs.h.
#include "sbr/doc/WoodJoints.h"
#include "sbr/doc/StandardSpecs.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <set>
#include <tuple>

#include <nlohmann/json.hpp>

#include "sbr/doc/BuildUps.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/DetailInputs.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationDeep.h"
#include "sbr/doc/FoundationDeepWork.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SpecInputs.h"
#include "sbr/draw/HardwareShapes.h"
#include "BuildingParts.h"

namespace sbr::embedded {
extern const char* const kStandardSpecs[];
extern const unsigned kStandardSpecs_parts;
}  // namespace sbr::embedded

namespace sbr::doc {
namespace {
using json = nlohmann::json;
constexpr char kKey[] = "standard_specs";
constexpr char kSourceField[] = "structural_specs.source";
constexpr char kLaw[] = "law_minimum";

bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
std::size_t letters(const std::string& s) {
  return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }));
}
void addOnce(std::vector<std::string>& to, const std::string& s) {
  if (!s.empty() && std::find(to.begin(), to.end(), s) == to.end()) to.push_back(s);
}
std::string joined(const std::vector<std::string>& all, const char* between) {
  std::string out;
  for (const std::string& s : all) out += (out.empty() ? "" : between) + s;
  return out;
}
std::string figure(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%g", v);
  return b;
}
std::optional<double> number(const std::string& s) {
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  if (s.empty() || !end || *end != '\0' || !(v > 0) || v > 1e6) return std::nullopt;
  return v;
}
// A field's figure: over 0, or 0 too where the field's own range has it.
std::optional<double> figureFor(const StandardField& field, const std::string& s) {
  const auto v = s == "0" ? std::optional<double>(0.0) : number(s);
  if (!v || (field.most <= 0 && *v <= 0) || (field.most > 0 && (*v < field.least || *v > field.most))) return std::nullopt;
  return v;
}
std::string text(const json& j, const char* key) {
  const auto it = j.is_object() ? j.find(key) : j.end();
  if (!j.is_object() || it == j.end()) return {};
  if (it->is_string()) return it->get<std::string>();
  if (it->is_number()) return figure(it->get<double>());
  return {};
}

// ---- the inputs, by family. A key added to one of these places is an input here too: only a family is code.
struct SpecMember {
  const char* key;
  const char* label;
  std::string StructuralSpecs::* words;
  double StructuralSpecs::* figures;
};
const std::vector<SpecMember>& specMembers() {
  using S = StructuralSpecs;
  static const std::vector<SpecMember> members = {
      {"roofing", "屋根ふき材", &S::roofing, nullptr},
      {"frame_method", "軸組の構造方法", &S::frameMethod, nullptr},
      {"joints", "継手・仕口", &S::joints, nullptr},
      {"wall_base", "外壁の軸組の下地（腐りやすい部分）", &S::wallBase, nullptr},
      {"decay", "防腐・防蟻", &S::decay, nullptr},
      {"source", "資料", &S::source, nullptr},
      {"underfloor_vent", "床下の換気", &S::underfloorVent, nullptr},
      {"vent_spacing_mm", "床下の換気孔の間隔", nullptr, &S::ventSpacingMm},
      {"vent_area_cm2", "床下の換気孔の面積", nullptr, &S::ventAreaCm2},
      {"packing_cm2_per_m", "基礎パッキンの有効換気面積", nullptr, &S::packingCm2PerM},
      {"rafter_tie", "垂木と軒桁の留め付け", &S::rafterTie, nullptr},
      {"water_heater", "給湯設備の転倒防止", &S::waterHeater, nullptr},
      {"supply_pipe", "給水・給湯管の材料", &S::supplyPipe, nullptr},
      {"drain_pipe", "排水管・桝の材料、勾配", &S::drainPipe, nullptr},
      {"floor_nailing", "床下地合板のくぎと間隔", &S::floorNailing, nullptr},
      {"beam_notch", "横架材の欠き込み", &S::beamNotch, nullptr},
      {"brace_notch", "筋かいの欠き込み", &S::braceNotch, nullptr},
      {"floor_bracing", "床組・小屋ばり組・小屋組の振れ止め", &S::floorBracing, nullptr},
      {"column_notch", "柱の欠き取り", &S::columnNotch, nullptr},
      {"other_column_joint", "耐力壁の付かない柱の留め付け", &S::otherColumnJoint, nullptr},
      {"attic_vent", "小屋裏換気", &S::atticVent, nullptr},
  };
  return members;
}
struct RebarNumber {
  const char *key, *label, *before, *after;  // before, after: as the drawings write the figure
  bool words;
};
const std::vector<RebarNumber>& rebarNumbers() {
  static const std::vector<RebarNumber> list = {
      {"grade", "基礎の鉄筋の種類", "（", "）", true},
      {"concrete_fc", "基礎のコンクリートの設計基準強度", "設計基準強度 ", " N/mm²", false},
      {"slump", "基礎のコンクリートのスランプ", "スランプ ", " cm", false},
      {"cover_stem", "基礎の立上りのかぶり厚さ", "立上り ", " mm", false},
      {"cover_base", "基礎の底盤のかぶり厚さ", "底盤 ", " mm", false},
      {"lap", "基礎の鉄筋の継手の重ね長さ", "鉄筋の径の ", " 倍", false},
      {"anchorage", "基礎の鉄筋の定着の長さ", "鉄筋の径の ", " 倍", false},
      {"bend", "基礎の鉄筋の曲げの内法", "鉄筋の径の ", " 倍", false},
      {"hook_tail", "基礎の鉄筋のフックの余長", "鉄筋の径の ", " 倍", false},
  };
  return list;
}
// Lane stdspec2: what one 人通口 is reinforced with (inputs.passages[].reinforcement), and the digging of the places dug down
// (inputs.deep_work).
constexpr char kPassage[] = "foundation_passage", kDeep[] = "foundation_deep", kDetail[] = "detail", kWood[] = "wood_joints";
struct PlanValue {
  const char *key, *label, *unit, *paper;
  bool words;
  double most;            // of a number, from 0
  const char* times;      // the bar whose size a row's figure is times of
};
const std::vector<PlanValue>& passageValues() {
  static const std::vector<PlanValue> list = {
      {"bar", "人通口の上下の横筋", "", "横筋 ", true, 0, nullptr},
      {"extend", "人通口の横筋の延ばし（片側）", " mm", "開口の両側へ ", false, 5000, "bar"},
      {"diagonal", "人通口の斜め筋", "", "斜め筋 ", true, 0, nullptr},
      {"anchorage", "人通口の斜め筋の定着", " mm", "定着 ", false, 5000, "diagonal"},
  };
  return list;
}
const std::vector<PlanValue>& deepValues() {
  static const std::vector<PlanValue> list = {
      {"work_space_mm", "掘り下げた所の余掘りの幅", " mm", "余掘りの幅 ", false, 3000, nullptr},
      {"bank", "掘り下げた所の法の勾配", "", "法 1：", false, 5, nullptr},
  };
  return list;
}
std::vector<std::string> split(const std::string& words, const std::string& at) {
  std::vector<std::string> out;
  for (std::size_t from = 0;;) {
    const auto to = words.find(at, from);
    out.push_back(words.substr(from, to == std::string::npos ? to : to - from));
    if (to == std::string::npos) return out;
    from = to + at.size();
  }
}
bool ofFamily(const std::string& field, const char* family) { return field.rfind(std::string(family) + ".", 0) == 0; }
std::string baseOf(const std::string& field) { return field.substr(0, field.find('#')); }
ObjectId objectOf(const std::string& field) {
  const auto at = field.find('#');
  return at == std::string::npos ? ObjectId() : field.substr(at + 1);
}
std::string keyOf(const std::string& field) {
  const std::string base = baseOf(field);
  return base.substr((ofFamily(field, kDetail) ? base.rfind('.') : base.find('.')) + 1);
}

struct PlanOf {
  ObjectId id;
  json inputs;
};
std::vector<PlanOf> foundationPlans(const Document& document) {
  std::vector<PlanOf> out;
  for (const Object& o : document.objects()) {
    const auto stored = o.attributes.find("foundation_plan");
    if (stored == o.attributes.end()) continue;
    const json plan = json::parse(stored->second, nullptr, false);
    if (!plan.is_object() || !plan.contains("inputs") || !plan.at("inputs").is_object()) continue;
    if (plan.at("inputs").value("type", std::string("strip")) == "pads") continue;
    out.push_back({o.id, plan.at("inputs")});
  }
  return out;
}
json rebarOf(const PlanOf& plan) {
  const auto it = plan.inputs.find("rebar");
  return it != plan.inputs.end() && it->is_object() ? *it : json::object();
}
// The 人通口 given by hand: not those the program adds, nor one in the wall of a step (its bars are the earth pressure's).
bool byHand(const json& passage) { return passage.is_object() && !passage.value("auto", false) && passage.value("from", std::string()) != "step"; }
std::vector<json> passagesOf(const PlanOf& plan) {
  std::vector<json> out;
  if (const auto it = plan.inputs.find("passages"); it != plan.inputs.end() && it->is_array())
    for (const json& p : *it)
      if (byHand(p)) out.push_back(p);
  return out;
}
json partOf(const json& from, const char* key) {
  const auto it = from.find(key);
  return it != from.end() && it->is_object() ? *it : json::object();
}
std::optional<double> diaOf(const json& reinforcement, const char* bar) {
  const auto b = parseRebarBar(text(reinforcement, bar));
  return b ? std::optional<double>(b->dia) : std::nullopt;
}
bool isDug(const Document& document, const ObjectId& plan) {
  const auto dug = deepFoundations(document);
  return std::any_of(dug.begin(), dug.end(), [&](const DeepFoundation& d) { return d.plan == plan; });
}

// The objects with 納まり and the fields each has, once for the document as it is.
struct DetailOf {
  ObjectId id;
  std::string part, label, name;
  std::vector<DetailField> fields;
  bool has(const std::string& key) const { return std::any_of(fields.begin(), fields.end(), [&](const DetailField& f) { return f.key == key; }); }
};
std::vector<DetailOf> detailsOf(const Document& document) {
  return document.kept<std::vector<DetailOf>>("standard_details", [&] {
    std::vector<DetailOf> out;
    for (const Object& o : document.objects())
      if (const DetailPart part = detailPartOf(document, o); part != DetailPart::None)
        out.push_back({o.id, detailPartName(part), detailPartLabel(part), o.name, detailFields(document, o)});
    return out;
  });
}
std::string partOfField(const std::string& field) {  // "detail.balcony.slope#x" -> "balcony"
  const std::string base = baseOf(field);
  const auto from = base.find('.') + 1;
  return base.substr(from, base.rfind('.') - from);
}
std::vector<DetailOf> detailsWith(const Document& document, const std::string& field) {
  std::vector<DetailOf> out;
  const std::string part = partOfField(field), key = keyOf(field), id = objectOf(field);
  for (DetailOf& d : detailsOf(document))
    if (d.part == part && d.has(key) && (id.empty() || d.id == id)) out.push_back(std::move(d));
  return out;
}
std::string detailValue(const Document& document, const ObjectId& id, const std::string& key) {
  const Object* o = document.find(id);
  if (!o) return {};
  const DetailValues all = detailValuesOf(*o);
  const auto v = all.number(key);
  return v ? figure(*v) : all.words(key);
}

// Why nothing can be put in the field now: there is no such thing in the model, or it is not to be changed. "" none.
constexpr char kByHand[] = "基礎の部品が手で直されています。値を入れると基礎を作り直すので、「基礎の配筋・人通口」の窓で、作り直してよいかを決めて入れます";
std::string blocked(const Document& document, const std::string& field) {
  if (ofFamily(field, kDetail)) {
    const auto all = detailsWith(document, field);
    if (all.empty()) return "これを入れる部位が、モデルにありません";
    const std::string id = objectOf(field);
    if (id.empty()) return {};
    const Object* o = document.find(id);
    return o && o->locked ? "「" + o->name + "」はロックされています" : std::string();
  }
  const bool passage = ofFamily(field, kPassage), deep = ofFamily(field, kDeep);
  if (!passage && !deep && !ofFamily(field, "foundation_rebar")) return {};
  using Words = std::map<std::string, std::string>;
  const Words words = document.kept<Words>("standard_foundation_blocks", [&] {
    Words out;
    const auto plans = foundationPlans(document);
    bool dug = false, through = false, changed = false;
    for (const PlanOf& p : plans) {
      dug = dug || isDug(document, p.id), through = through || !passagesOf(p).empty();
      if (const Object* root = document.find(p.id)) changed = changed || foundationChangedByHand(document, *root);
    }
    const std::string hand = changed ? kByHand : "";
    out["rebar"] = plans.empty() ? "入れる基礎の計画がありません" : hand;
    out[kPassage] = plans.empty() ? "入れる基礎の計画がありません" : !through ? "手で入れた人通口がありません" : hand;
    out[kDeep] = plans.empty() ? "入れる基礎の計画がありません" : !dug ? "掘り下げた所がありません" : hand;
    return out;
  });
  return words.at(passage ? kPassage : deep ? kDeep : "rebar");
}

// As a drawing writes the input's value (one that is words: the words).
std::string shown(const std::string& field, const std::string& value) {
  const std::string key = keyOf(field);
  if (ofFamily(field, kPassage))
    for (const PlanValue& v : passageValues())
      if (key == v.key) return v.paper + value;
  if (ofFamily(field, kDeep))
    for (const PlanValue& v : deepValues())
      if (key == v.key) return v.paper + value;
  if (ofFamily(field, kDetail)) {
    if (key == "slope" || key == "doma_slope") return "1/" + value;
    if (key == "bracket_pitch") return "間隔 " + value;
    if (key == "deck_board_thickness") return "厚さ（計） " + value;
  }
  if (ofFamily(field, kWood))
    if (const WoodJointField* f = woodJointField(key); f && !f->brief.empty()) return f->brief + " " + value;
  if (ofFamily(field, "foundation_rebar"))
    for (const RebarNumber& r : rebarNumbers())
      if (key == r.key) return r.before + value + r.after;
  if (ofFamily(field, "structural_specs")) {
    if (key == "underfloor_vent") return value == "vents" ? "換気孔 " : value == "packing" ? "基礎パッキン " : "気密パッキン（";
    if (key == "vent_spacing_mm") return "換気孔 " + value + " mm ごと";
    if (key == "vent_area_cm2") return "・" + value + " cm²";
    if (key == "packing_cm2_per_m") return "有効換気面積 " + value + " cm²/m";
  }
  return value;
}

json marksJson(const Document& document) {
  const std::string& kept = document.settings().projectOutline;
  if (!has(kept, kKey)) return json::object();
  const json all = json::parse(kept, nullptr, false);
  if (!all.is_object() || !all.contains(kKey)) return json::object();
  const json& mine = all.at(kKey);
  return mine.is_object() && mine.contains("fields") && mine.at("fields").is_object() ? mine.at("fields") : json::object();
}
Status keepMarks(Modeler& modeler, json fields) {
  json all = json::object();
  if (!fields.empty()) all["fields"] = std::move(fields);
  return modeler.setProjectOutlineData(kKey, all.dump(), "", "", "Standard Specifications");
}

// Lane stdspec3: where a foundation's input is: each plan, and each 人通口 given by hand (by where it stands: it has no name of its own).
struct PlaceOf {
  std::string id, plan;
  json of;  // what has it: a plan's rebar or deep_work, a 人通口's bars
  std::string value;
  std::string bar;  // the size of the bar a length is times of, "" of another input
};
bool ofPlaces(const std::string& field) { return ofFamily(field, kPassage) || ofFamily(field, kDeep) || ofFamily(field, "foundation_rebar"); }
std::string passagePlace(const std::string& plan, const json& passage) {
  std::string at;
  if (passage.contains("at") && passage.at("at").is_array())
    for (const json& c : passage.at("at"))
      if (c.is_number()) at += (at.empty() ? "@" : ",") + std::to_string(std::llround(c.get<double>()));
  return plan + at;
}
std::vector<PlaceOf> placesOf(const Document& document, const std::string& field) {
  std::vector<PlaceOf> out;
  const std::string key = keyOf(field);
  const char* times = nullptr;
  if (ofFamily(field, kPassage))
    for (const PlanValue& v : passageValues())
      if (key == v.key) times = v.times;
  const auto put = [&](const std::string& id, const std::string& plan, json of) {
    PlaceOf p{id, plan, std::move(of), {}, {}};
    p.value = text(p.of, key.c_str());
    if (times && !p.value.empty()) {
      const auto d = diaOf(p.of, times);
      p.bar = d ? figure(*d) : std::string("?");
    }
    out.push_back(std::move(p));
  };
  for (const PlanOf& p : foundationPlans(document)) {
    if (ofFamily(field, "foundation_rebar")) put(p.id, p.id, rebarOf(p));
    else if (ofFamily(field, kDeep)) {
      if (isDug(document, p.id)) put(p.id, p.id, partOf(p.inputs, "deep_work"));
    } else {
      for (const json& one : passagesOf(p)) put(passagePlace(p.id, one), p.id, partOf(one, "reinforcement"));
    }
  }
  return out;
}
// What is left of a mark: the places that still hold what was put in them, not those a person filled or typed over. Null: nothing. A mark
// from before the places were kept with it says so of all: only the row's own figure is taken for the standard's where they differ.
json liveMark(const Document& document, const std::string& field, const json& mark) {
  const std::string value = text(mark, "value");
  if (value.empty()) return {};
  if (!ofPlaces(field)) return standardFieldValue(document, field) == value ? mark : json();
  const std::vector<PlaceOf> now = placesOf(document, field);
  json places = json::object();
  if (mark.contains("places") && mark.at("places").is_object()) {
    const json& had = mark.at("places");
    std::vector<std::string> seen;
    if (mark.contains("seen") && mark.at("seen").is_array())
      for (const json& s : mark.at("seen"))
        if (s.is_string()) seen.push_back(s.get<std::string>());
    const auto isNow = [&](const std::string& id) { return std::any_of(now.begin(), now.end(), [&](const PlaceOf& p) { return p.id == id; }); };
    for (const PlaceOf& p : now)
      if (had.contains(p.id) && !p.value.empty() && text(had.at(p.id), "value") == p.value) places[p.id] = had.at(p.id);
    // A 人通口 moved: the one gone from its plan is the one that is new there.
    for (const auto& [id, one] : had.items()) {
      const std::string plan = id.substr(0, id.find('@'));
      if (isNow(id) || plan == id) continue;
      const auto gone = std::count_if(seen.begin(), seen.end(), [&](const std::string& s) { return s.rfind(plan + "@", 0) == 0 && !isNow(s); });
      std::vector<const PlaceOf*> fresh;
      for (const PlaceOf& p : now)
        if (p.plan == plan && std::find(seen.begin(), seen.end(), p.id) == seen.end()) fresh.push_back(&p);
      if (gone == 1 && fresh.size() == 1 && fresh[0]->value == text(one, "value")) places[fresh[0]->id] = one;
    }
  } else if (standardFieldValue(document, field) == value) {
    std::string row = text(mark, "put");
    if (row.empty())
      for (const StandardRow& r : standardSpecs().rows)
        if (r.id == text(mark, "row")) row = r.value;
    const bool one = std::all_of(now.begin(), now.end(), [&](const PlaceOf& p) { return p.value == value; });
    const std::vector<std::string> bars = split(text(mark, "bars"), "・");
    for (const PlaceOf& p : now) {
      json put = {{"value", p.value}};
      for (const char* key : {"row", "source", "at", "url", "standing", "when"})
        if (mark.contains(key)) put[key] = mark.at(key);
      bool its = one || (!row.empty() && p.value == row);
      if (!p.bar.empty()) {  // a length that was times a bar of then
        const auto times = number(row);
        for (const std::string& bar : bars)
          if (const auto d = number(bar); times && d && p.value == figure(*times * *d)) its = true, put["bar"] = bar;
        if (!put.contains("bar")) put["bar"] = bars.size() == 1 && !bars[0].empty() ? bars[0] : p.bar;
        if (!its && times && bars.size() == 1 && bars[0].empty())
          if (const auto d = number(p.bar)) its = p.value == figure(*times * *d);
      }
      if (its) places[p.id] = std::move(put);
    }
  }
  if (places.empty()) return {};
  json out = mark;
  std::vector<std::string> values, bars;
  json seen = json::array();
  const json* first = nullptr;
  bool same = false;
  for (const PlaceOf& p : now) {
    seen.push_back(p.id);
    if (!places.contains(p.id)) continue;
    const json& one = places.at(p.id);
    addOnce(values, p.value);
    if (const std::string bar = text(one, "bar"); !bar.empty()) addOnce(bars, bar);
    if (!first) first = &one;
    same = same || text(one, "row") == text(mark, "row");
  }
  if (!same)  // the row told of the whole is one of those still there
    for (const char* key : {"row", "source", "at", "url", "standing", "when"})
      if (first->contains(key)) out[key] = first->at(key);
  std::sort(bars.begin(), bars.end());
  out["value"] = joined(values, "・");
  if (bars.empty()) out.erase("bars");
  else out["bars"] = joined(bars, "・");
  out["places"] = std::move(places), out["seen"] = std::move(seen);
  return out;
}
json liveMarks(const Document& document) {
  json out = json::object();
  const json all = marksJson(document);
  for (const auto& [field, mark] : all.items())
    if (json left = liveMark(document, field, mark); !left.is_null()) out[field] = std::move(left);
  return out;
}

const std::map<std::string, std::string>& factNames() {
  static const std::map<std::string, std::string> names = {
      {"storeys", "階数"}, {"foundation", "基礎の種類"}, {"concrete_fc", "基礎のコンクリートの強度"}, {"rebar_grade", "鉄筋の種類"},
      {"column_mm", "柱の寸法"}, {"underfloor", "床下の換気"}, {"exterior_vented", "外壁の通気層"}, {"balcony", "バルコニー"},
      {"bar_max_mm", "一番太い鉄筋の径"}, {"dig_mm", "掘る深さ（GL と、砕石・捨てコンクリートの厚さ）"},
      {"passage_bar_mm", "人通口の横筋の径"}, {"passage_diagonal_mm", "人通口の斜め筋の径"}};
  return names;
}
std::string factWords(const std::string& value) {
  static const std::map<std::string, std::string> words = {{"strip", "布基礎"}, {"mat", "べた基礎"}, {"vents", "換気孔"}, {"packing", "基礎パッキン"},
                                                           {"airtight", "気密パッキン（基礎断熱）"}, {"yes", "有り"}, {"no", "無し"}};
  const auto it = words.find(value);
  return it == words.end() ? value : it->second;
}
}  // namespace

std::string StandardRow::origin() const { return source + (version.empty() ? "" : " " + version) + (at.empty() ? "" : " " + at); }

std::string standardStandingWords(const std::string& standing) {
  static const std::map<std::string, std::string> words = {{kLaw, "法令の最低"}, {"public_standard", "公的な標準"}, {"association", "団体の標準"},
                                                           {"manufacturer", "製造者"}, {"example", "一例"}};
  const auto it = words.find(standing);
  return it == words.end() ? std::string() : it->second;
}

const std::vector<StandardField>& standardFields() {
  static const std::vector<StandardField> fields = [] {
    std::vector<StandardField> out;
    for (const SpecInputField& f : specInputFields()) out.push_back({"spec_inputs." + f.key, f.item, "特記仕様書の入力", "spec_inputs", "set_spec_inputs", f.key, false});
    for (const SpecMember& m : specMembers())
      out.push_back({std::string("structural_specs.") + m.key, m.label, "構造・材料の入力 › 構造の仕様", "structure:3", "set_structural_specs", m.key, m.figures != nullptr});
    for (const ProjectOutlineField& f : projectOutlineFields())
      if (f.choices.empty() && (f.key.rfind("ext_", 0) == 0 || f.key.rfind("supply_", 0) == 0))
        out.push_back({"outline." + f.key, f.label, "計画概要の項目", "outline", "set_project_outline", f.key, false});
    for (const RebarNumber& r : rebarNumbers())
      out.push_back({std::string("foundation_rebar.") + r.key, r.label, "基礎の配筋・人通口", "foundation_rebar", "generate_foundation", r.key, !r.words});
    for (const auto& [family, list, window, screen] : {std::make_tuple(kPassage, &passageValues(), "基礎の配筋・人通口", "foundation_rebar"),
                                                       std::make_tuple(kDeep, &deepValues(), "基礎の配筋・人通口（掘り下げた所）", "foundation_deep")})
      for (const PlanValue& v : *list) {
        StandardField f{std::string(family) + "." + v.key, v.label, window, screen, "generate_foundation", v.key, !v.words};
        f.most = v.most;
        out.push_back(std::move(f));
      }
    for (const WoodJointField& w : woodJointFields()) {  // lane stdspec3
      StandardField f{std::string(kWood) + "." + w.key, std::string(woodJointGroupLabel(w.group)) + "：" + w.label, "構造・材料の入力 › 継手・仕口", "structure:10", "set_wood_joints", w.key, w.number};
      f.least = w.least, f.most = w.most, f.letters = 60, f.paper = woodJointGroupLabel(w.group);
      out.push_back(std::move(f));
    }
    for (const DetailPart part : {DetailPart::Stair, DetailPart::Entrance, DetailPart::Balcony, DetailPart::RoofDeck})
      for (const DetailField& d : allDetailFields(part)) {
        const bool number = d.kind == DetailField::Kind::Millimetres || d.kind == DetailField::Kind::Ratio;
        StandardField f{std::string(kDetail) + "." + detailPartName(part) + "." + d.key, detailPartLabel(part) + "：" + d.label, detailPartLabel(part), "detail", "set_detail_inputs", d.key, number};
        f.least = d.least, f.most = d.most, f.letters = 60;
        for (const auto& [value, label] : d.choices) f.choices.push_back(value);
        f.paper = d.key == "upstand_opening" ? "防水の立上り（建具の下）" : d.key == "upstand_wall" ? "防水の立上り（" : d.key == "slope" ? "水勾配" : d.key == "bracket_pitch" ? "手すりの受け" : "";
        out.push_back(std::move(f));
      }
    return out;
  }();
  return fields;
}
const StandardField* standardField(const std::string& given) {
  const auto& all = standardFields();
  const std::string id = ofFamily(given, kDetail) ? baseOf(given) : given;
  const auto it = std::find_if(all.begin(), all.end(), [&](const StandardField& f) { return f.id == id; });
  return it == all.end() ? nullptr : &*it;
}

std::string standardFieldLabel(const Document& document, const std::string& id) {
  const StandardField* field = standardField(id);
  if (!field) return {};
  const Object* o = objectOf(id).empty() ? nullptr : document.find(objectOf(id));
  return field->label + (o && !o->name.empty() ? "（" + o->name + "）" : std::string());
}

std::string standardFieldValue(const Document& document, const std::string& id) {
  const std::string key = keyOf(id);
  if (ofFamily(id, kDetail)) {
    if (const std::string one = objectOf(id); !one.empty()) return detailValue(document, one, key);
    std::vector<std::string> values;
    for (const DetailOf& d : detailsWith(document, id)) {
      const std::string v = detailValue(document, d.id, key);
      if (v.empty()) return {};
      addOnce(values, v);
    }
    return joined(values, "・");
  }
  if (ofFamily(id, kPassage) || ofFamily(id, kDeep)) {
    std::vector<std::string> values;
    for (const PlanOf& p : foundationPlans(document)) {
      std::vector<json> of;
      if (ofFamily(id, kPassage))
        for (const json& one : passagesOf(p)) of.push_back(partOf(one, "reinforcement"));
      else if (isDug(document, p.id)) of.push_back(partOf(p.inputs, "deep_work"));
      for (const json& one : of) {
        const std::string v = text(one, key.c_str());
        if (v.empty()) return {};
        addOnce(values, v);
      }
    }
    return joined(values, "・");
  }
  if (ofFamily(id, "spec_inputs")) {
    const SpecInputs inputs = specInputsOf(document);
    const auto it = inputs.items.find(key);
    return it == inputs.items.end() ? std::string() : it->second;
  }
  if (ofFamily(id, "structural_specs")) {
    const StructuralSpecs specs = structuralSpecsOf(document);
    for (const SpecMember& m : specMembers())
      if (key == m.key) return m.words ? specs.*(m.words) : specs.*(m.figures) > 0 ? figure(specs.*(m.figures)) : std::string();
    return {};
  }
  if (ofFamily(id, kWood)) return woodJointsOf(document).words(key);
  if (ofFamily(id, "outline")) {
    const auto outline = projectOutline(document);
    const auto it = outline.find(key);
    return it == outline.end() ? std::string() : it->second;
  }
  if (ofFamily(id, "foundation_rebar")) {  // several plans: empty while one of them is
    std::vector<std::string> values;
    for (const PlanOf& p : foundationPlans(document)) {
      const std::string v = text(rebarOf(p), key.c_str());
      if (v.empty()) return {};
      addOnce(values, v);
    }
    return joined(values, "・");
  }
  return {};
}

StandardTable parseStandardSpecs(const std::string& given) {
  StandardTable out;
  const json all = json::parse(given, nullptr, false);
  if (!all.is_object() || !all.contains("rows") || !all.at("rows").is_array()) {
    out.problems.push_back("標準の仕様の表が読めません");
    return out;
  }
  const json sources = all.contains("sources") && all.at("sources").is_object() ? all.at("sources") : json::object();
  std::set<std::string> ids;
  for (const json& r : all.at("rows")) {
    StandardRow row;
    row.id = text(r, "id");
    row.into = text(r, "into");
    row.value = text(r, "value");
    row.unit = text(r, "unit");
    row.at = text(r, "at");
    row.read = text(r, "read");
    row.standing = text(r, "standing");
    row.note = text(r, "note");
    row.confirm = text(r, "confirm");
    if (const std::string key = text(r, "source"); !key.empty() && sources.contains(key)) {
      const json& s = sources.at(key);
      row.source = text(s, "name");
      row.version = text(s, "version");
      row.url = text(s, "url");
    }
    std::string wrong;
    const auto need = [&](bool ok, const char* words) {
      if (!ok) wrong += (wrong.empty() ? "" : "、") + std::string(words);
    };
    const StandardField* field = standardField(row.into);
    need(!row.id.empty() && ids.insert(row.id).second, "id が無いか、2 つある");
    need(field && row.into != kSourceField, "入る先（into）が今ある入力の欄に無い");
    need(!row.value.empty() && letters(row.value) <= 100 && row.value.find_first_of("\r\n") == std::string::npos, "値（value）が無いか、1 行 100 字を超える");
    need(!field || !field->number || ((ofFamily(row.into, kPassage) ? number(row.value) : figureFor(*field, row.value)) && !row.unit.empty()), "数値の欄なのに、値が数でないか範囲の外か、単位が無い");
    need(!field || field->number || letters(row.value) <= field->letters, "値（value）が、その欄の字数を超える");
    need(!field || field->choices.empty() || std::find(field->choices.begin(), field->choices.end(), row.value) != field->choices.end(), "値（value）が、その欄の選ぶ物に無い");
    need(!ofFamily(row.into, kPassage) || (field && field->number) || parseRebarBar(row.value), "鉄筋の欄なのに、鉄筋の名前でない");
    need(row.into.find('#') == std::string::npos, "入る先（into）に部位の id がある");
    need(row.into != "structural_specs.underfloor_vent" || row.value == "vents" || row.value == "packing" || row.value == "airtight", "床下の換気は vents・packing・airtight のどれか");
    need(!row.source.empty() && !row.version.empty() && row.url.rfind("http", 0) == 0, "出所（source：名前・版・URL）が無い");
    need(!row.at.empty(), "出所の条・頁（at）が無い");
    need(row.read.size() == 10 && row.read[4] == '-' && row.read[7] == '-', "読んだ日（read）が無い");
    need(!standardStandingWords(row.standing).empty(), "位置づけ（standing）が無い");
    if (r.is_object() && r.contains("when")) {
      const json& when = r.at("when");
      need(when.is_object(), "条件（when）の形が違う");
      if (when.is_object()) {
        for (const auto& [name, asked] : when.items()) {
          need(factNames().count(name) > 0, "条件（when）に知らない物がある");
          const bool list = asked.is_array() && !asked.empty() &&
                            std::all_of(asked.begin(), asked.end(), [](const json& v) { return v.is_string() || v.is_number(); });
          const bool range = asked.is_object() && !asked.empty() && std::all_of(asked.begin(), asked.end(), [](const json& v) { return v.is_number(); }) &&
                             asked.size() == asked.count("min") + asked.count("max") + asked.count("under");
          need(list || range || asked == "known", "条件（when）は値の並びか {min, max, under} か known");
        }
        if (!when.empty()) row.when = when.dump();
      }
    }
    if (wrong.empty()) out.rows.push_back(std::move(row));
    else out.problems.push_back("行「" + (row.id.empty() ? r.dump().substr(0, 60) : row.id) + "」：" + wrong);
  }
  if (all.contains("places") && all.at("places").is_array())
    for (const json& p : all.at("places")) {
      StandardPlace place{text(p, "table"), text(p, "column"), text(p, "words"), text(p, "field"), text(p, "by"), text(p, "why"),
                          text(p, "window"), text(p, "screen"), text(p, "command"), text(p, "detail")};
      static const std::set<std::string> reasons = {"structure", "site", "product", "design", "model", "no_field"};
      const bool where = !place.table.empty() || !place.column.empty() || !place.words.empty();
      const bool field = !place.field.empty() && standardField(place.field);
      const bool person = reasons.count(place.by) && !place.why.empty();
      const bool detail = std::any_of(standardFields().begin(), standardFields().end(), [&](const StandardField& f) { return ofFamily(f.id, kDetail) && partOfField(f.id) == place.detail; });
      if (where && !place.detail.empty() && detail && place.field.empty() && place.by.empty()) out.places.push_back(std::move(place));
      else if (where && place.detail.empty() && (field || (place.field.empty() && person)) && (place.by.empty() || person)) out.places.push_back(std::move(place));
      else out.problems.push_back("未入力の結び付け：" + p.dump());
    }
  return out;
}

const StandardTable& standardSpecs() {
  static const StandardTable table = [] {
    std::string all;
    for (unsigned i = 0; i < embedded::kStandardSpecs_parts; ++i) all += embedded::kStandardSpecs[i];
    return parseStandardSpecs(all);
  }();
  return table;
}

std::map<std::string, std::string> standardFacts(const Document& document) {
  std::map<std::string, std::string> out;
  if (const auto storeys = buildingStoreys(document).size(); storeys > 0) out["storeys"] = std::to_string(storeys);
  const auto one = [&](const char* name, const std::vector<std::string>& values) {  // plans that differ: not one fact
    if (values.size() == 1 && !values.front().empty()) out[name] = values.front();
  };
  std::vector<std::string> kinds, strengths, grades;
  for (const PlanOf& p : foundationPlans(document)) {
    addOnce(kinds, p.inputs.value("type", std::string("strip")) == "mat" ? "mat" : "strip");
    addOnce(strengths, text(rebarOf(p), "concrete_fc"));
    addOnce(grades, text(rebarOf(p), "grade"));
  }
  one("foundation", kinds);
  // (codereview17: a plan that has none makes it unknown: the other's is not its)
  const auto everyPlan = [&](const char* key) {
    const auto plans = foundationPlans(document);
    return std::all_of(plans.begin(), plans.end(), [&](const PlanOf& p) { return !text(rebarOf(p), key).empty(); });
  };
  if (everyPlan("concrete_fc")) one("concrete_fc", strengths);
  if (everyPlan("grade")) one("rebar_grade", grades);
  double thickest = 0;
  std::map<std::string, double> through;  // the 人通口's bars: known when every one of them has it
  std::set<std::string> lacking;
  const std::function<void(const json&)> bars = [&](const json& j) {
    if (!j.is_object()) return;
    if (const auto d = diaOf(j, "bar")) thickest = std::max(thickest, *d);
    for (const auto& [key, value] : j.items()) bars(value);
  };
  for (const PlanOf& p : foundationPlans(document)) {
    bars(rebarOf(p));
    for (const json& passage : passagesOf(p))
      for (const char* bar : {"bar", "diagonal"}) {
        const std::string name = std::string("passage_") + bar + "_mm";
        if (const auto d = diaOf(partOf(passage, "reinforcement"), bar)) through[name] = std::max(through[name], *d);
        else lacking.insert(name);
      }
  }
  if (thickest > 0) out["bar_max_mm"] = figure(thickest);
  for (const auto& [name, d] : through)
    if (!lacking.count(name)) out[name] = figure(d);
  if (const auto dig = deepDigMm(document)) out["dig_mm"] = figure(std::round(*dig));
  double side = 0;
  for (const ColumnRow& c : columnRows(document))
    if (const double least = std::min(c.widthMm, c.depthMm); least > 0 && (side == 0 || least < side)) side = least;
  if (side > 0) out["column_mm"] = figure(side);
  one("underfloor", {structuralSpecsOf(document).underfloorVent});
  int vented = 0, other = 0;
  for (const BuildUp& b : buildUps(document).list)
    if (has(b.part, "外壁")) ++(has(b.layers, "通気") ? vented : other);
  if (vented + other > 0) out["exterior_vented"] = other == 0 ? "yes" : vented == 0 ? "no" : "一部";
  if (!document.objects().empty())
    out["balcony"] = std::any_of(document.objects().begin(), document.objects().end(), [](const Object& o) {
      const auto k = o.attributes.find("kind");
      return k != o.attributes.end() && k->second == "balcony";
    }) ? "yes" : "no";
  return out;
}

std::string standardRowProblem(const StandardRow& row, const std::map<std::string, std::string>& facts) {
  if (row.standing == kLaw) return "法令の最低の値です。比べるための参考で、薦める標準ではありません";
  if (row.when.empty()) return {};
  const json when = json::parse(row.when, nullptr, false);
  if (!when.is_object()) return "条件が読めません";
  std::string unknown, differs;
  for (const auto& [name, asked] : when.items()) {
    const std::string label = factNames().count(name) ? factNames().at(name) : name;
    const auto fact = facts.find(name);
    if (fact == facts.end()) {
      unknown += (unknown.empty() ? "" : "・") + label;
      continue;
    }
    std::string words;
    bool ok = false;
    if (asked.is_string()) {
      ok = true;  // known: that is all it asks
    } else if (asked.is_array()) {
      for (const json& v : asked) {
        const std::string one = v.is_string() ? v.get<std::string>() : figure(v.get<double>());
        ok = ok || one == fact->second;
        words += (words.empty() ? "" : "・") + factWords(one);
      }
    } else {
      const auto now = number(fact->second);
      ok = now && *now >= asked.value("min", -1e18) && *now <= asked.value("max", 1e18) && *now < asked.value("under", 1e18);
      if (asked.contains("min")) words += figure(asked.at("min").get<double>()) + " 以上";
      if (asked.contains("max")) words += (words.empty() ? "" : "、") + figure(asked.at("max").get<double>()) + " 以下";
      if (asked.contains("under")) words += (words.empty() ? "" : "、") + figure(asked.at("under").get<double>()) + " 未満";
    }
    if (!ok) differs += (differs.empty() ? "" : "、") + label + "が" + words + "の時の値です（今は " + factWords(fact->second) + "）";
  }
  if (!differs.empty()) return differs;
  return unknown.empty() ? std::string() : unknown + "が決まると、使えるかどうかが分かります（今は未入力）";
}

namespace {
// The facts at one of a field's places: its own plan's and its own bars' (another place's are not its condition).
std::map<std::string, std::string> factsAt(const Document& document, const std::string& field, const PlaceOf& place, const std::map<std::string, std::string>& facts) {
  auto known = facts;
  const auto own = [&](const std::string& name, const std::string& v) {
    if (v.empty()) known.erase(name);
    else known[name] = v;
  };
  for (const PlanOf& p : foundationPlans(document))
    if (p.id == place.plan) own("concrete_fc", text(rebarOf(p), "concrete_fc")), own("rebar_grade", text(rebarOf(p), "grade"));
  if (ofFamily(field, kPassage))
    for (const char* bar : {"bar", "diagonal"}) {
      const auto d = diaOf(place.of, bar);
      own(std::string("passage_") + bar + "_mm", d ? figure(*d) : std::string());
    }
  return known;
}
// The marks whose condition is gone, by the field and by its place ("" of a field that is not of places): why.
using PlaceProblems = std::map<std::string, std::map<std::string, std::string>>;
PlaceProblems placeProblems(const Document& document) {
  return document.kept<PlaceProblems>("standard_place_problems", [&document] {
    PlaceProblems out;
    const json marks = liveMarks(document);
    if (marks.empty()) return out;
    const auto facts = standardFacts(document);
    const auto problemOf = [](const json& kept, const std::map<std::string, std::string>& known) {
      StandardRow row;
      row.standing = text(kept, "standing"), row.when = text(kept, "when");
      if (!kept.contains("when"))  // (a mark from before the condition was kept with it)
        for (const StandardRow& r : standardSpecs().rows)
          if (r.id == text(kept, "row")) row.when = r.when;
      return standardRowProblem(row, known);
    };
    for (const auto& [field, m] : marks.items()) {
      if (!ofPlaces(field)) {
        if (std::string problem = problemOf(m, facts); !problem.empty()) out[field][""] = std::move(problem);
        continue;
      }
      for (const PlaceOf& p : placesOf(document, field)) {
        if (!m.at("places").contains(p.id)) continue;
        const json& kept = m.at("places").at(p.id);
        std::string problem = problemOf(kept, factsAt(document, field, p, facts));
        if (const std::string put = text(kept, "bar"); problem.empty() && !put.empty() && put != p.bar)
          problem = "径の倍数で入れた長さです。入れた時の鉄筋の径は " + put + "、今は " + p.bar;
        if (!problem.empty()) out[field][p.id] = std::move(problem);
      }
    }
    return out;
  });
}
// Whether a row can go in again where the field's condition is gone: it has to fit each of those places.
std::string problemThere(const Document& document, const std::string& field, const StandardRow& row, const std::map<std::string, std::string>& facts) {
  if (!ofPlaces(field)) return standardRowProblem(row, facts);
  const PlaceProblems gone = placeProblems(document);
  const auto places = gone.find(field);
  for (const PlaceOf& p : placesOf(document, field))
    if (places != gone.end() && places->second.count(p.id))
      if (std::string problem = standardRowProblem(row, factsAt(document, field, p, facts)); !problem.empty()) return problem;
  return {};
}
// As blocked(), of the plans that are made again alone.
std::string blockedThere(const Document& document, const std::string& field) {
  if (!ofPlaces(field)) return blocked(document, field);
  const PlaceProblems gone = placeProblems(document);
  const auto places = gone.find(field);
  std::set<std::string> plans;
  for (const PlaceOf& p : placesOf(document, field))
    if (places != gone.end() && places->second.count(p.id)) plans.insert(p.plan);
  for (const std::string& id : plans)
    if (const Object* root = document.find(id); root && foundationChangedByHand(document, *root)) return kByHand;
  return {};
}
}  // namespace

std::map<std::string, std::string> standardMarkProblems(const Document& document) {
  std::map<std::string, std::string> out;
  const PlaceProblems all = placeProblems(document);
  for (const auto& [field, places] : all) {
    std::vector<std::string> problems;
    for (const auto& [id, problem] : places) addOnce(problems, problem);
    out[field] = joined(problems, "、");
  }
  return out;
}

std::vector<StandardMark> standardMarks(const Document& document) {
  std::vector<StandardMark> out;
  const PlaceProblems problems = placeProblems(document);
  const auto problemAt = [&](const std::string& field, const std::string& id) {
    const auto f = problems.find(field);
    if (f == problems.end()) return std::string();
    const auto p = f->second.find(id);
    return p == f->second.end() ? std::string() : p->second;
  };
  const json marks = liveMarks(document);  // named: a temporary's items() would be gone within the loop
  const auto of = [](const std::string& field, const json& m) { return StandardMark{field, text(m, "value"), text(m, "row"), text(m, "source"), text(m, "at"), text(m, "url"), text(m, "standing")}; };
  for (const auto& [field, m] : marks.items()) {
    if (!ofPlaces(field)) {
      out.push_back(of(field, m));
      out.back().problem = problemAt(field, "");
      continue;
    }
    const std::size_t from = out.size();  // one for each row its places are from, and one for those whose condition is gone
    for (const json& id : m.at("seen")) {
      if (!m.at("places").contains(id.get<std::string>())) continue;
      StandardMark one = of(field, m.at("places").at(id.get<std::string>()));
      one.problem = problemAt(field, id.get<std::string>());
      auto it = std::find_if(out.begin() + static_cast<std::ptrdiff_t>(from), out.end(), [&](const StandardMark& k) { return k.row == one.row && k.source == one.source && k.at == one.at && k.problem == one.problem; });
      if (it == out.end()) {
        out.push_back(std::move(one));
        out.back().places = 1, out.back().of = static_cast<int>(m.at("seen").size());
        continue;
      }
      ++it->places;
      if (auto values = split(it->value, "・"); std::find(values.begin(), values.end(), one.value) == values.end()) it->value += "・" + one.value;
    }
  }
  return out;
}

std::string standardPaperNote(const Document& document) {
  int marked = 0;
  bool paper = false;
  for (const StandardMark& m : standardMarks(document))
    if (m.field == kSourceField) paper = true;
    else if (ofFamily(m.field, "structural_specs")) ++marked;
  if (!paper) return {};
  const StructuralSpecs s = structuralSpecsOf(document);
  int given = (s.anchorEmbedMm > 0) + !s.anchorWasher.empty() + (s.holdDownDiaMm > 0) + (s.holdDownEmbedMm > 0) + (s.holdDownOffsetMm > 0);
  for (const SpecMember& m : specMembers())
    if (m.words != &StructuralSpecs::source) given += m.words ? !(s.*(m.words)).empty() : s.*(m.figures) > 0;
  return given > marked ? "（標準の仕様から入れた " + std::to_string(marked) + " 項目の資料。ほかの " + std::to_string(given - marked) + " 項目は、人が入れた値）" : std::string();
}

void dropTypedOverMarks(Modeler& modeler) {
  const json fields = marksJson(modeler.document());
  if (fields.empty()) return;
  json kept = liveMarks(modeler.document());
  if (kept == fields) return;
  auto& history = modeler.history();
  const bool was = history.amending();
  history.beginAmend();
  keepMarks(modeler, std::move(kept));
  if (!was) history.endAmend();
}

Status applyStandards(Modeler& modeler, const std::vector<StandardPick>& picks, const StandardTable& table) {
  if (picks.empty()) return Status::failure("入れる物が選ばれていません");
  const auto facts = standardFacts(modeler.document());
  const PlaceProblems gone = placeProblems(modeler.document());
  std::map<std::string, const StandardRow*> chosen;
  std::set<std::string> again;  // of those, the ones that go in over a standard's own value
  // An input of several objects: each of them that has none yet.
  std::vector<StandardPick> each;
  for (const StandardPick& p : picks) {
    const std::size_t before = each.size();
    if (ofFamily(p.field, kDetail) && objectOf(p.field).empty() && standardField(p.field))
      for (const DetailOf& d : detailsWith(modeler.document(), p.field))
        if (const std::string one = p.field + "#" + d.id; standardFieldValue(modeler.document(), one).empty() || (p.again && gone.count(one))) each.push_back({one, p.row, p.again});
    if (each.size() == before) each.push_back(p);
  }
  for (const StandardPick& p : each) {
    const StandardField* field = standardField(p.field);
    if (!field) return Status::failure("入力の欄がありません：" + p.field);
    const auto row = std::find_if(table.rows.begin(), table.rows.end(), [&](const StandardRow& r) { return r.id == p.row; });
    if (row == table.rows.end()) return Status::failure("標準の仕様の表に行がありません：" + p.row);
    if (row->into != baseOf(p.field)) return Status::failure("「" + p.row + "」は「" + field->label + "」の行ではありません");
    // Put in again: at the places whose condition is gone alone, so by their facts alone.
    const bool over = p.again && gone.count(p.field) > 0;
    if (const std::string problem = over ? problemThere(modeler.document(), p.field, *row, facts) : standardRowProblem(*row, facts); !problem.empty()) return Status::failure("「" + field->label + "」に「" + p.row + "」は使えません：" + problem);
    if (over) again.insert(p.field);
    else if (p.again && !standardFieldValue(modeler.document(), p.field).empty())
      return Status::failure("「" + field->label + "」は入れ直しません。入れ直せるのは、標準の仕様から入れた値で、入れた時と条件が変わった物（要確認）だけです");
    else if (!standardFieldValue(modeler.document(), p.field).empty()) return Status::failure("「" + field->label + "」には、もう値があります。標準で上書きはしません（変える時は「" + field->window + "」で）");
    if (const std::string why = over ? blockedThere(modeler.document(), p.field) : blocked(modeler.document(), p.field); !why.empty()) return Status::failure("「" + field->label + "」は入れられません：" + why);
    if (!chosen.emplace(p.field, &*row).second) return Status::failure("「" + field->label + "」が 2 回選ばれています");
  }
  json marks = liveMarks(modeler.document());  // with their conditions
  const auto isAgain = [&](const std::string& field, const std::string& place) { return again.count(field) && gone.at(field).count(place); };
  std::map<std::string, std::vector<PlaceOf>> places;  // as they were: a mark is of those that get a value now
  for (const auto& [field, row] : chosen)
    if (ofPlaces(field)) places[field] = placesOf(modeler.document(), field);
  const auto mark = [&](const std::string& field, const std::string& value, const StandardRow& r) {
    json put = {{"value", value}, {"row", r.id}, {"source", r.source + " " + r.version}, {"at", r.at}, {"url", r.url}, {"standing", r.standing}, {"when", field == kSourceField ? std::string() : r.when}, {"put", field == kSourceField ? value : r.value}};
    if (!ofPlaces(field)) {
      marks[field] = std::move(put);
      return;
    }
    json in = marks.contains(field) ? marks.at(field).at("places") : json::object();
    std::string any;
    for (const PlaceOf& p : placesOf(modeler.document(), field)) {
      const auto& before = places.at(field);
      const auto was = std::find_if(before.begin(), before.end(), [&](const PlaceOf& b) { return b.id == p.id; });
      if (p.value.empty() || (was != before.end() && was->value == p.value && !isAgain(field, p.id))) continue;  // (put in again, it can be the same figure)
      json one = put;
      one["value"] = any = p.value;
      if (!p.bar.empty()) one["bar"] = p.bar;
      in[p.id] = std::move(one);
    }
    if (any.empty()) return;
    put["value"] = any, put["places"] = std::move(in);
    if (json left = liveMark(modeler.document(), field, put); !left.is_null()) marks[field] = std::move(left);
  };

  auto& history = modeler.history();
  const int before = history.groupDepth();
  history.beginGroup("Standard Specifications");
  Status done = Status::success();
  const auto run = [&] {
    // Each family once, by the way a person's own values go in.
    SpecInputs inputs = specInputsOf(modeler.document());
    StructuralSpecs specs = structuralSpecsOf(modeler.document());
    std::map<std::string, std::string> outline;
    json rebar = json::object(), passage = json::object(), deep = json::object();
    std::map<ObjectId, json> details;
    WoodJoints joints = woodJointsOf(modeler.document());
    std::set<std::string> cut;  // of the joints, those put in now
    bool inputsGiven = false, specsGiven = false;
    std::vector<std::string> papers;
    const StandardRow* first = nullptr;
    for (const auto& [field, row] : chosen) {
      const std::string key = keyOf(field);
      if (ofFamily(field, "spec_inputs")) inputs.items[key] = row->value, inputsGiven = true;
      else if (ofFamily(field, "outline")) outline[key] = row->value;
      else if (ofFamily(field, kWood)) joints.values[key] = row->value, cut.insert(key);
      else if (ofFamily(field, "foundation_rebar")) {
        if (standardField(field)->number) rebar[key] = *number(row->value);
        else rebar[key] = row->value;
      } else if (ofFamily(field, kPassage) || ofFamily(field, kDeep) || ofFamily(field, kDetail)) {
        const StandardField& f = *standardField(field);
        json value = row->value;
        if (f.number) value = ofFamily(field, kPassage) ? *number(row->value) : *figureFor(f, row->value);
        (ofFamily(field, kPassage) ? passage : ofFamily(field, kDeep) ? deep : details.try_emplace(objectOf(field), json::object()).first->second)[key] = value;
      } else {
        for (const SpecMember& m : specMembers()) {
          if (key != m.key) continue;
          if (m.words) specs.*(m.words) = row->value;
          else specs.*(m.figures) = *number(row->value);
        }
        specsGiven = true;
        addOnce(papers, row->source + " " + row->version);
        if (!first) first = row;
      }
    }
    if (inputsGiven && !(done = setSpecInputs(modeler, inputs))) return;
    if (specsGiven) {
      const bool mine = !again.empty() && marks.contains(kSourceField);  // (still as it was written here: the papers of what is in now)
      if (mine)
        for (const StandardMark& m : standardMarks(modeler.document()))
          if (ofFamily(m.field, "structural_specs") && m.field != kSourceField && !chosen.count(m.field)) addOnce(papers, m.source);
      if (specs.source.empty() || mine) {  // the window asks where the specifications are from: the rows' own papers
        specs.source = joined(papers, "・");
        if (letters(specs.source) > 100) specs.source = papers.front() + " ほか";
        mark(kSourceField, specs.source, *first);
      }
      if (!(done = modeler.setStructuralSpecs(specs))) return;
    }
    if (!outline.empty() && !(done = modeler.setProjectOutline(outline))) return;
    if (!cut.empty() && !(done = setWoodJoints(modeler, joints, cut))) return;
    for (const auto& [id, values] : details)
      if (!(done = setDetailInputs(modeler, id, values.dump()))) return;
    if (!rebar.empty() || !passage.empty() || !deep.empty())
      for (const PlanOf& plan : foundationPlans(modeler.document())) {
        json change = json::object();
        // Where it is empty; `again`: only where a standard's own value is whose condition is gone. The other places stay as they are.
        const auto fill = [&](json& all, const json& values, const std::string& family) {
          for (const auto& [key, value] : values.items())
            if (const std::string field = family + "." + key; again.count(field) ? isAgain(field, plan.id) : !all.contains(key) || all.at(key).is_null()) all[key] = value;
        };
        if (!rebar.empty()) {
          json all = rebarOf(plan);
          fill(all, rebar, "foundation_rebar");
          if (all != rebarOf(plan)) change["rebar"] = std::move(all);  // (a plan that gets nothing is not made again)
        }
        if (!deep.empty() && isDug(modeler.document(), plan.id)) {
          json all = partOf(plan.inputs, "deep_work");
          fill(all, deep, kDeep);
          if (all != partOf(plan.inputs, "deep_work")) change["deep_work"] = std::move(all);
        }
        if (!passage.empty() && !passagesOf(plan).empty()) {
          json all = plan.inputs.at("passages");
          for (json& p : all) {
            if (!byHand(p)) continue;
            json bars = partOf(p, "reinforcement");
            for (const PlanValue& v : passageValues()) {
              if (!passage.contains(v.key)) continue;
              const std::string field = std::string(kPassage) + "." + v.key;
              if (again.count(field) ? !isAgain(field, passagePlace(plan.id, p)) : !text(bars, v.key).empty()) continue;
              if (!v.times) bars[v.key] = passage.at(v.key);
              else if (const auto d = diaOf(bars, v.times)) bars[v.key] = passage.at(v.key).get<double>() * *d;  // times its own bar
            }
            if (bars != partOf(p, "reinforcement")) p["reinforcement"] = std::move(bars);
          }
          if (all != plan.inputs.at("passages")) change["passages"] = std::move(all);
        }
        if (change.empty()) continue;
        const json args = {{"replace", plan.id}, {"inputs", std::move(change)}};
        if (const auto made = modeler.generateFoundation(args.dump()); !made) {
          done = Status::failure(made.error());
          return;
        }
      }
    for (const auto& [field, row] : chosen) mark(field, standardFieldValue(modeler.document(), field), *row);
    done = keepMarks(modeler, marks);
  };
  try {
    run();
  } catch (...) {
    history.abortTo(before);
    throw;
  }
  if (!done) {
    history.abortTo(before);
    return done;
  }
  history.endGroup();
  return Status::success();
}

// ---- what the drawings say 未入力 of
int StandardOpen::usable() const {
  return static_cast<int>(std::count_if(choices.begin(), choices.end(), [](const StandardChoice& c) { return c.problem.empty(); }));
}
namespace {
std::vector<StandardChoice> choicesOf(const Document& document, const StandardTable& table, const std::string& field, const std::map<std::string, std::string>& facts, bool again = false) {
  std::vector<StandardChoice> out;
  const std::string into = baseOf(field);
  std::optional<std::string> none;
  for (const StandardRow& r : table.rows)
    if (r.into == into) {
      if (!none) none = again ? blockedThere(document, field) : blocked(document, field);
      std::string problem = again ? problemThere(document, field, r, facts) : standardRowProblem(r, facts);
      if (r.standing != kLaw && !none->empty()) problem = *none;
      out.push_back({r, std::move(problem)});
    }
  std::stable_sort(out.begin(), out.end(), [](const StandardChoice& a, const StandardChoice& b) {
    const auto rank = [](const StandardChoice& c) { return c.problem.empty() ? 0 : c.row.standing == kLaw ? 2 : 1; };
    return rank(a) < rank(b);
  });
  return out;
}
void judge(StandardOpen& o, const std::string& reason) {
  const int usable = o.usable();
  o.state = usable == 0 ? "person" : usable == 1 && o.choices.front().row.confirm.empty() ? "standard" : "choose";
  if (usable > 0) {
    o.why.clear();
    return;
  }
  std::vector<std::string> not_here;
  for (const StandardChoice& c : o.choices)
    if (c.row.standing != kLaw) addOnce(not_here, c.problem);
  o.why = !not_here.empty() ? "標準の行は有りますが、今は使えません：" + joined(not_here, "／")
          : !reason.empty() ? reason
                            : std::string("標準の行がまだ有りません。人が決めます");
}
std::string withoutPage(std::string name) {
  const std::size_t open = name.rfind("（");
  if (open != std::string::npos && has(name.substr(open), "/")) name.erase(open);
  return name;
}
StandardOpen openOf(const StandardField& f) {
  StandardOpen o;
  o.what = o.label = f.label;
  o.field = f.id, o.window = f.window, o.screen = f.screen, o.command = f.command, o.item = f.item;
  return o;
}
StandardOpen openOf(const Document& document, const std::string& id) {
  StandardOpen o = openOf(*standardField(id));
  o.what = o.label = standardFieldLabel(document, id);
  o.field = id;
  if (ofFamily(id, kDetail)) o.item = objectOf(id);  // the window is the object's
  return o;
}
bool anyRow(const StandardTable& table, const std::string& field) {
  return std::any_of(table.rows.begin(), table.rows.end(), [&](const StandardRow& r) { return r.into == baseOf(field); });
}
}  // namespace

std::vector<StandardChoice> standardChoices(const Document& document, const std::string& field, const StandardTable& table) {
  if (!anyRow(table, field)) return {};
  return choicesOf(document, table, field, standardFacts(document));
}

std::vector<StandardOpen> standardOpenInputs(const Document& document, const DrawingSet& set, const StandardTable& table) {
  const auto facts = standardFacts(document);
  std::vector<SpecOpenRow> sheetRows;  // the 特記仕様書's, with the place of each
  bool read = false;
  const auto specRow = [&](const std::string& label) -> const SpecOpenRow* {
    if (!read) sheetRows = specOpenRows(document), read = true;
    const std::string cut = "…";
    const bool isCut = label.size() > cut.size() && label.compare(label.size() - cut.size(), cut.size(), cut) == 0;
    const std::string head = isCut ? label.substr(0, label.size() - cut.size()) : label;
    for (const SpecOpenRow& r : sheetRows)
      if (isCut ? r.item.rfind(head, 0) == 0 : r.item == label) return &r;
    return nullptr;
  };
  const auto drawingOf = [&](const OpenInput& in) {
    if (!in.table.empty()) return in.table;
    for (std::size_t i = 0; i < set.numbers.size() && i < set.names.size(); ++i)
      if (!in.sheets.empty() && set.numbers[i] == in.sheets.front()) return withoutPage(set.names[i]);
    return std::string("図面");
  };
  std::vector<StandardOpen> out;
  std::map<std::string, std::string> reasons;  // by field
  // Lane stdspec2: a drawing's own list (「未入力：立上りのかぶり厚さ・重ねの長さ・隅の補強筋」) is several inputs, each with its place;
  // what no place knows of it stays together. A list that a place names as it is (「材質・仕上げ・色」) is one.
  std::vector<OpenInput> inputs;
  for (const OpenInput& in : set.openInputs) {
    const std::vector<std::string> parts = in.table.empty() ? split(in.what, "・") : std::vector<std::string>{};
    const auto named = [&](const std::string& words, bool list) {
      return std::any_of(table.places.begin(), table.places.end(), [&](const StandardPlace& p) {
        return p.table.empty() && p.column.empty() && !p.words.empty() && (!list || has(p.words, "・")) && has(words, p.words);
      });
    };
    if (parts.size() < 2 || named(in.what, true) || std::none_of(parts.begin(), parts.end(), [&](const std::string& s) { return named(s, false); })) {
      inputs.push_back(in);
      continue;
    }
    std::string rest;
    for (const std::string& part : parts) {
      if (!named(part, false)) {
        rest += (rest.empty() ? "" : "・") + part;
        continue;
      }
      inputs.push_back(in);
      inputs.back().what = part;
    }
    if (rest.empty()) continue;
    inputs.push_back(in);
    inputs.back().what = rest;
  }
  for (const OpenInput& in : inputs) {
    std::map<std::string, std::size_t> here;  // this input's lines without a field, by the place
    const std::vector<std::string> rows = in.where.empty() ? std::vector<std::string>{""} : in.where;
    for (const std::string& where : rows) {
      // The first place that fits; several inputs in one row (「砕石など 未入力、捨てコンクリート 未入力」): each of them.
      std::vector<const StandardPlace*> fits;
      for (const StandardPlace& p : table.places) {
        if (!((p.table.empty() || has(in.table, p.table)) && (p.column.empty() || has(in.column, p.column)) &&
              (p.words.empty() || has(where, p.words) || (in.table.empty() && has(in.what, p.words)))))
          continue;
        if (ofFamily(p.field, kWood) && !woodJointAsked(document, keyOf(p.field))) continue;  // given, or not of this kind of joint
        if (!fits.empty() && (fits.front()->field.empty() || p.field.empty())) continue;  // (a part of the 納まり is alone too)
        if (std::none_of(fits.begin(), fits.end(), [&](const StandardPlace* f) { return f->field == p.field; })) fits.push_back(&p);
      }
      if (fits.size() > 1)  // of one row's inputs those that are empty
        if (const auto filled = std::stable_partition(fits.begin(), fits.end(), [&](const StandardPlace* p) { return standardFieldValue(document, p->field).empty(); });
            filled != fits.begin())
          fits.erase(filled, fits.end());
      if (!fits.empty() && !fits.front()->detail.empty()) {  // each object of the part: its inputs with a row, the rest in one line
        for (const DetailOf& d : detailsOf(document)) {
          if (d.part != fits.front()->detail) continue;
          const std::string family = std::string(kDetail) + "." + d.part + ".", at = "#" + d.id;
          StandardOpen others;
          for (const DetailField& f : d.fields) {
            const std::string id = family + f.key + at;
            if (!detailValue(document, d.id, f.key).empty()) continue;
            if (!anyRow(table, id)) {
              others.where.push_back(f.label);
              continue;
            }
            auto it = std::find_if(out.begin(), out.end(), [&](const StandardOpen& o) { return o.field == id; });
            if (it == out.end()) {
              out.push_back(openOf(document, id));
              it = out.end() - 1;
              it->drawing = drawingOf(in);
            }
            for (const std::string& s : in.sheets) addOnce(it->sheets, s);
          }
          others.what = d.label + "（" + (d.name.empty() ? std::string("名前なし") : d.name) + "）";
          if (others.where.empty() || std::any_of(out.begin(), out.end(), [&](const StandardOpen& o) { return o.field.empty() && o.item == d.id; })) continue;
          others.drawing = drawingOf(in), others.sheets = in.sheets, others.item = d.id, others.state = "person";
          others.window = d.label, others.screen = "detail", others.command = "set_detail_inputs";
          others.why = "材・厚さ・留め方は、製品の選定と納まりの設計で決まります（公開の標準の値は、まだ表にありません）";
          out.push_back(std::move(others));
        }
        continue;
      }
      std::string field, why, window, screen, command, item;
      if (!fits.empty()) {
        const StandardPlace& p = *fits.front();
        field = p.field, why = p.why, window = p.window, screen = p.screen, command = p.command;
      }
      if (field.empty() && in.table == "特記仕様書")
        if (const SpecOpenRow* r = specRow(where)) {
          for (const SpecInputField& f : specInputFields())
            if (f.work == r->work && f.item == r->item) field = "spec_inputs." + f.key;
          if (window.empty()) window = r->place.window, screen = r->place.screen, command = r->place.command;
          item = r->item;
        }
      // The way of the ventilation is given, its figures are not: those are what is open.
      if (field == "structural_specs.underfloor_vent") {
        const std::string way = standardFieldValue(document, field);
        const std::vector<const char*> figures = way == "vents"     ? std::vector<const char*>{"vent_spacing_mm", "vent_area_cm2"}
                                                 : way == "packing" ? std::vector<const char*>{"packing_cm2_per_m"}
                                                                    : std::vector<const char*>{};
        std::vector<std::string> empty;
        for (const char* f : figures)
          if (const std::string id = std::string("structural_specs.") + f; standardFieldValue(document, id).empty()) empty.push_back(id);
        if (!empty.empty()) {
          for (const std::string& id : empty) {
            if (std::any_of(out.begin(), out.end(), [&](const StandardOpen& o) { return o.field == id; })) continue;
            out.push_back(openOf(*standardField(id)));
            out.back().drawing = drawingOf(in);
            out.back().sheets = in.sheets;
          }
          continue;
        }
      }
      const auto openField = [&](const std::string& id, const std::string& reason) {
        auto it = std::find_if(out.begin(), out.end(), [&](const StandardOpen& o) { return o.field == id; });
        if (it == out.end()) {
          out.push_back(openOf(*standardField(id)));
          it = out.end() - 1;
          it->drawing = drawingOf(in);
        }
        for (const std::string& s : in.sheets) addOnce(it->sheets, s);
        if (!reason.empty()) reasons.emplace(id, reason);
      };
      if (!field.empty()) {
        openField(field, why);
        for (std::size_t k = 1; k < fits.size(); ++k) openField(fits[k]->field, fits[k]->why);
        continue;
      }
      const auto [at, fresh] = here.emplace(why + "|" + window + "|" + screen, out.size());
      if (fresh) {
        StandardOpen o;
        o.drawing = drawingOf(in);
        o.what = in.table.empty() || in.column.empty() ? in.what : in.column;
        o.window = window, o.screen = screen, o.command = command, o.item = item;
        o.why = !why.empty() ? why : !window.empty() ? "標準の行がまだ有りません。人が決めます" : "入れる欄がこの一覧に登録されていません（図の言葉のまま）";
        o.state = "person";
        o.sheets = in.sheets;
        out.push_back(std::move(o));
      }
      addOnce(out[at->second].where, where);
    }
  }
  for (StandardOpen& o : out)
    if (!o.field.empty()) {
      o.choices = choicesOf(document, table, o.field, facts);
      judge(o, reasons.count(o.field) ? reasons.at(o.field) : std::string());
      if (const std::string now = standardFieldValue(document, o.field); !now.empty()) {  // filled, and a sheet still says so: a part of it
        o.state = "person";
        o.why = "欄には値が入っています（" + now + "）。図に「未入力」と残っている所は、欄の窓で見ます";
        for (StandardChoice& c : o.choices)
          if (c.problem.empty()) c.problem = "もう値が入っています";
      }
    }
  std::vector<std::string> kinds;
  for (const StandardOpen& o : out) addOnce(kinds, o.drawing);
  std::stable_sort(out.begin(), out.end(), [&](const StandardOpen& a, const StandardOpen& b) {
    return std::find(kinds.begin(), kinds.end(), a.drawing) < std::find(kinds.begin(), kinds.end(), b.drawing);
  });
  return out;
}

std::vector<StandardOpen> standardAgain(const Document& document, const StandardTable& table) {
  std::vector<StandardOpen> out;
  const auto problems = standardMarkProblems(document);
  if (problems.empty()) return out;
  const auto facts = standardFacts(document);
  for (const auto& [field, problem] : problems) {
    if (!standardField(field)) continue;
    StandardOpen o = openOf(document, field);
    o.drawing = "要確認：入れた時と条件が変わった標準の値";
    o.now = standardFieldValue(document, field);
    if (ofPlaces(field)) {  // lane stdspec3: those places alone, and what they have
      const std::map<std::string, std::string> there = placeProblems(document).at(field);
      const std::vector<PlaceOf> all = placesOf(document, field);
      std::vector<std::string> values;
      for (const PlaceOf& p : all)
        if (there.count(p.id)) addOnce(values, p.value);
      o.now = joined(values, "・");
      if (there.size() < all.size()) {
        o.where.push_back(std::to_string(all.size()) + " か所のうち " + std::to_string(there.size()) + " か所");
        for (const auto& [id, why] : there)
          if (const auto at = id.find('@'); at != std::string::npos) o.where.push_back("位置 " + id.substr(at + 1));
      }
    }
    o.choices = choicesOf(document, table, field, facts, true);
    judge(o, "今の条件に合う標準の行がありません。人が決めます");
    o.why = problem + (o.why.empty() ? std::string() : "。" + o.why);
    out.push_back(std::move(o));
  }
  return out;
}

std::vector<StandardOpen> standardExtras(const Document& document, const std::vector<StandardOpen>& open, const StandardTable& table) {
  const auto facts = standardFacts(document);
  std::vector<StandardOpen> out;
  for (const StandardField& f : standardFields()) {
    if (!anyRow(table, f.id) || (ofFamily(f.id, kWood) && !woodJointAsked(document, keyOf(f.id)))) continue;
    std::vector<std::string> ids{f.id};
    if (ofFamily(f.id, kDetail)) {
      ids.clear();
      for (const DetailOf& d : detailsWith(document, f.id)) ids.push_back(f.id + "#" + d.id);
    }
    for (const std::string& id : ids) {
      if (std::any_of(open.begin(), open.end(), [&](const StandardOpen& o) { return o.field == id; })) continue;
      StandardOpen o = openOf(document, id);
      o.choices = choicesOf(document, table, id, facts);
      if (o.usable() == 0 || !standardFieldValue(document, id).empty()) continue;
      o.drawing = "入れた時だけ図に出る物";
      judge(o, {});
      out.push_back(std::move(o));
    }
  }
  return out;
}

// ---- the note on the paper
namespace {
std::string noteOf(const Document& document, const std::vector<std::vector<std::string>>& texts) {
  std::vector<std::pair<std::string, std::string>> by;  // a paper -> its items
  std::string asked;  // those whose condition the model no longer fits
  // Lane stdspec3: a joint's values stand in one line of their joint (WoodJoints.h line), broken on a figure: read through the breaks.
  const WoodJoints joints = woodJointsOf(document);
  std::string through, joint;  // joint: the one the last item is of
  const auto close = [](std::string s) {
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    return s;
  };
  if (!joints.values.empty())
    for (const auto& row : texts)
      for (const std::string& s : row) through += close(s);
  const auto jointFound = [&](const std::string& field) {
    const WoodJointField* f = woodJointField(keyOf(field));
    if (!f) return false;
    const std::string line = joints.line(f->group), head = std::string(woodJointGroupLabel(f->group)) + "：", kind = joints.words(f->key);
    if (line.size() > head.size() && has(through, close(line.substr(head.size())))) return true;
    const char* plan = f->key == "sill_splice_kind" ? "土台の継手は" : f->key == "beam_splice_kind" ? "梁の継手は" : f->key == "beam_end_kind" ? "梁の端の仕口は" : f->key == "beam_splice_upper" ? "上木は" : nullptr;
    return plan && has(through, close(plan + kind));
  };
  for (const StandardMark& m : standardMarks(document)) {
    if (m.field == kSourceField) continue;
    const StandardField* field = standardField(m.field);
    if (!field) continue;
    // The foundation's can be several figures (two 人通口): any of them. Its drawings write a length as times the bar too (「重ね 40d＝520」).
    std::vector<std::string> values, times;
    for (const std::string& one : m.field.rfind("foundation_", 0) == 0 ? split(m.value, "・") : std::vector<std::string>{m.value}) {
      values.push_back(shown(m.field, one));
      for (const auto& [name, words] : {std::pair{"foundation_rebar.lap", "重ね "}, std::pair{"foundation_rebar.anchorage", "定着 "}, std::pair{"foundation_rebar.hook_tail", "余長 "}})
        if (m.field == name) times.push_back(words + one + "d");
    }
    // A short value (「なし」) is this input's only beside its name.
    const bool found = ofFamily(m.field, kWood) ? jointFound(m.field) : std::any_of(texts.begin(), texts.end(), [&](const std::vector<std::string>& row) {
      const auto says = [&](const std::string& part) { return std::any_of(row.begin(), row.end(), [&](const std::string& s) { return has(s, part); }); };
      return std::any_of(times.begin(), times.end(), says) ||
             std::any_of(values.begin(), values.end(), [&](const std::string& value) { return says(value) && (letters(value) >= 6 || says(field->paper.empty() ? field->label : field->paper)); });
    });
    if (!found) continue;
    const std::string some = m.places < m.of ? std::to_string(m.of) + " か所のうち " + std::to_string(m.places) + " か所の " + m.value + "、" : std::string();
    if (!m.problem.empty()) {
      const std::string one = field->label + "（" + some + m.problem + "）";
      if (!has(asked, one)) asked += (asked.empty() ? "" : "、") + one;
      continue;
    }
    auto it = std::find_if(by.begin(), by.end(), [&](const auto& b) { return b.first == m.source; });
    if (it == by.end()) it = by.insert(by.end(), {m.source, {}});
    // Lane stdspec3: some of its places only: which figure is the standard's, the others are a person's (or another standard's).
    std::string label = field->label;
    if (ofFamily(m.field, kWood)) {  // the joint's name once for its values
      const std::string name = label.substr(0, label.find("：") + std::string("：").size());
      if (joint == m.source + name) label = label.substr(name.size());
      joint = m.source + name;
    }
    const std::string item = label + "（" + some + m.at + "）";  // (two balconies with the same value: once)
    if (!has("・" + it->second + "・", "・" + item + "・")) it->second += (it->second.empty() ? "" : "・") + item;
  }
  std::string out;
  for (const auto& [paper, items] : by) out += (out.empty() ? "" : "、") + items + "＝" + paper;
  if (!out.empty()) out = "標準の仕様による値：" + out + "。";
  if (!asked.empty()) out += "要確認：標準の仕様から入れた値で、その標準の条件が今のモデルと合わない物：" + asked + "。";
  return out;
}
void addNote(std::vector<std::string>& notes, std::string note) {
  if (!note.empty() && std::find(notes.begin(), notes.end(), note) == notes.end()) notes.push_back(std::move(note));
}
}  // namespace

const std::vector<StandardShape>& standardShapes() {
  static const std::vector<StandardShape> all = [] {
    std::vector<StandardShape> out;
    for (const auto& s : draw::parts::partSources()) out.push_back({"部分詳細図", s.part, s.sizes, s.assumed, s.url, s.read});
    for (const auto& s : draw::hardware::hardwareSources()) out.push_back({"構造詳細図", s.part, s.sizes, s.assumed, s.url, s.read});
    // Lane basestd1: under the foundation (GroundWork's laidLayers).
    for (const auto& [id, part] : {std::pair{"ground-base-kokyo-r7", "地業（砕石）"}, {"ground-blinding-kokyo-r7", "捨てコンクリート"}, {"damp-film-kokyo-r7", "防湿シート"}})
      for (const StandardRow& r : standardSpecs().rows)
        if (r.id == id) out.push_back({"基礎の断面・部分詳細図・基礎伏図の注・特記仕様書", part, r.value, "幅（コンクリートと同じ）", r.url, r.read});
    return out;
  }();
  return all;
}

void noteStandardValues(const Document& document, draw::Table& table) {
  if (!has(document.settings().projectOutline, kKey)) return;
  std::vector<std::vector<std::string>> texts = table.rows;
  for (const std::string& n : table.notes) texts.push_back({n});
  addNote(table.notes, noteOf(document, texts));
}
void noteStandardValues(const Document& document, draw::View& view) {
  if (!has(document.settings().projectOutline, kKey)) return;
  std::vector<std::vector<std::string>> texts;
  for (const std::string& n : view.calculationNotes) texts.push_back({n});
  for (const std::string& n : view.notes) texts.push_back({n});
  for (const draw::Item& i : view.items)
    if (i.kind == draw::Item::Kind::Text) texts.push_back({i.text});
  addNote(view.calculationNotes, noteOf(document, texts));
}
}  // namespace sbr::doc
