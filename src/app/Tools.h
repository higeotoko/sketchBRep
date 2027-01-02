#pragma once
// Interactive modelling tools (SketchUp-style direct manipulation).

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include <QCursor>
#include <QElapsedTimer>
#include <QPoint>
#include <QString>

#include <gp_Ax1.hxx>
#include <gp_Pln.hxx>

#include "OpeningFollowUi.h"
#include "FollowGhost.h"  // lane perf6
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OpeningFrame.h"  // docs/lanes/smallfix6.md
#include "sbr/geom/Profile.h"
#include "sbr/snap/Inference.h"

class QKeyEvent;

namespace sbr::app {

// Lane uifix3: `tail` (the snap, a lock) at the end of a hint's first line, the one that is shown (ToolHost::setStatus).
inline QString hintWith(const QString& hint, const QString& tail) {
  const auto at = hint.indexOf(QLatin1Char('\n'));
  return at < 0 ? hint + tail : hint.left(at) + tail + hint.mid(at);
}
struct FacePick;
class OpeningGrips;  // lane gui3 (OpeningGrips.h)
class FurnishingGrips;
class WallDrag;  // lane furniture1 (FurnishingTool.h)

class Viewport;
struct ElementRef;

struct ToolEvent {
  QPoint pos;  // widget logical pixels
  Qt::KeyboardModifiers modifiers;
};

// Services the main window provides to tools.
class ToolHost {
 public:
  virtual ~ToolHost() = default;
  virtual doc::Modeler& modeler() = 0;
  virtual Viewport& viewport() = 0;
  // Lane uifix3: 「キー：動き」 in the first line, short enough for a narrow window; what follows a line break is behind 「もっと」.
  virtual void setStatus(const QString& text) = 0;
  virtual void setMeasurement(const QString& label, const QString& value) = 0;
  virtual void reportError(const QString& text) = 0;
  // Whole-object selection (groups, components, results of commands).
  virtual void setSelection(const std::vector<doc::ObjectId>& ids) = 0;
  // Face/edge selection; the owning objects become the object selection
  // (for the panel and for Move/Rotate) without highlighting them whole.
  virtual void setElementSelection(const std::vector<ElementRef>& elements) = 0;
  // Faces / edges of raw geometry together with objects taken whole
  // (groups, components, locked ones) - e.g. from a selection box.
  virtual void setMixedSelection(const std::vector<ElementRef>& elements, const std::vector<doc::ObjectId>& whole) = 0;
  // Selected objects taken whole (none of their faces / edges picked).
  virtual std::vector<doc::ObjectId> wholeSelection() const = 0;
  virtual std::vector<ElementRef> elementSelection() const = 0;
  virtual std::vector<doc::ObjectId> selection() const = 0;
  // What is selected, resolved now, the one meaning shared by Delete,
  // copy / cut and Move / Rotate copies: per object, the faces and edges
  // picked on it, or the object as a whole (picked whole, or every face and
  // edge of it picked).
  virtual std::vector<doc::DeleteTarget> selectionTargets() const = 0;
  // Group edit mode (double-click a group): picks resolve inside it and new
  // geometry is created in it.
  virtual doc::ObjectId editingGroup() const = 0;
  virtual void enterGroup(const doc::ObjectId& groupId) = 0;
  virtual void exitGroup() = 0;
  // Puts 'text' into the measurement box with keyboard focus (IME capable)
  // so the user can type a replacement and press Enter.
  virtual void beginTextEntry(const QString& label, const QString& text) {
    setMeasurement(label, text);
  }
  // docs/lanes/uiwin1.md: the select tool's click in the view is over (something is selected, or nothing is any more).
  virtual void clickedInView() {}
  // Lane blankwalk1: the plan of a level, as chosen from the bar.
  virtual void showFloorPlan(double /*elevation*/, const QString& /*name*/) {}
  // The paint tool picked up a material (Alt+click): the panel follows.
  virtual void materialPicked(const std::string&) {}
  // Brings the material library into view (paint tool without a material).
  virtual void showMaterials() {}
  // A yes / no question before a large change (e.g. resizing the model).
  virtual bool confirm(const QString& title, const QString& question) {
    (void)title;
    (void)question;
    return true;
  }
};

// The edit a tool has just committed, which a value typed right after may
// revise ("type to change it", spec 07 / review §7). Common contract:
// - it is "recent" only while nothing else has touched the model since (no
//   other edit, undo or redo, by the user or an AI) and the tool stayed
//   active; camera moves, selection and AI reads keep it;
// - a revision stays in the same undo step as the edit, however often it
//   is retyped: one Ctrl+Z takes the edit and all its revisions back.
class RecentEdit {
 public:
  // Before the tool commits an edit (optional): if the edit then records
  // nothing (e.g. a copy landing on what is there), mark() remembers that
  // there is no step of its own to take back.
  void begin(doc::Modeler& m) { begun_ = m.history().revision(); }
  // Right after the tool committed an edit.
  void mark(doc::Modeler& m);
  void clear() { token_.reset(); }
  bool fresh(doc::Modeler& m) const;
  // Changes the recent edit in place (e.g. a parameter): what `edit` does
  // is merged into the edit's undo step. Still recent afterwards.
  Status revise(doc::Modeler& m, const std::function<Status()>& edit);
  // Takes the recent edit back and does `edit` instead (e.g. placing it
  // again with other values), as the same single undo step; when `edit`
  // fails the original comes back.
  Status replace(doc::Modeler& m, const std::function<Status()>& edit);
  // Lane codereview2: which of the grips sharing this made the edit (the doors' or the furnishings'): a number typed is for its own.
  const void* by = nullptr;

 private:
  struct Token {
    long long revision;
    std::uint64_t sequence;
    bool empty = false;  // the edit recorded no undo step
  };
  std::optional<Token> token_;
  std::optional<long long> begun_;
};

class Tool {
 public:
  explicit Tool(ToolHost& host) : host_(host) {}
  virtual ~Tool() = default;

  virtual QString name() const = 0;
  virtual QCursor cursor() const = 0;
  virtual void activate() = 0;
  virtual void deactivate() { cancel(); }
  virtual void cancel() {}
  // Esc: go back one stage of a multi-step input (spec 07 §2.2). Returns
  // false when there is no earlier stage, and Esc then cancels it all.
  virtual bool stepBack() { return false; }
  // Lane modeltools1 (docs/lanes/modeltools1.md): something is being drawn or dragged: a first point is in and the rest is
  // awaited. The value then follows the cursor, a right click asks what to do with it, and Ctrl+Z takes back from it
  // (takeBackPoint, else all of it) instead of undoing the step made before.
  virtual bool underway() const { return false; }
  // A button held from the press that began it and let go elsewhere is the next click (SketchUp: click-click or a drag).
  virtual bool drawsByDragging() const { return underway(); }
  // Ctrl+Z while underway: the last point back. As Esc for most; the line's Esc ends the chain and keeps it.
  virtual bool takeBackPoint() { return stepBack(); }
  // A chain that may end here with what is drawn (as Enter: an empty value).
  virtual bool canFinishHere() const { return false; }
  virtual void mousePress(const ToolEvent&) {}
  virtual void mouseMove(const ToolEvent&) {}
  virtual void mouseRelease(const ToolEvent&) {}
  // Returns true if the double click was consumed.
  virtual bool mouseDoubleClick(const ToolEvent&) { return false; }
  virtual bool keyPress(QKeyEvent*) { return false; }
  // Lane guifix4: the measurement box takes words (a room's name): the view passes the input method's text to it.
  virtual bool takesText() const { return false; }
  // Lane persona1b (F-02): the tool asked for words right now (a room just placed: 「室名を入力して Enter」): every key
  // that types a character goes to the measurement box, the letters too (LDK, WIC, UB): no tool shortcut until Enter / Esc.
  virtual bool waitsForWords() const { return false; }
  virtual bool keyRelease(QKeyEvent*) { return false; }
  // Value typed into the measurement box (VCB) and confirmed with Enter.
  virtual void applyMeasurement(const QString&) {}
  // What a value typed right after may still change (see RecentEdit).
  RecentEdit& recentEdit() { return recent_; }
  // The constraints in force right now, for the status bar (review §7:
  // show the current lock / working plane / target): e.g. "方向: X 軸に
  // 固定 ｜ 作業面: 地面". Empty when nothing is fixed.
  virtual QString constraintText() const { return {}; }

