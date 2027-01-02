// Lane eave1 (docs/lanes/structurecalc.md): see sbr/doc/EaveCheck.h. The law's numbers were read on 2026-12-24 in: 令第82条の4・第87条・
// 第89条 (e-Gov, 325CO0000000338_20261124); 告示第1454号 as lane wind1 (docs/lanes/wind1.md in the public repo) read it; 告示第1458号
// 第1項・第2項 in the 建築研究所's reprint (chapter6e.pdf, pp.174-176) and, 表三・表六 and the figure, in the 建設省's draft (n038.pdf);
// 告示第1452号 (mlit 00006531.pdf). 寄棟 and the underside of the eaves: 国総研資料・建築研究資料 第142号 第2章 (kenken data/142/04.pdf).
#include "sbr/doc/EaveCheck.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <gp_Pln.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WindLoad.h"  // Er, Gf, kz, q and the roof's Cpe
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "PublicSources.h"

namespace sbr::doc {
namespace {
using nlohmann::json;
using construction::RoofFit;
using construction::RoofFitPlane;
constexpr double kPi = 3.14159265358979323846;
constexpr const char* kKey = "eave_check";
constexpr const char* kWindKey = "wind_load";  // lane wind1's inputs

std::string num(double v, int decimals) {
  char text[64];
  const double k = std::pow(10.0, decimals);
  std::snprintf(text, sizeof text, "%.*f", decimals, std::round(v * k) / k + 0.0);  // never 「-0」
  return text;
}
double cut(double v, int decimals) {
  const double k = std::pow(10.0, decimals);
  return std::round(v * k) / k + 0.0;
}
void once(std::vector<std::string>& list, const std::string& text) {
  if (!text.empty() && std::find(list.begin(), list.end(), text) == list.end()) list.push_back(text);
}
double between(double x, double x0, double y0, double x1, double y1) { return y0 + (y1 - y0) * (x - x0) / (x1 - x0); }
std::optional<double> numberIn(const json& j, const char* key) {
  if (!j.is_object() || !j.contains(key) || !j.at(key).is_number()) return std::nullopt;
  return j.at(key).get<double>();
}
std::string stringIn(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
json partOf(const json& j, const char* key) { return j.is_object() && j.contains(key) && j.at(key).is_object() ? j.at(key) : json::object(); }
json outlineOf(const Document& document) {
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  return all.is_object() ? all : json::object();
}
std::string attr(const Object& o, const Document& d, const char* key) {
  if (const auto it = o.attributes.find(key); it != o.attributes.end()) return it->second;
  const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = ref ? d.findDefinition(ref->definitionId) : nullptr;
  if (def && def->objects.size() == 1)
    if (const auto it = def->objects[0].attributes.find(key); it != def->objects[0].attributes.end()) return it->second;
  return {};
}
const LinearMember* memberOf(const Object& o, const Document& d) {
  if (const auto* m = std::get_if<LinearMember>(&o.recipe.base)) return m;
  const auto* ref = std::get_if<ComponentInstance>(&o.recipe.base);
  const auto* def = ref ? d.findDefinition(ref->definitionId) : nullptr;
  return def && def->objects.size() == 1 ? std::get_if<LinearMember>(&def->objects[0].recipe.base) : nullptr;
}
struct Box {
  double x0, y0, z0, x1, y1, z1;
  double cx() const { return (x0 + x1) / 2; }
  double cy() const { return (y0 + y1) / 2; }
  bool alongX() const { return x1 - x0 >= y1 - y0; }
};
std::optional<Box> boxOf(const Document& d, const Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = construction::lineBounds(d, o);
  if (b.IsVoid()) return std::nullopt;
  Box out{};
  b.Get(out.x0, out.y0, out.z0, out.x1, out.y1, out.z1);
  return out;
}

// ---- the wind (as lane wind1 works it out, from the same inputs)
// 告示第1458号 表二's Gpe at H <= 5 and H >= 40.
std::pair<double, double> peakGust(const std::string& roughness) {
  if (roughness == "I") return {2.2, 1.9};
  if (roughness == "II") return {2.6, 2.1};
  return {3.1, 2.3};
}
struct Wind {
  bool known = false;
  double h = 0, height = 0, eave = 0, ground = 0, v0 = 0, er = 0, gf = 0, q = 0, kz = 1, soffit = 0, erPeak = 0, qPeak = 0, increase = 1;
  std::string open;             // lane structfig1: the building's 型, as windCpi takes it
  double cpi = 0, wallCf = 1;   // the inside pressure that lifts the roof the most, and the most a wall takes
  const WindRoughness* r = nullptr;
  std::string text;
  std::vector<std::string> missing;
};
Wind windOf(const Document& document, const json& input) {
  Wind w;
  const json given = partOf(outlineOf(document), kWindKey);
  const ShadowMeasure m = shadowMeasure(document);
  w.ground = m.groundZ;
  w.height = numberIn(given, "height_m").value_or(m.heightMm ? *m.heightMm / 1000 : 0);
  w.eave = numberIn(given, "eave_height_m").value_or(m.eaveMm ? *m.eaveMm / 1000 : 0);
  if (w.height <= 0 || w.eave <= 0) w.missing.push_back("建築物の高さ・軒の高さ（モデルから読めません。入力の「風」で入れます）");
  else if (w.eave > w.height + 1e-6) w.missing.push_back("建築物の高さ・軒の高さ（軒の高さが建築物の高さを超えています）");
  else w.h = (w.height + w.eave) / 2;
  w.r = windRoughness(stringIn(given, "roughness"));
  w.open = windLoadInputsOf(document).openness;
  const std::vector<double> inside = windCpi(w.open);
  w.cpi = *std::max_element(inside.begin(), inside.end()), w.wallCf = windWallCf(w.open);
  if (!w.r) w.missing.push_back("地表面粗度区分（特定行政庁の規則で定めるⅠ・Ⅱ・Ⅳの区域かを確かめて選びます。どれでもない区域はⅢ）");
  const SiteWind site = siteWind(document);
  w.v0 = site.v0;
  if (!(w.v0 > 0)) w.missing.push_back("基準風速 V0（申請 › 敷地・配置図 › 敷地の条例の条件… の「地域の値の候補」で確定します。AI は set_site_region）");
  w.increase = numberIn(partOf(input, "increase"), "value").value_or(1.0);
  if (!w.missing.empty()) return w;
  w.known = true;
  w.er = windEr(*w.r, w.h);
  w.gf = windGf(*w.r, w.h);
  w.q = windPressure(w.er * w.er * w.gf, w.v0);
  w.kz = windKz(*w.r, w.h, w.eave);
  w.soffit = 0.8 * w.kz;
  w.erPeak = windEr(std::string(w.r->id) == "IV" ? *windRoughness("III") : *w.r, w.h);
  w.qPeak = windPressure(w.erPeak * w.erPeak, w.v0);
  w.text = "H＝" + num(w.h, 2) + " m、粗度区分" + w.r->label + "、V0＝" + num(w.v0, 0) + " m/s。Er＝" + num(w.er, 3) + "、Gf＝" + num(w.gf, 2) + "、q＝0.6×Er²×Gf×V0²＝" + num(w.q, 1) +
           " N/㎡" + (w.increase != 1 ? "（割増し " + num(w.increase, 2) + " を乗じて使う）" : std::string()) + "。軒下 0.8kz＝" + num(w.soffit, 3) + "。屋根ふき材の平均速度圧 0.6×Er²×V0²＝" +
           num(w.qPeak, 1) + " N/㎡" + (w.erPeak != w.er ? "（告示第1458号により、Ⅳの区域でもⅢの Er " + num(w.erPeak, 3) + "）" : std::string()) +
           (w.open.empty() ? std::string() : "。" + windOpennessName(w.open) + "：屋根の下の面に内圧 " + num(w.cpi, 1) + "（告示第1454号 第三 表五）、壁の風力係数 " + num(w.wallCf, 1));
  return w;
}

// ---- the timber's bending strength
struct Strength {
  double fb = 0, side = 0;  // N/mm2: bent as it lies, and sideways (集成材: 幅方向)
  int sizeTable = 0;
  std::string text, missing;
  double at(double depth) const { return fb * glulamSizeFactor(sizeTable, depth); }
};
Strength beamStrength(const std::vector<std::pair<std::string, BeamTimberChoice>>& given, const std::string& kind) {
  Strength s;
  const std::string role = kind == "purlin" || kind == "ridge" ? "roof_beam" : kind;  // as check_beams
  for (const std::string& key : {role, std::string("default")})
    for (const auto& [k, c] : given) {
      if (k != key || s.fb > 0) continue;
      const auto* row = c.row.empty() ? nullptr : timberStrengthRow(c.row);
      if (c.fb > 0) s.fb = s.side = c.fb, s.text = "入力の値 Fb " + num(c.fb, 1) + " N/mm²（出典：" + c.source + "）";
      else if (row && row->fb > 0) {
        s.fb = lowerFb(*row), s.sizeTable = row->sizeTable, s.side = row->sizeTable && row->fbOther > 0 ? row->fbOther : row->fb;  // blown up, it bends upward
        s.text = std::string(row->source.empty() ? "告示第1452号 " : "告示第1024号 ") + row->kind + " " + row->species + (row->grade.empty() ? "" : " " + row->grade) + "（Fb " + num(lowerFb(*row), 1) + (row->fbNegative > 0 ? "＝負の曲げ" : "") + " N/mm²）";
      }
    }
  if (s.fb <= 0) s.missing = beamRoleName(role) + "の材（申請 › 構造・材料の入力 › 梁の材。AI は set_beam_timber）";
  return s;
}
Strength rafterStrength(const json& input) {
  Strength s;
  const json given = partOf(input, "rafter_timber");
  const std::string parallel = stringIn(given, "parallel");
  if (const auto* row = timberStrengthRow(stringIn(given, "row")); row && row->fb > 0) {
    // 告示第1452号's ただし書 for 並列材: only when the person says the rafters meet it (lane windbeam1)
    const double k = parallel == "panel" || parallel == "other" ? parallelFactor(row->kind, parallel == "panel") : 1;
    s.fb = lowerFb(*row) * k, s.sizeTable = row->sizeTable;
    s.text = std::string(row->source.empty() ? "告示第1452号 " : "告示第1024号 ") + row->kind + " " + row->species + (row->grade.empty() ? "" : " " + row->grade) + "（Fb " + num(lowerFb(*row), 1) + (row->fbNegative > 0 ? "＝負の曲げ" : "") + " N/mm²" +
             (k != 1 ? "、並列材 ×" + num(k, 2) : std::string()) + "）";
  } else if (const auto fb = numberIn(given, "fb")) s.fb = *fb, s.text = "入力の値 Fb " + num(*fb, 1) + " N/mm²（出典：" + stringIn(given, "source") + "）";
  else s.missing = "垂木の材（樹種・等級。入力の「垂木の材」）";
  s.side = s.fb;
  return s;
}

// ---- rows
struct Tally {
  json row;
  std::vector<std::string> missing;
  double worst = -1;
  void take(json c, double ratio) {
    c["ratio"] = cut(ratio, 3);
    c["status"] = ratio > 1 + 1e-9 ? "over" : "within";
    if (ratio > worst) worst = ratio, row["worst"] = c.at("label");
    row["cases"].push_back(std::move(c));
  }
  json done() {
    if (!row.contains("cases")) row["cases"] = json::array();
    if (!row.contains("worst")) row["worst"] = nullptr;
    row["ratio"] = worst >= 0 ? json(cut(worst, 3)) : json(nullptr);
    row["status"] = worst > 1 + 1e-9 ? "over" : missing.empty() && worst >= 0 ? "within" : "not_evaluated";
    row["missing"] = missing;
    return row;
  }
};

// ---- the roof's planes and what holds the rafters
struct Part {
  std::string id, key, kind;
  Box box;
  double width = 0, depth = 0;
};
struct Held {  // a support along the fall: t grows downhill (mm, plan)
  double t = 0;
  std::string kind;  // eave | purlin | ridge | wall
  const Part* part = nullptr;  // structaudit2: a beam of another kind under the rafters, which no row checks for the uplift
};
struct Facet {
  const RoofFit* roof = nullptr;
  int index = 0;
  double theta = 0, gx = 0, gy = 0;  // the way it falls (plan)
  bool square = false;               // along X or Y
  double t(double x, double y) const { return gx * x + gy * y; }
  double u(double x, double y) const { return -gy * x + gx * y; }
  double x(double tt, double uu) const { return gx * tt - gy * uu; }
  double y(double tt, double uu) const { return gy * tt + gx * uu; }
  const RoofFitPlane& plane() const { return roof->planes[static_cast<std::size_t>(index)]; }
  double cosine() const { return std::cos(theta * kPi / 180); }
};
struct Reach {
  double from = 0, to = 0;
  bool openFrom = false, openTo = false;  // no roof goes on past this end
};

struct Reader {
  const Document& d;
  std::vector<Part> parts;
  std::vector<RoofFit> roofs;
  std::vector<Facet> facets;
  std::vector<std::string> notes;

  explicit Reader(const Document& document) : d(document), roofs(construction::roofsToFit(document, gp_Trsf())) {
    static const std::set<std::string> kinds = {"rafter", "purlin", "ridge", "eave_beam", "rim_beam", "roof_beam", "beam", "girder", "floor_beam", "wall", "floor_sheathing", "sloped_beam"};
    for (const auto& o : d.objects()) {
      const std::string kind = attr(o, d, "kind");
      if (!kinds.count(kind) || o.attributes.count("display_only")) continue;
      const auto b = boxOf(d, o);
      if (!b) continue;
      Part p{o.id, attr(o, d, "frame_key"), kind, *b, 0, 0};
      if (const auto* m = memberOf(o, d)) p.width = m->section.width, p.depth = m->section.depth;
      parts.push_back(std::move(p));
    }
    for (const auto& roof : roofs)
      for (std::size_t i = 0; i < roof.planes.size(); ++i) {
        const auto& p = roof.planes[i];
        const double s = p.slope();
        if (p.planArea() < 1e4) continue;
        Facet f{&roof, static_cast<int>(i), std::atan(s) * 180 / kPi, 0, 1, false};
        if (s > 1e-4) f.gx = -p.a / s, f.gy = -p.b / s;
        f.square = std::min(std::abs(f.gx), std::abs(f.gy)) < 1e-3;
        if (f.square) f.gx = std::round(f.gx), f.gy = std::round(f.gy);
        facets.push_back(f);
      }
  }

  // The plane's stretch through a place, along the fall or across it.
  std::optional<Reach> reach(const Facet& f, double x, double y, bool fall) const {
    const double dx = fall ? f.gx : -f.gy, dy = fall ? f.gy : f.gx, at = fall ? f.t(x, y) : f.u(x, y);
    const double px = x - dx * at, py = y - dy * at;
    for (const auto& [a, b] : f.plane().clip(px, py, dx, dy)) {
      if (at < a - 1 || at > b + 1) continue;
      return Reach{a, b, f.roof->planeAt(px + dx * (a - 30), py + dy * (a - 30)) < 0, f.roof->planeAt(px + dx * (b + 30), py + dy * (b + 30)) < 0};
    }
    return std::nullopt;
  }
  // What holds a rafter that runs down the fall at `u`, from the lowest up.
  std::vector<Held> supports(const Facet& f, double u, const Reach& r) const {
    std::vector<Held> out;
    for (const auto& p : parts) {
      if (p.kind == "rafter" || p.kind == "wall" || p.kind == "floor_sheathing" || p.kind == "sloped_beam") continue;
      if (p.box.alongX() != (std::abs(f.gy) > 0.5)) continue;  // across the fall
      const double t = f.t(p.box.cx(), p.box.cy());
      const double u0 = std::min(f.u(p.box.x0, p.box.y0), f.u(p.box.x1, p.box.y1)), u1 = std::max(f.u(p.box.x0, p.box.y0), f.u(p.box.x1, p.box.y1));
      if (u < u0 - 60 || u > u1 + 60 || t < r.from - 60 || t > r.to + 60) continue;
      const double z = f.plane().z(f.x(t, u), f.y(t, u));
      const bool high = p.kind == "rim_beam" || p.kind == "eave_beam";  // the upper storey's: a rafter butts into its side
      if (!(std::abs(p.box.z1 - z) <= 60 || (high && z >= p.box.z0 && z <= p.box.z1))) continue;
      const bool own = p.kind == "ridge" || p.kind == "purlin" || p.kind == "eave_beam" || std::abs(p.box.z1 - z) > 60;
      out.push_back({t, p.kind == "ridge" ? "ridge" : p.kind == "purlin" ? "purlin" : "eave", own ? nullptr : &p});
    }
    if (r.openFrom)  // its top against an upper storey's wall
      for (const auto& p : parts) {
        if (p.kind != "wall") continue;
        const double x = f.x(r.from, u), y = f.y(r.from, u);
        if (x < p.box.x0 - 100 || x > p.box.x1 + 100 || y < p.box.y0 - 100 || y > p.box.y1 + 100 || p.box.z1 < f.plane().z(x, y) + 300) continue;
        out.push_back({r.from, "wall", nullptr});
        break;
      }
    std::sort(out.begin(), out.end(), [](const Held& a, const Held& b) { return a.t > b.t; });
    std::vector<Held> kept;
    for (const auto& h : out)
      if (kept.empty() || kept.back().t - h.t > 150) kept.push_back(h);
      else {
        if (h.kind == "ridge") kept.back().kind = "ridge";
        if (!h.part) kept.back().part = nullptr;  // one of the two has its row
      }
    // 桁 that is not the lowest is one more support between.
    for (std::size_t i = 1; i < kept.size(); ++i)
      if (kept[i].kind == "eave" && !(i + 1 == kept.size() && r.openFrom)) kept[i].kind = "purlin";
    return kept;
  }
};
const char* heldName(const std::string& kind) {
  return kind == "eave" ? "軒桁" : kind == "ridge" ? "棟木" : kind == "wall" ? "壁ぎわの受け材" : "母屋";
}
std::string wayName(const Facet& f) { return std::abs(f.gx) > 0.5 ? (f.gx > 0 ? "＋X へ下る面" : "−X へ下る面") : f.gy > 0 ? "＋Y へ下る面" : "−Y へ下る面"; }

struct Loads2 {  // N/m2 square to the roof, up +
  double eave = 0, inside = 0, verge = 0, edge = 0, edgeOut = 0, high = 0, highIn = 0, wr = 0, cpe = 0;
};
Loads2 loadsOn(const Wind& w, double thetaDeg, double wr) {
  Loads2 l;
  const double q = w.q * w.increase, down = wr * std::cos(thetaDeg * kPi / 180);
  l.wr = wr, l.cpe = windRoofCpeNegative(thetaDeg).value_or(0.0);
  l.eave = q * (-l.cpe + w.soffit) - down;
  l.inside = q * (-l.cpe + w.cpi) - down;  // Cf = Cpe - Cpi (the overhang has the 軒下 instead)
  l.verge = q * (1.0 + w.soffit) - down;  // 表二: けた行方向の風, −1.0
  l.edgeOut = q * 1.0 - down, l.edge = q * (1.0 + w.cpi) - down;
  l.high = q * (0.5 + w.soffit) - down;  // 表三: 風下面, −0.5
  l.highIn = q * (0.5 + w.cpi) - down;
  return l;
}
std::string pressureText(const Wind& w, double cpe, bool under, const Loads2& l, double thetaDeg, double result) {
  const std::string q = w.increase != 1 ? num(w.q, 1) + "×" + num(w.increase, 2) : num(w.q, 1);
  return q + "×" + (under ? "(" + num(-cpe, 3) + "＋" + num(w.soffit, 3) + ")" : w.cpi != 0 ? "(" + num(-cpe, 3) + (w.cpi > 0 ? "＋" : "−") + num(std::abs(w.cpi), 1) + ")" : num(-cpe, 3)) + "−" + num(l.wr, 0) + "×cos" + num(thetaDeg, 1) + "°＝" + num(result, 1) + " N/㎡";
}

json factorOf(const json& input, const char* key) { return partOf(partOf(input, "sections"), key); }
// Lane struct1: what the notches leave is the person's, 1 when there are none; not given, the ratio is of the whole section and never 「within」.
std::string notchLacks(const json& input, const char* key, const std::string& name) {
  if (numberIn(factorOf(input, key), "factor")) return {};
  return name + "の欠き込みの後の断面の残り（入力の「断面の残りの割合」。欠き込みが無い時は 1）";
}
bool inLoop(const construction::RoofFitLoop& loop, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
    if ((loop[i].y > y) != (loop[j].y > y) && x < (loop[j].x - loop[i].x) * (y - loop[i].y) / (loop[j].y - loop[i].y) + loop[i].x) in = !in;
  return in;
}
// The faces of a slab that look up, in plan (the straight edges: a curved edge by its ends).
void topFaces(const TopoDS_Shape& shape, std::vector<std::vector<construction::RoofFitLoop>>& out) {
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    const BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) continue;
    gp_Dir normal = surface.Plane().Axis().Direction();
    if (!surface.Plane().Direct()) normal.Reverse();
    if (face.Orientation() == TopAbs_REVERSED) normal.Reverse();
    if (normal.Z() < 1 - 1e-6) continue;
    std::vector<construction::RoofFitLoop> loops;
    for (TopExp_Explorer w(face, TopAbs_WIRE); w.More(); w.Next()) {
      construction::RoofFitLoop loop;
      for (BRepTools_WireExplorer v(TopoDS::Wire(w.Current()), face); v.More(); v.Next()) {
        const gp_Pnt p = BRep_Tool::Pnt(v.CurrentVertex());
        loop.push_back({p.X(), p.Y()});
      }
      if (loop.size() >= 3) loops.push_back(std::move(loop));
    }
    if (!loops.empty()) out.push_back(std::move(loops));
  }
}

const std::vector<std::pair<const char*, const char*>>& roofingParts() {
  static const std::vector<std::pair<const char*, const char*>> list = {
      {"general", "一般の部分"}, {"edge", "周辺（軒先・けらば・棟ぎわ、幅 0.1a'）"}, {"corner", "隅（軒先とけらばの角、0.3a' まで）"}, {"ridge_end", "棟の端（けらばぎわ、0.3a' まで）"}};
  return list;
}
}  // namespace

