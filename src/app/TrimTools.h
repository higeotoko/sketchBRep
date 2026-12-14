#pragma once
// Lane trimedit (G-D, docs/lanes/trimedit.md): two drawing tools.
//  - EdgePointTool (辺に点): a click on a straight edge of a solid / face puts a point (a corner) there, held by the
//    snaps (the middle, a point on the edge); "/3" typed divides the edge under the cursor (or the one just clicked)
//    in 3; a length typed puts the point that far from the edge's nearer end. Then the Move tool's Alt+click on the
//    point reshapes (the owner's "点を打って move で形を変える").
//  - TrimTool (トリム・延長): AutoCAD's trim, Shift for extend. A click on a line, wall or member takes away the part
//    clicked up to the nearest boundary (trim), or with Shift lengthens the nearer end to the next boundary. What
//    would happen shows as the cursor moves (the part to go in red, the length to add as a ghost); a refusal shows
//    its reason before the click. Boundaries: what was selected when the tool started, else everything visible.
// Both go through the Modeler (insertEdgePoints, planTrim / trim): one undo step, the same as the AI's
// add_edge_points / trim / extend.
#include <optional>
#include <vector>

#include <TopoDS_Edge.hxx>

#include "Tools.h"

namespace sbr::app {

class EdgePointTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;

 private:
  struct EdgeAt {
    doc::ObjectId object;
    gp_Pnt a, b;    // the edge's corners (world)
    gp_Pnt point;   // the point on it under the cursor (snapped)
    bool corner = false;
  };
  std::optional<EdgeAt> edgeAt(const ToolEvent& e);
  // Puts points on `edge` at parameters `ts`; as a revision of the last click when `revise`.
  void place(const EdgeAt& edge, const std::vector<double>& ts, bool revise);
  std::optional<EdgeAt> hovered_;
  std::optional<EdgeAt> lastEdge_;  // the edge last clicked (before the points were put)
};

class TrimTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool keyPress(QKeyEvent* event) override;
  bool keyRelease(QKeyEvent* event) override;
  // For checks: the boundaries in use (empty: everything visible).
  const std::vector<doc::ObjectId>& boundaries() const { return boundaries_; }

 private:
  std::optional<doc::Modeler::TrimRequest> requestAt(const ToolEvent& e, bool extend);
  void showPlan(const ToolEvent& e);
  std::vector<doc::ObjectId> boundaries_;
  bool shift_ = false;
};

}  // namespace sbr::app
