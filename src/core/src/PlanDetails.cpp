// Lane plandetail: the plan details (平面詳細図). See PlanDetails.h and docs/lanes/plandetail.md.
//
// How the marks are placed (one pass, no mark moved after it): what makeView has drawn is what they keep off. Each mark has
// a list of places in the order a drafter would try them; the first with every word clear is taken (the fewest lines crossed
// by its own lines among the near ones), and it is an obstacle for the next. The order: what has the fewest places first (the
// openings and columns along a wall), then the clear sizes, the rooms' names, the walls' symbols, the openings' marks.
#include "sbr/doc/PlanDetails.h"
#include "FitoutMarks.h"  // lane fitout1
#include "sbr/doc/FinishLaying.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>

#include <nlohmann/json.hpp>
#include <BRepAdaptor_Surface.hxx>
#include <Bnd_Box.hxx>
#include <BRep_Tool.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Vertex.hxx>
#include <gp_Cylinder.hxx>
#include <gp_Trsf.hxx>
#include <nlohmann/json.hpp>

#include "DrawingInternal.h"
#include "MarkPlacing.h"
#include "WorkMarks.h"
#include "sbr/ConstructionWall.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/Furnishing.h"
#include "sbr/doc/InteriorDetailSheets.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/doc/SlopedCeiling.h"
#include "sbr/doc/StairWork.h"
#include "sbr/draw/SheetCheck.h"
#include "sbr/FrameLine.h"  // lane outerface1: a corner's column set to the others' faces is told by its lines

namespace sbr::doc {
namespace {
using draw::Item;
using draw::Pen;
using draw::View;
using draw::ViewSpec;
using namespace draw::placing;  // lane sitefix2: MarkPlacing.h (taken out of here)

constexpr double kGap = 0.5;            // paper mm a word keeps off lines and words (0.2 where nothing else is clear)
constexpr double kLeastSize = 300.0;    // mm: a recess shallower or a strip narrower than this has no size of its own (内法)
constexpr double kCutPen = 0.35;        // paper mm: the cut's outline, thin enough for a 9 mm layer at 1:50 to be seen
constexpr double kLayerPen = 0.13;
constexpr double kRing = 4.2;            // paper mm: the 展開図's ring, for 「A-41」 at 2.5 mm
constexpr double kSame = 2.0;           // mm: the same place on a line

std::string attr(const Object& o, const char* key) {
  const auto it = o.attributes.find(key);
  return it == o.attributes.end() ? std::string() : it->second;
}
struct Wall {
  const Object* object = nullptr;
  gp_Pnt2d a, b;       // its line (壁芯 as drawn)
  gp_Vec2d d, n;       // along it, to its left
  double length = 0, lo = 0, hi = 0;  // its faces across, from the line
  bool outer = false;
  gp_Vec2d out;        // outer: the way out
  bool setBack = false;  // outer, far behind the building's face on that side: dimensioned by itself, not in the sheet's tiers
  std::string code;
  int axis = -1;       // 0: along x, 1: along y, -1: slanted
  double along(const gp_Pnt2d& p) const { return gp_Vec2d(a, p).Dot(d); }
  double across(const gp_Pnt2d& p) const { return gp_Vec2d(a, p).Dot(n); }
  gp_Pnt2d at(double s, double t) const { return a.Translated(d * s + n * t); }
};
struct RoomHere {
  RoomInfo info;
  RoomFinish finish;
  gp_Pnt2d at;
  std::vector<gp_Pnt2d> centre, inner;
};
struct Hole {
  const OpeningRow* row = nullptr;
  std::size_t wall = 0;
  double from = 0, to = 0;  // along the wall
};

struct Clear {
  double from = 0, to = 0;                        // the faces, along the way measured
  std::vector<std::pair<double, double>> over;    // where across it the two faces look at each other
  double reach() const {
    double r = 0;
    for (const auto& [a, b] : over) r += b - a;
    return r;
  }
};
// The clear sizes of an outline along `d`: every pair of faces square to it that look at each other, once each.
std::vector<Clear> clearSizes(const std::vector<gp_Pnt2d>& poly, const gp_Vec2d& d) {
  const gp_Vec2d e(-d.Y(), d.X());
  const auto S = [&](const gp_Pnt2d& p) { return p.X() * d.X() + p.Y() * d.Y(); };
  const auto T = [&](const gp_Pnt2d& p) { return p.X() * e.X() + p.Y() * e.Y(); };
  std::vector<double> breaks;
  for (const gp_Pnt2d& p : poly) breaks.push_back(T(p));
  std::sort(breaks.begin(), breaks.end());
  std::vector<Clear> out;
  for (std::size_t k = 0; k + 1 < breaks.size(); ++k) {
    if (breaks[k + 1] - breaks[k] < 1.0) continue;
    const double t = (breaks[k] + breaks[k + 1]) / 2;
    std::vector<std::pair<double, bool>> hits;  // (where, whether that face is square to the way measured)
    for (std::size_t i = 0; i < poly.size(); ++i) {
      const gp_Pnt2d &p = poly[i], &q = poly[(i + 1) % poly.size()];
      if ((T(p) > t) == (T(q) > t)) continue;
      const double f = (t - T(p)) / (T(q) - T(p));
      const gp_Vec2d side(p, q);
      hits.push_back({S(p) + (S(q) - S(p)) * f, std::abs(side.Normalized().Dot(d)) < 0.005 && side.Magnitude() > 100.0});
    }
    std::sort(hits.begin(), hits.end());
    for (std::size_t h = 0; h + 1 < hits.size(); h += 2) {
      if (!hits[h].second || !hits[h + 1].second) continue;
      const double a = hits[h].first, b = hits[h + 1].first;
      auto same = std::find_if(out.begin(), out.end(), [&](const Clear& c) { return std::abs(c.from - a) < kSame && std::abs(c.to - b) < kSame; });
      if (same == out.end()) out.push_back({a, b, {}}), same = out.end() - 1;
      if (!same->over.empty() && std::abs(same->over.back().second - breaks[k]) < 1.0) same->over.back().second = breaks[k + 1];
      else same->over.push_back({breaks[k], breaks[k + 1]});
    }
  }
  std::vector<Clear> kept;
  for (const Clear& c : out)
    if (c.to - c.from >= kLeastSize && (c.reach() >= kLeastSize || out.size() == 1)) kept.push_back(c);
  return kept;
}

// Lane workset3: rooms by 「、」, a room being 「玄関・ホール」.
std::string joined(const std::set<std::string>& names, const char* by = "・") {
  std::string s;
  for (const std::string& n : names) s += (s.empty() ? "" : by) + n;
  return s;
}
}  // namespace

std::string planDetailTitle(const std::string& storey) { return (storey.empty() ? std::string() : storey + " ") + "平面詳細図"; }

ViewSpec planDetailSpec(const ViewSpec& floorPlan, const std::string& title, double scale) {
  ViewSpec v = floorPlan;
  v.framingPreset = kPlanDetailPreset;
  v.title = title;
  v.paperScale = v.hatchScale = scale;
  v.layerLineWidth = kLayerPen;
  v.mep = v.electrical = false;
  v.beamsAboveTo.reset();
  v.cutMarks.clear();
  v.roadSlant.reset();
  v.heightEnvelope.clear();
  return v;
}

void addPlanDetailMarks(const Document& document, const ViewSpec& spec, View& view) {
  const double sp = spec.paperScale > 0 ? spec.paperScale : 50.0;
  const double cutZ = spec.frame.Location().Z();
  gp_Trsf local;
  local.SetTransformation(spec.frame);
  const auto uv = [&](const gp_Pnt& p) {
    const gp_Pnt q = p.Transformed(local);
    return gp_Pnt2d(q.X(), q.Y());
  };
  const TextHeights heights = textHeights(document);
  const auto [storeyBottom, storeyTop] = draw::detail::storeyOfCut(document, cutZ, spec.depth);
  for (Item& i : view.items)
    if (i.pen == Pen::Cut && i.width <= 0) i.width = kCutPen;

  // --- what there is on the storey ---
  std::vector<RoomHere> rooms;
  for (RoomInfo& r : Modeler::roomsIn(document)) {
    if (r.at.Z() < storeyBottom - 1.0 || r.at.Z() >= storeyTop - 1.0) continue;
    const Object* marker = document.find(r.id);
    if (!marker || !document.isVisible(r.id)) continue;
    RoomHere h;
    h.at = uv(r.at);
    for (const gp_Pnt& p : r.centre) h.centre.push_back(uv(p));
    if (r.innerKnown)
      for (const gp_Pnt& p : r.inner) h.inner.push_back(uv(p));
    h.finish = roomFinishOf(*marker);
    h.info = std::move(r);
    rooms.push_back(std::move(h));
  }
  const auto inRoom = [&](const gp_Pnt2d& p) {
    return std::any_of(rooms.begin(), rooms.end(), [&](const RoomHere& r) { return r.info.closed && r.centre.size() >= 3 && inside(r.centre, p); });
  };
  const BuildUps codes = buildUps(document);
  const auto shown = [&](const Object& o) {
    if (o.shape.IsNull() || !document.isVisible(o.id)) return false;
    if (std::find(spec.excludeTags.begin(), spec.excludeTags.end(), o.layer) != spec.excludeTags.end()) return false;
    return spec.tags.empty() || std::find(spec.tags.begin(), spec.tags.end(), o.layer) != spec.tags.end();
  };
  std::optional<draw::detail::StoreyFloor> floor;
  if (!std::isnan(spec.wallsBelow)) floor = draw::detail::storeyFloorOf(document, spec.wallsBelow, cutZ);
  std::vector<Wall> walls;
  std::vector<const Object*> bent;  // walls with no straight line of their own
  struct Column {
    gp_Pnt2d at;
    double half, other;  // half its sides (the smaller first)
  };
  std::vector<Column> columns;
  for (const Object& o : document.objects()) {
    const std::string kind = attr(o, "kind");
    if ((kind != "wall" && kind != "column" && kind != "through_column") || !shown(o)) continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.CornerMin().Z() > cutZ || box.CornerMax().Z() < cutZ) continue;
    if (kind != "wall") {
      const gp_XYZ size = box.CornerMax().XYZ() - box.CornerMin().XYZ();
      columns.push_back({uv(gp_Pnt((box.CornerMin().XYZ() + box.CornerMax().XYZ()) / 2).Transformed(construction::toLine(document, o))), std::min(size.X(), size.Y()) / 2, std::max(size.X(), size.Y()) / 2});
      continue;
    }
    if (floor && draw::detail::lowerStoreyPart(document, o, *floor) == draw::detail::LowerStoreyPart::LeftOut) continue;
    const auto line = Modeler::wallReferenceLine(document, o);
    if (!line) {
      bent.push_back(&o);
      continue;
    }
    Wall w;
    w.object = &o;
    w.a = uv(line->first), w.b = uv(line->second);
    w.length = w.a.Distance(w.b);
    if (w.length < 1.0) continue;
    w.d = gp_Vec2d(w.a, w.b).Normalized();
    w.n = gp_Vec2d(-w.d.Y(), w.d.X());
    w.axis = std::abs(w.d.Y()) < 1e-4 ? 0 : std::abs(w.d.X()) < 1e-4 ? 1 : -1;
    w.lo = 1e300, w.hi = -1e300;
    for (TopExp_Explorer v(document.worldShape(o), TopAbs_VERTEX); v.More(); v.Next()) {
      const double t = w.across(uv(BRep_Tool::Pnt(TopoDS::Vertex(v.Current()))));
      w.lo = std::min(w.lo, t), w.hi = std::max(w.hi, t);
    }
    int left = 0, right = 0;
    for (const double f : {0.1, 0.3, 0.5, 0.7, 0.9}) {
      const bool l = inRoom(w.at(w.length * f, w.hi + 150.0)), r = inRoom(w.at(w.length * f, w.lo - 150.0));
      left += l && !r, right += r && !l;
    }
    if ((left > 0 || right > 0) && attr(o, "wall_type").rfind("interior", 0) != 0) {
      w.outer = true;
      w.out = left >= right ? -w.n : w.n;
    }
    if (const auto it = codes.ofObject.find(o.id); it != codes.ofObject.end()) w.code = it->second;
    walls.push_back(std::move(w));
  }
  // The ways out by the walls' ends where the storey has no rooms to tell by: from its middle.
  if (std::none_of(rooms.begin(), rooms.end(), [](const RoomHere& r) { return r.info.closed; })) {
    Box2 all;
    for (const Wall& w : walls) all.add(w.a), all.add(w.b);
    for (Wall& w : walls) {
      if (w.axis < 0) continue;
      const double c = w.axis == 0 ? w.a.Y() : w.a.X(), lo = w.axis == 0 ? all.y0 : all.x0, hi = w.axis == 0 ? all.y1 : all.x1;
      if (c - lo > 200.0 && hi - c > 200.0) continue;  // (a wall's line may reach past the corner by its half)
      const double way = c - lo <= 200.0 ? -1.0 : 1.0;
      w.outer = true;
      w.out = w.axis == 0 ? gp_Vec2d(0, way) : gp_Vec2d(way, 0);
    }
  }
  const OpeningSchedule schedule = openingSchedule(document);
  std::vector<Hole> holes;
  const auto past = draw::detail::wallsPastStorey(document, storeyBottom, storeyTop);  // lane houses6a
  for (const OpeningRow& r : schedule.rows) {
    if (r.storeyZ() < storeyBottom - 1.0 || (r.bottom >= storeyTop - 1.0 && !past.count(r.host))) continue;
    for (std::size_t k = 0; k < walls.size(); ++k) {
      if (walls[k].object->id != r.host) continue;
      const double c = walls[k].along(uv(gp_Pnt(r.center.X(), r.center.Y(), cutZ)));
      holes.push_back({&r, k, c - r.width / 2, c + r.width / 2});
    }
  }

