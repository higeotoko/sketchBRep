#pragma once
// docs/lanes/uiwin1.md: a wall already selected, taken by the select tool itself in a plan and dragged across its line (it was a
// box of selection, and the wall was no longer selected). It holds to the grid lines, the other walls' lines and the 455 mm
// module (Shift: free). What the move tool does (Modeler::transform: the walls joined to it follow), one undo step; a distance
// typed right after revises it.
#include <optional>
#include <vector>

#include <QPoint>
#include <QString>

#include <gp_Pnt.hxx>
#include <gp_Vec.hxx>

#include "FollowGhost.h"
#include "Tools.h"

namespace sbr::app {

class WallDrag {
 public:
  WallDrag(ToolHost& host, RecentEdit& recent) : host_(host), recent_(recent), follow_([this] { again(); }) {}
  // A press on `id`: true when it is the wall selected, in a plan, and can be moved: a drag from here moves it.
  bool arm(const ToolEvent& e, const doc::ObjectId& id);
  bool dragging() const { return grab_ && grab_->dragging; }
  bool mouseMove(const ToolEvent& e);
  bool mouseRelease(const ToolEvent& e);
  void cancel();
  // A distance typed right after a drag. False: not this one's.
  bool applyMeasurement(const QString& text);

 private:
  struct Target {
    double s = 0.0;  // across the wall, from where its line is
    QString name;
  };
  struct Grab {
    doc::ObjectId wall;
    gp_Pnt line;  // on the wall's line, at the plan's cut
    gp_Vec half;  // from the middle of its line to its end
    gp_Vec across;
    gp_Pnt held;
    QPoint pressed;
    std::vector<Target> targets;
    double moduleOrigin = 0.0;
    bool dragging = false;
    double t = 0.0;
    QString snapped;
  };
  std::optional<gp_Pnt> onCut(const QPoint& pos) const;
  double snap(Grab& g, double t, bool off) const;
  void show(const Grab& g);
  void again() {
    if (dragging()) show(*grab_);
  }
  Status move(const Grab& g, double t);
  void settled(const Grab& g);

  ToolHost& host_;
  RecentEdit& recent_;
  FollowGhost follow_;
  std::optional<Grab> grab_, last_;
};

}  // namespace sbr::app
