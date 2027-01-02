#pragma once
// 3D viewport: OCCT V3d view embedded in a native Qt widget.
//
// The viewport only ever displays *copies* of canonical shapes (display
// layer). Picking results are mapped back to canonical faces by index.

#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <set>
#include <unordered_set>

#include <Bnd_Box.hxx>
#include <gp_Lin.hxx>
#include <array>
#include <optional>
#include <vector>

#include <QCursor>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QRectF>
#include <memory>
#include <QPoint>
#include <QTimer>
#include <QWidget>
#include <QLabel>
#include <gp_Ax3.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Vec2d.hxx>
#include <Quantity_Color.hxx>

#include <AIS_InteractiveContext.hxx>
#include <AIS_InteractiveObject.hxx>
#include <Graphic3d_Texture2D.hxx>
#include <AIS_Shape.hxx>
#include <AIS_RubberBand.hxx>
#include <AIS_TextLabel.hxx>
#include <Graphic3d_ClipPlane.hxx>
#include <Graphic3d_SequenceOfHClipPlane.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <V3d_View.hxx>
#include <V3d_Viewer.hxx>

#include "sbr/FrameHole.h"  // lane sashmodel1
#include "sbr/display/DisplayMesh.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/snap/Inference.h"

namespace sbr::doc { struct HeightLimitPreview; }

namespace sbr::app {

class Tool;

struct FacePick {
  doc::ObjectId objectId;
  TopoDS_Face face;  // canonical face in world coordinates
  gp_Pnt point;      // hit point
};

enum class PickMode { None, Objects, Faces, Elements };

// A face or edge of an object, identified by its index in the object's
// canonical world shape (TopExp::MapShapes order).
struct ElementRef {
  doc::ObjectId objectId;
  TopAbs_ShapeEnum type = TopAbs_FACE;
  int index = 0;
  bool operator==(const ElementRef& o) const {
    return objectId == o.objectId && type == o.type && index == o.index;
  }
};

class Viewport : public QWidget {
  Q_OBJECT
 public:
  explicit Viewport(doc::Modeler& modeler, QWidget* parent = nullptr);
  ~Viewport() override;

  QPaintEngine* paintEngine() const override { return nullptr; }
  // docs/lanes/smallfix4.md: the OpenGL device the 3D view is drawn on ("vendor / device / version"), empty before the
  // view is made.
  QString graphicsDevice() const;

  // Lane guifix4: a tool that takes words (Tool::takesText) has the view take the input method's text (日本語).
  void setTool(Tool* tool);

  // --- document display ---------------------------------------------------
  // Brings the display up to date a slice at a time (the event loop runs
  // between slices, so thousands of placements rebuilt after a component
  // edit do not freeze the window); syncNow() does it all at once.
  void scheduleSync();
  void syncNow();
  bool syncPending() const { return !pendingSync_.empty(); }
  // Lane guispeed2: a file just opened by the person, shown a slice at a time: the fittings of its walls are made on another
  // thread first (the longest single piece), then the house comes in parts; `whole` is called once all of it is there. Anything
  // that needs it all at once (syncNow) ends the waiting by itself.
  void showOpenedInSlices(std::function<void()> whole);
  bool openingInSlices() const { return static_cast<bool>(whenWhole_); }
  // Lane guispeed1: how often the view was drawn and how long that took: what the screen's own hardware does, apart from the
  // program's work (tools/bench/gui_speed.cpp, and the tests).
  struct Drawn {
    int times = 0;
    double ms = 0.0;
  };
  const Drawn& drawn() const { return drawn_; }
  void setSelection(const std::vector<doc::ObjectId>& ids);
  void setDisplayQuality(const display::DisplayQuality& quality);
  const display::DisplayQuality& displayQuality() const { return quality_; }
  void setShaded(bool shaded);
  // X-ray: solids drawn see-through, and hidden edges and points can be
  // snapped to.
  void setXRay(bool on);
  bool xRay() const { return xRay_; }
  // Realistic display (docs/81_realistic_display): the materials' metallic / roughness drawn
  // physically (PBR), a sun with shadows and a ground that takes them.
  // Display only: picking, snapping, editing and the file are unchanged.
  void setRealistic(bool on);
  bool realistic() const { return realistic_; }
  // Shadows on the ground (GL) in the realistic display; the ground itself
  // is not to be seen (as SketchUp's "on ground" shadows). On by default.
  void setShadowsOnGround(bool on);
  // While the sun dialog is open: its values shown live, not yet in the
  // document (nullopt: the document's again).
  void previewSun(const std::optional<geom::SunSettings>& sun);
  // The faces' outlines in the realistic display (off by default, as a
  // rendered view); curves, dimensions and guides always show.
  void setRealisticEdges(bool show);
  bool realisticEdges() const { return realisticEdges_; }
  bool faceEdgesHidden() const { return realistic_ && !realisticEdges_; }
  // For checks: whether the object's faces are drawn with their outlines.
  bool faceOutlinesDrawn(const doc::ObjectId& id) const {
    const auto it = entries_.find(id);
    return it != entries_.end() && !it->second.ais.IsNull() && it->second.ais->Attributes()->FaceBoundaryDraw();
  }
  bool shadowsOnGround() const { return shadowsOnGround_; }
  const Handle(AIS_Shape)& realisticGround() const { return realisticGround_; }
  const Handle(V3d_View)& occView() const { return view_; }  // for checks
  // Shared display copies in use (one per distinct local shape; tests).
  std::size_t sharedDisplayCount() const { return protos_.size(); }
  // Whether an object's faces show a material picture (tests).
  bool showsTexture(const doc::ObjectId& id) const {
    const auto it = entries_.find(id);
    return it != entries_.end() && !it->second.textureOverlay.IsNull();
  }
  // Edges drawn without their line for an object (tests / status).
  std::size_t hiddenEdgeCount(const doc::ObjectId& id) const {
    const auto it = entries_.find(id);
    return it == entries_.end() || it->second.edgeOverlay.IsNull() ? 0 : it->second.hiddenEdges.size();
  }
  // Colour the viewport shows on one face (RGB 0..1; tests, eyedropper).
  std::optional<std::array<double, 3>> shownFaceColor(const doc::ObjectId& id, const TopoDS_Face& worldFace) const;