  // The tiers over the drawing and on its right are of the faces there; a wall set back from them (an L-shaped house) has
  // its openings' sizes by itself. (Under and on the left the tiers have every grid line of the storey.)
  for (Wall& w : walls) {
    if (!w.outer || w.axis < 0 || w.out.X() + w.out.Y() < 0.5) continue;
    for (const Wall& o : walls)
      if (o.outer && o.axis == w.axis && o.out.Dot(w.out) > 0.5 && gp_Vec2d(w.a, o.a).Dot(w.out) > 1500.0) w.setBack = true;
  }
  view.outerOpenings.erase(std::remove_if(view.outerOpenings.begin(), view.outerOpenings.end(), [&](const View::WallOpening& o) {
    const gp_Pnt2d mid((o.a.XY() + o.b.XY()) / 2);
    return std::any_of(holes.begin(), holes.end(), [&](const Hole& h) {
      return walls[h.wall].setBack && mid.Distance(uv(gp_Pnt(h.row->center.X(), h.row->center.Y(), cutZ))) < 1.0;
    });
  }), view.outerOpenings.end());

  // --- the lines the sizes start from: the grid lines, else (none in the model) the outer walls' centres ---
  if (spec.grid && view.grids.empty()) {
    for (const Wall& w : walls) {
      if (!w.outer || w.axis < 0) continue;
      const int family = w.axis == 0 ? 1 : 0;  // a line across y is a y line
      const double c = family == 1 ? w.a.Y() : w.a.X();
      if (std::any_of(view.grids.begin(), view.grids.end(), [&](const draw::GridMark& g) {
            return g.family == family && std::abs((family == 1 ? g.point.Y() : g.point.X()) - c) < 1.0;
          }))
        continue;
      draw::GridMark g;
      g.family = family;
      g.point = w.a;
      g.direction = family == 1 ? gp_Dir2d(1, 0) : gp_Dir2d(0, 1);
      g.inPlan = true;
      view.grids.push_back(g);
    }
    if (!view.grids.empty()) view.calculationNotes.push_back("通り芯がモデルに無いため、外壁の壁芯（一点鎖線）を寸法の基準にしています。");
  }
  std::array<std::vector<double>, 2> axes;
  for (const draw::GridMark& g : view.grids)
    if (g.inPlan && (g.family == 0 || g.family == 1)) axes[static_cast<std::size_t>(g.family)].push_back(g.family == 1 ? g.point.Y() : g.point.X());
  for (auto& a : axes) std::sort(a.begin(), a.end());
  const auto onAxis = [&](int family, double c) {
    return std::any_of(axes[static_cast<std::size_t>(family)].begin(), axes[static_cast<std::size_t>(family)].end(), [&](double a) { return std::abs(a - c) < kSame; });
  };

  // --- the columns off the grid lines ---
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> toldAcross;  // lane sitefix3 (C-5): what the walls' chains have sized, on the wall lines
  std::vector<std::vector<double>> columnsIn(walls.size());  // along each wall
  std::vector<std::pair<gp_Pnt2d, int>> loneColumns;           // (where, the family it is off)
  bool flush = false;  // a column whose face is an opening's end: told by the opening
  for (const auto& [c, half, other] : columns) {
    (void)other;
    bool any = false;
    for (std::size_t k = 0; k < walls.size(); ++k) {
      const Wall& w = walls[k];
      const double s = w.along(c), t = w.across(c);
      if (s < -200.0 || s > w.length + 200.0 || t < w.lo - 1.0 || t > w.hi + 1.0) continue;
      any = true;
      // At a wall's end a column belongs to the corner: told by the wall across it, or by the wall's own end.
      if (w.axis >= 0 ? onAxis(w.axis, w.axis == 0 ? c.X() : c.Y()) : s < 200.0 || s > w.length - 200.0) continue;
      if (std::any_of(holes.begin(), holes.end(), [&](const Hole& h) {
            return h.wall == k && (std::abs(h.from - half - s) < 8.0 || std::abs(h.to + half - s) < 8.0);
          })) {
        flush = true;
        continue;
      }
      if (std::none_of(columnsIn[k].begin(), columnsIn[k].end(), [&](double x) { return std::abs(x - s) < kSame; })) columnsIn[k].push_back(s);
      if (w.outer && w.axis >= 0 && !w.setBack)  // in the outer walls' tier, as an opening of no width (its centre)
        view.outerOpenings.push_back({c, c, w.out, true});
    }
    if (!any)
      for (const int family : {0, 1})
        if (!onAxis(family, family == 0 ? c.X() : c.Y())) loneColumns.push_back({c, family});
  }

