#pragma once
// Lane mep1 段 2 (docs/lanes/mep1.md §10): a run of a pipe or a cable drawn on the plan. Choose the system from 設備 ▸
// 配管を引く (給水・給湯・排水・通気・ガス・電気配線…), click its points (the line tool's snaps: the fixtures', the points'
// and the grid's), Enter or a double click to finish: one run, one undo step, at the height the system runs at on the
// storey being drawn on (pipes FL−300 under the lowest floor, FL−150 under the others; cables FL+2,400). Its ends join
// the fixture, point or basin within 400 mm (as set_pipe_run does).
#include <string>
#include <vector>

#include "Tools.h"

namespace sbr::app {

class PipeRunTool : public PlanPolylineTool {
 public:
  using PlanPolylineTool::PlanPolylineTool;
  void setSystem(const std::string& system) { system_ = system; }
  const std::string& system() const { return system_; }
  QString name() const override;
  QCursor cursor() const override;
  QString settingsText() const override;
  // The height a run of `system` is drawn at on the floor at `floor` (lowest: the model's lowest floor level).
  static double runHeight(const std::string& system, double floor, bool lowest);

 protected:
  QString startText() const override;
  QString finishedText(std::size_t created) const override;
  Result<std::size_t> commit(const std::vector<gp_Pnt>& points, bool closed) override;
  TopoDS_Shape previewShape(const std::vector<gp_Pnt>& points) const override;

 private:
  std::string system_ = "drain";
};

}  // namespace sbr::app
