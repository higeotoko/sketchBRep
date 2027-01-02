#pragma once
// C9-1 段4 (docs/lanes/ux4.md): the work axis (WorkGrid.h) set by two clicks, as SketchUp's Axes tool on the ground:
// the new origin, then a point the red axis should run toward (an edge of a slanted site). A typed angle after the
// origin works too. Only where points snap and which way red / green run change; the model, true north and the
// drawings do not turn. One undo step, kept with the project.
#include <optional>

#include <gp_Pnt.hxx>

#include "Tools.h"

namespace sbr::app {

class WorkAxisTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;

 private:
  void setAxis(double degrees);
  std::optional<gp_Pnt> origin_;
};

}  // namespace sbr::app
