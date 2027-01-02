#pragma once

#include <atomic>
#include <thread>
#include <map>
#include <memory>
#include <string>
#include <optional>
#include <vector>

#include <QDateTime>
#include <QHash>
#include <QLockFile>
#include <QMainWindow>
#include <QStringList>
#include <QTimer>

#include "Tools.h"
#include "sbr/geom/Progress.h"
#include "Viewport.h"
#include "sbr/doc/Lighting.h"  // lane light1
#include "sbr/doc/Switchboard.h"  // lane refcompare5
#include "sbr/doc/EditEffects.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/VicinityMap.h"

class QAction;
class QDockWidget;
class QActionGroup;
class QLabel;
class QLineEdit;
class QMenu;
class QTabBar;
class QTableWidget;
class QListWidget;
class QPushButton;  // lane gui2
class QDialog;
class QDialogButtonBox;
class QTabWidget;
class Bnd_Box;

namespace sbr::app {

class StatusGuide;  // lane uifix3
struct RowPlace;  // lane uiwin5 (RowPlaces.h)

class AiBridge;
enum class AiReplacing : int;
class SnapSwitches;  // lane snaps
class SourceMemory;  // lane trialwalk2
struct EnergyWebSend;  // docs/lanes/energy4.md (EnergyWebClient.h)
struct HouseWebSend;   // docs/lanes/energy5.md (EnergyWebClient.h)
class MaterialsPanel;
class PropertiesPanel;
class Viewport;

class HelpWindow;
class DrawingDialog;  // lane layout
class FrameCheckPanel;
class StructureDiagnosticsPanel;
class RightColumn;
class FieldEscape;
class PermitWorkflowPanel;
class OverlayPanel;  // lane visual1

class MainWindow : public QMainWindow, public ToolHost {
  Q_OBJECT
 public:
  explicit MainWindow(QWidget* parent = nullptr);
  ~MainWindow() override;

  // ToolHost
  doc::Modeler& modeler() override { return modeler_; }
  Viewport& viewport() override { return *viewport_; }
  void setStatus(const QString& text) override;
  bool nothingChosen(const QString& words);  // docs/lanes/uxreview1.md: says so and true with nothing selected
  // Lane persona1b (U-13): said for `ms`, then cleared if nothing else was said; `detail` on the tooltip.
  void setTransientStatus(const QString& text, int ms, const QString& detail = QString());
  void setMeasurement(const QString& label, const QString& value) override;
  void reportError(const QString& text) override;
  void setSelection(const std::vector<doc::ObjectId>& ids) override;
  void setElementSelection(const std::vector<ElementRef>& elements) override;
  void setMixedSelection(const std::vector<ElementRef>& elements, const std::vector<doc::ObjectId>& whole) override;
  void clickedInView() override;
  void showFloorPlan(double elevation, const QString& name) override { showPlanAt(elevation, name); }
  bool stagesBehind_ = false;  // docs/lanes/uiwin1.md
  std::vector<doc::ObjectId> wholeSelection() const override;
  std::vector<ElementRef> elementSelection() const override { return elements_; }
  // The opening whose hole the picked faces belong to, when they are all faces of one opening
  // of one wall (docs/110): its number; 0 otherwise.
  std::size_t selectedOpening() const;
  std::vector<doc::ObjectId> selection() const override { return selection_; }
  std::vector<doc::DeleteTarget> selectionTargets() const override;
  doc::ObjectId editingGroup() const override { return modeler_.activeGroup(); }
  bool confirm(const QString& title, const QString& question) override;
  void enterGroup(const doc::ObjectId& groupId) override;
  void exitGroup() override;
  void beginTextEntry(const QString& label, const QString& text) override;
  void materialPicked(const std::string& id) override;
  void showMaterials() override;
  // Lane gui3: the properties tab to the front when something is selected (the tags and materials are its neighbours).
  void showPropertiesTab();
  void showAttributes();  // lane structgui3: over the lists of a check too (asked for by a button)