 protected:
  ToolHost& host_;
  RecentEdit recent_;
};

QString snapLabel(snap::SnapKind kind);
// What a move or a change of length did to the walls and slabs joined to it (docs/96, docs/102),
// for the status bar; empty when nothing was joined.
QString joinFollowText(const doc::JoinFollow& joins);

// The object a pick on `leaf` addresses while `context` is edited (empty:
// top level): the child of `context` holding it (the root at top level);
// empty when the leaf lies outside the edited group.
doc::ObjectId addressedIn(const doc::Document& document, const doc::ObjectId& leaf, const doc::ObjectId& context);
// In a plan: the opening (its wall, its number) whose place in the plan is under `pos` (docs/114, lane handfix).
// Lane trialwalk2: the use a room's name says by itself; empty when it does not (LayoutStoreyUi.cpp).
QString useOfRoomName(const QString& name);
std::optional<std::pair<doc::ObjectId, std::size_t>> planOpeningAt(ToolHost& host, const QPoint& pos);

// Click: face or edge. Double-click: plus its neighbours (face -> bounding
// edges, edge -> adjacent faces). Triple-click: the whole object. Geometry
// inside a group or component selects the whole group/component.
class SelectTool : public Tool {
 public:
  using Tool::Tool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool mouseDoubleClick(const ToolEvent& e) override;
  void mouseRelease(const ToolEvent& e) override;
  void cancel() override;
  void deactivate() override;
  // Lane gui3: a distance / width typed right after dragging a door / window.
  void applyMeasurement(const QString& text) override;
  // Lane uxwalk3: something else (or an opening) selected: the grips of the opening selected, at once.
  void selectionChanged();
  bool underway() const override;  // a wall being dragged
  bool drawsByDragging() const override { return false; }

  // Windows SketchUp: no key replaces the selection, Ctrl adds only, Shift
  // toggles, Ctrl+Shift removes only - for clicks and boxes alike.
  enum class Mode { Replace, Add, Toggle, Remove };
  static Mode modeOf(Qt::KeyboardModifiers modifiers);

 private:
  // Picked faces / edges and whole objects (groups, components, locked
  // ones) combined with the selection as it is; both kinds are kept side by
  // side (a face never becomes its whole object). `eachOnItsOwn`: Toggle
  // turns every item over by itself (a box) instead of all together.
  void apply(const std::vector<ElementRef>& elements, const std::vector<doc::ObjectId>& whole, Mode mode,
             bool eachOnItsOwn = false);
  // Rectangle selection from empty space (spec 07 §6.1): dragged left to
  // right selects what is fully inside, right to left what it touches.
  void boxSelect(const QRect& rect, bool crossing, Mode mode);
  std::optional<QPoint> boxStart_;
  Mode boxMode_ = Mode::Replace;
  // Pressed on a face / edge: a click picks it; dragging on draws a box
  // instead (SketchUp), from the selection as it was before the press.
  bool boxOverElement_ = false;
  std::vector<ElementRef> beforeElements_;
  std::vector<doc::ObjectId> beforeWhole_;
  // Object that a click on `leaf` addresses at the current editing level.
  doc::ObjectId target(const doc::ObjectId& leaf) const;
  QElapsedTimer sinceDoubleClick_;
  QPoint doubleClickPos_;
  // Lane gui3: a door / window dragged along its wall, its ends' grips (made when first needed).
  std::shared_ptr<OpeningGrips> openingGrips_;
  OpeningGrips& openingGrips();
  // Lane furniture1: a 造作 dragged, its grips.
  std::shared_ptr<FurnishingGrips> furnishingGrips_;
  FurnishingGrips& furnishingGrips();
  // docs/lanes/uiwin1.md: the wall selected, dragged across its line in a plan.
  std::shared_ptr<WallDrag> wallDrag_;
  void release(const ToolEvent& e);
  WallDrag& wallDrag();
};

// Shared inference handling (Shift lock, arrow-key axis locks).
class DrawingTool : public Tool {
 public:
  using Tool::Tool;
  bool keyPress(QKeyEvent* event) override;
  bool keyRelease(QKeyEvent* event) override;
  // Target, working plane and direction lock.
  QString constraintText() const override;

 protected:
  // The plane the input is held to while drawing, if any.
  virtual std::optional<gp_Pln> workingPlane() const { return std::nullopt; }
  // What the operation acts on (e.g. "3 個"), if anything yet.
  virtual QString targetText() const { return {}; }
  snap::SnapResult snapAt(const ToolEvent& e, std::optional<gp_Pnt> anchor,
                          std::optional<gp_Pln> plane);
  void resetLock();
  void resetTracking();
  void refresh();
  QString lockSuffix() const;
  // Circles, polygons and arcs (SketchUp): the arrow keys hold the shape to
  // the plane across that axis (→ red, ← green, ↑ blue); again or ↓ lets
  // go. True when the key was one of them.
  bool planeKey(QKeyEvent* event);
  // The plane drawn in from `start` (the first click's): the one held by
  // the arrow keys; else stood up to a point of the model off it that the
  // cursor reaches (the upright axis plane through both, the one facing
  // the viewer most); else `start` itself.
  geom::SketchPlane standingPlane(const ToolEvent& e, const geom::SketchPlane& start);
  QString planeHint() const;
  std::optional<gp_Dir> heldPlane_;

  std::optional<gp_Dir> locked_;
  std::vector<gp_Pnt> trackedPoints_;      // recently hovered points
  std::vector<gp_Dir> trackedDirections_;  // recently hovered straight edge
  bool shiftLock_ = false;
  snap::SnapResult last_;
  std::optional<ToolEvent> lastEvent_;
};

// Like SketchUp, Esc ends the chain and keeps what was clicked (the one
// exception to "Esc takes back one point": line users press Esc to stop).
class LineTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool mouseDoubleClick(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  bool underway() const override { return !points_.empty(); }
  bool takeBackPoint() override;
  bool canFinishHere() const override { return points_.size() >= 2; }

 protected:
  std::optional<gp_Pln> workingPlane() const override;

 private:
  std::optional<gp_Pnt> pointAt(const ToolEvent& e);
  void addPoint(const gp_Pnt& p);
  void finish();
  void updatePreview();

  std::vector<gp_Pnt> points_;
  std::optional<gp_Pnt> current_;
  std::optional<gp_Pln> drawPlane_;  // plane of the first point (face or horizontal)
};

// Points clicked on one level like the line tool (inference, typed
// lengths); clicking the first point closes the outline, double-click /
// Enter ends, Esc takes the last point back. Walls and slabs build on it.
class PlanPolylineTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  void activate() override;
  void deactivate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool mouseDoubleClick(const ToolEvent& e) override;
  // Empty text (Enter without typing) finishes; a length places the next
  // point in the direction shown.
  void applyMeasurement(const QString& text) override;
  bool underway() const override { return !points_.empty(); }
  bool canFinishHere() const override { return points_.size() >= (closesOnFinish() ? 3u : 2u); }
  virtual QString settingsText() const = 0;

 protected:
  virtual QString startText() const = 0;
  virtual QString finishedText(std::size_t created) const = 0;
  // Creates the elements; `closed` when the outline came back to its start.
  virtual Result<std::size_t> commit(const std::vector<gp_Pnt>& points, bool closed) = 0;
  // Preview shape for the points so far (+ the cursor point).
  virtual TopoDS_Shape previewShape(const std::vector<gp_Pnt>& points) const = 0;
  virtual bool closesOnFinish() const { return false; }
  // docs/lanes/uiwin4.md: a point here is the last one, without Enter (a wall drawn up to another).
  virtual bool endsAt(const gp_Pnt&) const { return false; }
  std::optional<gp_Pln> workingPlane() const override;

  std::vector<gp_Pnt> points_;


 private:
  std::optional<gp_Pnt> pointAt(const ToolEvent& e);
  void addPoint(const gp_Pnt& p);
  void finish(bool closed);
  void updatePreview();

  std::optional<gp_Pnt> current_;
};

