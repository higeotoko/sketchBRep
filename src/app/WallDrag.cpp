#include "WallDrag.h"

#include <algorithm>
#include <cmath>

#include <QLineF>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <TopoDS_Shape.hxx>
#include <gp_Trsf.hxx>

#include "MeaningColors.h"
#include "Viewport.h"
#include "sbr/Units.h"
#include "sbr/doc/Modeler.h"

namespace sbr::app {
namespace {
constexpr int kDragStart = 5;       // widget pixels before a press is a drag
constexpr double kSnapReach = 8.0;  // logical pixels within which it holds to a target
constexpr double kModule = 455.0;   // mm
constexpr double kReach = 20000.0;  // mm: walls farther off are not this one's

QString mm0(double v) { return QObject::tr("%1 mm").arg(QString::number(v, 'f', 0)); }

gp_Trsf shift(const gp_Vec& by) {
  gp_Trsf t;
  t.SetTranslation(by);
  return t;
}
}  // namespace

std::optional<gp_Pnt> WallDrag::onCut(const QPoint& pos) const {
  const auto cut = host_.viewport().planCut();
  if (!cut) return std::nullopt;
  const snap::Ray ray = host_.viewport().rayAt(pos);
  if (std::abs(ray.direction.Z()) <= 1e-6) return std::nullopt;
  return ray.origin.Translated(gp_Vec(ray.direction) * ((*cut - ray.origin.Z()) / ray.direction.Z()));
}

bool WallDrag::arm(const ToolEvent& e, const doc::ObjectId& id) {
  cancel();
  const doc::Modeler& m = host_.modeler();
  const doc::Document& d = m.document();
  const doc::Object* wall = d.find(id);
  const auto held = onCut(e.pos);
  if (!held || !wall || wall->locked || host_.selection() != std::vector<doc::ObjectId>{id}) return false;
  const auto kind = wall->attributes.find("kind");
  if (kind == wall->attributes.end() || kind->second != "wall") return false;
  // All of it is selected, not one face of it (Alt): that one is for push / pull.
  if (host_.wholeSelection().empty() && host_.elementSelection().size() < host_.viewport().allElements(id).size()) return false;
  const auto line = doc::Modeler::wallReferenceLine(d, *wall);
  if (!line) return false;
  gp_Vec along(line->first, line->second);
  along.SetZ(0.0);
  if (along.Magnitude() < 1.0) return false;
  along.Normalize();
  Grab g;
  g.wall = id;
  g.line = gp_Pnt((line->first.X() + line->second.X()) / 2, (line->first.Y() + line->second.Y()) / 2, held->Z());
  g.across = gp_Vec(-along.Y(), along.X(), 0.0);
  g.half = along * (line->first.Distance(line->second) / 2);
  g.held = *held;
  g.pressed = e.pos;
  std::optional<double> nearestGrid;
  for (const doc::Object& o : d.objects()) {
    const doc::GridSpec* grid = m.gridSpec(o.id);
    if (!grid || !o.visible) continue;
    const gp_Trsf at = d.worldTransform(o);
    const auto add = [&](const doc::GridAxis& axis, bool xLine) {
      const gp_Pnt p = (xLine ? gp_Pnt(axis.offset, 0, 0) : gp_Pnt(0, axis.offset, 0)).Transformed(at);
      const gp_Vec v = (xLine ? gp_Vec(0, 1, 0) : gp_Vec(1, 0, 0)).Transformed(at);
      if (std::abs(v.Dot(g.across)) > 1e-4) return;  // not parallel to the wall
      const double s = gp_Vec(g.line, p).Dot(g.across);
      g.targets.push_back({s, QObject::tr("通り芯 %1").arg(QString::fromStdString(axis.name))});
      if (!nearestGrid || std::abs(s) < std::abs(*nearestGrid)) nearestGrid = s;
    };
    for (const doc::GridAxis& a : grid->x) add(a, true);
    for (const doc::GridAxis& a : grid->y) add(a, false);
  }
  for (const doc::Object& o : d.objects()) {
    const auto other = o.attributes.find("kind");
    if (o.id == id || other == o.attributes.end() || other->second != "wall" || !d.isVisible(o.id)) continue;
    const auto its = doc::Modeler::wallReferenceLine(d, o);
    if (!its) continue;
    gp_Vec v(its->first, its->second);
    v.SetZ(0.0);
    if (v.Magnitude() < 1.0 || std::abs(v.Normalized().Dot(g.across)) > 1e-4) continue;
    const double s = gp_Vec(g.line, its->first).Dot(g.across);
    if (std::abs(s) > 1.0 && std::abs(s) < kReach) g.targets.push_back({s, QObject::tr("ほかの壁の線")});
  }
  g.moduleOrigin = nearestGrid.value_or(0.0);
  grab_ = std::move(g);
  return true;
}

double WallDrag::snap(Grab& g, double t, bool off) const {
  Viewport& vp = host_.viewport();
  g.snapped.clear();
  const double perMm = QLineF(vp.toWidget(g.line), vp.toWidget(g.line.Translated(g.across * 1000.0))).length() / 1000.0;
  if (off || perMm <= 1e-9) {
    vp.hideSnap();
    return t;
  }
  const double reach = kSnapReach / perMm;
  const Target* best = nullptr;
  for (const Target& target : g.targets)
    if (const double gap = std::abs(target.s - t); gap <= reach && (!best || gap < std::abs(best->s - t))) best = &target;
  double at = t;
  if (best) {
    at = best->s;
    g.snapped = best->name;
  } else if (const double module = g.moduleOrigin + std::round((t - g.moduleOrigin) / kModule) * kModule; std::abs(module - t) <= reach) {
    at = module;
    g.snapped = QObject::tr("モジュール %1").arg(mm0(kModule));
  } else {
    vp.hideSnap();
    return std::round(t);
  }
  snap::SnapResult shown;
  shown.kind = snap::SnapKind::Endpoint;
  shown.point = g.line.Translated(g.across * at);
  vp.showSnap(shown, g.line, g.snapped);
  return at;
}

void WallDrag::show(const Grab& g) {
  const gp_Trsf by = shift(g.across * g.t);
  const TopoDS_Shape along = follow_.at(host_.modeler(), {g.wall}, by).value_or(TopoDS_Shape());
  host_.viewport().setGhost({g.wall}, by, along);
  // Where it was, how far it went, and the line it holds to (longer than the wall, so that it is seen beside it).
  std::vector<std::pair<TopoDS_Shape, Quantity_Color>> marks;
  const auto mark = [&](const gp_Pnt& a, const gp_Pnt& b, const Quantity_Color& color) {
    if (a.Distance(b) > 1.0) marks.emplace_back(BRepBuilderAPI_MakeEdge(a, b).Edge(), color);
  };
  const Quantity_Color guide = meaningShape(Meaning::Guide), was = meaningShape(Meaning::Unrated);
  const gp_Pnt now = g.line.Translated(g.across * g.t);
  mark(g.line.Translated(g.half * -1.0), g.line.Translated(g.half), was);
  mark(g.line, now, guide);
  if (!g.snapped.isEmpty()) {
    const gp_Vec past = g.half + g.half.Normalized() * 1500.0;
    mark(now.Translated(past * -1.0), now.Translated(past), guide);
  }
  host_.viewport().setMarks("walldrag", marks);
  host_.setMeasurement(QObject::tr("距離"), mm0(std::abs(g.t)));
  host_.setStatus(QObject::tr("壁を動かす：%1%2。離すと決まります。Shift で吸い付かせない。Esc でやめる")
                      .arg(mm0(std::abs(g.t)), g.snapped.isEmpty() ? QString() : QObject::tr("（%1）").arg(g.snapped)));
}

bool WallDrag::mouseMove(const ToolEvent& e) {
  if (!grab_) return false;
  if (!grab_->dragging) {
    if ((e.pos - grab_->pressed).manhattanLength() < kDragStart) return true;
    grab_->dragging = true;
  }
  if (const auto at = onCut(e.pos))
    grab_->t = snap(*grab_, gp_Vec(grab_->held, *at).Dot(grab_->across), e.modifiers & Qt::ShiftModifier);
  show(*grab_);
  return true;
}

void WallDrag::cancel() {
  if (dragging()) {
    follow_.stop();
    host_.viewport().setMarks("walldrag", {});
    host_.viewport().clearPreview();
    host_.viewport().hideSnap();
    host_.setMeasurement(QString(), QString());
  }
  grab_.reset();
}

Status WallDrag::move(const Grab& g, double t) {
  return host_.modeler().transform({g.wall}, shift(g.across * t), QObject::tr("移動").toStdString());
}

void WallDrag::settled(const Grab& g) {
  host_.viewport().syncNow();
  host_.setElementSelection(host_.viewport().allElements(g.wall));
  host_.setMeasurement(QObject::tr("距離"), mm0(std::abs(g.t)));
  const QString joined = joinFollowText(host_.modeler().lastJoinFollow());
  host_.setStatus(QObject::tr("壁を %1 動かしました%2。続けて数値を打つと、動かした距離を直します（Ctrl+Z 1 回で戻る）%3")
                      .arg(mm0(std::abs(g.t)), g.snapped.isEmpty() ? QString() : QObject::tr("（%1）").arg(g.snapped),
                           joined.isEmpty() ? QString() : QStringLiteral(" ｜ ") + joined));
}

bool WallDrag::mouseRelease(const ToolEvent&) {
  if (!grab_) return false;
  const Grab g = *grab_;
  grab_.reset();
  if (!g.dragging) return true;  // a click: it stays selected
  if (std::abs(g.t) > 0.5) follow_.settle(shift(g.across * g.t));
  follow_.stop();
  host_.viewport().setMarks("walldrag", {});
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
  if (std::abs(g.t) <= 0.5) {
    host_.setMeasurement(QString(), QString());
    return true;
  }
  doc::Modeler& m = host_.modeler();
  recent_.begin(m);
  if (const Status s = move(g, g.t); !s) {
    host_.setMeasurement(QString(), QString());
    host_.reportError(QObject::tr("壁を動かせません：%1").arg(QString::fromStdString(s.message())));
    return true;
  }
  recent_.mark(m);
  recent_.by = this;
  last_ = g;
  settled(g);
  return true;
}

bool WallDrag::applyMeasurement(const QString& text) {
  doc::Modeler& m = host_.modeler();
  if (!last_ || recent_.by != this || !recent_.fresh(m) || host_.selection() != std::vector<doc::ObjectId>{last_->wall}) return false;
  const auto value = units::parseLength(text.trimmed().toStdString());
  if (!value) {
    host_.reportError(QObject::tr("長さを入力します: %1").arg(text));
    return true;
  }
  Grab g = *last_;
  g.t = g.t < 0 ? -*value : *value;
  g.snapped.clear();
  if (const Status s = recent_.replace(m, [&] { return move(g, g.t); }); !s) {
    host_.reportError(QObject::tr("壁を動かせません：%1").arg(QString::fromStdString(s.message())));
    return true;
  }
  last_ = g;
  settled(g);
  return true;
}

}  // namespace sbr::app