  // Used by tests and the command line.
  bool openFile(const QString& path) { return openFile(path, false); }
  // Lane guispeed2: `inSlices`: opened by the person: the window answers while the house comes on the screen in parts. Without it
  // everything is there when it returns.
  bool openFile(const QString& path, bool inSlices);
  bool saveFile(const QString& path);
  enum class ToolId { Select, Line, Rectangle, PushPull, Move, Rotate, Offset, Curve, Revolve, Measure, Circle, Paint, Eraser, Arc, Dimension, Text, Section, FollowMe, Protractor, Polygon, Scale, Wall, Slab, Opening, Paste, ComponentAxes, RotatedRectangle, Member, Sweep2, EdgeSurface, Patch, Fillet, Chamfer, Shell, Room, Roof, Stair, DoorSwing, SiteNorth, Device, WorkAxis, Fixture, Fence, Pile, EdgePoint, Trim, Mirror, Array, Stretch, PipeRun, Light, Furnishing, Exterior, Count };
  void activateTool(ToolId id);
  // Component placement commands on the instances among `ids`: "unique",
  // "reset", "mirror0".."mirror2" (red / green / blue) or "axes" (tool).
  void placementAction(const std::vector<doc::ObjectId>& ids, const QString& action);
  // The right-click menu for what is at `pos` (selecting it first if it is
  // not selected), as SketchUp. Built separately so it can be inspected.
  QMenu* buildContextMenu(const QPoint& pos);
  // Help > About: logo, version, what it is built on.
  void showAbout();
  QString firstFileName() const;  // lane blankwalk2: what 名前を付けて保存 begins with (empty: no project name yet)
  // ヘルプ (docs/51): the help window at a topic (empty: where it was), the
  // bug report dialog, and the note after a crash (with its report files).
  void showHelp(const QString& topic = QString());
  void showBugReport();
  void reportPreviousCrash(const QStringList& reports);
  HelpWindow* helpWindow() const { return help_; }
  // File > 2D drawings: plans, sections, elevations as PDF / DXF / JWW (docs/50).
  void showDrawingDialog();
  // docs/390: `focusKey` (an item's key, e.g. "region") opens its tab with the cursor in it.
  void showProjectOutlineDialog(const QString& focusKey = {});
  void showOtherLawsDialog();  // lane otherlaw1: その他の申請・届出と照合の範囲
  void showStructuralRouteDialog();  // lane route1: 構造の確かめ方（許容応力度計算の入口）
  void showPermitSubmission();
  void showEnergyRouteDialog();
  void showEquipmentDialog();  // docs/226
  // docs/lanes/energy3.md (A3-2 段4): the 省エネ適判's documents (規則第3条) held up against the drawing set; a row's
  // double click opens the screen that takes in what it lacks.
  void showEnergyDocumentReview();
  // docs/lanes/energy4.md (A3-2 段3): the national web program: what goes where, send it after a yes (the API), or write
  // the XML file; the last result beside the reference calculation.
  void showEnergyWebDialog();
  bool writeEnvelopeXml(QWidget* parent);
  EnergyWebSend sendEnvelopeXmlNow();  // no question asked here: the caller asked the person (or the AI's 'confirm')
  // docs/lanes/energy5.md: the 一次エネ (住宅版): the equipment as the program's choices (a field to start on: its key),
  // send it after a yes, or write its XML.
  void showEnergyHouseDialog(const QString& focusField = {});
  bool writeHouseXml(QWidget* parent);
  HouseWebSend sendHouseXmlNow();
  void showVicinityMapDialog();  // docs/233
  void showInsulationDialog();
  void showOpeningPerformanceDialog(const doc::ObjectId& host, int index);
  // docs/367 (U1): an opening's 防火設備 (spec, certification, source); an empty spec takes it away. One undo step.
  void showOpeningFireDialog(const doc::ObjectId& host, int index);
  void showSiteRoadDialog();
  void showSiteDrainageDialog();  // docs/369 (A8-4)
  // docs/lanes/fence.md: 塀（線・構造・高さ）. Lane smallfix6: `drawn` (the 塀 tool's line) in place of the selected lines.
  void showExteriorWorksDialog();  // lane exterior1
  void showSitePassageDialog();  // lane refcompare1
  void showSiteMarkersDialog();  // lane refcompare2
  void showSiteFenceDialog(const std::vector<std::vector<std::pair<double, double>>>& drawn = {});
  void showPlumbingDialog();  // lane mep1 (MepDialog.cpp)
  void proposePipeRoutes();   // lane mep1 段 2: 設備 ▸ 経路の案を出す
  void showVentilationCalcDialog(const doc::ObjectId& room);  // A2-6 (docs/lanes/vent3.md): 換気能力の計算
  void showSheetScaleDialog();  // lane hfinish (docs/406 その 11 の 1): 図面一式の縮尺
  void showDrawingPenDialog();  // A6-2 (docs/lanes/drawsmall.md): the 断熱ライン's pen
  // Lane layout (docs/406 その 14 の 3, DrawingChoicesUi.cpp): 図面一式に出す断面, and the drawing choices' row of a
  // drawing dialog (the words' heights, the sections, the scales, the outer sizes, the ±0).
  void showSectionDrawingsDialog();
  // lane f6 (docs/428 F6): 紙のレイアウトを仕上げる. Lane drawhub (docs/lanes/drawhub.md): the same window is 図面一式 (the
  // preview of every sheet, the check's marks cleared by hand, the settings, and the writing out: the set is written only
  // from here); `arrangement`: how it is put together at first (0 a drawing per sheet, 1 the tables beside the lowest
  // plan, 2 the plans / the elevations and sections on one sheet each).
  // Lane report1: `purpose` instead of the project's set (the 構造計算書); empty: the project's.
  void showSheetLayoutDialog(int arrangement = 0, const std::string& purpose = {});
  void addDrawingSetMenu(QMenu* file);  // lane drawhub: ファイル › 図面一式... (DrawingSetMenu.cpp)
  void showSitePlanPreview();           // lane drawhub: the site plan alone (was a lambda of the 敷地 menu)
  void connectDrawingSettings(DrawingDialog& dialog);
  void connectOpeningNoFitting();  // lane smallfix8 (docs/444): the opening's 「建具なし」 in the properties
  void setDetailDrawingOf(const doc::ObjectId& id, bool on);  // the same for one wall / room, from its properties
  void showEarthFloorDialog(const doc::ObjectId& room = {});
  void showLowerFloorDialog(const doc::ObjectId& room = {});  // docs/lanes/refbuild3.md
  void restoreFloorOf(const doc::ObjectId& room);
  bool keepHandChanges(const std::string& error);  // lane lowerfix1
  // docs/lanes/porch.md: ポーチを付ける / 段を付ける (a wall and its door's number) or ポーチを直す (a porch's id).
  // docs/lanes/baywindow.md: 出窓にする (a wall and its window's number) or 出窓を直す (a bay window's id).
  void showBayWindowDialog(const doc::ObjectId& id = {}, int openingIndex = 0);
  void showPorchDialog(const doc::ObjectId& id = {}, int openingIndex = 0, const QString& type = {});
  // docs/lanes/roofparts1.md: the parts on a roof (`id`: a roof, or a part to change).
  void showRoofPartsDialog(const doc::ObjectId& id = {});
  void showRoofMembersDialog(const doc::ObjectId& id = {});  // docs/lanes/roofmat1.md: a roof, or a frame's part over one
  bool setRoofMembers(const std::string& args, QString* why = nullptr);  // the same as the AI's set_roof_members; one undo step
  // docs/lanes/porch2.md: スロープを付ける (a porch's id: its landing) or スロープを直す (a slope's id).
  void showSlopeDialog(const doc::ObjectId& id);  // docs/lanes/doma.md: 土間にする (the room, or the selection's)
  // docs/lanes/rebarloft.md: a foundation plan's rebar and 人通口 (告示1347号 第一), and the 小屋裏物置.
  void showFoundationRebarDialog(const doc::ObjectId& plan = {}, bool dug = false);  // `dug`: at 「掘り下げた所」 (lane detailrest2)
  // Lane pile3 (docs/lanes/pile3.md, PilePanel.cpp): a foundation plan's piles: the panel beside the view (配置・仕様・照合),
  // the tool that puts / moves / takes them away on the view, the right-click menu's entry, Delete on the chosen pile,
  // and the line the foundation dialog shows.
  void showFoundationPilesPanel(const doc::ObjectId& plan = {});
  void startPilePlacing(const doc::ObjectId& plan = {});
  void addPileMenuActions(QMenu* menu, const doc::Object* single);
  // Lane intersect (G-C, docs/lanes/intersect.md, IntersectMenu.cpp): 面の交差 and 柔らかく in the Edit menu and the
  // right-click menu (the angle in one small box under 柔らかく).
  void addIntersectSoftenActions(QMenu* menu);
  void intersectSelection(bool withModel);
  void softenSelection(int angle);
  void unsoftenSelection();
  int softenAngle_ = 20;
  bool deleteChosenPile();
  void addPileToolbarButton(class QToolBar* bar);  // lane ifix: the 杭 button on the architecture toolbar
  QString pileSummary(const doc::ObjectId& plan) const;
  class PileTool* pileTool() const;
  // Lane light1 (docs/lanes/light1.md, LightPanel.cpp): the 照明・電気 button, a room's proposal to accept, change or leave.
  void addLightToolbarButton(class QToolBar* bar);
  void addExteriorToolbarButton(class QToolBar* bar);  // lane exterior3 (ExteriorWorksDialog.cpp)
  void showRoomDevicesPanel(const doc::RoomDeviceProposal& proposal);
  void showHouseDevicesPanel();  // lane refcompare4: every room's proposal at once, put as 案
  // Lane refcompare5 (CircuitPanel.cpp): the 分電盤's circuits.
  void showCircuitsPanel();
  void changeCircuits(const std::vector<doc::CircuitChange>& changes, const std::optional<std::string>& main,
                      const std::optional<std::string>& spare, const QString& said);
  void confirmLights(const std::vector<doc::ObjectId>& ids);
  void linkSelectedLights();
  class LightTool* lightTool() const;
  void showAtticStorageDialog();
  void removeEarthFloorOf(const doc::ObjectId& room);
  void showFinishMaterialsDialog();  // docs/lanes/finishspec1.md: 仕上材の一覧 (FinishMaterialsDialog.cpp)
  void showWoodJointPlacesDialog(const std::vector<doc::ObjectId>& picked = {});  // docs/lanes/jointsize1.md (WoodJointPlacesDialog.cpp)
  void showStandardSpecsDialog();  // docs/lanes/stdspec1.md: 未入力と標準の仕様 (StandardSpecsDialog.cpp)
  void showSpecInputsDialog(const QString& focusKey = {});  // docs/lanes/interior1.md: 特記仕様書の入力 (SpecInputsDialog.cpp)
  void showDetailDrawingsDialog();  // A6-6 (docs/lanes/kanabakari.md): which walls the 矩計図 are cut across, which rooms get a 展開図
  void showSiteHeightConditionsDialog();
  void showFireSpreadReview();
  void showFireCompartmentReview();
  void editFireSpreadConditions();
  void showRoadHeightPlaneDialog();
  enum class BoundaryHeightStudy { Neighbor, North, District };
  void showBoundaryHeightDialog(BoundaryHeightStudy study);
  void showHeightDistrictLegend();
  void showCombinedHeightDialog();
  void showCombinedHeightLegend();
  void showSiteGroundDialog();
  void showPermitWorkflow();
  // Lane wording (U-11, オーナー 2026-12-18「全部おすすめで」): a new project starts as a house's permit drawings do - the
  // selection tool (not the rectangle), the wall picker on a timber outer wall, and 申請図の工程 open at 「1 敷地」.
  // `wallToo`: the wall picker too (at the program's start; 新規 keeps what the person chose).
  void startNewProject(bool wallToo = true);
  // File > recent files (newest first, those still there; up to 10).
  QStringList recentFiles() const;
  Tool* activeTool() const { return active_; }
  QLineEdit* measurementBox() const { return measurement_; }
  QString lastError() const { return lastError_; }
  void clearLastError() { lastError_.clear(); }
  QString statusText() const;
  // Constraints shown in the status bar (lock / working plane / target).
  QString constraintText() const;
  AiBridge* aiBridge() const { return aiBridge_.get(); }
  void setAiAccess(bool enabled);
  // AI proposal awaiting the user's decision (spec 07 §9.2).
  bool hasPendingProposal() const { return proposal_.has_value() && proposal_->state == "pending"; }
  void applyProposal();
  void rejectProposal();
  // Saved views ("scenes"), shown as tabs above the viewport.
  void addScene(const QString& name = {});
  bool goToScene(int index);
  QTabBar* sceneBar() const { return sceneBar_; }
  QListWidget* tagList() const { return tagList_; }
  // Structural grid from typed spacings ("3600*3, 2700"); false + error
  // message when the text cannot be read or the grid fails.
  bool createGrid(const QString& xSpacings, const QString& ySpacings, const gp_Pnt& origin = gp_Pnt(0, 0, 0));
  // docs/lanes/smallfix4.md: `foundations` the foundation plans to make again with their same inputs in the same
  // proposal (one 適用, one undo), as the person chose in the frame dialog.
  // roofChanges (lane nobori1): change_roof args (a JSON array) put before the frame in the same proposal.
  bool previewTimberFrame(const std::string& inputs, const std::string& replace = {}, bool preserveEdited = false,
                          const std::vector<std::string>& foundations = {}, const std::string& roofChanges = {});
  bool previewFoundation(const std::string& inputs, const std::string& replace = {}, bool replaceEdited = false);
  // After opening, recipes are verified in the background (a few objects
  // per idle moment); true while that is still running.
  bool verifyingRecipes() const { return verifying_; }
  const QStringList& recipeWarnings() const { return recipeWarnings_; }
  // Clipboard (inside this window): copy / cut the selection, paste with the
  // paste tool (follows the cursor) or in place.
  // The current view as shown (without the snap marker) as a PNG.
  bool exportImage(const QString& path);
  bool exportStlFile(const QString& path, double linearDeflection = 0.1);
  enum class GeometryFormat { Brep, Iges };
  bool importGeometryFile(const QString& path, GeometryFormat format);
  bool exportGeometryFile(const QString& path, GeometryFormat format);
  bool copySelection();
  bool cutSelection();
  void paste();
  bool pasteInPlace();
  // --- autosave and recovery (docs/12_recovery.md) ------------------------
  // Unsaved work is written every few minutes to a recovery file of this
  // session; a session that did not end normally leaves it behind and the
  // next start offers it back. SBR_RECOVERY_DIR overrides the folder.
  static QString recoveryDir();
  struct Recoverable {
    QString file;          // the recovery model
    QString originalPath;  // the file it was being edited as ("" = untitled)
    QDateTime saved;
    std::optional<FileStamp> seen{};  // that file as the session last saw it
    bool replaced = false;            // not a crash: kept when an agent opened another file (docs/lanes/worksafe1.md)
    QString newer;                    // the newer version of the app that wrote the original
  };
  // Lane worksafe1: the works an agent's open put another document in place of (newest first), and back to the newest.
  static std::vector<Recoverable> replacedWorks();
  void returnToReplaced();
  // The question before an agent's open is given up after this long with nobody at the PC.
  void setAskSeconds(int seconds) { askSeconds_ = seconds; }
  // 名前を付けて保存, with the name as typed in the file window.
  bool saveAsTo(const QString& typed);
  // Recovery files of sessions that are no longer running (newest first).
  static std::vector<Recoverable> findRecoverable();
  static void discardRecovery(const Recoverable& r);
  // Opens it as unsaved changes to its original file (or untitled).
  bool recover(const Recoverable& r);
  // Startup: asks whether to recover what an earlier session left. `opened`: the file the app was started with: only that
  // file's work is asked about (what is left of others is said in the status bar).
  void offerRecovery(const QString& opened = {});
  bool autosaveNow();
  // What the autosave timer does: the same, written on a thread of its own.
  void autosaveInBackground();
  bool autosaving() const { return autosaving_; }
  QString recoveryFile() const { return recoveryFile_; }
  // Minutes between autosaves (0 = off) and backup generations kept on save.
  void setAutosaveMinutes(int minutes);
  int autosaveMinutes() const { return autosaveMinutes_; }
  void setBackupGenerations(int n) { backupGenerations_ = n; }
  // Ends the session the way a crash would (files stay, the lock goes): tests.
  void abandonSessionForTest();