// Walls (W): one parametric wall per segment, corners butt-joined.
// Thickness, height and justification come from the wall settings. Same
// as create_wall.
class WallTool : public PlanPolylineTool {
 public:
  struct Settings {
    double thickness = 200.0;
    double height = 3000.0;
    int justification = 0;  // -1 left of the line, 0 centred, 1 right
    // A timber build-up (WallTypes.h) on the column centre line instead of the thickness;
    // empty = the thickness and justification above.
    std::string type;
    double core = 105.0;        // column width
    bool outsideRight = false;  // the outside on the right of the line (default left)
    bool mitre = true;          // corners mitred from the start (docs/177)
    // Lane guifix4 (hands-on 2-1, docs/90 G-02): the top on the level just above the foot (the walls reach up to it
    // and follow it); `height` when there is none above.
    bool topToNextLevel = true;
  };
  using PlanPolylineTool::PlanPolylineTool;
  // The height a wall drawn with its foot at `z` gets, and the level its top reaches ("" none): the level just above
  // (topToNextLevel), else the settings' height.
  std::pair<double, QString> heightAt(double z) const;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void setSettings(const Settings& s) { settings_ = s; }
  const Settings& settings() const { return settings_; }
  QString settingsText() const override;

 protected:
  QString startText() const override;
  QString finishedText(std::size_t created) const override;
  Result<std::size_t> commit(const std::vector<gp_Pnt>& points, bool closed) override;
  TopoDS_Shape previewShape(const std::vector<gp_Pnt>& points) const override;
  bool endsAt(const gp_Pnt& p) const override;

 private:
  // The foot's height: the first point's, else the plan's floor (the level drawn on), else the work plane's.
  double planZ() const;
  QString heightText() const;
  // docs/lanes/uiwin1.md: the outside wall chosen, drawn inside the house: the inner wall.
  std::string typeFor(const std::vector<gp_Pnt>& points, bool closed) const;
  bool madeInside_ = false;
  Settings settings_;
};

// Linear members (docs/40, 41): a catalog or own section between two clicks
// (or the start, a direction and a typed length), the click line through
// the chosen anchor of the section; the same settings for the next one.
// Columns: the foot, then Enter for one straight up (its height set in
// the settings) or a typed height; a second click leans it.
// A value typed right after changes that member's length (one undo step).
// Same as create_member.
class MemberTool : public DrawingTool {
 public:
  struct Settings {
    geom::Section section;  // default: a 105 x 105 timber section
    geom::SectionAnchor anchor;
    double roll = 0.0;  // degrees
    std::string role;   // "", column, beam, brace
    std::string materialClass;
    double columnHeight = 3000.0;  // columns: Enter after the first point
    Settings() {
      section.width = 105;
      section.depth = 105;
    }
  };
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  bool underway() const override { return start_.has_value(); }
  // A column is its foot, then Enter: a shaky click must not lean it.
  bool drawsByDragging() const override { return underway() && settings_.role != "column"; }
  void setSettings(const Settings& s) { settings_ = s; }
  const Settings& settings() const { return settings_; }
  QString settingsText() const;
  const std::optional<doc::ObjectId>& lastCreated() const { return lastCreated_; }
  // The entries Tools > Members > Steel / Column / Beam (spec §4.2): each
  // keeps its own last settings (a column's section is not a beam's); the
  // ones in use are put away under their entry first.
  void useEntry(const std::string& entry);
  // What an entry would draw with now (its own last settings, or its usual
  // start), without switching to it.
  Settings settingsFor(const std::string& entry) const;
  const std::string& entry() const { return entry_; }

 protected:
  std::optional<gp_Pln> workingPlane() const override;

 private:
  std::optional<gp_Pnt> pointAt(const ToolEvent& e);
  void place(const gp_Pnt& end);
  void updatePreview();

  Settings settings_;
  std::string entry_;  // "", steel, column, beam
  std::map<std::string, Settings> entries_;
  std::optional<gp_Pnt> start_;
  std::optional<gp_Pnt> current_;
  std::optional<doc::ObjectId> lastCreated_;
};

// Floor slabs (Shift+W): click the outline's corners on the level of the
// slab's top (the ground, or the top of walls); the slab hangs `thickness`
// below. Enter closes the outline. Same as create_slab.
class SlabTool : public PlanPolylineTool {
 public:
  using PlanPolylineTool::PlanPolylineTool;
  QString name() const override;
  QCursor cursor() const override;
  // Lane blankwalk4: a floor of this outline at once, as if its corners had been clicked.
  Result<std::size_t> make(const std::vector<gp_Pnt>& outline) { return commit(outline, true); }
  std::size_t stairsOpened() const { return stairsOpened_; }  // by the last one made
  void setThickness(double t) { thickness_ = t; }
  double thickness() const { return thickness_; }
  // A registered floor type (docs/150): each slab drawn gets the name (and so its values).
  void setTypeName(const std::string& name) { typeName_ = name; }
  const std::string& typeName() const { return typeName_; }
  QString settingsText() const override;

 protected:
  QString startText() const override;
  QString finishedText(std::size_t created) const override;
  Result<std::size_t> commit(const std::vector<gp_Pnt>& points, bool closed) override;
  TopoDS_Shape previewShape(const std::vector<gp_Pnt>& points) const override;
  bool closesOnFinish() const override { return true; }

 private:
  double thickness_ = 200.0;
  std::string typeName_;
  // Lane guifix4 (hands-on 4-2): stairs below the last slab that it was opened for (open_floor_for_stair).
  std::size_t stairsOpened_ = 0;
};

// Roof (docs/90 G-08): the outline of the walls it bears on, drawn on the level of their
// tops (the eave level); kind, pitch and overhangs come from the roof settings. A shed roof
// falls towards the first side drawn. Same as create_roof.
class RoofTool : public PlanPolylineTool {
 public:
  struct Settings {
    std::string kind = "gable";  // gable | hip | shed
    double pitch = 4.0;          // rise per 10
    double eave = 600.0, gableEave = 300.0, thickness = 100.0;
    std::string typeName;  // a registered roof type (docs/150): each roof drawn gets it
    // Lane modeler-c (C1-1): drawn over a storey that stands higher, the roof is cut by it at once.
    bool cutByUpperStorey = true;
    // Lane guifix4 (hands-on 5-1): the walls under it (wall tool walls) fitted to its underside at once (the gable
    // triangles closed), in the same undo step: fit_walls_to_roof.
    bool fitWalls = true;
  };
  using PlanPolylineTool::PlanPolylineTool;
  QString name() const override;
  QCursor cursor() const override;
  const Settings& settings() const { return settings_; }
  void setSettings(const Settings& s) { settings_ = s; }
  QString settingsText() const override;
  static QString kindText(const std::string& kind);

 protected:
  QString startText() const override;
  QString finishedText(std::size_t created) const override;
  Result<std::size_t> commit(const std::vector<gp_Pnt>& points, bool closed) override;
  TopoDS_Shape previewShape(const std::vector<gp_Pnt>& points) const override;
  bool closesOnFinish() const override { return true; }

 private:
  geom::RoofSpec spec(const std::vector<gp_Pnt>& points) const;
  Settings settings_;
  std::size_t cut_ = 0;  // how many roofs the last one became when it was cut (0: not cut)
  // Lane guifix4: the walls fitted to the last roof, and why they were not when they could not be.
  std::size_t fitted_ = 0;
  std::size_t gaps_ = 0;  // lane blankwalk5: long walls left short of it along a stretch
  QString notFitted_;
  std::optional<double> onWalls_;  // lane blankwalk1: the walls' tops the last one was put on (drawn on their floor)
};

