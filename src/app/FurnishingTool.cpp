// Lane furniture1: the 造作 on the screen (FurnishingTool.h).
#include "FurnishingTool.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include <QLineF>
#include <QObject>

#include <TopLoc_Location.hxx>
#include <gp_Ax3.hxx>

#include "Cursors.h"
#include "Messages.h"
#include "Viewport.h"
#include "sbr/Units.h"

namespace sbr::app {
namespace {
constexpr int kDragStart = 5;       // widget pixels before a press is a drag
constexpr double kGripReach = 11.0;  // widget pixels round a grip
constexpr double kStopReach = 10.0;  // widget pixels: a width held to the wall's end
constexpr double kStep = 10.0;      // mm: sizes go by this (Shift: by 1)

QString mm0(double v) { return QString::fromStdString(units::formatLength(std::round(v), 0)); }
QString why(const Status& s) { return userMessage(QString::fromStdString(s.message())); }
QString sizeOf(const doc::FurnishingSpec& s) {
  return QObject::tr("幅 %1・奥行 %2・上端 %3").arg(mm0(s.width), mm0(doc::furnishingReach(s)), mm0(doc::furnishingTop(s)));
}
TopoDS_Shape shapeOf(const doc::FurnishingSpec& spec, const gp_Trsf& place) {
  const TopoDS_Shape s = doc::furnishingShape(spec);
  return s.IsNull() ? s : s.Moved(TopLoc_Location(place));
}
}  // namespace

// ---- placing

QString FurnishingTool::name() const { return QObject::tr("造作"); }
QCursor FurnishingTool::cursor() const { return toolCursor(CursorKind::Text); }

void FurnishingTool::setKind(const std::string& kind) {
  if (doc::furnishingKind(kind)) kind_ = kind;
  width_.reset();
  placed_.clear();
}

void FurnishingTool::activate() {
  resetTracking();
  resetLock();
  placed_.clear();
  host_.viewport().setPickMode(PickMode::None);
  host_.viewport().clearPreview();
  const doc::FurnishingKind* k = doc::furnishingKind(kind_);
  if (!k) return;
  host_.setMeasurement(QObject::tr("幅"), width_ ? mm0(*width_) : k->fill ? QString() : mm0(k->usual.width));
  if (doc::furnishingGuard(kind_)) {  // lane fitout1
    host_.setStatus(QObject::tr("%1：2 階の床の開口の縁の近くをクリック　数値：幅\n縁の長さに合わせて、床の側に立てます").arg(QString::fromStdString(k->label)));
    return;
  }
  host_.setStatus(k->fill ? QObject::tr("%1：室の中をクリック（壁から壁まで置きます。作業面の階の床）").arg(QString::fromStdString(k->label))
                          : QObject::tr("%1：付けたい壁の近くをクリック　数値：幅\n既定の大きさで、壁に付けて置きます。高さは作業面の階の床")
                                .arg(QString::fromStdString(k->label)));
}

void FurnishingTool::cancel() {
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

std::optional<doc::FurnishingFit> FurnishingTool::fitAt(const ToolEvent& e, gp_Pnt* pick) {
  const doc::FurnishingKind* k = doc::furnishingKind(kind_);
  const double floor = host_.viewport().workOffset();
  const snap::Ray ray = host_.viewport().rayAt(e.pos);
  if (!k || std::abs(ray.direction.Z()) < 1e-6) return std::nullopt;
  const double t = (floor - ray.origin.Z()) / ray.direction.Z();
  const gp_Pnt at(ray.origin.X() + ray.direction.X() * t, ray.origin.Y() + ray.direction.Y() * t, floor);
  if (pick) *pick = at;
  doc::FurnishingSpec spec = k->usual;
  if (width_) spec.width = *width_;
  return doc::fitFurnishing(host_.modeler().document(), spec, at, width_.has_value());
}

void FurnishingTool::mouseMove(const ToolEvent& e) {
  const auto fit = fitAt(e);
  if (!fit) return;
  host_.viewport().setPreview(shapeOf(fit->spec, fit->place), true);
  host_.setStatus(QObject::tr("%1（%2）：%3").arg(QString::fromStdString(doc::furnishingKind(kind_)->label), sizeOf(fit->spec), QString::fromStdString(fit->said)));
}

void FurnishingTool::mousePress(const ToolEvent& e) {
  gp_Pnt pick;
  if (!fitAt(e, &pick)) return;
  doc::Modeler& m = host_.modeler();
  doc::FurnishingInput input;
  input.kind = kind_;
  input.position = pick;
  input.width = width_;
  recent_.begin(m);
  const auto id = doc::placeFurnishing(m, input);
  host_.viewport().clearPreview();
  if (!id) {
    host_.reportError(userMessage(QString::fromStdString(id.error())));
    return;
  }
  recent_.mark(m);
  placed_ = id.value();
  host_.setSelection({placed_});
  const auto f = doc::furnishingOf(m.document(), placed_);
  if (!f) return;
  QString problems;
  for (const std::string& p : f->problems) problems += (problems.isEmpty() ? QObject::tr("要確認：") : QObject::tr("・")) + QString::fromStdString(p);
  host_.setMeasurement(QObject::tr("幅"), mm0(f->spec.width));
  host_.setStatus(QObject::tr("%1 %2 を置きました（%3）。数値を打つと幅が変わります。選択ツールで、つかんで大きさと場所を直せます（Ctrl+Z で戻せます）%4")
                      .arg(QString::fromStdString(f->spec.mark), QString::fromStdString(f->label), sizeOf(f->spec),
                           problems.isEmpty() ? QString() : QObject::tr("。") + problems));
}

void FurnishingTool::applyMeasurement(const QString& text) {
  const auto value = units::parseLength(text.trimmed().toStdString());
  if (!value) {
    host_.reportError(QObject::tr("長さを入力します: %1").arg(text));
    return;
  }
  doc::Modeler& m = host_.modeler();
  if (!placed_.empty() && recent_.fresh(m)) {
    doc::FurnishingInput input;
    input.width = *value;
    input.refit = true;  // still along its wall, inside the room
    const Status s = recent_.revise(m, [&] {
      const auto now = doc::furnishingOf(m.document(), placed_);
      if (now && now->room.empty()) input.refit = false;
      return doc::changeFurnishing(m, placed_, input);
    });
    if (!s) host_.reportError(QObject::tr("造作の幅を変えられません：%1").arg(why(s)));
    else host_.setMeasurement(QObject::tr("幅"), mm0(*value)), host_.setStatus(QObject::tr("幅を %1 にしました（置いた時と合わせて Ctrl+Z 1 回で戻る）").arg(mm0(*value)));
    host_.setSelection({placed_});
    return;
  }
  width_ = *value;
  host_.setStatus(QObject::tr("次に置く造作の幅：%1").arg(mm0(*value)));
}

// ---- the select tool's grips

std::optional<doc::FurnishingInfo> selectedFurnishingOf(ToolHost& host) {
  const std::vector<doc::ObjectId> ids = host.wholeSelection();
  if (ids.size() != 1 || !host.elementSelection().empty()) return std::nullopt;
  const doc::Document& document = host.modeler().document();
  const doc::Object* o = document.find(ids.front());
  if (!o || o->locked || !doc::isFurnishing(*o)) return std::nullopt;
  return doc::furnishingOf(document, ids.front());
}

std::vector<FurnishingGrips::Grip> FurnishingGrips::gripsOf(const doc::FurnishingInfo& f) {
  const doc::FurnishingSpec& s = f.spec;
  const double w = s.width / 2, reach = doc::furnishingReach(s), low = doc::furnishingBottom(s), high = doc::furnishingTop(s), z = (low + high) / 2;
  const gp_Dir right = gp_Dir(1, 0, 0).Transformed(f.place), front = f.front();
  std::vector<Grip> out{{What::Left, f.at(-w, -reach / 2, z), right.Reversed(), s.width}, {What::Right, f.at(w, -reach / 2, z), right, s.width}};
  const bool bar = doc::furnishingBar(s.kind);
  const bool upperOnly = s.kind == "closet" && s.middle <= 0;
  if (upperOnly) out.push_back({What::UpperDepth, f.at(0, -reach, high), front, s.upperDepth});
  else if (s.kind != "mirror" && s.kind != "niche") out.push_back({What::Depth, f.at(0, -reach, s.kind == "closet" ? s.middle : z), front, s.depth});
  if (s.kind == "counter" || bar) {
    out.push_back({What::Mount, f.at(0, -reach / 2, high), gp::DZ(), s.mount});
  } else if (s.kind == "closet") {
    if (s.middle > 0) out.push_back({What::Middle, f.at(0, -reach / 2, s.middle), gp::DZ(), s.middle});
    if (s.upperDepth > 0) out.push_back({What::Height, f.at(0, -s.upperDepth / 2, s.height), gp::DZ(), s.height});
  } else {
    if (s.kind != "shelf" || s.tiers > 1) out.push_back({What::Height, f.at(0, -reach / 2, high), gp::DZ(), s.height});
    out.push_back({What::Mount, f.at(0, -reach, low), gp::DZ(), s.mount});
  }
  return out;
}

QString FurnishingGrips::wordOf(What what) {
  switch (what) {
    case What::Move: return QObject::tr("距離");
    case What::Left:
    case What::Right: return QObject::tr("幅");
    case What::Depth: return QObject::tr("奥行");
    case What::UpperDepth: return QObject::tr("枕棚の奥行");
    case What::Height: return QObject::tr("高さ");
    case What::Mount: return QObject::tr("取付高さ");
    case What::Middle: return QObject::tr("中段の高さ");
  }
  return {};
}

void FurnishingGrips::show(const doc::FurnishingInfo& f) {
  const std::optional<double> cut = host_.viewport().planCut();
  // Not those along the way it is looked at: they could not be dragged, and lie on the ones that can (from above, the
  // heights on the depth).
  shownAt_ = gp_Pnt(f.place.TranslationPart());
  shownWay_ = lookAt(shownAt_);
  grips_ = gripsOf(f);
  grips_.erase(std::remove_if(grips_.begin(), grips_.end(), [&](const Grip& g) { return std::abs(g.axis.Dot(shownWay_)) > 0.97; }), grips_.end());
  points_.clear();
  for (Grip& g : grips_) {
    if (cut && g.at.Z() > *cut) g.at.SetZ(*cut);
    points_.push_back(g.at);
  }
  shownFor_ = std::make_pair(f.id, host_.modeler().history().revision());
  shownCut_ = cut.has_value();
}
gp_Dir FurnishingGrips::lookAt(const gp_Pnt& at) const {
  const Viewport& vp = host_.viewport();
  return vp.rayAt(vp.toWidget(at)).direction;
}

void FurnishingGrips::refresh(const std::optional<QPoint>& cursor) {
  if (grab_ && grab_->dragging) return;
  Viewport& vp = host_.viewport();
  const std::vector<doc::ObjectId> ids = host_.wholeSelection();
  const bool same = shownFor_ && ids.size() == 1 && ids.front() == shownFor_->first && host_.modeler().history().revision() == shownFor_->second &&
                    shownCut_ == vp.planCut().has_value() && host_.elementSelection().empty();
  if (!same || lookAt(shownAt_).Angle(shownWay_) > 0.02) {
    const auto selected = selectedFurnishingOf(host_);
    if (!selected) {
      clear();
      return;
    }
    show(*selected);
    hot_ = -2;  // shown again below
  }
  int hot = -1;
  double least = kGripReach;
  if (cursor)
    for (std::size_t i = 0; i < points_.size(); ++i)
      if (const double d = QLineF(QPointF(vp.toWidget(points_[i])), QPointF(*cursor)).length(); d <= least) least = d, hot = static_cast<int>(i);
  if (hot != hot_) {
    hot_ = hot;
    vp.showGrips(points_, hot_, gp_Ax3(gp::Origin(), gp::DZ(), grips_.front().axis), TopoDS_Shape());
  }
  if (hot >= 0) {
    const QPointF a = vp.toWidget(points_[static_cast<std::size_t>(hot)]),
                  b = vp.toWidget(points_[static_cast<std::size_t>(hot)].Translated(gp_Vec(grips_[static_cast<std::size_t>(hot)].axis) * 500.0));
    vp.setToolCursor(QCursor(std::abs(a.x() - b.x()) >= std::abs(a.y() - b.y()) ? Qt::SizeHorCursor : Qt::SizeVerCursor));
    cursorSet_ = true;
  } else if (cursorSet_) {
    vp.setToolCursor(toolCursor(CursorKind::Select));
    cursorSet_ = false;
  }
}

void FurnishingGrips::clear() {
  if (shownFor_ || !points_.empty()) host_.viewport().clearGrips();
  shownFor_.reset();
  grips_.clear();
  points_.clear();
  hot_ = -1;
  if (cursorSet_) {
    host_.viewport().setToolCursor(toolCursor(CursorKind::Select));
    cursorSet_ = false;
  }
}

bool FurnishingGrips::stale() const {
  if (!shownFor_) return false;
  const std::vector<doc::ObjectId> ids = host_.wholeSelection();
  return ids.size() != 1 || ids.front() != shownFor_->first || !host_.elementSelection().empty();
}

// How far along the grip's axis the cursor's ray passes nearest.
std::optional<double> FurnishingGrips::alongAt(const Grip& grip, const QPoint& pos) const {
  const snap::Ray ray = host_.viewport().rayAt(pos);
  const gp_Vec u(grip.axis), v(ray.direction), w(ray.origin, grip.at);
  const double b = u.Dot(v), d = u.Dot(w), e = v.Dot(w), n = 1.0 - b * b;
  if (n < 1e-4) return std::nullopt;  // looked at along the axis
  return (b * e - d) / n;
}
std::optional<gp_Pnt> FurnishingGrips::levelAt(double z, const QPoint& pos) const {
  const snap::Ray ray = host_.viewport().rayAt(pos);
  if (std::abs(ray.direction.Z()) < 0.02) return std::nullopt;
  const double t = (z - ray.origin.Z()) / ray.direction.Z();
  return ray.origin.Translated(gp_Vec(ray.direction) * t);
}

bool FurnishingGrips::pressGrip(const ToolEvent& e) {
  const auto selected = selectedFurnishingOf(host_);
  if (!selected) return false;
  refresh(e.pos);
  if (hot_ < 0) return false;
  Grab g;
  g.grip = grips_[static_cast<std::size_t>(hot_)];
  const auto s = alongAt(g.grip, e.pos);
  if (!s) return false;
  g.from = *selected;
  g.s0 = *s;
  g.pressed = e.pos;
  g.value = g.grip.value, g.spec = selected->spec, g.place = selected->place;
  if (g.grip.what == What::Left || g.grip.what == What::Right) {
    // Its wall's ends, and the ends of what else is on that wall.
    const doc::Document& document = host_.modeler().document();
    const double w = g.spec.width / 2;
    const bool left = g.grip.what == What::Left;
    if (!selected->room.empty()) {
      const auto fit = doc::fitFurnishing(document, g.spec, selected->at(0, -std::min(100.0, doc::furnishingReach(g.spec) / 2), 0), true);
      if (fit.inRoom && gp_Vec(gp_Pnt(fit.place.TranslationPart()), gp_Pnt(g.place.TranslationPart())).Magnitude() < 5.0)
        g.stops.push_back(left ? w - fit.wallLeft : w + fit.wallRight);
    }
    for (const doc::FurnishingInfo& o : doc::furnishingsIn(document)) {
      if (o.id == selected->id || gp_Vec(o.front()).Dot(gp_Vec(selected->front())) < 0.99) continue;
      const gp_Pnt middle = gp_Pnt(o.place.TranslationPart()).Transformed(selected->place.Inverted());
      if (std::abs(middle.Y()) > 50.0 || std::abs(middle.Z()) > 100.0) continue;
      for (const double end : {middle.X() - o.spec.width / 2, middle.X() + o.spec.width / 2}) g.stops.push_back(left ? w - end : w + end);
    }
  }
  grab_ = std::move(g);
  return true;
}

void FurnishingGrips::armMove(const ToolEvent& e, const doc::ObjectId& id) {
  const auto f = doc::furnishingOf(host_.modeler().document(), id);
  if (!f) return;
  Grab g;
  g.from = *f;
  g.spec = f->spec, g.place = f->place;
  g.pressed = e.pos;
  const double z = f->place.TranslationPart().Z() + (doc::furnishingBottom(f->spec) + doc::furnishingTop(f->spec)) / 2;
  const auto held = levelAt(z, e.pos);
  if (!held) return;
  g.held = *held;
  grab_ = std::move(g);
}

void FurnishingGrips::cancel() {
  if (grab_ && grab_->dragging) {
    host_.viewport().hideSnap();
    host_.viewport().setPreview(TopoDS_Shape());
    host_.setMeasurement(QString(), QString());
  }
  grab_.reset();
}

doc::FurnishingInput FurnishingGrips::inputOf(const Grab& g) const {
  doc::FurnishingInput in;
  switch (g.grip.what) {
    case What::Move:
      in.position = gp_Pnt(g.place.TranslationPart());
      in.front = gp_Dir(0, -1, 0).Transformed(g.place);
      break;
    case What::Left: in.width = g.value, in.keep = 1; break;
    case What::Right: in.width = g.value, in.keep = -1; break;
    case What::Depth: in.depth = g.value; break;
    case What::UpperDepth: in.upperDepth = g.value; break;
    case What::Height: in.height = g.value; break;
    case What::Mount: in.mount = g.value; break;
    case What::Middle: in.middle = g.value; break;
  }
  return in;
}

void FurnishingGrips::follow(Grab& g, const ToolEvent& e) {
  const bool exact = e.modifiers.testFlag(Qt::ShiftModifier);
  g.why.clear(), g.said.clear();
  if (g.grip.what == What::Move) {
    const auto now = levelAt(g.held.Z(), e.pos);
    if (!now) return;
    const gp_Vec by(g.held, *now);
    if (exact) {  // free of the walls
      gp_Trsf shift;
      shift.SetTranslation(gp_Vec(std::round(by.X()), std::round(by.Y()), 0));
      g.place = shift * g.from.place;
      g.said = QObject::tr("壁に付けずに動かします");
      return;
    }
    const gp_Pnt pick = g.from.at(0, -std::min(100.0, doc::furnishingReach(g.from.spec) / 2), 0).Translated(gp_Vec(by.X(), by.Y(), 0));
    const auto fit = doc::fitFurnishing(host_.modeler().document(), g.from.spec, pick, true);
    if (fit.inRoom) {
      g.place = fit.place;
      g.said = QString::fromStdString(fit.said);
    } else {
      gp_Trsf shift;
      shift.SetTranslation(gp_Vec(std::round(by.X()), std::round(by.Y()), 0));
      g.place = shift * g.from.place;
      g.said = QObject::tr("閉じた室の外です");
    }
    return;
  }
  const auto s = alongAt(g.grip, e.pos);
  if (!s) return;
  double value = g.grip.value + (*s - g.s0);
  value = exact ? std::round(value) : std::round(value / kStep) * kStep;
  if (!exact && !g.stops.empty()) {
    const Viewport& vp = host_.viewport();
    const double perMm = QLineF(QPointF(vp.toWidget(g.grip.at)), QPointF(vp.toWidget(g.grip.at.Translated(gp_Vec(g.grip.axis) * 1000.0)))).length() / 1000.0;
    double least = perMm > 1e-9 ? kStopReach / perMm : 0.0;
    for (const double stop : g.stops)
      if (std::abs(stop - (g.grip.value + *s - g.s0)) < least) least = std::abs(stop - (g.grip.value + *s - g.s0)), value = stop, g.said = QObject::tr("壁や隣の造作の端に合わせます");
  }
  g.value = value;
  doc::FurnishingSpec spec = g.from.spec;
  switch (g.grip.what) {
    case What::Left:
    case What::Right: spec.width = value; break;
    case What::Depth: spec.depth = value; break;
    case What::UpperDepth: spec.upperDepth = value; break;
    case What::Height: spec.height = value; break;
    case What::Mount: spec.mount = value; break;
    case What::Middle: spec.middle = value; break;
    case What::Move: break;
  }
  const auto checked = doc::checkedFurnishing(spec);
  if (!checked) {
    g.why = QString::fromStdString(checked.error());
    return;
  }
  g.spec = *checked;
  gp_Trsf shift;
  if (g.grip.what == What::Left || g.grip.what == What::Right)
    shift.SetTranslation(gp_Vec((g.spec.width - g.from.spec.width) / 2 * (g.grip.what == What::Right ? 1 : -1), 0, 0));
  g.place = g.from.place * shift;
}

void FurnishingGrips::preview(const Grab& g) {
  const QString name = QString::fromStdString(g.from.spec.mark + " " + g.from.label);
  host_.viewport().setPreview(shapeOf(g.spec, g.place), true);
  if (g.grip.what == What::Move) {
    const double by = gp_Vec(gp_Pnt(g.from.place.TranslationPart()), gp_Pnt(g.place.TranslationPart())).Magnitude();
    host_.setMeasurement(wordOf(g.grip.what), mm0(by));
    host_.setStatus(QObject::tr("%1 を動かす（%2）：%3。離すと決まります。Shift で壁に付けない。Esc でやめる").arg(name, mm0(by), g.said));
    return;
  }
  host_.setMeasurement(wordOf(g.grip.what), mm0(g.value));
  if (!g.why.isEmpty()) host_.setStatus(QObject::tr("%1 はその大きさにできません：%2").arg(name, g.why));
  else host_.setStatus(QObject::tr("%1 の%2 %3 → %4%5。離すと決まります。Shift で 1 mm ずつ。Esc でやめる")
                           .arg(name, wordOf(g.grip.what), mm0(g.grip.value), mm0(g.value), g.said.isEmpty() ? QString() : QObject::tr("（%1）").arg(g.said)));
}

bool FurnishingGrips::mouseMove(const ToolEvent& e) {
  if (!grab_) {
    refresh(e.pos);
    return hot_ >= 0;
  }
  if (!grab_->dragging) {
    if ((e.pos - grab_->pressed).manhattanLength() < kDragStart) return true;
    grab_->dragging = true;
    host_.viewport().clearGrips();
    shownFor_.reset();
  }
  follow(*grab_, e);
  preview(*grab_);
  return true;
}

bool FurnishingGrips::mouseRelease(const ToolEvent&) {
  if (!grab_) return false;
  const Grab g = *grab_;
  grab_.reset();
  if (!g.dragging) {  // a click: it stays selected
    refresh();
    return true;
  }
  host_.viewport().setPreview(TopoDS_Shape());
  host_.viewport().hideSnap();
  const bool moved = g.grip.what == What::Move
                         ? gp_Vec(gp_Pnt(g.from.place.TranslationPart()), gp_Pnt(g.place.TranslationPart())).Magnitude() > 0.5 ||
                               !gp_Dir(0, -1, 0).Transformed(g.place).IsEqual(g.from.front(), 1e-6)
                         : std::abs(g.value - g.grip.value) > 0.5;
  if (!moved || !g.why.isEmpty()) {
    if (!g.why.isEmpty()) host_.reportError(QObject::tr("造作を変えられません：%1").arg(g.why));
    host_.setMeasurement(QString(), QString());
    refresh();
    return true;
  }
  doc::Modeler& m = host_.modeler();
  recent_.begin(m);
  const Status s = doc::changeFurnishing(m, g.from.id, inputOf(g));
  if (!s) {
    host_.reportError(QObject::tr("造作を変えられません：%1").arg(why(s)));
    host_.setMeasurement(QString(), QString());
    refresh();
    return true;
  }
  recent_.mark(m);
  recent_.by = this;
  last_ = g;
  host_.viewport().syncNow();
  host_.setSelection({g.from.id});
  const auto now = doc::furnishingOf(m.document(), g.from.id);
  const QString name = QString::fromStdString((now ? now->spec.mark : g.from.spec.mark) + " " + g.from.label);
  QString problems;
  if (now)
    for (const std::string& p : now->problems) problems += (problems.isEmpty() ? QObject::tr("。要確認：") : QObject::tr("・")) + QString::fromStdString(p);
  if (g.grip.what == What::Move) {
    const double by = gp_Vec(gp_Pnt(g.from.place.TranslationPart()), gp_Pnt(g.place.TranslationPart())).Magnitude();
    host_.setMeasurement(wordOf(g.grip.what), mm0(by));
    host_.setStatus(QObject::tr("%1 を動かしました。続けて数値を打つと、動かした距離を直します（Ctrl+Z 1 回で戻る）%2").arg(name, problems));
  } else {
    host_.setMeasurement(wordOf(g.grip.what), mm0(g.value));
    host_.setStatus(QObject::tr("%1 の%2を %3 にしました。続けて数値を打つと、その値に直します（Ctrl+Z 1 回で戻る）%4").arg(name, wordOf(g.grip.what), mm0(g.value), problems));
  }
  refresh();
  return true;
}

bool FurnishingGrips::applyMeasurement(const QString& text) {
  doc::Modeler& m = host_.modeler();
  if (!last_ || recent_.by != this || !recent_.fresh(m)) return false;
  // Lane codereview2: another one selected since: the number is not for the one dragged before.
  if (const auto ids = host_.wholeSelection(); ids.size() != 1 || ids.front() != last_->from.id) return false;
  const auto value = units::parseLength(text.trimmed().toStdString());
  if (!value) {
    host_.reportError(QObject::tr("長さを入力します: %1").arg(text));
    return true;
  }
  Grab g = *last_;
  if (g.grip.what == What::Move) {
    const gp_Pnt from(g.from.place.TranslationPart()), to(g.place.TranslationPart());
    if (from.Distance(to) < 0.5 || !gp_Dir(0, -1, 0).Transformed(g.place).IsEqual(g.from.front(), 1e-6)) {  // (the wall opposite is another too)
      host_.reportError(QObject::tr("ほかの壁へ動かした時は、距離では直せません"));
      return true;
    }
    g.place.SetTranslationPart(gp_Vec(from.XYZ()) + gp_Vec(from, to).Normalized() * *value);
  } else {
    g.value = *value;
  }
  const Status s = recent_.replace(m, [&] { return doc::changeFurnishing(m, g.from.id, inputOf(g)); });
  if (!s) {
    host_.reportError(QObject::tr("造作を変えられません：%1").arg(why(s)));
    return true;
  }
  last_ = g;
  host_.viewport().syncNow();
  host_.setSelection({g.from.id});
  host_.setStatus(QObject::tr("%1の%2を %3 にしました（直した値）").arg(QString::fromStdString(g.from.label), wordOf(g.grip.what), mm0(*value)));
  shownFor_.reset();
  refresh();
  return true;
}

}  // namespace sbr::app
