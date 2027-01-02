#include "AreaEvidence.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <string>

#include <BRep_Builder.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepTools.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <GCPnts_QuasiUniformDeflection.hxx>
#include <ShapeUpgrade_UnifySameDomain.hxx>
#include <Standard_Failure.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <cstdlib>

#include "GroundLevelView.h"  // lane plainset1: planGrids
#include "SiteOutward.h"  // lane houses3
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/doc/SiteMarkers.h"  // lane refcompare2

namespace sbr::doc::detail {
namespace {
using Loop = std::vector<gp_Pnt2d>;
constexpr double kTol = 1e-5;

struct Footprint {
  struct Polygon {
    Loop outer;
    std::vector<Loop> holes;
  };
  std::vector<Polygon> faces;
  bool straight = true;
};

Footprint footprint(const TopoDS_Shape& shape) {
  Footprint out;
  if (shape.IsNull()) return out;
  ShapeUpgrade_UnifySameDomain unify(shape, false, true, false);
  unify.SetSafeInputMode(true);
  unify.Build();
  for (TopExp_Explorer f(unify.Shape(), TopAbs_FACE); f.More(); f.Next()) {
    const auto face = TopoDS::Face(f.Current());
    const BRepAdaptor_Surface surface(face);
    if (surface.GetType() != GeomAbs_Plane) continue;
    const auto plane = surface.Plane();
    if (std::abs(plane.Axis().Direction().Z()) < 1 - 1e-9 || std::abs(plane.Location().Z() - 1) > kTol) continue;
    const auto outer = BRepTools::OuterWire(face);
    Footprint::Polygon polygon;
    for (TopExp_Explorer wires(face, TopAbs_WIRE); wires.More(); wires.Next()) {
      const auto wire = TopoDS::Wire(wires.Current());
      Loop loop;
      const auto add = [&](const gp_Pnt& p) { loop.emplace_back(p.X(), p.Y()); };
      for (BRepTools_WireExplorer edges(wire, face); edges.More(); edges.Next()) {
        const auto edge = edges.Current();
        const BRepAdaptor_Curve curve(edge);
        const bool reversed = edge.Orientation() == TopAbs_REVERSED;
        if (curve.GetType() == GeomAbs_Line) {
          add(curve.Value(reversed ? curve.LastParameter() : curve.FirstParameter()));
          continue;
        }
        out.straight = false;
        const GCPnts_QuasiUniformDeflection points(curve, 0.15);
        if (!points.IsDone()) continue;
        for (int i = 1; i < points.NbPoints(); ++i) add(points.Value(reversed ? points.NbPoints() - i + 1 : i));
      }
      if (loop.size() < 3) continue;
      if (wire.IsSame(outer)) polygon.outer = std::move(loop);
      else polygon.holes.push_back(std::move(loop));
    }
    if (!polygon.outer.empty()) out.faces.push_back(std::move(polygon));
  }
  return out;
}

struct Cell {
  double x0, x1, lower0, lower1, upper0, upper1;
  double width() const { return x1 - x0; }
  double height0() const { return upper0 - lower0; }
  double height1() const { return upper1 - lower1; }
  double area() const { return width() * (height0() + height1()) / 2; }
  gp_Pnt2d center() const { return {(x0 + x1) / 2, (lower0 + lower1 + upper0 + upper1) / 4}; }
};

struct Side {
  gp_Pnt2d a, b;
  double y(double x) const { return a.Y() + (b.Y() - a.Y()) * ((x - a.X()) / (b.X() - a.X())); }
};

std::optional<std::vector<Cell>> dimensionedCells(const Footprint& outlines, double area) {
  if (!outlines.straight || outlines.faces.empty()) return std::nullopt;
  std::vector<Cell> result;
  for (const auto& face : outlines.faces) {
    std::vector<Side> sides;
    std::vector<double> coordinates;
    const auto gather = [&](const Loop& loop) {
      for (std::size_t i = 0; i < loop.size(); ++i) {
        const auto& a = loop[i];
        const auto& b = loop[(i + 1) % loop.size()];
        coordinates.push_back(a.X());
        if (std::abs(a.X() - b.X()) > kTol) sides.push_back(a.X() < b.X() ? Side{a, b} : Side{b, a});
      }
    };
    gather(face.outer);
    for (const auto& hole : face.holes) gather(hole);
    if (coordinates.size() > 4096) return std::nullopt;
    std::sort(coordinates.begin(), coordinates.end());
    coordinates.erase(std::unique(coordinates.begin(), coordinates.end(),
                                  [](double a, double b) { return b - a <= kTol; }), coordinates.end());
    for (std::size_t i = 1; i < coordinates.size(); ++i) {
      const double x0 = coordinates[i - 1], x1 = coordinates[i], mid = (x0 + x1) / 2;
      std::vector<const Side*> hits;
      for (const auto& side : sides)
        if (side.a.X() < mid && mid < side.b.X()) hits.push_back(&side);
      std::stable_sort(hits.begin(), hits.end(), [&](const Side* a, const Side* b) { return a->y(mid) < b->y(mid); });
      if (hits.size() % 2 != 0) return std::nullopt;
      for (std::size_t j = 0; j < hits.size(); j += 2) {
        const auto* lower = hits[j];
        const auto* upper = hits[j + 1];
        Cell cell{x0, x1, lower->y(x0), lower->y(x1), upper->y(x0), upper->y(x1)};
        if (cell.height0() < -kTol || cell.height1() < -kTol) return std::nullopt;
        if (cell.area() > kTol) result.push_back(cell);
      }
      if (result.size() > 240) return std::nullopt;
    }
  }
  const double sum = std::accumulate(result.begin(), result.end(), 0.0, [](double a, const Cell& cell) { return a + cell.area(); });
  if (result.empty() || std::abs(sum - area) > std::max(1.0, area * 1e-8)) return std::nullopt;
  return result;
}

std::string fixed(double value, int places) {
  char buf[64]{};
  std::snprintf(buf, sizeof buf, "%.*f", places, value);
  return buf;
}

std::string mm(double value) { return fixed(std::max(0.0, value), std::abs(value - std::round(value)) < 0.0001 ? 0 : 2); }
std::string sqm(double value) { return fixed(value / 1e6, 3); }

void outline(draw::View& view, const Loop& points, draw::Pen pen) {
  draw::Item item;
  item.kind = draw::Item::Kind::Polyline;
  item.pen = pen;
  item.points = points;
  item.closed = true;
  view.items.push_back(std::move(item));
}

// Lane draftfix2 (製図レビュー A-9, 製図の慣行 of a 求積図): the part's code with its area (F1 41.405 m²), so the drawing
// is read against the table without it; and the factors of its formula drawn as dimensions (its width along its lower
// side, its height at its left side, and at its right side when the part is a trapezoid), written as the formula writes
// them.
// Lane draw4 (製図レビュー 3 S-12・N-10; 施行規則 第1条の3 表二 床面積求積図・建築面積求積図・敷地面積求積図「…の求積に必要な
// …各部分の寸法及び算式」): one rule for every part, however small:
// - its dimensions always: inside it (4 mm in) along a side when the part is wide enough there for the dimension and its
//   value (below); else outside it, on the side away from the drawing's middle (`middle`: the outside of the parts, where the other parts
//   are not), so a narrow part (an eaves strip E1 2,275 × 910) has its 2,275 and its 910 too.
// - its code and area inside it: looked for clear (off the dimensions, the lines) within the part's own box, else the
//   code over the area as two lines in its middle (a part 2,275 wide at 1:100); only a part too small for those has them
//   on a leader (the margin's column, the sheet's one rule for words with no place).
//   Before, a part under 3.4 m wide at 1:100 had them on a leader to wherever was clear first, often in the next part.
// Lane plainset1 (the owner's 2027-01: a 求積図 is not filled; each part has its thin diagonal): from corner to corner, off the
// words in its middle (`words`: their middle; halfW, halfH their box, paper mm).
void diagonal(draw::View& view, const Cell& cell, const gp_Pnt2d& words, double halfW, double halfH, double scale) {
  const gp_Pnt2d a(cell.x0, cell.lower0), b(cell.x1, cell.upper1);
  const auto line = [&](double from, double to) {
    if ((to - from) * a.Distance(b) < 3.0 * scale) return;
    const auto at = [&](double t) { return gp_Pnt2d(a.X() + (b.X() - a.X()) * t, a.Y() + (b.Y() - a.Y()) * t); };
    draw::Item item;
    item.kind = draw::Item::Kind::Line;
    item.pen = draw::Pen::Hatch;
    item.points = {at(from), at(to)};
    view.items.push_back(std::move(item));
  };
  if (halfW <= 0) return line(0, 1);
  // Where the line is inside the words' box.
  double in = 0, out = 1;
  for (int axis = 0; axis < 2; ++axis) {
    const double p = axis ? a.Y() : a.X(), d = axis ? b.Y() - a.Y() : b.X() - a.X(), m = axis ? words.Y() : words.X(), h = (axis ? halfH : halfW) * scale;
    if (std::abs(d) < 1e-9) return;
    const double t0 = (m - h - p) / d, t1 = (m + h - p) / d;
    in = std::max(in, std::min(t0, t1)), out = std::min(out, std::max(t0, t1));
  }
  if (in >= out) return line(0, 1);
  line(0, in);
  line(out, 1);
}

void mark(draw::View& view, const Cell& cell, const std::string& code, double scale, const gp_Pnt2d& middle) {
  const std::string words = code + " " + sqm(cell.area()) + " m²";
  const double wordsW = (0.6 * static_cast<double>(code.size()) + 6.0 * 0.6 + 2.0) * 2.5 + 2.0;  // paper mm, roughly
  constexpr double kDimIn = 4.0, kRoom = 12.0, kBand = kDimIn + 3.5;  // paper mm
  const double low = std::min(cell.height0(), cell.height1());
  // Lane draw4: a dimension inside a part only where its value stands between its own ends (a value wider than its line is
  // written past an end, onto the next part's dimensions: 例題G's 450 and 365, 937.75); a side's height inside where the
  // part holds its band (4 mm in and its value, 8.5 mm: a canopy 937.75 wide at 1:100).
  const double valueWidth = 0.6 * 2.5 * static_cast<double>(mm(cell.width()).size());  // paper mm, roughly
  const bool heightInside = cell.width() >= (kBand + 1.0) * scale;
  // the width's value in the middle of its line, clear of the heights' bands at both sides when they are inside
  const bool widthInside = low >= kRoom * scale && cell.width() >= ((heightInside ? 2 * kBand : 3.0) + valueWidth) * scale;
  const bool trapezoid = std::abs(cell.height0() - cell.height1()) > kTol;
  const gp_Pnt2d c = cell.center();
  {
    // The width: along the lower side inside, else along the side away from the middle (its lower or its upper).
    const bool under = c.Y() <= middle.Y();
    if (widthInside || under) {
      const double base = widthInside ? std::max(cell.lower0, cell.lower1) : std::min(cell.lower0, cell.lower1);
      view.dimensions.push_back({gp_Pnt2d(cell.x0, base), gp_Pnt2d(cell.x1, base), gp_Vec2d(0, (widthInside ? 1 : -1) * kDimIn * scale), mm(cell.width())});
    } else {
      const double top = std::max(cell.upper0, cell.upper1);
      view.dimensions.push_back({gp_Pnt2d(cell.x0, top), gp_Pnt2d(cell.x1, top), gp_Vec2d(0, kDimIn * scale), mm(cell.width())});
    }
  }
  // A side's height inside (4 mm in) when the part is wide enough and the side tall enough for its value to stand clear
  // over the width's line (twice the room: lane draw4, a 1,205 side at 1:100 had its value on the width's line); else
  // outside on its own side. A rectangle's one height: its left side's, or the side away from the middle when outside.
  const auto inside = [&](double h) { return heightInside && h >= 2 * kRoom * scale; };
  const auto side = [&](bool right) {
    const double x = right ? cell.x1 : cell.x0, lo = right ? cell.lower1 : cell.lower0, hi = right ? cell.upper1 : cell.upper0;
    const double dir = (inside(hi - lo) ? 1.0 : -1.0) * (right ? -1.0 : 1.0);
    view.dimensions.push_back({gp_Pnt2d(x, lo), gp_Pnt2d(x, hi), gp_Vec2d(dir * kDimIn * scale, 0), mm(hi - lo)});
  };
  const bool leftInside = inside(cell.height0()), rightInside = inside(cell.height1());
  if (trapezoid) {
    side(false);
    side(true);
  } else {
    side(!(leftInside || c.X() <= middle.X()));
  }
  // The words: in the middle when clear of the dimensions inside the part with room to spare (as before); else inside the
  // part where clear; else on a leader.
  const double aside = (widthInside || heightInside) ? 2 * kBand : 0.0;
  if (cell.width() >= (wordsW + aside) * scale && low >= (3.5 + aside) * scale) {
    draw::Item label;
    label.kind = draw::Item::Kind::Text;
    label.pen = draw::Pen::Text;
    label.points = {c};
    label.text = words;
    label.height = 2.5;
    label.hAlign = label.vAlign = 1;
    view.items.push_back(std::move(label));
    diagonal(view, cell, c, wordsW / 2 + 0.5, 2.2, scale);
    return;
  }
  // The part's own box as the words may stand in it: off the bands of the dimensions drawn inside it.
  const double x0 = cell.x0 + (leftInside ? kBand * scale : 0.0), x1 = cell.x1 - (trapezoid && rightInside ? kBand * scale : 0.0);
  const double y0 = std::max(cell.lower0, cell.lower1) + (widthInside ? kBand * scale : 0.0), y1 = std::min(cell.upper0, cell.upper1);
  draw::View::BracingMark m{c, words, 2.5};
  if (x1 - x0 >= (wordsW + 1.0) * scale && y1 - y0 >= 3.5 * scale) {
    m.within = true;
    m.lo = gp_Pnt2d(x0, y0);
    m.hi = gp_Pnt2d(x1, y1);
    m.at = gp_Pnt2d((x0 + x1) / 2, (y0 + y1) / 2);
    view.bracingMarks.push_back(m);
    diagonal(view, cell, m.at, wordsW / 2 + 0.5, 2.2, scale);
    return;
  }
  // Too narrow for one line: the code over the area, two lines in the middle of the box (as a 求積図 writes a narrow part).
  const std::string area = sqm(cell.area()) + " m²";
  const auto width = [](const std::string& s) {  // paper mm at 2.5: ASCII and Latin (²) 0.6 of the height, the others 1.0
    double w = 0;
    for (std::size_t i = 0; i < s.size();) {
      const unsigned char ch = static_cast<unsigned char>(s[i]);
      const std::size_t n = ch >= 0xF0 ? 4 : ch >= 0xE0 ? 3 : ch >= 0xC0 ? 2 : 1;
      w += (n <= 2 ? 0.6 : 1.0) * 2.5;
      i += n;
    }
    return w;
  };
  if (x1 - x0 >= (std::max(width(code), width(area)) + 1.5) * scale && y1 - y0 >= (2 * 2.5 + 2.0) * scale) {
    const gp_Pnt2d mid((x0 + x1) / 2, (y0 + y1) / 2);
    for (const auto& [words2, dy] : {std::pair{code, 1.75}, std::pair{area, -1.75}}) {
      draw::Item label;
      label.kind = draw::Item::Kind::Text;
      label.pen = draw::Pen::Text;
      label.points = {gp_Pnt2d(mid.X(), mid.Y() + dy * scale)};
      label.text = words2;
      label.height = 2.5;
      label.hAlign = label.vAlign = 1;
      view.items.push_back(std::move(label));
    }
    diagonal(view, cell, mid, std::max(width(code), width(area)) / 2 + 0.8, 4.0, scale);
    return;
  }
  // Lane readfix (見直し 8): a narrow tall part has them on one line up its height (a leader took 「1-4」 into the part beside
  // it, read as that part's).
  if (x1 - x0 >= 3.1 * scale && y1 - y0 >= (width(words) + 1.5) * scale) {
    draw::Item label;
    label.kind = draw::Item::Kind::Text;
    label.pen = draw::Pen::Text;
    label.points = {gp_Pnt2d((x0 + x1) / 2, (y0 + y1) / 2)};
    label.text = words;
    label.height = 2.5;
    label.angle = M_PI / 2;
    label.hAlign = label.vAlign = 1;
    view.items.push_back(std::move(label));
    diagonal(view, cell, gp_Pnt2d((x0 + x1) / 2, (y0 + y1) / 2), 2.0, width(words) / 2 + 0.8, scale);
    return;
  }
  m.area = true;  // lane drawpolish1: a part of the area
  view.bracingMarks.push_back(m);
}

void areaParts(draw::View& view, draw::Table& formulas, const TopoDS_Shape& shape, const std::string& prefix,
               const std::string& description, bool counted, double scale) {
  if (shape.IsNull()) return;
  const double exact = geom::volume(shape);
  if (exact <= kTol) return;
  Footprint plan;
  try { plan = footprint(shape); } catch (const Standard_Failure&) {}
  const auto cells = dimensionedCells(plan, exact);
  // Lane draw4: the middle of the page's parts (those drawn already and these), the side a small part's dimensions keep
  // away from.
  gp_Pnt2d middle;
  {
    double lo[2] = {1e300, 1e300}, hi[2] = {-1e300, -1e300};
    const auto take = [&](const gp_Pnt2d& p) {
      lo[0] = std::min(lo[0], p.X()); lo[1] = std::min(lo[1], p.Y()); hi[0] = std::max(hi[0], p.X()); hi[1] = std::max(hi[1], p.Y());
    };
    for (const draw::Item& i : view.items)
      if (i.kind == draw::Item::Kind::Polyline || i.kind == draw::Item::Kind::Fill)
        for (const gp_Pnt2d& p : i.points) take(p);
    for (const auto& polygon : plan.faces)
      for (const gp_Pnt2d& p : polygon.outer) take(p);
    if (lo[0] <= hi[0]) middle = gp_Pnt2d((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2);
  }
  for (const auto& polygon : plan.faces) {
    if (!cells) {
      outline(view, polygon.outer, counted ? draw::Pen::Visible : draw::Pen::Hidden);
      for (const auto& hole : polygon.holes) outline(view, hole, draw::Pen::Hidden);
    }
  }
  if (!cells) {
    formulas.rows.push_back({prefix, description, "曲線を含むため一括で計測", sqm(exact)});
    if (plan.faces.empty()) view.calculationNotes.push_back(description + "の輪郭を作成できませんでした。");
    return;
  }
  for (std::size_t i = 0; i < cells->size(); ++i) {
    const auto& c = (*cells)[i];
    const auto code = prefix + std::to_string(i + 1);
    outline(view, {{c.x0, c.lower0}, {c.x1, c.lower1}, {c.x1, c.upper1}, {c.x0, c.upper0}},
            counted ? draw::Pen::Visible : draw::Pen::Hidden);
    mark(view, c, code, scale, middle);
    const std::string height = std::abs(c.height0() - c.height1()) <= kTol ? mm(c.height0())
        : "(" + mm(c.height0()) + " + " + mm(c.height1()) + ") ÷ 2";
    formulas.rows.push_back({code, description, mm(c.width()) + " × " + height, sqm(c.area())});
  }
}

// Lane draw4 (製図レビュー 3 E-6, mockreview E-6; 令第2条第1項第1号 ただし書「法第四十二条第二項…の規定によつて道路の境界線と
// みなされる線と道との間の部分の敷地は、算入しない」, 施行規則 第1条の3 表二 敷地面積求積図「敷地面積の求積に必要な敷地の各
// 部分の寸法及び算式」): on the 敷地面積求積図, each 法42条2項 road's centre line (道路中心線) and the setback line 2 m from
// it on the site's side (道路後退線, the line the site is measured to), with the 2,000 from the centre line, so the
// drawing shows that the part between the setback line and the road is not counted:
// - the road as given after the setback (its width 4 m or more: the site's edge is the setback line): the centre line
//   2,000 out from the edge, the edge written as the setback line;
// - the road given as it is now (under 4 m): the setback line inside the site and the part beyond it (後退部分) drawn
//   with its area and the words that it is not counted; the site's outline as given still holds it, which the notes say
//   (the outline is to be given to the setback line; the area is not cut here, so the area table and this sheet agree).
// Other roads (法42条1項) are as given (their edge is the boundary). The one-sided setback (a cliff or river opposite: 4 m
// from the far side) and 法42条3項・5項 are not known from the input: told, not drawn.
void roadSetbacks(draw::View& view, draw::Table& table, const Document& document, const SiteBoundaryGeometry& boundary, double scale) {
  const auto line = [&](draw::Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
    draw::Item item;
    item.kind = draw::Item::Kind::Line;
    item.pen = pen;
    item.points = {a, b};
    view.items.push_back(std::move(item));
  };
  for (const SiteRoadEdge& on : document.siteRoadEdges(boundary)) {
    const SiteRoad& road = *on.road;
    const bool second = secondParagraphRoad(road.kind);
    if (!second) {
      if (road.kind.find("3項") != std::string::npos || road.kind.find("5項") != std::string::npos)
        table.notes.push_back(road.kind + "：みなし境界線の位置は入力から分からないので、後退部分は描いていない（令第2条第1項第1号ただし書は要確認）。");
      continue;
    }
    if (road.widthMm <= 0) {
      table.notes.push_back(road.kind + "：幅員が未入力のため、道路中心線・道路後退線は描いていない。");
      continue;
    }
    const gp_Pnt2d a(on.edge[0].X(), on.edge[0].Y()), b(on.edge[1].X(), on.edge[1].Y());
    gp_Vec2d along(a, b);
    if (along.Magnitude() < 1.0) continue;
    along.Normalize();
    const gp_Vec outside = detail::siteOutward(boundary.vertices, on.edge[0], on.edge[1]);  // lane houses3
    const gp_Vec2d out(outside.X(), outside.Y());
    const gp_Pnt2d mid((a.XY() + b.XY()) / 2);
    const auto at = [&](const gp_Pnt2d& p, double across, double past) { return p.Translated(out * across + along * past); };
    const double length = a.Distance(b);
    // The centre line along the site's edge (as long as the edge: the sheet's width is the drawing's and its formulas').
    line(draw::Pen::Grid, at(a, road.widthMm / 2, 0), at(b, road.widthMm / 2, 0));
    draw::Item centreWords;
    centreWords.kind = draw::Item::Kind::Text;
    centreWords.pen = draw::Pen::Text;
    centreWords.text = "道路中心線";
    centreWords.height = 2.5;
    centreWords.hAlign = 1;
    centreWords.vAlign = 0;
    {
      double angle = std::atan2(along.Y(), along.X());
      if (angle > std::acos(-1.0) / 2 + 1e-9) angle -= std::acos(-1.0);
      if (angle < -std::acos(-1.0) / 2 + 1e-9) angle += std::acos(-1.0);
      centreWords.angle = angle;
    }
    centreWords.points = {at(mid, road.widthMm / 2 + 1.0 * scale, length / 4)};
    view.items.push_back(centreWords);
    const double across = std::min(0.0, road.widthMm / 2 - 2000.0);  // the setback line from the edge (negative: inside the site)
    const double dimAt = -length / 4;
    view.dimensions.push_back({at(mid, road.widthMm / 2, dimAt), at(mid, across, dimAt), gp_Vec2d(along * (6.0 * scale)), "2,000"});
    draw::Item setbackWords = centreWords;
    setbackWords.vAlign = 2;
    setbackWords.text = across < -1.0 ? "道路後退線" : "道路後退線（＝敷地の道路側境界）";
    setbackWords.points = {at(mid, across - 1.0 * scale, length / 4)};
    view.items.push_back(setbackWords);
    if (across < -1.0) {
      // The part beyond the setback line: the site's polygon on the road's side of it.
      std::vector<gp_Pnt2d> poly;
      for (const gp_Pnt& v : boundary.vertices) poly.emplace_back(v.X(), v.Y());
      const gp_Pnt2d onLine = at(a, across, 0);
      const auto side = [&](const gp_Pnt2d& p) { return gp_Vec2d(onLine, p).Dot(out); };  // > 0: beyond the line
      std::vector<gp_Pnt2d> part;
      for (std::size_t i = 0; i < poly.size(); ++i) {
        const gp_Pnt2d& p = poly[i];
        const gp_Pnt2d& q = poly[(i + 1) % poly.size()];
        const double sp = side(p), sq = side(q);
        if (sp >= 0) part.push_back(p);
        if ((sp >= 0) != (sq >= 0)) part.push_back(p.Translated(gp_Vec2d(p, q) * (sp / (sp - sq))));
      }
      double area = 0;
      for (std::size_t i = 0; i < part.size(); ++i) area += part[i].X() * part[(i + 1) % part.size()].Y() - part[(i + 1) % part.size()].X() * part[i].Y();
      area = std::abs(area) / 2;
      line(draw::Pen::Boundary, at(a, across, 0), at(b, across, 0));
      view.dimensions.push_back({at(mid, 0, dimAt / 2), at(mid, across, dimAt / 2), gp_Vec2d(along * (6.0 * scale)), mm(-across)});
      if (part.size() >= 3 && area > 1.0) {
        outline(view, part, draw::Pen::Hidden);
        draw::View::BracingMark m{at(mid, across / 2, 0), "後退部分 " + sqm(area) + " m²（算入しない）", 2.5};
        m.area = true;
        view.bracingMarks.push_back(m);
        // Lane draw5: taken off the site's area (Document::siteBoundaryGeometry): the S parts are the site to the setback
        // lines, this part a row not counted.
        table.rows.push_back({"", "道路後退部分（算入しない）", "道路後退線と道路の間（令第2条第1項第1号ただし書）", sqm(area)});
        table.notes.push_back(road.kind + "（幅員 " + mm(road.widthMm) + "）：道路中心線から 2,000 の道路後退線と道路の間の " + sqm(area) +
                              " m² は敷地面積に算入しない（令第2条第1項第1号ただし書）。S の区画は道路後退線までの敷地で、敷地面積は"
                              "登録した敷地境界の面積からこの部分を除いた値（面積の表・計画概要と同じ）。");
      }
    } else {
      table.notes.push_back(road.kind + "（幅員 " + mm(road.widthMm) + "、後退後）：敷地の道路側境界を道路後退線（道路中心線から 2,000）"
                            "として求積した。後退部分は敷地に含めていない（令第2条第1項第1号ただし書）。");
    }
  }
}

std::string grouped(double value) {
  std::string digits = std::to_string(std::llround(value));
  for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<std::size_t>(i), ",");
  return digits;
}

// Lane refcompare2: the boundary on the 敷地面積求積図: each point (○ and its name K1 ...), each side's name and length just
// outside it (as the 配置図 writes them) and what is beyond (隣地, the road's kind and width), and the table of the points with
// their markers (境界標・杭: the person's, else 未入力) and the sides.
void siteBoundaryWords(AreaEvidencePage& page, const Document& document, double scale) {
  const SiteBoundaryRows boundary = siteBoundaryRows(document);
  if (boundary.rows.empty()) return;
  draw::View& view = page.view;
  double area2 = 0;  // its sign: the way the outline goes round
  for (const auto& r : boundary.rows) area2 += r.at.X() * r.next.Y() - r.next.X() * r.at.Y();
  const auto outOf = [&](const SiteBoundaryRow& r) {
    gp_Vec2d along(r.next.X() - r.at.X(), r.next.Y() - r.at.Y());
    if (along.Magnitude() < 1e-6) return gp_Vec2d(0, 0);
    along.Normalize();
    return area2 > 0 ? gp_Vec2d(along.Y(), -along.X()) : gp_Vec2d(-along.Y(), along.X());
  };
  const auto width = [](const std::string& s) {  // paper mm at 2.5: half-width characters 0.6 of the height, the others 1.0
    double w = 0;
    for (const unsigned char c : s) w += c < 0x80 ? 1.5 : (c & 0xC0) == 0x80 ? 0.0 : 2.5;
    return w;
  };
  const auto word = [&](const std::string& text, const gp_Pnt2d& at, double angle, int hAlign, int vAlign) {
    draw::Item item;
    item.kind = draw::Item::Kind::Text;
    item.pen = draw::Pen::Text;
    item.text = text;
    item.height = 2.5;
    item.angle = angle;
    item.hAlign = hAlign;
    item.vAlign = vAlign;
    item.points = {at};
    view.items.push_back(std::move(item));
  };
  draw::Table table;
  table.title = kBoundaryTable;
  table.headers = {"点", "境界標（杭）", "次の点", "境界線", "長さ (mm)", "接する所"};
  bool shortSide = false;
  for (std::size_t i = 0; i < boundary.rows.size(); ++i) {
    const SiteBoundaryRow& r = boundary.rows[i];
    const SiteBoundaryRow& before = boundary.rows[(i + boundary.rows.size() - 1) % boundary.rows.size()];
    const gp_Pnt2d a(r.at.X(), r.at.Y()), b(r.next.X(), r.next.Y()), mid((a.XY() + b.XY()) / 2);
    const gp_Vec2d out = outOf(r);
    draw::Item ring;
    ring.kind = draw::Item::Kind::Arc;
    ring.pen = draw::Pen::Visible;
    ring.centre = a;
    ring.radius = 0.8 * scale;
    ring.sweep = 2 * M_PI;
    view.items.push_back(std::move(ring));
    gp_Vec2d corner = out + outOf(before);
    if (corner.Magnitude() < 0.2) corner = out;
    if (corner.Magnitude() > 1e-9) corner.Normalize();
    word(r.name, a.Translated(corner * (3.6 * scale)), 0, 1, 1);
    // Read from below or from the right, the words' middle that far out of the side.
    double angle = std::atan2(b.Y() - a.Y(), b.X() - a.X());
    if (angle > M_PI / 2 + 1e-9) angle -= M_PI;
    if (angle < -M_PI / 2 + 1e-9) angle += M_PI;
    const std::string name = r.sideName() + " " + grouped(r.lengthMm);
    const double room = r.lengthMm / scale - 4.0;  // paper mm, off the points' names
    if (width(name) <= room) word(name, mid.Translated(out * (2.4 * scale)), angle, 1, 1);
    else shortSide = true;
    // What is beyond, off a 2項 road's dimension from its centre line (roadSetbacks: across the road, a quarter of the side from
    // its middle), whose value is written beside it.
    gp_Pnt2d far = mid.Translated(out * (9.5 * scale));
    if (r.road)
      for (const draw::DimensionMark& d : view.dimensions) {
        const gp_Vec2d across(d.a, d.b);
        if (across.Magnitude() < 1.0 || std::abs(across.Dot(out)) < 0.999 * across.Magnitude()) continue;
        const gp_Vec2d along(-out.Y(), out.X());
        const double at = gp_Vec2d(mid, d.a).Dot(along), beyond = std::max(gp_Vec2d(mid, d.a).Dot(out), gp_Vec2d(mid, d.b).Dot(out));
        if (beyond < 1.0 || std::abs(at) > r.lengthMm / 2) continue;  // not over this side's road
        far.Translate(along * ((at > 0 ? -1.0 : 1.0) * r.lengthMm / 8));
        break;
      }
    if (width(r.beyond()) <= room) word(r.beyond(), far, angle, 1, 1);
    else if (width("隣地") <= room) word(r.road ? "道路" : "隣地", far, angle, 1, 1);
    table.rows.push_back({r.name, r.markerWords(), boundary.rows[(i + 1) % boundary.rows.size()].name, r.sideName(), grouped(r.lengthMm), r.beyond()});
  }
  if (!boundary.source.empty()) table.notes.push_back("境界標の確認資料：" + boundary.source);
  if (shortSide) table.notes.push_back("短い辺の名前と長さは、この表のとおり。");
  if (boundary.unmatched > 0)
    table.notes.push_back("要確認：境界標を入れた " + std::to_string(boundary.unmatched) + " 点が、今の敷地境界の点に無い（表に入れていない）。");
  if (table.rows.size() > 12) {  // too long beside the drawing
    table.title = page.view.spec.title + " " + kBoundaryTable;
    page.continuation.push_back(std::move(table));
  } else {
    page.tables.push_back(std::move(table));
  }
}

TopoDS_Shape difference(const TopoDS_Shape& from, const TopoDS_Shape& subtract) {
  if (from.IsNull()) return {};
  if (subtract.IsNull()) return from;
  const auto difference = geom::booleanCombine(geom::BooleanOp::Subtract, {from, subtract});
  return difference ? *difference : TopoDS_Shape();
}

AreaEvidencePage pageFor(const Document& document, const std::string& title) {
  AreaEvidencePage page;
  page.view.spec = draw::planView(0);
  page.view.spec.title = title;
  if (const auto& north = document.settings().siteNorth) {
    const double angle = north->angle * std::acos(-1.0) / 180;
    page.view.trueNorth = gp_Dir2d(std::sin(angle), std::cos(angle));
  }
  if (title != "敷地面積求積図") page.view.grids = planGrids(document);  // lane plainset1
  page.tables.push_back({"求積表", {"符号", "範囲", "算式 (mm)", "面積 (m²)"}, {}, {}});
  return page;
}

void paginate(AreaEvidencePage& page, std::vector<std::string> total) {
  auto& main = page.tables.front();
  constexpr std::size_t rowsPerPage = 20;
  if (main.rows.size() <= rowsPerPage) {
    main.rows.push_back(std::move(total));
    return;
  }
  const auto rows = std::move(main.rows);
  main.rows.assign(rows.begin(), rows.begin() + rowsPerPage);
  main.rows.push_back(total);
  main.notes.push_back("続きは求積表（続き）。");
  for (std::size_t start = rowsPerPage; start < rows.size(); start += rowsPerPage) {
    draw::Table table;
    table.title = page.view.spec.title + " 求積表（続き " + std::to_string(start / rowsPerPage) + "）";
    table.headers = main.headers;
    table.rows.assign(rows.begin() + start, rows.begin() + std::min(rows.size(), start + rowsPerPage));
    if (start + rowsPerPage >= rows.size()) table.rows.push_back(total);
    page.continuation.push_back(std::move(table));
  }
}
}  // namespace

double areaPiecesOf(draw::View& view, draw::Table& formulas, const std::vector<std::vector<gp_Pnt2d>>& polygons,
                    const std::string& prefix, const std::string& description, double scale) {
  TopoDS_Compound all;
  BRep_Builder builder;
  builder.MakeCompound(all);
  int made = 0;
  for (const auto& loop : polygons) {
    if (loop.size() < 3) continue;
    try {
      BRepBuilderAPI_MakePolygon polygon;
      for (const gp_Pnt2d& p : loop) polygon.Add(gp_Pnt(p.X(), p.Y(), 0.0));
      polygon.Close();
      if (!polygon.IsDone()) continue;
      BRepBuilderAPI_MakeFace face(polygon.Wire(), true);
      if (!face.IsDone()) continue;
      BRepPrimAPI_MakePrism prism(face.Face(), gp_Vec(0, 0, 1));  // as the floors: a 1 mm prism, its top at Z 1
      if (!prism.IsDone()) continue;
      builder.Add(all, prism.Shape());
      ++made;
    } catch (const Standard_Failure&) {}
  }
  if (made == 0) return 0.0;
  const std::size_t before = formulas.rows.size();
  areaParts(view, formulas, all, prefix, description, true, scale);
  double sum = 0.0;
  for (std::size_t i = before; i < formulas.rows.size(); ++i)
    if (formulas.rows[i].size() >= 4) sum += std::atof(formulas.rows[i][3].c_str()) * 1e6;
  return sum;
}

std::vector<AreaEvidencePage> areaEvidencePages(const Document& document, const AreaTable& areas,
                                                 const AreaGeometry& geometry, double scale) {
  std::vector<AreaEvidencePage> result;
  // docs/289: the site area (敷地面積求積図) from the registered site boundary, in the same way.
  if (const auto& site = document.settings().siteBoundary) {
    if (const auto boundary = document.siteBoundaryGeometry(site->outline); boundary && boundary->vertices.size() >= 3) {
      BRepBuilderAPI_MakePolygon polygon;
      // lane draw5: the site counted (cut back to the 法42条2項 roads' setback lines; the outline when there are none)
      for (const gp_Pnt& v : boundary->counted) polygon.Add(gp_Pnt(v.X(), v.Y(), 0.0));
      polygon.Close();
      TopoDS_Shape face;
      try {
        if (polygon.IsDone()) {
          BRepBuilderAPI_MakeFace make(polygon.Wire(), true);
          // As the floors: a 1 mm prism, its volume the area and its top at Z 1.
          if (make.IsDone()) {
            BRepPrimAPI_MakePrism prism(make.Face(), gp_Vec(0, 0, 1));
            if (prism.IsDone()) face = prism.Shape();
          }
        }
      } catch (const Standard_Failure&) {}
      if (!face.IsNull()) {
        auto page = pageFor(document, "敷地面積求積図");
        auto& table = page.tables.front();
        areaParts(page.view, table, face, "S", "敷地", true, scale);
        roadSetbacks(page.view, table, document, *boundary, scale);  // lane draw4 (E-6)
        if (boundary->setbackMm2 > 0) table.notes.push_back(std::string(kSecondRoadSetbackNote) + "。");  // lane draw5
        if (!site->source.empty()) table.notes.push_back("敷地境界の資料：" + site->source);
        table.notes.push_back("寸法は mm。（　）は申請書の面積。");
        paginate(page, {"", "敷地面積 合計", "S の合計", sqm(boundary->areaMm2) + "（" + permitArea(document, boundary->areaMm2, false) + "）"});
        siteBoundaryWords(page, document, scale);  // lane refcompare2: last (it adds a table: `table` is no more)
        if (!page.view.items.empty()) result.push_back(std::move(page));
      }
    }
  }
  for (const auto& row : areas.rows) {
    const auto at = geometry.floors.find(row.level);
    if (!row.enclosedKnown || at == geometry.floors.end() || at->second.enclosed.IsNull()) continue;
    const auto& floor = at->second;
    auto page = pageFor(document, levelLabel(document, row.level) + " 床面積求積図");  // lane persona1a (U-16)
    auto& table = page.tables.front();
    areaParts(page.view, table, floor.counted, "F", "算入", true, scale);
    if (row.legalKnown) {
      if (geom::volume(floor.enclosed) - geom::volume(floor.counted) > 1.0) {
        const auto excluded = difference(floor.enclosed, floor.counted);
        areaParts(page.view, table, excluded, "X", "床なし・除外", false, scale);
        if (excluded.IsNull()) table.notes.push_back("床のない範囲の輪郭を作成できませんでした。");
      }
    } else {
      areaParts(page.view, table, floor.enclosed, "R", "壁芯参考", false, scale);
      table.notes.push_back("床面積は未評価：床・壁の範囲を確かめる（R は壁芯で囲まれた範囲）。");
    }
    if (floor.assumedFloor) table.notes.push_back(row.voidArea > 0 ? "スラブがない階は、壁芯で囲まれた所を、吹抜けの室を除いて床と仮定しています。" : "スラブがない階は、壁芯で囲まれた全面を床と仮定しています。");
    if (!floor.roomsWithoutFloor.empty()) {  // lane persona3a (K-02)
      std::string names;
      for (const auto& n : floor.roomsWithoutFloor) names += (names.empty() ? "" : "・") + n;
      table.notes.push_back(names + "：床（スラブ）が無いが室があるので、壁芯で囲まれた全部を床として入れた（床の無い階と同じ扱い）。"
                                     "吹抜けなら室を外し、床ならスラブを描きます。");
    }
    if (floor.balconyMm2 > 0)
      table.rows.push_back({"", "バルコニー加算", "面積表の加算値", sqm(floor.balconyMm2)});
    // Lane porch (docs/lanes/porch.md): the porches counted as floor on this storey, each with its rule; the others
    // say why not, once, on the lowest storey's sheet.
    bool lowest = true;
    for (const auto& other : areas.rows)
      if (other.enclosedKnown && other.elevation < row.elevation) lowest = false;
    for (const auto& p : areas.porchAreas) {
      if (p.level == row.level && p.floorMm2 > 0) {
        table.rows.push_back({"", p.name + " 加算", "ポーチの加算（根拠は注）", sqm(p.floorMm2)});
        table.notes.push_back(p.name + "：" + p.floorText);
      } else if (lowest && p.floorMm2 <= 0)
        table.notes.push_back(p.name + "：" + p.floorText);
    }
    // Lane baywindow (docs/lanes/baywindow.md): the bay windows of this storey: what counts as a row, each with the
    // values it met or missed (住指発第115号 1(10)) as a note.
    for (const auto& b : areas.bayWindowAreas) {
      if (b.level == row.level && b.floorMm2 > 0) {
        table.rows.push_back({"", b.name + " 加算", "出窓の加算（根拠は注）", sqm(b.floorMm2)});
        table.notes.push_back(b.note);
      } else if (b.floorMm2 <= 0 && b.storey == row.level)
        table.notes.push_back(b.note);
    }
    table.notes.push_back("寸法は mm（壁の中心線）。X（破線）：床が無く算入しない範囲。（　）は申請書の面積。");
    std::string sum = floor.balconyMm2 > 0 ? "F の合計 ＋ バルコニー加算" : "F の合計";
    if (floor.porchMm2 > 0) sum += " ＋ ポーチ加算";
    if (floor.bayMm2 > 0) sum += " ＋ 出窓加算";
    paginate(page, {"", "床面積 合計", sum,
                    row.legalKnown ? sqm(row.legalFloor) + "（" + permitArea(document, row.legalFloor, false) + "）" : "未評価"});
    if (!page.view.items.empty()) result.push_back(std::move(page));
  }
  if (!geometry.building.IsNull()) {
    auto page = pageFor(document, "建築面積求積図");
    auto& table = page.tables.front();
    if (!geometry.storeys.IsNull()) {
      areaParts(page.view, table, geometry.storeys, "B", "各階の重なりを整理", true, scale);
      const auto addition = difference(geometry.building, geometry.storeys);
      if (!addition.IsNull()) areaParts(page.view, table, addition, "E", "軒等の追加範囲", true, scale);
      else if (std::abs(areas.buildingArea - geom::volume(geometry.storeys)) > 1.0) {
        page = pageFor(document, "建築面積求積図");
        areaParts(page.view, page.tables.front(), geometry.building, "B", "算入範囲", true, scale);
      }
    } else areaParts(page.view, table, geometry.building, "B", "算入範囲", true, scale);
    auto& finalTable = page.tables.front();
    finalTable.notes.push_back("寸法は mm。B：各階を重ねた範囲。E：軒・庇などの出が 1 m を超えて算入する範囲。");
    for (const auto& p : areas.porchAreas) finalTable.notes.push_back(p.name + "：" + p.buildingText);  // lane porch
    for (const auto& b : areas.bayWindowAreas) finalTable.notes.push_back(b.note);  // lane baywindow
    if (!areas.buildingKnown) finalTable.notes.push_back("建築面積の合計は未評価：図は計算できた範囲。");
    paginate(page, {"", "建築面積 合計", "B・E の合計",
                    areas.buildingKnown ? sqm(areas.buildingArea) + "（" + permitArea(document, areas.buildingArea, false) + "）" : "未評価"});
    if (!page.view.items.empty()) result.push_back(std::move(page));
  }
  return result;
}
}  // namespace sbr::doc::detail