// Stairs (docs/90 G-09, docs/103): click the walking line in plan (the middle of the width),
// from the foot of the first riser to the edge of the upper floor; Enter or a double click
// finishes. Turns are right angles: landings or winders. Same as create_stair.
class StairTool : public PlanPolylineTool {
 public:
  struct Settings {
    double width = 800.0;
    int turn = 3;             // treads each turn's corner is cut into: 1 = a landing
    int risers = 0;           // 0 = automatic (as few as keep each within riserLimit)
    double riserLimit = 200.0;
    double rise = 0.0;        // 0 = up to the next level above the plane drawn on
    std::string style = "block";
    double thickness = 30.0;
    bool openFloor = true;    // open the slabs over it in the same step
    // docs/143: a spiral: the first click the centre, the second the foot of the walking line.
    bool spiral = false;
    double sweep = 270.0;     // degrees, + counter-clockwise going up
  };
  using PlanPolylineTool::PlanPolylineTool;
  QString name() const override;
  QCursor cursor() const override;
  const Settings& settings() const { return settings_; }
  void setSettings(const Settings& s) { settings_ = s; }
  QString settingsText() const override;
  static QString turnText(int turn);
  // Riser, goings and what the turns measure, for the status bar.
  static QString summary(const doc::StairInfo& info);

 protected:
  QString startText() const override;
  QString finishedText(std::size_t created) const override;
  Result<std::size_t> commit(const std::vector<gp_Pnt>& points, bool closed) override;
  TopoDS_Shape previewShape(const std::vector<gp_Pnt>& points) const override;

 private:
  geom::StairSpec spec(const std::vector<gp_Pnt>& points) const;
  Settings settings_;
  QString done_;
};

// Openings (O): hover a vertical face of a wall to see the window / door
// there (width x height, sill above the face's bottom; snaps to the
// face's middle and ends, and next to / in line with / between openings
// already there), click to cut it through. In a locked plan view, known
// wall recipes spanning the work plane provide the side face instead.
// Typing "w,h" or "w,h,sill"
// sets the size, and right after a click redoes that opening at the new
// size. Same as place_openings with 'at'.
// docs/188: the way a door opens, chosen in plan by pointing beside it (as the owner's SketchUp
// extension picks it): the side of the wall gives in / out, the half of the opening the hinge (or
// where a 折れ戸 gathers, the way a 片引き opens); the symbol is drawn as it would be, a click
// keeps it (one undo step).
class DoorSwingTool : public Tool {
 public:
  using Tool::Tool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mouseMove(const ToolEvent& e) override;
  void mousePress(const ToolEvent& e) override;

 private:
  struct Pick {
    doc::ObjectId host;
    std::size_t index = 0;
    std::string opening, fitting;
  };
  std::optional<Pick> pickAt(const ToolEvent& e) const;
  std::optional<Pick> hover_;
};

class OpeningTool : public Tool {
 public:
  struct Settings {
    double width = 900.0;
    double height = 2100.0;
    double sill = 0.0;
    std::string fitting = R"({"type":"none"})";  // door / window symbol of new openings
    // docs/lanes/sash.md: a catalog product put on each new opening (doc::sashChoiceJson; empty: none), and its name.
    std::string sash;
    std::string sashLabel;
    std::string topUnder;  // lane slopewin1: "roof" / "ceiling": the top edge along it (empty: level; not with a product)
  };
  using Tool::Tool;
  QString constraintText() const override;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  void setSettings(const Settings& s) { settings_ = s; }
  const Settings& settings() const { return settings_; }
  QString settingsText() const;
  // docs/189: right after placing a door, the way it opens is being chosen.
  bool choosingWay() const { return choosing_.has_value(); }

 private:
  // The opening just placed (host and opening id).
  std::optional<std::pair<doc::ObjectId, std::string>> choosing_;
  void chooseWayInPlan(const ToolEvent& e, bool keep);
  void showWayMenu(const QPoint& pos);
  void finishWay(const std::string& fitting);
  struct Target {
    doc::ObjectId host;
    gp_Dir normal;
    gp_Pnt at;
    QString snap;  // what it snapped to, if anything
    double fromStart = 0.0, toEnd = 0.0;  // clear distance to the face's ends
    bool overlaps = false;                // with an opening already there
    // Lane smallfix6: the frame's columns / braces running through it here (told, not refused), and the text.
    std::vector<doc::ObjectId> frameHits;
    QString frameNote;
    QString narrowGridNote;  // lane persona1b (F-15): told once per activation
  };
  std::optional<Target> targetAt(const ToolEvent& e);
  std::optional<FacePick> planFaceAt(const ToolEvent& e);
  bool ambiguousPlan_ = false;
  bool place(const Target& t, bool chooseWay);

  Settings settings_;
  std::optional<Target> hover_;
  std::optional<Target> last_;  // as clicked (the host before the cut)
  // Lane smallfix6: the frame's members in the hovered wall at the opening's height, read once per wall / face / height
  // / model state (OpeningFrame.h).
  struct FrameProbe {
    doc::ObjectId host;
    gp_Dir normal;
    double bottom = 0, top = 0;
    long long revision = -1;
    std::shared_ptr<doc::OpeningFrameProbe> probe;
  };
  std::optional<FrameProbe> frame_;
  // Lane persona1b (F-15): when the narrow-grid note was first shown (steady clock, ms; -1: not yet since activation).
  long long narrowGridShownAt_ = -1;
  const doc::OpeningFrameProbe& frameProbe(const doc::ObjectId& host, const gp_Dir& normal, double bottom, double top);
};

// Clicks control-through points of a NURBS curve; Enter/double-click
// finishes, clicking the first point closes it (periodic curve).
class CurveTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool mouseDoubleClick(const ToolEvent& e) override;
  bool keyPress(QKeyEvent* event) override;
  void applyMeasurement(const QString& text) override;

 protected:
  std::optional<gp_Pln> workingPlane() const override { return drawPlane_; }

 public:
  bool underway() const override { return !points_.empty(); }
  bool drawsByDragging() const override { return false; }  // points it passes through, not sides
  bool canFinishHere() const override { return points_.size() >= 2; }

 private:
  void finish(bool closed);
  void updatePreview();
  std::vector<gp_Pnt> points_;
  std::optional<gp_Pnt> current_;
  std::optional<gp_Pln> drawPlane_;
};

// 2-point arc: start, end, then the bulge (snaps to a semicircle). Makes a
// segment face that can be pushed/pulled; Ctrl toggles "arc only" (curve).
class ArcTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool keyPress(QKeyEvent* event) override;
  void applyMeasurement(const QString& text) override;
  bool makesFace() const { return face_; }
  bool stepBack() override;
  bool underway() const override { return stage_ != Stage::Start; }

 protected:
  std::optional<gp_Pln> workingPlane() const override;

 private:
  void commit(double bulge);
  void reset();
  void updateStatus(const QString& snap = {});
  enum class Stage { Start, End, Bulge } stage_ = Stage::Start;
  geom::SketchPlane startPlane_;  // from the first click (face or ground)
  geom::SketchPlane plane_;
  gp_Pnt start_, end_;
  double bulge_ = 0.0;
  bool semicircle_ = false;
  // Started at the end of one line / arc: the way it went there. The bulge
  // that makes the arc carry on from it smoothly snaps (SketchUp's tangent).
  std::optional<gp_Dir> tangent_;
  bool tangentSnapped_ = false;
  // The bulge making the arc tangent to tangent_ at the start, if any.
  std::optional<double> tangentBulge() const;
  void findTangent();
  bool face_ = true;
  std::optional<doc::ObjectId> lastCreated_;
};

// Linear dimension: two points, then drag the dimension line out (or type
// the offset). Typing right after replaces the text ("" = measured value).
class DimensionTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  bool stepBack() override;
  bool underway() const override { return stage_ != Stage::Start; }

 private:
  void commit();
  void reset();
  gp_Pln offsetPlane() const;
  enum class Stage { Start, End, Offset } stage_ = Stage::Start;
  gp_Pnt start_, end_;
  gp_Vec offset_;
  std::optional<doc::ObjectId> lastCreated_;
};

// Text: click a point or face (faces get their area as default text), then
// where the text goes (same spot = no leader). Type to replace the text.
class TextTool : public DrawingTool {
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
  void reset();
  bool hasTarget_ = false;
  QPoint targetPos_;
  gp_Pnt target_;
  QString defaultText_;
  std::optional<gp_Pln> plane_;
  std::optional<doc::ObjectId> lastCreated_;
};

