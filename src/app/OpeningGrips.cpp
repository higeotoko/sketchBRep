// Lane gui3: a door / window taken and changed by the select tool itself (see OpeningGrips.h).
#include "OpeningGrips.h"

#include <algorithm>
#include <cmath>

#include <QCursor>
#include <QLineF>

#include <BRepPrimAPI_MakeBox.hxx>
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
#include "sbr/doc/Schedules.h"

namespace sbr::app {

namespace {

constexpr int kGripReach = 10;   // logical pixels from a grip's centre that take it
constexpr int kDragStart = 5;    // pixels the cursor goes before a press becomes a drag
constexpr double kMinWidth = 100.0;  // narrower than this an opening is not made by dragging an end

QString mm0(double v) { return QString::fromStdString(units::formatLength(std::round(v), 0)); }

std::optional<doc::Modeler::OpeningInfo> infoOf(const doc::Modeler& m, const doc::ObjectId& hostId, std::size_t index) {
  const auto list = m.openings(hostId);
  if (!list) return std::nullopt;
  for (const doc::Modeler::OpeningInfo& o : *list)
    if (o.index == index && std::abs(o.normal.Z()) <= 1e-6) return o;
  return std::nullopt;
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

std::optional<std::pair<doc::ObjectId, std::size_t>> openingUnderCursor(ToolHost& host, const ToolEvent& e) {
  if (host.viewport().planCut()) {
    if (auto under = planOpeningAt(host, e.pos)) return under;
  }
  // 3D (or a plan away from an opening's place): a face inside the hole, or an edge of one (those faces are narrow
  // on screen: the press often lands on the hole's outline), as the move tool takes it.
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
  return {middle.Translated(gp_Vec(along) * (-o.along / 2)), middle.Translated(gp_Vec(along) * (o.along / 2))};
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
  if (!shownFor_ || std::get<0>(*shownFor_) != selected->first || std::get<1>(*shownFor_) != selected->second ||
      std::get<2>(*shownFor_) != revision) {
    const auto info = infoOf(host_.modeler(), selected->first, selected->second);
    if (!info) {
      clear();
      return;
    }
    grips_ = gripPoints(*info);
    shownFor_ = std::make_tuple(selected->first, selected->second, revision);
    hot_ = -2;  // shown again below
  }
  int hot = -1;
  if (cursor) {
    for (std::size_t i = 0; i < grips_.size(); ++i)
      if (QLineF(QPointF(vp.toWidget(grips_[i])), QPointF(*cursor)).length() <= kGripReach) hot = static_cast<int>(i);
  }
  if (hot != hot_) {
    hot_ = hot;
    const auto info = infoOf(host_.modeler(), selected->first, selected->second);
    const gp_Dir along = info ? gp::DZ().Crossed(info->normal) : gp::DX();
    vp.showGrips(grips_, hot_, gp_Ax3(gp::Origin(), gp::DZ(), along), TopoDS_Shape());
  }
  // The cursor tells what a press does here: a grip changes the width.
  if (hot >= 0) {
    vp.setToolCursor(QCursor(Qt::SizeHorCursor));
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
                                                       const ToolEvent& e) const {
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
  return g;
}

std::optional<double> OpeningGrips::alongAt(const Grab& g, const QPoint& pos) const {
  const snap::Ray ray = host_.viewport().rayAt(pos);
  const double facing = gp_Vec(ray.direction).Dot(gp_Vec(g.planeNormal));
  if (std::abs(facing) < 1e-6) return std::nullopt;
  const double t = gp_Vec(ray.origin, g.anchor).Dot(gp_Vec(g.planeNormal)) / facing;
  const gp_Pnt p = ray.origin.Translated(gp_Vec(ray.direction) * t);
  return gp_Vec(g.anchor, p).Dot(gp_Vec(g.along));
}

bool OpeningGrips::pressGrip(const ToolEvent& e) {
  const auto selected = selectedOpeningOf(host_);
  if (!selected) return false;
  refresh(e.pos);
  if (hot_ < 0) return false;
  grab_ = grabAt(selected->first, selected->second, hot_ == 0 ? -1 : 1, e);
  return grab_.has_value();
}

void OpeningGrips::armMove(const ToolEvent& e, const doc::ObjectId& hostId, std::size_t index) {
  grab_ = grabAt(hostId, index, 0, e);
}

void OpeningGrips::cancel() {
  if (grab_ && grab_->dragging) {
    host_.viewport().setPreview(TopoDS_Shape());
    host_.setMeasurement(QString(), QString());
  }
  grab_.reset();
}

void OpeningGrips::preview(const Grab& g) {
  double from = -g.width / 2, to = g.width / 2;
  if (g.end == 0) from += g.t, to += g.t;
  else if (g.end < 0) from += g.t;
  else to += g.t;
  host_.viewport().setPreview(openingBox(g.center, g.normal, g.along, g.bottom, g.height, g.depth, from, to), true);
  const doc::Modeler& m = host_.modeler();
  const auto info = infoOf(m, g.host, g.index);
  const QString name = QObject::tr("開口 %1").arg(g.index);
  if (g.end == 0) {
    const Status can = std::abs(g.t) < tolerance::kLinear ? Status::success()
                                                          : m.canMoveOpening(g.host, g.index, gp_Vec(g.along) * g.t);
    const double offset = info ? info->offset + g.t : g.t;
    host_.setMeasurement(QObject::tr("距離"), mm0(std::abs(g.t)));
    host_.setStatus(can ? QObject::tr("%1 を壁に沿って %2 mm 動かす（壁の端から %3）。離すと決まります。Esc でやめる")
                              .arg(name, mm0(g.t), mm0(offset))
                        : QObject::tr("%1 はそこへは動かせません：%2")
                              .arg(name, userMessage(QString::fromStdString(can.message()))));
  } else {
    const double width = g.width + (g.end < 0 ? -g.t : g.t);
    host_.setMeasurement(QObject::tr("幅"), mm0(width));
    host_.setStatus(QObject::tr("%1 の幅 %2 → %3 mm（%4の端を動かし、反対の端はそのまま）。離すと決まります。Esc でやめる")
                        .arg(name, mm0(g.width), mm0(width), g.end < 0 ? QObject::tr("左") : QObject::tr("右")));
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
  if (const auto s = alongAt(*grab_, e.pos)) {
    double t = std::round(*s - grab_->s0);  // whole millimetres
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
  if (g.end == 0) return m.moveOpening(g.host, g.index, gp_Vec(g.along) * t);
  // One end moved: the width (set_opening_size keeps the centre) and the centre half the way (move_opening), one
  // step. Growing, the move goes first and shrinking last, so no step reaches past where the opening was or will be.
  const double width = g.width + (g.end < 0 ? -t : t);
  if (width < kMinWidth - tolerance::kLinear) return Status::failure("The opening would be too narrow");
  const gp_Vec shift = gp_Vec(g.along) * (t / 2);
  const bool growing = width > g.width;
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
  if (!g.dragging) return true;  // a click: the opening stays selected
  host_.viewport().setPreview(TopoDS_Shape());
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
  last_ = g;
  reselect(g.host, g.id);
  if (g.end == 0) {
    host_.setMeasurement(QObject::tr("距離"), mm0(std::abs(g.t)));
    host_.setStatus(QObject::tr("開口 %1 を壁に沿って %2 mm 動かしました。続けて数値を打つと、その距離に直します（Ctrl+Z 1 回で戻る）")
                        .arg(g.index).arg(mm0(g.t)));
  } else {
    const double width = g.width + (g.end < 0 ? -g.t : g.t);
    host_.setMeasurement(QObject::tr("幅"), mm0(width));
    host_.setStatus(QObject::tr("開口 %1 の幅を %2 mm にしました（反対の端はそのまま）。続けて数値を打つと、その幅に直します（Ctrl+Z 1 回で戻る）")
                        .arg(g.index).arg(mm0(width)));
  }
  refresh();
  return true;
}

bool OpeningGrips::applyMeasurement(const QString& text) {
  doc::Modeler& m = host_.modeler();
  if (!last_ || !recent_.fresh(m)) return false;
  const auto value = units::parseLength(text.trimmed().toStdString());
  if (!value) {
    host_.reportError(QObject::tr("長さを入力してください: %1").arg(text));
    return true;
  }
  const Grab g = *last_;
  double t = 0.0;
  if (g.end == 0) {
    // The distance from where the opening was, the same way as dragged (a minus sign: the other way).
    t = std::copysign(1.0, g.t) * *value;
  } else {
    if (*value < kMinWidth) {
      host_.reportError(QObject::tr("幅は %1 mm 以上にしてください").arg(mm0(kMinWidth)));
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
  if (g.end == 0)
    host_.setStatus(QObject::tr("開口 %1 を壁に沿って %2 mm 動かしました（直した値）").arg(g.index).arg(mm0(t)));
  else
    host_.setStatus(QObject::tr("開口 %1 の幅を %2 mm にしました（直した値。反対の端はそのまま）").arg(g.index).arg(mm0(*value)));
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
