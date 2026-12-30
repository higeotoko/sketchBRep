// Lane gui3: a door / window taken and changed by the select tool itself (see OpeningGrips.h).
#include "OpeningGrips.h"

#include <algorithm>
#include <cmath>

#include <QCursor>
#include <QLineF>

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <Bnd_Box.hxx>
#include <TopoDS.hxx>
#include <gp_Ax2.hxx>
#include <gp_Ax3.hxx>
#include <gp_Pln.hxx>
#include <gp_Vec.hxx>

#include "Cursors.h"
#include "Messages.h"
#include "Viewport.h"
#include "sbr/Types.h"
#include "sbr/Units.h"
#include "sbr/doc/OpeningTop.h"  // docs/lanes/slopewin1.md
#include "sbr/doc/Schedules.h"

namespace sbr::app {

namespace {

constexpr int kGripReach = 10;   // logical pixels from a grip's centre that take it
constexpr int kDragStart = 5;    // pixels the cursor goes before a press becomes a drag
constexpr double kMinWidth = 100.0;  // narrower than this an opening is not made by dragging an end
constexpr double kSnapReach = 8.0;  // lane guifix4: logical pixels within which an end holds to a target
constexpr double kModule = 455.0;   // half of the 910 module of a timber house

QString mm0(double v) { return QString::fromStdString(units::formatLength(std::round(v), 0)); }

std::optional<doc::Modeler::OpeningInfo> infoOf(const doc::Modeler& m, const doc::ObjectId& hostId, std::size_t index) {
  const auto list = m.openings(hostId);
  if (!list) return std::nullopt;
  for (const doc::Modeler::OpeningInfo& o : *list)
    if (o.index == index && std::abs(o.normal.Z()) <= 1e-6) return o;
  return std::nullopt;
}

// Lane slopewin1: as openingBox, under a top edge that is not level.
TopoDS_Shape openingPrism(const gp_Pnt& center, const gp_Dir& normal, const gp_Dir& along, double bottom, double depth,
                          double from, const doc::OpeningShape& shape) {
  const auto outline = shape.outline();
  if (outline.size() < 3) return {};
  try {
    BRepBuilderAPI_MakePolygon polygon;
    for (const auto& [s, z] : outline) {
      const gp_Pnt p = center.Translated(gp_Vec(along) * (from + s));
      polygon.Add(gp_Pnt(p.X(), p.Y(), bottom + z));
    }
    polygon.Close();
    if (!polygon.IsDone()) return {};
    BRepBuilderAPI_MakeFace face(polygon.Wire(), Standard_True);
    if (!face.IsDone()) return {};
    return BRepPrimAPI_MakePrism(face.Face(), gp_Vec(normal) * -std::max(depth, 1.0)).Shape();
  } catch (...) {
    return {};
  }
}

// The box the opening takes in its wall (from its face through the wall), `from` / `to` along `along` from its centre.
TopoDS_Shape openingBox(const gp_Pnt& center, const gp_Dir& normal, const gp_Dir& along, double bottom, double height,
                        double depth, double from, double to) {
  const double w = to - from;
  if (w < tolerance::kLinear || height < tolerance::kLinear) return {};
  gp_Pnt corner = center.Translated(gp_Vec(along) * from);
  corner.SetZ(bottom);
  const double d = std::max(depth, 1.0);
  corner.Translate(gp_Vec(normal) * -d);
  try {
    // X along the wall, Y into it from the inside face back to the cut face, Z up.
    const gp_Ax2 axes(corner, gp::DZ(), along);
    return BRepPrimAPI_MakeBox(axes, w, d, height).Shape();
  } catch (...) {
    return {};
  }
}

}  // namespace

namespace {
// What the drag holds to, for the status line (lane guifix4).
QString snapNote(const QString& snapped) {
  return snapped.isEmpty() ? QObject::tr("。ドラッグ中に Shift で吸い付きを切る")
                             : QObject::tr("。%1 に吸い付き（ドラッグ中に Shift で切る）").arg(snapped);
}
}  // namespace

std::vector<ElementRef> openingHoleFaces(ToolHost& host, const doc::ObjectId& hostId, std::size_t index) {
  std::vector<ElementRef> hole;
  const doc::Modeler& m = host.modeler();
  for (const ElementRef& r : host.viewport().allElements(hostId)) {
    if (r.type != TopAbs_FACE) continue;
    const TopoDS_Shape face = host.viewport().elementShape(r);
    if (face.IsNull() || face.ShapeType() != TopAbs_FACE) continue;
    if (const auto i = m.openingOfFace(r.objectId, TopoDS::Face(face)); i && *i == index) hole.push_back(r);
  }
  return hole;
}

std::optional<std::pair<doc::ObjectId, std::size_t>> selectedOpeningOf(ToolHost& host) {
  const std::vector<ElementRef> elements = host.elementSelection();
  if (elements.empty() || !host.wholeSelection().empty()) return std::nullopt;
  const doc::Modeler& m = host.modeler();
  std::optional<std::pair<doc::ObjectId, std::size_t>> found;
  for (const ElementRef& e : elements) {
    if (e.type != TopAbs_FACE) return std::nullopt;
    if (found && e.objectId != found->first) return std::nullopt;
    const TopoDS_Shape face = host.viewport().elementShape(e);
    if (face.IsNull() || face.ShapeType() != TopAbs_FACE) return std::nullopt;
    const auto index = m.openingOfFace(e.objectId, TopoDS::Face(face));
    if (!index || (found && *index != found->second)) return std::nullopt;
    found = std::make_pair(e.objectId, *index);
  }
  return found;
}

namespace {
// Lane uxwalk3: a window or a door pressed on its glass or its leaf, in 3D. The fitting is only drawn (not a thing to pick), so
// the press went through it, to the floor or a brace behind. The opening with a fitting whose plane the cursor's ray meets first,
// when nothing else stands before it. X-ray shows what is behind: as before.
std::optional<std::pair<doc::ObjectId, std::size_t>> fittingUnderCursor(ToolHost& host, const QPoint& pos) {
  Viewport& vp = host.viewport();
  if (vp.planCut() || vp.xRay()) return std::nullopt;
  const doc::Document& document = host.modeler().document();
  const snap::Ray ray = vp.rayAt(pos);
  const auto openings = doc::openingSchedule(document).rows;
  const doc::OpeningRow* first = nullptr;
  double nearest = 1e300;
  for (const doc::OpeningRow& r : openings) {
    if (r.fitting.empty() || r.kind == "opening" || r.width <= 0 || r.height <= 0) continue;
    const double facing = gp_Vec(ray.direction).Dot(gp_Vec(r.normal));
    if (std::abs(facing) < 0.05) continue;  // seen edge-on
    // Where the fitting is seen is inside the hole all the way through the wall; it is reached at the nearer face.
    double reached = 1e300;
    bool inside = true;
    for (const double back : {0.0, r.depth / 2}) {
      const double t = gp_Vec(ray.origin, r.center.Translated(gp_Vec(r.normal) * (-back))).Dot(gp_Vec(r.normal)) / facing;
      const gp_Pnt p = ray.origin.Translated(gp_Vec(ray.direction) * t);
      const double along = gp_Vec(r.center, gp_Pnt(p.X(), p.Y(), r.center.Z())).Dot(gp_Vec(gp::DZ().Crossed(r.normal)));
      inside = inside && std::abs(along) < r.width / 2 && p.Z() > r.bottom && p.Z() < r.bottom + r.shape().topAt(along + r.width / 2) && !vp.cutAway(p);
      reached = std::min(reached, t);
    }
    if (!inside || reached >= nearest) continue;
    const doc::Object* wall = document.find(r.host);
    if (!wall || wall->locked || !document.isVisible(r.host) || vp.hiddenInView(*wall) || addressedIn(document, r.host, host.editingGroup()) != r.host) continue;
    first = &r;
    nearest = reached;
  }
  if (!first) return std::nullopt;
  if (const auto before = vp.nearestUnder(pos, first->host); before && *before < nearest - 1.0) return std::nullopt;
  return std::make_pair(first->host, first->index);
}
}  // namespace

std::optional<std::pair<doc::ObjectId, std::size_t>> openingUnderCursor(ToolHost& host, const ToolEvent& e) {
  if (host.viewport().planCut()) {
    if (auto under = planOpeningAt(host, e.pos)) return under;
  }
  // 3D (or a plan away from an opening's place): a face inside the hole, or an edge of one (those faces are narrow
  // on screen: the press often lands on the hole's outline), as the move tool takes it.
  if (const auto fitted = fittingUnderCursor(host, e.pos)) return fitted;
  const auto element = host.viewport().elementAt(e.pos);
  if (!element) return std::nullopt;
  const doc::Modeler& m = host.modeler();
  if (addressedIn(m.document(), element->objectId, host.editingGroup()) != element->objectId) return std::nullopt;
  const doc::Object* object = m.document().find(element->objectId);
  if (!object || object->locked) return std::nullopt;
  const std::vector<ElementRef> faces =
      element->type == TopAbs_FACE ? std::vector<ElementRef>{*element} : host.viewport().withNeighbours(*element);
  for (const ElementRef& candidate : faces) {
    if (candidate.type != TopAbs_FACE) continue;
    const TopoDS_Shape face = host.viewport().elementShape(candidate);
    if (face.IsNull() || face.ShapeType() != TopAbs_FACE) continue;
    if (const auto index = m.openingOfFace(element->objectId, TopoDS::Face(face)))
      if (infoOf(m, element->objectId, *index)) return std::make_pair(element->objectId, *index);
  }
  return std::nullopt;
}

// --- grips ----------------------------------------------------------------------------------------

std::vector<gp_Pnt> OpeningGrips::gripPoints(const doc::Modeler::OpeningInfo& o) const {
  const gp_Dir along = gp::DZ().Crossed(o.normal);
  // In the middle of the wall's thickness, at the plan's cut (within the opening) or half its height.
  double z = o.bottom + o.height / 2;
  if (const auto cut = host_.viewport().planCut(); cut && *cut > o.bottom && *cut < o.bottom + o.height) z = *cut;
  gp_Pnt middle = o.center.Translated(gp_Vec(o.normal) * (-o.depth / 2));
  middle.SetZ(z);
  std::vector<gp_Pnt> out{middle.Translated(gp_Vec(along) * (-o.along / 2)), middle.Translated(gp_Vec(along) * (o.along / 2))};
  if (cornersSeen(o)) {  // lane slopewin1: 2 / 3: the top corners
    gp_Pnt left = out[0], right = out[1];
    left.SetZ(o.bottom + o.shape().leftHeight());
    right.SetZ(o.bottom + o.shape().rightHeight());
    if (o.shape().raked()) {  // the ends' own grips well off the corners'
      const auto off = [&](double e) { return o.bottom + (e >= 0.4 * o.height ? e / 2 : (e + o.height) / 2); };
      out[0].SetZ(off(o.shape().leftHeight()));
      out[1].SetZ(off(o.shape().rightHeight()));
    }
    out.push_back(left);
    out.push_back(right);
  }
  return out;
}

bool OpeningGrips::cornersSeen(const doc::Modeler::OpeningInfo& o) const {
  return !host_.viewport().planCut() && std::abs(gp_Vec(host_.viewport().viewDirection()).Dot(gp_Vec(o.normal))) >= 0.1;
}

std::pair<double, double> OpeningGrips::heightsOf(const Grab& g, double t) {
  return {g.left + (g.end < 0 ? t : 0.0), g.right + (g.end > 0 ? t : 0.0)};
}

void OpeningGrips::refresh(const std::optional<QPoint>& cursor) {
  if (grab_ && grab_->dragging) return;
  const auto selected = selectedOpeningOf(host_);
  const long long revision = host_.modeler().history().revision();
  if (!selected) {
    clear();
    return;
  }
  Viewport& vp = host_.viewport();
  if (shownFor_)  // lane slopewin1: the view turned: the corners come or go
    if (const auto info = infoOf(host_.modeler(), selected->first, selected->second); info && cornersSeen(*info) != cornersShown_) shownFor_.reset();
  if (!shownFor_ || std::get<0>(*shownFor_) != selected->first || std::get<1>(*shownFor_) != selected->second ||
      std::get<2>(*shownFor_) != revision) {
    const auto info = infoOf(host_.modeler(), selected->first, selected->second);
    if (!info) {
      clear();
      return;
    }
    grips_ = gripPoints(*info);
    cornersShown_ = cornersSeen(*info);
    shownFor_ = std::make_tuple(selected->first, selected->second, revision);
    hot_ = -2;  // shown again below
  }
  int hot = -1;
  if (cursor) {
    double nearest = kGripReach;  // the nearest of them (lane slopewin1: there are four)
    for (std::size_t i = 0; i < grips_.size(); ++i)
      if (const double d = QLineF(QPointF(vp.toWidget(grips_[i])), QPointF(*cursor)).length(); d <= nearest) nearest = d, hot = static_cast<int>(i);
  }
  if (hot != hot_) {
    hot_ = hot;
    const auto info = infoOf(host_.modeler(), selected->first, selected->second);
    const gp_Dir along = info ? gp::DZ().Crossed(info->normal) : gp::DX();
    vp.showGrips(grips_, hot_, gp_Ax3(gp::Origin(), gp::DZ(), along), TopoDS_Shape());
  }
  // The cursor tells what a press does here: a grip changes the width (a top corner: the height at that end).
  if (hot >= 0) {
    vp.setToolCursor(QCursor(hot >= 2 ? Qt::SizeVerCursor : Qt::SizeHorCursor));
    cursorSet_ = true;
  } else if (cursorSet_) {
    vp.setToolCursor(toolCursor(CursorKind::Select));
    cursorSet_ = false;
  }
}

void OpeningGrips::clear() {
  if (shownFor_ || !grips_.empty()) host_.viewport().clearGrips();
  shownFor_.reset();
  grips_.clear();
  hot_ = -1;
  if (cursorSet_) {
    host_.viewport().setToolCursor(toolCursor(CursorKind::Select));
    cursorSet_ = false;
  }
}

std::optional<OpeningGrips::Grab> OpeningGrips::grabAt(const doc::ObjectId& hostId, std::size_t index, int end,
                                                       const ToolEvent& e, bool corner) const {
  const auto info = infoOf(host_.modeler(), hostId, index);
  if (!info) return std::nullopt;
  Grab g;
  g.host = hostId;
  g.id = info->id;
  g.index = index;
  g.end = end;
  g.center = info->center;
  g.normal = info->normal;
  g.along = gp::DZ().Crossed(info->normal);
  g.width = info->along;
  g.height = info->height;
  g.depth = info->depth;
  g.bottom = info->bottom;
  g.pressed = e.pos;
  g.corner = corner;
  g.left = info->shape().leftHeight();
  g.right = info->shape().rightHeight();
  // The drag runs in the wall's face, or (a plan: the wall seen edge-on) in a level plane at the plan's cut.
  Viewport& vp = host_.viewport();
  const bool edgeOn = std::abs(gp_Vec(vp.viewDirection()).Dot(gp_Vec(info->normal))) < 0.1;
  if (edgeOn) {
    double z = info->bottom + info->height / 2;
    if (const auto cut = vp.planCut()) z = *cut;
    g.anchor = gp_Pnt(info->center.X(), info->center.Y(), z);
    g.planeNormal = gp::DZ();
  } else {
    g.anchor = info->center;
    g.planeNormal = info->normal;
  }
  const auto s = alongAt(g, e.pos);
  if (!s) return std::nullopt;
  g.s0 = *s;
  if (!corner) {
    collectTargets(g);
    return g;
  }
  // Lane slopewin1: what the height at this end holds to: level with the other end, 0, and the slopes over the opening.
  const double other = g.end < 0 ? g.right : g.left;
  g.targets.push_back({other, QObject::tr("水平")});
  if (other > 1.0) g.targets.push_back({0.0, QObject::tr("0（三角）")});
  for (const doc::OpeningSlope& slope : doc::openingSlopes(host_.modeler().document(), hostId, index)) {
    const double at = other + (g.end < 0 ? slope.left - slope.right : slope.right - slope.left);
    if (at >= 1.0 && std::abs(at - other) > 0.5)
      g.targets.push_back({std::round(at * 10) / 10, slope.under == "roof" ? QObject::tr("屋根なり") : QObject::tr("天井なり")});
  }
  return g;
}

void OpeningGrips::collectTargets(Grab& g) const {
  const doc::Modeler& m = host_.modeler();
  const doc::Document& d = m.document();
  const gp_Pnt c(g.center.X(), g.center.Y(), 0.0);
  const gp_Vec u(g.along.X(), g.along.Y(), 0.0);
  const gp_Vec n(-u.Y(), u.X(), 0.0);  // across the wall, level
  const double top = g.bottom + g.height;
  // Where a level line (point p, direction v) crosses the wall's line, along it from the centre.
  auto crossing = [&](const gp_Pnt& p, const gp_Vec& v) -> std::optional<double> {
    const double den = u.X() * v.Y() - u.Y() * v.X();
    if (std::abs(den) < 1e-6) return std::nullopt;
    const double dx = p.X() - c.X(), dy = p.Y() - c.Y();
    return (dx * v.Y() - dy * v.X()) / den;
  };
  std::optional<double> nearestGrid;
  for (const doc::Object& o : d.objects()) {
    const doc::GridSpec* grid = m.gridSpec(o.id);
    if (!grid || !o.visible) continue;
    const gp_Trsf at = d.worldTransform(o);
    auto add = [&](const doc::GridAxis& axis, bool xLine) {
      gp_Pnt p = xLine ? gp_Pnt(axis.offset, 0, 0) : gp_Pnt(0, axis.offset, 0);
      gp_Vec v = xLine ? gp_Vec(0, 1, 0) : gp_Vec(1, 0, 0);
      p.Transform(at);
      v.Transform(at);
      const auto s = crossing(p, v);
      if (!s || std::abs(*s) > 50000.0) return;
      g.targets.push_back({*s, QObject::tr("通り芯 %1").arg(QString::fromStdString(axis.name))});
      if (!nearestGrid || std::abs(*s) < std::abs(*nearestGrid)) nearestGrid = *s;
    };
    for (const doc::GridAxis& a : grid->x) add(a, true);
    for (const doc::GridAxis& a : grid->y) add(a, false);
  }
  // Columns standing in the wall (their plan within the wall's thickness, beside the opening's height).
  for (const doc::Object& o : d.objects()) {
    if (o.isContainer() || o.shape.IsNull() || !o.visible) continue;
    auto attr = [&](const char* key) {
      const auto it = o.attributes.find(key);
      return it == o.attributes.end() ? std::string() : it->second;
    };
    const std::string kind = attr("kind"), role = attr("role");
    const bool column = kind == "column" || kind == "through_column" || role == "column";
    if (!column) continue;
    const Bnd_Box b = d.worldBounds(o);
    if (b.IsVoid() || b.CornerMax().Z() < g.bottom + 1.0 || b.CornerMin().Z() > top - 1.0) continue;
    double lo = 1e300, hi = -1e300, across = 1e300, acrossHi = -1e300;
    for (double x : {b.CornerMin().X(), b.CornerMax().X()})
      for (double y : {b.CornerMin().Y(), b.CornerMax().Y()}) {
        const gp_Vec w(c, gp_Pnt(x, y, 0.0));
        lo = std::min(lo, w.Dot(u)), hi = std::max(hi, w.Dot(u));
        across = std::min(across, w.Dot(n)), acrossHi = std::max(acrossHi, w.Dot(n));
      }
    // In the wall: its plan reaches the wall's band (the wall's thickness behind the face cut from).
    const double faceAcross = 0.0, backAcross = gp_Vec(g.normal.X(), g.normal.Y(), 0).Dot(n) * -g.depth;
    const double bandLo = std::min(faceAcross, backAcross) - 1.0, bandHi = std::max(faceAcross, backAcross) + 1.0;
    if (acrossHi < bandLo || across > bandHi || hi - lo > 1000.0) continue;
    g.targets.push_back({lo, QObject::tr("柱の面")});
    g.targets.push_back({hi, QObject::tr("柱の面")});
  }
  // The ends of the wall's other openings, and of the openings in the walls parallel to it (across the room, the storey
  // above or below), within 20 m across.
  for (const doc::Object& o : d.objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "wall" || !o.visible) continue;
    const auto list = m.openings(o.id);
    if (!list) continue;
    const bool same = o.id == g.host;
    for (const doc::Modeler::OpeningInfo& op : *list) {
      if ((same && op.index == g.index) || std::abs(op.normal.Z()) > 1e-6) continue;
      if (std::abs(gp_Vec(op.normal.X(), op.normal.Y(), 0).Dot(n)) < 0.999) continue;  // not parallel
      const gp_Vec to(c, gp_Pnt(op.center.X(), op.center.Y(), 0.0));
      if (same && std::abs(to.Dot(n)) > g.depth + 1.0) continue;
      if (!same && std::abs(to.Dot(n)) > 20000.0) continue;
      const double mid = to.Dot(u);
      const QString name = same ? QObject::tr("開口 %1 の端").arg(op.index) : QObject::tr("ほかの壁の開口の端");
      g.targets.push_back({mid - op.along / 2, name});
      g.targets.push_back({mid + op.along / 2, name});
    }
  }
  // The module from the grid line nearest the opening, or (no grid) from the wall's left end.
  g.moduleOrigin = nearestGrid ? *nearestGrid : -g.width / 2 - [&] {
    const auto info = infoOf(m, g.host, g.index);
    return info ? info->offset : 0.0;
  }();
}