// Room (docs/90 G-07): point inside walls on the floor being drawn on; the region they
// enclose is shown with its areas, a click puts the room's marker there, and a name typed
// right after replaces the default one. Nothing is closed for the user: where the walls are
// open the tool says so.
class RoomTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  bool takesText() const override { return true; }
  bool waitsForWords() const override { return awaitingName_; }
  bool underway() const override { return from_.has_value(); }
  bool takeBackPoint() override;
  // Lane refbuild2: the next time it is taken up, two clicks part a room where no wall stands (Modeler::divideRoom).
  void divideNext() { divideNext_ = true; }

 private:
  bool divideNext_ = false, dividing_ = false;
  std::optional<gp_Pnt> from_;  // the line's first point
  std::optional<gp_Pnt> linePoint(const ToolEvent& e);
  void divideTo(const gp_Pnt& to);
  bool awaitingName_ = false;  // lane persona1b (F-02): a room placed or picked, its name not typed yet
  // The point on the floor under the cursor.
  std::optional<gp_Pnt> floorPoint(const ToolEvent& e);
  // Lane gui3 (hands-on report 4-1): a room already there, clicked: its name typed next renames it (a step of its own).
  std::optional<doc::ObjectId> renaming_;
  std::optional<doc::ObjectId> lastCreated_;
  QString use_;  // lane blankwalk1: the use the last name typed gave
};

// docs/367 (U1): a device the plans show (給気口・換気扇・レンジフード・感知器・こんろ…, docs/334), put on the floor
// being drawn on: a click for most; for the ones the air goes through (fans, supply vents, range hoods, undercuts)
// pressed where it is and dragged the way the air goes (an arrow shows it). Its height is the usual one for its kind
// (FL+2100 for fans and vents, FL+2300 for detectors, FL+850 for a cooking appliance, else the floor).
class DeviceTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  void setKind(const std::string& kind, const std::string& note) {
    kind_ = kind;
    note_ = note;
  }
  const std::string& kind() const { return kind_; }
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void mouseRelease(const ToolEvent& e) override;
  static double heightFor(const std::string& kind);
  static bool flows(const std::string& kind);

 private:
  std::optional<gp_Pnt> floorPoint(const ToolEvent& e);
  // Lane gui3 (hands-on report 4-1): a room already there, clicked: its name typed next renames it (a step of its own).
  std::optional<doc::ObjectId> renaming_;
  void place(const gp_Pnt& at, const std::optional<gp_Dir>& airflow);
  std::string kind_ = "supply_vent", note_;
  std::optional<gp_Pnt> pressed_;
};

// docs/lanes/fixtures.md: a sanitary fixture (衛生器具: ユニットバス・便器・洗面化粧台・キッチン・洗濯機パン) of the catalog,
// put with a click in a room on the floor being drawn on: a unit bath fills the room from its middle (tub at the end
// clicked), any other goes with its back to the room's wall nearest the click. Its outline follows the cursor before.
class FixtureTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  void setProduct(const std::string& id) { product_ = id; }
  const std::string& product() const { return product_; }
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;

 private:
  std::optional<gp_Pnt> floorPoint(const ToolEvent& e);
  // Lane gui3 (hands-on report 4-1): a room already there, clicked: its name typed next renames it (a step of its own).
  std::optional<doc::ObjectId> renaming_;
  std::string product_;
};

// Section plane: click a face, then move inwards (or type the depth). The
// model is shown cut there, the side the face looks at removed.
class SectionTool : public Tool {
 public:
  using Tool::Tool;
  void setOnPlaced(std::function<void()> callback) { onPlaced_ = std::move(callback); }
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;

 private:
  void commit(double depth);
  void preview(double depth);
  bool placing_ = false;
  gp_Pnt origin_;
  gp_Dir normal_;
  double depth_ = 0.0;
  double halfSize_ = 2000.0;
  std::optional<double> deepest_;  // lane trialwalk2: how far the building goes on behind the face clicked
  std::function<void()> onPlaced_;
};

// Circle: centre (on a face or the ground), then radius by mouse or value.
class CircleTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  bool underway() const override { return hasCentre_; }
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;

 protected:
  std::optional<gp_Pln> workingPlane() const override;

 private:
  bool keyPress(QKeyEvent* event) override;
  void commit(double radius);
  void reset();
  bool hasCentre_ = false;
  geom::SketchPlane start_;  // from the centre click (face or ground)
  geom::SketchPlane plane_;
  double radius_ = 0.0;
  std::optional<doc::ObjectId> lastCreated_;
};

// Regular polygon: click the centre, then a corner (the polygon turns with
// the mouse). Typing "8s" sets the number of sides, a length the radius;
// both re-edit the last polygon when nothing is being drawn.
class PolygonTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  bool underway() const override { return hasCentre_; }
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  int sides() const { return sides_; }

 protected:
  std::optional<gp_Pln> workingPlane() const override;

 private:
  bool keyPress(QKeyEvent* event) override;
  void commit(double radius);
  void reset();
  QString prompt() const;
  bool hasCentre_ = false;
  geom::SketchPlane start_;  // from the centre click (face or ground)
  geom::SketchPlane plane_;  // xDir points at the first corner
  double radius_ = 0.0;
  int sides_ = 6;
  std::optional<doc::ObjectId> lastCreated_;
};

class RectangleTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  bool underway() const override { return hasCorner_; }
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool keyPress(QKeyEvent* event) override;
  void applyMeasurement(const QString& text) override;

 protected:
  std::optional<gp_Pln> workingPlane() const override;

 private:
  void commit(double u, double v);
  bool cornerAt(const QString& text);  // lane guidefix1: the first corner typed (true: the text was for it)
  void reset();
  // The plane the rectangle is drawn on for this cursor point: the locked
  // one, else the upright one through the corner and a point of the model
  // off the start plane (SketchUp-style vertical rectangles), else the
  // start plane.
  geom::SketchPlane planeFor(const ToolEvent& e);

  bool hasCorner_ = false;
  // The way each side went where the cursor showed it when the last
  // rectangle was made: re-typed sizes count from it (UX-06).
  double shownU_ = 1.0, shownV_ = 1.0;
  geom::SketchPlane start_;  // from the first click (face or ground)
  geom::SketchPlane plane_;  // the one drawn on now
  std::optional<gp_Dir> planeLock_;  // arrow keys: normal of the plane
  double u_ = 0.0;
  double v_ = 0.0;
  std::optional<doc::ObjectId> lastCreated_;
};

// Rotated rectangle (SketchUp): first corner, then the end of the first
// side (any direction - its length typed), then the other side across it
// (any plane through the first side - snapped to a point of the model, or
// its length typed). The result is a rectangle profile like the
// Rectangle tool's (width / height stay editable), only turned.
class RotatedRectangleTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  bool underway() const override { return stage_ != Stage::Corner; }
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;

 protected:
  std::optional<gp_Pln> workingPlane() const override;

 private:
  enum class Stage { Corner, Side, Across };
  // The rectangle for the point `p` across the first side, if it has one.
  std::optional<geom::SketchPlane> planeTo(const gp_Pnt& p, double* height) const;
  void commit(const geom::SketchPlane& plane, double height);
  void reset();

  Stage stage_ = Stage::Corner;
  gp_Pnt corner_;
  gp_Pnt end_;            // of the first side
  gp_Pnt cursor_;         // where the cursor points now
  geom::SketchPlane start_;  // from the first click (face or ground)
};

// Eraser: click deletes what is clicked (a group/component as a whole, or
// a single object inside the group being edited).
// SketchUp's eraser works on lines: a loose line loses the piece between
// its neighbouring crossings, a flat face's outline edge takes the face
// (its other edges stay as lines), a line dividing a flat face merges the
// two, and a corner edge of a solid takes the two faces meeting there (the
// shape stays open). Shift+click hides the line; clicking a face erases
// the object.
class EraserTool : public Tool {
 public:
  using Tool::Tool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void mouseRelease(const ToolEvent& e) override;

