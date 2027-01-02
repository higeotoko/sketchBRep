#pragma once
// Lane gui3 (docs/90 §3「開口・建具」B-01, docs/lanes/gui3.md): a door / window taken by the select tool itself, in a
// plan and in 3D. A click on it picks the opening (its hole's faces); dragging it slides it along its wall; the
// selected opening shows a grip at each end, and dragging one changes the width with the other end kept. Each drag is
// one undo step and calls what the AI calls (move_opening = Modeler::moveOpening, set_opening_size =
// Modeler::setOpeningSize). A distance / width typed right after revises it (the same step).
// Lane slopewin1 (docs/lanes/slopewin1.md): where the wall is seen from its side, two more grips stand on the top corners:
// dragging one up or down changes the height at that end only (set_opening_top = Modeler::setOpeningTop): a top edge along
// the roof, a triangle (0). It holds to level, to 0 and to the slope of the roof / the sloped ceiling over it.
#include <optional>
#include <string>
#include <vector>

#include <QPoint>
#include <QString>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "OpeningFollowUi.h"
#include "Tools.h"

namespace sbr::app {

struct ElementRef;

// The faces inside the hole of opening `index` of `host` (as shown now): what stands for the opening when picked.
std::vector<ElementRef> openingHoleFaces(ToolHost& host, const doc::ObjectId& hostId, std::size_t index);
// The opening the selection stands for (only faces of one hole of one object, as MainWindow::selectedOpening).
std::optional<std::pair<doc::ObjectId, std::size_t>> selectedOpeningOf(ToolHost& host);
// The opening under the cursor: in a plan its place (planOpeningAt), in 3D a face of its hole or an edge of one.
std::optional<std::pair<doc::ObjectId, std::size_t>> openingUnderCursor(ToolHost& host, const ToolEvent& e);

class OpeningGrips {
 public:
  OpeningGrips(ToolHost& host, RecentEdit& recent) : host_(host), recent_(recent) {}
  // The grips of the selected opening (none when the selection is not one opening); the cursor over one of them.
  void refresh(const std::optional<QPoint>& cursor = std::nullopt);
  void clear();
  bool showing() const { return shownFor_.has_value(); }  // lane codereview2
  // A press on a grip of the selected opening: a change of width begins. True when taken.
  bool pressGrip(const ToolEvent& e);
  // A press on this opening (already selected by the caller): a drag from here slides it along its wall.
  void armMove(const ToolEvent& e, const doc::ObjectId& hostId, std::size_t index);
  bool armed() const { return grab_.has_value(); }
  // While armed: true (the event is the drag's).
  bool mouseMove(const ToolEvent& e);
  bool mouseRelease(const ToolEvent& e);
  void cancel();
  // A value typed right after a drag: the distance moved (from where it was), or the width (the other end kept).
  bool applyMeasurement(const QString& text);

 private:
  struct Grab {
    doc::ObjectId host;
    std::string id;
    std::size_t index = 0;
    int end = 0;  // 0: the whole opening; -1 / +1: the end at -along / +along
    // Lane slopewin1: the end's top corner is held: `t` is how far up it has gone. The heights at both ends as they were.
    bool corner = false;
    double left = 0.0, right = 0.0;
    gp_Pnt center;
    gp_Dir normal, along;
    double width = 0.0, height = 0.0, depth = 0.0, bottom = 0.0;
    gp_Pnt anchor;  // where the drag is held: a point of the plane it runs in
    gp_Dir planeNormal;
    double s0 = 0.0;
    QPoint pressed;
    bool dragging = false;
    double t = 0.0;  // how far along `along` the cursor has gone (mm)
    // Lane guifix4: what the ends snap to, along `along` from `center` (mm): grid lines crossing the wall, the faces
    // of the columns in it, the ends of its other openings, and the 455 mm module from `moduleOrigin` (the grid line
    // nearest the opening, or the wall's left end). `snapped`: what it holds to now ("" none).
    struct Target {
      double s = 0.0;  // (a corner: the height at its end)
      QString name;
    };
    std::vector<Target> targets;
    double moduleOrigin = 0.0;
    QString snapped;
  };
  // The targets of `g` (lane guifix4).
  void collectTargets(Grab& g) const;
  // `t` held to the nearest target within reach on screen (the module when no other is in reach); `off` (Shift):
  // as it is. Shows the point snapped to (a marker, a dashed line up the wall and its name) or hides it.
  double snapT(Grab& g, double t, bool off) const;
  std::optional<Grab> grabAt(const doc::ObjectId& hostId, std::size_t index, int end, const ToolEvent& e, bool corner = false) const;
  // Lane slopewin1: the wall is seen from its side (its openings' top corners can be taken).
  bool cornersSeen(const doc::Modeler::OpeningInfo& o) const;
  double snapHeight(Grab& g, double height, bool off) const;
  static std::pair<double, double> heightsOf(const Grab& g, double t);
  std::optional<double> alongAt(const Grab& g, const QPoint& pos) const;
  void preview(const Grab& g);
  Status commit(const Grab& g, double t);
  void reselect(const doc::ObjectId& hostId, const std::string& id);
  std::vector<gp_Pnt> gripPoints(const doc::Modeler::OpeningInfo& o) const;

  ToolHost& host_;
  RecentEdit& recent_;
  std::optional<Grab> grab_;
  // The last drag (what a typed value revises).
  std::optional<Grab> last_;
  // The grips shown: for which opening and model revision.
  std::optional<std::tuple<doc::ObjectId, std::size_t, long long>> shownFor_;
  std::vector<gp_Pnt> grips_;
  int hot_ = -1;
  bool cornersShown_ = false;  // lane slopewin1
  bool cursorSet_ = false;
  OpeningGhost follow_;  // lane guide2
};

}  // namespace sbr::app

namespace sbr::app {
// Lane gui3 (hands-on report 4-1): in a plan, the room (its marker) whose region the cursor is in: the rooms of the
// storey the plan cuts (markers up to 2,500 below the cut), inside the wall faces (or the wall lines when those are
// not known).
std::optional<doc::ObjectId> planRoomAt(ToolHost& host, const QPoint& pos);
}  // namespace sbr::app
