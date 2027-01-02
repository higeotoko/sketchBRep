// Lane structdraw (docs/lanes/structdraw.md, the drafting review of the structure's drawings A-1・A-2・A-4): the posts and
// marks a framing plan (伏図) draws besides its own members, as precut and permit framing plans draw them (製図の慣行):
// - the 基礎・土台伏図 (A-1): the columns standing on the sills (管柱 a crossed square, 通し柱 in its ring), so the anchor
//   bolts at the bearing walls' ends can be read against them; and the hold-down anchor bolts (◎ beside the column) at the
//   first-storey columns whose foot the N value calculation gives an 引き寄せ金物 ((へ)〜(ぬ), 告示1460号 表三).
// - the 2階床伏図 (A-2): the columns of the storey below (管柱 crossed, 通し柱 ringed) under the beams, with the 上階柱 the
//   lane posts drew, so where the beams are carried reads on the plan.
// - every framing plan's joints (A-4, jointTick): a short line across the member at the joint with a small solid ▼ just
//   outside it pointing at it, on the member (the big ▽ beside the member floated in the bays).
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <BRepAdaptor_Surface.hxx>
#include <BRepBndLib.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "sbr/FrameLine.h"  // lane outerface1: by the line a timber belongs to
#include "sbr/ConstructionWall.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/FoundationDeep.h"  // lane refbuild6
#include "sbr/doc/LoweredFloor.h"  // lane upperfloor1
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofParts.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/EarthFloor.h"  // lane workset2
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SiteFit.h"