 private:
  enum class EdgeAction { None, Piece, FaceOutline, Merge, Corner };
  // What clicking this edge would do.
  EdgeAction actionFor(const ElementRef& picked, const TopoDS_Edge& edge) const;
  // A click: the line (or object) under the cursor.
  void clickAt(const ToolEvent& e);
  // Erases (or hides) the line through `point` on `object`; "" or the reason.
  std::string eraseLine(const doc::ObjectId& object, const TopoDS_Edge& edge, const gp_Pnt& point, bool hide);
  // Dragging (SketchUp): lines crossed are marked, erased together on release.
  void markAt(const QPoint& pos);
  struct Mark {
    doc::ObjectId object;
    int edgeIndex = 0;  // as picked (for the highlight)
    gp_Pnt point;       // on the line, to find it again after earlier erasures
  };
  std::vector<Mark> marked_;
  std::optional<ToolEvent> press_;
  QPoint last_;
  bool dragging_ = false;
};

// Follow Me (SketchUp). A: edges selected first, then a click on the
// profile face runs along them. B: the profile face clicked first, then
// the path traced with the cursor along connected edges from the profile
// (the path taken so far highlighted, the shape previewed), a click at the
// end makes it, Esc stops; a click on a face of a solid instead runs
// around its outline. Preview and result use the same calculation.
class FollowMeTool : public Tool {
 public:
  using Tool::Tool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  // Edges of the path traced so far (B), for checks.
  std::size_t tracedEdges() const { return traced_.size(); }

 private:
  // The edges a path can run along (this editing level, the profile's own
  // left out), joined at shared points.
  struct PathEdge {
    doc::ObjectId object;  // the edge as picked: object and edge index
    int index = 0;
    TopoDS_Edge edge;
    std::size_t a = 0, b = 0;  // nodes
    double length = 0.0;
  };
  void buildNetwork();
  // The edges from the profile to the end of `hovered`, shortest way.
  std::vector<std::size_t> traceTo(std::size_t hovered) const;
  void showTrace();
  void finishTrace();

  std::optional<doc::ObjectId> profile_;
  // SketchUp order: the path's edges selected before the tool (lines,
  // arcs, edges of faces / solids, possibly of several objects); then one
  // click on the profile runs it.
  std::vector<TopoDS_Edge> path_;
  std::vector<PathEdge> network_;
  std::vector<gp_Pnt> nodes_;
  std::optional<std::size_t> start_;  // node nearest the profile
  std::vector<std::size_t> traced_;
  bool previewOk_ = false;
};

// Paint bucket: click to apply the current colour (groups and components
// as a whole), Alt+click to pick up the colour of what is clicked.
// Paint (B), with the material chosen in the materials panel: click a face
// to paint that face; a group or component at the current editing level is
// painted as a whole; Ctrl+click paints the whole object. Alt+click picks
// up the material shown there. With "inherit" (no material) the click takes
// the face's / object's own material away.
class PaintTool : public Tool {
 public:
  using Tool::Tool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void setMaterial(const std::string& id) {
    material_ = id;
    chosen_ = true;
  }
  const std::string& material() const { return material_; }
  // False until a material (or "none") was picked: clicking then asks for one
  // instead of silently painting "none".
  bool hasMaterial() const { return chosen_; }

 private:
  QString materialName() const;
  std::string material_;
  bool chosen_ = false;
};

// Tape measure: click two points (with inference) to read the distance.
// A length typed right after a measurement resizes the model (SketchUp):
// everything at this editing level is scaled so that the measured
// distance becomes the typed one, after a confirmation.
class MeasureTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  std::optional<double> lastDistance() const { return lastDistance_; }
  bool underway() const override { return start_.has_value(); }

 private:
  void show(const gp_Pnt& a, const gp_Pnt& b, bool final);
  // Guide mode (started on a straight edge): perpendicular offset from the
  // edge's line to `p`, and its preview.
  gp_Vec guideOffset(const gp_Pnt& p) const;
  void showGuide(const gp_Pnt& p);
  void placeGuide(const gp_Vec& offset);
  void resizeModel(double length);
  std::optional<gp_Pnt> start_;
  std::optional<gp_Dir> guideDir_;  // set while pulling a guide off an edge
  gp_Vec guideOffset_;
  std::optional<double> lastDistance_;
};

class SiteNorthTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void setSource(const QString& source) { source_ = source; }
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;

 private:
  QString source_;
  std::optional<gp_Pnt> tail_;
};

// The selected component's origin and red axis (SketchUp's Change Axes):
// click the new origin, then a point the red axis should point toward
// (turning about the blue axis). Enter after the origin keeps the
// directions. Nothing moves; every placement of the component follows.
class ComponentAxesTool : public DrawingTool {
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

 protected:
  std::optional<gp_Pln> workingPlane() const override;
  QString targetText() const override;

 private:
  void finish(const std::optional<gp_Dir>& red);
  doc::ObjectId instance_;
  std::optional<gp_Pnt> origin_;
};

// Uniform scale of the selection: click the fixed point, a reference point,
// then where the reference should go (or type a factor like "1.5", or a
// length like "3000mm" for the new reference distance). Typing again right
// after re-edits the last scale.
class ScaleTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void deactivate() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  bool keyPress(QKeyEvent* event) override;
  void applyMeasurement(const QString& text) override;

  // --- grips (SketchUp): a box around the selection, grips at its corners
  // (uniform), edge middles (two directions) and face centres (one) --------
  // The box frame: the object's own axes for one object / group, else the
  // world axes. Exposed for tests.
  struct Grip {
    int s[3] = {0, 0, 0};  // -1 / 0 / +1 along the frame's x, y, z
  };
  bool hasGrips() const { return box_.has_value(); }
  bool underway() const override { return stage_ != Stage::Fixed; }
  bool drawsByDragging() const override { return stage_ == Stage::Grip; }  // a grip pulled; not the base point's three clicks
  std::optional<gp_Pnt> gripPoint(int sx, int sy, int sz) const;
  gp_Ax3 gripFrame() const { return box_ ? box_->frame : gp_Ax3(); }

 private:
  enum class Stage { Fixed, Reference, Scaling, Grip };
  struct Box {
    gp_Ax3 frame;
    gp_XYZ lo, hi;  // in the frame
  };
  void buildBox();
  void showBox(const std::optional<Grip>& hot);
  std::optional<Grip> gripAt(const QPoint& pos) const;
  gp_Pnt local(const gp_XYZ& p) const;  // frame coordinates -> world
  gp_Pnt gripWorld(const Grip& g) const;
  bool gripUniform() const;
  void updateGripDrag(const QPoint& pos);
  bool commitGrip(const std::array<double, 3>& factors);
  QString axisName(int axis) const;
  std::optional<Box> box_;
  std::optional<Grip> hot_;
  Grip active_;
  bool flipUniform_ = false;  // Shift
  bool aboutCentre_ = false;  // Ctrl
  // The grip's place under the cursor gives a usable factor (factors_);
  // a click elsewhere (past the fixed side) applies nothing.
  bool gripValid_ = false;
  // Only faces / edges of an object selected: stretching them on their own
  // is not done yet, and the whole object is never taken instead.
  bool partsOnly() const;
  gp_Pnt anchor_;
  std::array<double, 3> factors_{1, 1, 1};
  struct LastGrip {
    std::vector<doc::ObjectId> targets;
    Box box;
    Grip grip;
    gp_Pnt anchor;
    bool uniform = false;
  };
  std::optional<LastGrip> lastGrip_;
  std::optional<double> factorAt(const gp_Pnt& p) const;
  bool commit(double factor);

  Stage stage_ = Stage::Fixed;
  std::vector<doc::ObjectId> targets_;
  gp_Pnt fixed_;
  gp_Pnt reference_;
  double factor_ = 1.0;
  struct Last {
    std::vector<doc::ObjectId> targets;
    gp_Pnt fixed;
    double referenceDistance = 0.0;
  };
  std::optional<Last> last_;
};

// Protractor: click the centre (on a face: in its plane, else horizontal),
// a base direction, then the angle (15 degree steps, or typed) to place a
// guide line through the centre.
class ProtractorTool : public DrawingTool {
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
  enum class Stage { Center, Base, Angle };
  std::optional<double> angleAt(const gp_Pnt& p) const;
  gp_Dir guideDirection(double angle) const;
  void place(double angle);

  Stage stage_ = Stage::Center;
  gp_Pnt center_;
  gp_Dir normal_{0, 0, 1};
  gp_Dir base_{1, 0, 0};
  double angle_ = 0.0;
};

