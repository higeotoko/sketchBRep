// Lane ground3: see sbr/doc/FoundationPressure.h and docs/lanes/structurecalc.md.
#include "sbr/doc/FoundationPressure.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepGProp.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <nlohmann/json.hpp>
#include <numeric>

#include "sbr/ConstructionFoundation.h"
#include "sbr/ConstructionFrame.h"
#include "sbr/ConstructionRoofFit.h"
#include "sbr/WallTypes.h"
#include "sbr/doc/AtticStorage.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/MemberCheck.h"  // memberSnow
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PileSheets.h"
#include "sbr/doc/RegionValues.h"
#include "sbr/doc/SeismicLoad.h"
#include "sbr/doc/Schedules.h"
#include "PublicSources.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
using geom::PlanPoint;
using Loop = std::vector<PlanPoint>;

constexpr const char* kKey = "foundation_pressure";
constexpr double kSeismicLiveNm2 = 600;  // 令第85条第1項の表（一）（は）: only to say so; the row itself is loadTableRow's
const std::string kWhere = "ツール › 基礎 › べた基礎の接地圧と転倒...（AI は set_foundation_pressure）";
const std::string kLoads = "申請 › 構造・材料の入力 › 荷重（AI は set_load_inputs）";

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
json member(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_object() ? j.at(key) : json::object(); }
std::string str(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string(); }
std::optional<double> val(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? std::optional<double>(j.at(key).get<double>()) : std::nullopt;
}
std::string noticeRule(const std::string& rule) {  // foundationGroundStudy writes the 項 (of 第1), 「第1：…」 or that the notice has none
  if (rule.rfind("第1", 0) == 0) return "平12建告第1347号 " + rule;
  return rule.rfind("第", 0) == 0 ? "平12建告第1347号 第1 " + rule : rule;
}
json opt(const std::optional<double>& v) { return v ? json(*v) : json(nullptr); }

// ---- Plan geometry ----
double signedArea(const Loop& l) {
  double a = 0;
  for (std::size_t i = 0; i < l.size(); ++i) {
    const auto &p = l[i], &q = l[(i + 1) % l.size()];
    a += (p.x - l[0].x) * (q.y - l[0].y) - (q.x - l[0].x) * (p.y - l[0].y);
  }
  return a / 2;
}
std::size_t outerOf(const PlanLoops& s) {
  std::size_t best = 0;
  for (std::size_t i = 1; i < s.size(); ++i)
    if (std::abs(signedArea(s[i])) > std::abs(signedArea(s[best]))) best = i;
  return best;
}
double areaOf(const PlanLoops& s) {
  double a = 0;
  const std::size_t outer = s.empty() ? 0 : outerOf(s);
  for (std::size_t i = 0; i < s.size(); ++i) a += (i == outer ? 1 : -1) * std::abs(signedArea(s[i]));
  return a;
}
PlanPoint centreOf(const PlanLoops& s) {
  double a = 0, x = 0, y = 0;
  const std::size_t outer = s.empty() ? 0 : outerOf(s);
  for (std::size_t k = 0; k < s.size(); ++k) {
    const Loop& l = s[k];
    const double whole = signedArea(l), sign = (k == outer ? 1 : -1) * (whole < 0 ? -1 : 1);
    for (std::size_t i = 1; i + 1 < l.size(); ++i) {
      const double t = sign * ((l[i].x - l[0].x) * (l[i + 1].y - l[0].y) - (l[i + 1].x - l[0].x) * (l[i].y - l[0].y)) / 2;
      a += t, x += t * (l[0].x + l[i].x + l[i + 1].x) / 3, y += t * (l[0].y + l[i].y + l[i + 1].y) / 3;
    }
  }
  return a != 0 ? PlanPoint{x / a, y / a} : PlanPoint{};
}
bool insideLoop(const Loop& l, const PlanPoint& p) {
  bool in = false;
  for (std::size_t i = 0, j = l.size() - 1; i < l.size(); j = i++)
    if ((l[i].y > p.y) != (l[j].y > p.y) && p.x < (l[j].x - l[i].x) * (p.y - l[i].y) / (l[j].y - l[i].y) + l[i].x) in = !in;
  return in;
}
bool inside(const PlanLoops& s, const PlanPoint& p) {
  bool in = false;
  for (const auto& l : s) in = in != (l.size() >= 3 && insideLoop(l, p));
  return in;
}
// The area of a loop inside a counter-clockwise triangle (cut by its three sides in turn; a loop that is not convex leaves edges
// of no area along the cuts).
double insideTriangle(Loop p, const PlanPoint (&t)[3]) {
  for (int k = 0; k < 3 && !p.empty(); ++k) {
    const PlanPoint &a = t[k], &b = t[(k + 1) % 3];
    const auto side = [&](const PlanPoint& q) { return (b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x); };
    Loop out;
    for (std::size_t i = 0; i < p.size(); ++i) {
      const PlanPoint &u = p[i], &v = p[(i + 1) % p.size()];
      const double su = side(u), sv = side(v);
      if (su >= 0) out.push_back(u);
      if ((su >= 0) != (sv >= 0)) {
        const double r = su / (su - sv);
        out.push_back({u.x + r * (v.x - u.x), u.y + r * (v.y - u.y)});
      }
    }
    p = std::move(out);
  }
  return p.size() < 3 ? 0 : std::abs(signedArea(p));
}
double loopsInside(const Loop& s, const Loop& r) {
  double area = 0;
  const double turn = signedArea(r) < 0 ? -1 : 1;
  for (std::size_t i = 1; i + 1 < r.size(); ++i) {  // the fan of r: each triangle with its sign
    PlanPoint t[3] = {r[0], r[i], r[i + 1]};
    const double a = (t[1].x - t[0].x) * (t[2].y - t[0].y) - (t[2].x - t[0].x) * (t[1].y - t[0].y);
    if (std::abs(a) < 1e-9) continue;
    if (a < 0) std::swap(t[1], t[2]);
    area += (a < 0 ? -1 : 1) * turn * insideTriangle(s, t);
  }
  return area;
}

// The upward (up) or downward level faces of a shape, with their heights.
struct LevelFace {
  PlanLoops loops;
  double z = 0;
  bool up = true;
};
std::vector<LevelFace> levelFaces(const TopoDS_Shape& shape) {
  std::vector<LevelFace> out;
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    const BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) continue;
    gp_Dir normal = surface.Plane().Axis().Direction();
    if (!surface.Plane().Direct()) normal.Reverse();
    if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
    if (std::abs(normal.Z()) < 1 - 1e-6) continue;
    LevelFace f;
    f.z = surface.Plane().Location().Z();
    f.up = normal.Z() > 0;
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
      Loop loop;
      for (BRepTools_WireExplorer edge(TopoDS::Wire(w.Current()), face); edge.More(); edge.Next()) {
        const BRepAdaptor_Curve c(edge.Current());
        const bool back = edge.Current().Orientation() == TopAbs_REVERSED;
        const int steps = c.GetType() == GeomAbs_Line ? 1 : 24;
        for (int i = 0; i < steps; ++i) {
          const double k = static_cast<double>(back ? steps - i : i) / steps;
          const gp_Pnt p = c.Value(c.FirstParameter() + (c.LastParameter() - c.FirstParameter()) * k);
          loop.push_back({p.X(), p.Y()});
        }
      }
      if (loop.size() >= 3) f.loops.push_back(std::move(loop));
    }
    if (!f.loops.empty()) out.push_back(std::move(f));
  }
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
double numberIn(const json& v, const std::string& what, double low, double high, bool above) {
  if (!v.is_number() || !std::isfinite(v.get<double>())) throw Refused{what + "は数で入れます"};
  const double d = v.get<double>();
  if (d < low || d > high || (above && d <= low)) throw Refused{what + "は " + num(low) + (above ? " より大きく " : " 以上 ") + num(high) + " 以下で入れます"};
  return d;
}
std::string wordsIn(const json& j, const char* key, const std::string& what, bool must) {
  std::string s;
  if (j.contains(key) && !j.at(key).is_null()) {
    if (!j.at(key).is_string()) throw Refused{what + "は文字で入れます"};
    s = j.at(key).get<std::string>();
  }
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
  if (s.size() > 600 || s.find('\n') != std::string::npos) throw Refused{what + "は 1 行、200 字までです"};
  if (must && s.empty()) throw Refused{what + "が要ります"};
  return s;
}
// `least`: below it the value is told in another unit (no material, no room is so light), and it would be the unsafe side.
json single(const json& v, const char* key, const std::string& what, double high, double least = 0) {
  onlyKeys(v, {key, "source"}, what);
  if (!v.contains(key)) throw Refused{what + "の値（" + key + "）が要ります"};
  const double d = numberIn(v.at(key), what, 0, high, true);
  if (d < least) throw Refused{what + "の " + num(d, 3) + " は小さすぎます。単位を確かめて " + num(least) + " 以上で入れます"};
  return {{key, d}, {"source", wordsIn(v, "source", what + "の出典（source）", true)}};
}
json merged(json now, const json& edit) {
  onlyKeys(edit, {"concrete_unit", "qa_short", "live", "storeys", "extras", "snow", "first_floor", "wind_lift", "wind_low_x", "wind_low_y"}, "接地圧の入力");
  for (const auto& [key, v] : edit.items()) {
    if (key == "storeys" && v.is_object()) {
      json all = member(now, "storeys");
      for (const auto& [name, s] : v.items()) {
        if (s.is_null()) {
          all.erase(name);
          continue;
        }
        const std::string where = "階「" + name + "」";
        onlyKeys(s, {"q_earthquake_kn", "q_wind_x_kn", "q_wind_y_kn", "height_m", "source"}, where);
        json row = json::object();
        for (const auto& [k, what] : {std::pair<const char*, const char*>{"q_earthquake_kn", "地震の層せん断力"}, {"q_wind_x_kn", "風の層せん断力 X"}, {"q_wind_y_kn", "風の層せん断力 Y"}})
          if (s.contains(k) && !s.at(k).is_null()) row[k] = numberIn(s.at(k), where + "の" + what, 0, 1e5, false);
        if (s.contains("height_m") && !s.at("height_m").is_null()) row["height_m"] = numberIn(s.at("height_m"), where + "の高さ", 0, 20, true);
        if (row.empty()) {
          all.erase(name);
          continue;
        }
        row["source"] = wordsIn(s, "source", where + "の出典（source）", true);
        all[name] = row;
      }
      now.erase("storeys");
      if (!all.empty()) now["storeys"] = all;
      continue;
    }
    now.erase(key);
    if (v.is_null() || (v.is_object() && v.empty()) || (v.is_array() && v.empty())) continue;
    if (key == "concrete_unit") now[key] = single(v, "kn_m3", "鉄筋コンクリートの単位の重さ（kN/m³）", 50, 10);
    else if (key == "qa_short") now[key] = single(v, "kn_m2", "地盤の短期許容応力度", 1e5);
    else if (key == "live") now[key] = single(v, "n_m2", "床の積載荷重（基礎の計算、N/㎡）", 1e5, 100);
    else if (key == "snow") now[key] = single(v, "kn", "屋根全体の積雪荷重 S", 1e6);
    else if (key == "wind_lift" || key == "wind_low_x" || key == "wind_low_y") {  // lane structfig1: 0 may be the answer
      const std::string what = key == "wind_lift" ? "屋根の風の吹上げの合計" : std::string("1 階の下半分に当たる風の力 ") + (key == "wind_low_x" ? "X" : "Y");
      onlyKeys(v, {"kn", "source"}, what);
      if (!v.contains("kn")) throw Refused{what + "の値（kn）が要ります"};
      now[key] = {{"kn", numberIn(v.at("kn"), what, 0, 1e5, false)}, {"source", wordsIn(v, "source", what + "の出典（source）", true)}};
    } else if (key == "first_floor") {  // lane structcalc1
      onlyKeys(v, {"to", "source"}, "1 階の床の荷重の行き先（first_floor）");
      const std::string to = wordsIn(v, "to", "1 階の床の荷重の行き先（to）", true);
      if (to != "strip" && to != "ground") throw Refused{"1 階の床の荷重の行き先（to）は strip（布基礎）か ground（床束と土間から地面へ）です"};
      now[key] = {{"to", to}, {"source", wordsIn(v, "source", "1 階の床の荷重の行き先の出典（source）", true)}};
    } else if (key == "storeys") throw Refused{"storeys は {階の名前: {...}} の object です"};
    else {
      if (!v.is_array() || v.size() > 200) throw Refused{"extras は {name, kn, at, source} の配列（200 行まで）です"};
      json list = json::array();
      for (const json& e : v) {
        const std::string where = "ほかの重さ " + std::to_string(list.size() + 1);
        onlyKeys(e, {"name", "kn", "at", "source"}, where);
        if (!e.contains("kn")) throw Refused{where + "の重さ（kn）が要ります"};
        json row = {{"name", wordsIn(e, "name", where + "の名前（name）", true)}, {"kn", numberIn(e.at("kn"), where, 0, 1e5, true)}};
        if (e.contains("at") && !e.at("at").is_null()) {
          const json& at = e.at("at");
          if (!at.is_array() || at.size() != 2) throw Refused{where + "の位置（at）は平面の点 [x, y]（mm）です"};
          row["at"] = {numberIn(at[0], where + "の位置", -1e9, 1e9, false), numberIn(at[1], where + "の位置", -1e9, 1e9, false)};
        }
        row["source"] = wordsIn(e, "source", where + "の出典（source）", true);
        list.push_back(row);
      }
      now[key] = list;
    }
  }
  return now;
}