double roofingPeakCpe(const std::string& part, double t) {
  if (part == "general") return -2.5;
  if (part == "edge") return -3.2;
  const bool ridge = part == "ridge_end";
  const double at10 = ridge ? -3.2 : -4.3, at20 = ridge ? -5.4 : -3.2;
  return t <= 10 ? at10 : t <= 20 ? between(t, 10, at10, 20, at20) : t <= 30 ? between(t, 20, at20, 30, -3.2) : -3.2;
}
EaveForces eaveForces(double outLoad, double inLoad, double out, double in) {
  EaveForces f;
  f.outMoment = outLoad * out * out / 2;
  f.inMoment = inLoad * in * in / 8;
  f.pull = (in > 0 ? outLoad * out * (out + 2 * in) / (2 * in) : outLoad * out) + inLoad * in / 2;
  return f;
}

Result<std::string> eaveCheckText(const Document& document, const std::string& edit) {
  using R = Result<std::string>;
  const json e = json::parse(edit, nullptr, false);
  if (!e.is_object()) return R::failure("屋根の風の入力は object です（wind・increase・rafter_timber・roof_dead・sections・joints・roofing・wind_beams）");
  const json outline = outlineOf(document);
  json all = partOf(outline, kKey), wind = partOf(outline, kWindKey);
  const auto line = [](const std::string& s) { return !s.empty() && s.size() <= 300 && s.find('\n') == std::string::npos; };
  const auto known = [](const json& j, const std::vector<std::string>& keys, const std::string& where) -> std::string {
    if (!j.is_object()) return where + "は object です";
    for (const auto& [k, v] : j.items())
      if (std::find(keys.begin(), keys.end(), k) == keys.end()) return where + "に「" + k + "」という項目はありません";
    return {};
  };
  const auto within = [](const json& j, const char* key, double low, double high) {
    const auto v = numberIn(j, key);
    return v && std::isfinite(*v) && *v >= low && *v <= high;
  };
  const auto gone = [](const json& j) { return j.is_null() || (j.is_object() && j.empty()); };
  const std::string noSource = "：出典が要ります（1行、100 字まで）";
  if (const auto w = known(e, {"wind", "increase", "rafter_timber", "roof_dead", "sections", "joints", "roofing", "wind_beams"}, "屋根の風の入力"); !w.empty()) return R::failure(w);
  if (e.contains("wind")) {
    const json j = e.at("wind").is_null() ? json::object() : e.at("wind");
    if (const auto w = known(j, {"roughness", "source", "height_m", "eave_height_m"}, "風"); !w.empty()) return R::failure(w);
    if (j.contains("roughness") && !windRoughness(stringIn(j, "roughness"))) return R::failure("風：地表面粗度区分は I・II・III・IV のどれかです");
    if (j.contains("source") && !line(stringIn(j, "source"))) return R::failure("風：区分の確認資料は 1 行、100 字までです");
    for (const char* key : {"height_m", "eave_height_m"})
      if (j.contains(key) && !within(j, key, 0.1, 60)) return R::failure("風：高さは 0.1〜60 m です（空ならモデルから）");
    if (numberIn(j, "height_m") && numberIn(j, "eave_height_m") && *numberIn(j, "eave_height_m") > *numberIn(j, "height_m")) return R::failure("風：軒の高さが建築物の高さを超えています");
    for (const char* key : {"roughness", "source", "height_m", "eave_height_m"}) {  // what else wind1 keeps there stays
      wind.erase(key);
      if (j.contains(key)) wind[key] = j.at(key);
    }
  }
  if (e.contains("increase")) {
    const json& j = e.at("increase");
    if (gone(j)) all.erase("increase");
    else {
      if (const auto w = known(j, {"value", "source"}, "風圧力の割増し"); !w.empty()) return R::failure(w);
      if (!within(j, "value", 1, 3)) return R::failure("風圧力の割増し：value は 1〜3 です");
      if (!line(stringIn(j, "source"))) return R::failure("風圧力の割増し" + noSource);
      all["increase"] = j;
    }
  }
  if (e.contains("rafter_timber")) {
    const json& j = e.at("rafter_timber");
    if (gone(j)) all.erase("rafter_timber");
    else {
      if (const auto w = known(j, {"row", "fb", "source", "parallel"}, "垂木の材"); !w.empty()) return R::failure(w);
      if (j.contains("row") == j.contains("fb")) return R::failure("垂木の材：告示の行（row）か、自分の値（fb）と出典か、どちらか一方を入れます");
      const auto* row = timberStrengthRow(stringIn(j, "row"));
      if (j.contains("row") && (!row || row->fb <= 0)) return R::failure("垂木の材：「" + stringIn(j, "row") + "」は、曲げの基準強度のある行ではありません（beam_timber の table の id）");
      if (j.contains("fb") && !within(j, "fb", 0.1, 200)) return R::failure("垂木の材：fb は 0 より大きく 200 以下の N/mm² です");
      if (j.contains("fb") && !line(stringIn(j, "source"))) return R::failure("垂木の材" + noSource);
      if (j.contains("parallel")) {
        const std::string p = stringIn(j, "parallel");
        if (p != "other" && p != "panel" && p != "no") return R::failure("垂木の材：parallel は other（並べて設けた垂木）・panel（構造用合板などの面材を張る）・no（割増しなし）です");
        if (j.contains("fb")) return R::failure("垂木の材：並列材の割増し（parallel）は、告示の行を選んだ時だけです");
      }
      all["rafter_timber"] = j;
    }
  }
  if (e.contains("roof_dead")) {
    const json& j = e.at("roof_dead");
    if (gone(j)) all.erase("roof_dead");
    else {
      if (const auto w = known(j, {"n_m2", "source"}, "屋根の重さ"); !w.empty()) return R::failure(w);
      if (!within(j, "n_m2", 0, 5000)) return R::failure("屋根の重さ：n_m2 は屋根面 1 ㎡ あたり 0〜5,000 N です");
      if (!line(stringIn(j, "source"))) return R::failure("屋根の重さ" + noSource);
      all["roof_dead"] = j;
    }
  }
  std::set<std::string> roofIds, beamIds;
  for (const auto& o : document.objects()) {
    const std::string kind = attr(o, document, "kind");
    if (kind == "roof") roofIds.insert(o.id);
    if (kind == "rim_beam" || kind == "floor_beam" || kind == "beam" || kind == "girder") {
      beamIds.insert(o.id);
      if (const std::string k = attr(o, document, "frame_key"); !k.empty()) beamIds.insert(k);
    }
  }
  const auto each = [&](const char* part, const std::string& name, const auto& keyOk, const auto& check) -> std::string {
    if (!e.contains(part)) return {};
    const json& j = e.at(part);
    if (j.is_null()) {
      all.erase(part);
      return {};
    }
    if (!j.is_object()) return name + "は object です";
    for (const auto& [k, v] : j.items()) {
      const bool kept = all.contains(part) && all.at(part).contains(k);
      if (gone(v)) {
        if (kept) all[part].erase(k);
        continue;
      }
      if (!kept && !keyOk(k)) return name + "に「" + k + "」という項目はありません";
      if (const std::string w = check(k, v); !w.empty()) return w;
      all[part][k] = v;
    }
    if (all.contains(part) && all.at(part).empty()) all.erase(part);
    return {};
  };
  const auto among = [](std::set<std::string> keys) { return [keys](const std::string& k) { return keys.count(k) > 0; }; };
  std::string wrong = each("sections", "断面の残りの割合", among({"rafter", "purlin", "ridge", "eave_beam", "wind_beam"}), [&](const std::string&, const json& v) -> std::string {
    if (const auto w = known(v, {"factor", "source"}, "断面の残りの割合"); !w.empty()) return w;
    if (!within(v, "factor", 0.05, 1)) return "断面の残りの割合：factor は 0.05〜1 です（欠き込みが無い時は 1）";
    return line(stringIn(v, "source")) ? "" : "断面の残りの割合" + noSource;
  });
  if (wrong.empty())
    wrong = each("joints", "垂木の接合部", among({"all", "eave", "purlin", "ridge", "wall"}), [&](const std::string&, const json& v) -> std::string {
      if (const auto w = known(v, {"n", "name", "source"}, "垂木の接合部"); !w.empty()) return w;
      if (!within(v, "n", 1, 1e6)) return "垂木の接合部：n は 1 か所の短期許容引張耐力（N）です";
      if (v.contains("name") && !line(stringIn(v, "name"))) return "垂木の接合部：name は 1 行、100 字までです";
      return line(stringIn(v, "source")) ? "" : "垂木の接合部" + noSource;
    });
  if (wrong.empty())
    wrong = each("roofing", "屋根ふき材", [&](const std::string& k) { return k == "all" || roofIds.count(k) > 0; }, [&](const std::string&, const json& v) -> std::string {
      if (const auto w = known(v, {"n_m2", "source", "parts"}, "屋根ふき材"); !w.empty()) return w;
      if (v.contains("n_m2") && !within(v, "n_m2", 1, 1e5)) return "屋根ふき材：n_m2 は短期の許容の引上げ荷重（N/㎡）です";
      if (v.contains("parts")) {
        if (const auto w = known(v.at("parts"), {"general", "edge", "corner", "ridge_end"}, "屋根ふき材の部位"); !w.empty()) return w;
        for (const auto& [part, value] : v.at("parts").items())
          if (!within(v.at("parts"), part.c_str(), 1, 1e5)) return "屋根ふき材の部位：値は短期の許容の引上げ荷重（N/㎡）です";
      } else if (!v.contains("n_m2")) return "屋根ふき材：n_m2（全部の部位）か parts（部位ごと）を入れます";
      return line(stringIn(v, "source")) ? "" : "屋根ふき材" + noSource;
    });
  if (wrong.empty())
    wrong = each("wind_beams", "耐風梁", [&](const std::string& k) { return beamIds.count(k) > 0; },
                 [&](const std::string&, const json& v) -> std::string { return v.is_boolean() ? "" : "耐風梁：梁の id か frame_key に true（検定する）か false（しない）を入れます"; });
  if (!wrong.empty()) return R::failure(wrong);
  return R(json{{kKey, all}, {kWindKey, wind}}.dump());
}

