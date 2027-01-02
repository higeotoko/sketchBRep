#pragma once
// Lane mirror (G-E, docs/lanes/mirror.md): two drawing tools.
//  - MirrorTool (鏡像, Shift+M): with things selected, click two points: they are mirrored across the upright
//    plane through that line (a line in plan, as a mirrored plan wants); the mirrored image shows as the cursor
//    moves. Alt+click on a flat face mirrors across that face at once. Ctrl (pressed and let go) switches between
//    moving them (mirror) and keeping them (mirror copy). Doors and windows of mirrored walls are turned over
//    (hinge, slide left <-> right) unless 「鏡像で建具の左右も反転」 is unticked in the Tools menu.
//  - ArrayTool (配列, Shift+A): with things selected, click a base point and a second point: one copy there.
//    Then type "5" (or "x5"): five copies at that step; "/5": the distance divided in five (分布). A third click
//    gives the second direction (2 次元配列): one more row there; type "3" or "/3" for the rows. Each change
//    replaces the last as the same single undo step.
// Both go through the Modeler (mirror, arrayGrid / distribute), the same as the AI's mirror, distribute and
// array_grid.
#include <optional>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "Tools.h"

namespace sbr::app {

class MirrorTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool keyPress(QKeyEvent* event) override;
  // Doors and windows turned over with their walls (the Tools menu's tick; on by default).
  static bool flipHands();
  static void setFlipHands(bool on);
  bool copying() const { return copy_; }
  bool underway() const override { return first_.has_value(); }

 private:
  void run(const gp_Pnt& point, const gp_Dir& normal);
  void showStatus();
  std::vector<doc::ObjectId> targets_;
  std::optional<gp_Pnt> first_;
  bool copy_ = false;
};

class ArrayTool : public DrawingTool {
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
  // Makes (or makes again, as the same undo step) the array as it stands.
  void make(bool revise);
  std::vector<doc::ObjectId> targets_;
  std::optional<gp_Pnt> base_;
  std::optional<gp_Vec> x_, y_;  // base -> second click, base -> third click
  int nx_ = 1, ny_ = 1;          // copies along each (not counting the original)
  bool divideX_ = false, divideY_ = false;
};

}  // namespace sbr::app
