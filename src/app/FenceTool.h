#pragma once
// Lane smallfix6 (docs/lanes/fence.md §7 の 1): the fence (塀) drawn straight on the site. Click its points (the line
// tool's snaps: ends, grid, guides), Enter or a double click to finish (a click on the first point closes it round);
// then the 塀 window opens with that line as a new fence (補強CB造・新設) chosen, to pick its structure and heights.
// No line is left in the model: the fence is the document's site fences (Modeler::setSiteFences), one undo step on OK.
#include <functional>
#include <utility>
#include <vector>

#include "Tools.h"

namespace sbr::app {

class FenceTool : public PlanPolylineTool {
 public:
  using Drawn = std::function<void(const std::vector<std::pair<double, double>>& points)>;
  using PlanPolylineTool::PlanPolylineTool;
  QString name() const override;
  QCursor cursor() const override;
  QString settingsText() const override;
  // Called (after the click that finished, from the event loop) with the line in plan (world x, y).
  void setOnDrawn(Drawn drawn) { drawn_ = std::move(drawn); }
  // Lane handfix: snaps only to what is low on the site (not the building's roof or upper floors).
  void activate() override;
  void deactivate() override;

 protected:
  QString startText() const override;
  QString finishedText(std::size_t created) const override;
  Result<std::size_t> commit(const std::vector<gp_Pnt>& points, bool closed) override;
  TopoDS_Shape previewShape(const std::vector<gp_Pnt>& points) const override;

 private:
  Drawn drawn_;
};

}  // namespace sbr::app