double OpeningGrips::snapHeight(Grab& g, double height, bool off) const {
  Viewport& vp = host_.viewport();
  g.snapped.clear();
  vp.hideSnap();
  if (off) return height;
  gp_Pnt end = g.center.Translated(gp_Vec(g.along) * (g.end * g.width / 2));
  end.SetZ(g.bottom + height);
  const double perMm = QLineF(vp.toWidget(end), vp.toWidget(end.Translated(gp_Vec(0, 0, 1000.0)))).length() / 1000.0;
  if (perMm <= 1e-9) return height;
  const Grab::Target* best = nullptr;
  for (const Grab::Target& target : g.targets)
    if (const double gap = std::abs(target.s - height); gap <= kSnapReach / perMm && (!best || gap < std::abs(best->s - height))) best = &target;
  if (!best) return height;
  g.snapped = best->name;
  // The point held to, with a dashed line to the other end's top.
  end.SetZ(g.bottom + best->s);
  gp_Pnt other = g.center.Translated(gp_Vec(g.along) * (-g.end * g.width / 2));
  other.SetZ(g.bottom + (g.end < 0 ? g.right : g.left));
  snap::SnapResult shown;
  shown.kind = snap::SnapKind::Endpoint;
  shown.point = end;
  if (end.Distance(other) > 1.0) shown.axis = gp_Dir(gp_Vec(other, end));
  vp.showSnap(shown, other, best->name);
  return best->s;
}