  // Image underlay: lays the picture on the ground (10 m wide to start),
  // selects it and starts the scale tool for the two-point calibration.
  bool importUnderlay(const QString& path);

  // Materials (panel actions; also used by tests).
  MaterialsPanel* materialsPanel() const { return materialsPanel_; }
  PaintTool& paintTool() { return *paintTool_; }
  // Makes `id` the paint material and switches to the paint tool.
  void chooseMaterial(const std::string& id);
  std::optional<std::string> addPresetMaterial(int index);
  // The preset's picture to an existing material (id and assignments
  // kept); a picture of its own is replaced only when confirmed (or asked).
  bool applyPresetPicture(const std::string& id, int presetIndex, bool replaceOwn = false);
  // The selected faces (or else the selected objects) take `id`.
  bool applyMaterialToSelection(const std::string& id);
  // Gives the material the picture in `path` as its texture (embedded).
  bool setMaterialTexture(const std::string& id, const QString& path);
  // Architectural helpers behind the Tools menu (also used by tests).
  WallTool& wallTool() { return *wallTool_; }
  MemberTool& memberTool() { return *memberTool_; }
  StairTool& stairTool() { return *stairTool_; }
  // Tools > Member settings (section family, size search, anchor, role).
  // True when accepted (the settings taken).
  bool showMemberSettingsDialog();
  // The section of the selected members changed at once (one undo step),
  // chosen in the member settings dialog.
  void changeSelectedMembersSection();
  // Lane frameinputs (例題I 抜-2): the section of some pieces of a generated timber frame, kept as the frame's input
  // (inputs.member_sections) so a regeneration makes them again with it; previewed as the frame made again.
  void changeFrameMemberSections(const std::vector<doc::ObjectId>& pieces);
  // Tools > Members > steel / column / beam: the member tool with that
  // entry's own settings.
  void startMember(const std::string& entry);
  // A grid (docs/43): its lines' names and spacings edited in a table;
  // columns and beams placed on its crossings with the member tool's
  // column / beam settings. `grid`: the grid group.
  void showGridEditDialog(const doc::ObjectId& grid);
  void showGridMembersDialog(const doc::ObjectId& grid);
  // Work planes offered for the fixed view (docs/44): grid lines lying
  // across it (an elevation: those parallel to it), by name and offset.
  struct WorkPlaneChoice {
    QString name;
    double offset = 0.0;
  };
  std::vector<WorkPlaneChoice> workPlaneChoices() const;
  // Levels (docs/45): edited in a table (Tools menu); a horizontal guide
  // made a level of that name (one undo step, the guide taken away).
  void showLevelsEditDialog();
  bool guideToLevel(const doc::ObjectId& guide, const QString& name);
  // The grid a selection means: the grid itself, or a line inside it.
  std::optional<doc::ObjectId> selectedGrid() const;
  // The panel shown while the member tool is in use: the entries, what will
  // be drawn and a way to the settings (created on first use).
  QDockWidget* memberPanel() const { return memberPanel_; }
  SlabTool& slabTool() { return *slabTool_; }
  OpeningTool& openingTool() { return *openingTool_; }
  // Openings into the selected wall: the face picked (face selection) or the
  // object's largest vertical face.
  bool placeOpeningsOnSelection(int count, double width, double height, double sill,
                                std::optional<double> spacing = std::nullopt);
  // "1F=0, 2F=3000" (units allowed) -> attribute level on the selection
  // (everything when nothing is selected).
  bool assignLevelsFromText(const QString& text);
  // Aligns the selection on a world axis (0 x / 1 y / 2 z) to the first
  // selected object's min (-1) / centre (0) / max (1).
  bool alignSelection(int axis, int edge);
  // In a plan of a level, the storeys below are left out (docs/90 G-03); a view preference.
  bool hideBelowPlan_ = true;
  // Lane mcpgap1 (DisplayCommand.cpp): a storey of 「3D で 1 つの階だけ見せる」 (levels at one height are one), lowest first.
  struct Storey {
    std::vector<std::string> names, ids;
    double floor = 0;
    std::optional<double> ceiling;
  };
  std::vector<Storey> storeysToShow() const;
  void showStoreyAlone(const Storey* storey);  // null: all of them
  void setHideBelowPlan(bool on);
  std::string setDisplay(const std::string& args);  // set_display
  void showPlanAt(double elevation, const QString& name);
  // Opening `index` (1, 2, ... as in Modeler::openings) of a host.
  bool resizeOpening(const doc::ObjectId& host, int index, double width, double height);
  bool slopeOpening(const doc::ObjectId& host, int index, double left, double right);  // docs/lanes/slopewin1.md
  // One opening to `offset` from the wall's left end and `sill` above its bottom; removing one.
  bool placeOpening(const doc::ObjectId& host, int index, double offset, double sill);
  bool removeOpening(const doc::ObjectId& host, int index);
  // Door / window kind of opening `index` of `host` (fitting JSON, OpeningSymbols.h); one undo step.
  bool setOpeningFitting(const doc::ObjectId& host, int index, const QString& fitting);
  // docs/171: an opening's fitting registered as the fitting type `name` (and the opening given it).
  bool registerFittingType(const doc::ObjectId& host, int index, const QString& fitting, const QString& name);
  // A build-up for the selected walls (or `id` alone when it is not selected); one undo step.
  void tellLoads(const QString& note);  // lane guidefix1: what became of the loads entered when the build-up changed
  bool setWallTypeOfWalls(const doc::ObjectId& id, const std::string& type);