  // Lane furniture1: the 造作, seen from above; what is over the cut dashed (「破線：切断面より上の造作」).
  struct Made {
    FurnishingInfo info;
    gp_Pnt2d at;  // the middle of it
  };
  std::vector<Made> made;
  for (FurnishingInfo& f : furnishingsIn(document)) {
    const double z = f.place.TranslationPart().Z();
    const Object* object = document.find(f.id);
    if (!object || !shown(*object) || z < storeyBottom - 700.0 || z >= storeyTop - 700.0) continue;
    const auto box = [&](double depth, double from, double top) {
      const double w = f.spec.width / 2;
      Item i;
      i.kind = Item::Kind::Polyline;
      i.closed = true;
      i.pen = z + top > cutZ + 1.0 ? Pen::Hidden : Pen::Visible;
      if (i.pen == Pen::Hidden) i.legend = "切断面より上の造作";
      i.width = 0.18;
      for (const gp_Pnt& p : {f.at(-w, -from, 0), f.at(w, -from, 0), f.at(w, -depth, 0), f.at(-w, -depth, 0)}) i.points.push_back(uv(p));
      view.items.push_back(std::move(i));
    };
    const FurnishingSpec& s = f.spec;
    if (s.kind == "closet") {
      if (s.middle > 0) box(s.depth, 0, s.middle);
      if (s.upperDepth > 0) box(s.upperDepth, 0, s.height);
    } else if (furnishingBar(s.kind)) {
      box(s.depth + s.board / 2, s.depth - s.board / 2, furnishingTop(s));
    } else if (s.kind == "shelf" && s.tiers > 1 && z + s.mount + s.board < cutZ && z + furnishingTop(s) > cutZ) {
      box(s.depth, 0, s.mount + s.board);  // cut through: its lower boards are seen
    } else if (s.kind == "niche") {  // lane fitout1: in the wall
      box(0, -s.depth, z + s.mount < cutZ && z + furnishingTop(s) > cutZ ? 0.0 : furnishingTop(s));
    } else if (furnishingSmall(s.kind) && z + s.mount < cutZ) {
      box(s.depth, 0, std::min(furnishingTop(s), cutZ - z));
    } else {
      box(s.depth, 0, furnishingTop(s));
    }
    for (Item& i : backingInPlan(f, sp, uv)) view.items.push_back(std::move(i));  // lane fitout1
    const gp_Pnt middle = f.at(0, -furnishingReach(s) / 2, 0);
    made.push_back({std::move(f), uv(middle)});
  }

  // --- placing ---
  Ground ground(view.items, sp);
  Box2 building;  // as the sheet's layout reads it (DrawingSheet.cpp): the tiers stand off this
  for (const Item& i : view.items)
    if (i.pen == Pen::Cut || i.pen == Pen::Visible || i.pen == Pen::Fill)
      if (i.kind != Item::Kind::Text) {
        const Box2 b = boxOf(i, sp);
        if (!b.empty()) building.add({b.x0, b.y0}), building.add({b.x1, b.y1});
      }
  // The first tier's values stand on its line: under the building and on its right they come 3.5 mm towards it.
  const double free = (kPlanDetailBand - 0.7) * sp, valued = (kPlanDetailBand - 1.0 - heights.dimension - 0.3) * sp;
  const Box2 limit{building.x0 - free, building.y0 - valued, building.x1 + valued, building.y1 + free};
  // Of a drawing in parts: what is measured in this part.
  const auto here = [&](const gp_Pnt2d& p) {
    return !spec.window || (p.X() >= (*spec.window)[0] && p.X() <= (*spec.window)[2] && p.Y() >= (*spec.window)[1] && p.Y() <= (*spec.window)[3]);
  };
  std::set<std::string> noSize, noName, noWall, noMark, noFinish, noPlace;
  const auto keep = [&](std::vector<Item>&& items) {
    for (Item& i : items) {
      ground.add(i);
      view.items.push_back(std::move(i));
    }
  };
  const auto within = [&](const std::vector<Item>& items) { return insideBox(items, limit, sp); };
  // A chain by a wall: at the distances and on the sides given, the place with the least crossed; near first.
  const auto placeBy = [&](const Chain& c, const std::vector<Side>& sides, double from, double to) {
    auto placed = placeChain(c, sides, from, to, ground, sp, heights.dimension, within);
    if (placed) keep(std::move(*placed));
    return placed.has_value();
  };

  // 1. The openings and the columns along the inner walls (from the nearest grid line) and along the slanted ones (from the
  //    wall's end). The square outer walls' are in the sheet's tiers.
  for (std::size_t k = 0; k < walls.size(); ++k) {
    const Wall& w = walls[k];
    if (w.outer && w.axis >= 0 && !w.setBack) continue;
    std::vector<double> starts;  // along the wall
    if (w.axis >= 0) {
      const gp_Vec2d unit = w.axis == 0 ? gp_Vec2d(1, 0) : gp_Vec2d(0, 1);
      for (const double c : axes[static_cast<std::size_t>(w.axis)]) starts.push_back((c - (w.axis == 0 ? w.a.X() : w.a.Y())) * unit.Dot(w.d));
    }
    if (starts.empty()) {
      // Its ends where its line meets the lines of the walls there (a mitred wall's own body starts at a face).
      starts = {0.0, w.length};
      std::array<const Wall*, 2> by{};
      for (const std::size_t end : {std::size_t{0}, std::size_t{1}}) {
        double least = 400.0;
        for (const Wall& o : walls) {
          const double turn = w.d.Crossed(o.d);
          if (&o == &w || std::abs(turn) < 0.1) continue;
          const double s = gp_Vec2d(w.a, o.a).Crossed(o.d) / turn, on = o.along(w.at(s, 0));
          const double away = std::abs(s - (end == 0 ? 0.0 : w.length));
          if (on < -400.0 || on > o.length + 400.0 || away >= least) continue;
          least = away, starts[end] = s, by[end] = &o;
        }
        // Where the building turns from a square outer wall into this one: in that side's tier, when no grid line is there.
        if (w.outer && by[end] && by[end]->outer && by[end]->axis >= 0) {
          const gp_Pnt2d corner = w.at(starts[end], 0);
          const int family = by[end]->axis;
          if (!onAxis(family, family == 0 ? corner.X() : corner.Y())) view.outerOpenings.push_back({corner, corner, by[end]->out, true});
        }
      }
    }
    std::sort(starts.begin(), starts.end());
    std::vector<std::vector<double>> needed;  // the points of each, from its start
    const auto need = [&](double from, double to) {
      double start = starts.front(), least = 1e300;
      for (const double s : starts) {
        const double away = s <= from + kSame ? from - s : s >= to - kSame ? s - to : 1e299;
        if (away < least) least = away, start = s;
      }
      std::vector<double> p{start, from};
      if (to - from > kSame) p.push_back(to);
      needed.push_back(p);
    };
    for (const Hole& h : holes)
      if (h.wall == k) need(h.from, h.to);
    for (const double c : columnsIn[k]) need(c, c);
    if (w.axis < 0) needed.push_back({starts.front(), starts.back()});  // a slanted wall's own length, by its line
    for (auto& p : needed) std::sort(p.begin(), p.end());
    std::sort(needed.begin(), needed.end());
    std::vector<std::vector<double>> chains;  // those that run over one another as one
    for (const auto& p : needed) {
      if (!chains.empty() && p.front() < chains.back().back() - kSame) chains.back().insert(chains.back().end(), p.begin(), p.end());
      else chains.push_back(p);
      std::sort(chains.back().begin(), chains.back().end());
    }
    for (auto& p : chains) {
      if (w.axis >= 0)
        for (const double s : starts)
          if (s > p.front() && s < p.back() && std::none_of(holes.begin(), holes.end(), [&](const Hole& h) {
                return h.wall == k && s > h.from + kSame && s < h.to - kSame;  // an opening's width is one size
              }))
            p.push_back(s);
      std::sort(p.begin(), p.end());
      p.erase(std::unique(p.begin(), p.end(), [](double x, double y) { return std::abs(x - y) < kSame; }), p.end());
      if (p.size() < 2) continue;
      if (!here(w.at((p.front() + p.back()) / 2, 0))) continue;
      Chain c{w.a, w.d, w.n, p};
      std::vector<Side> sides{{w.hi, 1.0}, {w.lo, -1.0}};
      if (w.outer && w.out.Dot(w.n) < 0) std::swap(sides[0], sides[1]);
      if (placeBy(c, sides, 3.5, 16.0)) {
        for (std::size_t q = 0; q + 1 < p.size(); ++q) toldAcross.push_back({w.at(p[q], 0), w.at(p[q + 1], 0)});
      } else {
        for (const Hole& h : holes)
          if (h.wall == k && h.from >= p.front() - kSame && h.to <= p.back() + kSame && !h.row->mark.empty()) noPlace.insert(h.row->mark);
        if (std::none_of(holes.begin(), holes.end(), [&](const Hole& h) { return h.wall == k; })) noPlace.insert("壁の中の柱");
      }
    }
  }
  for (const auto& [c, family] : loneColumns) {
    const auto& lines = axes[static_cast<std::size_t>(family)];
    if (lines.empty() || !here(c)) continue;
    const double at = family == 0 ? c.X() : c.Y();
    const double start = *std::min_element(lines.begin(), lines.end(), [&](double a, double b) { return std::abs(a - at) < std::abs(b - at); });
    Chain chain{c, family == 0 ? gp_Vec2d(1, 0) : gp_Vec2d(0, 1), family == 0 ? gp_Vec2d(0, 1) : gp_Vec2d(-1, 0),
                {std::min(0.0, start - at), std::max(0.0, start - at)}};
    if (!placeBy(chain, {{60.0, 1.0}, {-60.0, -1.0}}, 2.0, 12.0)) noPlace.insert("独立柱");
  }