  // --- picking / inference (positions in widget logical pixels) -----------
  snap::Ray rayAt(const QPoint& pos) const;
  snap::ScreenPoint project(const gp_Pnt& p) const;  // logical pixels
  QSize viewSize() const;  // device pixels
  QPoint toWidget(const gp_Pnt& p) const;
  snap::SnapResult snap(const QPoint& pos, std::optional<gp_Pnt> anchor,
                        std::optional<gp_Dir> lockedDirection,
                        std::optional<gp_Pln> workPlane,
                        const std::vector<gp_Pnt>& trackedPoints = {},
                        const std::vector<gp_Dir>& trackedDirections = {},
                        std::optional<gp_Pnt> stickyPoint = std::nullopt) const;
  // Face under the cursor (hit point and outward normal), ignoring point and
  // edge snaps.
  std::optional<std::pair<gp_Pnt, gp_Dir>> faceAt(const QPoint& pos) const;
  void setPickMode(PickMode mode);
  // How far beside a line it is still picked (device pixels, without OCCT's own 3), for a display's scale.
  static int pickToleranceFor(double pixelRatio);
  int pickTolerance() const { return pickTolerance_; }
  std::optional<FacePick> pickFace(const QPoint& pos);
  // Direction the camera looks in.
  gp_Dir viewDirection() const;
  std::optional<doc::ObjectId> pickObject(const QPoint& pos);
  // Lane uxwalk1: in a plan, the fixture whose shape lies under the cursor; and whether an object is of a timber frame.
  std::optional<doc::ObjectId> fixtureAt(const QPoint& pos) const;
  std::optional<doc::ObjectId> deviceAt(const QPoint& pos) const;  // lane blankwalk6: the device whose symbol is there
  bool inFrame(const doc::ObjectId& id) const;
  bool frameUnderFloor(const doc::ObjectId& id) const;  // of a frame, and wholly under the plan's floor (joists, sills)
  // Face or edge under the cursor (PickMode::Elements).
  std::optional<ElementRef> pickElement(const QPoint& pos, bool throughFaces = false);  // throughFaces: a frame's edge behind a face too
  // Face or edge under the cursor whatever the tool's pick mode (the
  // right-click menu); the mode is left as it was.
  std::optional<ElementRef> elementAt(const QPoint& pos);
  // Lane uxwalk3: how far along the cursor's ray the nearest thing under it is, `except` left out (none: nothing there); and
  // whether a point is on the side a section or the plan's cut takes away.
  std::optional<double> nearestUnder(const QPoint& pos, const doc::ObjectId& except);
  bool cutAway(const gp_Pnt& p) const;
  bool hiddenInView(const doc::Object& o) const;
  // Face -> face + bounding edges; edge -> edge + adjacent faces.
  std::vector<ElementRef> withNeighbours(const ElementRef& element) const;
  // Every face and edge of the object.
  std::vector<ElementRef> allElements(const doc::ObjectId& id) const;
  void setHighlightedElements(const std::vector<ElementRef>& elements);
  // Canonical world shape of a face/edge (null if no longer valid).
  TopoDS_Shape elementShape(const ElementRef& element) const;
  void setToolCursor(const QCursor& cursor);
  // Group edit mode: everything outside the group is faded.
  void setEditContext(const doc::ObjectId& groupId);
  void clearHover();

