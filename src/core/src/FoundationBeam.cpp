// Lane fbeam1: see sbr/doc/FoundationBeam.h and docs/lanes/structurecalc.md.
#include "sbr/doc/FoundationBeam.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <set>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PileSheets.h"
#include "sbr/geom/RoomRegions.h"
#include "PublicSources.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
using geom::PlanPoint;
using Loop = std::vector<PlanPoint>;

constexpr const char* kKey = "foundation_beams";
const std::string kWhere = "ツール › 基礎 › 基礎梁と底盤の曲げ・せん断...（AI は set_foundation_beams）";
constexpr double kUnitShear = 1.96;    // kN/m of 壁倍率 1: 昭56建告1100号 第三第1項第一号, 0.0196 kN/cm (as lanes joint1 and wallasd1)
constexpr double kInflection = 0.5;    // y: the N value's B of a column inside (審査マニュアル p.101)
constexpr double kPoisson = 0.2;       // of the plate; it only adds to the middle's moments
constexpr double kGapMm = 250;         // the sills are cut where another crosses: the same stem goes on
constexpr int kSteps = 48;             // of a span
constexpr const char* kLawSteel = "令第90条 表二・平12建告第2464号 第1";
constexpr const char* kLawConcrete = "令第91条・平12建告第1450号 第2";
constexpr const char* kLawCheck = "令第82条第一号〜第三号・平12建告第1347号 第2";
constexpr const char* kLawSlab = "平12建告第1459号 第1（t／lx ＞ 1／30）";