// ---- The model ----
struct Region {
  PlanLoops loops;
  std::string name;
  std::size_t plan = 0;
  double areaM2 = 0, lx = 0, ly = 0;       // m (short, long)
  double x0 = 0, x1 = 0, y0 = 0, y1 = 0;   // mm
  double outerMm = 0;                       // its length on the outline
  double stemM3 = 0, belowM3 = 0;
  double baseM2 = 0;                        // what presses on the ground: the 区画 itself, of a 布基礎 the 底盤 along its 立上り
};
struct Plan {
  ObjectId id;
  std::string name;
  double slabMm = 0;                        // of a 布基礎 its 底盤
};
// A weight with where it goes. longKn: G + P (ろ); seismicKn: G + P (は); deadKn: G. moreKn: what (ろ) has more than (は), for the short term.
struct Weight {
  std::string part, name, basis;
  double longKn = 0, seismicKn = 0, deadKn = 0;
  PlanPoint at;                  // its centre
  std::vector<double> share;     // per region, together 1
  double moreKn = 0;             // lane structverify1
  double snowMore = 0;           // lane structfig1: what the snow's short term (G + P + S) has over longKn
};

struct Study {
  const Document& d;
  json in;
  PressureAnswers from;
  std::vector<Plan> plans;
  std::vector<Region> regions;
  std::vector<Weight> weights;
  std::vector<SeismicStorey> storeys;
  std::vector<std::string> missing, notes;  // missing: the building's weight cannot be made without it
  std::optional<double> gamma, gl;
  std::string gammaFrom, blocked;           // blocked: no 区画 at all, why
  double concreteM3 = 0, bottomZ = 1e300;
  PlanPoint concreteAt;
  std::vector<double> topBearing;           // the plates' top per storey
  bool stripToo = false, matToo = false, piled = false;
  // Lane structcalc1: a 布基礎 presses on the ground with its 底盤 only.
  bool strip = false;
  std::vector<PlanLoops> bases;             // the undersides of the 底盤
  double onGroundM2 = 0;                    // the 1st floor over 床束 and 土間
  std::optional<double> soilKn;             // the soil on the 底盤, all of it
  std::string soilLack;