  // --- transient feedback ---------------------------------------------------
  void setPreview(const TopoDS_Shape& shape, bool solid = false, bool unclipped = false);
  // Transparent copy of the objects (and their children) moved by `delta`
  // in world space. Built from display copies, never from canonical shapes.
  // (`also`, lane modeler-c: what goes along with the moved objects, as it would be, in world
  // coordinates: shown with the ghost.)
  void setGhost(const std::vector<doc::ObjectId>& ids, const gp_Trsf& delta, const TopoDS_Shape& also = TopoDS_Shape());
  void clearPreview();
  // docs/299: while a tool previews an opening's fitting another way, its symbol on the plan is left
  // out (it stayed and showed both ways at once). Empty: all drawn.
  void setOpeningSymbolHidden(const std::string& openingId);
  const std::string& hiddenOpeningSymbol() const { return hiddenOpeningSymbol_; }
  // The plan's opening symbols as drawn (null when none): for tests.
  TopoDS_Shape openingSymbolShape() const { return openingSymbols_.IsNull() ? TopoDS_Shape() : openingSymbols_->Shape(); }
  void setRoadHeightPlane(const TopoDS_Shape& shape);
  void setBoundaryHeightSurface(const TopoDS_Shape& shape, const TopoDS_Shape& boundaryLines, bool north = false);
  void setHeightDistrictSurface(const TopoDS_Shape& slant, const TopoDS_Shape& cap, const TopoDS_Shape& unconfirmed);
  TopoDS_Shape heightDistrictCapShape() const {
    return heightDistrictCap_.IsNull() ? TopoDS_Shape() : heightDistrictCap_->Shape();
  }
  bool heightDistrictVisible() const { return heightDistrictVisible_; }
  void setCombinedHeightSurface(const doc::HeightLimitPreview& preview);
  static QColor combinedHeightColor(std::size_t index);
  // The characters a typed value can begin with: digits, signs, and "x" / "*" / "/" (after a move
  // or copy, "x4" makes an array and "/4" divides). A tool's one-key shortcut must not be one of
  // these, or the shortcut takes the key before the value does (lane trimedit: X was the trim tool).
  static QString valueLeadingChars() { return QStringLiteral("0123456789.,;-+*/xX"); }
  bool combinedHeightVisible() const { return !combinedHeightOverlays_.empty(); }
  bool combinedHeightLayerVisible(std::size_t index) const {
    return index < combinedHeightOverlays_.size() && !combinedHeightOverlays_[index].IsNull();
  }
  TopoDS_Shape neighborHeightBoundaryShape() const {
    return neighborHeightEdges_.IsNull() ? TopoDS_Shape() : neighborHeightEdges_->Shape();
  }
  TopoDS_Shape roadHeightPlaneShape() const { return roadHeightPlane_.IsNull() ? TopoDS_Shape() : roadHeightPlane_->Shape(); }
  // Read-only diagnostics highlight, independent of an active drawing tool.
  void setInspectionMarker(const TopoDS_Shape& shape);
  TopoDS_Shape inspectionMarkerShape() const { return inspectionMarker_.IsNull() ? TopoDS_Shape() : inspectionMarker_->Shape(); }
  // Picked inputs shown by their role (e.g. rail 1 red, rail 2 green,
  // profiles blue), drawn thick over the model; empty clears.
  void setRoleShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes);
  // Read-only structural diagnostics drawn on their own layer (never picked, never
  // part of the model); empty clears. Independent of tools' role shapes.
  void setFireSpreadShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes);
  void setFireCompartmentShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes);
  // lines (lane structgui3): one for each shape, or none: told apart without the colour too, by the lines round it.
  enum class DiagnosticLine { Plain, Thick, Thin, Dashed, Strong };  // Strong: the one in the hand, hardly see-through
  void setDiagnosticShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes, const std::vector<DiagnosticLine>& lines = {});
  // Lane visual1: the overlay (表示 › 重ねて見せる) on a layer of its own (faces half transparent, lines thick), so it
  // stays apart from the structural diagnostics' and a check's lit members. Never picked; empty clears.
  void setOverlayShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes);
  // Lane wording2 (U-12): the area of the room picked in a plan, filled; a null shape clears it.
  void setSelectedRoomArea(const TopoDS_Shape& area);
  bool selectedRoomAreaShown() const { return !selectedRoom_.empty(); }
  std::size_t overlayShapeCount() const { return overlay_.size(); }
  // docs/lanes/uiwin2.md: marks over the model that a part of the screen keeps by its own name (what no longer fits the walls; a
  // wall's drag): each name its own, so that one does not put out another's. Never picked; empty clears.
  std::size_t noteCrosses() const;  // the notes drawn with a cross at their point
  void setMarks(const std::string& name, const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes);
  std::size_t markCount(const std::string& name) const;
  // Lane base522: what the marks' colours mean, in words in the corner while they are there (empty: gone), in a plan and in 3D.
  void setMarkLegend(std::vector<std::pair<std::string, Quantity_Color>> words);
  const std::vector<std::pair<std::string, Quantity_Color>>& markLegend() const { return markLegend_; }
  // docs/lanes/uiwin2.md: the walls of a plan in the colour of what they are (外壁・間仕切り・耐力壁), with the words in the corner.
  struct BearingFace {
    TopoDS_Shape face;  // lying in the foot of its wall
    double z0 = 0, z1 = 0;
  };
  void setWallColors(bool on);
  bool wallColors() const { return wallColors_; }
  void setBearingFaces(std::vector<BearingFace> faces);
  const std::vector<std::string>& wallLegend() const { return wallLegendWords_; }
  // A plan of one level: hide everything above `z` (world mm), like a floor plan's cut, without
  // touching the model. Picking and snapping skip the hidden part. nullopt removes it; leaving the
  // plan view (3D or an elevation) removes it too.
  void setPlanCut(std::optional<double> z);
  std::optional<double> planCut() const { return planCutZ_; }
  // A plan of one storey also leaves out the storeys below (docs/90 G-03): with the floor at
  // `z`, shapes with faces that start more than `depth` below it and do not rise above it are
  // not shown, picked or snapped to (the walls and posts of the storey below, the foundation).
  // The floor itself, its beams, and whatever comes up through the floor stay. Lines, grids,
  // dimensions and texts are never left out. View only: the model is not touched. nullopt
  // shows everything again; removing the plan cut does that too.
  void setPlanFloor(std::optional<double> z, double depth = 400.0);
  // Lane guispeed1: both at once (a plan of a storey): what the plan shows is worked out once.
  void setPlan(std::optional<double> cut, std::optional<double> floor, double depth = 400.0);
  std::optional<double> planFloor() const { return planFloorZ_; }
  // Lane blankwalk1: an opening the plan shows: cut by it, or of its storey over or under the cut (a 高窓, a 地窓).
  bool inPlan(const doc::OpeningRow& opening) const;
  // Lane trialwalk2: a shape with faces the plan shown leaves out: wholly above its cut, or of the storeys below its floor.
  bool outOfPlan(const doc::Object& o) const;
  // One storey only (docs/97 N-09, docs/120): solids starting more than 300 under `floor`, or at
  // `ceiling` minus 300 and above (the floor and roof of the storey above), are not shown.
  // nullopt: every storey. The model is not changed.
  struct StoreyShown {
    double floor = 0.0;
    std::optional<double> ceiling;  // none: the top storey
    bool operator==(const StoreyShown& o) const { return floor == o.floor && ceiling == o.ceiling; }
  };
  void showStorey(std::optional<StoreyShown> storey);
  std::optional<StoreyShown> shownStorey() const { return storey_; }
  // Whether the object is on screen now (not hidden, by the model or by the view).
  bool isDisplayed(const doc::ObjectId& id) const;
  // Door / window symbols of the openings the plan cut passes through (edges shown; 0 without a cut).
  std::size_t openingSymbolEdgeCount() const { return openingSymbolEdges_; }
  // docs/146: the fittings shown as solids in 3D (frames, glass, leaves): how many.
  std::size_t fittingSolidCount() const { return fittingSolidCount_; }
  // The marks shown beside openings in a plan (W1, D1, ...), in the schedule's order.
  const std::vector<QString>& openingTagTexts() const { return openingTagTexts_; }
  // Walls cut open (no cap) by the plan cut, so the columns inside show.
  std::size_t wallsCutOpen() const { return wallCutCount_; }
  // Edges of the walls' cut lines drawn in a plan cut (0 without a cut).
  std::size_t wallOutlineEdgeCount() const { return wallOutlineEdges_; }
  std::size_t wallFloorFaceCount() const { return wallFloorFaces_; }
  // The drawn cut lines of the walls (world, 1 mm under the cut); null when there are none.
  TopoDS_Shape wallOutlineShape() const { return wallOutlines_.IsNull() ? TopoDS_Shape() : wallOutlines_->Shape(); }
  std::size_t diagnosticShapeCount() const { return diagnostics_.size(); }
  // Lane structview1: a short text at a point, in the diagnostics' colours (a colour is never told alone). Always the same size on the screen, over
  // the model, never picked; empty clears. strong: the one in the hand, larger.
  struct DiagnosticLabel {
    gp_Pnt at;
    QString text;
    Quantity_Color colour;
    bool strong = false;
  };
  void setDiagnosticLabels(const std::vector<DiagnosticLabel>& labels);
  const std::vector<QString>& diagnosticLabelTexts() const { return diagnosticLabelTexts_; }
  // Lane nobori2: the members of the 架構チェック row clicked, lit over the model in the row's colour (their solids
  // half see-through, their edges thick, on top), and the places the row names (measured.points) as small balls;
  // their own layer, cleared with an empty list.
  void setCheckHighlight(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes);
  std::size_t checkHighlightCount() const { return checkHighlight_.size(); }
  std::size_t fireSpreadShapeCount() const { return fireSpread_.size(); }
  std::size_t fireCompartmentShapeCount() const { return fireCompartments_.size(); }
  std::size_t roleShapeCount() const { return roles_.size(); }
  // What the tool preview shows now (null: nothing) - for checks.
  TopoDS_Shape sectionMarkerShape() const {
    return sectionMarkers_.IsNull() || context_.IsNull() || !context_->IsDisplayed(sectionMarkers_)
               ? TopoDS_Shape() : sectionMarkers_->Shape();
  }
  bool sectionCutApplied() const { return !section_.IsNull(); }
  bool sectionFillApplied() const { return !section_.IsNull() && section_->IsCapping(); }
  std::uint64_t sectionMarkerBuilds() const { return sectionMarkerBuilds_; }
  // Lane perfviewport: how often the work was done (for the tests): walls whose fittings were made, walls cut for the
  // plan's lines, views drawn in the middle of a sliced sync.
  std::uint64_t fittingWallBuilds() const { return fittingWallBuilds_; }
  std::uint64_t wallSections() const { return wallSections_; }
  std::uint64_t partialRedraws() const { return partialRedraws_; }
  std::uint64_t sectionBoundsScans() const { return sectionBoundsScans_; }
  TopoDS_Shape previewShape() const { return preview_.IsNull() ? TopoDS_Shape() : preview_->Shape(); }
  // The marker, guide lines and a small label next to the cursor naming
  // what the point snapped to (SketchUp's ScreenTip), all from `result`.
  // Lane guifix4: `label` (when given) names the point instead of the kind's name ("通り芯 X2").
  void showSnap(const snap::SnapResult& result, std::optional<gp_Pnt> anchor, const QString& label = QString());
  // docs/256: the point the cursor is held to now (what the marker shows), for the AI.
  const snap::SnapResult& shownSnap() const { return shownSnap_; }
  void hideSnap();
  // Scale grips: small cubes along `frame`, the same size on screen at any
  // zoom, the `hot` one (index, -1 = none) marked; `outline` the box.
  void showGrips(const std::vector<gp_Pnt>& grips, int hot, const gp_Ax3& frame, const TopoDS_Shape& outline);
  void clearGrips() { showGrips({}, -1, gp_Ax3(), TopoDS_Shape()); }
  std::size_t gripCount() const { return grips_.size(); }
  bool hasEditBox() const { return !editBox_.IsNull(); }
  // The label shown (empty when none), where (logical pixels) and the point
  // it names.
  QString snapTip() const { return snapTipText_; }
  // Lane modeltools1: the size being drawn (or the number being typed), in the same label by the cursor: the eyes stay
  // where the hand is. Empty: none.
  void setTipValue(const QString& value);
  QString tipValue() const { return tipValue_; }
  QRect snapTipRect() const { return snapTipRect_; }
  gp_Pnt snapTipPoint() const { return snapTipPoint_; }
  // Schedules a repaint (coalesced); renderNow() draws immediately.
  void redraw();
  void renderNow();
  bool interactiveRendering() const { return interactionQualityTimer_.isActive(); }

  // --- camera -------------------------------------------------------------
  enum class StandardView { Iso, Top, Front, Right, Back, Left };
  void setStandardView(StandardView view);
  void setPerspective(bool perspective);
  bool isPerspective() const;
  void fitAll();
  void fitModel();  // lane guispeed2: the same by the model, before it is on the screen
  void fitWhenCropped();  // docs/lanes/uiwin1.md: a file opened zoomed in on a part of the house
  // Plan / elevation mode (docs/44, like Rhino's Top / Front views): a
  // fixed parallel view. Orbiting pans instead, and a point clicked in
  // empty space lands on the view's own work plane (plan: the ground;
  // front / back: y = 0; right / left: x = 0). Iso, perspective or a
  // saved camera end it; another standard view switches the fixed view.
  void lockView(StandardView view);
  void unlockView();
  // Around the building, fixed: front -> right -> back -> left -> front
  // (step +1; -1 the other way). From 3D or the plan: the front.
  void turnElevation(int step);
  std::optional<StandardView> lockedView() const { return lockedView_; }
  // Where drawing in empty space lands: the ground, or the fixed view's plane.
  gp_Pln constructionPlane() const;
  // The fixed view's work plane moved along its normal (docs/44): the plan
  // to height z, the front / back to y, the right / left to x. Each of the
  // three is kept on its own (front and back share theirs). `name` says
  // what it is ("2F", "Y2"; empty: a typed value). 3D draws on the ground.
  void setWorkOffset(double offset, const QString& name = QString());
  double workOffset() const;
  QString workOffsetName() const;
  // While fixed, points snapped to the model are brought onto the work plane
  // along the line of sight (default), so drawing keeps the chosen depth;
  // off: they keep their own depth (drawing on what was clicked).
  void setProjectSnaps(bool on) { projectSnaps_ = on; }
  // Lane handfix (handson-pre §3 の 9): a site tool (塀) snaps to nothing of the model above this height (a roof's
  // corner seen from above pulled the click 1.3 m towards the building); there the point is where the cursor is on the
  // work plane. None: every height.
  void setSnapCeiling(std::optional<double> z) { snapCeiling_ = z; }
  // Lane snaps (docs/lanes/snaps.md): the kinds of inference the drawing tools snap to (the status bar's スナップ).
  void setSnapFilter(const snap::SnapFilter& filter) { snapFilter_ = filter; }
  const snap::SnapFilter& snapFilter() const { return snapFilter_; }
  bool projectSnaps() const { return projectSnaps_; }
  // What a fixed elevation adds (docs/45): the levels as horizontal
  // dash-dot lines named "▽1FL", and the grid lines facing it as vertical
  // ones with their names on top, all snapped to. The grid's parts lying on
  // the ground (its lines, names and dimensions) are not shown there.
  int elevationDatumCount() const { return static_cast<int>(datums_.size()); }
  QStringList elevationDatumNames() const;
  // C9-1 (docs/lanes/ux4.md): the plan's drawing grid (WorkGrid.h) as shown: the number of lines drawn (0: not
  // shown; it is shown in the plan while its snap is on).
  int workGridLineCount() const { return workGridLines_; }
  // C9-1 段3: in the plan the grid lines (通り芯) are drawn once more over everything (walls and posts stand on
  // them), and snapped to where faces hide them. The number of lines drawn over (0 outside the plan).
  int hiddenGridLineCount() const { return hiddenGridLineCount_; }

  // --- wheel zoom (WheelZoom.h, docs/17_wheel_zoom.md) ----------------------
  // Zooms by `notches` (positive: in) at the cursor position `pos`
  // (logical pixels), as one wheel event does.
  void zoomWheel(const QPointF& pos, double notches);
  // Distance ratio per notch (> 1) and an explicit direction reversal.
  void setWheelZoom(double ratioPerNotch, bool inverted);
  double wheelRatioPerNotch() const { return wheelRatio_; }
  bool wheelInverted() const { return wheelInverted_; }
  // The point the last wheel step zoomed at, and where it came from
  // ("face", "ground", "depth": the last depth in empty space, "focus").
  std::optional<gp_Pnt> lastWheelAnchor() const;
  QString lastWheelAnchorSource() const { return QString::fromLatin1(wheel_.source); }
  void fitObjects(const std::vector<doc::ObjectId>& ids);
  // Lane trialwalk1: a flat outline made by numbers with one corner in the view at most looks as if nothing had been made:
  // shows everything then; true when it did.
  bool fitWhenOutOfView(const doc::ObjectId& id);
  // Lane smalltools: the view fitted to a box (the interference check goes to an overlap).
  void fitBox(const Bnd_Box& box, double margin = 0.15);
  void storeCamera(doc::CameraState& state) const;
  void restoreCamera(const doc::CameraState& state);

  bool isInitialized() const { return !view_.IsNull(); }
  // Text drawn for an annotation (empty if none is shown).
  QString annotationText(const doc::ObjectId& id) const;
  // Lane perfviewport (for the tests): the see-through an object is shown with (none when not shown), and whether an
  // annotation's text is drawn over everything (TopOSD) rather than hidden behind what stands in front of it.
  std::optional<double> shownTransparency(const doc::ObjectId& id) const {
    const auto it = entries_.find(id);
    if (it == entries_.end() || it->second.erased || it->second.ais.IsNull()) return std::nullopt;
    return it->second.ais->Transparency();
  }
  // Lane uifix3: in a plan seen from afar the names of placed things (devices, fixtures) step back and the grid's names that
  // would touch are thinned out; all of them come back nearer, in 3D, in a picture written out, and with this set.
  void setAllPlanLabels(bool all);
  bool allPlanLabels() const { return allPlanLabels_; }
  bool labelShown(const doc::ObjectId& id) const { return labels_.count(id) > 0 && labelsHidden_.count(id) == 0; }
  // Where a name is on the screen (device pixels, y up from the model's origin); empty when not drawn. Only a plan's.
  QRectF labelPlace(const doc::ObjectId& id) const;
  // The room whose name, as written in the plan, is under the cursor.
  std::optional<doc::ObjectId> roomNameAt(const QPoint& pos);
  std::vector<QRectF> openingTagRects() const;
  bool labelOnTop(const doc::ObjectId& id) const {
    const auto it = labels_.find(id);
    return it != labels_.end() && it->second->ZLayer() == Graphic3d_ZLayerId_TopOSD;
  }
  // Marks the open ends of loose lines/arcs (while drawing outlines).
  void setShowOpenEnds(bool show);
  // Selection rectangle overlay (widget coordinates); empty hides it.
  void setRubberBand(const std::optional<QRect>& rect);
  // Translucent ghost of an AI proposal (independent of tool previews).
  void setProposalGhost(const TopoDS_Shape& shape, const TopoDS_Shape& removed = TopoDS_Shape());
  bool hasProposalGhost() const { return !proposalGhost_.IsNull(); }
  int openEndCount() const { return openEndCount_; }
  // Writes the current view to an image file (PNG etc.).
  // `allLabels`: with every name in it, whatever the screen leaves out (a picture written to a file).
  bool dumpImage(const QString& path, bool allLabels = false);
  // Runs a tool callback; an exception resets the tool (toolFailed) instead
  // of ending the program. Returns false then.
  bool toolCall(const std::function<void()>& call);

 signals:
  void measurementChar(QChar c);
  // Lane guifix4: words from the input method (IME) for a tool that takes text (a room's name).
  void measurementText(const QString& text);
  void measurementBackspace();
  void measurementCommit();
  // Lane modeltools1: the view is clicked with a tool: a number typed and not entered is not for what comes after.
  void aboutToClick();
  void escapePressed();
  void focusRequested(const QPoint& pos);
  // A click / key went to the tool (its state may have changed).
  void toolInput();
  // The tool hit a geometry error and was reset (message from the kernel).
  void toolFailed(const QString& message);
  // Right button released without dragging: the context menu.
  void contextMenuRequested(const QPoint& pos);
  // The plan / elevation mode started, switched or ended.
  void viewLockChanged();
  void storeyShownChanged();  // lane codereview14: another storey (or all) shown
  void roadHeightPlaneChanged(bool visible);
  // The fixed view's work plane moved (setWorkOffset).
  void workPlaneChanged();

 protected:
  void showEvent(QShowEvent* event) override;
  void inputMethodEvent(QInputMethodEvent* event) override;
  QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
  void paintEvent(QPaintEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;
  void mousePressEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void mouseDoubleClickEvent(QMouseEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;
  // Keeps letters typed as units ("3m", "8s") from triggering tool shortcuts.
  bool event(QEvent* event) override;
  void keyReleaseEvent(QKeyEvent* event) override;
  void leaveEvent(QEvent* event) override;

 private:
  QRect placeSnapTip(const QSize& size, const QPoint& marker, std::optional<QPoint> anchor) const;
  void hideSnapTip();
  // Display copies shared by every object with the same local canonical
  // shape (component placements): copied and tessellated once, each entry
  // only adds its placement (performance step 2, GPU instancing later).
  struct ProtoKey {
    const void* tshape = nullptr;
    int orientation = 0;
    bool operator<(const ProtoKey& o) const {
      return tshape != o.tshape ? tshape < o.tshape : orientation < o.orientation;
    }
  };
  struct Proto {
    TopoDS_Shape display;  // local coordinates
    int users = 0;
    Handle(AIS_Shape) dots;  // selection dots, shared by the placements (made when first needed)
  };
  struct Entry {
    Handle(AIS_Shape) ais;
    std::optional<ProtoKey> proto;
    doc::Color color;
    // Faces painted on their own as shown (index in displayFaces -> RGB),
    // and whether the object is shown selected (no face colours then).
    std::vector<std::pair<int, std::array<double, 4>>> faceColors;  // RGB + opacity
    bool shownSelected = false;
    bool shownUnder = false;  // lane perfviewport: drawn faint, under the floor of a plan
    bool shownFaceSelection = false;  // raw geometry selected, rather than its enclosing group
    bool shownLocked = false;
    bool locked = false;  // not pickable
    TopoDS_Shape canonicalWorld;
    TopoDS_Shape boundsOf;  // lane guispeed1: the shape `bounds` is of (fitAll)
    Bnd_Box bounds;
    // The display (and its face / edge maps, which picks are looked up in)
    // stays where it was built; a moved object only gets this rigid
    // transformation on top: world = shown * display.
    TopLoc_Location builtLocation;  // canonicalWorld's location when the display was built
    gp_Trsf shown;
    TopoDS_Shape displayShape;
    TopTools_IndexedMapOfShape displayFaces;
    TopTools_IndexedMapOfShape canonicalFaces;
    TopTools_IndexedMapOfShape displayEdges;
    TopTools_IndexedMapOfShape canonicalEdges;
    // Objects with hidden edges draw no face boundaries; their other edges
    // are this line overlay instead (not pickable).
    std::vector<int> hiddenEdges;
    Handle(AIS_Shape) edgeOverlay;
    Handle(AIS_InteractiveObject) selectionDots;  // shown while the object is selected
    bool erased = false;  // hidden (object, tag or parent): display kept to show again
    Handle(AIS_InteractiveObject) textureOverlay;  // faces with a picture material
    std::string textureKey;                        // what the overlay shows
  };

  void initViewer();
  void displayAxes();
  void applyPickMode(const Handle(AIS_Shape)& ais, bool locked = false);
  // A picture laid on its rectangle (texture over the face, unlit).
  void showImage(const Handle(AIS_Shape)& ais, const doc::ImageUnderlay& underlay);
  // Brings one object's display entry and snap index up to date (created,
  // replaced, recoloured or removed). Returns true if a guide changed.
  bool syncObject(const doc::ObjectId& id);
  void syncLabel(const doc::ObjectId& id);
  void syncSection();
  void syncOpenEnds();
  enum class HeightStudyKind { Road, Neighbor, North, District };
  void setHeightStudy(const TopoDS_Shape& shape, const TopoDS_Shape& lines, HeightStudyKind kind,
                      const TopoDS_Shape& cap = {});
  // Editing inside a group or component: a dotted box around it (SketchUp).
  void syncEditBox();
  Handle(AIS_Shape) makeDisplay(const doc::Object& object, Entry& entry);
  void removeDisplay(Entry& entry);
  QPoint devicePos(const QPoint& logical) const;
  int faceUnder(const QPoint& pos) const;  // among what the selector just picked
  void fitPickTolerance();
  int pickTolerance_ = -1;
  void orbit(const QPoint& delta);
  std::optional<StandardView> lockedView_;
  bool perspectiveBeforeLock_ = true;
  // Work plane offsets: [0] plan (z), [1] front / back (y), [2] right / left (x).
  int workAxis() const;
  std::array<double, 3> workOffsets_{};
  std::array<QString, 3> workNames_;
  bool projectSnaps_ = true;
  std::optional<double> snapCeiling_;  // see setSnapCeiling
  snap::SnapFilter snapFilter_;        // lane snaps: see setSnapFilter
  snap::SnapResult shownSnap_;
  // Elevation datums (docs/45).
  void viewLockSwitched();
  void refreshDatums();
  void pushGuides();
  std::vector<Handle(AIS_InteractiveObject)> datums_;
  // C9-1 (docs/lanes/ux4.md): the plan's drawing grid, redrawn when the setting, the view or the work plane change.
  void syncWorkGrid();
  Handle(AIS_Shape) workGridShape_;
  std::string shownWorkGrid_;  // what it was drawn for
  std::string shownAxes_ = "0.000000,0.000000,0.000000";  // 段4: the work axis the axis lines stand at
  int workGridLines_ = 0;
  void syncHiddenGridLines();
  Handle(AIS_Shape) hiddenGridLines_;
  int hiddenGridLineCount_ = 0;
  std::vector<gp_Lin> datumGuides_;
  std::optional<double> guidesLiftedTo_;  // plan: guides moved to this work-plane height
  QStringList datumNames_;
  std::optional<doc::ObjectId> idOf(const Handle(AIS_InteractiveObject)& object) const;

  doc::Modeler& modeler_;
  Tool* tool_ = nullptr;

  Handle(V3d_Viewer) viewer_;
  Handle(V3d_View) view_;
  Handle(AIS_InteractiveContext) context_;

  std::map<doc::ObjectId, Entry> entries_;
  std::map<ProtoKey, Proto> protos_;
  // Colours faces show on their own: own face materials, or for a component
  // placement those coming from inside its definition (computed once per
  // definition and document state).
  std::vector<std::pair<int, std::array<double, 4>>> faceColorsOf(const doc::Object& object);  // RGB + opacity
  // Faces with a material of their own: index -> material id.
  std::vector<std::pair<int, std::string>> faceMaterialIdsOf(const doc::Object& object);
  // Pictures of materials on their faces (rebuilt when what they show changes).
  void updateTextures(const doc::Object& object, Entry& entry);
  Handle(Graphic3d_Texture2D) materialTexture(const doc::Material& material);
  std::map<std::string, Handle(Graphic3d_Texture2D)> textures_;
  struct DefinitionColors {
    const void* shape = nullptr;
    std::uint64_t sequence = 0;
    std::vector<std::pair<int, std::string>> faces;  // compound face index -> material ("" = placement's)
  };
  std::map<std::string, DefinitionColors> definitionColors_;
  void releaseProto(const Entry& entry);
  // Moves an object's display to its new place without rebuilding it (same
  // shape, new rigid location). False when it has to be rebuilt instead.
  bool relocate(const doc::ObjectId& id, Entry& entry, const TopoDS_Shape& world);
  // Puts the display on screen with the selection the tool picks with.
  void displayWithPickMode(Entry& entry);
  std::map<doc::ObjectId, Handle(AIS_TextLabel)> labels_;  // annotation texts
  // Lane uifix3: which of them are not drawn now (layoutPlanLabels), and what that was worked out for.
  void layoutPlanLabels();
  std::set<doc::ObjectId> labelsHidden_;
  bool allPlanLabels_ = false, labelsStale_ = true;
  // docs/lanes/uiwin4.md: where each name was put, the names moved from there (a grid's name to a second row, a room's off what is
  // drawn in it), what they keep off (the plan's symbols, two ends each) and the rooms' outlines.
  std::map<doc::ObjectId, gp_Pnt> labelBase_;
  std::set<doc::ObjectId> labelsMoved_;
  std::vector<std::pair<gp_Pnt, gp_Pnt>> planLines_;
  std::map<doc::ObjectId, std::vector<gp_Pnt>> roomOutlines_;
  struct OpeningTagPlace {
    gp_Pnt centre;
    gp_Vec normal;
  };
  std::vector<OpeningTagPlace> openingTagPlaces_;
  void syncNoteMarks();
  std::set<doc::ObjectId> planSymbolOf_;  // the fixtures and devices drawn at their size
  QFont labelFont(int pixels) const;
  QRectF labelRect(const doc::ObjectId& id, const gp_Pnt& at, double pixelsPerMm) const;
  std::array<double, 5> labelsFor_{};
  Handle(Graphic3d_ClipPlane) section_;
  // Plan view of a chosen level: everything above this height is cut away (view only).
  Handle(Graphic3d_ClipPlane) planCut_;
  std::optional<double> planCutZ_;
  Handle(AIS_Shape) sectionMarkers_;
  std::vector<doc::SectionPlane> sectionMarkerKey_;
  std::uint64_t sectionMarkerSequence_ = 0;
  Bnd_Box sectionBounds_;
  bool sectionBoundsDirty_ = true;
  std::uint64_t sectionMarkerBuilds_ = 0;
  std::uint64_t sectionBoundsScans_ = 0;
  bool showOpenEnds_ = false;
  int openEndCount_ = 0;
  Handle(AIS_Shape) openEnds_;
  Handle(AIS_RubberBand) rubberBand_;
  Handle(AIS_Shape) proposalGhost_;
  Handle(AIS_Shape) proposalRemoved_;
  std::array<double, 6> sectionKey_{};  // origin + normal of section_
  std::vector<doc::ObjectId> selection_;
  std::unordered_set<doc::ObjectId> selectedSet_;  // selection_, for lookups
  // Selected itself or inside a selected group.
  bool isSelected(const doc::Object& object) const;
  snap::InferenceEngine inference_;
  std::map<doc::ObjectId, gp_Lin> guideLines_;
  // Incremental sync: the document sequence last synchronised, and objects
  // whose appearance (selection, context) must be refreshed regardless.
  std::uint64_t syncedSequence_ = 0;
  bool fullSync_ = true;
  std::set<doc::ObjectId> appearanceDirty_;
  Drawn drawn_;  // lane guispeed1
  std::vector<doc::ObjectId> pendingSync_;  // left over by a time-limited slice
  std::unordered_set<doc::ObjectId> pendingSet_;  // the same, to look up
  // Before a pick is used: brings the picked object's display up to date
  // when it is behind the document (a slice not done yet), so the face /
  // edge numbers picked are those of its current shape. True when it was
  // behind (the pick is made again).
  bool freshen(const doc::ObjectId& id);
  void takeInChanges();
  void syncSlice();
  void syncSoon();
  void syncSome(std::optional<double> budgetMs);
  display::DisplayQuality quality_ = display::DisplayQuality::normal();
  bool shaded_ = true;
  bool xRay_ = false;
  bool realistic_ = false;
  bool shadowsOnGround_ = true;
  bool realisticEdges_ = false;
  void refreshFaceEdges();  // after the realistic display or its edges option changed
  Handle(V3d_Light) sun_;
  std::optional<geom::SunSettings> shownSun_;
  std::optional<geom::SunSettings> previewSun_;
  // The sun from the document's date, time and place (docs/82); its
  // strength on the ground decides the ground's colour (kept unseen).
  void applySun();
  double groundSunSine_ = 0.0;  // the sun's height (sine) the ground's colour is made for
  Handle(AIS_Shape) realisticGround_;
  std::vector<Handle(AIS_Shape)> axes_;  // hidden in the realistic display
  void updateRealisticGround();
  // The object's material (metallic, roughness) on its shading aspect; the
  // CAD display (Phong) ignores it, the realistic one uses it.
  void applyPhysicalMaterial(Entry& entry, const doc::Object& object);
  bool typing_ = false;  // a value is being typed into the measurement box
  PickMode pickMode_ = PickMode::None;

  Handle(AIS_Shape) preview_;
  Handle(AIS_Shape) roadHeightPlane_;
  Handle(AIS_Shape) neighborHeightEdges_;
  Handle(AIS_Shape) heightDistrictCap_;
  bool heightDistrictVisible_ = false;
  std::vector<Handle(AIS_Shape)> combinedHeightOverlays_;
  std::uint64_t roadHeightPlaneSequence_ = 0;
  Handle(AIS_Shape) inspectionMarker_;
  std::vector<Handle(AIS_Shape)> roles_;
  std::vector<Handle(AIS_Shape)> diagnostics_;
  std::vector<Handle(AIS_TextLabel)> diagnosticLabels_;  // lane structview1
  std::vector<QString> diagnosticLabelTexts_;
  int diagnosticLabelLayer_ = -1;  // a layer of their own, over every see-through face
  std::vector<Handle(AIS_Shape)> overlay_;  // lane visual1
  std::map<std::string, std::vector<Handle(AIS_Shape)>> marks_;
  bool wallColors_ = true;
  std::vector<BearingFace> bearingFaces_;
  std::vector<Handle(AIS_InteractiveObject)> wallTints_;
  std::vector<std::string> wallLegendWords_;
  std::vector<std::pair<std::string, Quantity_Color>> markLegend_;  // lane base522
  std::vector<Handle(AIS_InteractiveObject)> markLegendShown_;
  void cornerWord(const std::string& word, const Quantity_Color& color, std::size_t line, std::vector<Handle(AIS_InteractiveObject)>& into);
  void syncMarkLegend();
  std::vector<Handle(AIS_Shape)> selectedRoom_;  // lane wording2
  std::vector<Handle(AIS_Shape)> checkHighlight_;  // lane nobori2
  void setFireReviewShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes,
                           std::vector<Handle(AIS_Shape)>& display);
  std::vector<Handle(AIS_Shape)> fireSpread_, fireCompartments_;
  Handle(AIS_Shape) openingSymbols_;
  std::size_t openingSymbolEdges_ = 0;
  // Lane perfviewport (docs/lanes/perfviewport.md): the fittings (docs/146) kept per wall: frame, glass and leaf of its
  // openings, with what they were made of. An edit makes again only the walls whose shape, fittings or bay windows
  // changed; a selection or a setting (a tag hidden) none.
  struct WallFittings {
    struct Key {
      TopoDS_Shape world;                  // the wall where it stands (shape + placement)
      std::string fittings;                // its attributes (opening_fittings, its build-up, its outside)
      std::vector<TopoDS_Shape> standing;  // what stands on it (bay windows), where they stand
      std::string standingInputs;          // their ids and attributes, and which are hidden
    } key;
    bool on = true;  // lane guispeed1: on the screen now
    std::vector<Handle(AIS_Shape)> shapes;
    std::size_t solids = 0;
    std::vector<draw::FrameHole> holes;  // lane sashmodel1: the wall is shown with the frames' outlines cut out
  };
  // Lane sashmodel1: the walls shown with wider holes now, and with which (in a plan none: it is cut as the model is).
  std::map<doc::ObjectId, std::vector<draw::FrameHole>> frameHoles_;
  void syncFrameHoles();
  std::map<doc::ObjectId, WallFittings> fittings_;
  std::map<doc::ObjectId, std::vector<WallFittings>> fittingsBefore_;  // lane guispeed1: off the screen, of the walls as they were
  std::size_t fittingSolidCount_ = 0;
  std::uint64_t fittingWallBuilds_ = 0;
  void syncFittings();
  // Lane guispeed2: the fittings of the walls of a file being opened, made ahead of the slices of a copy of the document: used
  // only while the document is the one they were made of (its number of changes), else thrown away.
  struct MadeFittings;
  std::set<std::string> wallsWithFittings() const;
  static std::shared_ptr<const MadeFittings> makeFittings(const doc::Document& document, const std::set<std::string>& walls);
  std::future<std::shared_ptr<const MadeFittings>> fittingsAhead_;
  std::set<std::string> fittingsAheadOf_;
  bool fittingsDue_ = false;  // a slice went by while they were being made: their walls wait, the rest is shown
  std::uint64_t fittingsAheadSequence_ = 0;
  std::function<void()> whenWhole_;
  void syncOpeningSymbols();
  std::string hiddenOpeningSymbol_;  // docs/299
  // Tags read from the model (docs/104): the marks of the openings a plan cuts through, and
  // each room's name with its area as the walls are now.
  std::vector<Handle(AIS_TextLabel)> openingTags_;
  std::vector<QString> openingTagTexts_;
  std::map<doc::ObjectId, std::string> roomTags_;
  void syncRoomTags();
  std::string roomTagShown(const std::string& tag) const;
  void syncWallCuts();
  // The plan cut's line through each wall (walls are cut open, without a cap).
  void syncWallOutlines();
  Handle(AIS_Shape) wallOutlines_;
  std::size_t wallOutlineEdges_ = 0;
  // Lane perfviewport: each wall's cut by the plan, kept while its world shape and the cut stay.
  struct WallCutCache {
    TopoDS_Shape world;
    double cut = 0;
    std::string layers;
    std::vector<TopoDS_Edge> edges;
    std::vector<TopoDS_Shape> feet;
  };
  std::map<doc::ObjectId, WallCutCache> wallCutCache_;
  std::optional<double> cutHeight_;  // lane guispeed1: the height wallCutCache_ is of, and those of the other heights
  std::map<double, std::map<doc::ObjectId, WallCutCache>> otherWallCuts_;
  std::uint64_t wallSections_ = 0;
  // Lane perfviewport: while a sync runs in slices, the view is drawn at most every 200 ms in between.
  QElapsedTimer partialRedrawClock_;
  std::uint64_t partialRedraws_ = 0;
  bool wallLinesStale_ = false;
  Handle(Graphic3d_SequenceOfHClipPlane) wallCutPlanes_;
  double wallCutPlanesZ_ = 0;  // the plan's wall lines wait for the end of a sliced sync
  void applyTransparency(const doc::ObjectId& id);
  // Lane perfviewport (handson-pre 8): in a plan, what lies at or under the floor shown (the floor's framing, its
  // boards) is drawn faint and is picked after what stands on the floor.
  bool underPlanFloor(const doc::Object& o) const;
  // Lane perfviewport (handson-pre 15): a note that names a thing of a group (a device's, a fixture's name) hides behind
  // walls and roofs in 3D, as a room's tag does; notes of their own (text, grid names) stay on top.
  bool labelOfAThing(const doc::Object& o) const;
  void traceSync(const QString& line) const;  // SBR_VIEWPORT_TRACE=<file>: one line per sync, for measuring
  // docs/196: the cut walls' shapes laid at their feet (plan cut), so floors do not show through.
  Handle(AIS_Shape) wallFloors_;
  std::size_t wallFloorFaces_ = 0;
  std::size_t wallCutCount_ = 0;
  std::optional<double> planFloorZ_;
  std::optional<StoreyShown> storey_;
  bool outsideStorey(const doc::Object& o, const std::optional<StoreyShown>& storey) const;
  double planFloorDepth_ = 400.0;
  // Lane uxwalk1: what stands on the plan's storey, and a fixture there as its shape lies.
  struct PlanFixture {
    const doc::FixtureProduct* product;
    gp_Pnt2d at;
    gp_Vec2d front;
  };
  bool onPlanStorey(double z) const;
  std::pair<double, double> planStorey() const;  // from its floor (or a little under it) to the next one
  std::optional<PlanFixture> fixtureInPlan(const doc::Object& o) const;
  static gp_Vec2d planWay(const doc::Object& o, const char* key, const gp_Vec2d& otherwise, const gp_Trsf& world);
  bool belowPlanFloor(const doc::Object& o) const;
  void applyPlan(std::optional<double> z, std::optional<double> floor, double depth);  // lane guispeed1
  Handle(AIS_Shape) snapMarker_;
  Handle(AIS_Shape) inferenceLine_;
  Handle(AIS_Shape) referenceLine_;
  std::vector<Handle(AIS_Shape)> grips_;
  Handle(AIS_Shape) gripOutline_;
  QLabel* snapTip_ = nullptr;  // a tooltip window letting the mouse through
  QString snapTipText_;
  QString tipValue_;
  std::optional<QPoint> snapTipFrom_;  // where the line being drawn starts, on screen
  void placeTip();
  QRect snapTipRect_;
  gp_Pnt snapTipPoint_;
  mutable QPoint snapCursor_;  // the cursor of the last snap() query
  Handle(AIS_Shape) highlightFaces_;
  Handle(AIS_Shape) highlightCut_;  // docs/lanes/uiwin1.md
  Handle(AIS_Shape) highlightEdges_;
  std::vector<ElementRef> highlighted_;
  QCursor toolCursor_;
  doc::ObjectId editContext_;
  Handle(AIS_Shape) editBox_;
  std::pair<doc::ObjectId, std::uint64_t> editBoxKey_;  // context and document state shown

  QTimer syncTimer_;
  QTimer interactionQualityTimer_;
  void beginInteractiveRendering();
  void restoreRenderingQuality();
  QSize glSize_;  // native window size the GL view was last resized to
  // Sky above the horizon, ground below (SketchUp): screen-space bands
  // behind everything, rebuilt only when the horizon moves on screen.
  void updateSkyAndGround();
  Handle(AIS_InteractiveObject) backdrop_;
  int backdropWidth_ = 0;
  int horizonRow_ = -1000000;
  int backgroundRows_ = 0;
  bool underGround_ = false;
  enum class Drag { None, Orbit, Pan } drag_ = Drag::None;
  bool leftInCameraDrag_ = false;  // left pressed during a middle-button drag
  std::optional<QPoint> drawPress_;  // lane modeltools1: the press that began a drawing, held: let go elsewhere, the next click
  QPoint lastDragPos_;
  gp_Pnt orbitPivot_;

  // Wheel zoom: one anchor per gesture (events close in time while the
  // cursor stays), so a run of notches zooms at one point.
  struct WheelGesture {
    bool active = false;
    qint64 lastMs = 0;
    QPointF pos;
    gp_Pnt anchor;
    const char* source = "";
    bool virtualAnchor = false;  // in empty space (no face or ground there)
    gp_Dir approach;             // fixed during a surface-crossing gesture
    gp_Pnt eyeAfter;             // the camera as this zoom left it
    double scaleAfter = 0.0;
    std::optional<gp_Pnt> lastSolid;  // the last anchor on something: depth for empty space
  };
  void acquireWheelAnchor(const QPointF& pos);
  void logWheel(const class QWheelEvent* event, double notches);
  WheelGesture wheel_;
  QElapsedTimer wheelClock_;
  double wheelRatio_;
  bool wheelInverted_ = false;
  std::unique_ptr<QFile> wheelLog_;  // SBR_WHEEL_LOG=<file>: diagnostics, off by default
};

}  // namespace sbr::app
