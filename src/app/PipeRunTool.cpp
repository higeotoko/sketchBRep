#include "PipeRunTool.h"

#include "Cursors.h"
#include "Viewport.h"

#include <algorithm>
#include <cmath>

#include <BRepBuilderAPI_MakePolygon.hxx>
#include <QObject>

#include "sbr/doc/Mep.h"

namespace sbr::app {

namespace {
QString systemLabel(const std::string& system) { return QString::fromStdString(doc::runSystemLabel(system)); }
}  // namespace

double PipeRunTool::runHeight(const std::string& system, double floor, bool lowest) {
  if (system == "power" || doc::isAirRun(system)) return floor + 2400.0;
  return floor - (lowest ? 300.0 : 150.0);
}

QString PipeRunTool::name() const { return QObject::tr("配管を引く"); }
QCursor PipeRunTool::cursor() const { return toolCursor(CursorKind::Pencil); }

QString PipeRunTool::settingsText() const {
  return QObject::tr("系統：%1（設備 ▸ 配管を引く で変える）").arg(systemLabel(system_));
}

QString PipeRunTool::startText() const {
  return QObject::tr("%1：始まりをクリック（器具・メーター・ますの近くで、つながります）。Enter かダブルクリックで終わり")
      .arg(systemLabel(system_));
}

QString PipeRunTool::finishedText(std::size_t) const {
  if (doc::isAirRun(system_))  // lane refcompare5
    return QObject::tr("%1 を引きました（実施図の換気・空調図に出ます。選んでプロパティで太さ。Ctrl+Z で戻せます）").arg(systemLabel(system_));
  return QObject::tr("%1 を引きました（給排水衛生・電気設備図に出ます。選んでプロパティで管径・勾配。Ctrl+Z で戻せます）")
      .arg(systemLabel(system_));
}

Result<std::size_t> PipeRunTool::commit(const std::vector<gp_Pnt>& points, bool closed) {
  // The storey drawn on: the work plane's floor; the lowest floor of the model decides the depth under it.
  const double floor = host_.viewport().workOffset();
  double lowest = floor;
  for (const auto& level : host_.modeler().levels()) lowest = std::min(lowest, level.elevation);
  const double z = runHeight(system_, floor, std::abs(floor - lowest) < 1.0);
  doc::PipeRunInput run;
  run.system = system_;
  for (const gp_Pnt& p : points) run.points.push_back(gp_Pnt(std::round(p.X()), std::round(p.Y()), z));
  if (closed && run.points.size() >= 3) run.points.push_back(run.points.front());
  const auto made = doc::addPipeRun(host_.modeler(), run);
  if (!made) return Result<std::size_t>::failure(made.error());
  host_.setSelection({made.value()});
  return std::size_t{1};
}

TopoDS_Shape PipeRunTool::previewShape(const std::vector<gp_Pnt>& points) const {
  BRepBuilderAPI_MakePolygon polygon;
  for (const gp_Pnt& p : points) polygon.Add(p);
  return polygon.IsDone() ? TopoDS_Shape(polygon.Wire()) : TopoDS_Shape();
}

}  // namespace sbr::app