// Paste: the copied objects follow the cursor (their lowest corner snaps to
// the inferred point); a click places them and hands back to selection.
class PasteTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  QString name() const override;
  QCursor cursor() const override;
  void setClipboard(const doc::Modeler::Clipboard* clipboard) { clipboard_ = clipboard; }
  // Called with the new ids after placing (the host switches tools).
  void setOnPlaced(std::function<void(const std::vector<doc::ObjectId>&)> f) { onPlaced_ = std::move(f); }
  // A copied opening instead (docs/126): a click on a wall puts a copy there.
  struct CopiedOpening {
    doc::ObjectId host;
    std::string id;
    std::size_t index = 0;  // the number it had when copied (for the status bar)
  };
  void setOpening(std::optional<CopiedOpening> opening) { opening_ = std::move(opening); }
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;

 private:
  const doc::Modeler::Clipboard* clipboard_ = nullptr;
  std::function<void(const std::vector<doc::ObjectId>&)> onPlaced_;
  std::optional<CopiedOpening> opening_;
  gp_Pnt openingPoint(const ToolEvent& e);
};

// Revolve: click a profile face, then two points of the axis. Creates a
// full revolution; typing an angle re-edits it (parametric).
class RevolveTool : public DrawingTool {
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
  enum class Stage { Profile, AxisStart, AxisEnd };
  void reset();
  Stage stage_ = Stage::Profile;
  doc::ObjectId profileId_;
  gp_Pnt axisStart_;
  std::optional<std::pair<doc::ObjectId, std::string>> last_;
};

class PushPullTool : public Tool {
 public:
  using Tool::Tool;
  QString constraintText() const override;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  // Double-clicking a face repeats the previous push/pull distance.
  bool mouseDoubleClick(const ToolEvent& e) override;
  // Ctrl: keep the starting face (on an open shape a volume of its own).
  bool keyPress(QKeyEvent* event) override;
  bool keepsStartFace() const { return keepStart_; }

  bool isDragging() const { return dragging_; }
  bool underway() const override { return dragging_; }

 private:
  void commit(double distance);
  void reset();

  bool dragging_ = false;
  bool curvedPart_ = false;  // one part of a divided curved surface
  bool curved_ = false;
  // Curved faces: while the mouse moves only the face moved is shown (its
  // offset surface, instant); the whole solid as push / pull will leave it
  // follows once the mouse rests (the heavy calculation), and no longer
  // during this drag if it took long.
  void showCurvedResult(std::uint64_t generation);
  // Sets the face to push / pull (picked, or selected before the tool).
  bool beginOn(const doc::ObjectId& id, const TopoDS_Face& face, const gp_Pnt& point);
  struct Preselected {
    doc::ObjectId object;
    TopoDS_Face face;
    gp_Pnt centre;
  };
  std::optional<Preselected> preselected_;
  std::uint64_t previewGeneration_ = 0;
  bool slowPreview_ = false;
  bool keepStart_ = false;
  QString keepSuffix() const;
  doc::ObjectId objectId_;
  TopoDS_Face face_;
  gp_Pnt origin_;
  gp_Dir normal_;
  double distance_ = 0.0;
  std::optional<double> lastDistance_;

  struct LastPush {
    doc::ObjectId id;
    std::string key;
    double base = 0.0;
    double sign = 1.0;
  };
  std::optional<LastPush> last_;
  TopoDS_Face lastWallFace_;  // the wall's face (as it was) of the last push, when it changed a wall's size
};

// "x3" / "3x" / "*3" (array) or "/3" / "3/" (divide) typed after a copy.
struct ArrayRequest {
  bool divide = false;
  int count = 1;
};
std::optional<ArrayRequest> parseArrayRequest(const QString& text);

// Shared state of Move and Rotate: targets, Ctrl copy mode and re-editing of
// the last operation through the measurement box.
class TransformTool : public DrawingTool {
 public:
  using DrawingTool::DrawingTool;
  bool keyPress(QKeyEvent* event) override;

 protected:
  // Applies `delta` (count copies when copying) and remembers it.
  bool commit(const gp_Trsf& delta, int count = 1);
  // Re-runs the last operation with a different transform / count.
  bool redoLast(const gp_Trsf& delta, int count);
  bool canReeditLast();
  virtual void resetState() = 0;
  QString copySuffix() const;

  // Called when Ctrl switches copying on or off.
  virtual void copyToggled() {}
  // The selection at the start: whole objects (targets_), and faces /
  // edges picked on their own (elementTargets_; edgeTargets_ when only
  // edges). A copy copies just those elements, never their whole owner.
  void captureTargets();
  bool partialSelection() const { return !elementTargets_.empty(); }
  // The copies a partial selection makes (the picked faces / edges, and
  // objects selected whole with them), placed by `t`: what the preview
  // shows is what the copy makes (UX-10).
  void previewPartsCopy(const gp_Trsf& t);
  // The targets' shadow placed by `delta`, with that of the walls that go along (lane modeler-c) - which on a big model
  // comes a moment later, when the mouse stays (lane perf6, FollowGhost.h). `status`: the status line, told whether walls go along.
  void showGhost(const gp_Trsf& delta, std::function<QString(bool)> status);
  // Lane wallmove1: a whole timber frame is among what is moved: said while it moves and after; empty when none is.
  QString wholeFrameNote() const;

  std::vector<doc::ObjectId> targets_;
  // Edges selected on their own (one edge of a line, a face or a solid):
  // a copy copies just them, as lines (Modeler::copyEdges).
  std::vector<TopoDS_Edge> edgeTargets_;
  std::vector<doc::DeleteTarget> elementTargets_;
  bool copy_ = false;
  // What the last move did to the walls joined to the moved ones (docs/90 G-05), for the
  // status bar; empty when nothing was joined.
  QString joinNote_;
  struct Last {
    std::vector<doc::ObjectId> targets;
    std::vector<TopoDS_Edge> edges;
    std::vector<doc::DeleteTarget> elements;
    gp_Trsf delta;
    bool copy = false;
    int count = 1;
  };
  std::optional<Last> last_;
  gp_Trsf ghostDelta_;
  std::function<QString(bool)> ghostStatus_;
  FollowGhost follow_{[this] { if (ghostStatus_) showGhost(ghostDelta_, ghostStatus_); }};
};

class MoveTool : public TransformTool {
 public:
  using TransformTool::TransformTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  bool keyPress(QKeyEvent* event) override;
  bool underway() const override { return moving_; }
  void deactivate() override {
    takenByClick_.clear();
    TransformTool::deactivate();
  }

 protected:
  QString targetText() const override;