  // Imports a .3dm file; when it does not come through whole, asks before
  // taking what could be read.
  void import3dmFile(const QString& path);
  bool importDxfFile(const QString& path);
  // Jw_cad .jww (docs/50): asks before importing when some kinds are not read.
  bool importJwwFile(const QString& path);
  static QString describe3dmReport(const geom::Import3dmReport& report);

  bool fitBearingWalls();
 protected:
  void closeEvent(QCloseEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;  // lane uifuzz1
  bool eventFilter(QObject* watched, QEvent* event) override;
  void rememberRecentFile(const QString& path);
  void fillRecentFilesMenu(QMenu* menu);

 private:
  bool escapedIdle_ = false;  // lane uifuzz1: the last thing done was an Esc that found nothing (more) to give up
  std::pair<QString, int> rowShown_;  // lane uiwin5: the table and the row 「この場所を見る」 left from
  int scheduleTab_ = -1;  // docs/lanes/energy1.md: the tab showSchedulesDialog opens on (-1: the first)
  std::string elementBasis(const doc::ObjectId& id) const;
  std::map<doc::ObjectId, std::string> elementBases_;  // per object of elements_, when selected
  void buildUi();
  void buildMenus();
  Q_SIGNAL void fireReviewModelChanged();
  void onDocumentChanged();
  void refreshPanels();
  void updateTitle();
  bool maybeSave();
  void commitMeasurement();
  void showGridDialog();
  void buildArchitectureToolbar(QMenu* viewMenu);
  void showBarOptions();  // docs/lanes/uiwin4.md
  std::vector<QAction*> wallBarOptions_, openingBarOptions_, roofBarOptions_;
  // docs/lanes/compare8.md: the sizes of the roof / the opening selected, in the same place; and a number typed with a roof
  // selected is its pitch.
  bool keepingOpening(const doc::ObjectId& host, int index, const std::function<bool()>& change);
  void makeSizeBar(QToolBar* bar);
  void showSizeBar(bool selecting);
  std::optional<doc::ObjectId> selectedRoof() const;
  bool typedRoofPitch(const QString& text);
  std::vector<QAction*> roofSizeBar_, openingSizeBar_;
  doc::ObjectId sizeBarObject_;
  int sizeBarOpening_ = 0;
  bool pitchInBox_ = false;
  void showTimberFrameDialog(const QString& field = {});  // `field`: the field to open it at
  void showFoundationDialog();
  void showFoundationPadsDialog();
  void showFoundationMatDialog();
  void showFoundationDialogFor(bool pads, bool mat = false);
  void showFoundationSupportsDialog();
  void showFrameCheckPanel();
  void showStructureDiagnostics();
  void showMemberResults();  // lane structview1
  void showMemberSteps();    // lane structgui3: the same page at 「入れる順」
  void showOverlayPanel();  // lane visual1: 表示 › 重ねて見せる
  void showTakeOffDialog();
  void showWallQuantityDialog();
  void showWindLoadDialog();  // lane wind1 (WindLoadDialog.cpp): 令87条の風圧力
  void showWallBaysDialog();
  // Lane bearingwall (M-5): add_bearing_wall from the screen (BearingWallUi.cpp): previewed, then applied; a refusal is
  // told with its reasons and fixes. The dialog takes the selected wall or two columns.
  bool putBearingWall(const std::string& argsJson);
  bool putBearingWalls(const std::string& listJson);  // lane guidefix1: several places, one undo step
  // Lane gui2 (docs/453 §2.3): remove_bearing_wall through the AI bridge (previewed, then one undo step).
  bool removeBearingWall(const std::string& id);
  // Lane wallmove1 (BearingWallUi.cpp): the bearing walls the walls drawn no longer hold, each put on its wall (or taken out), shown
  // first and then done in one undo step: fit_bearing_walls. False: nothing to do, or given up.
  void showBearingWallDialog();
  // Lane wallframe (M-6): the timber frame from the walls drawn (WallFrameUi.cpp): generate_frame {from_walls}, the
  // frame there made again (replace, keeping hand edits), previewed then applied as one undo step.
  // Lane wallframe2: options (from_walls options as JSON) from the properties panel; none: those the frame was made with.
  bool makeFrameFromWalls(const QString& options = QString());
  // Lane layout1 (docs/lanes/layout1.md): ツール › 壁（間取り・角の留め） › 間取りから壁・開口・室を作る... (LayoutStoreyUi.cpp): layout_storey from a table of
  // rooms, previewed in blue (propose), applied as one undo step.
  void showLayoutStoreyDialog();
  // Lane fix1 (docs/lanes/fix1.md): 木造 › 直し案（構造の NG）... (StructureFixesUi.cpp): propose_structure_fixes, ticked ones
  // tried on a copy, shown in blue (propose), applied as one undo step.
  void showStructureFixesDialog();
  void clearSiteFitLight(bool always = true);  // false: only when the selection or the model is another than when it was lit
  std::vector<doc::ObjectId> siteFitLitFor_;
  std::uint64_t siteFitLitAt_ = 0;
  bool siteFitLit_ = false;  // what is lit at the place shown; put out by the next selection, edit or answer
  void showSiteFitPlace(const std::string& key);   // 「その場所を見る」
  // Lane uxwalk3 (ShowThingsUi.cpp): selected, lit through the walls and brought into view.
 public:  // (the tests)
  void showThings(const std::vector<doc::ObjectId>& ids, bool always);
 private:
  struct Lit {
    std::size_t lit = 0, shapes = 0;
  };
  Lit lightThings(const std::vector<doc::ObjectId>& ids, bool inTheWay = false);  // inTheWay: red, as 当たる (lane uifix3)
  QString leavePlan();
  QString bringIntoView(const std::vector<doc::ObjectId>& ids, bool always);
  // Lane uiwin5 (RowPlaces.cpp): from a row of a window's list to its thing, and back to the row.
  void lightShapes(const std::vector<std::pair<TopoDS_Shape, Quantity_Color>>& shapes);
  QString bringBoxIntoView(const Bnd_Box& box, bool always);
  void showRowPlace(const RowPlace& place);
  void showMarkedRow(const doc::ObjectId& host, const TopoDS_Shape& marker);  // a review panel's row: the view goes only when it is not seen
  QPushButton* addShowPlace(QDialog* dialog, QDialogButtonBox* buttons, QTabWidget* tabs = nullptr);
  void showOpeningInTheWay(const QString& target);
  void showPermitStage(int stage);  // 申請図の工程 at a stage (1-12), its first row still open
  void setUpSectionChip();
  void refreshSectionChip();
  QPushButton* sectionChip_ = nullptr;  // 「断面 … で切って表示中 ✕」
  void previewSiteFitFix(const std::string& key);  // lane sitefix1b (SiteFitFixUi.cpp): 工程 3 の「直す...」
  void editMaterialDialog(const std::string& id);  // "" = new material
  void startSession();
  void clearRecovery();
  AiReplacing beforeAiReplaces(const QString& opens, QString& why);
  void afterAiFiles();  // the window follows what an agent's file command did
  bool parkWork(QString& why);
  void showAutosaveDialog();
  void showWheelZoomDialog();
  void refreshConstraints();
  struct WorkGridUiHost workGridUiHost();  // C9-1 (docs/lanes/ux4.md): what the grid / work axis menus report to
  void showWallSettingsDialog();
  void showSlabSettingsDialog();
  void showOpeningSettingsDialog();
  void showRoofSettingsDialog();
  void closeRoofGaps(const doc::ObjectId& roof);  // lane blankwalk5
  void showRoofKind();                            // lane blankwalk5: the pictures of the roof tool on the bar
  void showElementTypesDialog();  // registered floor / roof types and their layers (docs/153)
  void showStairSettingsDialog();
  void showSchedulesDialog();
  // docs/lanes/energy1.md: the tables window on one table (17 外皮の入力表, 18 床面積の区分, ...).
  void showScheduleTab(int which);
  // docs/lanes/energy1.md (EnvelopeInputDialog.cpp): one row of table 17 / 18 taken in (true: something changed).
  bool editEnvelopeRow(int which, int row, QWidget* parent = nullptr);
  void setEnvelopeTableTips(QTableWidget* table, int which);
  void showAreaEvidence();
 public:
  // IFC for other BIM software (docs/90 G-13); what was written goes to the status bar.
  void exportIfcFile(const QString& path);
  // The tables read from the model (docs/104) as CSV: 0 doors and windows, 1 rooms, 2 areas.
  QString scheduleCsv(int table) const;
  // docs/367 (U1): the structural and material inputs the permit drawings use (tabs: 0 使用構造材料, 1 内装材の区分,
  // 2 基礎・地盤, 3 構造の仕様, 4 金物の製品, 5 防火の仕様 (docs/lanes/fire.md)), each tab changed one undo step.
  void showStructureInputsDialog(int tab = 0, const QString& focus = QString());  // `focus`: the field's object name (lane uxwalk3)
  // docs/lanes/uxreview2.md: the window a missing input is typed in (InputLinks.h's targets), opened over the one that names it.
  // The words why it could not be opened, else empty. "frame" is not opened here: the asking window closes first.
  QString openInputPlace(const QString& target);
  // Lane blankwalk1: the plain outlines closed on the ground (not under a kind, not the site's own): a site or a building drawn there.
  std::vector<doc::ObjectId> outlinesOnGround(const doc::ObjectId& within = {}) const;
  void showSiteBoundaryDialog();
  bool balconyWanted_ = false;  // lane blankwalk4: 「バルコニーを付ける」 waits for the wall (or its window) to be clicked
  void wantBalcony();
  void setRoofsType(const std::vector<doc::ObjectId>& ids, const QString& type);
  void floorFromWalls(const QString& level);
  bool roadSideWanted_ = false;  // 「道路・接道情報」 waits for the site's side to be clicked
  void showMemberCheckDialog();  // docs/lanes/member1.md
  void showJointCheckDialog();  // docs/lanes/structurecalc.md
  void showSillCheckDialog();  // docs/lanes/structurecalc.md (SillCheckDialog.cpp)
  void showPostCheckDialog();  // docs/lanes/structurecalc.md
  void showStructuralChecksDialog();  // docs/lanes/structurecalc.md
  void showFoundationPressureDialog();  // docs/lanes/structurecalc.md (FoundationPressureDialog.cpp)
  void showEaveCheckDialog();  // docs/lanes/structurecalc.md
  void showFoundationBeamDialog();  // docs/lanes/structurecalc.md (FoundationBeamDialog.cpp)
  void showBasementDialog();  // A4-4 (BasementDialog.cpp)
  void showGroundStressDialog();  // lane ground2 (GroundStressDialog.cpp)
  void showSiteOrdinanceDialog(const QString& part = {});  // docs/lanes/region2.md (SiteOrdinanceDialog.cpp)
  void showPermitChangesDialog();  // lane change1 (PermitChangesDialog.cpp)
  void showDistrictPlanDialog(const QString& part = {});   // lane district (DistrictPlanDialog.cpp)
  // docs/lanes/sash.md (SashDialog.cpp): a product for an opening; with no host, the product the opening tool places.
  void showSashDialog(const doc::ObjectId& host, int index);
  // The toolbar's 「サッシ製品」 menu: the person's usual products (QSettings sash/favourites, first the built-in
  // usual ones), カタログから選ぶ..., and letting the product go.
  void fillSashMenu(QMenu* menu);
  // The opening tool places this product (its size, the sill given) on every wall clicked.
  void useSashForOpenings(const std::string& choice, const QString& label, double sill);
  void showRoadZonesDialog();         // docs/lanes/height2.md (HeightTwoDialogs.cpp)
  void showShadowConditionsDialog();  // docs/lanes/height2.md (HeightTwoDialogs.cpp)
  // docs/367 (U1): the device tool with that kind (doc::Modeler::deviceKinds); a cooking appliance asks for its kind and
  // heat output (its note) first, unless `note` gives it.
  void chooseDevice(const std::string& kind, const std::string& note = {});
  bool saveScheduleCsv(int table, const QString& path);
  // The table on a sheet of its own, as PDF, DXF or JWW by the path's extension (docs/113).
  bool saveScheduleDrawing(int table, const QString& path);
  // Every drawing with sheet numbers in one PDF (docs/125); the sheets written, 0 when refused.
  // Lane base522 (docs/406 その 48, VicinityAsk.cpp): whether 国土地理院's tiles may be fetched for this file: the answer given, else
  // asked now (`again`: pressed for the map itself, asked though it was declined before). An AI's own command never asks.
  // (Lane base523: a yes holds for the place it was given for; nothing once the site is another.)
  std::optional<bool> mapTilesAnswer() const;  // for the model's own place now
  std::optional<bool> mapTilesAnswer(const doc::VicinityMap& map) const;
  bool askForMapTiles(const doc::VicinityMap& map, bool again, QWidget* over = nullptr);
  int saveDrawingSet(const QString& path, bool tablesWithPlan = false, bool combineViews = false);
  // docs/133: the other openings of this one's mark made like it.
  bool matchOpeningType(const doc::ObjectId& host, int index);
  QString lastIfcSummary() const { return lastIfcSummary_; }
  QStringList lastIfcNotes() const { return lastIfcNotes_; }
 private:
  QString lastIfcSummary_;
  QStringList lastIfcNotes_;
  // Every room with its areas as the walls are now (docs/90 G-07).
  void showRoomsDialog();
  void showOpeningsDialog();
  void showLevelsDialog();
  void newDocument();
  void open();
  bool save();
  bool saveAs();
  void importFile();
  void tellReadTrouble();  // lane base522
  std::string readTroubleTold_;
  void exportFile();
  void importStepFile(const QString& path);
  void importDrawingFile(const QString& path);
  void configureDwgConverter();
  void exportStepFile(const QString& path);
  void exportStl(const QString& path);
  void exportGeometry(const QString& path, GeometryFormat format);
  void importColladaFile(const QString& path);
  void exportColladaFile(const QString& path);
  void importSkpFile(const QString& path);
  void exportSkpFile(const QString& path);
  void syncSkpFile();
  DoorSwingTool& doorSwingTool() { return *doorSwingTool_; }
 public:
  bool exportGltfFile(const QString& path);  // docs/85_gltf_export (public for checks)
 private:
  void export3dmFile(const QString& path);
  void deleteSelection();
  // Faces / edges of some object picked without the whole object.
  bool partOfObjectsSelected() const;
  void selectAll();
  void groupSelection();
  void ungroupSelection();
  void makeComponent();
  void explodeSelection();
  void booleanSelection(doc::BooleanKind kind);
  bool report(const Status& status);
  QString elementSummary() const;
  void undo();
  void redo();
  void buildAiBridge();
  void showChatGptConnection();
  void syncEditContext();
  void refreshScenes();
  // Lane uifix3: the scenes' bar only while there is a scene, and never while a button is held in the 3D (it would move under it).
  void showScenesBar();
  void refreshTags();
  void sceneMenu(int index, const QPoint& globalPos);

  struct CombinedHeightDraft;
  std::unique_ptr<CombinedHeightDraft> combinedHeightDraft_;
  doc::Modeler modeler_;
  Viewport* viewport_ = nullptr;
  PropertiesPanel* panel_ = nullptr;
  MaterialsPanel* materialsPanel_ = nullptr;
  QDockWidget* materialsDock_ = nullptr;
  RightColumn* rightColumn_ = nullptr;  // lane uilayout1
  FieldEscape* fields_ = nullptr;       // lane panelfix1
  PermitWorkflowPanel* permitWorkflow_ = nullptr;
  QTimer* autosaveTimer_ = nullptr;
  std::unique_ptr<QLockFile> sessionLock_;
  QString recoveryFile_;
  std::uint64_t autosavedSequence_ = 0;
  // Timed autosaves write a copy of the document on a thread of their own
  // (seconds for a large model froze the window every few minutes), to a
  // part file put in place afterwards unless the recovery file was dropped
  // meanwhile (saved, closed: the generation changed).
  std::thread autosaveThread_;
  bool autosaving_ = false;
  int recoveryGeneration_ = 0;
  std::optional<Recoverable> parked_;  // kept before an agent's open that is under way
  long long replacementsSeen_ = 0;
  struct MapTilesAnswer {
    bool yes = false;
    double lat = 0, lon = 0;  // the place asked about
  };
  void keepMapTilesAnswer(const MapTilesAnswer& answer);
  std::optional<MapTilesAnswer> untitledTiles_;  // lane base522: the answer about the map's tiles while the model has no file
  int askSeconds_ = 120;
  QAction* replacedAction_ = nullptr;
  int autosaveMinutes_ = 5;
  int backupGenerations_ = 3;
  StatusGuide* status_ = nullptr;
  QLabel* measurementLabel_ = nullptr;
  // The unit of the value in the box, shown beside it (not in the box, so
  // typing never has to work around it).
  QLabel* measurementUnit_ = nullptr;
  // The box shows a value the program put there (not typed): the first key
  // typed replaces it whole, wherever the cursor is.
  bool measurementFresh_ = false;
  QLabel* constraintLabel_ = nullptr;
  // Lane gui2 (docs/453 §2.3, WallFrameUi.cpp): the status bar's 「⚠ 架構が壁と合っていません」 (a frame made from walls
  // the walls no longer match; frame_from_walls' stale), checked a moment after an edit; pressed: made again.
  QPushButton* wallFrameStaleChip_ = nullptr;
  QTimer* wallFrameStaleTimer_ = nullptr;
  void setUpWallFrameStaleChip();
  // Lane guide2 (OpeningFollowUi.cpp): the frame that went along with an opening, what could not and why, and its checks.
  void setUpFrameFollowChip();
  void frameFollowed();
  void frameChecksRead();
  void fillFrameFollowChip();
  QPushButton* frameFollowChip_ = nullptr;
  QTimer* frameFollowTimer_ = nullptr;
  long long frameFollowRevision_ = 0;
  QString frameFollowSaid_;
  std::vector<doc::Modeler::FrameFollowed> frameFollowLast_;
  std::optional<doc::EditEffects> frameFollowEffects_;
  std::future<doc::EditEffects> frameFollowJob_;
  std::shared_ptr<std::atomic<bool>> frameFollowStop_;
  std::shared_ptr<const doc::Document> frameFollowCopy_;
  void stopFrameChecks();
  void checkWallFrameStale();
  // Lane roofux1fix: the same for a frame whose roof changed since it was made (check_frame MOD-03).
  QPushButton* roofFrameStaleChip_ = nullptr;
  void checkRoofFrameStale();
  void remakeFrameOffRoof();
  // docs/lanes/uiwin1.md: a roof changed in the properties takes the frame under it along (one undo step), when nothing of the
  // frame was changed by hand and it matched the house before.
  bool frameCanFollowRoof() const;
  void followRoofWithFrame();
  // Lane wallmove1: bearing walls (筋かい・面材) with no wall drawn under them any more.
  QPushButton* bearingWallsOffChip_ = nullptr;
  void checkBearingWallsOff();
  void showWallsAndWhatIsOff();  // docs/lanes/uiwin2.md
  // Lane sameid1: sills more than the foundation made from picked ones has (WallFrameUi.cpp).
  QPushButton* foundationSillsChip_ = nullptr;
  void checkFoundationSills();
  bool addSillsToFoundation(const std::string& foundation);  // previewed; false: nothing to add
  QLabel* contextLabel_ = nullptr;
  QLineEdit* measurement_ = nullptr;
  bool userTyping_ = false;
  // Lane modeltools1 (docs/lanes/modeltools1.md): the number being typed, by the cursor; what is being drawn taken back a
  // point (Ctrl+Z), or dropped whole; the menu of a right click while drawing.
  void showTyped();
  void showUndoState();
  bool drawingShown_ = false;  // the undo action speaks of the drawing under way
  bool takeBackInput();
  void dropInput();
  QMenu* buildDrawingMenu();
  // What the box showed when it was last written by the program (or its value was used): another text there was put in by
  // a person or the AI (ui_set), also when no key was pressed.
  QString shownValue_;

  std::unique_ptr<SelectTool> selectTool_;
  std::unique_ptr<LineTool> lineTool_;
  std::unique_ptr<RectangleTool> rectangleTool_;
  std::unique_ptr<PushPullTool> pushPullTool_;
  std::unique_ptr<MoveTool> moveTool_;
  std::unique_ptr<RotateTool> rotateTool_;
  std::unique_ptr<OffsetTool> offsetTool_;
  std::unique_ptr<CurveTool> curveTool_;
  std::unique_ptr<RevolveTool> revolveTool_;
  std::unique_ptr<MeasureTool> measureTool_;
  std::unique_ptr<SiteNorthTool> siteNorthTool_;
  std::unique_ptr<class WorkAxisTool> workAxisTool_;  // C9-1 段4 (docs/lanes/ux4.md)
  std::unique_ptr<ProtractorTool> protractorTool_;
  std::unique_ptr<PasteTool> pasteTool_;
  std::unique_ptr<PolygonTool> polygonTool_;
  std::unique_ptr<RotatedRectangleTool> rotatedRectangleTool_;
  std::unique_ptr<ScaleTool> scaleTool_;
  std::unique_ptr<ComponentAxesTool> componentAxesTool_;
  std::unique_ptr<WallTool> wallTool_;
  std::unique_ptr<MemberTool> memberTool_;
  std::unique_ptr<SlabTool> slabTool_;
  std::unique_ptr<OpeningTool> openingTool_;
  std::unique_ptr<DoorSwingTool> doorSwingTool_;  // docs/188
  SourceMemory* sources_ = nullptr;  // lane trialwalk2: the papers named since the file was opened (a child of this window)
  doc::Modeler::Clipboard clipboard_;
  // An opening copied with Ctrl+C (docs/126): Ctrl+V pastes it into a wall where clicked.
  std::optional<PasteTool::CopiedOpening> copiedOpening_;
  // Recipes are checked on a thread of their own after opening a file (a
  // wall with many openings took seconds, which froze the window).
  std::thread verifyThread_;
  std::shared_ptr<std::atomic<bool>> verifyCancel_;
  bool verifying_ = false;
  QStringList recipeWarnings_;
  void startRecipeVerification();
  bool leaveSectionCut();  // docs/lanes/uiwin1.md: a file opened is not shown cut; whether it was
  void showOpened(bool inSlices = false);  // its own camera, or all of it when that leaves a part out
  void stopRecipeVerification();
  // Elements picked (their owners become the object selection), without
  // refreshing the panels.
  void takeElements(const std::vector<ElementRef>& elements);
  // A preset's picture embedded in the document, as a material texture.
  Result<doc::MaterialTexture> presetTexture(int index);
  std::unique_ptr<CircleTool> circleTool_;
  std::unique_ptr<PaintTool> paintTool_;
  std::unique_ptr<EraserTool> eraserTool_;
  std::unique_ptr<ArcTool> arcTool_;
  std::unique_ptr<DimensionTool> dimensionTool_;
  std::unique_ptr<TextTool> textTool_;
  std::unique_ptr<RoomTool> roomTool_;
  std::unique_ptr<DeviceTool> deviceTool_;  // docs/367
  std::unique_ptr<FixtureTool> fixtureTool_;  // docs/lanes/fixtures.md
  std::unique_ptr<class FurnishingTool> furnishingTool_;  // docs/lanes/furniture1.md
  std::unique_ptr<class FenceTool> fenceTool_;  // lane smallfix6 (FenceTool.h)
  std::unique_ptr<class ExteriorTool> exteriorTool_;  // lane exterior3 (ExteriorTool.h)
  std::unique_ptr<class PipeRunTool> pipeRunTool_;  // lane mep1 段 2 (PipeRunTool.h)
  std::unique_ptr<class PileTool> pileTool_;  // lane pile3 (PileTool.h)
  std::unique_ptr<class LightTool> lightTool_;  // lane light1 (LightTool.h)
  std::unique_ptr<class EdgePointTool> edgePointTool_;  // lane trimedit (TrimTools.h)
  std::unique_ptr<class TrimTool> trimTool_;            // lane trimedit
  std::unique_ptr<class MirrorTool> mirrorTool_;  // lane mirror (MirrorTools.h)
  std::unique_ptr<class ArrayTool> arrayTool_;    // lane mirror
  std::unique_ptr<class StretchTool> stretchTool_;  // lane stretch (StretchTools.h)
  std::unique_ptr<RoofTool> roofTool_;
  std::unique_ptr<StairTool> stairTool_;
  std::unique_ptr<SectionTool> sectionTool_;
  std::unique_ptr<FollowMeTool> followMeTool_;
  std::unique_ptr<SurfaceTool> sweep2Tool_, edgeSurfaceTool_, patchTool_, filletTool_, chamferTool_, shellTool_;
  Tool* active_ = nullptr;
  QActionGroup* toolGroup_ = nullptr;
  QAction* toolActions_[static_cast<int>(ToolId::Count)] = {};
  QAction* undoAction_ = nullptr;
  QAction* redoAction_ = nullptr;
  QAction* focusOnDoubleClick_ = nullptr;
  QAction* perspectiveAction_ = nullptr;

  std::vector<doc::ObjectId> selection_;
  std::vector<ElementRef> elements_;
  QString currentPath_;
  QString lastError_;
  int errorsTold_ = 0;                                // lane base523: how many times reportError spoke (ui_windows)
  QElapsedTimer errorShown_;  // docs/lanes/uxreview1.md: the error in the status bar, since when
  // Lane nobori2: the construction overrides (the 登り梁's mark letters) the timber frame dialog changed, set in the
  // same proposal as the frame (one undo step); empty: none.
  std::string frameOverrides_;
  // Lane smallfix10: the frame dialog's 「レベルも合わせて動かす」: its previews pass generate_frame move_levels.
  bool frameMoveLevels_ = false;
  bool refreshPending_ = false;
  HelpWindow* help_ = nullptr;
  long long loggedRevision_ = -1;  // last edit written to the crash log
  std::size_t shownRecutRoofs_ = 0;   // C1-1: the last "roof cut again" notice shown
  std::size_t shownEditedWalls_ = 0;  // docs/90 G-10: the last "no longer a wall" notice shown

  std::unique_ptr<AiBridge> aiBridge_;
  std::shared_ptr<SnapSwitches> snaps_;  // lane snaps (docs/lanes/snaps.md): the status bar's スナップ
  QAction* aiAction_ = nullptr;
  QLabel* aiLabel_ = nullptr;
  QTabBar* sceneBar_ = nullptr;
  struct Proposal {
    std::string commandsJson;
    long long revision = 0;
    std::string state;  // pending / applied / rejected / failed
    std::string error;
    std::string changesJson;  // the change set shown to the user
    bool byPerson = false;    // docs/lanes/uxreview1.md: from a window of the program, not the AI
  };
  std::optional<Proposal> proposal_;
  QWidget* proposalBar_ = nullptr;
  Handle(geom::CancellableProgress) progress_;
  QLabel* proposalLabel_ = nullptr;
  QString transient_, beforeTransient_;  // lane guidefix1: a passing word, and what it stands in front of
  bool personAsks_ = false;  // docs/lanes/uxreview1.md: a window of the program proposes (not the AI): the words say so
  QListWidget* tagList_ = nullptr;
  QAction* sectionVisibleAction_ = nullptr;
  QAction* sectionPlanesAction_ = nullptr;
  QAction* sectionFillAction_ = nullptr;
  QDockWidget* sectionDock_ = nullptr;
  QDockWidget* memberPanel_ = nullptr;
  FrameCheckPanel* frameCheckPanel_ = nullptr;
  StructureDiagnosticsPanel* structurePanel_ = nullptr;
  OverlayPanel* overlayPanel_ = nullptr;  // lane visual1
  QLabel* memberSummary_ = nullptr;
  void showMemberPanel();
  void refreshMemberPanel();
  bool hadSections_ = false;
};

}  // namespace sbr::app
