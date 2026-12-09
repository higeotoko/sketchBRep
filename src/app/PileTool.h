#pragma once
// Lane pile3 (docs/lanes/pile3.md): the piles (基礎ぐい) of one foundation plan put, moved and taken away on the
// view: a click puts a pile, a drag on a pile moves it, Delete takes the chosen one away. A point is held to the
// plan's candidate places (foundation_piles candidates: 立上りの角・交点・端・中点, 通り芯の交点, 束石の中心: shown as
// light rings) when the cursor is near one, else to the view's own snaps (ends, grid, guides). Every change is one
// Modeler::setFoundationPiles (the AI's set_foundation_piles): one undo step, refused (nothing changes) where no
// concrete of the plan is over the point.
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "Tools.h"

namespace sbr::app {

class PileTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  // The plan the piles belong to (a foundation plan's root id).
  void setPlan(const std::string& plan);
  const std::string& plan() const { return plan_; }
  void setShowCandidates(bool show);
  bool showCandidates() const { return showCandidates_; }
  // Lane ifix (pile3 の聞く事 2): the grid's crossings offered too (off at first: the stems' crossings only).
  void setShowGridCandidates(bool show);
  bool showGridCandidates() const { return showGridCandidates_; }
  // Told after every change the tool made (the panel reads the plan again), and when a pile is chosen (-1: none).
  void setOnChanged(std::function<void()> changed) { changed_ = std::move(changed); }
  void setOnChosen(std::function<void(int)> chosen) { chosen_ = std::move(chosen); }
  // Told when the tool is switched on or off (the panel's button follows).
  void setOnActive(std::function<void(bool)> active) { active_ = std::move(active); }
  // The pile chosen (index into the plan's list, -1 none), as the panel's row.
  void choose(int index);
  int chosen() const { return current_; }
  // Read the plan's piles and candidates again (after an undo or a change from elsewhere) and redraw the marks.
  void reload();
  // Delete: the chosen pile taken away (true when there was one).
  bool removeChosen();

  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void deactivate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void mouseRelease(const ToolEvent& e) override;
  bool keyPress(QKeyEvent* event) override;
  // "X, Y" typed (mm, world): a pile put there.
  void applyMeasurement(const QString& text) override;

  // For checks: the places as the tool reads them now.
  const std::vector<gp_Pnt>& pilePoints() const { return piles_; }
  const std::vector<gp_Pnt>& candidatePoints() const { return candidates_; }

 private:
  struct Spot {
    gp_Pnt point;
    QString why;  // what it snapped to (候補の種類, the view's snap)
  };
  int pileAt(const QPoint& pos) const;
  std::optional<Spot> spotAt(const ToolEvent& e);
  void draw(std::optional<gp_Pnt> ghost = std::nullopt);
  bool apply(const nlohmann::json& args, const QString& done);
  double ringRadius() const;

  std::string plan_;
  bool showCandidates_ = true;
  bool showGridCandidates_ = false;  // lane ifix
  std::function<void()> changed_;
  std::function<void(int)> chosen_;
  std::function<void(bool)> active_;
  std::vector<gp_Pnt> piles_, candidates_;
  std::vector<QString> pileNames_, candidateWhy_;
  double top_ = 0, pipeD_ = 0;
  int current_ = -1;
  std::optional<int> dragging_;
  std::optional<QPoint> pressedAt_;
  std::optional<Spot> pressedSpot_;
  bool moved_ = false;
};

}  // namespace sbr::app