namespace sbr::draw::detail {
namespace {

std::string attribute(const doc::Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}

bool inScope(const doc::Document& document, const ViewSpec& spec, const doc::Object& o) {
  if (!spec.includeHidden && !document.isVisible(o.id)) return false;
  return spec.within.empty() || o.id == spec.within || document.isAncestor(spec.within, o.id);
}

struct Box3 {
  double x0, y0, z0, x1, y1, z1;
};
std::optional<Box3> boxOf(const doc::Document& document, const doc::Object& o) {
  if (o.shape.IsNull()) return std::nullopt;
  const Bnd_Box b = construction::lineBounds(document, o);
  if (b.IsVoid()) return std::nullopt;
  Box3 r{};
  b.Get(r.x0, r.y0, r.z0, r.x1, r.y1, r.z1);
  return r;
}

// Lane workset2 (例題J・K: 「床の全面に張る」 over the earth floor and the open well): where the boards stop.
std::string openFloorWords(const doc::Document& document, const std::string& preset) {
  std::string words;
  if (preset == "first_floor") {
    if (!doc::earthFloorsIn(document).empty()) words = "土間";
  } else {
    bool stair = false, open = false;
    for (const doc::FloorHole& h : doc::floorHoles(document, preset)) (h.stair ? stair : open) = true;
    words = stair && open ? "階段・吹抜けの開口" : stair ? "階段の開口" : open ? "床の開口" : "";
  }
  return words.empty() ? words : "（" + words + "は除く）";
}

Item segment(const gp_Pnt2d& a, const gp_Pnt2d& b, Pen pen = Pen::Visible) {
  Item i;
  i.kind = Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}

[[maybe_unused]] Item ringAt(const gp_Pnt2d& c, double r, bool fill = false) {
  Item i;
  i.kind = fill ? Item::Kind::Fill : Item::Kind::Polyline;
  i.pen = Pen::Visible;
  i.closed = true;
  for (int k = 0; k < 24; ++k) i.points.push_back(c.Translated(gp_Vec2d(r * std::cos(k * M_PI / 12), r * std::sin(k * M_PI / 12))));
  return i;
}

// A column's symbol on a framing plan at height z, as the S3 example (日本住宅・木材技術センター「確認申請図書の作成例
// （構造図）」 pp.1-4) draws them: the 1階 / this storey's column a square (Box), a column of the storey below a cross (Cross),
// one of the storey above a double square (Upper), where a column below and above meet the crossed square (Both); a through
// column's square in a large ring (larger than the 小屋束's small ring). Nothing filled (官庁営繕 作成基準 p.5).
// Lane drawfix 2026-12-20 (S3 p.4 小屋伏図の凡例「× 下階柱」「○ 通し柱」「○ 小屋束」): on a 小屋伏図 (`roofPlan`) nothing
// stands over the 桁: every column there is one of the storey below (×), a through column its × in the large ring, no □.
// A 小屋束 standing over a column is drawn over its mark (S3 p.4 draws the ○ over the × where they meet).
enum class ColumnStyle { Box, Cross, Upper, Both };
void columnSymbol(View& view, const gp_Trsf& toLocal, const Box3& b, double z, bool through, ColumnStyle style, double paper,
                  bool roofPlan, double ringRadius) {
  const auto uv = [&](double x, double y) {
    const gp_Pnt l = gp_Pnt(x, y, z).Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  const gp_Pnt2d c00 = uv(b.x0, b.y0), c10 = uv(b.x1, b.y0), c11 = uv(b.x1, b.y1), c01 = uv(b.x0, b.y1);
  // a through column is below and above: its □ (in its ring); not on a 小屋伏図, where it ends under the 桁 (S3 p.4)
  if (through && style == ColumnStyle::Cross && !roofPlan) style = ColumnStyle::Both;
  if (style != ColumnStyle::Cross)
    for (const auto& [p, q] : {std::pair{c00, c10}, std::pair{c10, c11}, std::pair{c11, c01}, std::pair{c01, c00}})
      view.items.push_back(segment(p, q));
  if (style == ColumnStyle::Cross || style == ColumnStyle::Both) {
    view.items.push_back(segment(c00, c11));
    view.items.push_back(segment(c01, c10));
  }
  if (style == ColumnStyle::Upper) {  // the second square, 0.4 mm out
    const double g = 0.4 * paper;
    const gp_Pnt2d m((c00.X() + c11.X()) / 2, (c00.Y() + c11.Y()) / 2);
    const double hx = std::abs(c11.X() - c00.X()) / 2 + g, hy = std::abs(c11.Y() - c00.Y()) / 2 + g;
    Item outer;
    outer.kind = Item::Kind::Polyline;
    outer.pen = Pen::Visible;
    outer.closed = true;
    outer.points = {gp_Pnt2d(m.X() - hx, m.Y() - hy), gp_Pnt2d(m.X() + hx, m.Y() - hy), gp_Pnt2d(m.X() + hx, m.Y() + hy),
                    gp_Pnt2d(m.X() - hx, m.Y() + hy)};
    view.items.push_back(std::move(outer));
  }
  {
    const double g = style == ColumnStyle::Upper ? 0.4 * paper : 0.0;
    const auto [x0, x1] = std::minmax({c00.X(), c10.X(), c11.X(), c01.X()});
    const auto [y0, y1] = std::minmax({c00.Y(), c10.Y(), c11.Y(), c01.Y()});
    view.markBoxes.push_back({gp_Pnt2d(x0 - g, y0 - g), gp_Pnt2d(x1 + g, y1 + g)});
  }
  view.symbols.insert(style == ColumnStyle::Box ? "frame_column" : style == ColumnStyle::Cross ? "lower_column"
                      : style == ColumnStyle::Upper ? "upper_column_box" : "column_both");
  if (!through) return;
  throughRing(view, uv((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2), ringRadius, paper);  // lane symscale: one size for all
  view.symbols.insert(roofPlan ? "frame_through_below" : "frame_through");
}

// C-4 (製図の慣行): a 小屋伏図 / 下屋伏図 reads the roof it carries: each roof plane's fall (an arrow down the slope) and pitch
// (「4/10」), the eaves' and the ridges' lines (破線), and the columns under its beams (the storey's 管柱 ⊠, 通し柱 ○). A
// frame of 登り梁 has these from its own marks (DrawingSlopedBeams.cpp).
void addRoofPlanMarks(const doc::Document& document, const ViewSpec& spec, View& view) {
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt l = p.Transformed(toLocal);
    return gp_Pnt2d(l.X(), l.Y());
  };
  // The beams' zone: the 下屋 (roof_zone lower) apart from the main roof.
  const auto inZone = [&](const doc::Object& o) {
    if (spec.roofZone.empty()) return true;
    return (attribute(o, "roof_zone") == "lower") == (spec.roofZone == "lower");
  };
  std::vector<Box3> beams;
  for (const doc::Object& o : document.objects()) {
    const std::string k = attribute(o, "kind");
    if ((k != "eave_beam" && k != "roof_beam") || !inScope(document, spec, o) || !inZone(o)) continue;
    // the split 小屋伏図 (roofFramingSheets): only the sheet that draws these beams
    if (!spec.roles.empty() && (std::find(spec.roles.begin(), spec.roles.end(), k) != spec.roles.end()) == spec.withoutRoles) continue;
    if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
    if (const auto b = boxOf(document, o)) beams.push_back(*b);
  }
  if (beams.empty()) return;
  double beamLow = 1e300, beamHigh = -1e300;
  for (const Box3& b : beams) beamLow = std::min(beamLow, b.z0), beamHigh = std::max(beamHigh, b.z1);
  // the columns under the beams (their tops at a beam's underside, their middle under it); a 登り梁 frame's are drawn by
  // its own marks (DrawingSlopedBeams.cpp columnsUnder)
  // Lane drawcheck (例題N's 下屋伏図): a 登り梁 frame of this zone (its 登り梁 in it), not the house's: the legend's mark
  // "sloped_beam" is on every 小屋伏図 of a house with 登り梁, and the 下屋 of 例題N (a 和小屋 under the 登り梁's roof)
  // was left with no fall and no pitch.
  bool slopedFrame = false;
  for (const doc::Object& o : document.objects())
    if (attribute(o, "kind") == "sloped_beam" && inScope(document, spec, o) && inZone(o)) {
      slopedFrame = true;
      break;
    }
  for (const doc::Object& o : document.objects()) {
    if (slopedFrame) break;
    const std::string kind = attribute(o, "kind");
    if ((kind != "column" && kind != "through_column") || !inScope(document, spec, o)) continue;
    const auto c = boxOf(document, o);
    if (!c) continue;
    const double cx = (c->x0 + c->x1) / 2, cy = (c->y0 + c->y1) / 2;
    bool under = false;
    for (const Box3& b : beams)
      under = under || (cx >= b.x0 - 1 && cx <= b.x1 + 1 && cy >= b.y0 - 1 && cy <= b.y1 + 1 && std::abs(c->z1 - b.z0) < 60.0);
    if (under)
      columnSymbol(view, toLocal, *c, c->z1, kind == "through_column", ColumnStyle::Cross, paper, true, throughRingRadius(document, paper));
  }
  if (slopedFrame) return;  // the 登り梁's own marks say the roof
  // the roofs over these beams: their upper faces' falls and pitches, their eaves' and ridges' lines
  int planes = 0;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "roof" || o.shape.IsNull() || !document.isVisible(o.id)) continue;
    const auto rb = boxOf(document, o);
    if (!rb || rb->z0 > beamHigh + 1500.0 || rb->z1 < beamLow) continue;  // not over these beams
    bool over = false;
    for (const Box3& b : beams) over = over || (b.x1 > rb->x0 && b.x0 < rb->x1 && b.y1 > rb->y0 && b.y0 < rb->y1 && b.z1 <= rb->z1);
    if (!over) continue;
    const TopoDS_Shape shape = document.worldShape(o);
    for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) {
      const TopoDS_Face face = TopoDS::Face(f.Current());
      BRepAdaptor_Surface s(face);
      if (s.GetType() != GeomAbs_Plane) continue;
      gp_Dir n = s.Plane().Axis().Direction();
      if (face.Orientation() == TopAbs_REVERSED) n.Reverse();
      if (n.Z() < 0.05 || n.Z() > 0.999) continue;  // not an upper sloping face
      if (doc::roofOpeningSide(o, face, document.worldTransform(o))) continue;  // docs/lanes/roofparts1.md
      Bnd_Box fb;
      BRepBndLib::Add(face, fb);
      if (fb.IsVoid()) continue;
      double x0, y0, z0, x1, y1, z1;
      fb.Get(x0, y0, z0, x1, y1, z1);
      // the eaves (the face's lowest edges) and the ridge (its highest), dashed
      for (TopExp_Explorer e(face, TopAbs_EDGE); e.More(); e.Next()) {
        TopoDS_Vertex v0, v1;
        TopExp::Vertices(TopoDS::Edge(e.Current()), v0, v1);
        if (v0.IsNull() || v1.IsNull()) continue;
        const gp_Pnt p = BRep_Tool::Pnt(v0), q = BRep_Tool::Pnt(v1);
        const bool eave = std::abs(p.Z() - z0) < 1.0 && std::abs(q.Z() - z0) < 1.0;
        const bool ridge = std::abs(p.Z() - z1) < 1.0 && std::abs(q.Z() - z1) < 1.0;
        if ((eave || ridge) && p.Distance(q) > 1.0) view.items.push_back(segment(uv(p), uv(q), Pen::Hidden));
      }
      // the fall: an arrow down the slope from the face's middle, its pitch by it. Lane persona3a (K-13): the upper face's
      // normal leans the way the face falls (it was taken the other way: the arrows pointed up the slope).
      const gp_Vec2d fall(n.X(), n.Y());
      if (fall.Magnitude() < 1e-9) continue;
      gp_Vec2d d = fall.Normalized();
      const gp_Pnt mid((x0 + x1) / 2, (y0 + y1) / 2, z1);
      const gp_Pnt2d c = uv(mid);
      // the direction on the sheet
      const gp_Pnt2d ahead = uv(gp_Pnt(mid.X() + d.X(), mid.Y() + d.Y(), mid.Z()));
      gp_Vec2d dir(c, ahead);
      if (dir.Magnitude() < 1e-9) continue;
      dir.Normalize();
      const double len = 8.0 * paper, head = 1.2 * paper;
      const gp_Pnt2d tail = c.Translated(-dir * (len / 2)), tip = c.Translated(dir * (len / 2));
      view.items.push_back(segment(tail, tip));
      const gp_Vec2d side(-dir.Y(), dir.X());
      Item arrow;
      arrow.kind = Item::Kind::Polyline;  // open (官庁営繕 作成基準 p.5)
      arrow.pen = Pen::Visible;
      arrow.closed = true;
      arrow.points = {tip, tip.Translated(-dir * head + side * (head * 0.4)), tip.Translated(-dir * head - side * (head * 0.4))};
      view.items.push_back(std::move(arrow));
      const double pitch = std::hypot(n.X(), n.Y()) / n.Z() * 10.0;
      char words[32];
      std::snprintf(words, sizeof words, "%g/10", std::round(pitch * 10.0) / 10.0);
      view.bracingMarks.push_back(View::BracingMark::led(c.Translated(side * (2.0 * paper)), c, words, 2.5));
      ++planes;
    }
  }
  if (planes > 0) view.symbols.insert("roof_fall");
}