double OpeningGrips::snapT(Grab& g, double t, bool off) const {
  Viewport& vp = host_.viewport();
  g.snapped.clear();
  if (off) {
    vp.hideSnap();
    return t;
  }
  // The ends that hold: both for a move, the one dragged for a width.
  std::vector<double> ends;
  if (g.end <= 0) ends.push_back(-g.width / 2);
  if (g.end >= 0) ends.push_back(g.width / 2);
  // Pixels per millimetre along the wall here: the reach is the same on screen at any zoom.
  const QPointF a = vp.toWidget(g.center), b = vp.toWidget(g.center.Translated(gp_Vec(g.along) * 1000.0));
  const double perMm = QLineF(a, b).length() / 1000.0;
  if (perMm <= 1e-9) {
    vp.hideSnap();
    return t;
  }
  const double reach = kSnapReach / perMm;
  std::optional<double> best;
  double bestEnd = 0.0, bestGap = reach;
  QString name;
  for (double e : ends)
    for (const Grab::Target& target : g.targets) {
      const double gap = std::abs(e + t - target.s);
      if (gap <= bestGap) bestGap = gap, best = target.s - e, bestEnd = e, name = target.name;
    }
  if (!best) {
    // The module (455): only when nothing else is in reach.
    bestGap = reach;
    for (double e : ends) {
      const double s = e + t;
      const double k = std::round((s - g.moduleOrigin) / kModule);
      const double at = g.moduleOrigin + k * kModule;
      if (std::abs(s - at) <= bestGap)
        bestGap = std::abs(s - at), best = at - e, bestEnd = e, name = QObject::tr("モジュール %1").arg(mm0(kModule));
    }
  }
  if (!best) {
    vp.hideSnap();
    return t;
  }
  g.snapped = name;
  // The point snapped to: the end on the wall's face, at the top of the opening, a dashed line down to its sill.
  gp_Pnt p = g.center.Translated(gp_Vec(g.along) * (bestEnd + *best));
  p.SetZ(g.bottom + g.height);
  gp_Pnt foot = p;
  foot.SetZ(g.bottom);
  snap::SnapResult shown;
  shown.kind = snap::SnapKind::Endpoint;
  shown.point = p;
  shown.axis = gp::DZ();
  vp.showSnap(shown, foot, name);
  return *best;
}