  static void once(std::vector<std::string>& list, const std::string& text) {
    if (std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
  }
  void note(const std::string& t) { once(notes, t); }
  void miss(const std::string& t) { once(missing, t); }

  std::string placeName(const Region& r) const {
    std::string a = pileGridReference(d, r.x0, r.y0), b = pileGridReference(d, r.x1, r.y1);
    if (a.empty() || b.empty()) a = "(" + num(r.x0, 0) + ", " + num(r.y0, 0) + ")", b = "(" + num(r.x1, 0) + ", " + num(r.y1, 0) + ")";
    return a + "〜" + b;
  }
  std::optional<std::size_t> regionAt(const PlanPoint& p) const {
    for (std::size_t i = 0; i < regions.size(); ++i)
      if (inside(regions[i].loops, p)) return i;
    return std::nullopt;
  }
  std::size_t nearest(const PlanPoint& p) const {
    std::size_t best = 0;
    double least = 1e300;
    for (std::size_t i = 0; i < regions.size(); ++i)
      for (const auto& l : regions[i].loops)
        for (std::size_t k = 0; k < l.size(); ++k) {
          const PlanPoint &a = l[k], &b = l[(k + 1) % l.size()];
          const double dx = b.x - a.x, dy = b.y - a.y, len = dx * dx + dy * dy;
          const double t = len > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len, 0.0, 1.0) : 0;
          const double dist = std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
          if (dist < least - 1e-6) least = dist, best = i;
        }
    return best;
  }
  // Areas straight down into the regions; what lies outside all of them (eaves, an overhang) to the nearest one.
  std::vector<double> sharesOf(const std::vector<PlanLoops>& faces) const {
    std::vector<double> in(regions.size(), 0.0);
    double whole = 0;
    for (const auto& f : faces) {
      const double area = areaOf(f);
      if (area <= 0) continue;
      whole += area;
      double here = 0;
      for (std::size_t i = 0; i < regions.size(); ++i) {
        const double a = std::max(0.0, planAreaInside(f, regions[i].loops));
        in[i] += a, here += a;
      }
      const double left = area - here;
      if (left <= area * 1e-6) continue;
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const auto& l : f)
        for (const auto& p : l) x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
      const double step = std::max({50.0, (x1 - x0) / 150, (y1 - y0) / 150});
      std::vector<double> cells(regions.size(), 0.0);
      double count = 0;
      for (double x = x0 + step / 2; x < x1; x += step)
        for (double y = y0 + step / 2; y < y1; y += step) {
          const PlanPoint p{x, y};
          if (!inside(f, p) || regionAt(p)) continue;
          ++cells[nearest(p)], ++count;
        }
      if (count == 0) cells[nearest(centreOf(f))] = count = 1;
      for (std::size_t i = 0; i < regions.size(); ++i) in[i] += left * cells[i] / count;
    }
    for (double& v : in) v = whole > 0 ? v / whole : 0;
    return in;
  }
  std::vector<double> evenly() const {
    double all = 0;
    for (const auto& r : regions) all += r.areaM2;
    std::vector<double> out;
    for (const auto& r : regions) out.push_back(r.areaM2 / all);
    return out;
  }
  // The base cut across `axis`: each strip's middle from `mid` (m) and its area (m2).
  std::vector<std::pair<double, double>> stripsOf(char axis, double x0, double x1, double y0, double y1, const PlanPoint& mid) const {
    constexpr int kStrips = 200;
    std::vector<std::pair<double, double>> out;
    const double from = axis == 'X' ? x0 : y0, step = ((axis == 'X' ? x1 : y1) - from) / kStrips;
    for (int i = 0; i < kStrips; ++i) {
      const double a = from + step * i, b = a + step;
      const PlanLoops cut = {axis == 'X' ? std::vector<PlanPoint>{{a, y0 - 1}, {b, y0 - 1}, {b, y1 + 1}, {a, y1 + 1}} : std::vector<PlanPoint>{{x0 - 1, a}, {x1 + 1, a}, {x1 + 1, b}, {x0 - 1, b}}};
      double area = 0;
      if (strip)
        for (const auto& f : bases) area += planAreaInside(f, cut) / 1e6;
      else
        for (const auto& r : regions) area += planAreaInside(r.loops, cut) / 1e6;
      if (area > 0) out.push_back({((a + b) / 2 - (axis == 'X' ? mid.x : mid.y)) / 1000, area});
    }
    return out;
  }
  PlanPoint middle() const {
    double a = 0, x = 0, y = 0;
    if (strip && !bases.empty()) {
      for (const auto& f : bases) {
        const PlanPoint c = centreOf(f);
        const double own = areaOf(f);
        a += own, x += own * c.x, y += own * c.y;
      }
      return {x / a, y / a};
    }
    for (const auto& r : regions) {
      const PlanPoint c = centreOf(r.loops);
      a += r.areaM2, x += r.areaM2 * c.x, y += r.areaM2 * c.y;
    }
    return {x / a, y / a};
  }
  // The base's bounds (mm) and its area (m2).
  struct Extent {
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300, area = 0;
  };
  Extent extent() const {
    Extent e;
    for (const auto& r : regions) {
      e.area += r.baseM2;
      if (!strip) e.x0 = std::min(e.x0, r.x0), e.x1 = std::max(e.x1, r.x1), e.y0 = std::min(e.y0, r.y0), e.y1 = std::max(e.y1, r.y1);
    }
    if (strip)
      for (const auto& f : bases)
        for (const auto& l : f)
          for (const auto& p : l) e.x0 = std::min(e.x0, p.x), e.x1 = std::max(e.x1, p.x), e.y0 = std::min(e.y0, p.y), e.y1 = std::max(e.y1, p.y);
    return e;
  }
  // A wall's line: half to the region on each side of it, all to the only one, to the nearest where there is none.
  std::vector<double> sharesOfLine(const PlanPoint& a, const PlanPoint& b) const {
    std::vector<double> out(regions.size(), 0.0);
    const double len = std::hypot(b.x - a.x, b.y - a.y);
    const double ux = (b.x - a.x) / len, uy = (b.y - a.y) / len, reach = 100;
    std::vector<double> cuts{0, len};
    for (const double side : {-reach, reach})
      for (const auto& r : regions)
        for (const auto& l : r.loops)
          for (std::size_t k = 0; k < l.size(); ++k) {
            const PlanPoint &p = l[k], &q = l[(k + 1) % l.size()];
            const auto across = [&](const PlanPoint& c) { return (c.y - a.y) * ux - (c.x - a.x) * uy - side; };
            const auto along = [&](const PlanPoint& c) { return (c.x - a.x) * ux + (c.y - a.y) * uy; };
            const double s = across(p), t = across(q);
            if ((s < 0) == (t < 0)) continue;
            const double at = along(p) + (along(q) - along(p)) * s / (s - t);
            if (at > 1e-6 && at < len - 1e-6) cuts.push_back(at);
          }
    std::sort(cuts.begin(), cuts.end());
    for (std::size_t i = 1; i < cuts.size(); ++i) {
      const double w = (cuts[i] - cuts[i - 1]) / len, m = (cuts[i] + cuts[i - 1]) / 2;
      if (w < 1e-12) continue;
      const PlanPoint c{a.x + ux * m, a.y + uy * m};
      const auto left = regionAt({c.x - uy * reach, c.y + ux * reach}), right = regionAt({c.x + uy * reach, c.y - ux * reach});
      if (left && right) out[*left] += w / 2, out[*right] += w / 2;
      else if (left || right) out[left ? *left : *right] += w;
      else out[nearest(c)] += w;
    }
    return out;
  }

  void readGround() {
    gl = groundLevelStudy(d).glZ;
    if (!gl)
      for (const FloorLevel& l : d.settings().levels)
        if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) gl = l.elevation;
    const json unit = member(in, "concrete_unit");
    if (const auto v = val(unit, "kn_m3")) gamma = v, gammaFrom = "入力の値。出典：" + str(unit, "source");
    else if (from.concreteUnit) gamma = from.concreteUnit, gammaFrom = "許容応力度と接地圧の入力。出典：" + from.concreteFrom;
  }

  void readRegions() {
    std::vector<geom::PlanWall> walls;
    std::vector<std::pair<std::size_t, std::size_t>> range;  // each plan's walls
    for (const Object& root : d.objects()) {
      const json manifest = json::parse(attr(root, "foundation_plan"), nullptr, false);
      if (!manifest.is_object() || !manifest.contains("inputs")) continue;
      const json& inputs = manifest.at("inputs");
      const std::string type = inputs.value("type", std::string("strip"));
      if (type == "pads") continue;
      if (inputs.contains("piles") && inputs.at("piles").is_object()) piled = true;
      const bool mat = type == "mat";
      (mat ? matToo : stripToo) = true;
      Plan plan{root.id, root.name.empty() ? std::string(mat ? "べた基礎" : "布基礎") : root.name, mat ? inputs.value("slab_thickness", 150.0) : inputs.value("footing_thickness", 150.0)};
      plans.push_back(plan);  // before the checks: a foundation that cannot be read is 未評価, not none
      const auto checked = construction::checkFoundation(d, json{{"foundation", root.id}}.dump());
      if (!checked) {
        blocked = plan.name + "：" + checked.error();
        return;
      }
      const json report = json::parse(*checked).at("plans").at(0);
      const std::string status = report.value("status", std::string());
      if (status != "current") {
        std::string why;
        for (const json& r : report.value("reasons", json::array())) why += (why.empty() ? "" : "・") + r.get<std::string>();
        blocked = plan.name + "：基礎が今のモデルと合っていません（" + why + "）。基礎を作り直します";
        return;
      }
      const double half = inputs.value("stem_width", 150.0) / 2;
      const std::size_t begin = walls.size();
      const auto line = [&](const json& a, const json& b) {
        const auto point = [](const json& p) { return PlanPoint{p.at(0).get<double>(), p.at(1).get<double>()}; };
        walls.push_back({point(a), point(b), half, half});
      };
      for (const json& s : report.at("sources")) line(s.at("start"), s.at("end"));
      if (manifest.contains("entrances"))  // the 玄関 door's run: its 立上り is lowered, not left out
        for (const json& s : manifest.at("entrances")) line(s.at("from"), s.at("to"));
      range.emplace_back(begin, walls.size());
    }
    if (plans.empty()) return;
    strip = stripToo && !matToo;
    for (std::size_t p = 0; p < plans.size(); ++p) {
      const std::vector<geom::PlanWall> own(walls.begin() + static_cast<std::ptrdiff_t>(range[p].first), walls.begin() + static_cast<std::ptrdiff_t>(range[p].second));
      const geom::RoomRegions found = geom::roomRegions(own);
      if (!found.looseEnds.empty())
        note(plans[p].name + "：ほかの立上りにつながらない立上りの端が " + std::to_string(found.looseEnds.size()) + " か所あります。閉じていない立上りは区画の境に数えていません");
      for (const auto& r : found.regions) {
        Region region;
        region.plan = p;
        region.loops.push_back(r.centre);
        for (const auto& h : r.centreHoles) region.loops.push_back(h);
        region.areaM2 = region.baseM2 = r.centreArea / 1e6;
        region.x0 = region.y0 = 1e300, region.x1 = region.y1 = -1e300;
        for (const auto& q : r.centre)
          region.x0 = std::min(region.x0, q.x), region.x1 = std::max(region.x1, q.x), region.y0 = std::min(region.y0, q.y), region.y1 = std::max(region.y1, q.y);
        const double w = (region.x1 - region.x0) / 1000, h = (region.y1 - region.y0) / 1000;
        region.lx = std::min(w, h), region.ly = std::max(w, h);
        region.name = placeName(region);
        regions.push_back(std::move(region));
      }
    }
    if (regions.empty()) {
      blocked = "立上りで囲まれた区画がありません";
      return;
    }
    std::sort(regions.begin(), regions.end(), [](const Region& a, const Region& b) {  // from the top left, as a plan is read
      if (std::abs(a.y1 - b.y1) > 1) return a.y1 > b.y1;
      if (std::abs(a.x0 - b.x0) > 1) return a.x0 < b.x0;
      return a.y0 > b.y0;
    });
    for (auto& r : regions)
      for (const auto& l : r.loops)
        for (std::size_t k = 0; k < l.size(); ++k) {
          const PlanPoint &a = l[k], &b = l[(k + 1) % l.size()];
          const double len = std::hypot(b.x - a.x, b.y - a.y);
          if (len < 1e-6) continue;
          const double nx = -(b.y - a.y) / len * 5, ny = (b.x - a.x) / len * 5, mx = (a.x + b.x) / 2, my = (a.y + b.y) / 2;
          if (!regionAt({mx + nx, my + ny}) || !regionAt({mx - nx, my - ny})) r.outerMm += len;
        }
  }

  // The concrete: per region above and under the slab, by the level faces (∫ z over the upward less the downward ones); the outer half
  // of the 立上り on the outline to the regions along it by their length there.
  void readConcrete() {
    double outer = 0, sx = 0, sy = 0;
    for (const auto& r : regions) outer += r.outerMm;
    for (const Plan& plan : plans) {
      const json manifest = json::parse(attr(*d.find(plan.id), "foundation_plan"));
      for (const auto& [id, stamp] : manifest.at("parts").items()) {
        (void)stamp;
        const Object* part = d.find(id);
        const std::string kind = part ? attr(*part, "kind") : std::string();
        if (kind == "foundation_earth_fill") note("土間の下の埋め戻し（砕石・土）の重さは入れていません。重さが分かれば「ほかの重さ」に入れます");
        const bool slab = kind == "foundation_slab", stem = kind == "foundation_stem", earth = kind == "foundation_earth_floor",
                   below = kind == "foundation_edge_footing" || kind == "foundation_ground_beam";
        const bool footing = strip && kind == "foundation_footing";
        if (strip && earth) {
          note("土間のコンクリートは、下の地面が直接受けると見て、布基礎の重さに入れていません");
          continue;
        }
        if (!slab && !stem && !below && !earth && !footing) continue;
        const TopoDS_Shape shape = d.worldShape(*part);
        GProp_GProps props;
        BRepGProp::VolumeProperties(shape, props);
        const double volume = std::abs(props.Mass()) / 1e9;
        concreteM3 += volume, sx += volume * props.CentreOfMass().X(), sy += volume * props.CentreOfMass().Y();
        const Bnd_Box box = construction::lineBounds(d, *part);
        double x0, y0, z0, x1, y1, z1;
        box.Get(x0, y0, z0, x1, y1, z1);
        if (!earth) bottomZ = std::min(bottomZ, z0 + box.GetGap());
        if (footing)
          for (auto& f : levelFaces(shape))
            if (!f.up && std::abs(f.z - (z0 + box.GetGap())) < 5) bases.push_back(std::move(f.loops));
        if (slab || footing) continue;  // γ d over the region's own area
        const auto faces = levelFaces(shape);
        std::vector<double> in(regions.size(), 0.0);
        double left = volume;
        for (std::size_t i = 0; i < regions.size(); ++i) {
          for (const auto& f : faces) in[i] += (f.up ? 1 : -1) * (f.z - z0) * planAreaInside(f.loops, regions[i].loops) / 1e9;
          left -= in[i];
        }
        for (std::size_t i = 0; i < regions.size(); ++i) {
          const double v = in[i] + (outer > 0 ? left * regions[i].outerMm / outer : left / static_cast<double>(regions.size()));
          (below ? regions[i].belowM3 : regions[i].stemM3) += v;
        }
      }
    }
    if (strip) {  // the 底盤 on each side of the 立上り's centre to the 区画 there; what is outside the outline to the 区画 along it, by length
      double whole = 0, here = 0;
      for (auto& r : regions) r.baseM2 = 0;
      for (const auto& f : bases) {
        whole += areaOf(f) / 1e6;
        for (auto& r : regions) {
          const double a = std::max(0.0, planAreaInside(f, r.loops)) / 1e6;
          r.baseM2 += a, here += a;
        }
      }
      if (outer > 0)
        for (auto& r : regions) r.baseM2 += std::max(0.0, whole - here) * r.outerMm / outer;
      if (whole <= 0 || std::any_of(regions.begin(), regions.end(), [](const Region& r) { return r.baseM2 <= 0; })) blocked = "布基礎の底盤の形が読めません。基礎を作り直します";
    }
    if (concreteM3 > 0) concreteAt = {sx / concreteM3, sy / concreteM3};
  }

  void add(const std::string& part, const std::string& name, double g, double pLong, double pSeismic, const std::vector<double>& share, const PlanPoint& at,
           const std::string& basis) {
    weights.push_back({part, name, basis, g + pLong, g + pSeismic, g, at, share, pLong - pSeismic});
  }

  void readStoreys() {
    for (const AreaRow& r : areaTable(d).rows) {
      if (r.basement) {
        miss("地階のある家は扱っていません（" + r.level + "）");
        continue;
      }
      if (!r.enclosedKnown || !r.legalKnown || r.level.empty()) continue;
      storeys.push_back({r.level, r.level, r.elevation, r.legalFloor / 1e6});
    }
    for (const std::string& lost : unreadStoreys(d)) miss(lost);  // left out, the weight on the ground would be too small
    if (storeys.empty()) miss("階（壁で囲まれた階のレベル）");
    topBearing.assign(storeys.size(), -1e300);
  }

  // The 1st floor's area (m2) per 区画 that 床束 (their tributary areas, floorPostLoads) and 土間 take.
  std::vector<double> floorOnGround() const {
    std::vector<double> out(regions.size(), 0.0);
    const json made = json::parse(floorPostLoads(d), nullptr, false);
    if (made.is_object() && made.contains("posts") && made.at("posts").is_array())
      for (const json& p : made.at("posts")) {
        const Object* post = d.find(str(p, "id"));
        const auto area = val(p, "area_m2");
        if (!post || !area) continue;
        const Bnd_Box box = construction::lineBounds(d, *post);
        if (box.IsVoid()) continue;
        const PlanPoint at{(box.CornerMin().X() + box.CornerMax().X()) / 2, (box.CornerMin().Y() + box.CornerMax().Y()) / 2};
        if (const auto i = regionAt(at)) out[*i] += *area;
      }
    for (const Plan& plan : plans)
      for (const json& e : json::parse(attr(*d.find(plan.id), "foundation_plan")).at("inputs").value("earth_floors", json::array())) {
        Loop loop;
        for (const json& q : e.value("outline", json::array())) loop.push_back({q.at(0).get<double>(), q.at(1).get<double>()});
        if (loop.size() < 3) continue;
        for (std::size_t i = 0; i < regions.size(); ++i) out[i] += std::max(0.0, planAreaInside({loop}, regions[i].loops)) / 1e6;
      }
    for (std::size_t i = 0; i < regions.size(); ++i) out[i] = std::min(out[i], regions[i].areaM2);
    return out;
  }

  // The building's weight, each part by the same rows, values and rules as seismicStoreyLoads (lane lw1), with its place in plan.
  std::optional<bool> heavySnow() const {
    return from.heavySnow ? from.heavySnow : confirmedHeavySnow(siteRegionValues(d));  // lane struct1: a depth that is only a candidate decides no region
  }
  void readBuilding() {
    readStoreys();
    if (storeys.empty()) return;
    const json base = json::parse(seismicStoreyLoads(d, storeys, true));  // (the 小屋組 is among the others)
    std::vector<std::optional<double>> beamUnit(storeys.size());
    bool roofGiven = false;  // lane structmerge1: その他の荷重 stands for a roof that is not in the model, as in the 地震力
    for (std::size_t s = 0; s < storeys.size(); ++s) {
      const json& b = base.at("storeys").at(s);
      const std::string noRoof = str(b, "no_roof");
      const bool given = !noRoof.empty() && std::find(from.roofGiven.begin(), from.roofGiven.end(), storeys[s].name) != from.roofGiven.end();
      if (given) note(storeys[s].name + "：屋根がモデルにありません。その重さは、この階の「その他の荷重」に入っている物として、底盤の面積に均して割り振ります");
      roofGiven = roofGiven || given;
      for (const json& m : b.at("missing"))
        if (!given || m != noRoof) miss(m.get<std::string>());
      for (const json& p : b.at("parts"))
        if (str(p, "part") == "床ばり") beamUnit[s] = val(p, "unit_n_m2");
    }
    const auto storeyAt = [&](double z) {
      int at = -1;
      for (std::size_t s = 0; s < storeys.size(); ++s)
        if (z >= storeys[s].elevation - 100) at = static_cast<int>(s);
      return at;
    };
    const auto centreOfAll = [](const std::vector<PlanLoops>& faces) {
      double a = 0, x = 0, y = 0;
      for (const auto& f : faces) {
        const double own = areaOf(f);
        const PlanPoint c = centreOf(f);
        a += own, x += own * c.x, y += own * c.y;
      }
      return a > 0 ? PlanPoint{x / a, y / a} : PlanPoint{};
    };

    // 屋根・もや（・積雪）
    std::vector<PlanLoops> roofFaces;
    for (const auto& roof : construction::roofsToFit(d, gp_Trsf())) {
      const int s = storeyAt(roof.bearing - 300);
      if (s < 0) continue;
      topBearing[static_cast<std::size_t>(s)] = std::max(topBearing[static_cast<std::size_t>(s)], roof.bearing);
      const Object* o = d.find(roof.id);
      const LoadValue v = loadValueFor(d, "roof:" + (o ? attr(*o, "roof_type") : std::string())), chosen = loadValueFor(d, "purlin");
      const auto [purlins, widest] = roofPurlinSupports(d, roof);
      double purlin = 0;
      std::string purlinText;
      if (chosen.from == "given" && chosen.known) purlin = chosen.value, purlinText = chosen.text;
      else if (purlins > 0 && widest <= 4000 + 1) {
        const LoadRow* row = loadTableRow(widest <= 2000 + 1 ? "purlin_2m" : "purlin_4m");
        purlin = row->value, purlinText = "令第84条 もや " + num(row->value, 0) + " N/㎡";
      }
      int k = 0;
      for (const auto& p : roof.planes) {
        std::vector<PlanLoops> faces;
        for (const auto& f : p.faces) {
          PlanLoops loops;
          for (const auto& l : f) {
            Loop loop;
            for (const auto& q : l) loop.push_back({q.x, q.y});
            if (loop.size() >= 3) loops.push_back(std::move(loop));
          }
          if (!loops.empty()) faces.push_back(std::move(loops));
        }
        const double slope = p.planArea() * std::sqrt(1 + p.slope() * p.slope()) / 1e6;
        if (slope <= 0) continue;
        const auto share = sharesOf(faces);
        const PlanPoint at = centreOfAll(faces);
        const std::string name = roof.name + " 面 " + std::to_string(++k), area = " × 屋根面 " + num(slope) + "㎡";
        if (v.known) add("屋根", name, v.value * slope / 1000, 0, 0, share, at, v.text + area);
        if (purlin > 0) add("もや", name, purlin * slope / 1000, 0, 0, share, at, purlinText + area);
        roofFaces.insert(roofFaces.end(), faces.begin(), faces.end());
      }
    }
    if (roofFaces.empty() && !roofGiven) miss("屋根（屋根の道具の屋根が見つかりません）");
    if (const json snow = member(in, "snow"); !snow.empty() && !val(snow, "kn")) miss("屋根全体の積雪荷重 S の値（入力が読めません）");  // lane struct1: a file of another shape
    else if (!snow.empty() && (!roofFaces.empty() || roofGiven)) {
      const double s = *val(snow, "kn");
      if (const auto heavy = heavySnow(); heavy && !*heavy)  // lane structfig1: 令第82条's table: outside a 多雪区域 only G + P + S has the snow
        weights.push_back({"積雪", "屋根の積雪荷重", "S " + num(s) + " kN（出典：" + str(snow, "source") + "）。令第82条の表：多雪区域でないので、積雪時の短期 G＋P＋S だけに入れる",
                           0, 0, 0, roofFaces.empty() ? middle() : centreOfAll(roofFaces), roofFaces.empty() ? evenly() : sharesOf(roofFaces), 0, s});
      else weights.push_back({"積雪", "屋根の積雪荷重", "S " + num(s) + " kN（出典：" + str(snow, "source") + "）。令第82条の表の多雪区域：長期（積雪時）0.7S、地震時・暴風時 0.35S",
                         0.7 * s, 0.35 * s, 0, roofFaces.empty() ? middle() : centreOfAll(roofFaces), roofFaces.empty() ? evenly() : sharesOf(roofFaces), 0, 0.3 * s});
    }

    // 床・床ばり・積載・天井. One ceiling over every place of the plan, and one more under each upper floor there.
    const json ownLive = member(in, "live");
    const double live = val(ownLive, "n_m2").value_or(kFoundationLiveNm2);
    const LoadValue liveSeismic = loadValueFor(d, "floor_live_seismic"), ceiling = loadValueFor(d, "ceiling"), first = loadValueFor(d, "floor"),
                    upper = loadValueFor(d, "floor_upper");
    const double seismic = liveSeismic.known ? liveSeismic.value : kSeismicLiveNm2;
    const std::string liveText = ownLive.empty() ? "令第85条第1項の表（一）（ろ）" + num(live, 0) + " N/㎡（地震・風の時は（は）" + num(seismic, 0) + " N/㎡でも計算し、接地圧の大きい方）"
                                                 : num(live, 0) + " N/㎡（入力の値。出典：" + str(ownLive, "source") + "。地震・風の時は（は）" + num(seismic, 0) + " N/㎡でも計算し、接地圧の大きい方）";
    const auto floorParts = [&](const std::string& name, double area, const std::vector<double>& share, const PlanPoint& at, const LoadValue& dead,
                                std::optional<double> beams, bool ceilingToo, const std::vector<double>* ceilingShare = nullptr, double ceilingArea = 0) {
      const std::string by = " × " + num(area) + "㎡";
      if (dead.known) add("床", name + "の床", dead.value * area / 1000, 0, 0, share, at, dead.text + by);
      if (beams) add("床ばり", name + "の床ばり", *beams * area / 1000, 0, 0, share, at, "床ばり " + num(*beams, 0) + " N/㎡" + by);
      add("積載", name + "の積載荷重", 0, live * area / 1000, seismic * area / 1000, share, at, liveText + by);
      if (ceilingToo && ceiling.known) add("天井", name + (beams ? "の下の天井" : "の上の天井"), ceiling.value * (ceilingShare ? ceilingArea : area) / 1000, 0, 0, ceilingShare ? *ceilingShare : share, at, ceiling.text + (ceilingShare ? " × " + num(ceilingArea) + "㎡" : by));
    };
    double all = 0;
    for (const auto& r : regions) all += r.areaM2;
    if (!first.known) miss("1階の床の重さ：令第84条の床の行（板張・畳敷）か、値と出典が入っていません（" + kLoads + " の「1階の床」）");
    if (!ceiling.known) miss("天井の重さ：天井に当たる令第84条の行か、値と出典が入っていません");
    if (!strip) floorParts(storeys[0].name, all, evenly(), middle(), first, std::nullopt, true);
    else {  // lane structcalc1: what the 床束 and the 土間 take goes to the ground beside the 布基礎, if the person reads it so
      const std::vector<double> ground = floorOnGround();
      for (const double a : ground) onGroundM2 += a;
      const std::string to = str(member(in, "first_floor"), "to");
      if (onGroundM2 > 0.01 && to.empty())
        miss("1 階の床の荷重の行き先（床束と土間の上の " + num(onGroundM2) + "㎡ を布基礎に載せるか。first_floor の to に strip か ground と、出典。AI は set_foundation_pressure）");
      const std::vector<double> even = evenly();
      std::vector<double> share;
      PlanPoint at;
      double area = 0;
      for (std::size_t i = 0; i < regions.size(); ++i) {
        const double a = to == "ground" ? std::max(0.0, regions[i].areaM2 - ground[i]) : regions[i].areaM2;
        const PlanPoint c = centreOf(regions[i].loops);
        share.push_back(a), area += a, at.x += a * c.x, at.y += a * c.y;
      }
      for (double& v : share) v = area > 0 ? v / area : 0;
      if (area > 0) at = {at.x / area, at.y / area};
      else at = middle();
      floorParts(storeys[0].name, area, share, at, first, std::nullopt, true, &even, all);
      if (onGroundM2 > 0.01 && !to.empty())
        note("1 階の床の荷重：床束と土間の上の " + num(onGroundM2) + "㎡ は" + (to == "ground" ? "地面が受けるので、布基礎に載せていません（長期は軽く、転倒は止める重さが減ります）" : "布基礎に載せています") + "。出典：" + str(member(in, "first_floor"), "source"));
    }
    // Lane structload3: the floors at no storey's height (小屋裏物置 apart: its own weight below), each with the storey it is nearest to.
    std::vector<std::vector<PlanLoops>> otherFloors(storeys.size());
    const auto attics = atticStoragesOf(d).items;
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, "kind");
      if ((kind != "floor_sheathing" && kind != "slab") || o.shape.IsNull()) continue;
      const Bnd_Box box = construction::lineBounds(d, o);
      if (box.IsVoid()) continue;
      const double z = box.CornerMax().Z();
      if (z < storeys[0].elevation + 1500 || std::any_of(storeys.begin(), storeys.end(), [&](const SeismicStorey& s) { return std::abs(z - s.elevation) <= 300; })) continue;
      if (std::any_of(attics.begin(), attics.end(), [&](const AtticStorage& a) { return std::abs(a.floorZ - z) <= 300; })) continue;
      std::size_t closest = storeys.size() > 1 ? 1 : 0;
      for (std::size_t s = 1; s < storeys.size(); ++s)
        if (std::abs(z - storeys[s].elevation) < std::abs(z - storeys[closest].elevation)) closest = s;
      for (auto& f : levelFaces(d.worldShape(o)))
        if (f.up && std::abs(f.z - z) < 5) otherFloors[closest].push_back(std::move(f.loops));
    }
    if (!otherFloors[0].empty()) miss("階の高さでない床（小屋裏物置でない物）があり、その床と積載の重さが底盤に入っていません");
    for (std::size_t s = 1; s < storeys.size(); ++s) {
      std::vector<PlanLoops> boards, slabs;
      for (const auto& o : d.objects()) {
        const std::string kind = attr(o, "kind");
        if ((kind != "floor_sheathing" && kind != "slab") || o.shape.IsNull()) continue;
        const Bnd_Box box = construction::lineBounds(d, o);
        if (box.IsVoid() || std::abs(box.CornerMax().Z() - storeys[s].elevation) > 300) continue;
        for (auto& f : levelFaces(d.worldShape(o)))
          if (f.up && std::abs(f.z - box.CornerMax().Z()) < 5) (kind == "slab" ? slabs : boards).push_back(std::move(f.loops));
      }
      const auto& faces = boards.empty() ? slabs : boards;
      double area = 0;
      for (const auto& f : faces) area += areaOf(f) / 1e6;
      if (area <= 0) {
        miss(storeys[s].name + "の床の形（床の道具の床か、架構の床板）");
        continue;
      }
      // Lane structload1: the stairs arriving here, where that floor is open: the law's floor area and the 地震力 have them, the shape does not.
      std::vector<double> share = sharesOf(faces);
      PlanPoint at = centreOfAll(faces);
      double climb = 0;
      for (const StairPlan& stair : stairPlans(d)) {
        if (std::abs(stair.z - storeys[s].elevation) > 300) continue;
        for (const auto& tread : stair.treads) {
          Loop loop;
          for (const auto& [x, y] : tread) loop.push_back({x, y});
          double left = areaOf({loop});
          for (const auto& f : faces) left -= std::max(0.0, planAreaInside({loop}, f));
          left /= 1e6;
          if (left <= 1e-4) continue;
          const std::vector<double> own = sharesOf({{loop}});
          const PlanPoint c = centreOf({loop});
          for (std::size_t i = 0; i < share.size(); ++i) share[i] = (share[i] * area + own[i] * left) / (area + left);
          at = {(at.x * area + c.x * left) / (area + left), (at.y * area + c.y * left) / (area + left)};
          area += left, climb += left;
        }
      }
      if (climb > 0.01) note(storeys[s].name + "の階段の穴 " + num(climb) + "㎡ は、階段を同じ広さの床と見て、床と積載の重さを入れています（法の床面積と地震力の重さに合わせて。階段そのものの重さは拾っていません）");
      // Lane structload3: the floor there at another height (lowered more than 300 mm) is in no 区画: 0, or the pressure is too small.
      double unread = 0;
      for (const auto& f : otherFloors[s]) {
        double own = areaOf(f);
        for (const auto& g : faces) own -= std::max(0.0, planAreaInside(f, g));
        unread += std::max(0.0, own) / 1e6;
      }
      if (unread > 0.05)
        miss(storeys[s].name + "の床：高さが階の高さから 300 mm を超えて違う床 " + num(unread) + "㎡ が読めず、その床と積載の重さが底盤に入っていません");
      // What the drawn floor and the stairs lack of the 床面積 (round a stair, a room without a floor), which the 地震力 weighs: on the open
      // places within the walls, evenly.
      if (const double rest = storeys[s].floorM2 - area; rest > 0.05 && unread <= 0.05) {
        std::vector<PlanLoops> plan;
        double whole = 0;
        for (const auto& loop : Modeler::enclosedOutlines(d, storeys[s].elevation)) {
          Loop one;
          for (const gp_Pnt& p : loop) one.push_back({p.X(), p.Y()});
          if (one.size() >= 3) plan.push_back({one}), whole += areaOf(plan.back()) / 1e6;
        }
        const double open = whole - area;
        if (open < rest - 0.05)
          miss(storeys[s].name + "の床：床の形から読めた " + num(area) + "㎡ が、法の床面積 " + num(storeys[s].floorM2) + "㎡ より小さく、残りの床と積載の重さをどこに載せるか読めません");
        else {
          const std::vector<double> all = sharesOf(plan);
          std::vector<double> gap(share.size(), 0.0);
          double sum = 0;
          for (std::size_t i = 0; i < share.size(); ++i) gap[i] = std::max(0.0, all[i] * whole - share[i] * area), sum += gap[i];
          const PlanPoint c = centreOfAll(plan), hole{(c.x * whole - at.x * area) / open, (c.y * whole - at.y * area) / open};
          for (std::size_t i = 0; i < share.size(); ++i) share[i] = (share[i] * area + (sum > 0 ? gap[i] / sum : all[i]) * rest) / (area + rest);
          at = {(at.x * area + hole.x * rest) / (area + rest), (at.y * area + hole.y * rest) / (area + rest)};
          note(storeys[s].name + "の床：床の形と階段の面積 " + num(area) + "㎡ が法の床面積 " + num(storeys[s].floorM2) + "㎡ に足りない " + num(rest) + "㎡ の重さは、床の無い所（階段のまわりなど）に均して載せています（地震力の重さに合わせて）");
          area += rest;
        }
      } else if (storeys[s].floorM2 > 0 && std::abs(area - storeys[s].floorM2) > storeys[s].floorM2 * 0.03)
        note(storeys[s].name + "の床の形の面積 " + num(area) + "㎡ と、法の床面積 " + num(storeys[s].floorM2) + "㎡ が違います。区画への割り振りは床の形で数えています");
      floorLawM2 += storeys[s].floorM2, floorArrivedM2 += area * std::accumulate(share.begin(), share.end(), 0.0);
      floorParts(storeys[s].name, area, share, at, upper, beamUnit[s - 1], true);
    }

    if (floorLawM2 - floorArrivedM2 > 0.05)
      miss("家全体の床の照らし合わせ：上の階の法の床面積 " + num(floorLawM2) + "㎡ のうち、底盤の区画に載ったのは " + num(floorArrivedM2) + "㎡ です");

    // 壁
    const LoadRow* frame = loadTableRow("wall_frame");
    double gapMx = 0, gapMy = 0;
    for (const auto& o : d.objects()) {
      if (attr(o, "kind") != "wall" || o.shape.IsNull()) continue;
      const auto face = wallFace(d, o);  // lane structload1: its own head, not the rectangle to its highest point
      if (!face || storeyAt(face->z0) < 0) continue;
      const double t0 = face->t0, t1 = face->t1, area = face->areaM2(t0, t1, face->z0, face->z1);
      if (area <= 0) continue;
      const std::string type = attr(o, "wall_type");
      const LoadValue out = loadValueFor(d, "wall_out:" + type), inner = loadValueFor(d, "wall_in:" + type);
      for (const auto& [v, key] : {std::pair<const LoadValue&, std::string>{out, "wall_out:"}, {inner, "wall_in:"}})
        if (!v.known) miss("壁の重さ：" + loadPartLabel(key + type) + " に当たる令第84条の行か、値と出典が入っていません");
      if (!out.known || !inner.known) continue;
      const auto place = [&](double t) { return PlanPoint{face->px + face->ux * t, face->py + face->uy * t}; };
      const PlanPoint a = place(t0), c = place(t1);
      std::vector<double> share;
      double heavy = (t0 + t1) / 2;
      if (face->head.empty()) share = sharesOfLine(a, c);
      else {
        share.assign(regions.size(), 0.0), heavy = 0;
        const int parts = std::max(1, static_cast<int>(std::ceil((t1 - t0) / 100)));
        for (int k = 0; k < parts; ++k) {
          const double from = t0 + (t1 - t0) * k / parts, to = t0 + (t1 - t0) * (k + 1) / parts, own = face->areaM2(from, to, face->z0, face->z1) / area;
          const std::vector<double> one = sharesOfLine(place(from), place(to));
          for (std::size_t i = 0; i < share.size(); ++i) share[i] += own * one[i];
          heavy += own * (from + to) / 2;
        }
      }
      const double unit = frame->value + out.value + inner.value;
      const auto preset = construction::wallType(type);
      add("壁", (o.name.empty() ? std::string("壁") : o.name) + (preset ? "（" + preset->name + "）" : std::string()), unit * area / 1000, 0, 0, share, place(heavy),
          "軸組 " + num(frame->value, 0) + " ＋ 外側 " + num(out.value, 0) + " ＋ 内側 " + num(inner.value, 0) + " ＝ " + num(unit, 0) + " N/㎡ × 壁面 " + num(area) + "㎡");
      const bool insulated = from.wallInsulationNm2 && !Modeler::insulationText(o).empty();
      for (const WallGap& g : wallGaps(d, o, *face)) {  // lane structfig1
        const double m2 = face->areaM2(g.t0, g.t1, g.z0, g.z1), kn = m2 * (unit + (insulated ? *from.wallInsulationNm2 : 0)) / 1000;
        const PlanPoint mid = place((g.t0 + g.t1) / 2);
        gapM2 += m2, gapKn += kn, gapMx += kn * mid.x, gapMy += kn * mid.y;
      }
    }
    if (gapKn > 1e-9) gapAt = {gapMx / gapKn, gapMy / gapKn};
    // Lane structaudit2: the outer walls not drawn up to the roof (妻の三角, a 片流れ's high side), as the 地震力 takes them; lane structload2: by their shape.
    for (const RoofSideWall& w : wallsUnderRoofs(d, storeys)) {
      const Object* o = d.find(w.wall);
      if (!o || w.areaM2 <= 0) continue;
      const std::string type = attr(*o, "wall_type");
      const LoadValue out = loadValueFor(d, "wall_out:" + type), inner = loadValueFor(d, "wall_in:" + type);
      for (const auto& [v, key] : {std::pair<const LoadValue&, std::string>{out, "wall_out:"}, {inner, "wall_in:"}})
        if (!v.known) miss("壁の重さ：" + loadPartLabel(key + type) + " に当たる令第84条の行か、値と出典が入っていません");
      if (!out.known || !inner.known) continue;
      const double length = std::hypot(w.x1 - w.x0, w.y1 - w.y0), half = length / static_cast<double>(w.parts.size()) / 2;
      if (length < 1) continue;
      const double ux = (w.x1 - w.x0) / length, uy = (w.y1 - w.y0) / length;
      std::vector<double> share(regions.size(), 0.0);
      PlanPoint heavy{0, 0};
      for (const auto& p : w.parts) {
        const std::vector<double> one = sharesOfLine({p.x - ux * half, p.y - uy * half}, {p.x + ux * half, p.y + uy * half});
        for (std::size_t i = 0; i < share.size(); ++i) share[i] += one[i] * p.areaM2 / w.areaM2;
        heavy.x += p.x * p.areaM2 / w.areaM2, heavy.y += p.y * p.areaM2 / w.areaM2;
      }
      const double unit = frame->value + out.value + inner.value;
      add("壁", (o->name.empty() ? std::string("壁") : o->name) + "の上（描いていない妻の壁を足した）", unit * w.areaM2 / 1000, 0, 0, share, heavy, "下の壁と同じ仕上げと見て " + num(unit, 0) + " N/㎡ × 壁面 " + num(w.areaM2) + "㎡");
    }

    // ほかの重さ
    for (const auto& m : from.othersMissing) miss(m);
    for (const auto& o : from.others) {
      const bool isLive = o.name.find("積載荷重") != std::string::npos;  // a balcony's, an attic's: it holds nothing down when the live load is taken as 0
      weights.push_back({"ほか", o.name, "建物の重さと地震力の計算の値。底盤の面積に均して割り振り", o.longKn, o.seismicKn, isLive ? 0 : o.seismicKn, middle(), evenly(), isLive ? o.longKn - o.seismicKn : 0});
    }
    if (from.wallInsulationNm2) {  // lane structload1: the 地震力 has no lower half of the 1st storey's walls: the foundation has it
      std::map<std::string, double> left;
      for (const auto& o : d.objects())
        if (attr(o, "kind") == "wall" && !o.shape.IsNull() && !Modeler::insulationText(o).empty())
          if (const auto face = wallFace(d, o); face && storeyAt(face->z0) >= 0) left[o.id] = face->areaM2(face->t0, face->t1, face->z0, face->z1);
      for (const RoofSideWall& w : wallsUnderRoofs(d, storeys))
        if (const auto it = left.find(w.wall); it != left.end()) it->second += w.areaM2;
      for (const SeismicWallShare& share : seismicWallShares(d, storeys))
        if (const auto it = left.find(share.id); it != left.end()) it->second -= share.areaM2;
      double m2 = 0;
      for (const auto& [id, area] : left) m2 += std::max(0.0, area);
      const double kn = m2 * *from.wallInsulationNm2 / 1000;
      if (kn > 1e-6)
        weights.push_back({"ほか", "壁の断熱材（1 階の壁の下半分）", num(*from.wallInsulationNm2, 0) + " N/㎡ × 壁面 " + num(m2) + "㎡（地震力には入らない分）。底盤の面積に均して割り振り", kn, kn, kn, middle(), evenly()});
    }
    if (in.contains("extras") && !in.at("extras").is_array()) miss("「ほかの重さ」の入力（読めません）");
    if (in.contains("extras") && in.at("extras").is_array())
      for (const json& e : in.at("extras")) {
        const bool placed = e.is_object() && e.contains("at");
        if (!val(e, "kn") || (placed && !(e.at("at").is_array() && e.at("at").size() == 2 && e.at("at")[0].is_number() && e.at("at")[1].is_number()))) {
          miss("「ほかの重さ」の入力（読めない行があります）");
          continue;
        }
        std::vector<double> share = evenly();
        PlanPoint at = middle();
        std::string where = "底盤の面積に均して割り振り";
        if (e.contains("at")) {
          at = {e.at("at")[0].get<double>(), e.at("at")[1].get<double>()};
          const std::size_t i = regionAt(at).value_or(nearest(at));
          std::fill(share.begin(), share.end(), 0.0);
          share[i] = 1, where = "区画 " + std::to_string(i + 1);
        }
        const double kn = *val(e, "kn");
        weights.push_back({"ほか", str(e, "name"), "入力の値。出典：" + str(e, "source") + "。" + where, kn, kn, kn, at, share});
      }
    const std::optional<bool> heavy = heavySnow();
    // Lane structaudit2: 多雪区域's S over the roof's plan: under 0.5 kN/m² it is the load of a square metre or another unit, not the whole roof's.
    if (const auto s = val(member(in, "snow"), "kn"); s && !roofFaces.empty()) {
      double plan = 0;
      for (const auto& f : roofFaces) plan += areaOf(f) / 1e6;
      if (heavy && !*heavy) {
        if (*s < 0.05 * plan) snowLack = "屋根全体の積雪荷重 S（入力の " + num(*s) + " kN は、屋根の水平投影 " + num(plan) + "㎡ で割ると " + num(*s / plan, 3) + " kN/m² です。1 ㎡ あたりでなく屋根全体の kN か確かめます）";
      } else if (heavy && *s < 0.5 * plan) miss("屋根全体の積雪荷重 S（入力の " + num(*s) + " kN は、屋根の水平投影 " + num(plan) + "㎡ で割ると " + num(*s / plan, 3) + " kN/m² で、多雪区域には小さすぎます。1 ㎡ あたりでなく屋根全体の kN か確かめます）");
    }
    if (member(in, "snow").empty()) {
      if (heavy && *heavy) miss("多雪区域なので、屋根全体の積雪荷重 S（令第86条）と出典。令第82条の表の 0.7S・0.35S に使います（" + kWhere + "）");
      else if (!heavy) miss("多雪区域（令第86条第2項ただし書）かどうか（敷地の区域の答えか、地震力の入力。多雪区域なら 0.7S・0.35S が加わる）");  // lane structaudit2: was a note only
      else {  // lane structfig1: the depth the members' checks take, over the roof's plan
        const MemberSnow snow = memberSnow(d);
        double plan = 0;
        for (const auto& f : roofFaces) plan += areaOf(f) / 1e6;
        if (snow.load && plan > 0) {
          const double s = snow.load->perM2 * plan / 1000;
          weights.push_back({"積雪", "屋根の積雪荷重", "S ＝ " + num(snow.load->perM2, 0) + " N/㎡ × 屋根の水平投影 " + num(plan) + "㎡ ＝ " + num(s) + " kN（" + snow.text + "。ここは勾配で減らさない）。積雪時の短期 G＋P＋S だけに入れる",
                             0, 0, 0, centreOfAll(roofFaces), sharesOf(roofFaces), 0, s});
        } else
          snowLack = "積雪時の短期（G＋P＋S）の接地圧に使う積雪荷重：" + (snow.load ? std::string("屋根がモデルに無いので、屋根全体の S と出典（" + kWhere + "）") : snow.missing.empty() ? snow.regionMissing : snow.missing + "。または屋根全体の S（" + kWhere + "）");
      }
    }
  }

  // ---- The answers ----
  json rows = json::array();
  // Lane structfig1 (docs/406 その 41): the walls' weight counted over their windows and doors: not there to hold the building down.
  double gapM2 = 0, gapKn = 0;
  PlanPoint gapAt;
  std::string snowLack;                     // lane structfig1: why the snow's short term (G + P + S) is not worked out
  void row(const std::string& part, const std::string& item, const std::string& value, const std::string& basis, const std::string& state) {
    rows.push_back({{"part", part}, {"item", item}, {"value", value}, {"basis", basis}, {"state", state}});
  }

  json report() {
    json out = {{"version", "foundation-pressure-1"}, {"status", "none"}, {"inputs", in}, {"regions", json::array()}, {"overturning", json::array()},
                {"storeys", json::array()}, {"whole", nullptr}, {"weights", json::array()}, {"spec", json::array()}};
    // 形式と仕様: foundationGroundStudy's rows.
    const FoundationGroundStudy study = foundationGroundStudy(d);
    int outside = 0;
    for (const auto& r : study.rows) {
      out["spec"].push_back({{"part", r.part}, {"item", r.item}, {"value", r.value}, {"rule", r.rule}, {"result", r.result}});
      outside += r.result == "規定外";
      if (!r.rule.empty() || r.item == "種類") row("形式と仕様", r.part + "：" + r.item, r.value, noticeRule(r.rule), r.result);
    }
    out["spec_outside"] = outside;

    readGround();
    std::optional<double> qaLong = study.ground.allowableKNm2, qaShort;
    std::string longText = qaLong ? (study.ground.basis.empty() ? std::string("基礎・地盤の入力の値") : study.ground.basis) : "", shortText;
    if (from.groundKnown) qaLong = from.qaLong, qaShort = from.qaShort, longText = shortText = from.groundText;
    if (const json given = member(in, "qa_short"); !given.empty()) {
      const auto v = val(given, "kn_m2");
      if (qaShort && std::abs(*qaShort - *v) > 0.05) note("地盤の短期許容応力度が 2 つあって違います：ここの入力 " + num(*v) + "、許容応力度の計算 " + num(*qaShort) + " kN/m²。ここの入力を使っています");
      qaShort = v, shortText = "入力の値。出典：" + str(given, "source");
    }
    std::string tooMuch;  // lane structaudit2: no way of 令第93条・告示1113号 gives more than twice the long-term value
    if (qaLong && qaShort && *qaShort > 2 * *qaLong + 0.05)
      tooMuch = "地盤の短期許容応力度（" + num(*qaShort) + " kN/m² は長期 " + num(*qaLong) + " の 2 倍を超えています。告示のどの求め方でも 2 倍を超えないので使いません。長期の値か単位を確かめます）", qaShort.reset();
    out["ground"] = {{"long_kn_m2", opt(qaLong)}, {"short_kn_m2", opt(qaShort)}, {"long_text", longText}, {"short_text", shortText}};
    const std::string needLong = "地盤の長期許容応力度（構造・材料の入力 › 基礎・地盤。AI は set_foundation_ground）" + (from.groundKnown && !longText.empty() ? "：" + longText : std::string());
    const std::string needShort = !tooMuch.empty() ? tooMuch : "地盤の短期許容応力度と出典（" + kWhere + "。長期の 2 倍とは限らないので計算しません）";
    row("前提", "地盤の許容応力度", "長期 " + (qaLong ? num(*qaLong) + " kN/m²（" + longText + "）" : std::string("未入力")) + "、短期 " +
        (qaShort ? num(*qaShort) + " kN/m²（" + shortText + "）" : std::string("未入力")), "令第93条・平13国交告第1113号 第2", qaLong && qaShort ? "参考値" : "未入力");
    row("前提", "鉄筋コンクリートの単位の重さ γ", gamma ? num(*gamma) + " kN/m³（" + gammaFrom + "）" : std::string("未入力"), "人の入力", gamma ? "入力済み" : "未入力");

    try {
      readRegions();
      if (blocked.empty() && !regions.empty()) {
        if (stripToo && matToo) blocked = "べた基礎と布基礎が両方あります。布基礎が受ける分を分けられないので、区画の荷重を出しません";
        else if (piled) blocked = "基礎ぐいのある基礎です。荷重はくいが受けるので、底盤の接地圧では比べません";
      }
      if (blocked.empty() && !regions.empty()) readConcrete();
      if (blocked.empty() && !regions.empty()) {
        readBuilding();
        if (strip) {
          soilKn = val(member(json::parse(d.settings().groundStress, nullptr, false), "loads"), "soil_kn");
          if (!soilKn) soilLack = "布基礎の底盤の上の土の重さと出典（底盤の上に土が無ければ 0。「地盤と材料の許容応力度」の重さ。AI は set_ground_stress の loads.soil_kn）";
          else if (*soilKn > 0) weights.push_back({"土", "底盤の上の土", "「地盤と材料の許容応力度」の重さの入力", 0, *soilKn, *soilKn, middle(), std::vector<double>(regions.size(), 0.0)});
        }
      }
    } catch (const Standard_Failure&) {
      blocked = "基礎の形が読めません";
    }
    std::vector<std::string> lacking;  // everything named, for the reader
    if (regions.empty() || !blocked.empty()) {
      if (blocked.empty()) blocked = "べた基礎か布基礎の計画がモデルにありません（ツール › 基礎。AI は generate_foundation）";
      row("接地圧", "区画", blocked, "", plans.empty() ? "対象外" : "未評価");
      out["status"] = plans.empty() ? "none" : "not_evaluated";
      out["missing"] = json::array({blocked});
    } else {
      std::vector<std::string> states;
      long_(out, qaLong, needLong, lacking, states);
      tilted(out, qaLong, lacking, states);
      snowShort(out, qaShort, needShort, lacking, states);
      short_(out, qaShort, needShort, lacking, states);
      const auto has = [&](const char* s) { return std::find(states.begin(), states.end(), s) != states.end(); };
      out["status"] = has("over") ? "over" : has("not_evaluated") ? "not_evaluated" : "within";
      out["missing"] = lacking;
      for (const auto& m : lacking) row("足りない物", m, "", "", "未入力");
      // First what it comes to, for a reader who opens the table.
      const auto worstOf = [](const json& list, const std::function<std::string(const json&)>& name) {
        const json* worst = nullptr;
        for (const json& one : list)
          if (one.value("ratio", json()).is_number() && (!worst || one.at("ratio") > worst->at("ratio"))) worst = &one;
        return worst ? num(worst->at("ratio").get<double>()) + "（" + name(*worst) + "）" : std::string("未評価");
      };
      std::string text = "いちばん大きい検定比：長期 " + worstOf(out["regions"], [](const json& r) { return "区画 " + std::to_string(r.at("number").get<int>()); }) + "、短期 " +
                         worstOf(out["overturning"], [](const json& r) { return str(r, "direction") + " 方向・" + (str(r, "cause") == "wind" ? "風" : "地震"); }) + "、積雪時の短期 " +
                         worstOf(out["snow"]["regions"], [](const json& r) { return "区画 " + std::to_string(r.at("number").get<int>()); });
      for (const json& r : out["overturning"])
        if (r.value("turns", false)) text += "。" + str(r, "direction") + " 方向・" + (str(r, "cause") == "wind" ? "風" : "地震") + "は重さだけでは転倒を止められません";
      if (!lacking.empty()) text += "。足りない物 " + std::to_string(lacking.size()) + " 件（下の「足りない物」）";
      rows.insert(rows.begin(), json{{"part", "まとめ"}, {"item", "接地圧と転倒"}, {"value", text}, {"basis", ""},
                                 {"state", has("over") ? "参考値を超える" : has("not_evaluated") ? "未評価" : "参考値内"}});
    }
    for (const auto& n : from.notes) note(n);
    note("耐圧盤（底盤）の曲げ・せん断と、立上り・地中梁の検定は、ここには入っていません");
    out["notes"] = notes;
    out["rows"] = rows;
    out["reading"] =
        "区画は、立上りの芯で囲まれた部分です。建物の重さは部位の真下の区画に入れ、立上りの上の壁は両側の区画に半分ずつ、軒の出など外へ出た分はいちばん近い区画に入れます"
        "（梁や柱を伝わる力の流れは追っていません）。基礎の外周の立上りの外側半分は、外周に面する長さで区画に割り振ります。底の面積は外周の立上りの芯の内側で数えます（実際の底より少し小さく、接地圧は大きめ）。"
        "転倒は底盤全体を 1 枚の固い板と見て、長方形でない時は、力の向きの幅が同じで面積の等しい長方形と、実の形の 2 通りで見て、端の圧の大きい方を使います。"
        "短期の接地圧の積載荷重は、令第85条の表の（ろ）（基礎の構造計算）と（は）（地震力の計算）の両方で計算し（風の時は、積載荷重を 0 と見た時も）、圧の大きい方を使います。転倒は、浮き上がりやすい軽い方でも見ます。"
        "階の高さは床から上の床まで、最上階は床から屋根を受ける桁の天端まで。各階の層せん断力はその階の上端に働くと見ます";
    if (strip)
      out["reading"] =
          "布基礎も、立上りの芯で囲まれた区画ごとに見ます。建物の重さと立上りの重さを区画に集め（部位の真下の区画へ。立上りの上の壁は両側に半分ずつ。軒の出など外へ出た分はいちばん近い区画へ）、"
          "その区画の側にある底盤の面積（立上りの芯から内側。外周は外側の分も）で割ります。柱や梁を伝わる力の流れは追っていないので、柱 1 本の下に集まる力は見ていません。"
          "地盤の値からは、底盤の自重とその上の土（全体の重さを底盤の面積で均した値）を引いて比べます。"
          "転倒は、底盤が立上りで 1 つにつながった固い底と見て、底盤の実の形（中の抜けた所は受けない）で端の圧を出します。"
          "階の高さは床から上の床まで、最上階は床から屋根を受ける桁の天端まで。各階の層せん断力はその階の上端に働くと見ます";
    out["not_included"] =
        "小屋組の横架材・断熱材・バルコニー・庇・設備・造作・家具などは、「建物の重さと地震力」の値か、ここの「ほかの重さ」に入れた分だけ数えます。壁の重さは、長期では窓・戸の分も数えたまま（多め）、転倒では、数えたままと、窓・戸の分を引いた時の両方で見ます（窓・戸の重さは「ほかの重さ」に入れた分だけ数えます）。"
        "積載荷重の、支える床の数による低減（令第85条第2項）は使っていません。暴風時の転倒では、屋根の吹上げ（平12建告1454号の屋根面の風力係数）を重さから引いた時も見て、階の層せん断力に入らない 1 階の下半分の風も足します。片側だけに積もる・落ちた雪が溜まる偏った積雪、液状化・沈下は見ていません";
    out["basis"] = {
        "建築基準法施行令 第82条（力の組合せの表と備考）・第85条第1項の表・第93条：https://laws.e-gov.go.jp/law/325CO0000000338（325CO0000000338_20261124_508CO0000000355、確認日 2026-12-24）",
        loadTableBasis(),
        "平成12年建設省告示第1347号 第1（形式と寸法）・第2（構造計算は令第82条第一号〜第三号）：" + std::string(kFoundationNoticeSource),
        std::string("接地圧・偏心・転倒の式：力の釣り合い（底面の圧が直線に変わり、引張りは受けないと見る）。長期の接地圧と、底盤と土の重さを引いた地耐力の比べ方は、公の計算例 9.2 と同じ形：") + kSchoolCalc1};
    out["notice"] = "参考値です。構造計算書ではなく、適合を確かめたものではありません";
    return out;
  }

  void long_(json& out, const std::optional<double>& qa, const std::string& needQa, std::vector<std::string>& lacking, std::vector<std::string>& states) {
    for (const auto& m : missing) once(lacking, m);
    if (!gamma) once(lacking, "鉄筋コンクリートの単位の重さと出典（" + kWhere + "）");
    if (!qa) once(lacking, needQa);
    if (!soilLack.empty()) once(lacking, soilLack);
    out["floor_balance"] = {{"law_m2", floorLawM2}, {"on_regions_m2", floorArrivedM2}, {"balanced", floorLawM2 - floorArrivedM2 <= 0.05}};
    for (const auto& w : weights)
      out["weights"].push_back({{"part", w.part}, {"name", w.name}, {"long_kn", w.longKn}, {"seismic_kn", w.seismicKn}, {"dead_kn", w.deadKn}, {"snow_more_kn", w.snowMore}, {"x_mm", w.at.x}, {"y_mm", w.at.y},
                                {"basis", w.basis}});
    double worst = -1;
    for (std::size_t i = 0; i < regions.size(); ++i) {
      const Region& r = regions[i];
      const double d_ = plans[r.plan].slabMm / 1000;
      json parts = json::array(), lines = json::array();
      double building = 0;
      for (const auto& w : weights) {
        const double kn = w.longKn * w.share[i];
        if (kn < 5e-4) continue;
        building += kn;
        parts.push_back({{"part", w.part}, {"name", w.name}, {"share", w.share[i]}, {"kn", kn}, {"basis", w.basis}});
      }
      json outline = json::array();  // lane structfig1: for the 基礎反力図
      for (const auto& loop : r.loops) {
        json points = json::array();
        for (const auto& p : loop) points.push_back({p.x, p.y});
        outline.push_back(std::move(points));
      }
      json one = {{"number", i + 1}, {"outline", outline}, {"name", r.name}, {"plan", plans[r.plan].name}, {"area_m2", r.areaM2}, {"base_m2", r.baseM2}, {"lx_m", r.lx}, {"ly_m", r.ly}, {"slab_mm", plans[r.plan].slabMm},
                  {"stem_m3", r.stemM3}, {"below_m3", r.belowM3}, {"building_kn", missing.empty() ? json(building) : json(nullptr)}, {"stem_kn", nullptr}, {"slab_kn", nullptr},
                  {"below_kn", nullptr}, {"pressure_kn_m2", nullptr}, {"effective_kn_m2", nullptr}, {"ratio", nullptr}, {"status", "not_evaluated"}, {"parts", parts}};
      const std::string item = "区画 " + std::to_string(i + 1) + "　" + r.name;
      std::string value, state = "未評価";
      std::optional<double> sigma, effective;
      if (gamma) {
        const double stem = *gamma * r.stemM3, slab = *gamma * d_ * r.baseM2, below = *gamma * r.belowM3;
        one["stem_kn"] = stem, one["slab_kn"] = slab, one["below_kn"] = below;
        if (missing.empty()) {
          sigma = (building + stem) / r.baseM2;
          one["pressure_kn_m2"] = *sigma;
          lines.push_back("σ ＝（建物 " + num(building) + " ＋ 底盤より上の立上り " + num(stem) + "）÷ " + (strip ? "底盤 " : "") + num(r.baseM2) + " ＝ " + num(*sigma) + " kN/m²");
        }
        if (qa && strip) {
          if (soilKn) {
            const double soil = *soilKn / extent().area;
            effective = *qa - *gamma * d_ - soil;
            one["effective_kn_m2"] = *effective, one["soil_kn_m2"] = soil;
            lines.push_back("f' ＝ 地盤 " + num(*qa) + " − 底盤 " + num(*gamma) + " × " + num(d_, 3) + " − 底盤の上の土 " + num(soil) + " ＝ " + num(*effective) + " kN/m²");
          }
        } else if (qa) {
          effective = *qa - *gamma * d_ - below / r.areaM2;
          one["effective_kn_m2"] = *effective;
          lines.push_back("f' ＝ 地盤 " + num(*qa) + " − 底盤 " + num(*gamma) + " × " + num(d_, 3) + " − 底盤の下の梁 " + num(below) + " ÷ " + num(r.areaM2) + " ＝ " + num(*effective) + " kN/m²");
        }
      }
      if (sigma && effective) {
        const bool within = *effective > 0 && *sigma <= *effective + 1e-9;
        one["status"] = within ? "within" : "over";
        state = within ? "参考値内" : "参考値を超える";
        if (*effective > 0) {
          one["ratio"] = *sigma / *effective;
          lines.push_back("検定比 ＝ " + num(*sigma) + " ÷ " + num(*effective) + " ＝ " + num(*sigma / *effective));
          if (*sigma / *effective > worst) worst = *sigma / *effective, out["worst_region"] = i + 1;
        } else {
          lines.push_back("地盤の値が、底盤と梁の重さだけで尽きています");
        }
      }
      for (const auto& l : lines) value += (value.empty() ? "" : "。") + l.get<std::string>();
      if (value.empty()) value = "面積 " + num(r.areaM2) + "㎡（" + num(r.lx, 3) + " × " + num(r.ly, 3) + " m）。足りない物があるので計算しません";
      one["lines"] = lines;
      states.push_back(one.at("status").get<std::string>());
      row("長期の接地圧", item, value, "令第82条（G＋P）・第93条", state);
      out["regions"].push_back(one);
    }
  }

  // Lane structaudit2: how much more than the mean by the offset alone, across one way.
  double tiltOf(char axis, double kn, double off, double x0, double x1, double y0, double y1, double area, const PlanPoint& mid, bool& turns) const {
    const double width = (axis == 'X' ? x1 - x0 : y1 - y0) / 1000;
    const Overturning flat = overturning(0, kn, off, width, area);
    double alpha = flat.alpha;
    turns = turns || flat.turns;
    if (strip ? off != 0 : !flat.turns && area < 0.995 * (x1 - x0) * (y1 - y0) / 1e6) {
      const Overturning real = overturningOnShape(0, kn, off, stripsOf(axis, x0, x1, y0, y1, mid), (axis == 'X' ? x0 - mid.x : y0 - mid.y) / 1000, (axis == 'X' ? x1 - mid.x : y1 - mid.y) / 1000);
      if (strip) turns = real.turns, alpha = real.alpha;
      else turns = turns || real.turns, alpha = std::max(alpha, real.alpha);
    }
    return alpha;
  }
  // The whole base as one stiff plate under the long-term weights. Their centre off the base's (a 下屋, an L) presses one corner harder than
  // any 区画's mean tells, most of all where no inner 立上り parts the base.
  void tilted(json& out, const std::optional<double>& qa, std::vector<std::string>& lacking, std::vector<std::string>& states, bool snow = false) {
    if (!gamma || !missing.empty() || !soilLack.empty()) return;  // named already
    const Extent whole_ = extent();
    const double x0 = whole_.x0, y0 = whole_.y0, x1 = whole_.x1, y1 = whole_.y1, area = whole_.area;
    const PlanPoint mid = middle();
    double kn = *gamma * concreteM3, x = kn * (concreteAt.x - mid.x) / 1000, y = kn * (concreteAt.y - mid.y) / 1000;
    for (const auto& w : weights) {
      const double own = w.longKn + (snow ? w.snowMore : 0);
      kn += own, x += own * (w.at.x - mid.x) / 1000, y += own * (w.at.y - mid.y) / 1000;
    }
    if (strip) kn += soilKn.value_or(0);  // at the base's own middle
    if (kn <= 0 || area <= 0) return;
    x /= kn, y /= kn;
    bool turns = false;
    const double ax = tiltOf('X', kn, x, x0, x1, y0, y1, area, mid, turns), ay = tiltOf('Y', kn, y, x0, x1, y0, y1, area, mid, turns), sigma = ax * ay * kn / area;
    json one = {{"total_kn", kn}, {"offset_x_m", x}, {"offset_y_m", y}, {"alpha_x", ax}, {"alpha_y", ay}, {"pressure_kn_m2", turns ? json() : json(sigma)}, {"allowable_kn_m2", opt(qa)},
                {"ratio", qa && !turns ? json(sigma / *qa) : json()}, {"status", "not_evaluated"}};
    const std::string load = snow ? "積雪時の短期" : "長期";
    std::string value = load + "の重さ " + num(kn) + " kN（基礎とも）、底の図心からのずれ X " + num(x, 3) + "・Y " + num(y, 3) + " m。", state = "未評価";
    if (turns) one["status"] = "over", state = "参考値を超える", value += "重さの合力が底の外に出ています";
    else {
      value += "端の圧 ＝ " + num(ax, 3) + " × " + num(ay, 3) + " × " + num(kn) + " ÷ " + num(area) + " ＝ " + num(sigma) + " kN/m²";
      if (qa) {
        const bool within = sigma <= *qa + 1e-9;
        one["status"] = within ? "within" : "over", state = within ? "参考値内" : "参考値を超える";
        value += "。検定比 ＝ " + num(sigma) + " ÷ " + num(*qa) + " ＝ " + num(sigma / *qa);
      }
    }
    if (snow) out["snow"]["whole"] = one;
    else out["whole_long"] = one;
    // Said among what is missing too: a reader of the 区画 and the overturning alone must not call the chapter within.
    if (one.at("status") == "over")
      once(lacking, load + "の底盤全体の偏り（" + (turns ? std::string("重さの合力が底の外に出ています") : "端の圧 " + num(sigma) + " kN/m² が地盤の" + (snow ? "短期 " : "長期 ") + num(*qa) + " kN/m² を超えます") + "。区画ごとの平均だけでは以内と言えません）");
    states.push_back(one.at("status").get<std::string>());
    row(load + "の接地圧", "底盤全体の偏り", value, std::string("令第82条（") + (snow ? "G＋P＋S" : "G＋P") + "）・第93条。底盤を 1 枚の固い板と見る（基礎の重さも入れて、地盤の値とそのまま比べる）", state);
  }

  // Lane structfig1: 令第82条の表, 短期 積雪時 G + P + S, against the ground's short-term value: every 区画, and the whole base as tilted() has it.
  void snowShort(json& out, const std::optional<double>& qa, const std::string& needQa, std::vector<std::string>& lacking, std::vector<std::string>& states) {
    out["snow"] = {{"status", "not_evaluated"}, {"snow_kn", nullptr}, {"ratio", nullptr}, {"regions", json::array()}, {"whole", nullptr}};
    if (!snowLack.empty()) once(lacking, snowLack);
    if (!qa) once(lacking, needQa);
    if (!snowLack.empty() || !missing.empty() || !gamma || !soilLack.empty() || !qa) {  // named, here or by the long term
      states.push_back("not_evaluated");
      row("積雪時の短期の接地圧", "区画", snowLack.empty() ? "足りない物があるので計算しません" : snowLack, "令第82条（G＋P＋S）・第93条", "未評価");
      return;
    }
    std::vector<std::string> own;
    double all = 0, worst = -1;
    for (const auto& w : weights)
      if (w.part == "積雪") all += w.longKn + w.snowMore;
    for (std::size_t i = 0; i < regions.size(); ++i) {
      const Region& r = regions[i];
      const double d_ = plans[r.plan].slabMm / 1000, stem = *gamma * r.stemM3;
      double building = 0, snow = 0;
      for (const auto& w : weights) (w.part == "積雪" ? snow : building) += (w.longKn + w.snowMore) * w.share[i];
      const double sigma = (building + snow + stem) / r.baseM2, under = strip ? soilKn.value_or(0) / extent().area : *gamma * r.belowM3 / r.areaM2, effective = *qa - *gamma * d_ - under;
      const bool within = effective > 0 && sigma <= effective + 1e-9;
      json lines = json::array({"σ ＝（建物 " + num(building) + " ＋ 積雪 S " + num(snow) + " ＋ 底盤より上の立上り " + num(stem) + "）÷ " + num(r.baseM2) + " ＝ " + num(sigma) + " kN/m²",
                                "f' ＝ 地盤の短期 " + num(*qa) + " − 底盤 " + num(*gamma) + " × " + num(d_, 3) + (strip ? " − 底盤の上の土 " : " − 底盤の下の梁 ") + num(under) + " ＝ " + num(effective) + " kN/m²"});
      if (effective > 0) lines.push_back("検定比 ＝ " + num(sigma) + " ÷ " + num(effective) + " ＝ " + num(sigma / effective)), worst = std::max(worst, sigma / effective);
      else lines.push_back("地盤の値が、底盤と梁の重さだけで尽きています");
      std::string value;
      for (const auto& l : lines) value += (value.empty() ? "" : "。") + l.get<std::string>();
      own.push_back(within ? "within" : "over");
      out["snow"]["regions"].push_back({{"number", i + 1}, {"name", r.name}, {"plan", plans[r.plan].name}, {"snow_kn", snow}, {"pressure_kn_m2", sigma}, {"effective_kn_m2", effective},
                                        {"ratio", effective > 0 ? json(sigma / effective) : json()}, {"status", own.back()}, {"lines", lines}});
      row("積雪時の短期の接地圧", "区画 " + std::to_string(i + 1) + "　" + r.name, value, "令第82条（G＋P＋S）・第93条", within ? "参考値内" : "参考値を超える");
    }
    tilted(out, qa, lacking, own, true);
    const auto has = [&](const char* s) { return std::find(own.begin(), own.end(), s) != own.end(); };
    out["snow"]["snow_kn"] = all, out["snow"]["ratio"] = worst >= 0 ? json(worst) : json();
    out["snow"]["status"] = has("over") ? "over" : has("not_evaluated") ? "not_evaluated" : "within";
    states.push_back(str(out["snow"], "status"));
  }

  void short_(json& out, const std::optional<double>& qa, const std::string& needQa, std::vector<std::string>& lacking, std::vector<std::string>& states) {
    const Extent whole_ = extent();
    const double x0 = whole_.x0, y0 = whole_.y0, x1 = whole_.x1, y1 = whole_.y1, area = whole_.area;
    const PlanPoint mid = middle();
    json whole = {{"area_m2", area}, {"width_x_m", (x1 - x0) / 1000}, {"width_y_m", (y1 - y0) / 1000}, {"concrete_m3", concreteM3}};
    std::vector<std::string> lacks = missing;
    if (!gamma) lacks.push_back("鉄筋コンクリートの単位の重さ");
    if (!soilLack.empty()) lacks.push_back(soilLack);

    // The storeys' heights and the 1st one's arm, from the foundation's bottom.
    struct Arm {
      std::string name;
      std::optional<double> h;
      std::string text;
    };
    std::vector<Arm> arms;
    std::vector<std::string> armLacks;
    double depth = 0, lowerHalf = 0;  // lane structfig1: m, the bottom under the ground; the middle of the 1st storey over it
    const json given = member(in, "storeys");
    for (const auto& [name, v] : given.items())
      if (std::none_of(storeys.begin(), storeys.end(), [&](const SeismicStorey& s) { return s.name == name; }))
        note("階「" + name + "」の入力は、今のモデルにその階が無いので使っていません");
    for (std::size_t s = 0; s < storeys.size(); ++s) {
      Arm a{storeys[s].name, val(member(given, storeys[s].name.c_str()), "height_m"), {}};
      a.text = a.h ? num(*a.h, 3) + "（入力の値）" : "";
      if (!a.h) {
        const double top = s + 1 < storeys.size() ? storeys[s + 1].elevation : topBearing[s];
        if (top > storeys[s].elevation) a.h = (top - storeys[s].elevation) / 1000, a.text = num(*a.h, 3);
        else armLacks.push_back(a.name + "の高さ（桁の天端が読めません。" + kWhere + "）");
      }
      if (s == 0 && a.h) {
        if (!gl) armLacks.push_back("GL（地盤面のレベル）"), a.h.reset();
        else if (bottomZ < 1e299) {
          const double h0 = (storeys[0].elevation - *gl) / 1000, df = (*gl - bottomZ) / 1000;
          whole["floor_over_ground_m"] = h0, whole["depth_m"] = df;
          a.text = "（" + a.text + " ＋ 床の高さ " + num(h0, 3) + " ＋ 根入れ " + num(df, 3) + "）";
          depth = df, lowerHalf = h0 + *a.h / 2;
          *a.h += h0 + df;
        }
      }
      arms.push_back(a);
      out["storeys"].push_back({{"name", a.name}, {"elevation_mm", storeys[s].elevation}, {"arm_m", opt(a.h)}, {"arm_text", a.text}});
    }

    // ΣW and its centre: the weights as the earthquake takes them; without the live load for the wind; with the live load of 令第85条 (ろ), the row the
    // words of the table give a foundation (the owner's choice, docs/lanes/structurecalc.md §5: both are worked and the greater pressure is used).
    struct Total {
      double kn = 0, x = 0, y = 0;
    } seismic, dead, full;
    if (lacks.empty()) {
      const auto put = [&](Total& t, double kn, const PlanPoint& at) { t.kn += kn, t.x += kn * (at.x - mid.x) / 1000, t.y += kn * (at.y - mid.y) / 1000; };
      const double own = *gamma * concreteM3;
      for (Total* t : {&seismic, &dead, &full}) put(*t, own, concreteAt);
      for (const auto& w : weights) put(seismic, w.seismicKn, w.at), put(dead, w.deadKn, w.at), put(full, w.seismicKn + w.moreKn, w.at);
      for (Total* t : {&seismic, &dead, &full}) t->x /= t->kn, t->y /= t->kn;
      whole["building_kn"] = seismic.kn - own - soilKn.value_or(0), whole["soil_kn"] = soilKn.value_or(0), whole["concrete_kn"] = own, whole["total_kn"] = seismic.kn, whole["total_without_live_kn"] = dead.kn;
      whole["offset_x_m"] = seismic.x, whole["offset_y_m"] = seismic.y;
      whole["openings_kn"] = gapKn, whole["openings_m2"] = gapM2;
      whole["total_full_live_kn"] = full.kn, whole["building_full_live_kn"] = full.kn - own - soilKn.value_or(0);
      whole["offset_full_live_x_m"] = full.x, whole["offset_full_live_y_m"] = full.y;
      row("短期の接地圧と転倒", "全体の重さ ΣW", (strip ? "建物と底盤の上の土 " : "建物 ") + num(seismic.kn - own) + " ＋ 基礎 " + num(own) + "（" + num(concreteM3) + " m³）＝ " + num(seismic.kn) + " kN。底の図心からのずれ X " +
          num(seismic.x, 3) + "・Y " + num(seismic.y, 3) + " m。積載荷重を（ろ）と見た時は " + num(full.kn) + " kN、ずれ X " + num(full.x, 3) + "・Y " + num(full.y, 3) + " m", "令第84条・第85条（ろ）（は）", "参考値");
    }
    out["whole"] = whole;

    bool skew = false;
    double longest = 0;
    for (const auto& r : regions)
      for (const auto& l : r.loops)
        for (std::size_t k = 0; k < l.size(); ++k) {
          const double dx = l[(k + 1) % l.size()].x - l[k].x, dy = l[(k + 1) % l.size()].y - l[k].y, len = std::hypot(dx, dy);
          if (len > longest + 1e-6) longest = len, skew = std::min(std::abs(dx), std::abs(dy)) > 0.02 * len;
        }

    std::vector<std::string> named;
    for (const char axis : {'X', 'Y'})
      for (const bool wind : {false, true}) {
        const std::string cause = wind ? "風" : "地震", item = std::string(1, axis) + " 方向・" + cause;
        json one = {{"direction", std::string(1, axis)}, {"cause", wind ? "wind" : "earthquake"}, {"status", "not_evaluated"}, {"moment_knm", nullptr}, {"lines", json::array()}};
        std::vector<std::string> here = lacks;
        here.insert(here.end(), armLacks.begin(), armLacks.end());
        if (skew) here.push_back("通りが X・Y に平行な基礎（斜めに置いた家は扱っていません）");
        double moment = 0;
        std::string sum;
        json forces = json::array();  // lane struct1: bottom to top, what each storey was given
        for (std::size_t s = storeys.size(); s-- > 0;) {
          const json own = member(given, storeys[s].name.c_str());
          std::optional<double> q = val(own, wind ? (axis == 'X' ? "q_wind_x_kn" : "q_wind_y_kn") : "q_earthquake_kn");
          for (const auto& a : from.storeys)
            if (!q && (a.name == storeys[s].name || (a.elevation && std::abs(*a.elevation - storeys[s].elevation) < 5))) q = wind ? (axis == 'X' ? a.windXKn : a.windYKn) : a.earthquakeKn;
          forces.insert(forces.begin(), json{{"name", storeys[s].name}, {"q_kn", opt(q)}});
          if (q && *q <= 0) {  // lane structaudit2: a storey the earthquake or the wind does not push
            here.push_back(storeys[s].name + "の" + cause + "の層せん断力" + (wind ? std::string(" ") + axis : std::string()) + "（0 です。力の無い階はありません）");
            continue;
          }
          if (!q) {
            here.push_back(storeys[s].name + "の" + cause + "の層せん断力" + (wind ? std::string(" ") + axis : std::string()));
            continue;
          }
          if (!arms[s].h) continue;
          moment += *q * *arms[s].h;
          sum += (sum.empty() ? "" : " ＋ ") + num(*q) + " × " + arms[s].text;
        }
        // Lane structfig1 (docs/406 その 41): the wind on the 1st storey's lower half too, which the storeys' Q leave to the foundation; and the roof's lift.
        std::optional<std::array<PressureAnswers::Lift, 4>> lift = from.lift;
        if (wind) {
          const std::size_t along = axis == 'X' ? 0 : 1;
          const auto own = val(member(in, along ? "wind_low_y" : "wind_low_x"), "kn");
          const std::optional<double> kn = own ? own : from.low ? std::optional<double>((*from.low)[along].kn) : std::nullopt;
          if (!kn) here.push_back("1 階の下半分に当たる風の力 " + std::string(1, axis) + "（風圧力の計算）");
          else if (*kn > 0 && gl && bottomZ < 1e299) {
            const double up = (own ? lowerHalf / 2 : (*from.low)[along].zM) + depth;  // the person's: at the middle of its height
            moment += *kn * up;
            sum += (sum.empty() ? "" : " ＋ ") + std::string("1 階の下半分 ") + num(*kn) + " × " + num(up, 3);
          }
          one["low_kn"] = opt(kn);
          if (const auto up = val(member(in, "wind_lift"), "kn")) lift.emplace(), lift->fill({*up, mid.x, mid.y});
          if (!lift) here.push_back("屋根の風の吹上げ（" + (from.liftWhy.empty() ? std::string("風圧力の計算") : from.liftWhy) + "）");
        }
        one["forces"] = forces;
        for (const auto& m : here) once(named, m);
        std::string value, state = "未評価";
        if (here.empty()) {
          const double width = (axis == 'X' ? x1 - x0 : y1 - y0) / 1000;
          const double lowM = (axis == 'X' ? x0 - mid.x : y0 - mid.y) / 1000, highM = (axis == 'X' ? x1 - mid.x : y1 - mid.y) / 1000;
          const double edge = strip ? std::min(highM, -lowM) : width / 2;
          // One way to see the live load. An L, a U: the equal rectangle tells the end's pressure too low; the worse of the two is taken.
          struct Case {
            Total t;
            std::string with;
            Overturning o;
            double offset = 0, across = 1;
            bool byShape = false, shapeTurns = false;
            double corner() const { return across * o.maxKnM2; }
          };
          const auto caseOf = [&](const Total& t, const std::string& with) {
            Case c{t, with, {}};
            const double along = axis == 'X' ? t.x : t.y;
            c.offset = std::abs(along);
            const auto shape = [&] { return overturningOnShape(moment, t.kn, along, stripsOf(axis, x0, x1, y0, y1, mid), lowM, highM); };
            if (strip) c.o = shape(), c.o.eM = moment / t.kn + c.offset, c.byShape = true;  // lane structcalc1: a frame of 底盤 is no rectangle
            else {
              c.o = overturning(moment, t.kn, c.offset, width, area);
              if (!c.o.turns && area < 0.995 * (x1 - x0) * (y1 - y0) / 1e6) {
                const Overturning real = shape();
                if (real.turns) c.o.turns = c.shapeTurns = true;
                else if (real.maxKnM2 > c.o.maxKnM2) c.o.maxKnM2 = real.maxKnM2, c.o.alpha = real.alpha, c.o.contactM = real.contactM, c.byShape = true;
              }
            }
            // Lane structaudit2: the offset the other way presses the corner harder still.
            bool out_ = false;
            if (!c.o.turns) c.across = tiltOf(axis == 'X' ? 'Y' : 'X', t.kn, axis == 'X' ? t.y : t.x, x0, x1, y0, y1, area, mid, out_);
            return c;
          };
          // Every way to see the weights: the live load by (は), none (the wind: 令第82条の表の備考), by (ろ); each as it is, and without what the walls
          // weigh over their windows and doors (docs/406 その 41: it may not hold the building down); and with the wind's lift on the roof (令第82条 G＋P＋W,
          // 平12建告1454号 表二・表三). The worst is taken.
          std::vector<Case> cases;
          const auto less = [&](const Total& of, double kn, double x, double y) {  // `kn` off at (x, y), m from the middle
            Total t{of.kn - kn, 0, 0};
            if (t.kn > 0) t.x = (of.kn * of.x - kn * x) / t.kn, t.y = (of.kn * of.y - kn * y) / t.kn;
            return t;
          };
          struct Seen {
            const Total* of;
            std::string live;
          };
          std::vector<Seen> seen = {{&seismic, ""}};
          if (wind) seen.push_back({&dead, "積載荷重を 0 と見て"});
          if (std::abs(full.kn - seismic.kn) > 1e-9) seen.push_back({&full, "積載荷重を（ろ）と見て"});
          for (const Seen& s : seen)
            for (const bool open : {false, true}) {
              if (open && gapKn <= 1e-9) continue;
              const Total base = open ? less(*s.of, gapKn, (gapAt.x - mid.x) / 1000, (gapAt.y - mid.y) / 1000) : *s.of;
              const std::string how = s.live + (open ? (s.live.empty() ? "" : "、") + std::string("壁の窓・戸の分 ") + num(gapKn) + " kN を引いて" : std::string());
              if (base.kn <= 0) continue;
              cases.push_back(caseOf(base, how.empty() ? std::string() : "（" + how + "）"));
              if (s.of == &dead && !one.contains("eccentricity_without_live_m")) one["eccentricity_without_live_m"] = cases.back().o.eM;
              if (!wind) continue;
              for (const std::size_t way : {std::size_t(axis == 'X' ? 0 : 2), std::size_t(axis == 'X' ? 1 : 3)}) {
                const PressureAnswers::Lift& up = (*lift)[way];
                if (s.of == &seismic && !open) one["lift_kn"].push_back(up.kn);
                if (up.kn <= 0) continue;
                const Total t = less(base, up.kn, (up.xMm - mid.x) / 1000, (up.yMm - mid.y) / 1000);
                if (t.kn <= 0) cases.push_back(caseOf({1e-9, 0, 0}, "（屋根の吹上げ " + num(up.kn) + " kN が重さより大きい）"));  // lifted off as a whole: it turns, whatever the moment
                else cases.push_back(caseOf(t, "（" + how + (how.empty() ? "" : "、") + "屋根の吹上げ " + num(up.kn) + " kN を引いて）"));
              }
            }
          const Case* worst = &cases.front();
          const Case* cornered = nullptr;
          double rise = 0;
          for (const Case& c : cases) {
            if (c.o.turns != worst->o.turns ? c.o.turns : c.o.turns ? c.o.eM > worst->o.eM : c.o.maxKnM2 > worst->o.maxKnM2) worst = &c;
            if (c.o.turns) continue;
            if (!cornered || c.corner() > cornered->corner()) cornered = &c;
            rise = std::max(rise, c.corner() - c.o.meanKnM2);  // the lighter weight may tilt more, though it presses less
          }
          const Overturning& o = worst->o;
          const double kn = worst->t.kn;
          {
            const Case& far = *std::max_element(cases.begin(), cases.end(), [](const Case& a, const Case& b) { return a.o.eM < b.o.eM; });
            one["eccentricity_most_m"] = far.o.eM;
            if (far.o.eM > o.eM + 1e-12) note(item + "：いちばん大きい偏心距離は " + num(far.o.eM, 3) + " m です" + far.with + (far.o.eM < edge ? "（底の端まで " + num(edge, 3) + " m）" : ""));
          }
          const std::string& with = worst->with;
          json& lines = one["lines"];
          lines.push_back("ΣM ＝ " + sum + " ＝ " + num(moment) + " kN·m");
          lines.push_back("e ＝ " + num(moment) + " ÷ " + num(kn) + with + " ＋ ずれ " + num(worst->offset, 3) + " ＝ " + num(o.eM, 3) + (strip ? " m（底の端まで " + num(edge, 3) + " m）" : " m（核 L/6 ＝ " + num(o.coreM, 3) + "、L/2 ＝ " + num(width / 2, 3) + " m）"));
          one["moment_knm"] = moment, one["weight_kn"] = kn, one["offset_m"] = worst->offset, one["width_m"] = width, one["eccentricity_m"] = o.eM, one["core_m"] = strip ? json() : json(o.coreM);
          one["mean_kn_m2"] = o.meanKnM2, one["turns"] = o.turns, one["turn_ratio"] = o.eM / edge;
          if (o.turns) {
            lines.push_back(strip                ? "力の合力が底の端より外に出て、重さだけでは転倒を止められません"
                            : worst->shapeTurns ? "底が長方形でないので実の形でも見ました：力の合力が底の端より外に出て、重さだけでは転倒を止められません"
                                                : "e が幅の半分以上なので、重さだけでは転倒を止められません");
            one["status"] = "over", state = "参考値を超える";
          } else {
            if (strip) lines.push_back("底盤の実の形を細い帯に分けて釣り合いを取りました");
            else if (worst->byShape) lines.push_back("底が長方形でないので、実の形を細い帯に分けて釣り合いを取り、面積の等しい長方形より大きい方の端の圧を使います（直角の向きの傾きは、角の圧の行で見ます）");
            double pressure = o.maxKnM2;
            one["alpha"] = o.alpha, one["contact_m"] = o.contactM;
            const bool lifts = o.eM > o.coreM + 1e-12;  // (a rectangle's core: a 布基礎 goes by its shape)
            if (worst->byShape) lines.push_back("α ＝ 端の圧 ÷ 平均 ＝ " + num(o.alpha, 3) + "（幅 " + num(o.contactM) + " m で受ける）");
            else lines.push_back(std::string("α ＝ ") + (lifts ? "2 ÷（3 ×（1/2 − e/L））" : "1 ＋ 6e/L") + " ＝ " + num(o.alpha, 3) + (lifts ? "（端が浮き、幅 " + num(o.contactM) + " m で受ける）" : ""));
            lines.push_back("σ ＝ α × " + num(kn) + " ÷ " + num(area) + " ＝ " + num(pressure) + " kN/m²");
            const double corner = cornered->corner();
            one["corner_kn_m2"] = corner, one["rise_kn_m2"] = rise;
            if (cornered->across > 1.005) lines.push_back("直角の向きの重さのずれを足した角の圧" + (cornered == worst ? std::string() : cornered->with) + " ＝ " + num(cornered->across, 3) + " × " + num(cornered->o.maxKnM2) + " ＝ " + num(corner) + " kN/m²");
            if (qa && pressure <= *qa + 1e-9 && corner > *qa + 1e-9) {  // told always; used when only it passes the ground's
              pressure = corner;
              lines.push_back("角の圧が地盤の値を超えるので、角の圧で比べます");
            }
            one["pressure_kn_m2"] = pressure;
            if (qa) {
              const bool within = pressure <= *qa + 1e-9;
              one["allowable_kn_m2"] = *qa, one["ratio"] = pressure / *qa;
              one["status"] = within ? "within" : "over", state = within ? "参考値内" : "参考値を超える";
              lines.push_back("検定比 ＝ " + num(pressure) + " ÷ " + num(*qa) + " ＝ " + num(pressure / *qa));
            } else {
              lines.push_back("転倒は e ＜ L/2 の範囲。短期の接地圧は、比べる地盤の値が無いので未評価");
            }
          }
          for (const auto& l : lines) value += (value.empty() ? "" : "。") + l.get<std::string>();
        } else {
          for (const auto& m : here) value += (value.empty() ? "足りない物：" : "・") + m;
          one["missing"] = here;
        }
        states.push_back(one.at("status").get<std::string>());
        row("短期の接地圧と転倒", item, value, wind ? "令第82条（G＋P＋W、備考）・第87条・第93条" : "令第82条（G＋P＋K）・第88条・第93条", state);
        out["overturning"].push_back(one);
      }
    if (!qa) once(lacking, needQa);
    if (!armLacks.empty() || std::any_of(named.begin(), named.end(), [](const std::string& m) { return m.find("層せん断力") != std::string::npos; }))
      note("各階の層せん断力と高さの入れ場所：" + kWhere + "。地震力・風圧力の計算があれば、その値を使います");
    for (const auto& m : named)
      if (m != "鉄筋コンクリートの単位の重さ") once(lacking, m);
  }

  double floorLawM2 = 0, floorArrivedM2 = 0;  // lane structload3: the upper storeys' 床面積, and what of it the 区画 have
};
}  // namespace