bool holdDownMark(const std::string& mark) {
  for (const char* m : {"(へ)", "(と)", "(ち)", "(り)", "(ぬ)"})
    if (mark == m) return true;
  return false;
}

}  // namespace

double throughRingRadius(const doc::Document& document, double paper) {
  double radius = 1.5 * paper;
  for (const doc::Object& o : document.objects()) {
    if (attribute(o, "kind") != "through_column" || o.shape.IsNull()) continue;
    if (const auto b = boxOf(document, o)) radius = std::max(radius, 0.5 * std::hypot(b->x1 - b->x0, b->y1 - b->y0) * 1.3);
  }
  return radius;
}

void throughRing(View& view, const gp_Pnt2d& centre, double radius, double paper) {
  Item ring;
  ring.kind = Item::Kind::Arc;
  ring.pen = Pen::Visible;
  ring.centre = centre;
  ring.radius = radius;
  ring.start = 0;
  ring.sweep = 2 * M_PI;
  view.items.push_back(std::move(ring));
  double& noted = view.symbolSizes["through_ring"];
  noted = std::max(noted, radius / paper);
}

std::vector<HoldDown> holdDownColumns(const doc::Document& document, bool* evaluated) {
  std::vector<HoldDown> out;
  if (evaluated) *evaluated = false;
  const auto made = construction::columnNValues(document);
  if (!made) return out;
  const nlohmann::json n = nlohmann::json::parse(*made, nullptr, false);
  if (!n.is_object()) return out;
  if (evaluated) *evaluated = n.value("evaluated", 0) > 0;
  // Lane houses3 (家 D-1): the first storey by the storey the N value was worked out for (the frame's), not by reading the
  // 壁量計算's floor id: any word may be one, and with 「1F」「2F」 the second storey was taken for the first, so the
  // 基礎・土台伏図 said no 引き寄せ金物 is needed where four HD-B20 are.
  for (const auto& c : n.value("columns", nlohmann::json::array())) {
    if (!c.contains("at")) continue;
    const std::string floor = c.value("floor_id", std::string());
    HoldDown h;
    h.x = c.at("at").at(0).get<double>();
    h.y = c.at("at").at(1).get<double>();
    h.floorId = floor;
    h.firstStorey = c.value("storey", 0) == 1;
    if (c.value("status", std::string()) != "evaluated") {  // lane codereview4: told, not left out
      h.open = true;
      out.push_back(h);
      continue;
    }
    h.foot = holdDownMark(c.value("foot", std::string()));
    h.head = holdDownMark(c.value("head", std::string()));
    h.mark = c.value("joint", std::string());
    if (h.foot || h.head) out.push_back(h);
  }
  return out;
}