std::optional<double> OpeningGrips::alongAt(const Grab& g, const QPoint& pos) const {
  const snap::Ray ray = host_.viewport().rayAt(pos);
  const double facing = gp_Vec(ray.direction).Dot(gp_Vec(g.planeNormal));
  if (std::abs(facing) < 1e-6) return std::nullopt;
  const double t = gp_Vec(ray.origin, g.anchor).Dot(gp_Vec(g.planeNormal)) / facing;
  const gp_Pnt p = ray.origin.Translated(gp_Vec(ray.direction) * t);
  return g.corner ? p.Z() - g.anchor.Z() : gp_Vec(g.anchor, p).Dot(gp_Vec(g.along));
}

bool OpeningGrips::pressGrip(const ToolEvent& e) {
  const auto selected = selectedOpeningOf(host_);
  if (!selected) return false;
  refresh(e.pos);
  if (hot_ < 0) return false;
  grab_ = grabAt(selected->first, selected->second, hot_ % 2 == 0 ? -1 : 1, e, hot_ >= 2);
  return grab_.has_value();
}

void OpeningGrips::armMove(const ToolEvent& e, const doc::ObjectId& hostId, std::size_t index) {
  grab_ = grabAt(hostId, index, 0, e);
}

void OpeningGrips::cancel() {
  if (grab_ && grab_->dragging) {
    host_.viewport().hideSnap();
    host_.viewport().setPreview(TopoDS_Shape());
    follow_.clear(host_.viewport());
    host_.setMeasurement(QString(), QString());
  }
  grab_.reset();
}