double planAreaInside(const PlanLoops& shape, const PlanLoops& region) {
  if (shape.empty() || region.empty()) return 0;
  const std::size_t a = outerOf(shape), b = outerOf(region);
  double area = 0;
  for (std::size_t i = 0; i < shape.size(); ++i)
    for (std::size_t j = 0; j < region.size(); ++j) area += (i == a ? 1 : -1) * (j == b ? 1 : -1) * loopsInside(shape[i], region[j]);
  return area;
}

Overturning overturning(double momentKnm, double weightKn, double offsetM, double widthM, double areaM2) {
  Overturning o;
  o.eM = momentKnm / weightKn + std::abs(offsetM);
  o.coreM = widthM / 6;
  o.meanKnM2 = weightKn / areaM2;
  o.turns = o.eM >= widthM / 2 - 1e-12;
  if (o.turns) return o;
  const bool lifts = o.eM > o.coreM;
  o.alpha = lifts ? 2 / (3 * (0.5 - o.eM / widthM)) : 1 + 6 * o.eM / widthM;
  o.contactM = lifts ? 3 * (widthM / 2 - o.eM) : widthM;
  o.maxKnM2 = o.alpha * o.meanKnM2;
  return o;
}

Overturning overturningOnShape(double momentKnm, double weightKn, double offsetM, const std::vector<std::pair<double, double>>& strips, double lowM, double highM) {
  Overturning worst;
  double area = 0;
  for (const auto& strip : strips) area += strip.second;
  for (const double sense : {1.0, -1.0}) {
    const double low = sense > 0 ? lowM : -highM, edge = sense > 0 ? highM : -lowM;
    Overturning o;
    o.eM = momentKnm / weightKn + sense * offsetM;
    o.meanKnM2 = weightKn / area;
    o.contactM = edge - low;
    o.turns = o.eM >= edge - 1e-9;
    o.alpha = o.turns ? 0 : 1;
    if (!o.turns && o.eM > 1e-9) {
      // Pressure k (s - t) where s > t: the t whose resultant stands at eM (it moves to the edge as t does).
      const auto of = [&](double t) {
        double force = 0, turn = 0;
        for (const auto& [at, a] : strips)
          if (const double s = sense * at; s > t) force += (s - t) * a, turn += (s - t) * a * s;
        return std::pair<double, double>{force, turn};
      };
      double t0 = low - 1e5 * (edge - low), t1 = edge;
      for (int i = 0; i < 100; ++i) {
        const double t = (t0 + t1) / 2;
        const auto [force, turn] = of(t);
        (force > 0 && turn / force < o.eM ? t0 : t1) = t;
      }
      const double force = of(t0).first;
      if (force > 0) o.alpha = (edge - t0) / force * area, o.contactM = edge - std::max(t0, low);
      else o.turns = true, o.alpha = 0;
    }
    o.maxKnM2 = o.alpha * o.meanKnM2;
    if (sense > 0 || (o.turns && !worst.turns) || (!worst.turns && o.maxKnM2 > worst.maxKnM2)) worst = o;
  }
  return worst;
}