 private:
  void resetState() override;
  void copyToggled() override;
  void finish();
  // Lane modeltools1: what the last move took by its click (nothing was selected before): a click on another thing takes
  // that one next, instead of moving the first again.
  std::vector<doc::ObjectId> takenByClick_;
  void letGoOfTheLast(const ToolEvent& e);
  void wholesAsObjects();  // lane wallmove1
  bool moving_ = false;
  gp_Pnt base_;
  gp_Pnt current_;
  // Lane blankwalk4: walls all along one line of direction, pushed nearly square to themselves, go exactly square (the base
  // point and the place clicked were snapped to points 95 mm apart along the wall: a bay wider, and the house askew). ↓: freely.
  std::optional<gp_Dir> squareTo() const;
  bool wallsFreely_ = false;
  // An opening of a wall grabbed by a face inside its hole (docs/90 G-01): it slides
  // along the wall (↑: up and down, ↓: anywhere in the wall's face); the wall stays.
  struct OpeningGrab {
    doc::ObjectId host;
    std::size_t index = 0;
    gp_Dir normal;  // of the face it was cut from
    gp_Dir along;   // to the right, seen from that side
    double offset = 0.0, sill = 0.0;
    TopoDS_Shape box;  // the hole as it is, world
  };
  std::optional<OpeningGrab> opening_;
  OpeningGhost frameFollow_;  // lane guide2: what of the frame goes along
  std::optional<OpeningGrab> openingAt(const ToolEvent& e);
  // The part of the move that lies in the wall's face.
  gp_Vec openingDelta() const;
  // The opening's wall is seen edge-on (a plan): a copy may go into another wall (docs/119).
  bool edgeOnPlan() const;
  // Where the cursor is on the plan's plane, free of the move's lock (another wall may be there).
  std::optional<gp_Pnt> planCursor_;
  // The opening move just made: a distance typed right after replaces it.
  struct LastOpening {
    doc::ObjectId host;
    std::size_t index = 0;
    gp_Dir direction;
    bool copy = false;      // a copy was made (docs/110): "*3" makes more at the same spacing
    double distance = 0.0;  // of that copy
  };
  std::optional<LastOpening> lastOpening_;
  // Whether the object pointed at has openings (for the hint), per document state.
  doc::ObjectId hintFor_;
  std::uint64_t hintSequence_ = 0;
  bool hintOpenings_ = false;
  // Moving a single selected face stretches the solid along its normal.
  std::optional<std::pair<doc::ObjectId, TopoDS_Face>> stretch_;
  gp_Dir stretchNormal_;
  // MOVE-05: the face's corners, for a move that is not along its normal
  // (↓ lets go of the normal lock; → ← ↑ hold another axis): the face
  // moves as a whole, the faces round it follow (folded where they cannot
  // stay flat).
  std::vector<gp_Pnt> stretchCorners_;
  // The move goes sideways (not along the face's normal).
  bool stretchSideways() const;
  // Moving corners (selected edges, or Alt+click on a corner / edge /
  // face): the shape is reshaped with its faces kept flat.
  bool grabCorners(const ToolEvent& e);
  struct Corners {
    doc::ObjectId object;
    std::vector<gp_Pnt> points;  // world
    QString what;                // "角" / "辺" / "面" / "辺 3 本"
  };
  std::optional<Corners> corners_;
  // The copy's first placement as the user gave it: arrays ("*5") repeat
  // it, divisions ("/3") divide it, a typed distance replaces it; never
  // the result of an earlier array (ARR-02).
  gp_Vec reference_;
  // A typed negative distance went against the direction shown with the
  // mouse: a value typed again is read against that same direction.
  double referenceSign_ = 1.0;
  double typedSign_ = 1.0;
  bool divided_ = false;
};

class RotateTool : public TransformTool {
 public:
  using TransformTool::TransformTool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  // SketchUp: → / ← / ↑ hold the rotation plane across red / green / blue
  // (the axis turned about), again or ↓ lets go; before the centre or until
  // the reference is set.
  bool keyPress(QKeyEvent* event) override;
  bool underway() const override { return stage_ != Stage::Center; }
  bool drawsByDragging() const override { return false; }  // centre, direction, angle: three clicks

 protected:
  std::optional<gp_Pln> workingPlane() const override;
  QString targetText() const override;

 private:
  enum class Stage { Center, Reference, Rotating };
  std::optional<gp_Dir> axisLock_;
  void resetState() override;
  gp_Trsf rotation(double angle) const;
  std::optional<double> angleAt(const gp_Pnt& p) const;

  Stage stage_ = Stage::Center;
  gp_Pnt center_;
  gp_Dir normal_{0, 0, 1};
  gp_Dir reference_{1, 0, 0};
  double angle_ = 0.0;
  gp_Ax1 lastAxis_;
  double lastAngle_ = 0.0;
  // The angle the user gave (the rotation, or typed after it): arrays
  // count from it ("*5" five times it, "/5" it divided in five), never
  // from an earlier array's result (as Move's distance, ARR-02).
  double referenceAngle_ = 0.0;
  // The way round the cursor showed when the rotation was made: a typed
  // angle counts from it (a negative one the other way), so typing the
  // same value again gives the same result (UX-06).
  double shownSign_ = 1.0;
  bool divided_ = false;
};

class OffsetTool : public Tool {
 public:
  using Tool::Tool;
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  void mousePress(const ToolEvent& e) override;
  void mouseMove(const ToolEvent& e) override;
  void applyMeasurement(const QString& text) override;
  bool underway() const override { return dragging_; }
  // Lane modeltools1: a double-click repeats the last distance, as push / pull's.
  bool mouseDoubleClick(const ToolEvent& e) override;

 private:
  void commit(double distance);
  void reset();
  std::optional<double> lastDistance_;
  QPoint pressedAt_;

  bool dragging_ = false;
  doc::ObjectId objectId_;
  TopoDS_Face face_;
  gp_Pln plane_;
  double distance_ = 0.0;
  struct LastOffset {
    doc::ObjectId id;
    std::string key;
    doc::ObjectId source;  // a loose face: offset again from it (the hole follows)
    bool inwards = false;
  };
  std::optional<LastOffset> last_;
};

// Rhino-style operations (docs/47) by role-guided clicks. Inputs may be
// selected first or clicked in the tool; the status bar says what to click
// next, the picked inputs show in their role's colour, the result is
// previewed before it is made, Esc takes the last pick back.
// - Sweep2: rail 1 (red), rail 2 (green), then profiles (blue; curves
//   touching both rails are taken at once), Enter makes it.
// - Edge surface: 2-4 curves or edges; the 4th makes it, Enter for 2-3.
// - Patch: the curves / edges of one closed outline, Enter makes it.
// - Fillet / chamfer: edges of a solid (Shift adds, double-click takes the
//   smoothly joined run), type the size + Enter. Typed right after, the
//   size of what was just made changes.
// - Shell: faces of a solid to leave open (Shift adds; none = closed
//   hollow), type the wall thickness + Enter; retyping right after changes it.
class SurfaceTool : public Tool {
 public:
  enum class Kind { Sweep2, EdgeSurface, Patch, Fillet, Chamfer, Shell };
  SurfaceTool(ToolHost& host, Kind kind) : Tool(host), kind_(kind) {}
  QString name() const override;
  QCursor cursor() const override;
  void activate() override;
  void cancel() override;
  bool stepBack() override;
  void mousePress(const ToolEvent& e) override;
  bool mouseDoubleClick(const ToolEvent& e) override;
  // Enter: a value typed makes it with that size; Enter alone makes it
  // with the size shown (MainWindow passes an empty text then).
  void applyMeasurement(const QString& text) override;
  QString constraintText() const override;
  // For checks.
  Kind kind() const { return kind_; }
  std::size_t picked() const { return picks_.size(); }
  double size() const { return size_; }
  bool previewOk() const { return previewOk_; }
  // Makes it from what is picked now (Enter).
  void commit();

 private:
  struct Pick {
    doc::ObjectId object;     // with the element as picked (an edge / face)
    int type = 0;             // TopAbs_EDGE / TopAbs_FACE
    int index = 0;
    bool whole = false;       // a curve object taken whole
    TopoDS_Shape shape;       // world
    std::size_t segment = 0;  // fillet of lines: the piece of the line object
    gp_Pnt clicked;           // ... and where it was clicked (the side kept)
  };
  // Fillet / chamfer works on edges of a solid, corners of a flat face, or
  // two lines (AutoCAD), as the first pick says.
  enum class Mode { Solid, Face, Lines };
  std::optional<Mode> mode_;
  bool allCorners_ = false;  // a flat face clicked: all its corners
  std::vector<gp_Pnt> corners() const;
  // The two lines just joined (a value typed right after joins them anew).
  std::optional<std::pair<doc::Modeler::LinePick, doc::Modeler::LinePick>> recentLines_;
  bool edgeKind() const { return kind_ == Kind::Fillet || kind_ == Kind::Chamfer; }
  bool curveKind() const { return kind_ == Kind::Sweep2 || kind_ == Kind::EdgeSurface || kind_ == Kind::Patch; }
  std::optional<Pick> pickAt(const ToolEvent& e, QString* why) const;
  void addPick(const Pick& p, bool add);
  void takeTouchingProfiles();
  void refresh();
  QString prompt() const;
  QString sizeLabel() const;
  std::vector<doc::Modeler::CurvePick> curvePicks(std::size_t from, std::size_t to) const;

  Kind kind_;
  std::vector<Pick> picks_;
  std::optional<doc::ObjectId> target_;  // fillet / chamfer / shell: the solid
  double size_ = 0.0;
  bool previewOk_ = false;
  QString previewError_;
  // What was just made, for a value typed right after.
  doc::ObjectId recentObject_;
  std::string recentKey_;
};

}  // namespace sbr::app