void OpeningGrips::preview(const Grab& g) {
  double from = -g.width / 2, to = g.width / 2;
  if (g.corner) {  // lane slopewin1
    const auto [left, right] = heightsOf(g, g.t);
    const double high = std::max({left, right, 1.0});
    host_.viewport().setPreview(openingPrism(g.center, g.normal, g.along, g.bottom, g.depth, from, {g.width, high, high - left, high - right}), true);
    const double now = g.end < 0 ? left : right;
    host_.setMeasurement(g.end < 0 ? QObject::tr("左の高さ") : QObject::tr("右の高さ"), mm0(now));
    host_.setStatus(QObject::tr("開口 %1 の%2の高さ %3 → %4（反対の端はそのまま %5）%6。離すと決まります。Esc でやめる")
                        .arg(QString::number(g.index), g.end < 0 ? QObject::tr("左") : QObject::tr("右"), mm0(g.end < 0 ? g.left : g.right),
                             mm0(now), mm0(g.end < 0 ? right : left), snapNote(g.snapped)));
    return;
  }
  if (g.end == 0) from += g.t, to += g.t;
  else if (g.end < 0) from += g.t;
  else to += g.t;
  host_.viewport().setPreview(std::abs(g.left - g.right) > 0.01
                                  ? openingPrism(g.center, g.normal, g.along, g.bottom, g.depth, from,
                                                 {to - from, g.height, g.height - g.left, g.height - g.right})
                                  : openingBox(g.center, g.normal, g.along, g.bottom, g.height, g.depth, from, to),
                              true);
  const doc::Modeler& m = host_.modeler();
  const QString along = follow_.show(host_.viewport(), host_.modeler(), g.host, g.index, false, [&](doc::Modeler::OpeningInfo& o) {  // lane guide2
    o.center.Translate(gp_Vec(g.along) * ((from + to) / 2));
    o.along = o.width = to - from;
  });
  const auto info = infoOf(m, g.host, g.index);
  const QString name = QObject::tr("開口 %1").arg(g.index);
  if (g.end == 0) {
    const Status can = std::abs(g.t) < tolerance::kLinear ? Status::success()
                                                          : m.canMoveOpening(g.host, g.index, gp_Vec(g.along) * g.t);
    const double offset = info ? info->offset + g.t : g.t;
    host_.setMeasurement(QObject::tr("距離"), mm0(std::abs(g.t)));
    host_.setStatus(can ? QObject::tr("%1 を壁に沿って %2 動かす（壁の端から %3）%4%5。離すと決まります。Esc でやめる")
                              .arg(name, mm0(g.t), mm0(offset), snapNote(g.snapped), along)
                        : QObject::tr("%1 はそこへは動かせません：%2")
                              .arg(name, userMessage(QString::fromStdString(can.message()))));
  } else {
    const double width = g.width + (g.end < 0 ? -g.t : g.t);
    host_.setMeasurement(QObject::tr("幅"), mm0(width));
    host_.setStatus(QObject::tr("%1 の幅 %2 → %3（%4の端を動かし、反対の端はそのまま）%5%6。離すと決まります。Esc でやめる")
                        .arg(name, mm0(g.width), mm0(width), g.end < 0 ? QObject::tr("左") : QObject::tr("右"), snapNote(g.snapped), along));
  }
}