std::string openHoldDownWords(const doc::Document& document, const std::vector<HoldDown>& columns) {
  int count = 0;
  std::string places;
  for (const HoldDown& h : columns) {
    if (!h.open || !h.firstStorey) continue;
    if (++count <= 8) places += (places.empty() ? "" : "、") + doc::gridPlace(document, gp_Pnt(h.x, h.y, 0));
  }
  if (count == 0) return {};
  return "N値が 5.6 を超えるか未評価の 1階の柱 " + std::to_string(count) + " 本（" + places + (count > 8 ? " ほか" : "") + "）";
}

void jointTick(View& view, const gp_Pnt2d& c, const gp_Vec2d& along, double halfWidth, double paper) {
  gp_Vec2d a = along;
  if (a.Magnitude() < 1e-9) return;
  a.Normalize();
  const gp_Vec2d across(-a.Y(), a.X());
  const double reach = halfWidth + 0.6 * paper;
  view.items.push_back(segment(c.Translated(-across * reach), c.Translated(across * reach)));
  // the small solid ▼ just outside the member on one side, its tip at the line's end
  const gp_Pnt2d tip = c.Translated(across * reach);
  const double s = 0.5 * paper;
  Item flag;
  flag.kind = Item::Kind::Polyline;  // open (官庁営繕 作成基準 p.5: no fills; S3 凡例「継手」 ▽)
  flag.pen = Pen::Visible;
  flag.closed = true;
  flag.points = {tip, tip.Translated(across * (2 * s) + a * s), tip.Translated(across * (2 * s) - a * s)};
  view.items.push_back(std::move(flag));
}

// base499 (drawreview7: a stair's edge beam 332 mm off X8, G05 of 例題G 133 mm, with no dimension on any sheet): a beam that lies on no
// grid line nor halfway between two is given its distance from the nearest one, at its middle, once for a line.
void offGridBeamDimensions(const doc::Document& document, const ViewSpec& spec, View& view) {
  gp_Trsf local;
  local.SetTransformation(spec.frame);
  std::set<std::pair<int, long>> told;
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "floor_beam" && kind != "rim_beam") || !inScope(document, spec, o)) continue;
    if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
    const auto b = boxOf(document, o);
    if (!b) continue;
    const gp_Pnt p = gp_Pnt(b->x0, b->y0, b->z1).Transformed(local), q = gp_Pnt(b->x1, b->y1, b->z1).Transformed(local);
    const double w = std::abs(q.X() - p.X()), h = std::abs(q.Y() - p.Y());
    if (std::min(w, h) > 200.0 || std::max(w, h) < 400.0) continue;  // askew, or no beam's length
    const bool alongU = w > h;
    const gp_Pnt2d mid((p.X() + q.X()) / 2, (p.Y() + q.Y()) / 2);
    const double at = alongU ? mid.Y() : mid.X();
    std::vector<double> lines;
    for (const GridMark& g : view.grids)
      if (g.inPlan && (alongU ? std::abs(g.direction.Y()) : std::abs(g.direction.X())) < 1e-6) lines.push_back(alongU ? g.point.Y() : g.point.X());
    std::sort(lines.begin(), lines.end());
    if (lines.empty()) continue;
    double nearest = lines.front();
    bool halfway = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
      if (std::abs(lines[i] - at) < std::abs(nearest - at)) nearest = lines[i];
      if (i > 0) halfway = halfway || std::abs((lines[i - 1] + lines[i]) / 2 - at) < 5.0;
    }
    const double off = std::abs(at - nearest);
    if (halfway || off < 5.0 || !told.insert({alongU ? 1 : 0, std::lround(at)}).second) continue;
    const gp_Pnt2d a = alongU ? gp_Pnt2d(mid.X(), nearest) : gp_Pnt2d(nearest, mid.Y());
    view.dimensions.push_back({a, mid, gp_Vec2d(0, 0), std::to_string(std::lround(off))});
  }
}

