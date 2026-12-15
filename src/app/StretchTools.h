#pragma once
// Lane stretch (G-F, docs/lanes/stretch.md): the 伸縮 tool (Shift+N), AutoCAD's STRETCH.
//  1. Two clicks (or a drag) frame the region on the screen: the points seen inside it are the ones that move.
//  2. A click for the base point, then one for where it goes (snaps and inferences as the Move tool's);
//     or after the base point, type a length (the direction is the cursor's) and Enter.
// What lies wholly inside moves; what the region cuts across grows or shrinks (walls change their length,
// members their end, lines and solids their points). As the cursor moves, the points' paths and what is moved
// whole show, and the status says what would happen or why it cannot. A length typed right after changes the
// last stretch (the same single undo step). With things selected first, only those are stretched.
// Goes through Modeler::planStretch / stretchRegion, the same as the AI's stretch.
#include <optional>
#include <vector>

#include <QRect>

#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "Tools.h"

namespace sbr::app {

class StretchTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void mouseRelease(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  // For checks: the region framed (widget pixels), the base point.
  std::optional<QRect> region() const { return region_; }
  std::optional<gp_Pnt> base() const { return base_; }

 private:
  doc::Modeler::StretchRequest request(const gp_Vec& delta) const;
  void showPlan(const gp_Vec& delta);
  void run(const gp_Vec& delta, bool revise);
  void showStatus();
  std::vector<doc::ObjectId> targets_;
  std::optional<QPoint> corner_, pressed_;
  std::optional<QRect> region_;
  std::optional<gp_Pnt> base_;
  std::optional<gp_Vec> direction_;  // base -> cursor, for a typed length
  std::optional<gp_Vec> lastDelta_;  // the last stretch made (a length typed then changes it)
};

}  // namespace sbr::app