bool OpeningGrips::mouseMove(const ToolEvent& e) {
  if (!grab_) {
    refresh(e.pos);
    return false;
  }
  if (!grab_->dragging) {
    if ((e.pos - grab_->pressed).manhattanLength() < kDragStart) return true;
    grab_->dragging = true;
    host_.viewport().clearGrips();
    shownFor_.reset();
  }
  if (const auto s = grab_->corner ? alongAt(*grab_, e.pos) : std::nullopt) {  // lane slopewin1
    const double was = grab_->end < 0 ? grab_->left : grab_->right, other = grab_->end < 0 ? grab_->right : grab_->left;
    const double height = snapHeight(*grab_, std::max(other > 1.0 ? 0.0 : kMinWidth, std::round(was + *s - grab_->s0)),
                                     e.modifiers.testFlag(Qt::ShiftModifier));
    grab_->t = height - was;
  } else if (const auto s = grab_->corner ? std::nullopt : alongAt(*grab_, e.pos)) {
    double t = std::round(*s - grab_->s0);  // whole millimetres
    t = snapT(*grab_, t, e.modifiers.testFlag(Qt::ShiftModifier));
    if (grab_->end != 0) {
      // An end does not pass the other one: the opening keeps at least kMinWidth.
      const double width = grab_->width + (grab_->end < 0 ? -t : t);
      if (width < kMinWidth) t = grab_->end < 0 ? grab_->width - kMinWidth : kMinWidth - grab_->width;
    }
    grab_->t = t;
  }
  preview(*grab_);
  return true;
}

