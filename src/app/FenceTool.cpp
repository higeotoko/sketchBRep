#include "FenceTool.h"

#include "Cursors.h"
#include "Viewport.h"

#include <cmath>

#include <BRepBuilderAPI_MakePolygon.hxx>
#include <QObject>
#include <QTimer>

namespace sbr::app {

void FenceTool::activate() {
  PlanPolylineTool::activate();
  double ground = 0.0;  // the level named GL, else the model's zero
  for (const auto& level : host_.modeler().levels())
    if (level.name == "GL") ground = level.elevation;
  host_.viewport().setSnapCeiling(ground + 2500.0);  // a fence or a gate is lower; a roof or an upper floor is higher
}

void FenceTool::deactivate() {
  PlanPolylineTool::deactivate();
  host_.viewport().setSnapCeiling(std::nullopt);
}

QString FenceTool::name() const { return QObject::tr("塀"); }
QCursor FenceTool::cursor() const { return toolCursor(CursorKind::Pencil); }
QString FenceTool::settingsText() const { return QObject::tr("終えると塀の画面で構造・高さを選びます"); }

QString FenceTool::startText() const {
  return QObject::tr("塀の線の点を敷地でクリック。Enter かダブルクリックで終わり（最初の点をクリックで一周）");
}

QString FenceTool::finishedText(std::size_t) const {
  return QObject::tr("塀の線を描きました。塀の画面で構造・高さを選び、「塀を決める」で入ります（Ctrl+Z で戻せます）");
}

Result<std::size_t> FenceTool::commit(const std::vector<gp_Pnt>& points, bool closed) {
  std::vector<std::pair<double, double>> line;
  for (const gp_Pnt& p : points) {
    if (!line.empty() && std::hypot(line.back().first - p.X(), line.back().second - p.Y()) < 1.0) continue;
    line.emplace_back(std::round(p.X()), std::round(p.Y()));
  }
  if (closed && line.size() >= 3) line.push_back(line.front());
  if (line.size() < 2) return Result<std::size_t>::failure(QObject::tr("塀は 2 点以上で描きます").toStdString());
  // The window opens after this click has been handled (the tool resets its points first).
  if (drawn_) QTimer::singleShot(0, [drawn = drawn_, line] { drawn(line); });
  return std::size_t{1};
}

TopoDS_Shape FenceTool::previewShape(const std::vector<gp_Pnt>& points) const {
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& p : points) polygon.Add(p);
  return polygon.IsDone() ? TopoDS_Shape(polygon.Wire()) : TopoDS_Shape();
}

}  // namespace sbr::app
