// C9-1 段4 (docs/lanes/ux4.md): the work axis set by two clicks (WorkAxisTool.h).
#include "WorkAxisTool.h"

#include <cmath>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <gp_Pln.hxx>

#include "Cursors.h"
#include "Viewport.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WorkGrid.h"

namespace sbr::app {

namespace {
constexpr double kPi = 3.14159265358979323846;
QString degreesText(double d) { return QString::number(d, 'f', 2) + QStringLiteral("°"); }
}  // namespace

QString WorkAxisTool::name() const { return QObject::tr("作業軸"); }
QCursor WorkAxisTool::cursor() const { return toolCursor(CursorKind::Protractor); }

void WorkAxisTool::activate() {
  resetTracking();
  origin_.reset();
  host_.viewport().setPickMode(PickMode::None);
  host_.setMeasurement(QObject::tr("角度"), QString());
  host_.setStatus(QObject::tr("作業軸　クリック：新しい原点（敷地の角など）\n図面と真北の向きは変わりません"));
}

void WorkAxisTool::cancel() {
  origin_.reset();
  resetLock();
  host_.viewport().clearPreview();
  host_.viewport().hideSnap();
}

bool WorkAxisTool::stepBack() {
  if (!origin_) return false;
  cancel();
  activate();
  return true;
}

void WorkAxisTool::mousePress(const ToolEvent& e) {
  const auto snap = snapAt(e, origin_, host_.viewport().constructionPlane());
  if (!snap.valid()) return;
  const gp_Pnt point(snap.point.X(), snap.point.Y(), 0.0);
  if (!origin_) {
    origin_ = point;
    host_.setStatus(QObject::tr("作業軸　クリック：赤軸を向ける点　数値：角度と Enter\n敷地の辺の先などを選びます"));
    return;
  }
  if (origin_->Distance(point) <= tolerance::kMinDimension) {
    host_.setStatus(QObject::tr("原点と違う点をクリック"));
    return;
  }
  setAxis(std::atan2(point.Y() - origin_->Y(), point.X() - origin_->X()) * 180.0 / kPi);
}

void WorkAxisTool::mouseMove(const ToolEvent& e) {
  const auto snap = snapAt(e, origin_, host_.viewport().constructionPlane());
  if (!origin_ || !snap.valid()) return;
  const gp_Pnt point(snap.point.X(), snap.point.Y(), 0.0);
  if (origin_->Distance(point) <= tolerance::kMinDimension) {
    host_.viewport().clearPreview();
    return;
  }
  host_.viewport().setPreview(BRepBuilderAPI_MakeEdge(*origin_, point).Edge());
  host_.setMeasurement(QObject::tr("角度"),
                       degreesText(std::atan2(point.Y() - origin_->Y(), point.X() - origin_->X()) * 180.0 / kPi));
}

void WorkAxisTool::applyMeasurement(const QString& text) {
  bool ok = false;
  QString t = text.trimmed();
  t.remove(QStringLiteral("°"));
  const double degrees = t.toDouble(&ok);
  if (!ok || !std::isfinite(degrees)) {
    host_.reportError(QObject::tr("角度（度）として読めません: %1").arg(text));
    return;
  }
  setAxis(degrees);
}

void WorkAxisTool::setAxis(double degrees) {
  doc::WorkGrid g = doc::workGridOf(host_.modeler().document());
  g.axisAngle = degrees;
  if (origin_) {
    g.originX = origin_->X();
    g.originY = origin_->Y();
  }
  if (const Status s = doc::setWorkGrid(host_.modeler(), g); !s) {
    host_.reportError(QString::fromStdString(s.message()));
    return;
  }
  cancel();
  const doc::WorkGrid now = doc::workGridOf(host_.modeler().document());
  host_.setMeasurement(QObject::tr("角度"), degreesText(now.axisAngle));
  host_.setStatus(QObject::tr("作業軸を %1 に合わせました（赤・緑の向きとグリッドが従います。図面・真北はそのまま）。"
                              "Esc で終了、もう一度クリックでやり直し")
                      .arg(degreesText(now.axisAngle)));
}

}  // namespace sbr::app