void addStructureColumnMarks(const doc::Document& document, const ViewSpec& spec, View& view) {
  if (spec.kind != ViewKind::Plan || spec.pilePlan) return;
  const std::string& preset = spec.framingPreset;
  if (preset == "first_floor" || preset == "second_floor") {
    // A-3 (the owner's answer 2026-12-17, 製図の慣行): a permit's 床伏図 does not draw the sheathing's layout (割付); it says
    // its specification once: the kind (構造・材料の入力), the thickness (the frame's sheets), the nails and their spacing
    // (構造の仕様) - what the 床倍率 is read from. What is not given is said 未入力, never guessed.
    gp_Trsf local;
    local.SetTransformation(spec.frame);
    std::set<long> thick;
    for (const doc::Object& o : document.objects()) {
      if (attribute(o, "kind") != "floor_sheathing" || !inScope(document, spec, o)) continue;
      if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
      if (const auto b = boxOf(document, o)) thick.insert(std::lround(b->z1 - b->z0));
    }
    // the joists, dashed and thin (S3 の凡例「根太」): their outlines at their tops
    int joists = 0;
    for (const doc::Object& o : document.objects()) {
      if (attribute(o, "kind") != "joist" || !inScope(document, spec, o)) continue;
      if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
      const auto b = boxOf(document, o);
      if (!b) continue;
      const auto uv = [&](double x, double y) {
        const gp_Pnt l = gp_Pnt(x, y, b->z1).Transformed(local);
        return gp_Pnt2d(l.X(), l.Y());
      };
      Item box;
      box.kind = Item::Kind::Polyline;
      box.pen = Pen::Visible;  // lane plainframe1: on the 大引 and the beams: thin and solid (they were dashed, the 大引 solid)
      box.width = kThinMember;
      box.closed = true;
      box.points = {uv(b->x0, b->y0), uv(b->x1, b->y0), uv(b->x1, b->y1), uv(b->x0, b->y1)};
      view.items.push_back(std::move(box));
      ++joists;
    }
    if (joists > 0) view.symbols.insert("joist_thin");
    if (preset == "second_floor") {  // lane upperfloor1: the floor's plane is cut at the step, never "enough" here
      std::string low;
      for (const auto& f : doc::loweredFloorsIn(document))
        if (f.upper()) low += (low.empty() ? "「" : "・「") + f.name + "」（FL-" + std::to_string(std::lround(f.drop)) + "、" + doc::loweredFloorWay(f.method) + "）";
      if (!low.empty()) view.calculationNotes.push_back("要確認：床を下げた室" + low + "の周りで、床の水平構面が段差で切れます。床の固さと段差の納まりは未評価。");
    }
    if (!thick.empty()) {
      std::string kind;
      for (const auto& m : doc::Modeler::structuralMaterialsOf(document))
        if (m.role == "floor_sheathing") kind = m.material + (m.grade.empty() ? "" : " " + m.grade);
      std::string t;
      for (const long v : thick) t += (t.empty() ? "" : "・") + std::to_string(v);
      const std::string nails = doc::structuralSpecsOf(document).floorNailing;
      view.calculationNotes.push_back("床下地合板：" + (kind.empty() ? std::string("種類 未定") : kind) + " 厚 " + t + "、くぎ " +
                                      (nails.empty() ? std::string("未定") : nails) + openFloorWords(document, preset));
      if (kind.empty()) view.calculationNotes.push_back("床下地合板の種類は 未入力（構造・材料の入力）。");
      if (nails.empty()) view.calculationNotes.push_back("床下地合板のくぎ・間隔は 未入力（構造の仕様）。");
      // Lane drawpolish1: the product's own thickness in its name (構造用合板 t28) beside a storey drawn with another: which
      // one to buy cannot be read.
      for (std::size_t p = kind.find('t'); p != std::string::npos; p = kind.find('t', p + 1)) {
        if (p + 1 >= kind.size() || !std::isdigit(static_cast<unsigned char>(kind[p + 1])) ||
            (p > 0 && std::isalnum(static_cast<unsigned char>(kind[p - 1]))))
          continue;
        const double named = std::strtod(kind.c_str() + p + 1, nullptr);
        if (std::none_of(thick.begin(), thick.end(), [&](long v) { return std::abs(v - named) < 0.6; }))
          view.calculationNotes.push_back("要確認：床下地合板の名前の厚さ（" + kind.substr(p, kind.find_first_not_of("0123456789.", p + 1) - p) +
                                          "）と、この階の部材の厚さ " + t + " mm が違います。");
        break;
      }
    }
    if (preset == "first_floor") return;
    offGridBeamDimensions(document, spec, view);
  }
  if (preset == "roof") {
    addRoofPlanMarks(document, spec, view);  // C-4
    return;
  }
  if (preset != "foundation" && preset != "second_floor") return;
  gp_Trsf toLocal;
  toLocal.SetTransformation(spec.frame);
  const double paper = spec.paperScale > 0 ? spec.paperScale : 100.0;
  if (preset == "foundation") {
    // A-1: the columns standing on the sills (their feet within a storey's reach over the sill tops).
    double sillTop = -1e300;
    std::vector<Box3> sills;
    for (const doc::Object& o : document.objects()) {
      if (attribute(o, "kind") != "sill" || attribute(o, "display_only") == "true" || !inScope(document, spec, o)) continue;
      if (const auto b = boxOf(document, o)) {
        sills.push_back(*b);
        sillTop = std::max(sillTop, b->z1);
      }
    }
    if (sills.empty()) return;
    // C-6: where the foundation's section (構造詳細図 F1) is cut: across the southmost outer sill's stem, at its middle.
    bool strip = false;
    for (const doc::Object& o : document.objects())
      if (const auto f = o.attributes.find("foundation_plan"); f != o.attributes.end()) {
        const auto m = nlohmann::json::parse(f->second, nullptr, false);
        strip = strip || (m.is_object() && m.contains("inputs") && m.at("inputs").is_object() &&
                          m.at("inputs").value("type", std::string("strip")) != "pads");
      }
    if (strip && spec.foundationPart != "sill") {
      const Box3* south = nullptr;
      // Lane refbuild6: F1 is not where the foundation is dug down: the first of a sill's places that is clear of it.
      const auto dug = doc::deepFoundations(document);
      const auto placeOn = [&](const Box3& s, bool sloped) -> std::optional<double> {
        for (const double f : {0.5, 0.35, 0.65, 0.2, 0.8, 0.1, 0.9})
          if (const double at = s.x0 + (s.x1 - s.x0) * f + 455.0 * 0.5; at < s.x1 - 100.0 && !doc::onDeepEdge(dug, at, (s.y0 + s.y1) / 2, sloped)) return at;
        return std::nullopt;
      };
      bool clear = true;  // of the sloped concrete too, where a sill has such a place
      const auto find = [&] {
        for (const Box3& s : sills)
          if (s.x1 - s.x0 > s.y1 - s.y0 && (dug.empty() || placeOn(s, clear)) &&
              (!south || s.y0 < south->y0 - 1 || (s.y0 < south->y0 + 1 && s.x1 - s.x0 > south->x1 - south->x0)))
            south = &s;
      };
      find();
      if (!south && !dug.empty()) clear = false, find();
      if (south) {
        const double x = dug.empty() ? (south->x0 + south->x1) / 2 + 455.0 * 0.5 : *placeOn(*south, clear);
        const auto uv = [&](double px, double py) {
          const gp_Pnt l = gp_Pnt(px, py, sillTop).Transformed(toLocal);
          return gp_Pnt2d(l.X(), l.Y());
        };
        const gp_Pnt2d a = uv(x, south->y0 - 2.5 * paper), b = uv(x, south->y1 + 1.0 * paper);
        view.items.push_back(segment(a, uv(x, south->y0 - 0.5 * paper), Pen::Cut));
        view.items.push_back(segment(uv(x, south->y1 + 0.2 * paper), b, Pen::Cut));
        // its point within the drawing (a point past the stem was cut off with a split sheet's window), the words placed clear
        view.bracingMarks.push_back({uv(x, (south->y0 + south->y1) / 2), "F1", 2.5});
        view.symbols.insert("foundation_section_mark");
      }
    }
    struct Standing {
      Box3 box;
      bool through;
    };
    std::vector<Standing> standing;
    for (const doc::Object& o : document.objects()) {
      const std::string kind = attribute(o, "kind");
      if ((kind != "column" && kind != "through_column") || !inScope(document, spec, o)) continue;
      const auto b = boxOf(document, o);
      if (!b || b->z0 < sillTop - 300.0 || b->z0 > sillTop + 300.0) continue;
      if (spec.foundationPart != "concrete")  // lane plainframe1: the columns are on the 土台伏図
        columnSymbol(view, toLocal, *b, b->z0, kind == "through_column", ColumnStyle::Box, paper, false, throughRingRadius(document, paper));
      standing.push_back({*b, kind == "through_column"});
    }
    // Lane workset2 (例題F・K: a △ drawn in a 人通口, where there is no concrete to cast it in): the stem's openings.
    std::vector<Box3> passages;
    for (const doc::Object& o : document.objects()) {
      const nlohmann::json plan = nlohmann::json::parse(attribute(o, "foundation_plan"), nullptr, false);
      if (!plan.is_object() || !plan.contains("inputs")) continue;
      const double half = plan.at("inputs").value("stem_width", 150.0) / 2;
      for (const auto& p : doc::foundationPassageRows(plan)) {
        if (!p.is_object() || !p.contains("at") || !p.at("at").is_array() || p.at("at").size() != 2 || !p.contains("along")) continue;
        const double x = p.at("at")[0], y = p.at("at")[1], w = p.value("width", 600.0) / 2;
        const bool alongX = std::abs(p.at("along")[0].get<double>()) > 0.5;
        Box3 b{};
        b.x0 = x - (alongX ? w : half), b.x1 = x + (alongX ? w : half), b.y0 = y - (alongX ? half : w), b.y1 = y + (alongX ? half : w);
        passages.push_back(b);
      }
    }
    const auto overPassage = [&](double x, double y) {
      return std::any_of(passages.begin(), passages.end(), [&](const Box3& b) { return x > b.x0 && x < b.x1 && y > b.y0 && y < b.y1; });
    };
    // The hold-down anchor bolts: at the first storey's columns whose foot takes an 引き寄せ金物, beside the column on the
    // sill running from it (the inner side first), as ◎ (a ring round the bolt's ●).
    bool evaluated = false;
    const std::vector<HoldDown> holds = holdDownColumns(document, &evaluated);
    // Lane drawcheck: the sills' M12 anchor bolts (土台緊結用, at the bearing walls' ends beside the columns): the M16 is
    // another bolt, drawn clear of them (it was drawn on an M12's very centre: △ and ○ one on the other).
    std::vector<gp_Pnt2d> bolts;
    for (const doc::Object& o : document.objects()) {
      if (attribute(o, "kind") != "anchor_bolt" || o.shape.IsNull() || !document.isVisible(o.id) || !inScope(document, spec, o)) continue;
      if (const auto b = boxOf(document, o)) bolts.emplace_back((b->x0 + b->x1) / 2, (b->y0 + b->y1) / 2);
    }
    const auto clearOfBolts = [&](double x, double y) {
      return std::none_of(bolts.begin(), bolts.end(), [&](const gp_Pnt2d& b) { return b.Distance(gp_Pnt2d(x, y)) < 2.3 * paper; });
    };
    int drawn = 0;
    // Lane sheeteyes1: a bolt for each metal at the foot (「HD-B15×2」 is two): the four corners of 例題E had one each.
    std::vector<HoldDown> each;
    for (const HoldDown& h : holds) {
      if (!h.firstStorey || !h.foot) continue;
      int count = 1;
      for (const auto& method : construction::jointMethods())
        if (method.mark == h.mark)
          if (const auto times = method.abbreviation.rfind("×"); times != std::string::npos)
            count = std::max(1, std::atoi(method.abbreviation.c_str() + times + std::string("×").size()));
      each.insert(each.end(), static_cast<std::size_t>(count), h);
    }
    for (const HoldDown& h : each) {
      const Standing* at = nullptr;
      for (const Standing& s : standing)
        if (h.x >= s.box.x0 - 1 && h.x <= s.box.x1 + 1 && h.y >= s.box.y0 - 1 && h.y <= s.box.y1 + 1) at = &s;
      if (!at) continue;
      const double cx = (at->box.x0 + at->box.x1) / 2, cy = (at->box.y0 + at->box.y1) / 2;
      const double half = 0.5 * std::max(at->box.x1 - at->box.x0, at->box.y1 - at->box.y0);
      const double off = half + 1.6 * paper;
      // the sills' middle (inward first)
      double mx = 0, my = 0;
      for (const Box3& s : sills) mx += (s.x0 + s.x1) / 2, my += (s.y0 + s.y1) / 2;
      mx /= static_cast<double>(sills.size()), my /= static_cast<double>(sills.size());
      std::vector<gp_Vec2d> ways = {gp_Vec2d(1, 0), gp_Vec2d(-1, 0), gp_Vec2d(0, 1), gp_Vec2d(0, -1)};
      std::stable_sort(ways.begin(), ways.end(), [&](const gp_Vec2d& a, const gp_Vec2d& b) {
        return a.X() * (mx - cx) + a.Y() * (my - cy) > b.X() * (mx - cx) + b.Y() * (my - cy);
      });
      std::optional<gp_Pnt> spot;
      // on a sill from the column, inward first: the nearest spot clear of the M12 bolts (2.3 mm on paper), stepping out
      // 1 mm at a time; where none is clear, the spot on a sill farthest from them
      double best = -1;
      for (const double step : {0.0, 1.0, 2.0, 3.0, 4.0, 5.0}) {
        for (const gp_Vec2d& w : ways) {
          const double x = cx + w.X() * (off + step * paper), y = cy + w.Y() * (off + step * paper);
          bool onSill = false;
          for (const Box3& s : sills) onSill = onSill || (x >= s.x0 - 1 && x <= s.x1 + 1 && y >= s.y0 - 1 && y <= s.y1 + 1);
          if (!onSill || overPassage(x, y)) continue;
          if (clearOfBolts(x, y)) {
            spot = gp_Pnt(x, y, sillTop);
            break;
          }
          double nearest = 1e300;
          for (const gp_Pnt2d& bolt : bolts) nearest = std::min(nearest, bolt.Distance(gp_Pnt2d(x, y)));
          if (nearest > best) best = nearest, spot = gp_Pnt(x, y, sillTop);
        }
        if (spot && clearOfBolts(spot->X(), spot->Y())) break;
      }
      if (!spot) spot = gp_Pnt(cx + ways.front().X() * off, cy + ways.front().Y() * off, sillTop);
      const gp_Pnt l = spot->Transformed(toLocal);
      const gp_Pnt2d c(l.X(), l.Y());
      // S3 p.1 凡例: △ M16 アンカーボルト（柱緊結用＝引き寄せ金物用）, open
      Item tri;
      tri.kind = Item::Kind::Polyline;
      tri.pen = Pen::Visible;
      tri.closed = true;
      const double r = 1.1 * paper;
      tri.points = {c.Translated(gp_Vec2d(0, r)), c.Translated(gp_Vec2d(-r * 0.87, -r * 0.5)), c.Translated(gp_Vec2d(r * 0.87, -r * 0.5))};
      view.items.push_back(std::move(tri));
      bolts.emplace_back(spot->X(), spot->Y());  // the next one clear of it
      ++drawn;
    }
    if (drawn > 0) {
      view.symbols.insert("hold_down_anchor");
      // Lane jointdraw1: the bolt as given (its size in the legend), told here where the plan has no note of the bolts' places.
      const doc::AnchorSpec anchor = doc::anchorSpecOf(document);
      view.symbolSizes["hold_down_dia"] = anchor.holdDia;
      if (!spec.workInFull && (anchor.holdDiaGiven || anchor.holdEmbedGiven || anchor.holdOffsetGiven))
        view.calculationNotes.push_back("△（引き寄せ金物用のアンカーボルト）：" + anchor.holdWords() + "。図の△は柱の脇の目印で、離れはこの値。");
      else if (!spec.workInFull)  // lane permitread2 (例題E: 340 mm off the column here, 「柱の芯から 92.5」 on the 接合金物の一覧)
        view.calculationNotes.push_back("図の△は柱の脇の目印で、柱からの離れは接合金物の一覧の値。");
    }
    else if (!standing.empty())
      view.calculationNotes.push_back(!evaluated
                                          ? "ホールダウン用アンカーボルト：N値計算の結果が無いので描いていません（柱頭柱脚金物算定表）。"
                                          : openHoldDownWords(document, holds).empty()
                                                ? "ホールダウン用アンカーボルト：1階の柱脚に引き寄せ金物（（へ）〜（ぬ））の要る柱はありません（柱頭柱脚金物算定表）。"
                                                : "ホールダウン用アンカーボルト：N値を評価できた 1階の柱には、引き寄せ金物（（へ）〜（ぬ））の要る柱はありません（柱頭柱脚金物算定表）。");
    if (const std::string open = openHoldDownWords(document, holds); evaluated && !open.empty())
      view.calculationNotes.push_back("要確認：" + open + "は、引き寄せ金物が決まっていないので △ を描いていません（柱頭柱脚金物算定表）。");
    return;
  }
  // A-2: the 2階床伏図: the columns of the storey below, under the floor (their tops within the floor's beams), and the
  // through columns passing the floor.
  std::vector<double> levels;
  for (const doc::FloorLevel& l : document.settings().levels)
    if (!doc::isGroundLevelName(l.name)) levels.push_back(l.elevation);
  std::sort(levels.begin(), levels.end());
  if (levels.size() < 2) return;
  // the second floor: the first level a storey's height over the lowest (the levels may name the 基礎天端・土台天端 too)
  double floor2 = -1e300;
  for (const double l : levels)
    if (l > levels.front() + 1500.0) {
      floor2 = l;
      break;
    }
  if (floor2 < -1e299) return;
  // the columns below (tops at this floor), above (feet on it) and through it; where one below and one above stand at the
  // same place, the crossed square
  struct Seen {
    Box3 box;
    bool below = false, above = false, through = false;
  };
  std::vector<Seen> seen;
  const auto at = [&](const Box3& b) -> Seen& {
    const double cx = (b.x0 + b.x1) / 2, cy = (b.y0 + b.y1) / 2;
    for (Seen& s : seen)
      if (std::abs((s.box.x0 + s.box.x1) / 2 - cx) < 1.0 && std::abs((s.box.y0 + s.box.y1) / 2 - cy) < 1.0) return s;
    seen.push_back({b});
    return seen.back();
  };
  // this floor's beams (the plan's own members): a column below is drawn where it carries one (a 1階 column under a 下屋's
  // roof is not under this floor)
  std::vector<Box3> floorBeams;
  for (const doc::Object& o : document.objects()) {
    const std::string k = attribute(o, "kind");
    if ((k != "rim_beam" && k != "floor_beam") || !inScope(document, spec, o)) continue;
    if (!spec.tags.empty() && std::find(spec.tags.begin(), spec.tags.end(), o.layer) == spec.tags.end()) continue;
    if (const auto b = boxOf(document, o)) floorBeams.push_back(*b);
  }
  const auto underFloor = [&](const Box3& c) {
    const double cx = (c.x0 + c.x1) / 2, cy = (c.y0 + c.y1) / 2;
    for (const Box3& b : floorBeams)
      if (cx >= b.x0 - 1 && cx <= b.x1 + 1 && cy >= b.y0 - 1 && cy <= b.y1 + 1 && b.z0 < c.z1 + 60.0 && b.z1 > c.z1 - 60.0) return true;
    return false;
  };
  for (const doc::Object& o : document.objects()) {
    const std::string kind = attribute(o, "kind");
    if ((kind != "column" && kind != "through_column") || !inScope(document, spec, o)) continue;
    const auto b = boxOf(document, o);
    if (!b) continue;
    if (kind == "through_column" && b->z0 < floor2 - 500.0 && b->z1 > floor2 + 500.0) {
      Seen& s = at(*b);
      s.through = s.below = s.above = true;
      continue;
    }
    if (b->z0 < floor2 - 500.0 && b->z1 >= floor2 - 700.0 && b->z1 <= floor2 + 50.0 && underFloor(*b)) at(*b).below = true;
    else if (b->z0 >= floor2 - 700.0 && b->z0 <= floor2 + 300.0) at(*b).above = true;
  }
  const double ring = throughRingRadius(document, paper);  // lane symscale
  for (const Seen& s : seen)
    columnSymbol(view, toLocal, s.box, floor2, s.through,
                 s.below && s.above ? ColumnStyle::Both : s.below ? ColumnStyle::Cross : ColumnStyle::Upper, paper, false, ring);
}

}  // namespace sbr::draw::detail