Status OpeningGrips::commit(const Grab& g, double t) {
  doc::Modeler& m = host_.modeler();
  if (g.corner) {  // lane slopewin1
    const auto [left, right] = heightsOf(g, t);
    return m.setOpeningTop(g.host, {g.index}, std::max(0.0, left), std::max(0.0, right));
  }
  if (g.end == 0) return m.moveOpening(g.host, g.index, gp_Vec(g.along) * t);
  // One end moved: the width (set_opening_size keeps the centre) and the centre half the way (move_opening), one
  // step. Growing, the move goes first and shrinking last, so no step reaches past where the opening was or will be.
  const double width = g.width + (g.end < 0 ? -t : t);
  if (width < kMinWidth - tolerance::kLinear) return Status::failure("The opening would be too narrow");
  const gp_Vec shift = gp_Vec(g.along) * (t / 2);
  const bool growing = width > g.width;
  return m.asOneOpeningEdit(g.host, "Opening Size", [&]() -> Status {  // lane guide2: the frame follows the end as it is let go
  doc::CommandStack& history = m.history();
  history.beginGroup("Opening Size");
  Status s = Status::success();
  if (growing) s = m.moveOpening(g.host, g.index, shift);
  if (s) s = m.setOpeningSize(g.host, {g.index}, width, std::nullopt);
  if (s && !growing) s = m.moveOpening(g.host, g.index, shift);
  // set_opening_size checks only the other openings: the grown end must stay on the wall (move_opening's check,
  // asked by a hair's move either way: an opening that reaches the wall's end may move inwards).
  if (s && growing) {
    const double hair = 2 * tolerance::kLinear;
    if (!m.canMoveOpening(g.host, g.index, gp_Vec(g.along) * hair) &&
        !m.canMoveOpening(g.host, g.index, gp_Vec(g.along) * -hair))
      s = Status::failure("The opening does not fit on the wall there");
  }
  if (!s) {
    history.abortGroup();
    return s;
  }
  history.endGroup();
  return s;
  });
}

void OpeningGrips::reselect(const doc::ObjectId& hostId, const std::string& id) {
  // The hole's faces as they are now: the opening stays selected (its grips come back where it is).
  host_.viewport().syncNow();
  const auto indices = host_.modeler().openingIndices(hostId, {id});
  if (!indices || indices->empty()) return;
  const std::vector<ElementRef> hole = openingHoleFaces(host_, hostId, indices->front());
  if (!hole.empty()) host_.setElementSelection(hole);
}

bool OpeningGrips::mouseRelease(const ToolEvent& e) {
  if (!grab_) return false;
  (void)e;
  Grab g = *grab_;
  grab_.reset();
  if (!g.dragging) {  // a click: the opening stays selected, its grips shown (lane uxwalk3: they waited for the cursor to move)
    refresh();
    return true;
  }
  host_.viewport().setPreview(TopoDS_Shape());
  follow_.clear(host_.viewport());
  host_.viewport().hideSnap();
  if (std::abs(g.t) < 0.5) {
    host_.setMeasurement(QString(), QString());
    refresh();
    return true;
  }
  doc::Modeler& m = host_.modeler();
  recent_.begin(m);
  const Status s = commit(g, g.t);
  if (!s) {
    host_.reportError(QObject::tr("開口 %1 を変えられません：%2").arg(g.index).arg(userMessage(QString::fromStdString(s.message()))));
    host_.setMeasurement(QString(), QString());
    refresh();
    return true;
  }
  recent_.mark(m);
  recent_.by = this;
  last_ = g;
  reselect(g.host, g.id);
  if (g.corner) {  // lane slopewin1
    const auto [left, right] = heightsOf(g, g.t);
    host_.setMeasurement(g.end < 0 ? QObject::tr("左の高さ") : QObject::tr("右の高さ"), mm0(g.end < 0 ? left : right));
    host_.setStatus(QObject::tr("開口 %1 の高さを 左 %2・右 %3 にしました。続けて数値を打つと、つかんだ側をその高さに直します（Ctrl+Z 1 回で戻る）")
                        .arg(QString::number(g.index), mm0(left), mm0(right)));
  } else if (g.end == 0) {
    host_.setMeasurement(QObject::tr("距離"), mm0(std::abs(g.t)));
    host_.setStatus(QObject::tr("開口 %1 を壁に沿って %2 動かしました。続けて数値を打つと、その距離に直します（Ctrl+Z 1 回で戻る）")
                        .arg(g.index).arg(mm0(g.t)));
  } else {
    const double width = g.width + (g.end < 0 ? -g.t : g.t);
    host_.setMeasurement(QObject::tr("幅"), mm0(width));
    host_.setStatus(QObject::tr("開口 %1 の幅を %2 にしました（反対の端はそのまま）。続けて数値を打つと、その幅に直します（Ctrl+Z 1 回で戻る）")
                        .arg(g.index).arg(mm0(width)));
  }
  refresh();
  return true;
}