Status setEaveCheck(Modeler& modeler, const std::string& text) {
  const json all = json::parse(text, nullptr, false);
  if (!all.is_object()) return Status::failure("屋根の風の入力の形が違います");
  const json before = outlineOf(modeler.document());
  modeler.history().beginGroup("屋根の風の入力");
  for (const char* key : {kKey, kWindKey}) {
    if (partOf(all, key) == partOf(before, key)) continue;
    if (const Status s = modeler.setProjectOutlineData(key, partOf(all, key).dump(), "", "", "屋根の風の入力"); !s) {
      modeler.history().abortGroup();
      return s;
    }
  }
  modeler.history().endGroup();
  return Status::success();
}

std::string eaveChecks(const Document& document) {
  const json input = partOf(outlineOf(document), kKey);
  const Wind wind = windOf(document, input);
  Reader reader(document);
  std::vector<std::string> notes, leftOut;  // leftOut: what no row stands for, told in "missing" too: the whole is not 参考値内 without it
  json members = json::array(), joints = json::array(), windBeams = json::array(), roofing = json::array();
  const json beams = json::parse(allBeamChecks(document), nullptr, false).value("beams", json::array());
  const auto timber = beamTimberOf(document);
  const Strength rafterFb = rafterStrength(input);

  const auto deadOf = [&](const RoofFit& roof, std::vector<std::string>& missing, std::string& text) -> double {
    const json own = partOf(input, "roof_dead");
    if (const auto v = numberIn(own, "n_m2")) {
      text = "屋根の重さ " + num(*v, 0) + " N/㎡（出典：" + stringIn(own, "source") + "）";
      return *v;
    }
    const Object* o = document.find(roof.id);
    const std::string key = "roof:" + (o ? attr(*o, document, "roof_type") : std::string());
    const LoadValue v = loadValueFor(document, key);
    if (!v.known) missing.push_back("屋根「" + roof.name + "」の重さ（" + loadPartLabel(key) + " の令第84条の行。構造・材料の入力 › 荷重）");
    text = "屋根の重さ " + v.text;
    return v.value;
  };
  // One bending case: the larger of the two moments against Z and the short-term strength.
  const auto bend = [&](Tally& t, const char* id, const std::string& label, const std::string& loads, double outMoment, double inMoment, const std::string& how, double z, double allow) {
    const double most = std::max({outMoment, inMoment, 0.0}), stress = most * 1000 / z;
    json c = {{"case", id}, {"label", label}, {"m_out_nm", cut(outMoment, 2)}, {"m_in_nm", cut(inMoment, 2)}, {"m_nm", cut(most, 2)}, {"stress", cut(stress, 3)}, {"allowable", cut(allow, 3)}};
    c["text"] = loads + "。" + how + "。M＝" + num(most, 1) + " N·m" + (std::max(outMoment, inMoment) < 0 ? "（吹上げが屋根の重さより小さい）" : "") + "、σ＝M/Z＝" + num(stress, 2) + "、許容 " + num(allow, 2) + " N/mm²、比 " +
                num(stress / allow, 2);
    t.take(std::move(c), stress / allow);
  };
  const auto pulls = [&](Tally& t, const char* id, const std::string& label, double pull, const std::string& how, std::optional<double> allow) {
    const double n = std::max(pull, 0.0);
    json c = {{"case", id}, {"label", label}, {"t_n", cut(n, 1)}, {"allowable_n", allow ? json(*allow) : json(nullptr)}};
    c["text"] = how + "＝" + num(pull, 1) + " N" + (pull < 0 ? "（吹上げが屋根の重さより小さい）" : "") + (allow ? "、短期の許容 " + num(*allow, 0) + " N、比 " + num(n / *allow, 2) : std::string());
    if (allow) t.take(std::move(c), n / *allow);
    else {
      c["ratio"] = nullptr, c["status"] = "not_evaluated";
      t.row["cases"].push_back(std::move(c));
    }
  };

  const auto gather = [](json& kept, const json& more, const char* by) {
    for (const auto& c : more) {
      const auto same = std::find_if(kept.begin(), kept.end(), [&](const json& x) { return x.at("case") == c.at("case"); });
      if (same == kept.end()) kept.push_back(c);
      else if (c.at("ratio").is_number() && same->at("ratio").is_number() ? c.at("ratio") > same->at("ratio") : c.at(by) > same->at(by)) *same = c;  // sections may differ
    }
  };
  // ---- 垂木 and its fastenings, plane by plane: the worst rafter of each
  for (const Facet& f : reader.facets) {
    const RoofFit& roof = *f.roof;
    const std::string place = roof.name + "・" + wayName(f) + "（" + num(f.theta, 1) + "°）";
    const json where = {{"roof", roof.id}, {"roof_name", roof.name}, {"theta", cut(f.theta, 2)}};
    struct Rafter {
      const Part* part;
      double u;
    };
    std::vector<Rafter> rafters;
    if (f.square && f.theta > 0.05)
      for (const auto& p : reader.parts) {
        if (p.kind != "rafter" || p.box.alongX() != (std::abs(f.gx) > 0.5) || roof.planeAt(p.box.cx(), p.box.cy()) != f.index) continue;
        if (std::abs((p.box.z0 + p.box.z1) / 2 - f.plane().z(p.box.cx(), p.box.cy())) > 600) continue;
        rafters.push_back({&p, f.u(p.box.cx(), p.box.cy())});
      }
    std::sort(rafters.begin(), rafters.end(), [](const Rafter& a, const Rafter& b) { return a.u < b.u; });
    std::vector<std::string> base = wind.missing;
    std::string deadText;
    const double wr = deadOf(roof, base, deadText);
    const Loads2 l = loadsOn(wind, f.theta, wr);
    if (rafters.empty()) {
      Tally t;
      t.row = where;
      t.row.update({{"id", roof.id}, {"kind", "rafter"}, {"name", "垂木"}, {"place", place}});
      t.missing = base;
      const bool sloped = std::any_of(reader.parts.begin(), reader.parts.end(), [&](const Part& p) { return p.kind == "sloped_beam" && roof.planeAt(p.box.cx(), p.box.cy()) == f.index; });
      t.missing.push_back(!f.square ? "X・Y に平行でない屋根面（垂木の支えを読めません）" : sloped ? "この面は登り梁で受けていて、垂木がモデルにありません（登り梁・横垂木の吹上げはまだ見ていません）"
                                                                                                 : "垂木（この面の下にありません。木造架構の小屋組を屋根に合わせて作ると拾えます）");
      members.push_back(t.done());
      continue;
    }
    const double cosine = f.cosine();
    struct Seen {
      double m = -1e300;
      json row;
    };
    Seen worst;
    std::map<std::string, Seen> worstJoint;
    std::map<std::string, int> jointCount;
    int unread = 0;
    std::vector<std::string> bare;  // structaudit2: what the rafters read do not tell of the roof past the last one
    for (std::size_t i = 0; i < rafters.size(); ++i) {
      const Part& p = *rafters[i].part;
      const double u = rafters[i].u, tMid = f.t(p.box.cx(), p.box.cy());
      double pitch = 0;
      for (const auto& other : rafters)  // the next one each way (pieces of one line are one)
        if (std::abs(other.u - u) > 20) {
          double nearest = 1e300;
          for (const auto& q : rafters)
            if ((q.u > u) == (other.u > u) && std::abs(q.u - u) > 20) nearest = std::min(nearest, std::abs(q.u - u));
          pitch = std::max(pitch, nearest);
        }
      const auto r = reader.reach(f, f.x(tMid, u), f.y(tMid, u), true);
      const std::vector<Held> held = r ? reader.supports(f, u, *r) : std::vector<Held>();
      if (held.size() < 2 || pitch <= 0 || p.width <= 0 || p.depth <= 0) {
        ++unread;
        continue;
      }
      const double b = pitch / 1000, k = 1 / (1000 * cosine);
      const double out = r->openTo ? std::max(0.0, r->to - held.front().t) * k : 0, first = (held[0].t - held[1].t) * k;
      const double top = r->openFrom && held.back().kind != "wall" ? std::max(0.0, held.back().t - r->from) * k : 0;
      double widest = 0;
      for (std::size_t j = 0; j + 1 < held.size(); ++j) widest = std::max(widest, (held[j].t - held[j + 1].t) * k);
      const auto across = reader.reach(f, f.x(tMid, u), f.y(tMid, u), false);
      // Past the gable's wall: outside the lines the roof bears on.
      const bool verge = across && !inLoop(roof.outline, f.x((held[0].t + held[1].t) / 2, u), f.y((held[0].t + held[1].t) / 2, u));
      for (const auto& h : held)
        if (h.part)
          once(leftOut, beamRoleName(h.part->kind) + "（" + (h.part->box.alongX() ? "Y " + num(h.part->box.cy(), 0) : "X " + num(h.part->box.cx(), 0)) + "）：垂木を受けていますが、軒桁・母屋・棟木として置いた材ではないので、吹上げの曲げの検定に入っていません");
      // The last rafter each way holds the roof up to its edge: `wide` is that width against the one it is worked out with.
      double wide = 1;
      for (const bool up : {false, true}) {
        if (!across || !(up ? across->openTo : across->openFrom)) continue;
        double gap = 1e300;
        for (const auto& other : rafters)
          if (std::abs(other.u - u) > 20 && (other.u > u) == up) gap = 0;
        if (gap <= 0) continue;  // not the last this way
        for (const auto& other : rafters)
          if (std::abs(other.u - u) > 20) gap = std::min(gap, std::abs(other.u - u));
        const double rest = up ? across->to - u : u - across->from, edge = up ? across->to : across->from, tm = (held[0].t + held[1].t) / 2;
        const bool past = !verge && !inLoop(roof.outline, f.x(tm, edge + (up ? -10 : 10)), f.y(tm, edge + (up ? -10 : 10)));
        if (rest > gap + 1 || (past && rest > gap / 2 + 50))
          once(bare, "端の垂木から" + std::string(past ? "けらばの先" : "屋根の端") + "まで " + num(rest, 0) + " mm を受ける垂木（この間の吹上げは、どの行にも入っていません）");
        else if (rest > gap / 2) wide = std::max(wide, (gap / 2 + rest) / pitch);
      }
      const auto tooWide = [&](const json& made, const std::string& what) {
        if (made.at("ratio").is_number() && made.at("status") != "over" && made.at("ratio").get<double>() * wide > 1)
          once(bare, "端の垂木が受ける幅（屋根の端まで。間隔の " + num(wide, 2) + " 倍で、" + what + "の比が " + num(made.at("ratio").get<double>() * wide, 2) + " になります）");
      };
      const json factor = factorOf(input, "rafter");
      const double beta = numberIn(factor, "factor").value_or(1.0), z = p.width * p.depth * p.depth / 6 * beta, allow = rafterFb.at(p.depth) * 2 / 3;
      Tally t;
      t.row = where;
      t.row.update({{"id", p.id}, {"kind", "rafter"}, {"name", "垂木"}, {"place", place}, {"section", num(p.width, 0) + "×" + num(p.depth, 0)}, {"z_mm3", cut(z, 0)}, {"factor", beta}, {"timber", rafterFb.text},
                    {"allowable", allow > 0 ? json(cut(allow, 3)) : json(nullptr)}, {"pitch_mm", cut(pitch, 0)}, {"out_mm", cut(out * 1000 * cosine, 0)}, {"span_mm", cut(widest * 1000 * cosine, 0)}, {"verge", verge},
                    {"text", "間隔 p＝" + num(pitch, 0) + " mm、軒の出 " + num(out * 1000 * cosine, 0) + " mm（勾配に沿って " + num(out, 3) + " m）、支えの間 最大 " + num(widest * 1000 * cosine, 0) + " mm（" + num(widest, 3) + " m）。Z＝" + num(z, 0) +
                                 " mm³。" + deadText + "。" + (rafterFb.text.empty() ? "垂木の材：未入力" : rafterFb.text)}});
      t.missing = base;
      once(t.missing, rafterFb.missing);
      once(t.missing, notchLacks(input, "rafter", "垂木"));
      const bool can = wind.known && base.empty();
      const std::string hangs = out > 0 && held.front().kind != "eave" ? std::string("この垂木の下に軒桁が無く、") + heldName(held.front().kind) + "から " + num(out * 1000 * cosine, 0) + " mm 出ています（軒桁を延ばすと短くなります）。" : std::string();
      double most = -1e300;  // N·m, then against this rafter's own section
      std::vector<std::tuple<const char*, std::string, std::string, double, double, std::string>> cases;
      if (can) {
        const auto add = [&](const char* id, const char* label, const std::string& loads, double wo, double wi, double a, double in) {
          const EaveForces g = eaveForces(wo * b, wi * b, a, in);
          cases.emplace_back(id, label, loads, g.outMoment, g.inMoment, a > 0 ? "出の根元 w·p·a²/2＝" + num(g.outMoment, 1) + "、支えの間 w·p·l²/8＝" + num(g.inMoment, 1) + " N·m" : "支えの間 w·p·l²/8＝" + num(g.inMoment, 1) + " N·m");
          most = std::max({most, g.outMoment, g.inMoment});
        };
        if (!verge) {
          add("eave", "軒の向きの風", hangs + "軒の出 " + pressureText(wind, l.cpe, true, l, f.theta, l.eave) + "、内側 " + pressureText(wind, l.cpe, false, l, f.theta, l.inside), l.eave, l.inside, out, widest);
          add("edge", "けたの向きの風", pressureText(wind, -1, false, l, f.theta, l.edge) + (wind.cpi != 0 ? "（軒の出には内圧なし）" : ""), l.edgeOut, l.edge, out, widest);
          if (top > 0.1) add("high", "高い側の出", "出 " + pressureText(wind, -0.5, true, l, f.theta, l.high) + "、内側 " + pressureText(wind, -0.5, false, l, f.theta, l.highIn), l.high, l.highIn, top, widest);
        } else {
          add("verge", "けらばの出の中", pressureText(wind, -1, true, l, f.theta, l.verge), 0, l.verge, 0, widest);
          if (out > 0) add("corner", "軒先とけらばの角", hangs + pressureText(wind, -1, true, l, f.theta, l.verge), l.verge, l.verge, out, widest);
          if (top > 0.1) add("high", "高い側の出とけらばの角", pressureText(wind, -1, true, l, f.theta, l.verge), l.verge, l.verge, top, widest);
        }
        if (allow > 0)
          for (const auto& [id, label, loads, mo, mi, how] : cases) bend(t, id, label, loads, mo, mi, how, z, allow);
        else
          for (const auto& [id, label, loads, mo, mi, how] : cases)
            t.row["cases"].push_back({{"case", id}, {"label", label}, {"m_out_nm", cut(mo, 2)}, {"m_in_nm", cut(mi, 2)}, {"m_nm", cut(std::max({mo, mi, 0.0}), 2)}, {"ratio", nullptr}, {"status", "not_evaluated"}, {"text", loads + "。" + how}});
      }
      // Both kinds of rafter (under the roof, in the けらば's overhang) in one row: the worst of each case.
      json made = t.done();
      tooWide(made, "垂木");
      for (auto& c : made["cases"]) c["member"] = p.id;
      most /= z * (allow > 0 ? allow : 1);
      if (worst.row.is_null()) worst.row = made, worst.m = most;
      else {
        json kept = worst.row["cases"];
        gather(kept, made.at("cases"), "m_nm");
        if (most > worst.m) worst.row = made, worst.m = most;
        worst.row["cases"] = kept;
      }
      // the pull at each support
      for (std::size_t j = 0; j < held.size(); ++j) {
        const std::string kind = held[j].kind;
        const bool low = j == 0, high = j + 1 == held.size();
        const double below = low ? 0 : (held[j - 1].t - held[j].t) * k, above = high ? 0 : (held[j].t - held[j + 1].t) * k;
        const double half = (below + above) / 2;
        ++jointCount[kind];
        Tally s;
        s.row = where;
        const json given = partOf(partOf(input, "joints"), kind.c_str()).empty() ? partOf(partOf(input, "joints"), "all") : partOf(partOf(input, "joints"), kind.c_str());
        const auto ta = numberIn(given, "n");
        const std::string name = std::string("垂木–") + heldName(kind);
        s.row.update({{"id", p.id}, {"kind", kind}, {"name", name}, {"place", place}, {"pitch_mm", cut(pitch, 0)}, {"length_mm", cut(half * 1000, 0)}, {"allowable_n", ta ? json(*ta) : json(nullptr)},
                      {"text", ta ? "接合 " + (stringIn(given, "name").empty() ? std::string("（名前なし）") : stringIn(given, "name")) + "：短期の許容引張耐力 " + num(*ta, 0) + " N（出典：" + stringIn(given, "source") + "）" : "接合：未入力"}});
        s.missing = base;
        if (!ta) s.missing.push_back(name + " の接合の短期許容引張耐力（入力の「接合部」）");
        double pull = -1e300;
        if (can) {
          const auto add = [&](const char* id, const char* label, double wo, double wi, double a) {
            const double in = low ? first : (held[j - 1].t - held[j].t) * k;
            const double n = a > 0 ? eaveForces(wo * b, wi * b, a, in).pull : wi * b * half;
            pull = std::max(pull, n);
            pulls(s, id, label, n, a > 0 ? "出の分 " + num(wo, 1) + "×" + num(b, 3) + "×" + num(a, 3) + "×(1＋" + num(a, 3) + "/(2×" + num(in, 3) + "))＋内側 " + num(wi, 1) + "×" + num(b, 3) + "×" + num(in, 3) + "/2"
                                         : num(wi, 1) + "×" + num(b, 3) + "×" + num(half, 3), ta);
          };
          if (verge) {
            add("verge", "けらばの出の中", 0, l.verge, 0);
            if (low && out > 0) add("corner", "軒先とけらばの角", l.verge, l.verge, out);
            if (high && top > 0.1) add("high", "高い側の出とけらばの角", l.verge, l.verge, top);
          }
          else {
            add("eave", "軒の向きの風", l.eave, l.inside, low ? out : 0);
            add("edge", "けたの向きの風", l.edgeOut, l.edge, low ? out : 0);
            if (high && top > 0.1) add("high", "高い側の出", l.high, l.highIn, top);
          }
        }
        Seen& w = worstJoint[kind];
        json shown = s.done();
        tooWide(shown, name + " の接合");
        for (auto& c : shown["cases"]) c["member"] = p.id;
        if (w.row.is_null()) w.row = shown, w.m = pull;
        else {
          json kept = w.row["cases"];
          gather(kept, shown.at("cases"), "t_n");
          if (pull > w.m) w.row = shown, w.m = pull;
          w.row["cases"] = kept;
        }
      }
    }
    // The row's verdict is the worst of the cases gathered.
    const auto settle = [](json& row) {
      double most = -1;
      bool over = false;  // by the case's own word: its ratio is rounded (1.0004 is told as 1.000)
      for (const auto& c : row["cases"]) over = over || c.at("status") == "over";
      for (const auto& c : row["cases"])
        if (c.at("ratio").is_number() && c.at("ratio").get<double>() > most) most = c.at("ratio").get<double>(), row["worst"] = c.at("label");
      row["ratio"] = most >= 0 ? json(most) : json(nullptr);
      row["status"] = over ? "over" : row.at("missing").empty() && most >= 0 ? "within" : "not_evaluated";
    };
    if (worst.row.is_null()) {
      Tally t;
      t.row = where;
      t.row.update({{"id", rafters.front().part->id}, {"kind", "rafter"}, {"name", "垂木"}, {"place", place}, {"count", rafters.size()}});
      t.missing = base;
      t.missing.push_back("垂木を受ける材（軒桁・母屋・棟木が 2 つ以上読めません）か、垂木の間隔・断面");
      members.push_back(t.done());
      continue;
    }
    if (unread) {
      notes.push_back(place + "：垂木 " + std::to_string(unread) + " 本は、受ける材が 2 つ読めないので数えていません（配付け・谷ぎわなど）");
      once(leftOut, notes.back());
    }
    worst.row["count"] = rafters.size() - static_cast<std::size_t>(unread);
    for (const auto& text : bare) worst.row["missing"].push_back(text);
    settle(worst.row);
    members.push_back(worst.row);
    for (const char* kind : {"eave", "purlin", "ridge", "wall"})
      if (worstJoint.count(kind)) {
        worstJoint[kind].row["count"] = jointCount[kind];
        settle(worstJoint[kind].row);
        joints.push_back(worstJoint[kind].row);
      }
  }

  // ---- 軒桁・母屋・棟木: each run, its ends out at the けらば and between its supports
  for (const auto& p : reader.parts)  // structaudit2: one the beams' check did not read has no row below
    if ((p.kind == "purlin" || p.kind == "ridge" || p.kind == "eave_beam") && std::none_of(beams.begin(), beams.end(), [&](const json& b) {
          const auto& ids = b.at("beams");
          return std::find(ids.begin(), ids.end(), json(p.id)) != ids.end();
        }))
      once(leftOut, std::string(p.kind == "eave_beam" ? "桁" : heldName(p.kind)) + "（" + (p.box.alongX() ? "Y " + num(p.box.cy(), 0) : "X " + num(p.box.cx(), 0)) + "）：「横架材の検討」で読めないので、吹上げの検定に入っていません");
  for (const auto& beam : beams) {
    const std::string kind = beam.value("kind", std::string());
    if (kind != "purlin" && kind != "ridge" && kind != "eave_beam") continue;
    const bool alongX = beam.value("axis", std::string("x")) == "x";
    const double line = beam.value("line_mm", 0.0), start = beam.value("start_mm", 0.0), end = beam.value("end_mm", 0.0), mid = (start + end) / 2;
    const Part* part = nullptr;
    for (const auto& p : reader.parts)
      if (p.id == beam.value("id", std::string())) part = &p;
    if (!part) continue;
    // The facets it holds: square to their fall, its top at their underside.
    double width = 0, across = 0, over = 0, steepest = 0;  // the roof it holds along the slope (m)
    const Facet* on = nullptr;
    double pullLine = 0, pullHigh = 0;  // N/m: what the rafters pull at it with the wind at the eave, at a 片流れ's high side (the lever in it)
    std::vector<std::string> missing = wind.missing;
    std::string deadText;
    double wr = 0;
    std::optional<Reach> edges;
    std::vector<const Facet*> holding;
    bool overIt = false;  // a slope that falls square to it is over it, read or not
    for (const Facet& f : reader.facets) {
      if (f.square && f.theta > 0.05 && alongX == (std::abs(f.gy) > 0.5)) {
        const double x = (alongX ? mid : line) + f.gx * 20, y = (alongX ? line : mid) + f.gy * 20;
        overIt = overIt || (f.roof->planeAt(x, y) == f.index && std::abs(f.plane().z(x, y) - part->box.z1) <= 400);
      }
      if (!f.square || f.theta <= 0.05 || alongX != (std::abs(f.gy) > 0.5)) continue;
      double x = alongX ? mid : line, y = alongX ? line : mid;
      if (f.roof->planeAt(x, y) != f.index) x += f.gx * 20, y += f.gy * 20;  // a 棟木: this side of the ridge
      if (f.roof->planeAt(x, y) != f.index || std::abs(f.plane().z(x, y) - part->box.z1) > 100) continue;
      const auto r = reader.reach(f, x, y, true);
      if (!r) continue;
      const auto held = reader.supports(f, f.u(x, y), *r);
      const double t = f.t(alongX ? mid : line, alongX ? line : mid), k = 1 / (1000 * f.cosine());
      std::size_t at = held.size();
      for (std::size_t j = 0; j < held.size(); ++j)
        if (std::abs(held[j].t - t) <= 60) at = j;
      if (at == held.size() || held.size() < 2) continue;
      const double below = at == 0 ? 0 : (held[at - 1].t - held[at].t) * k, above = at + 1 == held.size() ? 0 : (held[at].t - held[at + 1].t) * k;
      if (!on) {
        wr = deadOf(*f.roof, missing, deadText);
        edges = reader.reach(f, x, y, false);
        if (edges && f.gx + -f.gy < 0) edges = Reach{-edges->to, -edges->from, edges->openTo, edges->openFrom};  // along + X / + Y
      }
      if (!on || f.theta > steepest) on = &f;
      steepest = std::max(steepest, f.theta);
      width += (below + above) / 2;
      holding.push_back(&f);
      if (at == 0 && r->openTo) {
        const Loads2 l = loadsOn(wind, f.theta, wr);
        across = std::max(0.0, r->to - held[0].t) * k;
        if (across > 0.05) {
          pullLine = eaveForces(l.eave, l.inside, across, above).pull;
          width += across * (1 + across / (2 * above));  // the overhang, with its lever
        }
      }
      if (at + 1 == held.size() && r->openFrom && held[at].kind != "wall") {
        const Loads2 l = loadsOn(wind, f.theta, wr);
        over = std::max(0.0, held[at].t - r->from) * k;
        if (over > 0.05) {
          pullHigh = eaveForces(l.high, l.highIn, over, below).pull;
          width += over * (1 + over / (2 * below));
        }
      }
    }
    if (!on) {  // a 桁 along the gable, or no roof read over it
      if (kind != "eave_beam" || overIt) once(leftOut, beam.value("name", std::string()) + "（" + (alongX ? "Y " : "X ") + num(line, 0) + "）：上の屋根面と隣の受け材を読めないので、吹上げの検定に入っていません");
      continue;
    }
    const auto& spans = beam.at("spans");
    const std::string name = beam.value("name", std::string());
    Tally t;
    const Strength fb = beamStrength(timber, kind);
    const double b = beam.at("section").value("width_mm", 0.0), h = beam.at("section").value("depth_mm", 0.0);
    const double beta = numberIn(factorOf(input, kind.c_str()), "factor").value_or(1.0), z = b * h * h / 6 * beta, allow = fb.at(h) * 2 / 3;
    t.row = {{"id", part->id}, {"ids", beam.at("beams")}, {"kind", kind}, {"name", name}, {"roof", on->roof->id}, {"roof_name", on->roof->name}, {"theta", cut(on->theta, 2)},
             {"place", on->roof->name + "・" + (alongX ? "Y " : "X ") + num(line, 0) + "（" + (alongX ? "X " : "Y ") + num(start, 0) + "〜" + num(end, 0) + "）"}, {"section", num(b, 0) + "×" + num(h, 0)}, {"z_mm3", cut(z, 0)},
             {"factor", beta}, {"timber", fb.text}, {"allowable", allow > 0 ? json(cut(allow, 3)) : json(nullptr)}, {"width_mm", cut(width * 1000, 0)}, {"count", 1}};
    t.missing = missing;
    once(t.missing, fb.missing);
    if (spans.empty()) t.missing.push_back(name + "の支え（柱・束が 2 つ以上読めません）");
    double span = 0, outEnd = 0;
    if (!spans.empty()) {
      for (const auto& s : spans) span = std::max(span, s.value("span_mm", 0.0) / 1000);
      // a beam that stops at its last support holds none of the overhang
      const bool pastFrom = start < spans.front().value("from_mm", 0.0) - 80, pastTo = end > spans.back().value("to_mm", 0.0) + 80;
      if (edges && edges->openFrom && pastFrom) outEnd = std::max(outEnd, (spans.front().value("from_mm", 0.0) - edges->from) / 1000);
      if (edges && edges->openTo && pastTo) outEnd = std::max(outEnd, (edges->to - spans.back().value("to_mm", 0.0)) / 1000);
      if (outEnd < 0.05) outEnd = 0;
    }
    // structaudit2: out at the けらば the 桁 may have stopped at the wall: the rafters there hang on this one with all their 軒の出.
    double endWidth = width;
    if (outEnd > 0)
      for (const double place : {start + 10, end - 10}) {
        if (place > spans.front().value("from_mm", 0.0) - 80 && place < spans.back().value("to_mm", 0.0) + 80) continue;
        double sum = 0;
        for (const Facet* f : holding) {
          const double x = (alongX ? place : line) + f->gx * 20, y = (alongX ? line : place) + f->gy * 20;
          const auto r = reader.reach(*f, x, y, true);
          if (!r) continue;
          const auto held = reader.supports(*f, f->u(x, y), *r);
          const double t = f->t(alongX ? place : line, alongX ? line : place), k = 1 / (1000 * f->cosine());
          for (std::size_t j = 0; held.size() > 1 && j < held.size(); ++j) {
            if (std::abs(held[j].t - t) > 60) continue;
            const double below = j == 0 ? 0 : (held[j - 1].t - held[j].t) * k, above = j + 1 == held.size() ? 0 : (held[j].t - held[j + 1].t) * k;
            sum += (below + above) / 2;
            const double low = j == 0 && r->openTo ? std::max(0.0, r->to - held[j].t) * k : 0, high = j + 1 == held.size() && r->openFrom && held[j].kind != "wall" ? std::max(0.0, held[j].t - r->from) * k : 0;
            if (low > 0.05) sum += low * (1 + low / (2 * above));
            if (high > 0.05) sum += high * (1 + high / (2 * below));
            break;
          }
        }
        endWidth = std::max(endWidth, sum);
      }
    t.row.update({{"out_mm", cut(outEnd * 1000, 0)}, {"span_mm", cut(span * 1000, 0)},
                  {"text", "受ける幅 " + num(width, 3) + " m（勾配に沿って、隣の受け材までの半分ずつ" + (across > 0.05 || over > 0.05 ? "と、軒の出のてこの分" : "") + "）、けらばの出 " + num(outEnd * 1000, 0) + " mm" + (endWidth > width + 0.01 ? "（そこで受ける幅は、垂木の長い軒の出のてこも入れて " + num(endWidth, 3) + " m）" : std::string()) + "、支えの間 最大 " + num(span * 1000, 0) + " mm。Z＝" + num(z, 0) + " mm³" +
                               (beta != 1 ? "（欠き込み ×" + num(beta, 2) + "）" : std::string()) + "。" + deadText + "。" + (fb.text.empty() ? "材：未入力" : fb.text)}});
    if (t.missing.empty()) {
      const Loads2 l = loadsOn(wind, on->theta, wr);
      const EaveForces g = eaveForces(l.verge * endWidth, l.edge * width, outEnd, span);
      bend(t, "verge", outEnd > 0 ? "けらば" : "けたの向きの風",
           (outEnd > 0 ? "出 " + pressureText(wind, -1, true, l, on->theta, l.verge) + "、" : std::string()) + "内側 " + pressureText(wind, -1, false, l, on->theta, l.edge), g.outMoment, g.inMoment,
           "出の根元 " + num(g.outMoment, 1) + "、支えの間 " + num(g.inMoment, 1) + " N·m", z, allow);
      if (pullLine > 0) {
        const double m = pullLine * span * span / 8;
        bend(t, "eave", "軒の向きの風", "垂木が軒桁を持ち上げる力 " + num(pullLine, 1) + " N/m（軒の出 " + num(across, 3) + " m のてこを含む）", 0, m, "支えの間 " + num(m, 1) + " N·m", z, allow);
      }
      if (pullHigh > 0) {
        const double m = pullHigh * span * span / 8;
        bend(t, "high", "高い側の出", "垂木が桁を持ち上げる力 " + num(pullHigh, 1) + " N/m（高い側の出 " + num(over, 3) + " m のてこを含む）", 0, m, "支えの間 " + num(m, 1) + " N·m", z, allow);
      }
    }
    once(t.missing, notchLacks(input, kind.c_str(), name));  // after the cases: they are told all the same
    members.push_back(t.done());
  }

  // ---- 耐風梁: beams on an outer wall with no floor beside them
  json untoldBeams = json::array();  // on an outer wall, where the model has no floor to tell
  {
    std::vector<std::pair<double, std::string>> floors;
    for (int n = 1; n <= 9; ++n)
      for (const FloorLevel& level : document.settings().levels)
        if (level.basement != "yes" && levelNameOfFloor(level.name, std::to_string(n))) {
          floors.emplace_back(level.elevation, std::to_string(n) + "階");
          break;
        }
    std::sort(floors.begin(), floors.end());
    std::map<std::size_t, std::vector<construction::RoofFitLoop>> rooms;
    const auto inside = [&](std::size_t storey, double x, double y) {
      if (!rooms.count(storey)) {
        auto& list = rooms[storey];
        for (const auto& poly : Modeler::enclosedOutlines(document, floors[storey].first)) {
          construction::RoofFitLoop loop;
          for (const auto& p : poly) loop.push_back({p.X(), p.Y()});
          if (loop.size() >= 3) list.push_back(std::move(loop));
        }
      }
      return std::any_of(rooms[storey].begin(), rooms[storey].end(), [&](const auto& loop) { return inLoop(loop, x, y); });
    };
    struct Cover {
      double z;
      Box box;
      std::vector<std::vector<construction::RoofFitLoop>> slab;  // empty: a board
    };
    std::vector<Cover> covers;
    for (const auto& o : document.objects()) {
      const std::string kind = attr(o, document, "kind");
      if (kind != "floor_sheathing" && kind != "slab") continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      covers.push_back({b->z1, *b, {}});
      if (kind == "slab") topFaces(document.worldShape(o), covers.back().slab);
      if (kind == "slab" && covers.back().slab.empty()) covers.pop_back();
    }
    const bool boards = std::any_of(covers.begin(), covers.end(), [](const Cover& c) { return c.slab.empty(); });
    const auto floorAt = [&](double z, double x, double y) {
      return std::any_of(covers.begin(), covers.end(), [&](const Cover& c) {
        if (std::abs(c.z - z) > 300 || (boards && !c.slab.empty()) || x < c.box.x0 || x > c.box.x1 || y < c.box.y0 || y > c.box.y1) return false;
        return c.slab.empty() || std::any_of(c.slab.begin(), c.slab.end(), [&](const auto& face) {
          bool in = false;
          for (const auto& loop : face) in ^= inLoop(loop, x, y);
          return in;
        });
      });
    };
    std::set<std::string> untold;
    const json chosen = partOf(input, "wind_beams");
    for (const auto& beam : beams) {
      const std::string kind = beam.value("kind", std::string());
      if (kind != "rim_beam" && kind != "floor_beam" && kind != "beam" && kind != "girder") continue;
      const Part* part = nullptr;
      std::optional<bool> said;
      for (const auto& p : reader.parts)
        for (const auto& id : beam.at("beams"))
          if (p.id == id) {
            if (!part) part = &p;
            for (const std::string& key : {p.id, p.key})
              if (!key.empty() && chosen.contains(key)) said = chosen.at(key).get<bool>();
          }
      if (!part || (said && !*said)) continue;
      const bool alongX = beam.value("axis", std::string("x")) == "x";
      const double line = beam.value("line_mm", 0.0), top = part->box.z1;
      std::size_t storey = 0;  // the floor at its top
      for (std::size_t s = 1; s < floors.size(); ++s)
        if (std::abs(floors[s].first - top) <= 400) storey = s;
      const bool any = std::any_of(covers.begin(), covers.end(), [&](const Cover& c) { return std::abs(c.z - top) <= 300; });
      for (const auto& s : beam.at("spans")) {
        const double from = s.value("from_mm", 0.0), to = s.value("to_mm", 0.0);
        bool open = false, outer = false;
        if (storey)
          for (const double part3 : {0.25, 0.5, 0.75}) {
            const double at = from + (to - from) * part3;
            const auto place = [&](double off) { return std::make_pair(alongX ? at : line + off, alongX ? line + off : at); };
            const auto [x0, y0] = place(-400);
            const auto [x1, y1] = place(400);
            const bool a = inside(storey - 1, x0, y0) || inside(storey, x0, y0), c = inside(storey - 1, x1, y1) || inside(storey, x1, y1);
            if (a == c) continue;
            outer = true;
            if (any && !floorAt(top, a ? x0 : x1, a ? y0 : y1)) open = true;
          }
        if (outer && !any && !said) {
          untold.insert(floors[storey].second);
          untoldBeams.push_back({{"id", part->id}, {"ids", beam.at("beams")}, {"kind", kind}, {"name", beam.value("name", std::string())}, {"storey", floors[storey].second}, {"from_mm", from}, {"to_mm", to}, {"along_x", alongX}, {"line_mm", line}});
        }
        if (!said && !open) continue;
        const std::string name = beam.value("name", std::string());
        const Strength fb = beamStrength(timber, kind);
        const double b = beam.at("section").value("width_mm", 0.0), h = beam.at("section").value("depth_mm", 0.0), length = (to - from) / 1000;
        const double beta = numberIn(factorOf(input, "wind_beam"), "factor").value_or(1.0), zy = h * b * b / 6 * beta, zx = b * h * h / 6 * beta, side = fb.side * 2 / 3;
        Tally t;
        t.row = {{"id", part->id}, {"ids", beam.at("beams")}, {"kind", kind}, {"name", name}, {"chosen", said.has_value()},
                 {"place", (storey ? floors[storey].second + " " : std::string()) + (alongX ? "Y " : "X ") + num(line, 0) + "（" + (alongX ? "X " : "Y ") + num(from, 0) + "〜" + num(to, 0) + "）"},
                 {"section", num(b, 0) + "×" + num(h, 0)}, {"span_mm", cut(to - from, 0)}, {"zy_mm3", cut(zy, 0)}, {"zx_mm3", cut(zx, 0)}, {"factor", beta}, {"timber", fb.text},
                 {"allowable", side > 0 ? json(cut(side, 3)) : json(nullptr)}, {"from_mm", from}, {"to_mm", to}, {"along_x", alongX}, {"line_mm", line}, {"top_mm", top}, {"load_n_m", nullptr}, {"load_text", ""}};
        t.missing = wind.missing;
        once(t.missing, fb.missing);
        // Lane structmerge1: what is cut out of it is not asked for twice: 「耐風梁・外周の柱・横架材の軸力」 reads it from 「梁の欠き取り」. This
        // row's own ratio stays 未評価 until its factor is given, and the chapter does not wait for it.
        if (!numberIn(factorOf(input, "wind_beam"), "factor"))
          once(t.missing, "欠き取りの後の断面は、「梁の欠き取り」の入力から「耐風梁・外周の柱・横架材の軸力」の検定で見ます（この行の比も要る時だけ、「断面の残りの割合」を入れます）");
        std::vector<std::string> noLoad = wind.missing;  // why there is no load: all WindBeamCheck asks this row for
        if (storey) {  // lane windbeam1: the wind on it, N per m (the check with the real sideways span is WindBeamCheck.h's)
          const double up = ((storey + 1 < floors.size() ? floors[storey + 1].first : wind.ground + wind.eave * 1000) - floors[storey].first) / 1000, down = (floors[storey].first - floors[storey - 1].first) / 1000;
          t.row["load_height_mm"] = cut((std::max(up, 0.0) + down) * 500, 1);
          if (wind.known && wind.ground + wind.eave * 1000 > floors[storey].first) {  // (else the upper wall's height is missing, below: structaudit1)
            t.row["load_n_m"] = cut(wind.q * wind.increase * wind.wallCf * (std::max(up, 0.0) + down) / 2, 3);
            t.row["load_text"] = "w＝q " + num(wind.q, 1) + (wind.increase != 1 ? "×割増し " + num(wind.increase, 2) : std::string()) + "×Cf " + num(wind.wallCf, 1) + "×(上の階 " + num(std::max(up, 0.0), 3) + "＋下の階 " + num(down, 3) + ")/2＝" + num(wind.q * wind.increase * wind.wallCf * (std::max(up, 0.0) + down) / 2, 1) + " N/m";
          }
        }
        if (!storey) noLoad.push_back("上と下の階の高さ（梁の天端の高さに、2 階より上の床のレベルが見つかりません）"), t.missing.push_back(noLoad.back());
        const auto vertical = numberIn(s, "bending_ratio");
        if (!vertical) t.missing.push_back("鉛直の荷重による曲げ（「横架材の検討」で未評価：" + beam.value("reason", std::string("支えの間が読めません")) + "）");
        if (storey && wind.known && wind.ground + wind.eave * 1000 <= floors[storey].first) noLoad.push_back("上の階の壁の高さ（軒の高さ " + num(wind.eave, 2) + " m が、梁の階の床より低い）"), t.missing.push_back(noLoad.back());
        t.row["load_missing"] = noLoad;
        if (storey && wind.known && side > 0) {
          const double up = ((storey + 1 < floors.size() ? floors[storey + 1].first : wind.ground + wind.eave * 1000) - floors[storey].first) / 1000, down = (floors[storey].first - floors[storey - 1].first) / 1000;
          const double height = (std::max(up, 0.0) + down) / 2, cf = wind.wallCf, m = wind.q * wind.increase * cf * height * length * length / 8, stress = m * 1000 / zy, ratio = stress / side;
          // check_beams: σ / (1.1F/3); here against 2F/3, on the section the notch leaves.
          const double normal = vertical ? *vertical * 0.55 / beta : 0;
          json c = {{"case", "wind"}, {"label", "面外の風"}, {"height_mm", cut(height * 1000, 0)}, {"m_nm", cut(m, 2)}, {"stress", cut(stress, 3)}, {"allowable", cut(side, 3)}};
          c["text"] = "Mw＝" + num(wind.q, 1) + (wind.increase != 1 ? "×" + num(wind.increase, 2) : std::string()) + "×Cf " + num(cf, 1) + "×(" + num(std::max(up, 0.0), 3) + "＋" + num(down, 3) + ")/2×" + num(length, 3) + "²/8＝" + num(m, 1) + " N·m、σ＝Mw/Zy＝" + num(stress, 2) +
                      "、許容 " + num(side, 2) + " N/mm²、比 " + num(ratio, 2);
          t.take(std::move(c), ratio);
          if (vertical)
            t.take({{"case", "both"}, {"label", "面外の風＋鉛直"}, {"wind_ratio", cut(ratio, 3)}, {"vertical_ratio", cut(normal, 3)},
                    {"text", "風 " + num(ratio, 3) + "＋鉛直 " + num(normal, 3) + "（「横架材の検討」の長期の比 " + num(*vertical, 2) + "×(1.1/3)/(2/3)" + (beta != 1 ? "/" + num(beta, 2) : std::string()) + "）＝" + num(ratio + normal, 2)}},
                   ratio + normal);
        }
        t.row["text"] = std::string(said ? "人が選んだ梁。" : "外周で、内側に床の無い所（吹抜け・階段）に接する梁。") + "Zy＝せい×幅²/6＝" + num(zy, 0) + "、Zx＝幅×せい²/6＝" + num(zx, 0) + " mm³。" + (fb.text.empty() ? "材：未入力" : fb.text);
        windBeams.push_back(t.done());
      }
    }
    for (const auto& name : untold) {
      notes.push_back(name + "の床板・床がモデルに無いので、吹抜けに接する梁（耐風梁）を拾えません。入力の「耐風梁」で梁を選ぶと検定します");
      once(leftOut, notes.back());
    }
  }

  // ---- 屋根ふき材
  for (const auto& roof : reader.roofs) {
    std::vector<double> slopes;
    for (const Facet& f : reader.facets)
      if (f.roof == &roof && std::none_of(slopes.begin(), slopes.end(), [&](double t) { return std::abs(t - f.theta) < 0.05; })) slopes.push_back(f.theta);
    if (slopes.empty()) continue;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (const auto& p : roof.outline) x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
    const double shorter = std::min(x1 - x0, y1 - y0) / 1000, a = wind.h > 0 ? std::min({shorter, 2 * wind.h, 30.0}) : 0;
    const json all = partOf(partOf(input, "roofing"), "all"), own = partOf(partOf(input, "roofing"), roof.id.c_str());
    const json given = own.empty() ? all : own;
    const double qPeak = wind.qPeak * wind.increase;  // structaudit2: the person's 風圧力の割増し is on the roofing too
    const std::string qText = wind.increase != 1 ? num(wind.qPeak, 1) + "×割増し " + num(wind.increase, 2) : num(wind.qPeak, 1);
    for (const auto& [part, label] : roofingParts()) {
      double cpe = 0, theta = 0;
      bool has = false;
      for (const double s : slopes) {
        // 片流れ, and a 切妻 of 10 degrees or less (read as 片流れ), have no 棟の端.
        if (std::string(part) == "ridge_end" && (roof.kind == "shed" || s <= 10)) continue;
        if (const double v = roofingPeakCpe(part, s); !has || v < cpe) cpe = v, theta = s, has = true;
      }
      if (!has) continue;
      Tally t;
      const json parts = partOf(given, "parts");
      const auto strength = numberIn(parts, part) ? numberIn(parts, part) : numberIn(given, "n_m2");
      t.row = {{"id", roof.id}, {"roof", roof.id}, {"roof_name", roof.name}, {"kind", part}, {"name", label}, {"place", roof.name}, {"theta", cut(theta, 2)}, {"cpe", cut(cpe, 3)}, {"cpi", 0}, {"cf", cut(cpe, 3)},
               {"a_m", a > 0 ? json(cut(a, 3)) : json(nullptr)}, {"w_n_m2", wind.known ? json(cut(qPeak * cpe, 1)) : json(nullptr)}, {"allowable_n_m2", strength ? json(*strength) : json(nullptr)}};
      t.missing = wind.missing;
      const bool open = !wind.open.empty();  // lane structfig1: 表六 (the peak inside pressure) of an open building was not read
      if (open) t.missing.push_back("開放型の建物のピーク内圧係数（告示第1458号 第2項 表六。本文を読めていないので、開放型の屋根ふき材は未評価）"), t.row["cpi"] = nullptr, t.row["cf"] = nullptr, t.row["w_n_m2"] = nullptr;
      if (!strength) t.missing.push_back("屋根ふき材の短期の許容の引上げ荷重（" + roof.name + "・" + label + "。試験・製品の資料から）");
      std::string text = "ピーク外圧係数 " + num(cpe, 3) + "（θ＝" + num(theta, 1) + "°）" + (open ? std::string("。開放型のピーク内圧係数は未収録") : std::string("−ピーク内圧係数 0（閉鎖型）"));
      if (wind.known && !open) text += "。W＝" + qText + "×" + num(-cpe, 3) + "＝" + num(qPeak * -cpe, 1) + " N/㎡（引きはがす向き）、a'＝" + num(a, 2) + " m（0.1a'＝" + num(a * 0.1, 2) + "、0.3a'＝" + num(a * 0.3, 2) + " m）";
      if (wind.known && !open && theta >= 10 && std::string(part) == "general") {
        const double cp = theta <= 30 ? between(theta, 10, 0, 30, 0.2) : theta <= 45 ? between(theta, 30, 0.2, 45, 0.4) : between(std::min(theta, 90.0), 45, 0.4, 90, 0.8);
        const auto [peakLow, peakHigh] = peakGust(wind.r->id);
        const double g = wind.h <= 5 ? peakLow : wind.h >= 40 ? peakHigh : between(wind.h, 5, peakLow, 40, peakHigh);
        t.row["press_n_m2"] = cut(qPeak * (cp * g + 0.5), 1);
        text += "。押す向き：" + num(cp, 3) + "×Gpe " + num(g, 2) + "＋0.5 で " + num(qPeak * (cp * g + 0.5), 1) + " N/㎡（値だけ。検定しない）";
      }
      if (strength) text += "。許容 " + num(*strength, 0) + " N/㎡（出典：" + stringIn(given, "source") + "）";
      t.row["text"] = text;
      if (wind.known && strength && !open) t.take({{"case", "peak"}, {"label", "吹上げ"}, {"text", num(qPeak * -cpe, 1) + "/" + num(*strength, 0) + "＝" + num(qPeak * -cpe / *strength, 2)}}, qPeak * -cpe / *strength);
      roofing.push_back(t.done());
    }
    if (roof.kind == "hip") once(notes, "寄棟は告示第1454号・第1458号の図に無いので、切妻の値を面ごとの勾配で使いました（国総研資料・建築研究資料 第142号 第2章の提案と同じ数値。部位は隅棟の線にも付きます）");
  }
  if (reader.roofs.empty()) notes.push_back("読める屋根がありません（屋根ツールで描いた切妻・寄棟・片流れを読みます）");
  for (const auto& o : document.objects()) {
    if (attr(o, document, "kind") != "roof" || o.isContainer() || std::any_of(reader.roofs.begin(), reader.roofs.end(), [&](const RoofFit& r) { return r.id == o.id; })) continue;
    once(notes, "形を手で変えた・傾けた屋根などで、面を読めない屋根：" + (o.name.empty() ? o.id : o.name) + "（この屋根は入っていません）");
    once(leftOut, notes.back());
  }

  const CladdingScope cladding = claddingScope(wind.height);  // lane structfig1: 告示1458号 第1項
  notes.push_back(cladding.text);
  if (cladding.status == "applies") once(leftOut, cladding.text);
  json out = {{"notice", "参考値です。構造計算書ではなく、適合・合格の判定ではありません"}, {"input", input}, {"notes", notes}};
  out["cladding"] = {{"status", cladding.status}, {"text", cladding.text}};
  out["input"]["wind"] = partOf(outlineOf(document), kWindKey);
  const auto value = [&](double v, int digits) { return wind.known ? json(cut(v, digits)) : json(nullptr); };
  out["wind"] = {{"h_m", wind.h > 0 ? json(cut(wind.h, 3)) : json(nullptr)}, {"height_m", cut(wind.height, 3)}, {"eave_m", cut(wind.eave, 3)}, {"v0", wind.v0 > 0 ? json(wind.v0) : json(nullptr)}, {"er", value(wind.er, 4)}, {"gf", value(wind.gf, 3)},
                 {"q_n_m2", value(wind.q, 1)}, {"kz", value(wind.kz, 4)}, {"soffit_cpe", value(wind.soffit, 3)}, {"qp_n_m2", value(wind.qPeak, 1)}, {"increase", wind.increase}, {"missing", wind.missing},
                 {"text", wind.known ? wind.text : std::string("未評価（足りない入力 ") + std::to_string(wind.missing.size()) + " 件）"}};
  std::vector<std::string> missing;
  for (const auto& [name, list] : {std::pair<const char*, const json*>{"members", &members}, {"joints", &joints}, {"wind_beams", &windBeams}, {"roofing", &roofing}}) {
    std::map<std::string, int> n;
    for (const auto& row : *list) {
      ++n[row.at("status").get<std::string>()];
      if (list == &windBeams) continue;  // lane structmerge1: the wind_beams chapter's to ask (it checks them all, with their notches)
      for (const auto& m : row.at("missing")) once(missing, m.get<std::string>());
    }
    out["counts"][name] = {{"within", n["within"]}, {"over", n["over"]}, {"not_evaluated", n["not_evaluated"]}};
    out[name] = *list;
  }
  for (const auto& text : leftOut) once(missing, text);
  out["missing"] = missing;
  out["untold_wind_beams"] = untoldBeams;
  out["assumptions"] = json::array(
      {"吹上げの力 w＝q×(−Cpe＋軒下の分)−WR×cosθ。内圧は、閉鎖型は 0（0 と −0.2 のうち、吹上げが大きい方）、風上開放は 0.6、風下開放は −0.4 を、壁より内側の屋根に掛けます（軒の出は軒下の分）。屋根の重さ WR は、屋根面 1 ㎡ の令第84条の値か入力の値だけで、もや・天井・断熱材・太陽光パネルは引いていません（吹上げに厳しい側）",
       "軒の下の面は告示に係数が無いので、すぐ下の風上の壁と同じ 0.8kz としました（国総研資料・建築研究資料 第142号 第2章：軒裏の外圧係数は、その直下の壁とほぼ同じという実験）。軒の上の面は表三の負の係数、けらばと、けたの向きの風は表二の −1.0、片流れの高い側は表三の風下面 −0.5",
       "垂木は、軒の出を片持ち、支えの間を単純梁と見ました（続いている材の助けは入れていません）。「軒先とけらばの角」は、けらばの出の中の垂木の軒の出で、けらばと同じ力（−1.0 と 0.8kz）を片持ちで受けると見ました。破風板・野地板・広小舞の助けは入れていません。軒桁との接合は、軒の出のてこの分を足しています。垂木・母屋・棟木の間隔は、いちばん広い所を使います",
       "軒桁・母屋・棟木は、隣の受け材までの半分ずつの屋根を受け、けらばの出を片持ち、支えの間を単純梁と見ました。軒桁は軒の出のてこの分も受けます。けらばの出で軒桁が壁の所で止まる時は、そこの垂木が軒の出ごと母屋にぶら下がるので、けらばの出の根元の曲げはその分も入れます。壁より外へ出ていない材は、けらばの出 0 です。隅木・谷木・登り梁は見ていません",
       "垂木の並列材の割増し（告示第1452号ただし書）は、条件を満たすと人が選んだ時だけ使います（選ばない間は 1 倍）。製材の目視等級区分・無等級材に 1.15（面材を張る時は 1.25）、機械等級区分は面材を張る時だけ 1.15",
       "欠き込みは、入力の「断面の残りの割合」が無ければ引いていません",
       "下向きの力（固定荷重・雪・風が押す向き）は、ここでは見ていません。軒先と垂木に積もる雪、垂木のせん断とたわみも見ていません",
       "耐風梁の風力係数 1.0 は、告示第1454号の閉鎖型（風上の壁 0.8kz、kz ≦ 1、内圧 −0.2）のいちばん大きい値です。開放型を選んだ時は、風下開放 0.8＋0.4＝1.2、風上開放は風と平行な壁の 0.7＋0.6＝1.3 を使います。上の階と下の階の壁の高さの半分ずつを受け、柱の間を単純梁と見た簡単な見方です（横に本当に留まる所の間・欠き取り・軸力・たわみは「耐風梁・外周の柱・横架材の軸力」で見ます。計算書に載るのもそちら）。風と鉛直の比を足す式は法令の本文に無く、2 方向の曲げの応力度を、許容応力度に対する割合で足す形です（材料力学）",
       "風圧力の割増し（入力）は、部材・接合部・耐風梁と屋根ふき材の全部に掛けます。屋根ふき材の部位の位置は告示第1458号 表三の図によります。部位ごとに留め付けが違う時は、許容の値も部位ごとに入れます。軒の下から屋根材を押す力と、瓦などの留め付けの仕様（昭和46年建設省告示第109号）は見ていません"});
  out["basis"] = json::array(
      {"建築基準法施行令 第82条の4・第87条・第89条（https://laws.e-gov.go.jp/law/325CO0000000338 、2026-12-24 に確認）",
       "平成12年建設省告示第1454号 第一（Er・Gf）・第三（表一〜表三）：建築研究所が載せた全文 https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf 、令和2年国土交通省告示第1437号 https://www.mlit.go.jp/common/001381085.pdf",
       "平成12年建設省告示第1458号 第1項・第2項：同じ全文（p.174〜176）。表三・表六と図は、その全文が省いているので建設省の案 https://www.mlit.go.jp/jutakukentiku/build/s20000523/n038.pdf の数値です（官報とは突き合わせていません）",
       "平成12年建設省告示第1452号（並列材のただし書） https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf",
       "寄棟と軒裏：国総研資料・建築研究資料 第142号 第2章 https://www.kenken.go.jp/japanese/contents/publications/data/142/04.pdf"});
  return out.dump();
}

}  // namespace sbr::doc