  // Lane sitefix3 (B-13): the stairs that start on this storey: each straight flight's treads along the walking line, from the
  // nearest grid line; the risers, winders and width in the notes.
  std::vector<std::string> stairNotes;
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "stair" || !shown(o)) continue;
    const auto stair = stairInWorld(document, o);
    if (!stair || ((stair->base < storeyBottom - 700.0 || stair->base >= storeyTop - 700.0) && !outsideStairOf(document, *stair, storeyBottom))) continue;
    const std::string name = shownName(o.name);
    bool any = false;
    for (const StairFlight& f : stairFlights(*stair)) {
      const gp_Pnt2d from = uv(gp_Pnt(f.from.X(), f.from.Y(), cutZ)), to = uv(gp_Pnt(f.from.X() + f.along.X(), f.from.Y() + f.along.Y(), cutZ));
      const gp_Vec2d along(from, to), side(-along.Y(), along.X());
      if (!here(from.Translated(along * (f.length / 2)))) continue;
      any = true;
      // (said whose: a wall can stand between it and the flight) Lane drawpolish3 (例題K 1FL 平面詳細図): not where the flight is
      // too short for it (about 40 mm of words on paper): the sheet put the words past the flight, in the 玄関収納 beside it.
      const std::string words = (f.length / sp > 42.0 ? "階段の" : "") + flightWords(f);
      const std::vector<Side> sides{{stair->width / 2, 1.0}, {-stair->width / 2, -1.0}};
      const Chain alone{from, along, side, {0.0, f.length}, {words}};
      const int family = std::abs(along.Y()) < 1e-4 ? 0 : std::abs(along.X()) < 1e-4 ? 1 : -1;
      bool done = false;
      if (family >= 0 && !axes[static_cast<std::size_t>(family)].empty()) {
        std::vector<double> starts;
        for (const double c : axes[static_cast<std::size_t>(family)]) starts.push_back((c - (family == 0 ? from.X() : from.Y())) * (family == 0 ? along.X() : along.Y()));
        Chain fromGrid{from, along, side, nearestChains(starts, {{0.0, f.length}}).front(), {}};
        // A grid line on the flight's own end: no size of 0. (Lane codereview2: exactly on it, too: the end was there twice.)
        for (double& at : fromGrid.points) {
          if (std::abs(at) < kSame) at = 0.0;
          else if (std::abs(at - f.length) < kSame) at = f.length;
        }
        fromGrid.points.erase(std::unique(fromGrid.points.begin(), fromGrid.points.end()), fromGrid.points.end());
        for (std::size_t k = 0; k + 1 < fromGrid.points.size(); ++k) fromGrid.words.push_back(std::abs(fromGrid.points[k]) < kSame ? words : std::string());
        done = placeBy(fromGrid, sides, 1.5, 14.0);
      }
      if (done || placeBy(alone, sides, 1.5, 14.0)) continue;
      noPlace.insert((name.empty() ? std::string("階段") : name) + "（" + words + "）");
    }
    if (any || stairFlights(*stair).empty()) stairNotes.push_back(stairWorkNote(name, *stair));
  }

  // Lane sitefix2 (B-15): a column free in a room named with its size, and the grid lines it is on (its sizes off them above).
  std::set<std::pair<long long, long long>> freeTold;
  for (const Column& column : columns) {
    const gp_Pnt2d& c = column.at;
    if (!here(c) || std::any_of(walls.begin(), walls.end(), [&](const Wall& w) {
          const double s = w.along(c), t = w.across(c);
          return s >= -200.0 && s <= w.length + 200.0 && t >= w.lo - 1.0 && t <= w.hi + 1.0;
        }))
      continue;
    if (!freeTold.insert({std::llround(c.X()), std::llround(c.Y())}).second) continue;
    std::string on;
    for (const draw::GridMark& g : view.grids)
      if (g.inPlan && !g.name.empty() && std::abs((g.family == 0 ? g.point.X() - c.X() : g.point.Y() - c.Y())) < kSame) on += (on.empty() ? "" : "・") + g.name;
    const std::string size = "独立柱 " + thousands(2 * column.half) + "×" + thousands(2 * column.other);
    std::optional<std::vector<Item>> placed;
    for (const std::string& words : {size + (on.empty() ? "" : "（" + on + "）"), size}) {
      if ((placed = placeWordNear(c, words, heights.dimension, ground, sp, 22.0, within))) break;
    }
    if (placed) keep(std::move(*placed));
    else noPlace.insert(size + (on.empty() ? "" : "（" + on + "）"));
  }

  // Lane sitefix2 (A-7): a balcony's depth (from the wall's grid line and its face) and width.
  for (const Object& o : document.objects()) {
    if (attr(o, "kind") != "balcony" || !document.isVisible(o.id)) continue;
    const auto b = nlohmann::json::parse(attr(o, "balcony"), nullptr, false);
    if (!b.is_object() || !b.contains("top") || !b.contains("outline") || !b.at("outline").is_array()) continue;
    const double top = b.value("top", 0.0);
    if (top < storeyBottom - 800.0 || top > cutZ) continue;  // of another storey
    const auto face = b.value("face", std::vector<double>{}), out = b.value("out", std::vector<double>{});
    if (face.size() < 2 || out.size() < 2) continue;
    const gp_Pnt2d f = uv(gp_Pnt(face[0], face[1], cutZ));
    const gp_Vec2d d(f, uv(gp_Pnt(face[0] + out[0], face[1] + out[1], cutZ)));
    const int depthFamily = std::abs(d.X()) > 0.999 ? 0 : std::abs(d.Y()) > 0.999 ? 1 : -1;
    if (depthFamily < 0) continue;
    Box2 area;
    for (const auto& p : b.at("outline"))
      if (p.is_array() && p.size() >= 2) area.add(uv(gp_Pnt(p[0].get<double>(), p[1].get<double>(), cutZ)));
    if (area.empty() || !here({(area.x0 + area.x1) / 2, (area.y0 + area.y1) / 2})) continue;
    const auto lo = [&](int family) { return family == 0 ? area.x0 : area.y0; };
    const auto hi = [&](int family) { return family == 0 ? area.x1 : area.y1; };
    bool done = true;
    for (const int family : {depthFamily, 1 - depthFamily}) {
      std::vector<double> p{lo(family), hi(family)};
      if (const auto found = nearestChains(axes[static_cast<std::size_t>(family)], {{p[0], p[1]}}, kSame); !found.empty()) p = found.front();
      p.erase(std::unique(p.begin(), p.end(), [](double x, double y) { return std::abs(x - y) < kSame; }), p.end());
      const double a = lo(1 - family), e = hi(1 - family);
      const Chain chain = family == 0 ? Chain{gp_Pnt2d(0, 0), gp_Vec2d(1, 0), gp_Vec2d(0, 1), p} : Chain{gp_Pnt2d(0, 0), gp_Vec2d(0, 1), gp_Vec2d(-1, 0), p};
      const double n = family == 0 ? 1.0 : -1.0;
      done = placeBy(chain, {{n * a, n}, {n * e, -n}}, 2.5, std::max(4.0, (e - a) / sp - 2.5)) && done;
    }
    if (!done) noPlace.insert((o.name.empty() ? std::string("バルコニー") : o.name) + "（出 " + thousands(hi(depthFamily) - lo(depthFamily)) + "・幅 " +
                              thousands(hi(1 - depthFamily) - lo(1 - depthFamily)) + "）");
  }

  // Lane sitefix2 (B-8): the fittings on the walls, from the nearest grid line.
  for (const std::string& name : addWallFittingPlaces(document, spec, view, [&](const Chain& c, const std::vector<Side>& sides) { return placeBy(c, sides, 2.5, 14.0); }))
    noPlace.insert(name);

  // 2. The rooms' clear sizes between the finished faces, both ways of each room, near a wall of it.
  for (const RoomHere& r : rooms) {
    if (!here(r.at)) continue;
    gp_Vec2d way(1, 0);
    double longest = 0;
    // No simple outline between the faces (a wall ending free in the room): the two sizes through the room's marker, from
    // the walls' faces on either side of it.
    const bool byWalls = r.inner.size() < 3;
    if (!r.info.closed || (byWalls && r.centre.size() < 3)) {
      noSize.insert(r.info.name);
      continue;
    }
    const std::vector<gp_Pnt2d>& outline = byWalls ? r.centre : r.inner;
    for (std::size_t i = 0; i < outline.size(); ++i) {
      const gp_Vec2d side(outline[i], outline[(i + 1) % outline.size()]);
      if (side.Magnitude() > longest) longest = side.Magnitude(), way = side.Normalized();
    }
    if (std::abs(way.X()) < std::abs(way.Y())) way = gp_Vec2d(way.Y(), -way.X());
    if (way.X() < 0) way.Reverse();
    Box2 area;
    for (const gp_Pnt2d& p : outline) area.add(p);
    for (const gp_Vec2d& d : {way, gp_Vec2d(-way.Y(), way.X())}) {
      const gp_Vec2d e(-d.Y(), d.X());
      std::vector<Clear> sizes;
      if (!byWalls) {
        sizes = clearSizes(r.inner, d);
      } else {
        const double s0 = r.at.X() * d.X() + r.at.Y() * d.Y(), t0 = r.at.X() * e.X() + r.at.Y() * e.Y();
        Clear c{-1e300, 1e300, {{-1e300, 1e300}}};
        for (const Wall& w : walls) {
          if (std::abs(w.d.Dot(d)) > 0.005) continue;
          const double t1 = w.a.X() * e.X() + w.a.Y() * e.Y(), t2 = w.b.X() * e.X() + w.b.Y() * e.Y();
          if (std::min(t1, t2) > t0 || std::max(t1, t2) < t0) continue;
          const double line = w.a.X() * d.X() + w.a.Y() * d.Y(), turned = w.n.Dot(d);
          const double f1 = line + std::min(w.lo * turned, w.hi * turned), f2 = line + std::max(w.lo * turned, w.hi * turned);
          const bool before = f2 <= s0, after = f1 >= s0;
          if ((before && f2 > c.from) || (after && f1 < c.to)) (before ? c.from : c.to) = before ? f2 : f1;
        }
        // Across it, as far as nothing else stands between: the walls there and the room's own outline.
        for (const Wall& w : walls)
          for (const double q : {w.lo, w.hi})
            for (const gp_Pnt2d& p : {w.at(0, q), w.at(w.length, q)}) {
              const double s = p.X() * d.X() + p.Y() * d.Y(), t = p.X() * e.X() + p.Y() * e.Y();
              if (s < c.from - 1.0 || s > c.to + 1.0) continue;
              if (t <= t0) c.over[0].first = std::max(c.over[0].first, t);
              else c.over[0].second = std::min(c.over[0].second, t);
            }
        if (c.from > -1e299 && c.to < 1e299 && c.over[0].first > -1e299 && c.over[0].second < 1e299 && c.to - c.from >= kLeastSize) sizes.push_back(c);
        else noSize.insert(r.info.name);
      }
      for (const Clear& c : sizes) {
        // Lane sitefix3 (C-5): an opening as wide as the room, on the wall beside it, has this very size already (the same
        // 780 was written twice, one over the other).
        if (std::any_of(toldAcross.begin(), toldAcross.end(), [&](const auto& told) {
              const auto on = [](const gp_Pnt2d& p, const gp_Vec2d& v) { return p.X() * v.X() + p.Y() * v.Y(); };
              const double s0 = std::min(on(told.first, d), on(told.second, d)), s1 = std::max(on(told.first, d), on(told.second, d));
              if (std::abs(s0 - c.from) > 2.0 || std::abs(s1 - c.to) > 2.0) return false;
              const double t0 = on(told.first, e);
              return std::any_of(c.over.begin(), c.over.end(), [&](const auto& o) { return t0 > o.first - 300.0 && t0 < o.second + 300.0; });
            }))
          continue;
        const std::vector<Item> around = ground.near(area);
        std::optional<std::vector<Item>> best;
        double cost = 1e300;
        for (const double gap : {kGap, 0.2}) {
          for (const auto& [lo, hi] : c.over)
            for (double t = lo + 0.8 * sp; t <= hi - 0.8 * sp; t += 0.5 * sp) {
              const Chain chain{gp_Pnt2d(0, 0), d, e, {c.from, c.to}};
              std::vector<Item> lines = chainLines(chain, t, std::nullopt, sp);
              auto values = chainValues(chain, t, lines, around, sp, heights.dimension, gap, true);
              if (!values || !draw::textFitsInside(values->front(), outline, sp, 0.2)) continue;
              const auto crossed = tryPlace(lines, around, sp, gap);
              if (!crossed) continue;
              const double fromWall = std::min(t - lo, hi - t) / sp;
              const double own = *crossed * 2.0 + std::abs(fromWall - 4.0) * 0.4;
              if (own >= cost) continue;
              cost = own;
              lines.insert(lines.end(), values->begin(), values->end());
              best = std::move(lines);
            }
          if (best) break;
        }
        if (best) keep(std::move(*best));
        else noSize.insert(r.info.name);
      }
    }
  }

  // Lane workset2 (例題K: nothing on either storey's sheet showed where the floor is open): a 吹抜け crossed (×) on its own storey, and
  // dashed on the one under it, named 「上部吹抜け」.
  for (const VoidRoom& v : voidRooms(document)) {
    const Object* marker = document.find(v.id);
    if (!marker || !document.isVisible(v.id)) continue;
    const bool own = std::any_of(rooms.begin(), rooms.end(), [&](const RoomHere& r) { return r.info.id == v.id; });
    const auto all = Modeler::roomsIn(document);
    const auto room = std::find_if(all.begin(), all.end(), [&](const RoomInfo& r) { return r.id == v.id; });
    // (the storey right under it: its top is the void's floor)
    if (room == all.end() || (!own && std::abs(room->at.Z() - storeyTop) > 600.0)) continue;
    const auto dashed = [&](const gp_Pnt2d& a, const gp_Pnt2d& b) {
      Item i;
      i.kind = Item::Kind::Line;
      i.pen = Pen::Hidden;
      i.points = {a, b};
      i.legend = own ? "吹抜け（床なし）" : "上部吹抜け";
      return i;
    };
    const auto& ring = room->innerKnown && room->inner.size() >= 3 ? room->inner : room->centre;
    Box2 area;
    for (const gp_Pnt& p : ring) area.add(uv(p));
    std::vector<Item> lines;
    if (own) {
      for (const auto& p : v.parts) {
        const gp_Pnt2d a = uv(gp_Pnt(p[0], p[1], 0)), b = uv(gp_Pnt(p[2], p[3], 0));
        lines.push_back(dashed(a, b)), lines.push_back(dashed(gp_Pnt2d(a.X(), b.Y()), gp_Pnt2d(b.X(), a.Y())));
      }
    } else {
      for (std::size_t i = 0; i < ring.size(); ++i) lines.push_back(dashed(uv(ring[i]), uv(ring[(i + 1) % ring.size()])));
      const std::vector<Item> around = ground.near(area);
      std::optional<Item> name;
      for (double y = area.y1 - 2.5 * sp; y > area.y0 && !name; y -= 1.0 * sp)
        for (double x = area.x0 + 8.0 * sp; x < area.x1 - 8.0 * sp && !name; x += 1.0 * sp) {
          Item t = word(Pen::Text, gp_Pnt2d(x, y), "上部吹抜け", 2.5);
          if (draw::textIsClear(t, around, sp, kGap) && draw::textIsClear(t, lines, sp, kGap)) name = std::move(t);
        }
      if (name) lines.push_back(std::move(*name));
      else view.calculationNotes.push_back("破線の四角：上部吹抜け。");
    }
    keep(std::move(lines));
  }

  // 3. The rooms' names with their floor's symbol and heights.
  const auto earth = earthFloorsIn(document);
  for (const RoomHere& r : rooms) {
    if (!here(r.at)) continue;
    std::vector<std::string> under;
    const auto code = codes.floorOf.find(r.info.id);
    if (code != codes.floorOf.end()) under.push_back(code->second);
    else if (!isVoidRoom(r.info.name, r.finish.use)) noFinish.insert(r.info.name);  // lane drawreview7: a void has no floor
    // base503 (例題N 主寝室: no height at all under its 勾配天井): the average, as the sections and the 展開図 write it.
    if (const auto slope = r.finish.slopedCeiling ? slopedCeiling(document, r.info, r.finish) : std::nullopt)
      under.push_back((slope->highest - slope->lowest < 1.0 ? "CH=" : "平均CH=") + thousands(slope->average));
    else if (r.finish.ceilingHeight > 0) under.push_back("CH=" + thousands(r.finish.ceilingHeight));
    // (A part of the room as an earth floor has its own FL written in it.)
    const bool partEarth = std::any_of(earth.begin(), earth.end(), [&](const EarthFloorShape& f) { return f.room == r.info.id && !f.whole; });
    if (r.finish.floorOffset && !partEarth && !isVoidRoom(r.info.name, r.finish.use)) {  // lane workset3: a void has no floor to be at a height
      const long long f = std::llround(*r.finish.floorOffset);
      under.push_back(f == 0 ? std::string("FL±0") : "FL" + std::string(f > 0 ? "+" : "-") + std::to_string(std::llabs(f)));
    }
    struct Layout {
      std::vector<std::string> lines;
      double name;
    };
    std::vector<Layout> layouts;
    // Lane detailrest2: with the walls' finish after the floor's; where that finds no place, without it (it is in the 仕上げ表).
    const auto wallCode = codes.wallOf.find(r.info.id);
    std::string all;
    for (const bool withWall : {true, false}) {
      if (withWall && wallCode == codes.wallOf.end()) continue;
      std::vector<std::string> words = under;
      if (withWall) words.insert(words.begin() + (code != codes.floorOf.end() ? 1 : 0), wallCode->second);
      std::string one;
      for (const std::string& u : words) one += (one.empty() ? "" : " ") + u;
      if (all.empty()) all = one;
      std::vector<std::string> stacked{r.info.name};
      stacked.insert(stacked.end(), words.begin(), words.end());
      layouts.push_back({one.empty() ? std::vector<std::string>{r.info.name} : std::vector<std::string>{r.info.name, one}, heights.room});
      layouts.push_back({stacked, heights.room});
      layouts.push_back({stacked, 2.5});
      if (!one.empty()) layouts.push_back({{r.info.name + " " + one}, 2.5});
    }
    if (code != codes.floorOf.end()) layouts.push_back({{r.info.name, code->second}, 2.5});
    layouts.push_back({{r.info.name}, 2.5});
    const std::vector<gp_Pnt2d>& outline = r.inner.size() >= 3 ? r.inner : r.centre;
    Box2 area;
    for (const gp_Pnt2d& p : outline) area.add(p);
    if (area.empty()) area = Box2{r.at.X() - 900, r.at.Y() - 900, r.at.X() + 900, r.at.Y() + 900};
    const std::vector<Item> around = ground.near(area.grown(2.0 * sp));
    std::optional<std::vector<Item>> best;
    std::size_t used = 0;
    for (std::size_t l = 0; l < layouts.size() && !best; ++l) {
      double cost = 1e300;
      const double step = 0.7 * sp;
      for (double y = area.y0; y <= area.y1; y += step)
        for (double x = area.x0; x <= area.x1; x += step) {
          const double away = std::hypot(x - r.at.X(), y - r.at.Y());
          if (away >= cost) continue;
          std::vector<Item> tag;
          bool clear = true;
          const double pitch = 3.4 * sp, top = y + pitch * (static_cast<double>(layouts[l].lines.size()) - 1) / 2;
          for (std::size_t k = 0; k < layouts[l].lines.size() && clear; ++k) {
            Item t = word(Pen::Text, gp_Pnt2d(x, top - pitch * static_cast<double>(k)), layouts[l].lines[k], k == 0 ? layouts[l].name : 2.5);
            clear = (outline.size() < 3 || draw::textFitsInside(t, outline, sp, 0.3)) && draw::textIsClear(t, around, sp, l + 1 < layouts.size() ? kGap : 0.2);
            tag.push_back(std::move(t));
          }
          if (!clear) continue;
          cost = away;
          best = std::move(tag);
          used = l;
        }
    }
    if (best) {
      if (used + 2 >= layouts.size() && !under.empty()) noName.insert(r.info.name + "（" + all + "）");  // the name alone, or without its CH
      keep(std::move(*best));
    } else {
      view.bracingMarks.push_back({r.at, r.info.name + (all.empty() ? "" : " " + all), 2.5, false, true, false, {}, {}});  // led out by the sheet's layout
    }
  }

  // Lane furniture1: the 造作's marks, as the 造作の図 and the 造作表 have them.
  for (const Made& m : made) {
    if (!here(m.at)) continue;
    std::optional<std::vector<Item>> placed;
    const std::string high = furnishingGuard(m.info.spec.kind) ? " H=" + thousands(furnishingTop(m.info.spec)) : std::string();  // lane fitout1
    for (const std::string& words : {m.info.spec.mark + " " + m.info.label + high, m.info.spec.mark + high})
      if ((placed = placeWordNear(m.at, words, heights.dimension, ground, sp, 14.0, within))) break;
    if (placed) keep(std::move(*placed));
    else noPlace.insert(m.info.spec.mark + "（" + m.info.label + "）");
  }

  std::vector<std::string> layingNotes;  // lane fitout1: the way the floors' boards run
  {
    std::vector<LayingRoom> laid;
    for (const RoomHere& r : rooms)
      if (here(r.at) && !isVoidRoom(r.info.name, r.finish.use)) laid.push_back({r.info.name, r.finish.floor, r.finish.floorDirection, r.finish.floorStart, r.info.innerKnown && r.info.inner.size() >= 3 ? r.info.inner : r.info.centre});
    layingNotes = addLayingMarks(laid, false, sp, uv, [&](const gp_Pnt2d& a, const gp_Pnt2d& b) { return ground.near(Box2{a.X(), a.Y(), b.X(), b.Y()}); }, keep);
  }

  // 4. The walls' symbols, one for each run of a wall of one build-up: a ring with the symbol, led from the wall.
  std::vector<bool> told(walls.size(), false);
  for (std::size_t k = 0; k < walls.size(); ++k) {
    const Wall& w = walls[k];
    if (told[k]) continue;
    if (w.code.empty()) {
      told[k] = true;
      continue;
    }
    std::vector<std::size_t> run{k};
    told[k] = true;
    for (std::size_t at = 0; at < run.size(); ++at)
      for (std::size_t j = 0; j < walls.size(); ++j) {
        const Wall &p = walls[run[at]], &q = walls[j];
        if (told[j] || q.code != w.code || std::abs(q.d.Crossed(p.d)) > 0.002 || std::abs(p.across(q.a)) > 5.0) continue;
        const double s0 = std::min(p.along(q.a), p.along(q.b)), s1 = std::max(p.along(q.a), p.along(q.b));
        if (s0 > p.length + 250.0 || s1 < -250.0) continue;
        told[j] = true;
        run.push_back(j);
      }
    const double radius = std::max(2.3, wordWidth(w.code, 2.5) / 2 + 0.5);
    std::optional<std::vector<Item>> best;
    double cost = 1e300;
    bool any = false;
    for (const std::size_t j : run) {
      const Wall& q = walls[j];
      Box2 area;
      area.add(q.a), area.add(q.b);
      const std::vector<Item> around = ground.near(area.grown(16.0 * sp));
      for (double s = 150.0; s <= q.length - 150.0 + 1e-6; s += std::max(50.0, (q.length - 300.0) / 40.0)) {
        if (std::any_of(holes.begin(), holes.end(), [&](const Hole& h) { return h.wall == j && s > h.from - 60.0 && s < h.to + 60.0; })) continue;
        if (std::any_of(columnsIn[j].begin(), columnsIn[j].end(), [&](double c) { return std::abs(c - s) < 80.0; })) continue;
        if (!here(q.at(s, 0))) continue;
        any = true;
        for (const double way : {1.0, -1.0}) {
          const bool outside = q.outer && q.out.Dot(q.n) * way > 0;
          const double face = way > 0 ? q.hi : q.lo;
          for (double away = 1.5; away <= 9.0; away += 0.75) {
            const double own = away + std::abs(s - q.length / 2) / q.length * 3.0 + (outside ? 6.0 : 0.0);
            if (own >= cost) continue;
            const gp_Pnt2d c = q.at(s, face + way * (away + radius) * sp);
            Item probe = word(Pen::Text, c, "口", 2.0 * radius);  // the ring's square
            if (!draw::textIsClear(probe, around, sp, 0.3)) continue;
            std::vector<Item> mark{segment(Pen::Text, q.at(s, face - way * std::min(25.0, (q.hi - q.lo) / 2)), q.at(s, face + way * away * sp))};
            const auto crossed = tryPlace(mark, around, sp, 0.2);
            if (!crossed || own + *crossed * 1.0 >= cost) continue;
            if (std::any_of(rooms.begin(), rooms.end(), [&](const RoomHere& r) {  // in the room by the wall, not past another wall
                  return r.centre.size() >= 3 && !outside && inside(r.centre, q.at(s, face + way * 20.0)) && !inside(r.centre, c);
                }))
              continue;
            Item ring;
            ring.kind = Item::Kind::Arc;
            ring.pen = Pen::Text;
            ring.centre = c;
            ring.radius = radius * sp;
            ring.start = 0;
            ring.sweep = 2 * M_PI;
            mark.push_back(ring);
            mark.push_back(word(Pen::Text, c, w.code, 2.5));
            if (!within({probe})) continue;
            cost = own + *crossed * 1.0;
            best = std::move(mark);
          }
        }
      }
    }
    if (best) keep(std::move(*best));
    else if (any) noWall.insert(w.code);
  }

  // 5. The openings' marks, as the 建具表 has them, by each opening: outside the outer walls first.
  for (const Hole& h : holes) {
    const Wall& w = walls[h.wall];
    const double mid = (h.from + h.to) / 2;
    if (!here(w.at(mid, 0)) || h.row->mark.empty()) continue;
    const double height = heights.mark, wide = wordWidth(h.row->mark, height);
    const double reach = std::abs(w.n.X()) * wide / 2 + std::abs(w.n.Y()) * height / 2;  // half its size across the wall
    Box2 area;
    area.add(w.at(h.from, w.lo)), area.add(w.at(h.to, w.hi));
    const std::vector<Item> around = ground.near(area.grown(24.0 * sp));
    std::optional<std::vector<Item>> best;
    double cost = 1e300;
    for (const double gap : {kGap, 0.2}) {
      for (const double way : {1.0, -1.0}) {
        const bool second = w.outer && w.out.Dot(w.n) * way < 0;
        const double face = way > 0 ? w.hi : w.lo;
        for (double off = 0.7; off <= 14.0; off += 0.5)
          for (int slide = -8; slide <= 8; ++slide) {
            const double s = mid + slide * 1.2 * sp;
            const bool led = off > 3.5 || s < h.from || s > h.to;
            const double own = off + std::abs(slide) * 0.4 + (second ? 5.0 : 0.0) + (led ? 3.0 : 0.0);
            if (own >= cost) continue;
            std::vector<Item> mark{word(Pen::Text, w.at(s, face + way * (off + reach) * sp), h.row->mark, height)};
            if (led) {
              const double foot = std::clamp(s, h.from + 30.0, h.to - 30.0);
              mark.push_back(segment(Pen::Text, w.at(foot, face), w.at(s, face + way * (off - 0.4) * sp)));
            }
            const auto crossed = tryPlace(mark, around, sp, gap);
            if (!crossed || own + *crossed * 2.0 >= cost || !within(mark)) continue;
            cost = own + *crossed * 2.0;
            best = std::move(mark);
          }
      }
      if (best) break;
    }
    if (best) keep(std::move(*best));
    else noMark.insert(h.row->mark);
  }

  // Lane refcompare4: 5b. The ways each room's walls are looked at, after what the plan itself says: a ring for the 展開図's
  // number with a・b・c・d round it, the ring alone in a small room.
  std::set<std::string> noRing;
  bool rings = false;
  {
    const std::vector<ObjectId> seen = interiorDetailRooms(document);
    for (const RoomHere& r : rooms) {
      if (!here(r.at) || std::find(seen.begin(), seen.end(), r.info.id) == seen.end()) continue;
      const std::vector<gp_Pnt2d>& outline = r.inner.size() >= 3 ? r.inner : r.centre;
      if (outline.size() < 3) continue;
      Box2 area;
      for (const gp_Pnt2d& p : outline) area.add(p);
      const std::vector<Item> around = ground.near(area.grown(2.0 * sp));
      std::optional<std::vector<Item>> best;
      for (const bool letters : {true, false}) {
        double cost = 1e300;
        const double step = 1.0 * sp;
        for (double y = area.y0; y <= area.y1; y += step)
          for (double x = area.x0; x <= area.x1; x += step) {
            const double away = std::hypot(x - r.at.X(), y - r.at.Y());
            if (away >= cost) continue;
            const gp_Pnt2d at(x, y);
            const auto clear = [&](const Item& w) { return draw::textFitsInside(w, outline, sp, 0.3) && draw::textIsClear(w, around, sp, 0.2); };
            if (!clear(word(Pen::Text, at, "図", 2 * kRing))) continue;  // the ring's place
            std::vector<Item> mark;
            Item ring;
            ring.kind = Item::Kind::Arc;
            ring.pen = Pen::Text;
            ring.centre = at;
            ring.radius = kRing * sp;
            ring.start = 0.0;
            ring.sweep = 2 * M_PI;
            mark.push_back(ring);
            mark.push_back(word(Pen::Text, at, kElevationMark, 2.5));
            bool all = true;
            if (letters) {
              const std::pair<const char*, gp_Vec2d> ways[4] = {{"a", {0, 1}}, {"b", {1, 0}}, {"c", {0, -1}}, {"d", {-1, 0}}};
              for (const auto& [name, to] : ways) {
                Item l = word(Pen::Text, at.Translated(to * ((kRing + 1.9) * sp)), name, 2.5);
                all = all && clear(l);
                mark.push_back(std::move(l));
              }
            }
            if (!all) continue;
            cost = away;
            best = std::move(mark);
          }
        if (best) break;
      }
      if (best) {
        keep(std::move(*best));
        rings = true;
      } else {
        noRing.insert(r.info.name);
      }
    }
  }

  // 6. The walls that are not straight: their radius and centre, as the model has them.
  for (const Object* o : bent) {
    std::set<long long> radii;
    std::optional<gp_Pnt2d> centre, seen;
    double least = 1e300;
    const TopoDS_Shape shape = document.worldShape(*o);
    for (TopExp_Explorer f(shape, TopAbs_FACE); f.More(); f.Next()) {
      const BRepAdaptor_Surface s(TopoDS::Face(f.Current()));
      if (s.GetType() != GeomAbs_Cylinder || std::abs(s.Cylinder().Axis().Direction().Z()) < 0.9999) continue;
      radii.insert(std::llround(s.Cylinder().Radius()));
      if (s.Cylinder().Radius() >= least) continue;
      least = s.Cylinder().Radius();
      centre = uv(s.Cylinder().Location());
      seen = uv(s.Value((s.FirstUParameter() + s.LastUParameter()) / 2, (s.FirstVParameter() + s.LastVParameter()) / 2));
    }
    const std::string name = o->name.empty() ? "壁" : o->name;
    if (!centre || !seen) {
      view.calculationNotes.push_back("「" + name + "」：直線の壁ではないため、層と内法は描いていません（輪郭だけ）。");
      continue;
    }
    std::string note = "「" + name + "」：曲がった壁。半径（面）";
    for (const long long r : radii) note += (r == *radii.begin() ? " R" : "・R") + thousands(static_cast<double>(r));
    const auto from = [&](int family, double at) -> std::string {
      const draw::GridMark* near = nullptr;
      const auto c = [&](const draw::GridMark& g) { return family == 0 ? g.point.X() : g.point.Y(); };
      for (const draw::GridMark& g : view.grids)
        if (g.inPlan && g.family == family && !g.name.empty() && (!near || std::abs(c(g) - at) < std::abs(c(*near) - at))) near = &g;
      if (!near) return {};
      const double off = at - c(*near);
      if (std::abs(off) < 1.0) return near->name + " 通り上";
      return near->name + " 通りから" + (family == 0 ? (off > 0 ? "右" : "左") : (off > 0 ? "上" : "下")) + "へ " + thousands(std::abs(off));
    };
    const std::string x = from(0, centre->X()), y = from(1, centre->Y());
    if (!x.empty() && !y.empty()) note += "、中心は " + x + "・" + y;
    view.calculationNotes.push_back(note + "。層はモデルに無いため描いていません。");
    if (!here(*seen)) continue;
    const gp_Vec2d in = gp_Vec2d(*seen, *centre).Magnitude() > 1.0 ? gp_Vec2d(*seen, *centre).Normalized() : gp_Vec2d(0, 1);
    const std::string value = "R" + thousands(least);
    Box2 area;
    area.add(*seen);
    const std::vector<Item> around = ground.near(area.grown(30.0 * sp));
    for (double off = 5.0; off <= 22.0; off += 0.75) {
      bool done = false;
      for (const double turn : {0.0, 0.35, -0.35, 0.7, -0.7}) {
        const gp_Vec2d to = in.Rotated(turn);
        const double clear = std::abs(to.X()) * wordWidth(value, 2.5) / 2 + std::abs(to.Y()) * 1.25 + 0.5;
        const gp_Pnt2d at = seen->Translated(to * (off * sp));
        std::vector<Item> mark{segment(Pen::Dimension, *seen, at.Translated(-to * (clear * sp))), word(Pen::Dimension, at, value, heights.dimension)};
        for (const double a : {0.35, -0.35}) mark.push_back(segment(Pen::Dimension, *seen, seen->Translated(to.Rotated(a) * (1.8 * sp))));
        if (!tryPlace(mark, around, sp, kGap)) continue;
        keep(std::move(mark));
        done = true;
        break;
      }
      if (done) break;
    }
  }

  // --- what the drawing points at, and what found no place ---
  bool anyWall = false, anyFloor = false;
  for (const Wall& w : walls) anyWall = anyWall || !w.code.empty();
  for (const RoomHere& r : rooms) anyFloor = anyFloor || codes.floorOf.count(r.info.id);
  std::string points;
  if (anyWall) points += "○の W…は壁";
  if (anyFloor) points += std::string(points.empty() ? "" : "、") + "FF…は床";
  if (std::any_of(rooms.begin(), rooms.end(), [&](const RoomHere& r) { return codes.wallOf.count(r.info.id) > 0; }))  // lane detailrest2
    points += std::string(points.empty() ? "" : "、") + "WF…は室の壁の仕上げ";
  if (!points.empty()) points += "の構成の記号（部位の構成表）。";
  if (!holes.empty()) points += "開口の符号は建具表と同じです。";
  if (!points.empty()) view.calculationNotes.push_back(points);
  view.calculationNotes.push_back(std::string("室の中の寸法は壁の仕上げ面どうしの内法。") + (columns.empty() ? "" : "柱は中心。") +
                                  (holes.empty() ? "" : "開口は建具表の幅の位置。") + "通り芯どうしと全体の寸法は下と左の段。上と右の段は、開口と通り芯を続けて書いています。");
  // Lane refcompare3: where the walls' faces and the sections of what is on this plan are.
  // (Lane refcompare4: marked on this plan too.)
  if (rings || !noRing.empty())
    view.calculationNotes.push_back(std::string("室の中の大きい○は展開図の図番と見る向き（a：この図の上の壁、b：右、c：下、d：左。どの室も同じ）。") +
                                    (noRing.empty() ? "" : "○を書く場所が無い室：" + joined(noRing, "、") + "。"));
  if (!made.empty()) view.calculationNotes.push_back("造…は造作の符号（造作の図・造作表・展開図と同じ）。");
  {  // lane fitout1
    std::vector<FurnishingInfo> of;
    for (const Made& m : made) of.push_back(m.info);
    if (const std::string open = backingNotGiven(of); !open.empty()) view.calculationNotes.push_back("壁の下地の範囲が未入力の造作：" + open + "。");
    for (std::string& note : layingNotes) view.calculationNotes.push_back(std::move(note));
  }
  for (std::string& note : stairNotes) view.calculationNotes.push_back(std::move(note));
  if (flush) view.calculationNotes.push_back("開口のすぐ脇の柱（面が開口の端とそろう柱）は、開口の端の寸法で位置が決まるため、柱の寸法を省いています。");
  if (const std::string corners = construction::panelCornerNote(document); !corners.empty()) view.calculationNotes.push_back(corners);  // lane refbuild4
  std::set<std::string> bare;
  bool uncodedOuter = false, uncodedInner = false;
  for (const Wall& w : walls)
    if (w.code.empty()) (w.outer ? uncodedOuter : uncodedInner) = true;
  if (uncodedOuter) bare.insert("外壁");
  if (uncodedInner) bare.insert("内壁");
  if (!bare.empty()) view.calculationNotes.push_back("構成が未入力の" + joined(bare) + "があります（層と記号なし）。");
  if (!noFinish.empty()) view.calculationNotes.push_back("床の仕上げが未入力の室：" + joined(noFinish, "、"));
  if (!noSize.empty()) view.calculationNotes.push_back("内法を書いていない寸法がある室（輪郭が閉じていない、または書く場所が無い）：" + joined(noSize, "、"));
  if (!noName.empty()) view.calculationNotes.push_back("室に書ききれないもの：" + joined(noName, "、"));
  if (!noPlace.empty()) view.calculationNotes.push_back("位置の寸法を書く場所が無いもの：" + joined(noPlace));
  if (!noWall.empty()) view.calculationNotes.push_back("記号を書く場所が無い壁がある構成：" + joined(noWall));
  if (!noMark.empty()) view.calculationNotes.push_back("符号を書く場所が無い開口：" + joined(noMark));
  if (spec.window) {  // a drawing in parts: the outer walls' openings of this part
    auto& list = view.outerOpenings;
    list.erase(std::remove_if(list.begin(), list.end(), [&](const View::WallOpening& o) { return !here(gp_Pnt2d((o.a.XY() + o.b.XY()) / 2)); }), list.end());
  }
}