Result<std::string> foundationPressureText(const std::string& current, const std::string& change) {
  const json now = json::parse(current, nullptr, false), edit = json::parse(change, nullptr, false);
  try {
    return merged(now.is_object() ? now : json::object(), edit).dump();
  } catch (const Refused& r) {
    return Result<std::string>::failure(r.message);
  }
}
std::string foundationPressureInputs(const Document& document) {
  return member(json::parse(document.settings().projectOutline, nullptr, false), kKey).dump();
}
Status setFoundationPressure(Modeler& modeler, const std::string& change) {
  const std::string before = foundationPressureInputs(modeler.document());
  const auto text = foundationPressureText(before, change);
  if (!text) return Status::failure(text.error());
  if (json::parse(*text) == json::parse(before)) return Status::success();
  return modeler.setProjectOutlineData(kKey, *text, "", "", "Foundation Pressure");
}

std::string foundationPressureReport(const Document& document, const std::string* inputs, const PressureAnswers* answers) {
  Study study{document, json::parse(inputs ? *inputs : foundationPressureInputs(document), nullptr, false), answers ? *answers : pressureAnswers(document), {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, 0, 1e300, {}, {}, false, false, false, false, {}, 0, {}, {}, json::array()};
  if (!study.in.is_object()) study.in = json::object();
  return study.report().dump();
}

}  // namespace sbr::doc