std::string num(double v, int digits = 2) {
  const double p = std::pow(10.0, digits);
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", digits, std::round(v * p) / p);
  std::string s = b;
  if (s.find('.') != std::string::npos) {
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
  }
  return s == "-0" ? "0" : s;
}
std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
json member(const json& j, const std::string& key) { return j.is_object() && j.contains(key) && j.at(key).is_object() ? j.at(key) : json::object(); }
std::string str(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string(); }
std::optional<double> val(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? std::optional<double>(j.at(key).get<double>()) : std::nullopt;
}
void once(std::vector<std::string>& list, const std::string& text) {
  if (std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
std::string joined(const std::vector<std::string>& list) {
  std::string out;
  for (const auto& s : list) out += (out.empty() ? "" : "・") + s;
  return out;
}

// ---- Inputs ----
struct Refused {
  std::string message;
};
void onlyKeys(const json& j, std::initializer_list<const char*> keys, const std::string& where) {
  if (!j.is_object()) throw Refused{where + " は object で入れます"};
  for (const auto& [key, v] : j.items()) {
    (void)v;
    if (std::any_of(keys.begin(), keys.end(), [&](const char* k) { return key == k; })) continue;
    std::string list;
    for (const char* k : keys) list += (list.empty() ? "" : "・") + std::string(k);
    throw Refused{where + "に「" + key + "」はありません（使えるのは " + list + "）"};
  }
}
struct Number {
  const char *key, *name;
  double low, high;  // low: not itself allowed unless it is under 0 or `zero`
  bool zero = false;
};
std::string sourceIn(const json& j, const std::string& where) {
  if (!j.contains("source") || !j.at("source").is_string()) throw Refused{where + "の出典（source）が要ります"};
  std::string s = j.at("source").get<std::string>();
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
  if (s.empty()) throw Refused{where + "の出典（source）が要ります"};
  if (s.size() > 600 || s.find('\n') != std::string::npos) throw Refused{where + "の出典は 1 行、200 字までです"};
  return s;
}
void numbersIn(const json& v, json& out, std::initializer_list<Number> numbers, const std::string& where) {
  for (const Number& n : numbers) {
    if (!v.contains(n.key) || v.at(n.key).is_null()) continue;
    const json& given = v.at(n.key);
    if (!given.is_number() || !std::isfinite(given.get<double>())) throw Refused{where + "の" + n.name + "は数で入れます"};
    const double d = given.get<double>();
    if (d < n.low || d > n.high || (!n.zero && d <= n.low))
      throw Refused{where + "の" + n.name + "は " + num(n.low) + (n.zero ? " 以上 " : " より大きく ") + num(n.high) + " 以下で入れます"};
    out[n.key] = d;
  }
}
json barIn(const json& v, const std::string& where, bool pitch) {
  if (pitch) onlyKeys(v, {"bar", "pitch", "hook"}, where);
  else onlyKeys(v, {"bar", "count"}, where);
  const auto bar = parseRebarBar(str(v, "bar"));
  if (!bar || !barAreaMm2(bar->deformed, bar->dia)) throw Refused{where + "の鉄筋（bar）は \"D13\" や \"φ9\" の形で書きます"};
  json out = {{"bar", bar->text}};
  if (pitch) {
    numbersIn(v, out, {{"pitch", "間隔", 10, 2000, true}}, where);
    if (!out.contains("pitch")) throw Refused{where + "の間隔（pitch mm）が要ります"};
    if (v.contains("hook") && !v.at("hook").is_boolean()) throw Refused{where + "のフック（hook）は true か false です"};
    out["hook"] = v.value("hook", false);
  } else {
    if (v.contains("count") && (!v.at("count").is_number_integer() || v.at("count").get<int>() < 1 || v.at("count").get<int>() > 20)) throw Refused{where + "の本数（count）は 1〜20 です"};
    out["count"] = v.value("count", 1);
  }
  return out;
}
void barsIn(const json& v, json& out, std::initializer_list<std::pair<const char*, const char*>> bars, const std::string& where) {
  for (const auto& [key, name] : bars)
    if (v.contains(key) && !v.at(key).is_null()) out[key] = barIn(v.at(key), where + "の" + name, std::string(key) == "vertical");
}
json groupIn(const std::string& key, const json& v) {  // one of the plain groups
  json out = json::object();
  const auto one = [&](const Number& n, const std::string& where) {
    onlyKeys(v, {n.key, "source"}, where);
    numbersIn(v, out, {n}, where);
    if (!out.contains(n.key)) throw Refused{where + "の値（" + n.key + "）が要ります"};
    out["source"] = sourceIn(v, where);
  };
  if (key == "steel") {
    onlyKeys(v, {"grade", "source"}, "鉄筋");
    const std::string grade = str(v, "grade");
    const auto bar = rebarStress(grade, true, 13), round = rebarStress(grade, false, 9);
    if (!bar && !round) throw Refused{"鉄筋の種類は、平12建告第2464号 第1の表の名前か SD295（SD295・SD295A・SD295B・SD345・SD390・SDR235・SR235・SR295・SRR235）で入れます"};
    out["grade"] = bar ? bar->grade : round->grade, out["source"] = sourceIn(v, "鉄筋");
  } else if (key == "concrete") one({"fc_n_mm2", "設計基準強度 F", 0, 200}, "コンクリート");
  else if (key == "young") one({"n", "値", 1, 50, true}, "ヤング係数比");
  else if (key == "shear_factor") one({"value", "値", 1, 10, true}, "短期のせん断力の割増し");
  else if (key == "short_shear") one({"ratio", "値", 1, 2, true}, "コンクリートの短期の許容せん断応力度の、長期に対する比");
  else if (key == "unit_shear") one({"kn_m", "値", 0, 20}, "壁倍率 1 あたりの耐力");
  else if (key == "short_pressure") one({"kn_m2", "値", 0, 1e4}, "短期の端の接地圧（底盤の自重を除く）");
  else if (key == "inflection") one({"y", "値", 0, 1}, "壁の反曲点の高さの比");
  else if (key == "faces") {
    const std::string where = "鉄筋の中心までの距離";
    onlyKeys(v, {"beam_top_mm", "beam_bottom_mm", "slab_top_mm", "slab_bottom_mm", "source"}, where);
    numbersIn(v, out, {{"beam_top_mm", "基礎梁の上端", 0, 1000}, {"beam_bottom_mm", "基礎梁の下端", 0, 1000}, {"slab_top_mm", "底盤の上端", 0, 1000}, {"slab_bottom_mm", "底盤の下端", 0, 1000}}, where);
    if (out.empty()) throw Refused{where + "は、どれか 1 つの値が要ります"};
    out["source"] = sourceIn(v, where);
  } else {  // slab_table
    const std::string where = "底盤の係数の表";
    onlyKeys(v, {"fixed4", "pin1", "pin2", "pin4", "source"}, where);
    for (const auto& [row, name] : {std::pair<const char*, const char*>{"fixed4", "4 辺固定"}, {"pin1", "1 辺ピン"}, {"pin2", "隣り合う 2 辺ピン"}, {"pin4", "4 辺ピン"}}) {
      if (!v.contains(row)) throw Refused{where + "は 4 つの行（fixed4・pin1・pin2・pin4）が要ります"};
      onlyKeys(v.at(row), {"x_end", "x_mid", "y_end", "y_mid"}, where + "の" + name);
      json r = json::object();
      numbersIn(v.at(row), r, {{"x_end", "短辺方向の端", 0, 1000, true}, {"x_mid", "短辺方向の中央", 0, 1000, true}, {"y_end", "長辺方向の端", 0, 1000, true}, {"y_mid", "長辺方向の中央", 0, 1000, true}}, where + "の" + name);
      if (r.size() != 4) throw Refused{where + "の" + name + "は 4 つの数（x_end・x_mid・y_end・y_mid。M ＝ σLx²÷この数、0 は曲げ無し）が要ります"};
      out[row] = r;
    }
    out["source"] = sourceIn(v, where);
  }
  return out;
}
json entryIn(const std::string& group, const std::string& name, const json& v) {  // one entry of the groups by name
  json out = json::object();
  std::string where;
  if (group == "pressure") {
    where = name == "all" ? std::string("接地圧") : "区画「" + name + "」の接地圧";
    onlyKeys(v, {"kn_m2", "source"}, where);
    numbersIn(v, out, {{"kn_m2", "値", 0, 1e4}}, where);
  } else if (group == "walls") {
    where = "壁「" + name + "」";
    onlyKeys(v, {"plus_kn", "minus_kn", "source"}, where);
    numbersIn(v, out, {{"plus_kn", "＋へ押す時の耐力", 0, 1e4, true}, {"minus_kn", "−へ押す時の耐力", 0, 1e4, true}}, where);
    if (out.size() == 1) throw Refused{where + "は、押す向きごとの耐力（plus_kn と minus_kn）が両方要ります"};
  } else if (group == "storey_ratio") {
    where = "階「" + name + "」の検定比";
    onlyKeys(v, {"X", "Y", "source"}, where);
    numbersIn(v, out, {{"X", " X", 0, 1000}, {"Y", " Y", 0, 1000}}, where);
  } else if (group == "beams") {
    where = "基礎梁「" + name + "」";
    onlyKeys(v, {"w_kn_m", "wa_kn_m", "wb_kn_m", "width_mm", "depth_mm", "top", "bottom", "vertical", "source"}, where);
    numbersIn(v, out, {{"w_kn_m", "等分布荷重", 0, 1e4, true}, {"wa_kn_m", "等分布荷重（中央の曲げ用）", 0, 1e4, true}, {"wb_kn_m", "等分布荷重（端の曲げ用）", 0, 1e4, true}, {"width_mm", "幅", 0, 5000}, {"depth_mm", "せい", 0, 5000}}, where);
    if (!out.contains("w_kn_m") && (out.contains("wa_kn_m") || out.contains("wb_kn_m"))) throw Refused{where + "は、曲げ用の荷重だけでなく w_kn_m も要ります"};
    barsIn(v, out, {{"top", "上端主筋"}, {"bottom", "下端主筋"}, {"vertical", "縦の補強筋"}}, where);
  } else if (group == "slabs") {
    where = "区画「" + name + "」の底盤の筋";
    onlyKeys(v, {"bar", "pitch", "layers", "source"}, where);
    json bar = v;
    bar.erase("layers"), bar.erase("source");
    out = barIn(bar, where, true);
    out.erase("hook");
    if (v.contains("layers") && v.at("layers") != 1 && v.at("layers") != 2) throw Refused{where + "の段（layers）は 1 か 2 です"};
    out["layers"] = v.value("layers", 1);
  } else {
    where = "開口「" + name + "」の補強した断面";
    onlyKeys(v, {"width_mm", "depth_mm", "top", "bottom", "top_face_mm", "bottom_face_mm", "source"}, where);
    numbersIn(v, out, {{"width_mm", "幅", 0, 5000}, {"depth_mm", "せい", 0, 5000}, {"top_face_mm", "上端から筋の中心", 0, 1000}, {"bottom_face_mm", "下端から筋の中心", 0, 1000}}, where);
    barsIn(v, out, {{"top", "上の筋"}, {"bottom", "下の筋"}}, where);
  }
  if (out.empty()) throw Refused{where + "は、値が要ります"};
  out["source"] = sourceIn(v, where);
  return out;
}
constexpr const char* kNamed[] = {"pressure", "walls", "storey_ratio", "beams", "slabs", "openings"};
json merged(json now, const json& edit) {
  onlyKeys(edit, {"steel", "concrete", "young", "short_shear", "short_pressure", "shear_factor", "unit_shear", "inflection", "faces", "slab_table", "pressure", "walls", "storey_ratio", "beams", "slabs", "openings"},
           "基礎梁と底盤の入力");
  for (const auto& [key, v] : edit.items()) {
    const bool named = std::any_of(std::begin(kNamed), std::end(kNamed), [&, k = key](const char* n) { return k == n; });
    if (v.is_null()) {
      now.erase(key);
    } else if (!named) {
      if (!v.is_object()) throw Refused{key + " は object で入れます"};
      if (v.empty()) now.erase(key);
      else now[key] = groupIn(key, v);
    } else {
      if (!v.is_object()) throw Refused{key + " は {名前: {...}} で入れます"};
      json all = member(now, key);
      for (const auto& [name, one] : v.items()) {
        if (one.is_null()) all.erase(name);
        else all[name] = entryIn(key, name, one);
      }
      if (all.size() > 2000) throw Refused{key + " は 2000 行までです"};
      now.erase(key);
      if (!all.empty()) now[key] = all;
    }
  }
  return now;
}

// ---- Plan geometry ----
double cross(const PlanPoint& u, const PlanPoint& v) { return u.x * v.y - u.y * v.x; }
PlanPoint minus(const PlanPoint& a, const PlanPoint& b) { return {a.x - b.x, a.y - b.y}; }
bool insideLoop(const Loop& l, const PlanPoint& p) {
  bool in = false;
  for (std::size_t i = 0, j = l.size() - 1; i < l.size(); j = i++)
    if ((l[i].y > p.y) != (l[j].y > p.y) && p.x < (l[j].x - l[i].x) * (p.y - l[i].y) / (l[j].y - l[i].y) + l[i].x) in = !in;
  return in;
}
double toEdge(const PlanPoint& p, const PlanPoint& a, const PlanPoint& b) {
  const PlanPoint ab = minus(b, a), ap = minus(p, a);
  const double len = ab.x * ab.x + ab.y * ab.y, t = len > 0 ? std::clamp((ap.x * ab.x + ap.y * ab.y) / len, 0.0, 1.0) : 0;
  return std::hypot(ap.x - t * ab.x, ap.y - t * ab.y);
}

struct Region {
  std::vector<Loop> loops;
  std::string key, name;
  double areaM2 = 0, x0 = 0, x1 = 0, y0 = 0, y1 = 0;  // mm
  std::optional<double> sigma;                        // kN/m2
  std::string sigmaFrom;
  double split = 0;                                   // the 45-degree split's area found along the beams, m2
};
struct Opening {
  std::string key, kind;  // passage | entrance
  double from = 0, to = 0;  // mm along the beam
  double depth = 0;         // what is left, mm
  json bar;                 // the 人通口's own 横筋 ({bar, count})
};
struct Span {
  double from = 0, to = 0;  // m
  SpanForces own, middle, ends;  // under w, wA, wB
  bool wall = false;
};
struct Beam {
  std::string key, name;
  PlanPoint a, u;            // start, unit direction
  double length = 0;         // mm
  bool cantilever = false, outer = false;
  int number = 0;
  double loadKn = 0;
  std::vector<std::string> regions;  // the 区画 beside it
  std::vector<Span> spans;           // one, between the crossing foundation beams (docs/406 その 41)
  std::vector<Span> cut;             // lane structfig1: the same cut at the columns and the walls' ends: only so that no force falls under theirs
  std::vector<double> posts;         // mm along it
  std::vector<FootLoad> feet[2];     // the push to +, to −
  std::vector<std::string> feetText;
  std::vector<std::string> longLacks, shortLacks;
  double nm[2] = {0, 0};
  struct Beside {
    std::size_t span, step;
    const Region* region;
  };
  std::vector<Beside> sides;  // of a 布基礎: the 区画 on each side of every step
  double grow = 1;  // lane structaudit2: the short term's ground pressure over the long term's
  std::vector<Opening> openings;
};
struct Plan {
  ObjectId id;
  std::string name;
  json in, manifest;
  bool mat = false;
  std::vector<Region> regions;
  std::vector<Beam> beams;
};
struct Segment {
  int a = 0, b = 0, run = 0;
  double from = 0, to = 0;
  bool hanging = false;
};
struct Run {
  PlanPoint o, u;
  double from = 0, to = 0;
  std::vector<std::pair<double, int>> nodes;
};

struct Study {
  Study(const Document& document, json inputs, FoundationBeamAnswers answers) : d(document), in(std::move(inputs)), from(std::move(answers)) {}
  const Document& d;
  json in;
  FoundationBeamAnswers from;
  std::vector<std::string> missing, notes;
  json rows = json::array(), out;
  bool over = false, open = false, any = false;

  void note(const std::string& t) { once(notes, t); }
  int oneSpans = 0;  // lane structfig1: the beams seen as one span between the crossing ones, and the longest
  double longestM = 0;
  void row(const std::string& part, const std::string& item, const std::string& value, const std::string& basis, const std::string& state) {
    rows.push_back({{"part", part}, {"item", item}, {"value", value}, {"basis", basis}, {"state", state}});
  }
  std::string placeName(double x0, double y0, double x1, double y1) const {
    std::string a = pileGridReference(d, x0, y0), b = pileGridReference(d, x1, y1);
    if (a.empty() || b.empty()) a = "(" + num(x0, 0) + ", " + num(y0, 0) + ")", b = "(" + num(x1, 0) + ", " + num(y1, 0) + ")";
    return a + "〜" + b;
  }
  static std::string keyOf(double x0, double y0, double x1, double y1) { return num(x0, 0) + "," + num(y0, 0) + "/" + num(x1, 0) + "," + num(y1, 0); }

  // ---- The materials ----
  std::string grade, gradeFrom;
  std::optional<double> concreteF;
  std::string concreteFrom;
  void readMaterials(const Plan& plan) {
    const json rebar = member(plan.in, "rebar"), steel = member(in, "steel"), concrete = member(in, "concrete");
    grade = str(steel, "grade"), gradeFrom = str(steel, "source");
    if (grade.empty()) grade = from.grade, gradeFrom = from.gradeFrom;
    if (grade.empty()) grade = str(rebar, "grade"), gradeFrom = "基礎の配筋の入力";
    concreteF = val(concrete, "fc_n_mm2"), concreteFrom = str(concrete, "source");
    if (!concreteF && from.concreteF) concreteF = from.concreteF, concreteFrom = from.concreteFrom;
    if (!concreteF) concreteF = val(rebar, "concrete_fc"), concreteFrom = "基礎の配筋の入力";
  }
  std::string gradeLack() const {
    if (grade.empty()) return "鉄筋の種類";
    return "鉄筋の種類（「" + grade + "」は平12建告第2464号の表に無いか、その形の筋に無い）";
  }

  double shortRatio() const { return val(member(in, "short_shear"), "ratio").value_or(2); }  // 令第91条: twice, or less by the person's source
  double shearStress(bool shortTerm) const { return concreteShearStress(concreteF.value_or(0), false) * (shortTerm ? shortRatio() : 1); }

  // ---- The plans ----
  std::vector<Plan> plans;
  bool pads = false;
  std::vector<std::string> blocked;
  void readPlans() {
    for (const Object& root : d.objects()) {
      const json manifest = json::parse(attr(root, "foundation_plan"), nullptr, false);
      if (!manifest.is_object() || !manifest.contains("inputs")) continue;
      Plan plan;
      plan.in = manifest.at("inputs"), plan.manifest = manifest, plan.id = root.id;
      const std::string type = plan.in.value("type", std::string("strip"));
      if (type == "pads") {
        pads = true;
        continue;
      }
      any = true;
      plan.mat = type == "mat";
      plan.name = root.name.empty() ? std::string(plan.mat ? "べた基礎" : "布基礎") : root.name;
      if (plan.in.contains("piles") && plan.in.at("piles").is_object()) {
        blocked.push_back(plan.name + "：くいのある基礎は扱っていません（荷重をくいが受けるので、力の流れが違う）");
        continue;
      }
      const auto checked = construction::checkFoundation(d, json{{"foundation", root.id}}.dump());
      if (!checked) {
        blocked.push_back(plan.name + "：" + checked.error());
        continue;
      }
      const json report = json::parse(*checked).at("plans").at(0);
      if (report.value("status", std::string()) != "current") {
        std::vector<std::string> why;
        for (const json& r : report.value("reasons", json::array())) why.push_back(r.get<std::string>());
        blocked.push_back(plan.name + "：基礎が今のモデルと合っていません（" + joined(why) + "）。基礎を作り直します");
        continue;
      }
      std::vector<std::pair<PlanPoint, PlanPoint>> lines;
      const auto point = [](const json& p) { return PlanPoint{p.at(0).get<double>(), p.at(1).get<double>()}; };
      for (const json& s : report.at("sources")) {
        lines.emplace_back(point(s.at("start")), point(s.at("end")));
        sillBottom = s.at("sill_bottom_z").get<double>();
      }
      for (const json& s : manifest.value("entrances", json::array())) lines.emplace_back(point(s.at("from")), point(s.at("to")));
      readRegions(plan, lines);
      readBeams(plan, lines);
      plans.push_back(std::move(plan));
    }
  }
  double sillBottom = 0;

  void readRegions(Plan& plan, const std::vector<std::pair<PlanPoint, PlanPoint>>& lines) {
    const double half = plan.in.value("stem_width", 150.0) / 2;
    std::vector<geom::PlanWall> walls;
    for (const auto& [a, b] : lines) walls.push_back({a, b, half, half});
    for (const auto& r : geom::roomRegions(walls).regions) {
      Region region;
      region.loops.push_back(r.centre);
      for (const auto& h : r.centreHoles) region.loops.push_back(h);
      region.areaM2 = r.centreArea / 1e6;
      region.x0 = region.y0 = 1e300, region.x1 = region.y1 = -1e300;
      for (const auto& q : r.centre)
        region.x0 = std::min(region.x0, q.x), region.x1 = std::max(region.x1, q.x), region.y0 = std::min(region.y0, q.y), region.y1 = std::max(region.y1, q.y);
      region.name = placeName(region.x0, region.y0, region.x1, region.y1);
      region.key = keyOf(region.x0, region.y0, region.x1, region.y1);
      {
        const json given = member(in, "pressure"), own = member(given, region.key), all = member(given, "all");
        if (const auto v = val(own, "kn_m2")) region.sigma = v, region.sigmaFrom = "人の入力：" + str(own, "source");
        else if (const auto it = from.regionKnM2.find(region.name); it != from.regionKnM2.end()) region.sigma = it->second, region.sigmaFrom = from.pressureFrom;
        else if (const auto w = val(all, "kn_m2")) region.sigma = w, region.sigmaFrom = "人の入力（全部の区画）：" + str(all, "source");
      }
      plan.regions.push_back(std::move(region));
    }
    std::sort(plan.regions.begin(), plan.regions.end(), [](const Region& a, const Region& b) {  // as lane ground3 numbers them
      if (std::abs(a.y1 - b.y1) > 1) return a.y1 > b.y1;
      if (std::abs(a.x0 - b.x0) > 1) return a.x0 < b.x0;
      return a.y0 > b.y0;
    });
  }
  static Region* regionAt(Plan& plan, const PlanPoint& p) {
    for (auto& r : plan.regions) {
      bool in = false;
      for (const auto& l : r.loops) in = in != insideLoop(l, p);
      if (in) return &r;
    }
    return nullptr;
  }

  // The straight 立上り between the crossing ones; one that ends free is a 片持ち (and holds no other).
  void readBeams(Plan& plan, const std::vector<std::pair<PlanPoint, PlanPoint>>& lines) {
    std::vector<Run> runs;
    {
      struct Piece {
        PlanPoint u;
        double off, from, to;
      };
      std::vector<Piece> pieces;
      for (const auto& [a, b] : lines) {
        const double len = std::hypot(b.x - a.x, b.y - a.y);
        if (len < 1) continue;
        PlanPoint u{(b.x - a.x) / len, (b.y - a.y) / len};
        if (u.x < -1e-6 || (std::abs(u.x) <= 1e-6 && u.y < 0)) u = {-u.x, -u.y};
        const double s = a.x * u.x + a.y * u.y, t = b.x * u.x + b.y * u.y;
        pieces.push_back({u, cross(u, a), std::min(s, t), std::max(s, t)});
      }
      std::vector<bool> used(pieces.size(), false);
      for (std::size_t i = 0; i < pieces.size(); ++i) {
        if (used[i]) continue;
        std::vector<Piece> same;
        for (std::size_t j = i; j < pieces.size(); ++j)
          if (!used[j] && std::abs(cross(pieces[i].u, pieces[j].u)) < 1e-4 && std::abs(pieces[i].off - pieces[j].off) < 5) used[j] = true, same.push_back(pieces[j]);
        std::sort(same.begin(), same.end(), [](const Piece& p, const Piece& q) { return p.from < q.from; });
        const auto put = [&](double f, double t) { runs.push_back({{-same[0].off * same[0].u.y, same[0].off * same[0].u.x}, same[0].u, f, t, {}}); };
        double f = same[0].from, t = same[0].to;
        for (const Piece& p : same) {
          if (p.from > t + kGapMm) put(f, t), f = p.from;
          t = p.from > t + kGapMm ? p.to : std::max(t, p.to);
        }
        put(f, t);
      }
    }
    std::vector<PlanPoint> nodes;
    const auto nodeOf = [&](const PlanPoint& p) {
      for (std::size_t i = 0; i < nodes.size(); ++i)
        if (std::hypot(nodes[i].x - p.x, nodes[i].y - p.y) < 10) return static_cast<int>(i);
      nodes.push_back(p);
      return static_cast<int>(nodes.size() - 1);
    };
    const auto on = [](const Run& r, double t) { return PlanPoint{r.o.x + r.u.x * t, r.o.y + r.u.y * t}; };
    for (std::size_t i = 0; i < runs.size(); ++i)
      for (std::size_t j = i + 1; j < runs.size(); ++j) {
        const double k = cross(runs[i].u, runs[j].u);
        if (std::abs(k) < 1e-3) continue;
        const PlanPoint w = minus(runs[j].o, runs[i].o);
        const double s = cross(w, runs[j].u) / k, t = cross(w, runs[i].u) / k;
        if (s < runs[i].from - kGapMm || s > runs[i].to + kGapMm || t < runs[j].from - kGapMm || t > runs[j].to + kGapMm) continue;
        const int n = nodeOf(on(runs[i], s));
        runs[i].nodes.emplace_back(s, n), runs[j].nodes.emplace_back(t, n);
      }
    std::vector<Segment> segments;
    for (std::size_t r = 0; r < runs.size(); ++r) {
      Run& run = runs[r];
      std::sort(run.nodes.begin(), run.nodes.end());
      if (run.nodes.empty() || run.from < run.nodes.front().first - kGapMm) run.nodes.insert(run.nodes.begin(), {run.from, nodeOf(on(run, run.from))});
      if (run.to > run.nodes.back().first + kGapMm) run.nodes.emplace_back(run.to, nodeOf(on(run, run.to)));
      for (std::size_t i = 1; i < run.nodes.size(); ++i)
        if (run.nodes[i].second != run.nodes[i - 1].second) segments.push_back({run.nodes[i - 1].second, run.nodes[i].second, static_cast<int>(r), run.nodes[i - 1].first, run.nodes[i].first, false});
    }
    std::vector<int> degree(nodes.size(), 0);
    for (const auto& s : segments) ++degree[static_cast<std::size_t>(s.a)], ++degree[static_cast<std::size_t>(s.b)];
    for (bool more = true; more;) {
      more = false;
      for (auto& s : segments)
        if (!s.hanging && (degree[static_cast<std::size_t>(s.a)] == 1 || degree[static_cast<std::size_t>(s.b)] == 1))
          s.hanging = more = true, --degree[static_cast<std::size_t>(s.a)], --degree[static_cast<std::size_t>(s.b)];
    }
    for (std::size_t i = 0; i < segments.size(); ++i) {
      double f = segments[i].from, t = segments[i].to;
      const bool hanging = segments[i].hanging;
      // the same line goes on past a place where nothing that holds it crosses
      while (i + 1 < segments.size() && segments[i + 1].run == segments[i].run && segments[i + 1].a == segments[i].b && segments[i + 1].hanging == hanging &&
             (hanging ? degree[static_cast<std::size_t>(segments[i].b)] == 0 : degree[static_cast<std::size_t>(segments[i].b)] == 2))
        t = segments[++i].to;
      const Run& run = runs[static_cast<std::size_t>(segments[i].run)];
      Beam b;
      b.a = on(run, f), b.u = run.u, b.length = t - f, b.cantilever = hanging;
      const PlanPoint e = on(run, t);
      b.name = placeName(b.a.x, b.a.y, e.x, e.y), b.key = keyOf(b.a.x, b.a.y, e.x, e.y);
      plan.beams.push_back(std::move(b));
    }
    std::stable_sort(plan.beams.begin(), plan.beams.end(), [](const Beam& a, const Beam& b) {  // the X ones from the top, then the Y ones from the left
      const bool x = std::abs(a.u.x) >= std::abs(a.u.y), y = std::abs(b.u.x) >= std::abs(b.u.y);
      if (x != y) return x;
      const double p = x ? -a.a.y : a.a.x, q = x ? -b.a.y : b.a.x;
      if (std::abs(p - q) > 1) return p < q;
      return x ? a.a.x < b.a.x : a.a.y < b.a.y;
    });
    for (std::size_t i = 0; i < plan.beams.size(); ++i) plan.beams[i].number = static_cast<int>(i) + 1;
  }
  static std::optional<double> along(const Beam& b, const PlanPoint& p, double reach) {  // mm from its start, when on its line
    const PlanPoint v = minus(p, b.a);
    return std::abs(cross(b.u, v)) <= reach ? std::optional<double>(v.x * b.u.x + v.y * b.u.y) : std::nullopt;
  }

  void readPosts(Plan& plan) {
    const double reach = plan.in.value("stem_width", 150.0) / 2 + 1;
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, "kind");
      if ((kind != "column" && kind != "through_column") || attr(o, "display_only") == "true" || o.shape.IsNull()) continue;
      const Bnd_Box box = construction::lineBounds(d, o);
      if (box.IsVoid()) continue;
      const gp_Pnt low = box.CornerMin(), high = box.CornerMax();
      if (std::abs(low.Z() - sillBottom) > 600) continue;
      const PlanPoint p{(low.X() + high.X()) / 2, (low.Y() + high.Y()) / 2};
      for (auto& b : plan.beams)
        if (const auto t = along(b, p, reach); t && *t > -reach && *t < b.length + reach) b.posts.push_back(std::clamp(*t, 0.0, b.length));
    }
  }

  // ---- The walls ----
  struct Wall {
    std::string id, floor, where;
    int storey = 1;
    bool x = true;
    double line = 0, from = 0, to = 0;       // mm
    double heightM = 0, kn[2] = {0, 0}, factor = 1;
    std::vector<std::string> lacks;
    std::string text;
  };
  std::vector<Wall> walls;
  std::vector<std::string> wallLacks;
  double inflection = kInflection, shearFactor = 1;
  void readWalls() {
    inflection = val(member(in, "inflection"), "y").value_or(kInflection);
    shearFactor = val(member(in, "shear_factor"), "value").value_or(1);
    const double unit = val(member(in, "unit_shear"), "kn_m").value_or(kUnitShear);
    const auto made = construction::checkWallQuantity(d, "{}");
    json calc;
    if (made) calc = json::parse(construction::normalizeWallInputs(d.settings().wallCalculation));
    if (!made || calc.at("floors").empty() || calc.at("walls").empty()) {
      wallLacks.push_back("耐力壁（建築 › 木造の壁量 の階と壁の指定。AI は set_wall_calculation）");
      return;
    }
    const json& floors = calc.at("floors");
    std::map<std::string, int> storeyOf;
    std::map<std::string, std::string> floorName;
    for (std::size_t i = 0; i < floors.size(); ++i) {
      const std::string id = floors[i].at("id");
      storeyOf[id] = static_cast<int>(i) + 1, floorName[id] = floors[i].value("name", id);
      out["storeys"].push_back({{"id", id}, {"name", floorName[id]}});
      if (!floors[i].value("walls_complete", false)) wallLacks.push_back(floorName[id] + "の耐力壁を全部入れたという印（壁量計算の walls_complete）");
    }
    std::map<std::string, json> given;
    for (const auto& w : calc.at("walls")) given[w.at("id").get<std::string>()] = w;
    const json entries = member(member(calc, "table_snapshot"), "entries"), own = member(in, "walls"), ratios = member(in, "storey_ratio");
    const auto ratioOf = [&](const std::string& floor, const char* axis) -> std::optional<double> {
      if (const auto v = val(member(ratios, floor), axis)) return v;
      const auto it = from.storeyRatio.find(floor + "/" + axis);
      return it == from.storeyRatio.end() || it->second <= 0 ? std::nullopt : std::optional<double>(it->second);
    };
    bool plainBrace = false, whole = false;
    const json evaluated = json::parse(*made);
    for (const auto& r : evaluated.at("walls")) {
      Wall w;
      w.id = r.at("id"), w.floor = r.at("floor"), w.x = r.at("direction") == "X";
      w.storey = storeyOf.count(w.floor) ? storeyOf.at(w.floor) : 1;
      w.where = floorName[w.floor] + " の壁 " + w.id;
      if (!r.contains("start") || !r.contains("end") || !r.at("start").is_array() || !r.at("end").is_array()) {
        wallLacks.push_back(w.where + "の位置");
        continue;
      }
      const int k = w.x ? 0 : 1;
      const double a = r.at("start")[k], b = r.at("end")[k];
      w.from = std::min(a, b), w.to = std::max(a, b), w.line = r.at("start")[1 - k];
      const double length = (w.to - w.from) / 1000;
      const json& input = given.at(w.id);
      if (const auto h = val(input, "height_mm")) w.heightM = *h / 1000;
      else w.lacks.push_back(w.where + "の高さ（横架材の上端の間。壁量計算の壁の height_mm）");
      const json mine = member(own, w.id);
      const auto lane = from.wallKn.find(w.id);
      if (mine.contains("plus_kn")) {
        w.kn[0] = mine.at("plus_kn"), w.kn[1] = mine.at("minus_kn");
        w.text = "人の入力（" + str(mine, "source") + "）";
      } else if (lane != from.wallKn.end()) {
        w.kn[0] = lane->second.first, w.kn[1] = lane->second.second, w.text = from.wallFrom;
      } else if (r.value("status", std::string()) != "evaluated" || !r.contains("ratio") || !r.at("ratio").is_number()) {
        w.lacks.push_back(w.where + "の耐力（壁量計算で未評価）");
      } else {
        double ratio = r.at("ratio"), more = 0;
        for (const char* key : {"spec", "spec2"}) {
          const std::string spec = str(input, key);
          const json e = member(entries, spec);
          if (!e.value("brace", false) || spec.find("cross") != std::string::npos || str(e, "name").find("たすき") != std::string::npos) continue;
          const double plain = e.contains("combined") ? e.at("combined").value("brace", 0.0) : e.value("ratio", 0.0);
          more = plain >= 3 - 1e-9 ? 2.0 : plain >= 1.5 - 1e-9 ? 0.5 : 0.0;  // 審査マニュアル 表3-14, as the N value (ConstructionNValue.cpp)
        }
        w.kn[0] = w.kn[1] = (ratio + more) * unit * length;
        if (from.linked && !member(in, "unit_shear").contains("kn_m"))
          w.lacks.push_back("壁の短期許容せん断耐力（鉛直構面の検討）" + (from.wallWhy.empty() ? std::string() : "：" + from.wallWhy));
        w.text = "倍率 " + num(ratio) + (more > 0 ? " ＋ " + num(more) + "（片筋かいの、押される時の分）" : "") + " × " + num(unit) + " kN/m × " + num(length, 3) + " m";
        plainBrace = plainBrace || more > 0;
      }
      if (w.storey > 1) {
        const char* axis = w.x ? "X" : "Y";
        const auto up = ratioOf(w.floor, axis), low = ratioOf(floors[0].at("id"), axis);
        if (up && low) {
          double top = *up, bottom = *low;
          // Lane structaudit3: the storeys' greatest may be of different loads: each load's own quotient, and the greater of them.
          const std::string high = w.floor + "/" + axis, foot = floors[0].at("id").get<std::string>() + "/" + axis;
          if (!val(member(ratios, w.floor), axis) && !val(member(ratios, floors[0].at("id").get<std::string>()), axis)) {
            double most = -1;
            for (const auto* of : {&from.quakeRatio, &from.windRatio})
              if (const auto a = of->find(high), b = of->find(foot); a != of->end() && b != of->end() && b->second > 0 && a->second / b->second > most)
                most = a->second / b->second, top = a->second, bottom = b->second;
          }
          w.factor = std::min(1.0, top / bottom), w.text += "、上の階の低減 " + num(top) + " ÷ " + num(bottom) + "（1 まで）";
        }
        else {
          whole = true;
          if (from.linked) w.lacks.push_back("階の検定比（鉛直構面の検討。上の階の壁の力の低減）" + (from.wallWhy.empty() ? std::string() : "：" + from.wallWhy));
        }
      }
      walls.push_back(std::move(w));
    }
    if (plainBrace) note("片掛けの筋かいは、押す向きを見ずに、強い方（押される時）の耐力を両方の向きに使っています。向きごとの値は、鉛直構面の検討の答えか「壁の耐力」の入力で替えられます");
    if (whole) note("上の階の壁の耐力は、減らさずに足しています（階の検定比が分かれば、上の階÷1 階の比で減らします）");
  }
  // The feet's N on the beams. An upper wall's end goes down the post under it, or to the two posts beside it on its line by the lever.
  void placeWalls() {
    for (Wall& w : walls) {
      std::vector<Beam*> line;
      double reach = 76;
      for (Plan& plan : plans)
        for (Beam& b : plan.beams) {
          reach = plan.in.value("stem_width", 150.0) / 2 + 1;
          if (std::abs(w.x ? b.u.x : b.u.y) > 1 - 1e-6 && along(b, w.x ? PlanPoint{b.a.x, w.line} : PlanPoint{w.line, b.a.y}, reach)) line.push_back(&b);
        }
      const auto startOf = [&](const Beam& b) { return w.x ? b.a.x : b.a.y; };
      const double middle = (w.from + w.to) / 2;
      const auto beamAt = [&](double at) -> Beam* {  // at a joint of two: the one on the wall's side
        Beam* best = nullptr;
        double least = 1e300;
        for (Beam* b : line) {
          const double s = startOf(*b), e = s + b->length;
          if (at < s - reach || at > e + reach) continue;
          const double off = std::abs(std::clamp(at + (middle > at ? 1 : -1) * (reach + 1), s, e) - (at + (middle > at ? 1 : -1) * (reach + 1)));
          if (off < least) least = off, best = b;
        }
        return best;
      };
      if (!w.lacks.empty()) {
        bool under = false;
        for (Beam* b : line)
          if (w.to > startOf(*b) - 1 && w.from < startOf(*b) + b->length + 1) {
            under = true;
            for (const auto& l : w.lacks) once(b->shortLacks, l);
          }
        if (!under && blocked.empty())  // lane structaudit2: on no beam, nobody would ask for it
          for (const auto& l : w.lacks) once(missing, l), open = true;
        continue;
      }
      std::vector<double> posts;
      for (const Beam* b : line)
        for (const double p : b->posts) posts.push_back(startOf(*b) + p);
      std::sort(posts.begin(), posts.end());
      const double lengthM = (w.to - w.from) / 1000;
      bool lost = false;
      for (const bool low : {true, false}) {
        const double end = low ? w.from : w.to;
        std::vector<std::pair<double, double>> to;  // where, how much of it
        if (w.storey == 1) to.emplace_back(end, 1);
        else {
          const double* left = nullptr;
          const double* right = nullptr;
          for (const double& p : posts)
            if (p <= end + reach) left = &p;
            else if (!right) right = &p;
          if (left && std::abs(*left - end) <= reach) to.emplace_back(*left, 1);
          else if (left && right) to.emplace_back(*left, (*right - end) / (*right - *left)), to.emplace_back(*right, (end - *left) / (*right - *left));
          else if (left || right) to.emplace_back(left ? *left : *right, 1);
          else if (const Beam* b = beamAt(end)) {
            const double s = startOf(*b), share = std::clamp((end - s) / b->length, 0.0, 1.0);
            to.emplace_back(s, 1 - share), to.emplace_back(s + b->length, share);
          }
        }
        if (to.empty()) lost = true;
        for (const auto& [at, share] : to) {
          Beam* b = beamAt(at);
          if (!b) {
            lost = true;
            continue;
          }
          const double x = std::clamp((at - startOf(*b)) / 1000, 0.0, b->length / 1000);
          std::string text;
          for (const int k : {0, 1}) {
            const double n = inflection * w.kn[k] * w.factor / lengthM * w.heightM * share * ((low == (k == 0)) ? 1 : -1);
            b->feet[k].push_back({x, n});
            text += (k == 0 ? "＋へ押す時 " : "、−へ押す時 ") + num(n);
          }
          b->feetText.push_back(num(x, 3) + " m：" + w.where + "の端" + (share < 1 - 1e-9 ? "（× " + num(share, 3) + "）" : "") + " " + text + " kN（上向きが正）");
        }
      }
      if (Beam* b = beamAt(middle)) {
        for (const int k : {0, 1}) b->nm[k] += (1 - inflection) * w.kn[k] * w.factor * w.heightM / (b->length / 1000);
        if (w.storey == 1)
          for (Beam* one : line)
            for (const double e : {w.from, w.to})
              if (e > startOf(*one) - reach && e < startOf(*one) + one->length + reach) one->posts.push_back(std::clamp(e - startOf(*one), 0.0, one->length));
      }
      // Lane structaudit2: a force left out of every beam is not 「参考値内」. 0 and its source in `walls` says it was looked at by itself.
      if (lost && blocked.empty() && std::max(w.kn[0], w.kn[1]) > 0) {
        const std::string n = num(inflection * std::max(w.kn[0], w.kn[1]) * w.factor / lengthM * w.heightM);
        once(missing, w.where + "の端の下の基礎梁（端の押し引き " + n + " kN を、どの基礎梁にも入れていません。下に立上りを足すか、別に確かめて「壁の耐力」に 0 と出典を入れる）");
        row("耐力壁の脚", w.where, "端の下に基礎梁がありません。端の押し引き " + n + " kN は、どの基礎梁の計算にも入っていません", kLawCheck, "未評価");
        open = true;
      }
    }
  }

  // ---- The long-term load ----
  // How far the 45-degree split reaches into the region from a point of the beam: up to where another side is as near.
  static double splitDepth(const Region& r, const Beam& b, const PlanPoint& p, const PlanPoint& n) {
    double low = 0, high = r.x1 - r.x0 + r.y1 - r.y0;
    for (int k = 0; k < 40; ++k) {
      const double t = (low + high) / 2;
      const PlanPoint q{p.x + n.x * t, p.y + n.y * t};
      double least = 1e300;
      for (const auto& l : r.loops)
        for (std::size_t i = 0; i < l.size(); ++i) {
          const PlanPoint &e = l[i], &f = l[(i + 1) % l.size()];
          if (std::abs(cross(b.u, minus(e, b.a))) < 5 && std::abs(cross(b.u, minus(f, b.a))) < 5) continue;  // the same side
          least = std::min(least, toEdge(q, e, f));
        }
      (least >= t ? low : high) = t;
    }
    return low;
  }
  // Lane structaudit2: the short term's ground pressure where the long term's is `sigma`: the worst corner's everywhere, and not less than the
  // place's own with all of the rise on it (a 区画 heavier than the mean). Where that chapter has none, the person's. Nothing: neither.
  std::optional<double> shortPressure(double sigma) const {
    if (from.shortNetKnM2 && from.shortRiseKnM2) return std::max({sigma, *from.shortNetKnM2, sigma + *from.shortRiseKnM2});
    if (const auto given = val(member(in, "short_pressure"), "kn_m2")) return std::max(*given, sigma);
    return from.linked ? std::nullopt : std::optional<double>(sigma);  // this chapter by itself: as the long term
  }
  bool shortAsked() const { return from.linked || from.shortNetKnM2 || !member(in, "short_pressure").empty(); }
  static std::string shortLack() { return "短期の端の接地圧（転倒で増える分。前の章「接地圧と転倒」の計算か、short_pressure に正味の値 kn_m2 と出典）"; }
  // Lane structcalc1: the ground under a 布基礎's 立上り: (the lighter, the heavier) of its two sides' 区画, each pressing on its half of the 底盤.
  // An outer one has the 区画 inside for all its width. The person's own for this 立上り stands before them.
  std::optional<std::pair<double, double>> stripPressure(const Plan& plan, const Beam& b) const {
    const json given = member(in, "pressure");
    if (const auto v = val(member(given, b.key), "kn_m2")) return std::pair<double, double>{*v, *v};
    std::optional<std::pair<double, double>> out;
    for (const Region& r : plan.regions) {
      if (std::find(b.regions.begin(), b.regions.end(), r.name) == b.regions.end()) continue;
      if (!r.sigma) return std::nullopt;
      out = out ? std::pair<double, double>{std::min(out->first, *r.sigma), std::max(out->second, *r.sigma)} : std::pair<double, double>{*r.sigma, *r.sigma};
    }
    if (out) return out;
    if (const auto v = val(member(given, "all"), "kn_m2")) return std::pair<double, double>{*v, *v};
    return std::nullopt;
  }
  static std::string stripLack() { return "布基礎の接地圧（底盤の自重と上の土を除く。前の章「接地圧と転倒」の計算か、pressure の all か基礎梁のキー）"; }
  void growOf(const Plan& plan, Beam& b) const {
    if (!shortAsked()) return;
    bool known = true;
    const auto look = [&](const std::optional<double>& sigma) {
      const auto s = sigma && *sigma > 0 ? shortPressure(*sigma) : std::nullopt;
      if (s) b.grow = std::max(b.grow, *s / *sigma);
      else known = false;
    };
    if (plan.mat) {
      for (const Region& r : plan.regions)
        if (std::find(b.regions.begin(), b.regions.end(), r.name) != b.regions.end()) look(r.sigma);
      if (b.regions.empty()) known = false;
    } else if (const auto own = stripPressure(plan, b)) look(own->first), look(own->second);
    else known = false;
    if (!known) once(b.shortLacks, shortLack());
  }
  // Lane structfig1 (docs/406 その 41, the owner's choice; the law's text does not tell what holds a foundation beam): one span between the crossing
  // foundation beams. The columns and the walls' ends, where the ground's push was cut to be read, hold nothing; what they press down is not taken off.
  static std::optional<Beam> asOneSpan(const Beam& b) {
    if (b.cantilever || b.spans.size() < 2) return std::nullopt;
    Beam one = b;
    const double whole = b.length / 1000;
    const auto put = [&](SpanForces Span::*which) {
      std::vector<double> q(static_cast<std::size_t>(kSteps), 0.0);
      constexpr int kFine = 8;
      for (std::size_t k = 0; k < q.size(); ++k)
        for (int i = 0; i < kFine; ++i) {
          const double x = whole * (static_cast<double>(k) + (i + 0.5) / kFine) / kSteps;
          for (const Span& s : b.spans) {
            if (x < s.from || x > s.to) continue;
            const SpanForces& f = s.*which;
            const double step = (s.to - s.from) / kSteps;
            const auto at = std::min(static_cast<std::size_t>((x - s.from) / step), static_cast<std::size_t>(kSteps) - 1);
            if (at + 1 < f.shear.size()) q[k] += (f.shear[at] - f.shear[at + 1]) / step / kFine;
            break;
          }
        }
      return spanForces(whole, q);
    };
    Span span = b.spans.front();
    span.from = 0, span.to = whole, span.own = put(&Span::own), span.middle = put(&Span::middle), span.ends = put(&Span::ends);
    one.spans = {span};
    return one;
  }

  void loadBeams(Plan& plan) {
    struct Piece {
      Beam* beam;
      std::size_t span, step;
      Region* region;
      double depth;
    };
    std::vector<Piece> pieces;
    for (Beam& b : plan.beams) {
      std::vector<double> cuts{0, b.length};
      cuts.insert(cuts.end(), b.posts.begin(), b.posts.end());
      std::sort(cuts.begin(), cuts.end());
      std::vector<double> at{0};
      for (const double c : cuts)
        if (c > at.back() + 100) at.push_back(c);
      if (at.size() > 1 && b.length - at.back() < 100) at.back() = b.length;
      else if (at.back() < b.length) at.push_back(b.length);
      for (std::size_t i = 1; i < at.size(); ++i) b.spans.push_back({at[i - 1] / 1000, at[i] / 1000, {}, {}, {}, false});
      std::set<const Region*> beside[2];
      for (std::size_t s = 0; s < b.spans.size(); ++s)
        for (std::size_t k = 0; k < kSteps; ++k) {
          const double t = (b.spans[s].from + (b.spans[s].to - b.spans[s].from) * (static_cast<double>(k) + 0.5) / kSteps) * 1000;
          const PlanPoint p{b.a.x + b.u.x * t, b.a.y + b.u.y * t};
          for (const int side : {0, 1}) {
            const PlanPoint n = side ? PlanPoint{b.u.y, -b.u.x} : PlanPoint{-b.u.y, b.u.x};
            Region* r = regionAt(plan, {p.x + n.x * 5, p.y + n.y * 5});
            beside[side].insert(r);
            if (r && !plan.mat) b.sides.push_back({s, k, r});
            if (!r || b.cantilever || !plan.mat) continue;
            const double depth = splitDepth(*r, b, p, n) / 1000;
            pieces.push_back({&b, s, k, r, depth});
            r->split += depth * (b.spans[s].to - b.spans[s].from) / kSteps;
          }
        }
      b.outer = !b.cantilever && (beside[0].count(nullptr) || beside[1].count(nullptr));
      std::set<const Region*> all = beside[0];
      all.insert(beside[1].begin(), beside[1].end());
      for (const Region& r : plan.regions)
        if (all.count(&r)) b.regions.push_back(r.name);
    }
    std::map<const Beam*, std::vector<std::vector<double>>> loads;
    for (Beam& b : plan.beams) loads[&b].assign(b.spans.size(), std::vector<double>(kSteps, 0.0));
    for (const Piece& p : pieces) {
      if (!p.region->sigma) once(p.beam->longLacks, "区画 " + p.region->name + " の接地圧");
      else loads[p.beam][p.span][p.step] += *p.region->sigma * p.depth * std::max(1.0, p.region->areaM2 / p.region->split);
    }
    for (Beam& b : plan.beams) {
      growOf(plan, b);
      const json own = member(member(in, "beams"), b.key);
      const auto w = val(own, "w_kn_m");
      if (w && (*w <= 0 || val(own, "wa_kn_m").value_or(1) <= 0 || val(own, "wb_kn_m").value_or(1) <= 0))  // lane structaudit2: the ground always pushes
        once(missing, "基礎梁 " + b.name + " の等分布荷重（入力が 0 です。接地圧が掛からない基礎梁はありません）"), open = true;
      if (w) b.longLacks.clear();
      else if (b.cantilever) b.longLacks.push_back("基礎梁 " + b.name + " の等分布荷重（端がほかの立上りにつながらない片持ちで、底盤からの荷重の分け方が決まらない。beams の w_kn_m）");
      else if (!plan.mat) {
        const auto sigma = stripPressure(plan, b);
        const double width = plan.in.value("footing_width", 450.0) / 1000;
        if (!sigma) b.longLacks.push_back(stripLack());
        else {
          for (auto& s : loads[&b]) std::fill(s.begin(), s.end(), sigma->first * width);
          if (sigma->second > sigma->first + 1e-12) {  // two 区画 beside it: half the width of the 底盤 to each, all of it where there is but one
            std::vector<std::vector<std::pair<double, int>>> at(b.spans.size(), std::vector<std::pair<double, int>>(kSteps, {0.0, 0}));
            for (const auto& side : b.sides) at[side.span][side.step].first += *side.region->sigma, ++at[side.span][side.step].second;
            for (std::size_t s = 0; s < b.spans.size(); ++s)
              for (std::size_t k = 0; k < kSteps; ++k)
                if (at[s][k].second > 0) loads[&b][s][k] = at[s][k].first / at[s][k].second * width;
          }
        }
      }
      if (!b.longLacks.empty()) continue;
      for (std::size_t s = 0; s < b.spans.size(); ++s) {
        Span& span = b.spans[s];
        const double l = span.to - span.from;
        if (w) {
          const auto even = [&](double q) { return spanForces(l, std::vector<double>(kSteps, q)); };
          span.own = even(*w), span.middle = even(val(own, "wa_kn_m").value_or(*w)), span.ends = even(val(own, "wb_kn_m").value_or(*w));
        } else span.own = span.middle = span.ends = spanForces(l, loads[&b][s]);
        b.loadKn += span.own.load;
      }
      if (auto one = asOneSpan(b)) one->cut = b.spans, b = std::move(*one);
    }
    for (Beam& b : plan.beams)
      if (!b.cantilever && b.spans.size() > 1) b.spans = {{0, b.length / 1000, {}, {}, {}, false}};
  }

  // ---- The sections ----
  struct Side {
    std::string bars;
    TensionSide steel;
    double longFt = 0, shortFt = 0;
    std::vector<std::string> lacks;
  };
  struct Section {
    double b = 0, depth = 0;
    Side top, bottom;
    bool tied = false;
    double pw = 0, longW = 0, shortW = 0;
    std::string ties;
  };
  std::optional<double> youngOf() const { return val(member(in, "young"), "n"); }
  Side sideOf(const json& bars, const std::string& name, std::optional<double> face, const std::string& faceLack) const {
    Side s;
    const auto bar = parseRebarBar(str(bars, "bar"));
    if (!bar) {  // all of what is not there at once
      s.lacks.push_back(name);
      if (grade.empty()) s.lacks.push_back(gradeLack());
      if (!face && !faceLack.empty()) s.lacks.push_back(faceLack);
      if (face) s.steel.faceMm = *face;
      return s;
    }
    const int count = bars.value("count", 1);
    s.bars = std::to_string(count) + "-" + bar->text;
    if (const auto area = barAreaMm2(bar->deformed, bar->dia)) s.steel.areaMm2 = count * *area;
    else s.lacks.push_back(name + "の断面積（" + bar->text + " は JIS G 3112 の呼び名に無い）");
    if (const auto stress = rebarStress(grade, bar->deformed, bar->dia)) s.longFt = stress->longTension, s.shortFt = stress->shortTension;
    else s.lacks.push_back(gradeLack());
    if (face) s.steel.faceMm = *face;
    else s.lacks.push_back(faceLack);
    return s;
  }
  Section sectionOf(const Plan& plan, const Beam& b) const {
    const json own = member(member(in, "beams"), b.key), rebar = member(plan.in, "rebar"), faces = member(in, "faces");
    const auto pick = [&](const char* key) { return own.contains(key) ? own.at(key) : member(rebar, key); };
    Section s;
    const double stem = b.outer ? plan.in.value("stem_height", 400.0) : plan.in.value("inner_stem_height", plan.in.value("stem_height", 400.0));
    s.b = val(own, "width_mm").value_or(b.outer ? plan.in.value("stem_width", 150.0) : plan.in.value("inner_stem_width", plan.in.value("stem_width", 150.0)));
    s.depth = val(own, "depth_mm").value_or(stem + belowStem(plan, b));
    const json vertical = pick("vertical"), top = pick("top"), bottom = pick("bottom");
    const auto tie = parseRebarBar(str(vertical, "bar"));
    const auto face = [&](const char* given, const char* cover, const json& bars) -> std::optional<double> {
      if (const auto v = val(faces, given)) return v;
      const auto c = val(rebar, cover);
      const auto bar = parseRebarBar(str(bars, "bar"));
      return c && bar ? std::optional<double>(*c + (tie ? tie->dia : 0) + bar->dia / 2) : std::nullopt;
    };
    const auto unless = [&](const char* cover, const char* text) { return val(rebar, cover) ? std::string() : std::string(text); };  // the かぶり is there: only the bar is wanting
    s.top = sideOf(top, "基礎梁の上端主筋（基礎の配筋の top）", face("beam_top_mm", "cover_stem", top), unless("cover_stem", "立上りのかぶり厚さ（基礎の配筋の cover_stem、または筋の中心までの距離 faces の beam_top_mm）"));
    s.bottom = sideOf(bottom, "基礎梁の下端主筋（基礎の配筋の bottom）", face("beam_bottom_mm", "cover_base", bottom), unless("cover_base", "底盤のかぶり厚さ（基礎の配筋の cover_base、または筋の中心までの距離 faces の beam_bottom_mm）"));
    if (tie) {
      s.ties = tie->text + "@" + num(vertical.value("pitch", 0.0), 0);
      const auto area = barAreaMm2(tie->deformed, tie->dia);
      const auto stress = rebarStress(grade, tie->deformed, tie->dia);
      s.tied = vertical.value("hook", false) && area && stress && vertical.value("pitch", 0.0) > 0;
      if (s.tied) s.pw = *area / (s.b * vertical.at("pitch").get<double>()), s.longW = stress->longShear, s.shortW = stress->shortShear;
    }
    return s;
  }
  static double belowStem(const Plan& plan, const Beam& b) {
    if (!plan.mat) return plan.in.value("footing_thickness", 150.0);
    return plan.in.value("slab_thickness", 150.0) + (b.outer ? plan.in.value("edge_depth", 0.0) : plan.in.value("inner_depth", 0.0));
  }

  // ---- The forces on a beam, all of it or a part ----
  struct Forces {
    double q = 0, top = 0, bottom = 0;
    std::string where;  // the push that governs, of the short-term ones
  };
  // The long-term ones, and the greatest of both pushes put on them, between two places (m).
  std::pair<Forces, Forces> forcesIn(const Beam& b, double from, double to) const {
    Forces l, s;
    const double whole = b.length / 1000;
    if (b.cantilever) {
      double q = 0, ma = 0, mb = 0;  // evenly loaded: w L and w L² / 2 at its root
      for (const Span& span : b.spans) q += span.own.load, ma += span.middle.load, mb += span.ends.load;
      l = {q, ma * whole / 2, mb * whole / 2, {}};
      s = {q * b.grow, l.top * b.grow, l.bottom * b.grow, {}};
      return {l, s};
    }
    const FeetForces feet[2] = {feetForces(whole, b.feet[0]), feetForces(whole, b.feet[1])};
    std::string at[3];
    const auto worse = [](double& best, double v, std::string& tag, const std::string& t) {
      if (v > best + 1e-9) best = v, tag = t;
    };
    std::vector<const Span*> both;
    for (const Span& span : b.spans) both.push_back(&span);
    for (const Span& span : b.cut) both.push_back(&span);
    for (const Span* one : both) {
      const Span& span = *one;
      const double step = (span.to - span.from) / kSteps;
      if (span.to < from - 1e-9 || span.from > to + 1e-9) continue;
      std::vector<double> places;  // every step, and both sides of the walls' ends that stand in the span
      for (std::size_t k = 0; k <= static_cast<std::size_t>(kSteps); ++k) places.push_back(static_cast<double>(k));
      for (const auto& foot : b.feet[0])
        if (const double k = (foot.at - span.from) / step; k > 1e-3 && k < kSteps - 1e-3) places.push_back(k - 1e-5), places.push_back(k + 1e-5);
      for (const double k : places) {
        const double x = span.from + step * k;
        if (x < from - step || x > to + step) continue;
        const auto before = std::min(static_cast<std::size_t>(k), static_cast<std::size_t>(kSteps) - 1);
        const auto read = [&](const std::vector<double>& v) { return v[before] + (v[before + 1] - v[before]) * (k - static_cast<double>(before)); };
        const double simple = read(span.middle.moment), share = k / kSteps, push0 = read(span.own.shear);
        const double withFixed = span.ends.fixedStart * (1 - share) + span.ends.fixedEnd * share - read(span.ends.moment);  // + pulls the lower side
        l.q = std::max(l.q, std::abs(push0)), l.top = std::max(l.top, simple), l.bottom = std::max(l.bottom, withFixed);
        for (const int push : {0, 1}) {
          const std::string tag = push == 0 ? "＋" : "−";
          const double inside = std::clamp(x, span.from + 1e-6, span.to - 1e-6), m = feet[push].momentAt(x);
          for (const double g : {1.0, b.grow}) {  // the ground's push as in the long term, and as the overturning makes it at the worst corner
            worse(s.q, std::abs(shearFactor * feet[push].shearAfter(inside) - g * push0), at[0], tag);
            worse(s.top, g * simple - m, at[1], tag), worse(s.bottom, m + g * withFixed, at[2], tag);
          }
        }
      }
    }
    if (b.feet[0].empty()) s.where = "載る耐力壁が無いので、接地圧だけの力";
    else s.where = "せん断は" + at[0] + "・上端は" + at[1] + "・下端は" + at[2] + "へ押す時";
    return {l, s};
  }

  json checkRow(const std::string& id, const std::string& name, const std::string& unit, std::optional<double> v, std::optional<double> limit, std::vector<std::string> lacks, const std::string& how, bool forceKnown = false) {
    json c = {{"id", id}, {"name", name}, {"unit", unit}, {"value", v && lacks.empty() ? json(*v) : json()}, {"limit", limit ? json(*limit) : json()}, {"ratio", nullptr}, {"status", "not_evaluated"}, {"text", ""}, {"missing", lacks}};
    if (lacks.empty() && v && limit) {
      const bool none = *v <= 1e-9;
      const double ratio = none ? 0 : *limit > 0 ? *v / *limit : 1e9;
      c["ratio"] = *limit > 0 || none ? json(ratio) : json();
      const bool within = ratio <= 1 + 1e-9;
      c["status"] = within ? "within" : "over";
      c["text"] = num(*v) + " ÷ " + num(*limit) + (*limit > 0 || none ? " ＝ " + num(ratio) : "（耐力なし）") + "。" + how;
    } else {
      for (const auto& l : lacks) once(missing, l);
      c["text"] = (forceKnown && v ? "掛かる力は " + num(*v) + " " + unit + " まで出ています。" : std::string()) + "足りない物：" + joined(lacks);
    }
    return c;
  }
  static std::string worstOf(const json& checks) {
    bool open = false;
    for (const auto& c : checks) {
      if (c.at("status") == "over") return "over";
      open = open || c.at("status") != "within";
    }
    return open || checks.empty() ? "not_evaluated" : "within";
  }
  static const char* word(const std::string& status) { return status == "within" ? "参考値内" : status == "over" ? "参考値を超える" : "未評価"; }
  void count(const std::string& status) { over = over || status == "over", open = open || status == "not_evaluated"; }

  // The six (shear, upper bars, lower bars; long, short) of a section under its forces.
  json sixChecks(const Section& s, const Forces& l, const Forces& t, const std::vector<std::string>& longLacks, const std::vector<std::string>& shortLacks, json& figures,
                 const std::pair<Forces, Forces>* wholeBeam = nullptr) {
    json checks = json::array();
    const double f = concreteF.value_or(0), d = s.depth - std::max(s.top.steel.faceMm, s.bottom.steel.faceMm), j = d * 7 / 8;
    const std::vector<std::string> fLack = concreteF ? std::vector<std::string>{} : std::vector<std::string>{"コンクリートの設計基準強度"};
    for (const bool shortTerm : {false, true}) {
      const Forces& v = shortTerm ? t : l;
      const std::string when = shortTerm ? "短期" : "長期", id = shortTerm ? "short" : "long";
      const std::vector<std::string>& lacks = shortTerm ? shortLacks : longLacks;
      const auto with = [&](const std::vector<std::string>& more) {
        std::vector<std::string> all = lacks;
        for (const auto& m : more) once(all, m);
        return all;
      };
      std::vector<std::string> shearLacks = fLack;
      for (const Side* side : {&s.top, &s.bottom})
        for (const auto& m : side->lacks)
          // d is from the bars' middle: with no bar there, or no かぶり, it would be the whole depth.
          if (m.find("かぶり") != std::string::npos || side->steel.faceMm <= 0) once(shearLacks, m);
      double alpha = shearSpanFactor(std::max(v.top, v.bottom), v.q, d);
      if (wholeBeam) {  // lane structaudit2: M and Q of α are the beam's greatest; an opening where M is small would get 2
        const Forces& all = shortTerm ? wholeBeam->second : wholeBeam->first;
        alpha = std::min(alpha, shearSpanFactor(std::max(all.top, all.bottom), all.q, d));
      }
      const double fs = shearStress(shortTerm), wft = s.tied ? (shortTerm ? s.shortW : s.longW) : 0, pw = s.tied ? s.pw : 0.002;
      std::optional<double> qa;
      if (shearLacks.empty()) qa = shearCapacityKn(s.b, j, alpha, fs, wft, pw, shortTerm);
      figures[id] = {{"alpha", alpha}, {"fs_n_mm2", concreteF ? json(fs) : json()}, {"wft_n_mm2", s.tied ? json(wft) : json()}, {"pw", s.tied ? json(s.pw) : json()}};
      checks.push_back(checkRow(id + "_shear", when + " せん断", "kN", v.q, qa, with(shearLacks),
                                "Qa ＝ b·j·{α·fs＋0.5·wft·(pw−0.002)}、b " + num(s.b, 0) + "・j " + num(j, 1) + " mm・α " + num(alpha) + "・fs " + num(fs, 3) +
                                    (s.tied ? "・wft " + num(wft, 0) + "・pw " + num(s.pw, 5) + (s.pw < 0.002 ? "（0.002 未満なので、補強筋の分は 0）" : "") : "・補強筋は数えない（フックで主筋に留めた入力が無い）"), lacks.empty()));
      for (const bool top : {true, false}) {
        const Side& side = top ? s.top : s.bottom;
        std::vector<std::string> more = side.lacks;
        if (youngOf()) for (const auto& m : fLack) once(more, m);
        const double ft = shortTerm ? side.shortFt : side.longFt, arm = (s.depth - side.steel.faceMm) * 7 / 8;
        std::optional<double> ma;
        if (more.empty()) ma = bendingCapacityKnm(s.b, s.depth, side.steel, ft, youngOf(), f / 3 * (shortTerm ? 2 : 1));
        checks.push_back(checkRow(id + (top ? "_top" : "_bottom"), when + (top ? " 曲げ（上端主筋）" : " 曲げ（下端主筋）"), "kN·m", top ? v.top : v.bottom, ma, with(more),
                                  "Ma ＝ at·ft·j ＝ " + num(side.steel.areaMm2, 1) + " × " + num(ft, 1) + " × " + num(arm, 1) + "（" + side.bars + "）" +
                                      (ma && *ma < side.steel.areaMm2 * ft * std::max(arm, 0.0) / 1e6 - 1e-9 ? "。コンクリートの圧縮で決まる" : ""), lacks.empty()));
      }
    }
    return checks;
  }
  static json worstCheck(const json& checks) {
    json best;
    for (const auto& c : checks)
      if (c.at("ratio").is_number() && (best.is_null() || c.at("ratio").get<double>() > best.at("ratio").get<double>())) best = c;
    return best;
  }

  void readOpenings(Plan& plan) {
    const double reach = plan.in.value("stem_width", 150.0) / 2 + 1, top = plan.manifest.value("top_z", json()).is_number() ? plan.manifest.at("top_z").get<double>() : 0;
    const auto beamOn = [&](const PlanPoint& p) -> Beam* {
      for (Beam& b : plan.beams)
        if (const auto t = along(b, p, reach); t && *t >= -1 && *t <= b.length + 1) return &b;
      return nullptr;
    };
    for (const json& p : foundationPassageRows(plan.manifest)) {
      const PlanPoint at{p.at("at")[0].get<double>(), p.at("at")[1].get<double>()};
      Beam* b = beamOn(at);
      if (!b) {  // lane structaudit2
        once(missing, "人通口（" + num(at.x, 0) + "," + num(at.y, 0) + "）の載る基礎梁（見つからないので、残る断面を見ていません）"), open = true;
        continue;
      }
      const double s = *along(*b, at, reach), w = p.value("width", 600.0), h = p.value("height", 330.0);
      Opening o{num(at.x, 0) + "," + num(at.y, 0), "passage", s - w / 2, s + w / 2, belowStem(plan, *b), json()};
      if (p.value("from", std::string(plan.mat ? "bottom" : "top")) == "top")  // the 立上り left under the cut
        o.depth += (b->outer ? plan.in.value("stem_height", 400.0) : plan.in.value("inner_stem_height", plan.in.value("stem_height", 400.0))) - h;
      if (const json r = member(p, "reinforcement"); r.contains("bar")) o.bar = {{"bar", r.at("bar")}, {"count", 1}};
      b->openings.push_back(o);
    }
    for (const json& e : plan.manifest.value("entrances", json::array())) {
      const PlanPoint f{e.at("from")[0].get<double>(), e.at("from")[1].get<double>()}, t{e.at("to")[0].get<double>(), e.at("to")[1].get<double>()};
      const PlanPoint mid{(f.x + t.x) / 2, (f.y + t.y) / 2};
      Beam* b = beamOn(mid);
      if (!b) {
        once(missing, "玄関の下がった立上り（" + num(mid.x, 0) + "," + num(mid.y, 0) + "）の載る基礎梁（見つからないので、残る断面を見ていません）"), open = true;
        continue;
      }
      const double p = *along(*b, f, 1e9), q = *along(*b, t, 1e9);
      const double stem = plan.in.value("stem_height", 400.0) + belowStem(plan, *b);
      b->openings.push_back({num(mid.x, 0) + "," + num(mid.y, 0), "entrance", std::min(p, q), std::max(p, q), std::max(0.0, stem - (top - e.at("stem_top_z").get<double>())), json()});
    }
  }

  json openingReport(const Plan& plan, const Beam& b, const Section& s, const Opening& o, const std::vector<std::string>& longLacks, const std::vector<std::string>& shortLacks) {
    const json own = member(member(in, "openings"), o.key), rebar = member(plan.in, "rebar");
    const bool passage = o.kind == "passage";
    Section left = s;
    left.b = val(own, "width_mm").value_or(s.b), left.depth = val(own, "depth_mm").value_or(o.depth);
    left.tied = false, left.pw = 0;
    const json top = own.contains("top") ? own.at("top") : passage ? (o.bar.is_null() ? json::object() : o.bar) : member(rebar, "top");
    const auto bar = parseRebarBar(str(top, "bar"));
    std::optional<double> topFace = val(own, "top_face_mm");
    if (const auto c = val(rebar, "cover_stem"); !topFace && c && bar) topFace = *c + bar->dia / 2;
    left.top = sideOf(top, passage ? "人通口の下の横筋（基礎の人通口の補強 reinforcement の bar）" : "玄関の下がった立上りの上の筋", topFace, val(rebar, "cover_stem") ? std::string() : std::string("立上りのかぶり厚さ（基礎の配筋の cover_stem）"));
    if (own.contains("bottom") || own.contains("bottom_face_mm")) {
      const json bottom = own.contains("bottom") ? own.at("bottom") : member(member(in, "beams"), b.key).contains("bottom") ? member(member(in, "beams"), b.key).at("bottom") : member(rebar, "bottom");
      left.bottom = sideOf(bottom, "人通口の下の筋", val(own, "bottom_face_mm") ? val(own, "bottom_face_mm") : s.bottom.steel.faceMm > 0 ? std::optional<double>(s.bottom.steel.faceMm) : std::nullopt, "底盤のかぶり厚さ（基礎の配筋の cover_base）");
    }
    json figures = json::object();
    const auto [l, t] = longLacks.empty() ? forcesIn(b, o.from / 1000, o.to / 1000) : std::pair<Forces, Forces>{};
    const auto wholeBeam = longLacks.empty() ? forcesIn(b, 0, b.length / 1000) : std::pair<Forces, Forces>{};
    const json checks = sixChecks(left, l, t, longLacks, shortLacks, figures, &wholeBeam);
    json r = {{"key", o.key}, {"kind", o.kind}, {"name", passage ? "人通口" : "玄関の下がった立上り"}, {"beam", b.number}, {"from_m", o.from / 1000}, {"to_m", o.to / 1000}, {"width_mm", left.b}, {"depth_mm", left.depth},
              {"top", left.top.bars}, {"bottom", left.bottom.bars}, {"checks", checks}, {"status", worstOf(checks)}, {"from", own.empty() ? json("モデル") : json("人の入力：" + str(own, "source"))}, {"beside", nullptr}};
    // Beside the whole section: 人通口まわりも同じだけ持つか.
    const auto ma = [&](const Section& one, const Side& side) -> std::optional<double> {
      return side.lacks.empty() && (!youngOf() || concreteF) ? std::optional<double>(bendingCapacityKnm(one.b, one.depth, side.steel, side.longFt, youngOf(), concreteF.value_or(0) / 3)) : std::nullopt;
    };
    const auto up = ma(left, left.top), upAll = ma(s, s.top), down = ma(left, left.bottom), downAll = ma(s, s.bottom);
    if (up && upAll && down && downAll && *upAll > 0 && *downAll > 0) r["beside"] = {{"top", *up / *upAll}, {"bottom", *down / *downAll}};
    return r;
  }

  void reportBeams(Plan& plan) {
    for (Beam& b : plan.beams) {
      const Section s = sectionOf(plan, b);
      std::vector<std::string> longLacks = b.longLacks, shortLacks = b.longLacks;
      for (const auto& m : wallLacks) once(shortLacks, m);
      for (const auto& m : b.shortLacks) once(shortLacks, m);
      const bool square = std::abs(b.u.x) > 1 - 1e-6 || std::abs(b.u.y) > 1 - 1e-6;
      if (!square) once(shortLacks, "斜めの基礎梁 " + b.name + " に載る壁の力（壁量計算は X・Y の壁だけ）");
      if (b.cantilever && !b.feet[0].empty()) once(shortLacks, "片持ちの基礎梁 " + b.name + " に載る耐力壁の力（扱っていません）");
      const auto [l, t] = longLacks.empty() ? forcesIn(b, 0, b.length / 1000) : std::pair<Forces, Forces>{};
      json figures = json::object();
      const json checks = sixChecks(s, l, t, longLacks, shortLacks, figures);
      json openings = json::array();
      for (const Opening& o : b.openings) openings.push_back(openingReport(plan, b, s, o, longLacks, shortLacks));
      const auto side = [](const Side& one, double depth) {
        return json{{"bars", one.bars}, {"at_mm2", one.steel.areaMm2}, {"face_mm", one.steel.faceMm}, {"d_mm", depth - one.steel.faceMm}, {"missing", one.lacks}};
      };
      const FeetForces plus = feetForces(b.length / 1000, b.feet[0]), minusPush = feetForces(b.length / 1000, b.feet[1]);
      json spans = json::array();
      for (const Span& span : b.spans) {
        const double mid = (span.from + span.to) / 2, len = span.to - span.from;
        json one = {{"from_m", span.from}, {"to_m", span.to}, {"load_kn", nullptr}, {"w_kn_m", nullptr}, {"q_kn", nullptr}, {"m_middle_knm", nullptr}, {"m_end_knm", nullptr}};
        if (longLacks.empty() && b.cantilever) one["load_kn"] = span.own.load, one["w_kn_m"] = span.own.load / len;
        else if (longLacks.empty())
          one["load_kn"] = span.own.load, one["w_kn_m"] = span.own.load / len, one["q_kn"] = std::max(span.own.start, span.own.end), one["m_middle_knm"] = span.middle.middle,
          one["m_end_knm"] = std::max(span.ends.fixedStart, span.ends.fixedEnd);
        for (const auto& [name, f] : {std::pair<const char*, const FeetForces*>{"plus", &plus}, {"minus", &minusPush}})
          one[name] = {{"q_kn", f->shearAfter(mid)}, {"m_start_knm", f->momentAt(span.from)}, {"m_end_knm", f->momentAt(span.to)}};
        spans.push_back(one);
      }
      std::string premise;
      if (!b.cantilever)
        premise = "支え：両端の交わる基礎梁だけ（間 " + num(b.length / 1000, 3) + " m）。途中の柱と耐力壁の端は支えに数えず、柱が上から押す力も引いていません（途中の柱で受けると見た値の方が大きい所は、そちらを使います）", ++oneSpans, longestM = std::max(longestM, b.length / 1000);
      const std::string status = [&] {
        json all = checks;
        for (const auto& o : openings) all.push_back({{"status", o.at("status")}});
        return worstOf(all);
      }();
      const std::string place = b.cantilever ? "片持ち（端がほかの立上りにつながらない）" : b.outer ? "外周" : "内部";
      json lines = json::array();
      if (longLacks.empty()) {
        lines.push_back("荷重：" + (member(member(in, "beams"), b.key).contains("w_kn_m") ? "人の入力（" + str(member(member(in, "beams"), b.key), "source") + "）" : plan.mat ? std::string("両側の区画の接地圧 × 亀甲（45 度）で分けた面積") : std::string("両側の区画の接地圧 × 底盤の幅の半分ずつ（外周は内側の区画の接地圧 × 幅の全部）")) + " ＝ " + num(b.loadKn) + " kN（全長 " + num(b.length / 1000, 3) + " m）");
        lines.push_back("長期のせん断：LQ ＝ " + num(l.q) + " kN");
        lines.push_back("長期の曲げ（kN·m）：中央 LM1 ＝ " + num(l.top) + "（上端が引張り）、端 LM2 ＝ " + num(l.bottom) + "（下端が引張り）");
      }
      if (!premise.empty()) lines.push_back(premise);
      for (const auto& f : b.feetText) lines.push_back("壁の脚：" + f);
      if (!b.feet[0].empty())
        lines.push_back("直交する基礎梁へ流れる力 N0：＋へ押す時 始点 " + num(plus.startReaction - b.nm[0]) + "・終点 " + num(plus.endReaction + b.nm[0]) + " kN（うち梁の曲げ戻し ΣNM " + num(b.nm[0]) + "）");
      if (longLacks.empty() && shortLacks.empty() && shortAsked()) lines.push_back("短期の接地圧：長期の " + num(b.grow, 3) + " 倍（転倒で増えた、いちばん悪い角の値）");
      if (longLacks.empty() && shortLacks.empty()) lines.push_back("短期：Q ＝ " + num(t.q) + " kN、上端 " + num(t.top) + "、下端 " + num(t.bottom) + " kN·m（" + t.where + "）");
      out["beams"].push_back({{"key", b.key}, {"number", b.number}, {"name", b.name}, {"plan", plan.name}, {"foundation", plan.id}, {"length_m", b.length / 1000}, {"place", place}, {"cantilever", b.cantilever},
                              {"start", {b.a.x, b.a.y}}, {"end", {b.a.x + b.u.x * b.length, b.a.y + b.u.y * b.length}}, {"regions", b.regions}, {"load_kn", longLacks.empty() ? json(b.loadKn) : json()},
                              {"section", {{"b_mm", s.b}, {"depth_mm", s.depth}, {"top", side(s.top, s.depth)}, {"bottom", side(s.bottom, s.depth)}, {"vertical", s.ties}, {"tied", s.tied}}},
                              {"spans", spans}, {"feet", b.feetText}, {"nm_kn", {b.nm[0], b.nm[1]}}, {"reactions_kn", {{"plus", {plus.startReaction, plus.endReaction}}, {"minus", {minusPush.startReaction, minusPush.endReaction}}}},
                              {"figures", figures}, {"checks", checks}, {"openings", openings}, {"status", status}, {"lines", lines}, {"premise", premise}});
      count(status);
      const json worst = worstCheck(checks);
      std::string value = "b " + num(s.b, 0) + " × D " + num(s.depth, 0) + "、上端 " + (s.top.bars.empty() ? "未入力" : s.top.bars) + "・下端 " + (s.bottom.bars.empty() ? "未入力" : s.bottom.bars) + "・縦 " + (s.ties.empty() ? "未入力" : s.ties);
      for (const auto& c : checks)
        if (c.at("ratio").is_number()) value += "。" + c.at("name").get<std::string>() + " " + num(c.at("ratio"));
      if (!worst.is_null()) value += "。いちばん大きいのは " + str(worst, "name") + "：" + str(worst, "text");
      std::vector<std::string> lacks;
      for (const auto& c : checks)
        for (const auto& m : c.at("missing")) once(lacks, m.get<std::string>());
      if (!lacks.empty()) value += "。足りない物：" + joined(lacks);
      row("基礎梁", std::to_string(b.number) + "　" + b.name + "（" + place + "）", value, kLawCheck, word(worstOf(checks)));
      for (const auto& o : openings) {
        const json w = worstCheck(o.at("checks"));
        std::string text = "残る断面 b " + num(o.at("width_mm"), 0) + " × D " + num(o.at("depth_mm"), 0) + "、上 " + (str(o, "top").empty() ? "未入力" : str(o, "top")) + "・下 " + (str(o, "bottom").empty() ? "未入力" : str(o, "bottom"));
        if (!w.is_null()) text += "。いちばん大きいのは " + str(w, "name") + "：" + str(w, "text");
        if (o.at("beside").is_object()) text += "。曲げの耐力はほかの部分の 上端 " + num(o.at("beside").at("top").get<double>() * 100, 0) + "%・下端 " + num(o.at("beside").at("bottom").get<double>() * 100, 0) + "%";
        std::vector<std::string> less;
        for (const auto& c : o.at("checks"))
          for (const auto& m : c.at("missing")) once(less, m.get<std::string>());
        if (!less.empty()) text += "。足りない物：" + joined(less);
        row(str(o, "name"), "基礎梁 " + std::to_string(b.number) + " の " + num(o.at("from_m")) + "〜" + num(o.at("to_m")) + " m", text, kLawCheck, word(str(o, "status")));
      }
    }
  }

  // ---- The 底盤 ----
  enum class Edge { Fixed, Pinned, Both };
  struct Moments {
    double xEnd = 0, xMid = 0, yEnd = 0, yMid = 0;  // of σ Lx²
  };
  // `edges`: the two across Lx, the two across Ly; an edge that is partly at the outline is taken both ways and the greater kept.
  Moments slabMoments(double ratio, const std::array<Edge, 4>& edges, const json& table) const {
    Moments m;
    for (int k = 0; k < 16; ++k) {
      std::array<bool, 4> fixed{};
      bool same = true;
      for (std::size_t i = 0; i < 4; ++i) {
        fixed[i] = (k >> i) & 1;
        same = same && !(edges[i] == Edge::Fixed && !fixed[i]) && !(edges[i] == Edge::Pinned && fixed[i]);
      }
      if (!same) continue;
      Moments one;
      if (table.empty()) {
        const PlateMoments p = plateMoments(ratio, fixed, kPoisson);
        one = {std::max(p.xStart, p.xEnd), p.xMiddle, std::max(p.yStart, p.yEnd), p.yMiddle};
      } else {
        const int held = fixed[0] + fixed[1] + fixed[2] + fixed[3];
        const bool beside = held == 2 && fixed[0] != fixed[1];  // the two pinned ones meet at a corner
        const auto of = [&](const char* row, const char* key) {
          const double v = table.at(row).at(key);
          return v > 0 ? 1 / v : 0.0;
        };
        const char* row = held == 4 ? "fixed4" : held == 3 ? "pin1" : beside ? "pin2" : "pin4";
        const char* end = held == 0 ? "pin4" : row == std::string("pin4") ? "pin2" : row;  // three pinned (two that face: the same, the safe side)
        const double share = ratio * ratio * ratio * ratio / (1 + ratio * ratio * ratio * ratio);
        const auto both = [&](const char* r, const char* x, const char* y, double& mx, double& my) {
          mx = share * of(r, x), my = of(r, y);
          if (std::abs(ratio - 1) < 1e-6) mx = my = std::max(mx, my);
        };
        both(end, "x_end", "y_end", one.xEnd, one.yEnd), both(row, "x_mid", "y_mid", one.xMid, one.yMid);
      }
      m = {std::max(m.xEnd, one.xEnd), std::max(m.xMid, one.xMid), std::max(m.yEnd, one.yEnd), std::max(m.yMid, one.yMid)};
    }
    return m;
  }
  void reportSlabs(Plan& plan) {
    const json rebar = member(plan.in, "rebar"), faces = member(in, "faces"), table = member(in, "slab_table");
    const double t = plan.in.value("slab_thickness", 150.0);
    int number = 0;
    for (Region& r : plan.regions) {
      ++number;
      std::vector<std::string> lacks;
      const json own = member(member(in, "slabs"), r.key), bars = own.empty() ? member(rebar, "slab") : own;
      const auto bar = parseRebarBar(str(bars, "bar"));
      const auto cover = val(rebar, "cover_base");
      const bool two = bars.value("layers", 1) == 2, bothWays = bars.value("both_ways", true);
      std::optional<double> topFace = val(faces, "slab_top_mm"), bottomFace = val(faces, "slab_bottom_mm");
      std::optional<double> area;
      std::optional<RebarStress> stress;
      if (!bar) {
        lacks.push_back("底盤の補強筋（基礎の配筋の slab）");
        if (grade.empty()) lacks.push_back(gradeLack());
        if (!cover && !(topFace && bottomFace)) lacks.push_back("底盤のかぶり厚さ（基礎の配筋の cover_base）");
      } else {
        // The farther of the two ways' bars is taken for both: which way lies on which is not in the model.
        if (!bottomFace && cover) bottomFace = *cover + 1.5 * bar->dia;
        if (!topFace && cover) topFace = two ? *cover + 1.5 * bar->dia : t - *cover - 0.5 * bar->dia;
        area = barAreaMm2(bar->deformed, bar->dia);
        stress = rebarStress(grade, bar->deformed, bar->dia);
        if (!area) lacks.push_back("底盤の補強筋の断面積（" + bar->text + " は JIS G 3112 の呼び名に無い）");
        if (!stress) lacks.push_back(gradeLack());
        if (!topFace || !bottomFace) lacks.push_back("底盤のかぶり厚さ（基礎の配筋の cover_base、または筋の中心までの距離 faces の slab_top_mm・slab_bottom_mm）");
        if (!bothWays) lacks.push_back("底盤の筋の向き（一方向の配筋は、どちら向きかがモデルに無いので扱っていません）");
      }
      if (youngOf() && !concreteF) lacks.push_back("コンクリートの設計基準強度");
      if (!r.sigma) lacks.push_back("区画 " + r.name + " の接地圧");
      // the edges: the 底盤 goes on into another 区画, or ends at the outline
      const double w = r.x1 - r.x0, h = r.y1 - r.y0;
      double on[4] = {0, 0, 0, 0}, off[4] = {0, 0, 0, 0};
      bool slanted = false;
      const Loop& outline = r.loops.front();
      for (std::size_t i = 0; i < outline.size(); ++i) {
        const PlanPoint &p = outline[i], &q = outline[(i + 1) % outline.size()];
        const PlanPoint v = minus(q, p);
        const double len = std::hypot(v.x, v.y);
        if (len < 1) continue;
        if (std::min(std::abs(v.x), std::abs(v.y)) > 0.02 * len) slanted = true;
        for (int k = 0; k < 20; ++k) {
          const double s = (k + 0.5) / 20;
          PlanPoint n{v.y / len, -v.x / len};
          PlanPoint c{p.x + v.x * s + n.x * 5, p.y + v.y * s + n.y * 5};
          if (regionAt(plan, c) == &r) n = {-n.x, -n.y}, c = {p.x + v.x * s + n.x * 5, p.y + v.y * s + n.y * 5};
          const int side = std::abs(n.x) > std::abs(n.y) ? (n.x < 0 ? 0 : 1) : (n.y < 0 ? 2 : 3);
          (regionAt(plan, c) ? on : off)[side] += len / 20;
        }
      }
      std::array<Edge, 4> edges{};
      for (std::size_t i = 0; i < 4; ++i) edges[i] = off[i] <= 1 && on[i] > 1 ? Edge::Fixed : on[i] <= 1 ? Edge::Pinned : Edge::Both;
      const bool alongY = h < w;  // Lx is the plan's Y
      if (alongY) std::swap(edges[0], edges[2]), std::swap(edges[1], edges[3]);
      const double lx = std::min(w, h) / 1000, ly = std::max(w, h) / 1000;
      const bool odd = std::abs(w * h / 1e6 - r.areaM2) > 0.01 * r.areaM2 || slanted || r.loops.size() > 1;
      if (odd) note("区画 " + r.name + " は長方形でないので、囲む長方形（" + num(lx, 3) + " × " + num(ly, 3) + " m）で底盤の曲げを出しています（広い分、大きめ）");
      json one = {{"key", r.key}, {"number", number}, {"name", r.name}, {"plan", plan.name}, {"lx_m", lx}, {"ly_m", ly}, {"lx_along", alongY ? "Y" : "X"}, {"thickness_mm", t}, {"area_m2", r.areaM2},
                  {"pressure_kn_m2", r.sigma ? json(*r.sigma) : json()}, {"pressure_from", r.sigmaFrom}, {"bars", bar ? json(bar->text + "@" + num(bars.value("pitch", 0.0), 0) + (two ? " ダブル" : " シングル")) : json()},
                  {"checks", json::array()}, {"missing", lacks}};
      std::string held;
      const char* names[4] = {"短辺方向の端 1", "短辺方向の端 2", "長辺方向の端 1", "長辺方向の端 2"};
      json supports = json::array();
      int pinned = 0;
      for (std::size_t i = 0; i < 4; ++i) {
        const char* how = edges[i] == Edge::Fixed ? "固定" : edges[i] == Edge::Pinned ? "ピン" : "一部だけ続く（両方で計算し大きい方）";
        supports.push_back({{"edge", names[i]}, {"held", how}});
        held += (i ? "・" : "") + std::string(how), pinned += edges[i] != Edge::Fixed;
      }
      one["supports"] = supports;
      const bool thin = t / 1000 / lx <= 1.0 / 30 + 1e-12;
      const Moments m = slabMoments(ly / lx, edges, table);
      one["coefficients"] = {{"x_end", m.xEnd}, {"x_middle", m.xMid}, {"y_end", m.yEnd}, {"y_middle", m.yMid}, {"from", table.empty() ? json("弾性の板の計算") : json("人の入力の表：" + str(table, "source"))}};
      const double at = area && val(bars, "pitch") ? *area * 1000 / *val(bars, "pitch") : 0;
      one["at_mm2_m"] = at;
      for (const auto& [id, name, k, top] : {std::tuple<const char*, const char*, double, bool>{"x_end", "短辺方向の端（下の筋）", m.xEnd, false}, {"x_middle", "短辺方向の中央（上の筋）", m.xMid, true},
                                             {"y_end", "長辺方向の端（下の筋）", m.yEnd, false}, {"y_middle", "長辺方向の中央（上の筋）", m.yMid, true}}) {
        std::optional<double> v, ma;
        std::string how;
        if (lacks.empty()) {
          const double face = top ? *topFace : *bottomFace, d = t - face, sigma = *r.sigma;
          v = k * sigma * lx * lx;
          ma = bendingCapacityKnm(1000, t, {at, face}, stress->longTension, youngOf(), concreteF.value_or(0) / 3);
          how = "M ＝ " + num(k, 4) + " × " + num(sigma) + " × " + num(lx, 3) + "²、Ma ＝ " + num(at, 1) + " × " + num(stress->longTension, 1) + " × " + num(d * 7 / 8, 1) +
                (*ma < at * stress->longTension * std::max(d, 0.0) * 7 / 8 / 1e6 - 1e-9 ? "（コンクリートの圧縮で決まる）" : "");
        }
        one["checks"].push_back(checkRow(id, name, "kN·m/m", v, ma, lacks, how));
      }
      // Lane structaudit2: the shear at the edges, σ·Lx/2 of a strip held alike at both ends, 5/8 where one is fixed and one is not (more
      // than an elastic plate's edges get); no 補強筋 counted, d to the nearer of the two faces' bars.
      {
        const double part = std::all_of(edges.begin(), edges.end(), [](Edge e) { return e == Edge::Pinned; }) ? 0.5 : 0.625;
        std::vector<std::string> shearLacks = lacks;
        if (!concreteF) once(shearLacks, "コンクリートの設計基準強度");
        std::optional<double> q, qa;
        std::string how;
        if (shearLacks.empty()) {
          const double arm = std::max(0.0, t - std::max(*topFace, *bottomFace)) * 7 / 8, fs = concreteShearStress(*concreteF, false);
          q = part * *r.sigma * lx, qa = shearCapacityKn(1000, arm, 1, fs, 0, 0, false);
          how = "Q ＝ " + num(part, 3) + " × " + num(*r.sigma) + " × " + num(lx, 3) + "、Qa ＝ 1000 × " + num(arm, 1) + " × fs " + num(fs, 3);
        }
        one["checks"].push_back(checkRow("shear", "長期 せん断（辺）", "kN/m", q, qa, shearLacks, how));
      }
      // Lane structaudit2: the same strips under the pressure the overturning makes, against the short-term stresses.
      if (shortAsked()) {
        std::vector<std::string> bendLacks = lacks;
        const auto s = r.sigma ? shortPressure(*r.sigma) : std::nullopt;
        if (!s) once(bendLacks, shortLack());
        for (const auto& [id, name, k, top] : {std::tuple<const char*, const char*, double, bool>{"short_x_end", "短期 短辺方向の端（下の筋）", m.xEnd, false}, {"short_x_middle", "短期 短辺方向の中央（上の筋）", m.xMid, true},
                                               {"short_y_end", "短期 長辺方向の端（下の筋）", m.yEnd, false}, {"short_y_middle", "短期 長辺方向の中央（上の筋）", m.yMid, true}}) {
          std::optional<double> v, ma;
          std::string how;
          if (bendLacks.empty()) {
            const double face = top ? *topFace : *bottomFace;
            v = k * *s * lx * lx, ma = bendingCapacityKnm(1000, t, {at, face}, stress->shortTension, youngOf(), concreteF.value_or(0) / 3 * 2);
            how = "短期の接地圧 " + num(*s) + "（長期 " + num(*r.sigma) + "）、引張り " + num(stress->shortTension, 1);
          }
          one["checks"].push_back(checkRow(id, name, "kN·m/m", v, ma, bendLacks, how));
        }
        std::vector<std::string> shearLacks = bendLacks;
        if (!concreteF) once(shearLacks, "コンクリートの設計基準強度");
        std::optional<double> q, qa;
        std::string how;
        if (shearLacks.empty()) {
          const double part = std::all_of(edges.begin(), edges.end(), [](Edge e) { return e == Edge::Pinned; }) ? 0.5 : 0.625;
          const double arm = std::max(0.0, t - std::max(*topFace, *bottomFace)) * 7 / 8;
          q = part * *s * lx, qa = shearCapacityKn(1000, arm, 1, shearStress(true), 0, 0, true);
          how = "短期の接地圧 " + num(*s) + "、fs " + num(shearStress(true), 3);
        }
        one["checks"].push_back(checkRow("short_shear", "短期 せん断（辺）", "kN/m", q, qa, shearLacks, how));
        one["short_pressure_kn_m2"] = s ? json(*s) : json();
      }
      std::string status = worstOf(one["checks"]);
      if (thin && status == "within") status = "not_evaluated";
      if (thin) once(missing, "区画 " + r.name + " の底盤のたわみの確かめ（t／Lx ＝ " + num(t, 0) + "／" + num(lx * 1000, 0) + " が 1／30 以下。" + kLawSlab + " に当たらず、変形の計算が要る。ここではしない）");
      one["thin"] = thin, one["status"] = status;
      out["slabs"].push_back(one);
      count(status);
      const json worst = worstCheck(one["checks"]);
      std::string value = "Lx " + num(lx, 3) + " × Ly " + num(ly, 3) + " m、厚さ " + num(t, 0) + "、σ " + (r.sigma ? num(*r.sigma) + " kN/m²" : std::string("未入力")) + "、辺 " + held;
      for (const auto& c : one["checks"])
        if (c.at("ratio").is_number()) value += "。" + str(c, "name") + " " + num(c.at("ratio"));
      if (!worst.is_null()) value += "。いちばん大きいのは " + str(worst, "name") + "：" + str(worst, "text");
      if (thin) value += "。厚さが Lx の 1／30 以下で、変形の計算が要る";
      if (!lacks.empty()) value += "。足りない物：" + joined(lacks);
      row("底盤", std::to_string(number) + "　" + r.name, value, std::string(kLawCheck) + "・" + kLawSlab, word(status));
    }
  }

  // 布基礎: what stands out from the 立上り, a cantilever a metre wide.
  void reportFootings(Plan& plan) {
    const json rebar = member(plan.in, "rebar"), bars = member(rebar, "footing");
    const double width = plan.in.value("footing_width", 450.0), t = plan.in.value("footing_thickness", 150.0);
    for (const Beam& b : plan.beams) {
      const double stem = sectionOf(plan, b).b, reach = (width - stem) / 2000;
      if (reach <= 0) continue;
      const auto both = stripPressure(plan, b);
      const auto sigma = both ? std::optional<double>(both->second) : std::nullopt, cover = val(rebar, "cover_base"), pitch = val(bars, "pitch");  // the heavier side's 出
      const auto bar = parseRebarBar(str(bars, "bar"));
      std::optional<double> face = val(member(in, "faces"), "slab_bottom_mm");
      if (!face && cover && bar) face = *cover + bar->dia / 2;
      std::vector<std::string> lacks;
      const std::vector<std::string> push = sigma ? std::vector<std::string>{} : std::vector<std::string>{stripLack()};
      lacks = push;
      if (!bar || !pitch) lacks.push_back("布基礎の底盤の補強筋（基礎の配筋の footing）");
      const auto area = bar ? barAreaMm2(bar->deformed, bar->dia) : std::nullopt;
      const auto stress = bar ? rebarStress(grade, bar->deformed, bar->dia) : std::nullopt;
      if (bar && !area) lacks.push_back("布基礎の底盤の補強筋の断面積");
      if (bar && !stress) lacks.push_back(gradeLack());
      if (!face) lacks.push_back("底盤のかぶり厚さ（基礎の配筋の cover_base）");
      std::vector<std::string> shearLacks;
      shearLacks = push;
      if (!face) shearLacks.push_back("底盤のかぶり厚さ（基礎の配筋の cover_base）");
      if (!concreteF) shearLacks.push_back("コンクリートの設計基準強度");
      if (youngOf() && !concreteF) lacks.push_back("コンクリートの設計基準強度");
      std::optional<double> m, q, ma, qa;
      const double at = area && pitch ? *area * 1000 / *pitch : 0, d = t - face.value_or(0);
      if (sigma) m = *sigma * reach * reach / 2, q = *sigma * reach;
      if (lacks.empty()) ma = bendingCapacityKnm(1000, t, {at, *face}, stress->longTension, youngOf(), concreteF.value_or(0) / 3);
      if (shearLacks.empty()) qa = shearCapacityKn(1000, d * 7 / 8, 1, concreteShearStress(*concreteF, false), 0, 0, false);
      json checks = json::array();
      checks.push_back(checkRow("bending", "長期 曲げ（下の筋）", "kN·m/m", m, ma, lacks, sigma ? "M ＝ σ·ℓ²÷2 ＝ " + num(*sigma) + " × " + num(reach, 3) + "² ÷ 2、Ma ＝ " + num(at, 1) + " × " + num(stress ? stress->longTension : 0, 1) + " × " + num(d * 7 / 8, 1) : ""));
      checks.push_back(checkRow("shear", "長期 せん断", "kN/m", q, qa, shearLacks, sigma ? "Q ＝ σ·ℓ、Qa ＝ 1000 × " + num(d * 7 / 8, 1) + " × fs" : ""));
      if (shortAsked()) {  // lane structaudit2
        const auto s = sigma ? shortPressure(*sigma) : std::nullopt;
        std::vector<std::string> bend = lacks, shear = shearLacks;
        if (!s) once(bend, shortLack()), once(shear, shortLack());
        std::optional<double> shortM, shortQ, shortMa, shortQa;
        if (s) shortM = *s * reach * reach / 2, shortQ = *s * reach;
        if (bend.empty()) shortMa = bendingCapacityKnm(1000, t, {at, *face}, stress->shortTension, youngOf(), concreteF.value_or(0) / 3 * 2);
        if (shear.empty()) shortQa = shearCapacityKn(1000, d * 7 / 8, 1, shearStress(true), 0, 0, true);
        const std::string how = s ? "短期の接地圧 " + num(*s) : std::string();
        checks.push_back(checkRow("short_bending", "短期 曲げ（下の筋）", "kN·m/m", shortM, shortMa, bend, how));
        checks.push_back(checkRow("short_shear", "短期 せん断", "kN/m", shortQ, shortQa, shear, how));
      }
      const std::string status = worstOf(checks);
      out["footings"].push_back({{"key", b.key}, {"beam", b.number}, {"name", b.name}, {"plan", plan.name}, {"reach_m", reach}, {"thickness_mm", t}, {"width_mm", width}, {"checks", checks}, {"status", status}});
      count(status);
      const json worst = worstCheck(checks);
      std::vector<std::string> less = lacks;
      for (const auto& s : shearLacks) once(less, s);
      row("布基礎の底盤", std::to_string(b.number) + "　" + b.name,
          "幅 " + num(width, 0) + "・出 " + num(reach * 1000, 0) + "・厚さ " + num(t, 0) + (worst.is_null() ? "" : "。" + str(worst, "name") + "：" + str(worst, "text")) + (less.empty() ? "" : "。足りない物：" + joined(less)), kLawCheck, word(status));
    }
  }

  void unused() {  // entries for a place that is no longer there
    std::map<std::string, std::set<std::string>> there;
    for (const Plan& plan : plans) {
      for (const Region& r : plan.regions) there["slabs"].insert(r.key), there["pressure"].insert(r.key);
      for (const Beam& b : plan.beams) {
        there["beams"].insert(b.key), there["pressure"].insert(b.key);
        for (const Opening& o : b.openings) there["openings"].insert(o.key);
      }
    }
    there["pressure"].insert("all");
    for (const Wall& w : walls) there["walls"].insert(w.id);
    for (const char* group : {"pressure", "beams", "slabs", "openings", "walls"}) {
      const json given = member(in, group);
      for (const auto& [key, v] : given.items()) {
        (void)v;
        if (!there[group].count(key)) note(std::string("入力の「") + group + "」の " + key + " は、今のモデルに当たる所がありません（使っていません）");
      }
    }
  }

  json report() {
    out = {{"version", "foundation-beams-1"}, {"status", "none"}, {"inputs", in}, {"regions", json::array()}, {"beams", json::array()}, {"slabs", json::array()}, {"footings", json::array()}, {"walls", json::array()}, {"storeys", json::array()}, {"materials", json::array()},
           {"notice", "参考値です。適合を確かめたものではありません。"},
           {"reading", "基礎梁は、直交する立上りの間の 1 本ずつ。長期は接地圧を亀甲（45 度）で分けた荷重（布基礎は、底盤の幅に掛かる接地圧）で、交わる基礎梁から交わる基礎梁までを 1 つの間として、中央は両端がピンの梁、端は両端が固定の梁として出す（大きくなる方を両方見る）。"
                       "短期は、耐力壁が許容耐力まで働いた時に脚に出る押し引き N ＝ y×（Qa÷L）×H を、直交する基礎梁で支えた梁に載せ、長期に足す。力は＋と−の両方の向きで、悪い方を取る"},
           {"not_included", "入れていない物：長期の重心のずれで片側に寄る接地圧、積雪時の短期、付着と定着・継手、底盤のねじれ・押し抜き、開口の隅の斜め筋、換気口・配管の穴、偏った布基礎のねじり、基礎梁の上のモルタルや増し打ち、くい"},
           {"basis", json::array({std::string("鉄筋の許容応力度：") + kLawSteel + "（令：https://laws.e-gov.go.jp/law/325CO0000000338 、告示：https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006510.pdf 、2026-12-24 に読んだ）",
                                  std::string("コンクリートの許容せん断応力度：") + kLawConcrete + "（https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006498.pdf 、2026-12-24 に読んだ）",
                                  std::string("応力度の組合せ（G＋P、G＋P＋K、G＋P＋W）：令第82条第二号の表。基礎の構造計算は同条第一号〜第三号：平12建告第1347号 第2（https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf 、2026-12-24 に読んだ）"),
                                  std::string("底盤の厚さ：") + kLawSlab + "（https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006503.pdf 、2026-12-24 に読んだ）",
                                  std::string("断面の式（at·ft·j、b·j·{α·fs＋0.5·wft·(pw−0.002)}、j＝7/8·d）は法令の本文に無い式：") + kConcreteBeam + "。pw は 0.002 から、上は長期 0.006・短期 0.012 で頭打ち（大きく見ない側）",
                                  std::string("長期の中央は両端がピン・端は両端が固定の梁、短期は耐力壁の脚の押し引き 0.5×Qa×H÷L を直交する基礎梁で支えた梁に載せる見方：公の計算例 9.3 と同じ形。") + kSchoolCalc1})}};
    readPlans();
    if (!any) {
      missing.push_back(pads ? "べた基礎か布基礎（独立基礎だけの家は扱っていません）" : "基礎（ツール › 基礎 で、べた基礎か布基礎を作る）");
      row("まとめ", "基礎梁と底盤", "足りない物：" + joined(missing), "", "対象外");
      out["missing"] = missing, out["notes"] = notes, out["rows"] = rows;
      return out;
    }
    readWalls();
    for (Plan& plan : plans) readPosts(plan);
    placeWalls();
    for (const auto& b : blocked) once(missing, b), open = true;
    json body = json::array();
    for (Plan& plan : plans) {
      readMaterials(plan);
      loadBeams(plan);
      const auto steel = rebarStress(grade, true, 13);
      out["materials"].push_back({{"plan", plan.name}, {"grade", grade}, {"grade_from", gradeFrom}, {"f_n_mm2", steel ? json(steel->f) : json()}, {"concrete_f_n_mm2", concreteF ? json(*concreteF) : json()}, {"concrete_from", concreteFrom}});
      row("材料", plan.name + "の鉄筋", steel ? steel->grade + "：引張り 長期 " + num(steel->longTension, 1) + "・短期 " + num(steel->shortTension, 1) + "、せん断補強 長期 " + num(steel->longShear, 1) + "・短期 " + num(steel->shortShear, 1) + " N/mm²（径 28 mm 以下の異形鉄筋。" + gradeFrom + "）"
                                        : "足りない物：" + gradeLack(), kLawSteel, steel ? "参考値" : "未評価");
      row("材料", plan.name + "のコンクリート", concreteF ? "F " + num(*concreteF, 1) + "：せん断 長期 " + num(shearStress(false), 3) + "・短期 " + num(shearStress(true), 3) + " N/mm²（" + concreteFrom + "）" : std::string("足りない物：コンクリートの設計基準強度"),
          kLawConcrete, concreteF ? "参考値" : "未評価");
      if (plan.mat && plan.regions.empty()) once(missing, plan.name + "：立上りで囲まれた区画がありません"), open = true;
      for (const Region& r : plan.regions)
        out["regions"].push_back({{"key", r.key}, {"name", r.name}, {"plan", plan.name}, {"area_m2", r.areaM2}, {"pressure_kn_m2", r.sigma ? json(*r.sigma) : json()}, {"from", r.sigmaFrom}});
      readOpenings(plan);
      reportBeams(plan);
      if (plan.mat) reportSlabs(plan);
      else reportFootings(plan);
    }
    for (const Wall& w : walls)
      out["walls"].push_back({{"id", w.id}, {"name", w.where}, {"storey", w.storey}, {"direction", w.x ? "X" : "Y"}, {"line_mm", w.line}, {"from_mm", w.from}, {"to_mm", w.to}, {"height_m", w.heightM}, {"qa_plus_kn", w.lacks.empty() ? json(w.kn[0]) : json()},
                              {"qa_minus_kn", w.lacks.empty() ? json(w.kn[1]) : json()}, {"factor", w.factor}, {"n_plus_kn", w.lacks.empty() ? json(inflection * w.kn[0] * w.factor / ((w.to - w.from) / 1000) * w.heightM) : json()},
                              {"n_minus_kn", w.lacks.empty() ? json(inflection * w.kn[1] * w.factor / ((w.to - w.from) / 1000) * w.heightM) : json()}, {"missing", w.lacks}, {"text", w.text}});
    unused();
    if (!youngOf()) note("曲げの耐力は引張りの筋で決まるとした式です。筋が多い断面では、コンクリートの圧縮で先に決まる事があります。ヤング係数比を出典つきで入れると、両方を計算して小さい方を使います");
    if (member(in, "slab_table").empty() && std::any_of(plans.begin(), plans.end(), [](const Plan& p) { return p.mat; }))
      note("底盤の曲げは、等しい力で押される薄い弾性の板として計算しています（底盤が隣の区画へ続く辺は固定、外周はピン、ポアソン比 0.2）。基準書の係数の表を使う時は「底盤の係数」に入れます");
    if (concreteF && member(in, "short_shear").empty()) note("コンクリートの短期の許容せん断応力度は、令第91条のとおり長期の 2 倍です。もっと小さい比を使う基準書に合わせる時は「短期せん断の比」に出典つきで入れます");
    if (shearFactor > 1) note("短期のせん断力は、水平力の分を " + num(shearFactor) + " 倍しています（" + str(member(in, "shear_factor"), "source") + "）");
    if (shortAsked())
      note("要確認：短期の接地圧は、転倒で増えた角の圧（底盤の自重を除く。地震と風・X と Y のいちばん悪い値）" + (from.shortNetKnM2 ? " " + num(*from.shortNetKnM2) + " kN/m²" : std::string()) +
           " を、すべての基礎梁と底盤に一様に掛けています。基礎梁では、壁の脚の押し引きの力にそのまま足しています（地反力の増えた分と脚の力は同じ転倒から出るので、打ち消し合う所もありますが、引かずに大きめに見ます）");
    if (from.shortNetKnM2 && from.shortRiseKnM2 && !member(in, "short_pressure").empty())
      note("入力した「短期の端の接地圧」は使っていません。前の章「接地圧と転倒」の値を使いました");
    note("足りない値の入れ場所：" + kWhere + "。配筋とかぶりは、基礎の配筋の入力（AI は generate_foundation の inputs.rebar）");
    out["status"] = over ? "over" : open ? "not_evaluated" : "within";
    json worst;
    std::string where;
    for (const char* group : {"beams", "slabs", "footings"})
      for (const auto& one : out.at(group)) {
        const auto look = [&](const json& checks, const std::string& name) {
          const json c = worstCheck(checks);
          if (!c.is_null() && (worst.is_null() || c.at("ratio").get<double>() > worst.at("ratio").get<double>())) worst = c, where = name + " " + str(one, "name");
        };
        look(one.at("checks"), group == std::string("beams") ? "基礎梁" : "底盤");
        for (const auto& o : one.value("openings", json::array())) look(o.at("checks"), str(o, "name") + "：基礎梁");
      }
    std::string text = worst.is_null() ? std::string() : "いちばん大きい検定比：" + where + " の " + str(worst, "name") + " " + num(worst.at("ratio"));
    if (!missing.empty()) text += (text.empty() ? "" : "。") + std::string("足りない物：") + joined(missing);
    json all = json::array({{{"part", "まとめ"}, {"item", "基礎梁と底盤"}, {"value", text}, {"basis", kLawCheck}, {"state", word(out.at("status").get<std::string>())}}});
    if (oneSpans) {  // lane structfig1: said first, on the screen and on the paper: the reading the ratios stand on
      const std::string premise = "基礎梁の支えは、両端の交わる基礎梁だけと見ています（" + std::to_string(oneSpans) + " 本、いちばん長い間 " + num(longestM, 3) +
                                  " m）。途中の柱と耐力壁の端は支えに数えず、柱が上から押す力も引いていないので、力は大きめに出ます。超える時は、主筋・せいを増やすか、交わる基礎梁を足して間を短くします";
      all.push_back({{"part", "前提"}, {"item", "基礎梁の曲げを見る長さ"}, {"value", premise}, {"basis", "令第82条・平12建告第1347号 第2 に、支えの取り方の定めは無い（設計者の判断）"}, {"state", "参考値"}});
      out["premise"] = {{"text", premise}, {"beams", oneSpans}, {"longest_m", longestM}};
    }
    for (auto& r : rows) all.push_back(std::move(r));
    out["missing"] = missing, out["notes"] = notes, out["rows"] = all;
    return out;
  }
};
}  // namespace

Result<std::string> foundationBeamText(const std::string& current, const std::string& change) {
  const json now = json::parse(current, nullptr, false), edit = json::parse(change, nullptr, false);
  try {
    return merged(now.is_object() ? now : json::object(), edit).dump();
  } catch (const Refused& r) {
    return Result<std::string>::failure(r.message);
  }
}
std::string foundationBeamInputs(const Document& document) {
  return member(json::parse(document.settings().projectOutline, nullptr, false), kKey).dump();
}
Status setFoundationBeams(Modeler& modeler, const std::string& change) {
  const std::string before = foundationBeamInputs(modeler.document());
  const auto text = foundationBeamText(before, change);
  if (!text) return Status::failure(text.error());
  if (json::parse(*text) == json::parse(before)) return Status::success();
  return modeler.setProjectOutlineData(kKey, *text, "", "", "Foundation Beams");
}
std::string foundationBeamReport(const Document& document, const std::string* inputs, const FoundationBeamAnswers* answers) {
  json in = json::parse(inputs ? *inputs : foundationBeamInputs(document), nullptr, false);
  if (!in.is_object()) in = json::object();
  Study study(document, in, answers ? *answers : foundationBeamAnswers(document));
  return study.report().dump();
}

}  // namespace sbr::doc