std::vector<PlanDetailSheet> planDetailSheets(const Document& document, const ViewSpec& floorPlan, const std::string& title, double scale,
                                              const std::string& paper) {
  std::vector<PlanDetailSheet> out;
  // Lane refcompare4: the cuts (floorPlan.cutMarks: the set's sections) are marked, on every part they go through.
  ViewSpec spec = planDetailSpec(floorPlan, title, scale);
  const auto plain = draw::makeView(document, spec);
  if (!plain) return out;
  const auto marked = [&](View v) {
    ViewSpec cutting = v.spec;
    cutting.cutMarks = floorPlan.cutMarks;
    v.cuts.clear();
    draw::detail::addCutLines(cutting, v);
    markDetailCuts(document, v);
    if (const auto& w = spec.window ? spec.window : v.spec.window) {
      // Only the cuts that go through the part; a 矩計図's where its wall is in it.
      v.cuts.erase(std::remove_if(v.cuts.begin(), v.cuts.end(), [&](const View::CutLine& c) {
        const bool upright = std::abs(c.along.Y()) > std::abs(c.along.X());
        const bool across = upright ? c.point.X() < (*w)[0] || c.point.X() > (*w)[2] : c.point.Y() < (*w)[1] || c.point.Y() > (*w)[3];
        const bool on = upright ? c.point.Y() >= (*w)[1] && c.point.Y() <= (*w)[3] : c.point.X() >= (*w)[0] && c.point.X() <= (*w)[2];
        return across || (c.ends >= 2 && !on);
      }), v.cuts.end());
    }
    if (!v.cuts.empty()) v.calculationNotes.push_back("外側の太い短線と矢印：断面詳細図・矩計図を切る位置と見る向き（下の字は図番）。切る線は図の中には描いていません。");
    return v;
  };
  const std::optional<View> whole = marked(*plain);
  const auto fits = [&](const std::string& on) {
    draw::SheetSpec probe;
    probe.scale = scale;
    probe.paper = on;
    probe.title.drawing = title;
    const auto laid = draw::layoutSheetWithTables(*whole, {}, probe);
    return laid && !laid->overflows;
  };
  if (paper == "auto" || fits(paper)) return {{title, *whole, ""}};
  const std::string larger = paper == "A4" || paper == "A3" ? "A2" : paper;
  // framingParts: the whole on that paper, else cut at grid lines (each part with a key plan and the reason), else larger.
  for (const FramingPart& part : framingParts(document, spec, *whole, scale, larger)) {
    std::optional<View> made;
    if (!part.spec.window) made = *whole;
    else if (const auto cut = draw::makeView(document, part.spec)) made = *cut;
    else continue;
    if (!part.note.empty()) made->calculationNotes.push_back(part.note);
    made->keyPlan = part.keyPlan;
    const std::string on = part.paper.empty() ? larger : part.paper;
    if (part.spec.window) *made = marked(std::move(*made));
    out.push_back({title + part.suffix, std::move(*made), on == paper ? std::string() : on});
  }
  return out;
}

