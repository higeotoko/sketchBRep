#pragma once
// Lane exterior3 (docs/lanes/exterior3.md): the works outside put straight on the site, without lines drawn before: 門扉・門柱・犬走り by the
// points of their line, 駐車・アプローチ・舗装・植栽帯・カーポート・物置 by a dragged rectangle (or their corners clicked), 樹木・表札・ポスト・散水栓 by a
// click, a height of the ground by a click and its number. A number typed right after is its height, thickness or size. What is there is
// shown on the view while the tool is on. The same inputs as set_exterior_works and place_device; one undo step each.
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "Tools.h"
#include "sbr/doc/Lighting.h"

namespace sbr::app {

class ExteriorTool : public PlanPolylineTool {
 public:
  using PlanPolylineTool::PlanPolylineTool;
  // A kind of ExteriorWorks.h or of siteDeviceKinds() (ExteriorDevices.h), or "height".
  void setItem(const std::string& item) { item_ = item; }
  const std::string& item() const { return item_; }

  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void deactivate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void mouseRelease(const ToolEvent& e) override;
  bool drawsByDragging() const override { return false; }  // a drag is a rectangle here
  bool canFinishHere() const override;
  void applyMeasurement(const QString& text) override;
  QString settingsText() const override;

 protected:
  QString startText() const override;
  QString finishedText(std::size_t created) const override;
  Result<std::size_t> commit(const std::vector<gp_Pnt>& points, bool closed) override;
  TopoDS_Shape previewShape(const std::vector<gp_Pnt>& points) const override;

 private:
  bool byClick() const;  // one point is all
  double groundZ() const;
  std::optional<gp_Pnt> groundPoint(const ToolEvent& e) const;
  std::vector<gp_Pnt> rectangle(const gp_Pnt& from, const gp_Pnt& to) const;
  // Puts `row_` in the works (`heights`: of the heights): `again`: in place of the one put last.
  bool put(bool again);
  void placeDevice(std::optional<double> height, bool again);
  void showMarks();

  std::string item_ = "parking";
  std::optional<nlohmann::json> row_;     // the one put last, or waiting for its number (犬走り, a height)
  bool waiting_ = false;
  bool rectangle_ = false;                // row_ is a dragged one
  std::optional<gp_Pnt> deviceAt_;
  std::optional<QPoint> pressedAt_;
  std::optional<std::pair<gp_Pnt, gp_Pnt>> dragged_;
  QString said_;
};

}  // namespace sbr::app