bool OpeningGrips::applyMeasurement(const QString& text) {
  doc::Modeler& m = host_.modeler();
  if (!last_ || recent_.by != this || !recent_.fresh(m)) return false;  // lane codereview2: a furnishing dragged since is not taken back
  // Lane uxwalk3: something else selected since: a number typed for it must not move the opening left behind.
  const auto selected = selectedOpeningOf(host_);
  const auto moved = m.openingIndices(last_->host, {last_->id});
  if (!selected || !moved || moved->empty() || *selected != std::make_pair(last_->host, moved->front())) return false;
  const auto value = units::parseLength(text.trimmed().toStdString());
  if (!value) {
    host_.reportError(QObject::tr("長さを入力します: %1").arg(text));
    return true;
  }
  const Grab g = *last_;
  double t = 0.0;
  if (g.corner) {  // lane slopewin1: the height at the end taken
    if (*value < 0) {
      host_.reportError(QObject::tr("左右の高さは 0 以上にします（0 は三角）"));
      return true;
    }
    t = *value - (g.end < 0 ? g.left : g.right);
  } else if (g.end == 0) {
    // The distance from where the opening was, the same way as dragged (a minus sign: the other way).
    t = std::copysign(1.0, g.t) * *value;
  } else {
    if (*value < kMinWidth) {
      host_.reportError(QObject::tr("幅は %1 以上にします").arg(mm0(kMinWidth)));
      return true;
    }
    t = g.end < 0 ? g.width - *value : *value - g.width;
  }
  const Status s = recent_.replace(m, [&] { return commit(g, t); });
  if (!s) {
    host_.reportError(QObject::tr("開口 %1 を変えられません：%2").arg(g.index).arg(userMessage(QString::fromStdString(s.message()))));
    return true;
  }
  last_->t = t;
  reselect(g.host, g.id);
  if (g.corner)
    host_.setStatus(QObject::tr("開口 %1 の%2の高さを %3 にしました（直した値。反対の端はそのまま）")
                        .arg(QString::number(g.index), g.end < 0 ? QObject::tr("左") : QObject::tr("右"), mm0(*value)));
  else if (g.end == 0)
    host_.setStatus(QObject::tr("開口 %1 を壁に沿って %2 動かしました（直した値）").arg(g.index).arg(mm0(t)));
  else
    host_.setStatus(QObject::tr("開口 %1 の幅を %2 にしました（直した値。反対の端はそのまま）").arg(g.index).arg(mm0(*value)));
  shownFor_.reset();
  refresh();
  return true;
}

}  // namespace sbr::app

namespace sbr::app {

std::optional<doc::ObjectId> planRoomAt(ToolHost& host, const QPoint& pos) {
  const auto cut = host.viewport().planCut();
  if (!cut) return std::nullopt;
  const snap::Ray ray = host.viewport().rayAt(pos);
  if (std::abs(ray.direction.Z()) <= 1e-6) return std::nullopt;
  const doc::Modeler& m = host.modeler();
  std::optional<doc::ObjectId> found;
  double best = 1e300;
  for (const doc::RoomInfo& room : doc::Modeler::roomsIn(m.document())) {
    if (room.id.empty() || room.at.Z() > *cut + 1.0 || *cut - room.at.Z() > 2500.0) continue;
    if (addressedIn(m.document(), room.id, host.editingGroup()) != room.id) continue;
    const std::vector<gp_Pnt>& outline = room.innerKnown && room.inner.size() >= 3 ? room.inner : room.centre;
    if (outline.size() < 3) continue;
    const double t = (room.at.Z() - ray.origin.Z()) / ray.direction.Z();
    const gp_Pnt p = ray.origin.Translated(gp_Vec(ray.direction) * t);
    bool inside = false;
    for (std::size_t i = 0, j = outline.size() - 1; i < outline.size(); j = i++) {
      const gp_Pnt& a = outline[i];
      const gp_Pnt& b = outline[j];
      if ((a.Y() > p.Y()) != (b.Y() > p.Y()) && p.X() < (b.X() - a.X()) * (p.Y() - a.Y()) / (b.Y() - a.Y()) + a.X())
        inside = !inside;
    }
    if (!inside) continue;
    const double d = std::hypot(p.X() - room.at.X(), p.Y() - room.at.Y());  // nested regions: the nearer marker
    if (d < best) best = d, found = room.id;
  }
  return found;
}

}  // namespace sbr::app