void numberDetailMarks(const Document& document, View& view, const std::function<std::string(const ObjectId& room)>& elevation,
                       const std::function<std::string(const std::string& label)>& cut) {
  for (View::CutLine& c : view.cuts) c.sheet = cut(c.label);
  gp_Trsf local;
  local.SetTransformation(view.spec.frame);
  const auto [bottom, top] = draw::detail::storeyOfCut(document, view.spec.frame.Location().Z(), view.spec.depth);
  const std::vector<RoomInfo> rooms = Modeler::roomsIn(document);
  for (Item& i : view.items) {
    if (i.kind != Item::Kind::Text || i.text != kElevationMark || i.points.empty()) continue;
    for (const RoomInfo& r : rooms) {
      if (r.at.Z() < bottom - 1.0 || r.at.Z() >= top - 1.0 || r.centre.size() < 3) continue;
      std::vector<gp_Pnt2d> outline;
      for (const gp_Pnt& p : r.centre) {
        const gp_Pnt q = p.Transformed(local);
        outline.push_back(gp_Pnt2d(q.X(), q.Y()));
      }
      if (!inside(outline, i.points.front())) continue;
      if (const std::string n = elevation(r.id); !n.empty()) i.text = n;
      break;
    }
  }
}
}  // namespace sbr::doc
