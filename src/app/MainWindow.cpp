#include "sbr/InputGuard.h"  // lane importfuzz1
#include "sbr/ReadWorker.h"  // lane base522
#include "OpeningGrips.h"
#include "ScreenInputs.h"
#include "UndoStep.h"
#include "NumberFields.h"  // lane persona1b (G-06)
#include "LeftJobs.h"
#include "DialogButtons.h"
#include "WindowFit.h"  // lane persona1b
#include "PanelDock.h"
#include "RightColumn.h"  // lane uilayout1
#include "RowPlaces.h"  // lane uiwin5
#include "SiteInputDialogs.h"  // lane persona1b
#include "SourceMemory.h"  // lane trialwalk2
#include "TakeOffDialog.h"
#include "EnergyWebClient.h"  // docs/lanes/energy4.md
#include "WallLineDialog.h"  // docs/lanes/structurecalc.md
#include "WallQuantityDialog.h"
#include "FloorDiaphragmDialog.h"  // lane floor1
#include "WindowsAhead.h"  // lane guispeed1
#include "WorkedAhead.h"
#include "WallBaysDialog.h"
#include "FoundationSupportsDialog.h"
#include "SeismicLoadDialog.h"  // lane seismic1
#include "SelectionUi.h"  // lane smalltools (docs/lanes/smalltools.md)
#include "FrameCheckPanel.h"
#include "MemberResultsView.h"
#include "StructureDiagnosticsPanel.h"
#include "OverlayPanel.h"  // lane visual1
#include "MainWindow.h"
#include "SavePath.h"
#include "MeaningColors.h"
#include "StepNames.h"  // lane gui3
#include "sbr/ConstructionFrame.h"  // lane frameinputs
#include "sbr/FittingExtras.h"  // lane detailfix1
#include "sbr/FrameJoints.h"  // lane frame238 (B)
#include "sbr/doc/StairWork.h"  // lane stairrail1
#include "sbr/doc/EarthFloor.h"  // lane housefix2
#include "sbr/doc/SashCatalog.h"
#include "sbr/doc/SheetAgreement.h"  // lane energyfix
#include "sbr/doc/Loads.h"  // lane guidefix1
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"  // docs/lanes/regionhiro.md
#include "sbr/doc/EnergyHouseHistory.h"  // docs/lanes/energy6.md
#include "sbr/doc/EnvelopeInputs.h"  // docs/lanes/energy1.md
#include "sbr/doc/EnvelopePerformance.h"  // docs/lanes/energy2b.md
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/IfcExport.h"
#include "sbr/WallTypes.h"
#include "sbr/OpeningSymbols.h"
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <QCryptographicHash>
#include <QTabWidget>
#include "sbr/doc/Schedules.h"
#include "sbr/doc/StructuralReport.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/JoineryElevations.h"  // lane refcompare5
#include "sbr/doc/OtherLaws.h"  // lane otherlaw1
#include "sbr/doc/Fixtures.h"  // docs/lanes/fixtures.md
#include "FurnishingTool.h"  // docs/lanes/furniture1.md
#include "sbr/doc/CeilingPlan.h"  // lane ceiling1
#include "sbr/doc/Mep.h"  // docs/lanes/mep1.md
#include "sbr/doc/FireSpread.h"
#include "sbr/KernelError.h"
#include "DrawingExport.h"
#include "SheetLayoutDialog.h"  // lane f6
#include "UiDriver.h"
#include "VicinityMapFetcher.h"
#include "VicinityMapPreview.h"
#include "PermitWorkflowPanel.h"
#include "PermitForms.h"
#include "sbr/doc/PermitApplication.h"  // lane mcpaudit1
#include "PermitSubmission.h"
#include "CrashLog.h"
#include "HelpWindow.h"
#include "SunDialog.h"
#include "DwgConverter.h"
#include "ToolPalette.h"
#include "Branding.h"
#include "ElidedLabel.h"  // docs/lanes/uxreview1.md
#include "StatusGuide.h"  // docs/lanes/uifix3.md
#include "ProposalWords.h"
#include "StatusBarStyle.h"  // C9-1 段1 (docs/lanes/ux4.md)
#include "WorkGridUi.h"      // C9-1 段2 (docs/lanes/ux4.md)
#include "SnapUi.h"  // lane snaps (docs/lanes/snaps.md)
#include "JoinerySpecDialog.h"  // lane refcompare5
#include "DetailInputsDialog.h"  // lane partdetail2
#include "WorkAxisTool.h"    // C9-1 段4 (docs/lanes/ux4.md)
#include "FenceTool.h"       // lane smallfix6
#include "ExteriorTool.h"    // lane exterior3
#include "sbr/doc/ExteriorDevices.h"
#include "PipeRunTool.h"     // lane mep1 段 2
#include "LightTool.h"       // lane light1
#include "PileTool.h"        // lane pile3
#include "TrimTools.h"       // lane trimedit
#include "MirrorTools.h"      // lane mirror
#include "StretchTools.h"     // lane stretch
#include <QDateTime>
#include <QTemporaryDir>

#include <filesystem>
#include <numeric>
#include <algorithm>
#include <filesystem>
#include <unordered_set>
#include <cstdint>
#include <map>

#include <Standard_Failure.hxx>
#include <BRepBuilderAPI_Copy.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <QAction>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QPair>
#include <QUrl>
#include <QSettings>
#include <QDate>
#include <cmath>
#include <filesystem>
#include <QImage>
#include <QImageReader>

#include <Standard_Version.hxx>
#include <QFile>
#include <QSaveFile>
#include <QLocale>
#include <QStandardPaths>
#include <QUuid>
#include <QRegularExpression>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QColorDialog>
#include <QDockWidget>
#include <QFileDialog>
#include <QDialog>
#include <QCheckBox>
#include <QGroupBox>
#include <QElapsedTimer>
#include <QDialogButtonBox>
#include <QHash>
#include <QTranslator>
#include <QFileInfo>
#include <QFormLayout>
#include <QFont>
#include <QLabel>
#include <QMouseEvent>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QInputDialog>
#include <QProgressDialog>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QListWidget>
#include <QPointer>
#include <QPushButton>
#include <QMenu>
#include <QSet>
#include <QStatusBar>
#include <QTabBar>
#include <QToolButton>
#include <QTimer>
#include <QKeyEvent>
#include <QKeySequence>
#include <QAbstractButton>
#include <QToolBar>
#include <QPainter>
#include <QScrollArea>
#include <QGridLayout>

#include <BRep_Builder.hxx>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QPlainTextEdit>
#include <QTableWidget>
#include <QHeaderView>
#include <TopExp_Explorer.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Compound.hxx>
#include <limits>
#include <nlohmann/json.hpp>

#include "AiBridge.h"
#include "McpHttpServer.h"
#include "InputLinks.h"
#include "Messages.h"
#include "ProgressDialog.h"
#include "WheelZoom.h"
#include "Cursors.h"
#include "MaterialEditor.h"
#include "MaterialsPanel.h"
#include "FieldEscape.h"
#include "PropertiesPanel.h"
#include "Viewport.h"
#include "sbr/Units.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/SubmissionControl.h"  // lane oneanswer1
#include "sbr/doc/SubmissionSet.h"  // lane submitset
#include "sbr/doc/VentOutlets.h"  // lane drawpolish1
#include "sbr/doc/DrawingStyle.h"  // lane submitset (F-20)
#include "sbr/doc/OpeningTop.h"  // docs/lanes/slopewin1.md
#include "sbr/doc/WallCore.h"  // lane mcpgap1
#include "sbr/geom/FaceRef.h"
#include "sbr/geom/Measure.h"

namespace sbr::app {
namespace {
std::string utf8(const QString& s) { return s.toUtf8().toStdString(); }

// docs/lanes/smallrules.md: the standard buttons of QDialogButtonBox / QMessageBox (Cancel, Close, ...) in Japanese for
// the whole app, without Qt's translation files: Qt asks the installed translators for them (QPlatformTheme). "OK"
// stays "OK". The UI driver still finds them by their English names too (ui_click "Cancel" / "Discard").
class StandardButtonsJa : public QTranslator {
 public:
  using QTranslator::QTranslator;
  bool isEmpty() const override { return false; }
  QString translate(const char* context, const char* source, const char* disambiguation = nullptr, int n = -1) const override {
    Q_UNUSED(disambiguation);
    Q_UNUSED(n);
    if (!context || !source || (qstrcmp(context, "QPlatformTheme") != 0 && qstrcmp(context, "QDialogButtonBox") != 0)) return {};
    static const QHash<QByteArray, QString> words = {
        {"Save", QStringLiteral("保存")},           {"Save All", QStringLiteral("すべて保存")},
        {"Open", QStringLiteral("開く")},           {"&Yes", QStringLiteral("はい(&Y)")},
        {"Yes to &All", QStringLiteral("すべてはい(&A)")}, {"&No", QStringLiteral("いいえ(&N)")},
        {"N&o to All", QStringLiteral("すべていいえ(&O)")}, {"Abort", QStringLiteral("中止")},
        {"Retry", QStringLiteral("再試行")},        {"Ignore", QStringLiteral("無視")},
        {"Close", QStringLiteral("閉じる")},        {"Cancel", QStringLiteral("キャンセル")},
        {"Discard", QStringLiteral("破棄")},        {"Don't Save", QStringLiteral("保存しない")},
        {"Close without Saving", QStringLiteral("保存せずに閉じる")}, {"Help", QStringLiteral("ヘルプ")},
        {"Apply", QStringLiteral("適用")},          {"Reset", QStringLiteral("リセット")},
        {"Restore Defaults", QStringLiteral("既定値に戻す")}};
    return words.value(QByteArray(source));
  }
};

enum class ExchangeType { Step, Stl, Dxf, Dwg, Jww, Iges, Brep, Rhino, Collada, Skp, Gltf, Ifc, Image };
struct ExchangeFormat {
  ExchangeType type;
  QString filter;
  QStringList extensions;
};
std::vector<ExchangeFormat> exchangeFormats(bool importing) {
  auto text=[](const char* source){return QCoreApplication::translate("MainWindow",source);};
  std::vector<ExchangeFormat> formats{{ExchangeType::Step,text("STEP ファイル (*.step *.stp)"),{"step","stp"}}};
  if(importing) {
    formats.push_back({ExchangeType::Dxf,text("DXF 2D図面 (*.dxf)"),{"dxf"}});
    formats.push_back({ExchangeType::Dwg,text("DWG 2D図面 (*.dwg)"),{"dwg"}});
    formats.push_back({ExchangeType::Jww,text("Jw_cad 2D図面 (*.jww)"),{"jww"}});
  } else formats.push_back({ExchangeType::Stl,text("STL ファイル (*.stl)"),{"stl"}});
  formats.push_back({ExchangeType::Iges,text("IGES ファイル (*.igs *.iges)"),{"igs","iges"}});
  formats.push_back({ExchangeType::Brep,text("BREP ファイル (*.brep *.brp)"),{"brep","brp"}});
  formats.push_back({ExchangeType::Rhino,text("Rhino 3DM ファイル (*.3dm)"),{"3dm"}});
  formats.push_back({ExchangeType::Collada,text("COLLADA・SketchUp 用 (*.dae)"),{"dae"}});
  // docs/181: only where the SketchUp SDK is on this PC.
  if(geom::skpAvailable()) formats.push_back({ExchangeType::Skp,text("SketchUp (*.skp)"),{"skp"}});
  // Renderers (docs/85_gltf_export): export only.
  if(!importing) formats.push_back({ExchangeType::Gltf,text("glTF・レンダリング用（Blender・Twinmotion・UE） (*.glb *.gltf)"),{"glb","gltf"}});
  if(!importing) formats.push_back({ExchangeType::Ifc,text("IFC・ほかの BIM 用（階・壁・開口・床・屋根・柱梁・室） (*.ifc)"),{"ifc"}});
  formats.push_back(importing?ExchangeFormat{ExchangeType::Image,text("画像・下敷き (*.png *.jpg *.jpeg *.bmp *.gif)"),{"png","jpg","jpeg","bmp","gif"}}:
                             ExchangeFormat{ExchangeType::Image,text("PNG 画像 (*.png)"),{"png"}});
  return formats;
}

}  // namespace

struct MainWindow::CombinedHeightDraft {
  struct SiteContext {
    doc::SiteBoundary site;
    std::vector<std::array<double, 3>> vertices;
    std::optional<doc::SiteNorth> north;
    std::optional<double> groundZ;
    std::string zone, district, source;
    bool operator==(const SiteContext& other) const {
      return site == other.site && vertices == other.vertices && north == other.north &&
             groundZ == other.groundZ && zone == other.zone && district == other.district && source == other.source;
    }
  };

  SiteContext context;
  doc::HeightLimitStudy study;
  std::uint64_t sequence;
  std::optional<doc::HeightLimitEvidence> evidence = std::nullopt;
};

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  keepDialogsOnScreen();  // lane uxreview2
  // Lane importfuzz1: as many points as the door lets in, four bytes each (Qt's own 256 MB stop short of a scanned A1 sheet).
  QImageReader::setAllocationLimit(static_cast<int>(kMostPicturePoints * 4 / (1 << 20)) + 1);
  // docs/lanes/smallrules.md: the standard buttons in Japanese, once for the app (before any dialog is made).
  if (qApp && !qApp->property("sbrStandardButtonsJa").toBool()) {
    qApp->installTranslator(new StandardButtonsJa(qApp));
    qApp->setProperty("sbrStandardButtonsJa", true);
  }
  selectTool_ = std::make_unique<SelectTool>(*this);
  lineTool_ = std::make_unique<LineTool>(*this);
  rectangleTool_ = std::make_unique<RectangleTool>(*this);
  pushPullTool_ = std::make_unique<PushPullTool>(*this);
  moveTool_ = std::make_unique<MoveTool>(*this);
  rotateTool_ = std::make_unique<RotateTool>(*this);
  offsetTool_ = std::make_unique<OffsetTool>(*this);
  curveTool_ = std::make_unique<CurveTool>(*this);
  revolveTool_ = std::make_unique<RevolveTool>(*this);
  measureTool_ = std::make_unique<MeasureTool>(*this);
  siteNorthTool_ = std::make_unique<SiteNorthTool>(*this);
  workAxisTool_ = std::make_unique<WorkAxisTool>(*this);  // C9-1 段4 (docs/lanes/ux4.md)
  fenceTool_ = std::make_unique<FenceTool>(*this);  // lane smallfix6: the 塀 drawn on the site, then its window
  fenceTool_->setOnDrawn([this](const std::vector<std::pair<double, double>>& line) {
    showSiteFenceDialog({line});
    refreshPanels();
  });
  exteriorTool_ = std::make_unique<ExteriorTool>(*this);  // lane exterior3
  pileTool_ = std::make_unique<PileTool>(*this);  // lane pile3 (docs/lanes/pile3.md)
  pipeRunTool_ = std::make_unique<PipeRunTool>(*this);  // lane mep1 段 2
  lightTool_ = std::make_unique<LightTool>(*this);  // lane light1 (docs/lanes/light1.md)
  edgePointTool_ = std::make_unique<EdgePointTool>(*this);  // lane trimedit
  trimTool_ = std::make_unique<TrimTool>(*this);            // lane trimedit
  mirrorTool_ = std::make_unique<MirrorTool>(*this);  // lane mirror
  arrayTool_ = std::make_unique<ArrayTool>(*this);    // lane mirror
  stretchTool_ = std::make_unique<StretchTool>(*this);  // lane stretch
  protractorTool_ = std::make_unique<ProtractorTool>(*this);
  pasteTool_ = std::make_unique<PasteTool>(*this);
  polygonTool_ = std::make_unique<PolygonTool>(*this);
  rotatedRectangleTool_ = std::make_unique<RotatedRectangleTool>(*this);
  scaleTool_ = std::make_unique<ScaleTool>(*this);
  componentAxesTool_ = std::make_unique<ComponentAxesTool>(*this);
  wallTool_ = std::make_unique<WallTool>(*this);
  memberTool_ = std::make_unique<MemberTool>(*this);
  slabTool_ = std::make_unique<SlabTool>(*this);
  openingTool_ = std::make_unique<OpeningTool>(*this);
  doorSwingTool_ = std::make_unique<DoorSwingTool>(*this);
  pasteTool_->setClipboard(&clipboard_);
  pasteTool_->setOnPlaced([this](const std::vector<doc::ObjectId>&) {
    // Leave the paste tool after the current event has been handled.
    QTimer::singleShot(0, this, [this] {
      if (active_ == pasteTool_.get()) activateTool(ToolId::Select);
    });
  });
  circleTool_ = std::make_unique<CircleTool>(*this);
  paintTool_ = std::make_unique<PaintTool>(*this);
  eraserTool_ = std::make_unique<EraserTool>(*this);
  arcTool_ = std::make_unique<ArcTool>(*this);
  dimensionTool_ = std::make_unique<DimensionTool>(*this);
  textTool_ = std::make_unique<TextTool>(*this);
  roomTool_ = std::make_unique<RoomTool>(*this);
  deviceTool_ = std::make_unique<DeviceTool>(*this);  // docs/367
  fixtureTool_ = std::make_unique<FixtureTool>(*this);  // docs/lanes/fixtures.md
  furnishingTool_ = std::make_unique<FurnishingTool>(*this);  // docs/lanes/furniture1.md
  roofTool_ = std::make_unique<RoofTool>(*this);
  stairTool_ = std::make_unique<StairTool>(*this);
  sectionTool_ = std::make_unique<SectionTool>(*this);
  sectionTool_->setOnPlaced([this] {
    QTimer::singleShot(0, this, [this] { if (active_ == sectionTool_.get()) activateTool(ToolId::Select); });
  });
  followMeTool_ = std::make_unique<FollowMeTool>(*this);
  sweep2Tool_ = std::make_unique<SurfaceTool>(*this, SurfaceTool::Kind::Sweep2);
  edgeSurfaceTool_ = std::make_unique<SurfaceTool>(*this, SurfaceTool::Kind::EdgeSurface);
  patchTool_ = std::make_unique<SurfaceTool>(*this, SurfaceTool::Kind::Patch);
  filletTool_ = std::make_unique<SurfaceTool>(*this, SurfaceTool::Kind::Fillet);
  chamferTool_ = std::make_unique<SurfaceTool>(*this, SurfaceTool::Kind::Chamfer);
  shellTool_ = std::make_unique<SurfaceTool>(*this, SurfaceTool::Kind::Shell);

  buildUi();
  // Long Booleans / push-pulls show a cancellable progress dialog.
  progress_ = new GuiProgress(this);
  geom::setProgressIndicator(progress_);
  buildAiBridge();
  buildMenus();
  modeler_.document().addListener([this] { onDocumentChanged(); });
  activateTool(ToolId::Rectangle);
  if (QSettings().value(QStringLiteral("ai/bridgeEnabled"), false).toBool()) aiAction_->setChecked(true);
  refreshPanels();
  updateTitle();
  startSession();
}

namespace {
// base513: where the pictures and drawing sets answered over MCP are written: a folder of this app alone. Two apps at
// work at once (or two books of the structure) used to clear and fill the same folder, and one got the other's PDF.
// The folder stays after the app is closed (the caller may still read it); folders a week old are cleared.
QString answerFile(const QString& name) {
  static const QString own = [] {
    QDir temp(QDir::tempPath());
    const QString mine = QStringLiteral("sketchbrep-answers-%1").arg(QCoreApplication::applicationPid());
    const QDateTime old = QDateTime::currentDateTime().addDays(-7);
    for (const QFileInfo& left : temp.entryInfoList({QStringLiteral("sketchbrep-answers-*")}, QDir::Dirs | QDir::NoSymLinks))
      if (left.fileName() != mine && left.lastModified() < old) QDir(left.filePath()).removeRecursively();
    return temp.filePath(mine);
  }();
  QDir().mkpath(own);
  return QDir(own).filePath(name);
}

}  // namespace

MainWindow::~MainWindow() {
  if (sectionDock_ && sectionDock_->isFloating())
    QSettings().setValue("section/toolboxGeometry", sectionDock_->saveGeometry());
  if (memberPanel_) QSettings().setValue("member/panelGeometry", memberPanel_->saveGeometry());
  if (auto* palette = findChild<QDockWidget*>(QStringLiteral("toolsPalette"))) {
    QSettings settings;
    settings.setValue("tools/floating", palette->isFloating());
    settings.setValue("tools/geometry", palette->saveGeometry());
    settings.setValue("tools/area", static_cast<int>(dockWidgetArea(palette)));
  }
  stopRecipeVerification();
  if (autosaveThread_.joinable()) autosaveThread_.join();
  if (permitWorkflow_) permitWorkflow_->leaveJobs();  // lane panelfix1: told to stop before they are waited for
  stopFrameChecks();  // lane guide2
  waitForLeftJobs();
  QFile::remove(recoveryFile_ + QStringLiteral(".part"));
  geom::setProgressIndicator(nullptr);
  // A normal end leaves no recovery file behind (a crash does).
  if (sessionLock_) clearRecovery();
  // Tools reference the viewport; drop them before child widgets go away.
  if (active_) active_->deactivate();
  viewport_->setTool(nullptr);
  // Lane uilayout1: the window going hides its panels; those docked ask the view and the model on that, gone by then.
  if (rightColumn_) removeEventFilter(rightColumn_);
  for (auto* dock : findChildren<QDockWidget*>()) {
    disconnect(dock, &QDockWidget::visibilityChanged, nullptr, nullptr);
    disconnect(dock, &QDockWidget::topLevelChanged, nullptr, nullptr);
  }
}

void MainWindow::buildUi() {
  viewport_ = new Viewport(modeler_, this);
  setCentralWidget(viewport_);

  // Drag previews must not animate / repeatedly resize the native 3D view.
  setDockOptions(dockOptions() & ~QMainWindow::AnimatedDocks);

  // Scene tabs (saved views) above the viewport.
  QToolBar* scenes = new QToolBar(tr("シーン"), this);
  scenes->setObjectName(QStringLiteral("scenesBar"));
  scenes->setMovable(false);
  auto* addSceneButton = new QToolButton;
  addSceneButton->setText(tr("＋ シーン"));
  addSceneButton->setToolTip(tr("今のビューをシーンとして保存"));
  connect(addSceneButton, &QToolButton::clicked, this, [this] { addScene(); });
  sceneBar_ = new QTabBar;
  sceneBar_->setDrawBase(false);
  sceneBar_->setExpanding(false);
  sceneBar_->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(sceneBar_, &QTabBar::tabBarClicked, this, [this](int index) { goToScene(index); });
  connect(sceneBar_, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
    const int index = sceneBar_->tabAt(pos);
    if (index >= 0) sceneMenu(index, sceneBar_->mapToGlobal(pos));
  });
  scenes->addWidget(sceneBar_);
  scenes->addWidget(addSceneButton);
  addToolBar(Qt::TopToolBarArea, scenes);
  scenes->hide();  // lane uifix3: until there is a scene (showScenesBar)

  rightColumn_ = new RightColumn(this);  // lane uilayout1 (案 1)
  panel_ = new PropertiesPanel;
  auto* dock = new PanelDock(tr("オブジェクト / 属性"), this);
  dock->setObjectName(QStringLiteral("propertiesDock"));
  dock->setWidget(panel_);
  dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
  addDockWidget(Qt::RightDockWidgetArea, dock);
  resizeDocks({dock}, {360}, Qt::Horizontal);

  // Tags: tick to show / hide everything with that tag (SketchUp's Tags panel).
  tagList_ = new QListWidget;
  auto* tagDock = new PanelDock(tr("タグ"), this);
  tagDock->setObjectName(QStringLiteral("tagsDock"));
  tagDock->setWidget(tagList_);
  tagDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable |
                       QDockWidget::DockWidgetClosable);
  addDockWidget(Qt::RightDockWidgetArea, tagDock);
  connect(tagList_, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
    modeler_.setTagVisible(utf8(item->data(Qt::UserRole).toString()), item->checkState() == Qt::Checked);
    updateTitle();
  });

  // Materials: pick one to paint with (SketchUp's Materials panel).
  materialsPanel_ = new MaterialsPanel;
  materialsDock_ = new PanelDock(tr("マテリアル（素材）"), this);
  materialsDock_->setObjectName(QStringLiteral("materialsDock"));
  materialsDock_->setWidget(materialsPanel_);
  materialsDock_->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable |
                              QDockWidget::DockWidgetClosable);
  addDockWidget(Qt::RightDockWidgetArea, materialsDock_);
  // Lane gui3 (docs/lanes/gui2.md §4-2): the tags and materials are tabs beside the properties, not under them, so the
  // attributes have the column's height (at 175 % they showed 5 or 6 rows). Painting brings the materials up, a
  // selection the properties again (showPropertiesTab).
  // Lane uilayout1: and the lists worked through (工程・点検...) are tabs of the same column (RightColumn.h).
  tabifyDockWidget(dock, tagDock);
  tabifyDockWidget(dock, materialsDock_);
  rightColumn_->add(dock, tr("属性"), 10, RightColumn::Role::About);
  rightColumn_->add(tagDock, tr("タグ"), 20, RightColumn::Role::About);
  rightColumn_->add(static_cast<PanelDock*>(materialsDock_), tr("素材"), 30, RightColumn::Role::About);
  dock->raise();
  // (the tab bar is made once the window is shown)
  QTimer::singleShot(0, dock, [this, dock] { if (!rightColumn_->workInFront()) dock->raise(); });
  connect(materialsPanel_, &MaterialsPanel::materialChosen, this, [this](const std::string& id) { chooseMaterial(id); });
  connect(materialsPanel_, &MaterialsPanel::presetRequested, this, [this](int i) { addPresetMaterial(i); });
  connect(materialsPanel_, &MaterialsPanel::presetPictureRequested, this,
          [this](const std::string& id, int index) { applyPresetPicture(id, index); });
  connect(materialsPanel_, &MaterialsPanel::createRequested, this, [this] { editMaterialDialog({}); });
  connect(materialsPanel_->editor(), &MaterialEditor::edited, this, [this](const doc::Material& m, bool continuing) {
    report(modeler_.editMaterial(m, continuing));
  });
  connect(materialsPanel_->editor(), &MaterialEditor::duplicateRequested, this, [this](const std::string& id) {
    auto copy = modeler_.duplicateMaterial(id);
    if (!copy) {
      reportError(QString::fromStdString(copy.error()));
      return;
    }
    chooseMaterial(*copy);
    materialsPanel_->openEditor();
    setStatus(tr("「%1」として複製しました。名前を変えて編集できます")
                  .arg(QString::fromStdString(modeler_.document().findMaterial(*copy)->name)));
  });
  connect(materialsPanel_->editor(), &MaterialEditor::textureFileChosen, this,
          [this](const std::string& id, const QString& path) { setMaterialTexture(id, path); });
  connect(materialsPanel_, &MaterialsPanel::deleteRequested, this, [this](const std::string& id) {
    const doc::Material* m = modeler_.document().findMaterial(id);
    if (!m) return;
    if (QMessageBox::question(this, tr("マテリアルを削除"),
                              tr("「%1」を削除しますか？使っている面・部材は継承に戻ります（元に戻すで復元できます）")
                                  .arg(QString::fromStdString(m->name))) != QMessageBox::Yes) {
      return;
    }
    if (report(modeler_.deleteMaterial(id)) && paintTool_->material() == id) chooseMaterial({});
  });
  connect(materialsPanel_, &MaterialsPanel::applyRequested, this,
          [this](const std::string& id) { applyMaterialToSelection(id); });

  status_ = new StatusGuide;  // docs/lanes/uxreview1.md: cut with 「…」, whole in the tooltip; lane uifix3: and one press away
  status_->setObjectName(QStringLiteral("statusGuide"));
  measurementLabel_ = new QLabel;
  measurement_ = new QLineEdit;
  measurement_->setFixedWidth(200);
  measurement_->setPlaceholderText(tr("数値入力"));
  measurement_->setObjectName(QStringLiteral("measurementBox"));
  measurement_->installEventFilter(this);
  fields_ = new FieldEscape(this, measurement_);  // lane panelfix1
  installDialogButtons();
  sources_ = new SourceMemory(this);  // lane trialwalk2
  measurementUnit_ = new QLabel;
  measurementUnit_->setObjectName(QStringLiteral("measurementUnit"));
  measurementUnit_->setMinimumWidth(24);
  contextLabel_ = new QLabel;
  contextLabel_->setObjectName(QStringLiteral("contextLabel"));
  contextLabel_->setStyleSheet(statusChipStyle(StatusChip::GroupEdit));
  contextLabel_->hide();
  statusBar()->addWidget(contextLabel_);
  connect(statusBar(), &QStatusBar::messageChanged, this, [this](const QString& text) {
    if (text == lastError_ || !errorShown_.isValid()) return;  // the error itself
    errorShown_.invalidate();
    statusBar()->setStyleSheet(QString());
  });
  statusBar()->addWidget(status_, 1);
  // AI proposal banner: what the AI suggests, with Apply / Reject.
  proposalBar_ = new QWidget;
  auto* proposalLayout = new QHBoxLayout(proposalBar_);
  proposalLayout->setContentsMargins(6, 0, 6, 0);
  proposalLabel_ = new ElidedLabel;  // lane uxwalk3: cut in the middle of a word on a narrow window, with nothing to tell there was more
  proposalLabel_->setMinimumWidth(160);
  proposalLabel_->setObjectName(QStringLiteral("proposalSummary"));
  auto* applyButton = new QPushButton(tr("適用"));
  auto* rejectButton = new QPushButton(tr("却下"));
  applyButton->setObjectName(QStringLiteral("proposalApply"));
  rejectButton->setObjectName(QStringLiteral("proposalReject"));
  proposalLayout->addWidget(proposalLabel_);
  proposalLayout->addWidget(applyButton);
  proposalLayout->addWidget(rejectButton);
  // Own colours for text and buttons too: the light background with the dark theme's light
  // text was unreadable. Dark blue with white text reads in both themes.
  proposalBar_->setObjectName(QStringLiteral("proposalBar"));
  proposalBar_->setAttribute(Qt::WA_StyledBackground, true);  // a plain QWidget paints its style background
  proposalBar_->setStyleSheet(QStringLiteral(
      "QWidget#proposalBar { background: %1; border-radius: 4px; }"
      "QLabel#proposalSummary { color: #ffffff; font-weight: 600; padding: 2px 6px; }"
      "QPushButton { border-radius: 4px; padding: 3px 14px; font-weight: 600; }"
      "QPushButton#proposalApply { background: #ffffff; color: %1; border: 1px solid #ffffff; }"
      "QPushButton#proposalApply:hover { background: #dbeafe; }"
      "QPushButton#proposalReject { background: transparent; color: #ffffff; border: 1px solid #ffffff; }"
      "QPushButton#proposalReject:hover { background: %2; }")
                                  .arg(meaningSolid(Meaning::Guide).name(), meaningSolid(Meaning::Guide).darker(130).name()));
  proposalBar_->hide();
  connect(applyButton, &QPushButton::clicked, this, &MainWindow::applyProposal);
  connect(rejectButton, &QPushButton::clicked, this, &MainWindow::rejectProposal);
  statusBar()->addPermanentWidget(proposalBar_);

  // Plan / elevation mode (docs/44): which view is fixed, and the way back.
  // One click each: 3D, the plan and the four elevations (Rhino's view
  // tabs); the fixed one is shown pressed.
  auto* viewBar = new QWidget;
  viewBar->setObjectName(QStringLiteral("viewBar"));
  auto* viewBarLayout = new QHBoxLayout(viewBar);
  viewBarLayout->setContentsMargins(0, 0, 6, 0);
  viewBarLayout->setSpacing(0);
  const std::pair<QString, std::optional<Viewport::StandardView>> viewButtons[] = {
      {tr("3D"), std::nullopt},
      {tr("上から"), Viewport::StandardView::Top},  // lane comparefix1: 「平面」 was taken for the floor plan
      {tr("正面"), Viewport::StandardView::Front},
      {tr("右側面"), Viewport::StandardView::Right},  // lane wording2 (U-07): as the menu 平面・立面モード says them
      {tr("背面"), Viewport::StandardView::Back},
      {tr("左側面"), Viewport::StandardView::Left}};
  std::vector<QToolButton*> viewBarButtons;
  for (const auto& [label, v] : viewButtons) {
    auto* b = new QToolButton(viewBar);
    b->setText(label);
    b->setCheckable(true);
    b->setAutoExclusive(true);
    b->setAutoRaise(true);
    b->setFocusPolicy(Qt::NoFocus);
    b->setObjectName(QStringLiteral("viewButton%1").arg(v ? static_cast<int>(*v) : 0));
    b->setProperty("view", v ? static_cast<int>(*v) : 0);
    b->setStyleSheet(QStringLiteral("QToolButton { padding: 0 5px; } QToolButton:checked { color: white; background: %1; }").arg(meaningSolid(Meaning::Guide).name()));
    b->setToolTip(!v ? tr("3D に戻る (Alt+0)")
                  : *v == Viewport::StandardView::Top
                      ? tr("3D を真上から見て、平行投影で固定（中ボタンのドラッグは画面移動）。間取りの平面は「平面で描く」から階を選びます")
                      : tr("%1を平行投影で固定（中ボタンのドラッグは画面移動）").arg(label));
    const auto view = v;
    connect(b, &QToolButton::clicked, this, [this, view] {
      if (view) viewport_->lockView(*view);
      else viewport_->unlockView();
    });
    viewBarLayout->addWidget(b);
    viewBarButtons.push_back(b);
  }
  viewBarButtons.front()->setChecked(true);
  // The fixed view's work plane: how high (plan) or how deep (elevation).
  auto* workPlane = new QToolButton(viewBar);
  workPlane->setObjectName(QStringLiteral("workPlaneButton"));
  workPlane->setAutoRaise(true);
  workPlane->setFocusPolicy(Qt::NoFocus);
  workPlane->setPopupMode(QToolButton::InstantPopup);
  workPlane->setToolTip(tr("何もない所をクリックした点が乗る面（平面は高さ、立面は奥行き）"));
  auto* workPlaneMenu = new QMenu(workPlane);
  workPlaneMenu->setObjectName(QStringLiteral("workPlaneMenu"));
  workPlane->setMenu(workPlaneMenu);
  workPlane->hide();
  viewBarLayout->addSpacing(6);
  viewBarLayout->addWidget(workPlane);
  // C9-1 (docs/lanes/ux4.md): the plan's drawing grid, beside the work plane (shown in the plan).
  QToolButton* workGrid = makeWorkGridButton(viewBar, modeler_, workGridUiHost());
  workGrid->hide();
  viewBarLayout->addWidget(workGrid);
  connect(viewport_, &Viewport::viewLockChanged, workGrid,
          [this, workGrid] { workGrid->setVisible(viewport_->lockedView() == Viewport::StandardView::Top); });
  connect(workPlaneMenu, &QMenu::aboutToShow, this, [this, workPlaneMenu] {
    workPlaneMenu->clear();
    const auto locked = viewport_->lockedView();
    if (!locked) return;
    const bool plan = *locked == Viewport::StandardView::Top;
    workPlaneMenu->addAction(plan ? tr("高さを入力...") : tr("奥行きを入力..."), this, [this, plan] {
      bool ok = false;
      const QString text = QInputDialog::getText(
          this, tr("作業面"), plan ? tr("作業面の高さ Z（単位 m も可）") : tr("作業面の位置（単位 m も可）"),
          QLineEdit::Normal, QString::fromStdString(units::formatLength(viewport_->workOffset(), 0)), &ok);
      if (!ok) return;
      const auto value = units::parseLength(text.trimmed().toStdString());
      if (!value) {
        reportError(tr("長さとして読めません: %1").arg(text));
        return;
      }
      viewport_->setWorkOffset(*value);
    })->setObjectName(QStringLiteral("workPlaneTyped"));
    workPlaneMenu->addAction(plan ? tr("地面（Z=0）に戻す") : tr("原点（0）に戻す"), this,
                             [this] { viewport_->setWorkOffset(0.0); })
        ->setObjectName(QStringLiteral("workPlaneReset"));
    // Snapped points brought onto the plane (keeps the depth) or not.
    QAction* project = workPlaneMenu->addAction(tr("物に吸着した点も作業面にそろえる（奥行きを保つ）"));
    project->setObjectName(QStringLiteral("workPlaneProject"));
    project->setCheckable(true);
    project->setChecked(viewport_->projectSnaps());
    connect(project, &QAction::toggled, this, [this](bool on) {
      viewport_->setProjectSnaps(on);
      setStatus(on ? tr("物に吸着した点は、作業面の奥行きにそろえます")
                   : tr("物に吸着した点は、その物の奥行きのままにします（クリックした面に描けます）"));
    });
    const auto choices = workPlaneChoices();
    if (!choices.empty()) workPlaneMenu->addSection(plan ? tr("レベル") : tr("通り芯"));
    for (const WorkPlaneChoice& c : choices) {
      workPlaneMenu->addAction((plan ? tr("%1（%2）") : tr("%1 通り（%2）"))
                                   .arg(c.name, QString::fromStdString(units::formatLength(c.offset, 0))),
                               this, [this, c] { viewport_->setWorkOffset(c.offset, c.name); })
          ->setObjectName(QStringLiteral("workPlaneGrid_") + c.name);
    }
  });
  auto showWorkPlane = [this, workPlane] {
    const auto locked = viewport_->lockedView();
    workPlane->setVisible(locked.has_value());
    if (!locked) return;
    const char* axis = *locked == Viewport::StandardView::Top                                        ? "Z"
                       : *locked == Viewport::StandardView::Front || *locked == Viewport::StandardView::Back ? "Y"
                                                                                                        : "X";
    const QString at = QStringLiteral("%1=%2").arg(QLatin1String(axis),
                                                   QString::fromStdString(units::formatLength(viewport_->workOffset(), 0)));
    const QString name = viewport_->workOffsetName();
    const bool plan = *locked == Viewport::StandardView::Top;
    workPlane->setText(tr("作業面: %1 ▾").arg(name.isEmpty() ? at : (plan ? tr("%1（%2）") : tr("%1 通り（%2）")).arg(name, at)));
  };
  connect(viewport_, &Viewport::viewLockChanged, this, showWorkPlane);
  connect(viewport_, &Viewport::workPlaneChanged, this, [this, showWorkPlane] {
    showWorkPlane();
    // A plane chosen for the drawing in progress is not the new one.
    if (active_) active_->cancel();
    setStatus(tr("作業面を移しました。何もない所の点は %1 に乗ります")
                  .arg(findChild<QToolButton*>(QStringLiteral("workPlaneButton"))->text().remove(QStringLiteral(" ▾"))));
  });
  statusBar()->addPermanentWidget(viewBar);
  connect(viewport_, &Viewport::viewLockChanged, this, [this, viewBarButtons] {
    const auto locked = viewport_->lockedView();
    static const std::map<Viewport::StandardView, const char*> names = {
        {Viewport::StandardView::Top, "上からの向き"}, {Viewport::StandardView::Front, "正面"},
        {Viewport::StandardView::Right, "右側面"}, {Viewport::StandardView::Back, "背面"},
        {Viewport::StandardView::Left, "左側面"}};
    const int pressed = locked ? static_cast<int>(*locked) : 0;
    for (QToolButton* b : viewBarButtons) b->setChecked(b->property("view").toInt() == pressed);
    if (perspectiveAction_) {
      const QSignalBlocker block(perspectiveAction_);
      perspectiveAction_->setChecked(viewport_->isPerspective());
    }
    // A plane drawn in the old view is not the new view's.
    if (active_) active_->cancel();
    setStatus(locked ? tr("%1を平行投影で固定しました　中ボタン：画面移動\n何もない所の点は%2に乗ります")
                           .arg(tr(names.at(*locked)),
                                *locked == Viewport::StandardView::Top ? tr("地面（Z=0）")
                                : *locked == Viewport::StandardView::Front || *locked == Viewport::StandardView::Back
                                    ? tr("Y=0 の立面")
                                    : tr("X=0 の立面"))
                     : tr("3D に戻りました"));
  });

  aiLabel_ = new QLabel;
  aiLabel_->setObjectName(QStringLiteral("aiLabel"));
  aiLabel_->setStyleSheet(statusChipStyle(StatusChip::Ai));
  aiLabel_->hide();
  statusBar()->addPermanentWidget(aiLabel_);
  constraintLabel_ = new QLabel;
  constraintLabel_->setObjectName(QStringLiteral("constraintLabel"));
  constraintLabel_->setStyleSheet(statusChipStyle(StatusChip::Constraint));
  constraintLabel_->setToolTip(tr("今かかっている固定（対象・作業面・方向ロック）"));
  constraintLabel_->hide();
  statusBar()->addPermanentWidget(constraintLabel_);
  setUpWallFrameStaleChip();  // lane gui2
  setUpFrameFollowChip();     // lane guide2
  setUpSectionChip();  // lane uxwalk3
  // Lane snaps (docs/lanes/snaps.md, owner 2026-12-11): one small スナップ button (all on / off; ▾ the kinds), kept
  // as an app setting; the view snaps only to the kinds left on.
  snaps_ = std::make_shared<SnapSwitches>();
  viewport_->setSnapFilter(snaps_->filter());
  snaps_->onChange([v = QPointer<Viewport>(viewport_)](const snap::SnapFilter& f) {
    if (v) v->setSnapFilter(f);
  });
  statusBar()->addPermanentWidget(snaps_->makeButton(statusBar(), [this](const QString& text) { setStatus(text); }));
  statusBar()->addPermanentWidget(measurementLabel_);
  statusBar()->addPermanentWidget(measurement_);
  statusBar()->addPermanentWidget(measurementUnit_);

  connect(viewport_, &Viewport::measurementChar, this, [this](QChar c) {
    if (!userTyping_ || measurementFresh_) measurement_->clear();
    userTyping_ = true;
    measurementFresh_ = false;
    measurement_->insert(QString(c));
    showTyped();
  });
  connect(viewport_, &Viewport::measurementText, this, [this](const QString& text) {
    if (!userTyping_ || measurementFresh_) measurement_->clear();
    userTyping_ = true;
    measurementFresh_ = false;
    measurement_->insert(text);
    showTyped();
  });
  connect(viewport_, &Viewport::measurementBackspace, this, [this] {
    if (measurementFresh_) {
      measurement_->clear();
      measurementFresh_ = false;
      userTyping_ = true;
    } else if (userTyping_) {
      measurement_->backspace();
    }
    showTyped();
  });
  // Lane modeltools1: a number typed, then a click instead of Enter: it stayed in the box and the next number was typed
  // behind it ("4" left over, then 3000: 43000). A name or a note typed is entered; a number is dropped, the click counts.
  connect(viewport_, &Viewport::aboutToClick, this, [this] {
    if (!userTyping_) return;
    if (active_ && (active_->waitsForWords() || active_ == textTool_.get()) && measurement_->isModified() &&
        !measurement_->text().trimmed().isEmpty()) {
      commitMeasurement();
      return;
    }
    // A radius or a thickness is typed before or after the edges are clicked: it stays for them.
    if (dynamic_cast<SurfaceTool*>(active_)) return;
    userTyping_ = false;
    measurementFresh_ = true;
    shownValue_ = measurement_->text();
    viewport_->setTipValue(QString());
  });
  connect(viewport_, &Viewport::measurementCommit, this, &MainWindow::commitMeasurement);
  connect(viewport_, &Viewport::toolInput, this, &MainWindow::refreshConstraints);
  connect(viewport_, &Viewport::contextMenuRequested, this, [this](const QPoint& pos) {
    QMenu* menu = buildContextMenu(pos);
    menu->exec(viewport_->mapToGlobal(pos));
    menu->deleteLater();
  });
  connect(viewport_, &Viewport::toolFailed, this, [this](const QString& message) {
    noteActivity(QStringLiteral("tool failed: ") + message);  // lane uifuzz1: the kernel's words are for the bug report
    reportError(tr("形の計算でエラーが起きたので、操作をやり直せる状態に戻しました（モデルは変わっていません）%1")
                    .arg(kernelReason(message)));
  });
  connect(measurement_, &QLineEdit::returnPressed, this, &MainWindow::commitMeasurement);
  connect(measurement_, &QLineEdit::textEdited, this, [this] {
    userTyping_ = true;
    measurementFresh_ = false;
  });
  connect(viewport_, &Viewport::escapePressed, this, [this] {
    roadSideWanted_ = false;  // lane blankwalk1
    balconyWanted_ = false;   // lane blankwalk4
    userTyping_ = false;
    shownValue_ = measurement_->text();
    viewport_->setTipValue(QString());
    if (active_ == selectTool_.get() && !modeler_.activeGroup().empty() && !active_->underway()) {  // (codereview14: a wall being dragged first)
      exitGroup();
      return;
    }
    if (active_ && active_->stepBack()) {  // one stage back first
      escapedIdle_ = !active_->underway();
      refreshConstraints();
      return;
    }
    if (active_ == pasteTool_.get()) {  // nothing pasted: back to selecting
      activateTool(ToolId::Select);
      return;
    }
    // Lane uifuzz1 (docs/lanes/uifuzz1.md): Esc again with nothing left to give up: back to the selection tool. Every other
    // tool kept itself for ever, and a person who did not know the arrow button had no way out of it.
    if (active_ && active_ != selectTool_.get() && escapedIdle_) {
      activateTool(ToolId::Select);
      return;
    }
    if (active_) {
      active_->cancel();
      active_->activate();
    }
    refreshConstraints();
    escapedIdle_ = true;
  });
  // Anything done with the tool in between: the next Esc is the first one again.
  connect(viewport_, &Viewport::toolInput, this, [this] { escapedIdle_ = false; });
  connect(viewport_, &Viewport::measurementChar, this, [this] { escapedIdle_ = false; });
  connect(viewport_, &Viewport::measurementText, this, [this] { escapedIdle_ = false; });
  connect(viewport_, &Viewport::focusRequested, this, [this](const QPoint&) {
    if (!focusOnDoubleClick_->isChecked()) return;
    if (selection_.empty()) {
      viewport_->fitAll();
    } else {
      viewport_->fitObjects(selection_);
    }
  });

  connect(panel_, &PropertiesPanel::selectionChanged, this,
          [this](const std::vector<doc::ObjectId>& ids) { setSelection(ids); });
  connect(panel_, &PropertiesPanel::parameterEdited, this,
          [this](const doc::ObjectId& id, const std::string& key, double value) {
            // Defer so the spin box is not destroyed inside its own signal.
            QTimer::singleShot(0, this, [this, id, key, value] {
              const Status s = modeler_.setParameter(id, key, value);
              if (!s) {
                reportError(tr("パラメータを変更できません: %1").arg(QString::fromStdString(s.message())));
                refreshPanels();
              }
            });
          });
  connect(panel_, &PropertiesPanel::renameRequested, this,
          [this](const doc::ObjectId& id, const QString& name) {
            const doc::Object* o = modeler_.document().find(id);
            if (!o || o->name == utf8(name) || doc::shownName(o->name) == utf8(name)) return;  // lane wording2: as shown
            QTimer::singleShot(0, this, [this, id, name] { modeler_.rename(id, utf8(name)); });
          });
  connect(panel_, &PropertiesPanel::annotationTextEdited, this, [this](const doc::ObjectId& id, const QString& text) {
    const doc::Object* o = modeler_.document().find(id);
    const auto label = o ? doc::annotationLabel(o->recipe) : std::nullopt;
    if (!label) return;
    const auto* d = std::get_if<doc::LinearDimension>(&o->recipe.base);
    if ((d && d->text == utf8(text)) || (!d && label->text == utf8(text))) return;
    // Lane blankwalk4: a room's name in the list goes with the one on the drawings, where they were the same.
    const auto kind = o->attributes.find("kind");
    const bool both = kind != o->attributes.end() && kind->second == "room" && !text.trimmed().isEmpty() && doc::shownName(o->name) == label->text;
    QTimer::singleShot(0, this, [this, id, text, both] {
      if (both) modeler_.history().beginGroup("Rename");
      const bool done = report(modeler_.setAnnotationText(id, utf8(text)));
      if (!both) return;
      if (done) modeler_.rename(id, utf8(text.trimmed()));
      modeler_.history().endGroup();
    });
  });
  // docs/385 (U6): a device moved, turned or its note changed from the properties.
  connect(panel_, &PropertiesPanel::deviceEdited, this,
          [this](const doc::ObjectId& id, double x, double y, double z, double degrees, const QString& note) {
            QTimer::singleShot(0, this, [this, id, x, y, z, degrees, note] {
              std::optional<gp_Dir> airflow;
              if (!std::isnan(degrees)) airflow = gp_Dir(std::cos(degrees * M_PI / 180.0), std::sin(degrees * M_PI / 180.0), 0);
              const Status s = modeler_.setDevice(id, gp_Pnt(x, y, z), airflow, utf8(note));
              if (!s) reportError(tr("機器を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("機器を変えました（Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  // docs/395 (A2-1): the room using fire's inputs of a device from the properties.
  connect(panel_, &PropertiesPanel::deviceVentilationEdited, this,
          [this](const doc::ObjectId& id, const QString& fuel, double heat, bool sealed, const QString& hood, double flow,
                 const QString& source) {
            QTimer::singleShot(0, this, [this, id, fuel, heat, sealed, hood, flow, source] {
              doc::Modeler::DeviceVentilation v;
              v.fuel = utf8(fuel);
              if (heat > 0) v.heat = heat;
              v.sealed = sealed;
              v.hood = utf8(hood);
              if (flow > 0) v.flowM3h = flow;
              v.flowSource = utf8(source);
              const Status s = modeler_.setDeviceVentilation(id, v);
              if (!s) reportError(tr("機器を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("機器の入力を変えました（Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  // docs/lanes/fixtures.md: a sanitary fixture's size, way, hand or place from the properties.
  connect(panel_, &PropertiesPanel::fixtureEdited, this, [this](const doc::ObjectId& id, const QString& change) {
    QTimer::singleShot(0, this, [this, id, change] {
      const nlohmann::json a = nlohmann::json::parse(change.toStdString(), nullptr, false);
      if (!a.is_object()) return;
      if (a.contains("drain_to") || a.contains("hot")) {  // lane mep1: where it drains, hot water
        std::optional<std::string> drain, hot;
        if (a.contains("drain_to") && a.at("drain_to").is_string()) drain = a.at("drain_to").get<std::string>();
        if (a.contains("hot") && a.at("hot").is_string()) hot = a.at("hot").get<std::string>();
        const Status s = doc::setFixturePlumbing(modeler_, id, drain, hot);
        if (!s) reportError(tr("器具を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
        else setStatus(tr("器具の配管のつながりを変えました（配管設備の系統図に出ます。Ctrl+Z で戻せます）"));
        refreshPanels();
        return;
      }
      if (a.contains("tap") || a.contains("drain") || a.contains("reheat_outlet") || a.contains("position_source")) {  // lane refcompare5
        const Status s = doc::setFixtureOutlets(modeler_, id, change.toStdString());
        if (!s) reportError(tr("器具を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
        else setStatus(tr("器具の水栓・排水の位置を変えました（実施図の設備図と衛生器具表に出ます。Ctrl+Z で戻せます）"));
        refreshPanels();
        return;
      }
      doc::FixtureChange c;
      if (a.contains("part_number") && a.at("part_number").is_string()) c.partNumber = a.at("part_number").get<std::string>();
      if (a.contains("accessories") && a.at("accessories").is_string()) c.accessories = a.at("accessories").get<std::string>();
      if (a.contains("product") && a.at("product").is_string()) c.product = a.at("product").get<std::string>();
      if (a.contains("front") && a.at("front").is_array() && a.at("front").size() == 2)
        c.front = gp_Dir(a.at("front")[0].get<double>(), a.at("front")[1].get<double>(), 0);
      if (a.contains("mirrored")) c.mirrored = a.value("mirrored", false);
      c.refit = a.value("refit", false);
      std::string said;
      const Status s = doc::changeFixture(modeler_, id, c, &said);
      if (!s) reportError(tr("器具を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(said.empty() ? tr("器具を変えました（Ctrl+Z で戻せます）")
                                  : tr("器具を置き直しました：%1（Ctrl+Z で戻せます）").arg(QString::fromStdString(said)));
      refreshPanels();
    });
  });
  // Lane furniture1: a 造作's sizes and words from the properties.
  connect(panel_, &PropertiesPanel::furnishingEdited, this, [this](const doc::ObjectId& id, const QString& change) {
    QTimer::singleShot(0, this, [this, id, change] {
      const auto input = doc::furnishingInputFromJson(change.toStdString());
      std::string said;
      const Status s = input ? doc::changeFurnishing(modeler_, id, *input, &said) : Status::failure(input.error());
      if (!s) reportError(tr("造作を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(said.empty() ? tr("造作を変えました（Ctrl+Z で戻せます）") : tr("造作を置き直しました：%1（Ctrl+Z で戻せます）").arg(QString::fromStdString(said)));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::detailInputsRequested, this, [this](const doc::ObjectId& id) {  // lane partdetail2
    QTimer::singleShot(0, this, [this, id] {
      const QString done = askDetailInputs(this, modeler_, id);
      if (done.isEmpty()) return;
      setStatus(done);
      refreshPanels();
    });
  });
  // Lane mep1 段 2: a run's system, size, place or slope from the properties.
  connect(panel_, &PropertiesPanel::pipeRunEdited, this, [this](const doc::ObjectId& id, const QString& change) {
    QTimer::singleShot(0, this, [this, id, change] {
      const nlohmann::json a = nlohmann::json::parse(change.toStdString(), nullptr, false);
      if (!a.is_object()) return;
      doc::PipeRunChange c;
      for (const auto& [key, field] : std::vector<std::pair<const char*, std::optional<std::string>*>>{
               {"system", &c.system}, {"size", &c.size}, {"place", &c.place}, {"slope", &c.slope},
               {"sleeve", &c.sleeve}, {"sleeve_bars", &c.sleeveBars}})  // lane elevparts1
        if (a.contains(key) && a.at(key).is_string()) *field = a.at(key).get<std::string>();
      const Status s = doc::changePipeRun(modeler_, id, c);
      if (!s) reportError(tr("経路を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(tr("経路を変えました（Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  // Lane drawpolish1: a ventilation device's opening to the outside from the properties.
  connect(panel_, &PropertiesPanel::deviceOutsideGuardEdited, this, [this](const doc::ObjectId& id, const QString& words) {
    QTimer::singleShot(0, this, [this, id, words] {
      const Status s = doc::setDeviceOutsideGuard(modeler_, id, utf8(words));
      if (!s) reportError(tr("機器を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(tr("換気の外の口の入力を変えました（機器表に出ます。Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  // Lane refcompare5: a ventilation device's product and duct from the properties.
  connect(panel_, &PropertiesPanel::deviceAirworkEdited, this, [this](const doc::ObjectId& id, bool duct, const QString& words) {
    QTimer::singleShot(0, this, [this, id, duct, words] {
      const std::optional<std::string> given = utf8(words);
      const Status s = doc::setDeviceAirwork(modeler_, id, duct ? std::nullopt : given, duct ? given : std::nullopt);
      if (!s) reportError(tr("機器を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(tr("機器を変えました（換気・空調図と機器表に出ます。Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  // docs/lanes/smallfix.md (A2-4): a detector's mount from the properties.
  connect(panel_, &PropertiesPanel::deviceMountEdited, this, [this](const doc::ObjectId& id, const QString& mount) {
    QTimer::singleShot(0, this, [this, id, mount] {
      const Status s = modeler_.setDeviceMount(id, utf8(mount));
      if (!s) reportError(tr("機器を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(tr("感知器の付け方を変えました（Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  // docs/lanes/smallfix4.md (A2-4): the 住宅用防災機器 exemption of a room or a stair.
  connect(panel_, &PropertiesPanel::homeAlarmExemptionEdited, this,
          [this](const doc::ObjectId& id, const QString& equipment, const QString& source) {
            QTimer::singleShot(0, this, [this, id, equipment, source] {
              const Status s = modeler_.setHomeFireAlarmExemption({id}, utf8(equipment), utf8(source));
              if (!s) reportError(tr("免除を入れられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(equipment.isEmpty() ? tr("警報器の免除を外しました（Ctrl+Z で戻せます）")
                                                 : tr("警報器の免除を入れました。工程 3 の「住宅用防災機器」に出ます（Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::tagEdited, this, [this](const doc::ObjectId& id, const QString& tag) {
    const doc::Object* o = modeler_.document().find(id);
    if (!o || o->layer == utf8(tag)) return;
    QTimer::singleShot(0, this, [this, id, tag] { report(modeler_.setLayer(id, utf8(tag))); });
  });
  connect(panel_, &PropertiesPanel::attributeEdited, this,
          [this](const doc::ObjectId& id, const std::string& key, const std::string& value) {
            const doc::Object* o = modeler_.document().find(id);
            if (!o) return;
            const auto it = o->attributes.find(key);
            const std::string now = it == o->attributes.end() ? std::string() : it->second;
            if (now == value) return;
            QTimer::singleShot(0, this, [this, id, key, value] { report(modeler_.setAttribute({id}, key, value)); });
          });
  connect(panel_, &PropertiesPanel::colorEdited, this,
          [this](const doc::ObjectId& id, const doc::Color& color) {
            QTimer::singleShot(0, this, [this, id, color] { report(modeler_.setColor(id, color)); });
          });
  connect(panel_, &PropertiesPanel::positionEdited, this,
          [this](const doc::ObjectId& id, double x, double y, double z) {
            QTimer::singleShot(0, this, [this, id, x, y, z] {
              report(modeler_.setPosition(id, gp_Vec(x, y, z)));
            });
          });
  connect(panel_, &PropertiesPanel::definitionParameterEdited, this,
          [this](const std::string& defId, const doc::ObjectId& objectId, const std::string& key,
                 double value) {
            QTimer::singleShot(0, this, [this, defId, objectId, key, value] {
              if (!report(modeler_.setDefinitionParameter(defId, objectId, key, value))) refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::materialAssigned, this, [this](const doc::ObjectId& id, const std::string& mid) {
    QTimer::singleShot(0, this, [this, id, mid] { report(modeler_.assignMaterial({id}, mid)); });
  });
  connect(panel_, &PropertiesPanel::materialEditRequested, this, [this](const std::string& mid) {
    QTimer::singleShot(0, this, [this, mid] {
      if (mid.empty() || !modeler_.document().findMaterial(mid)) {
        editMaterialDialog({});
        return;
      }
      chooseMaterial(mid);
      showMaterials();
      materialsPanel_->openEditor();
    });
  });
  connect(panel_, &PropertiesPanel::placementParameterEdited, this,
          [this](const doc::ObjectId& instanceId, const doc::ObjectId& objectId, const std::string& key,
                 double value) {
            QTimer::singleShot(0, this, [this, instanceId, objectId, key, value] {
              if (!report(modeler_.setPlacementParameter(instanceId, objectId, key, value))) refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::placementAction, this,
          [this](const doc::ObjectId& instanceId, const QString& action) {
            QTimer::singleShot(0, this, [this, instanceId, action] { placementAction({instanceId}, action); });
          });
  connect(panel_, &PropertiesPanel::definitionRenamed, this,
          [this](const std::string& defId, const QString& name) {
            const doc::ComponentDefinition* d = modeler_.document().findDefinition(defId);
            if (!d || d->name == utf8(name)) return;
            QTimer::singleShot(0, this, [this, defId, name] {
              report(modeler_.renameDefinition(defId, utf8(name)));
            });
          });
  connect(panel_, &PropertiesPanel::curvePointEdited, this,
          [this](const doc::ObjectId& id, int index, double x, double y, double z) {
            QTimer::singleShot(0, this, [this, id, index, x, y, z] {
              const doc::Object* o = modeler_.document().find(id);
              const auto* curve = o ? std::get_if<doc::InterpolatedCurve>(&o->recipe.base) : nullptr;
              if (!curve || index >= static_cast<int>(curve->points.size())) return;
              std::vector<gp_Pnt> points = curve->points;
              points[static_cast<std::size_t>(index)] = gp_Pnt(x, y, z);
              if (!report(modeler_.setCurvePoints(id, points))) refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::partSizeEdited, this,
          [this](const doc::ObjectId& id, const QString& key, double value) {
            QTimer::singleShot(0, this, [this, id, key, value] {
              doc::Modeler::MemberChange change;
              if (key == QStringLiteral("length")) change.length = value;
              else if (key == QStringLiteral("length@start")) change.length = value, change.fixedEnd = "end";  // docs/lanes/corners.md
              else if (key == QStringLiteral("thickness")) change.thickness = value;
              else if (key == QStringLiteral("height")) change.height = value;
              else if (key == QStringLiteral("width")) change.width = value;
              else if (key == QStringLiteral("depth")) change.depth = value;
              else if (key == QStringLiteral("diameter")) change.diameter = value;
              else if (key == QStringLiteral("web")) change.web = value;
              else if (key == QStringLiteral("flange")) change.flange = value;
              else if (key == QStringLiteral("radius")) change.radius = value;
              else return;
              const auto changed = (BusyCursor(modeler_.document()), modeler_.changeMember(id, change));
              if (!changed) {
                reportError(tr("寸法を変更できません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
                refreshPanels();
              } else if (change.length || change.thickness) {
                // A wall's length or thickness: say what went with it (docs/102, docs/lanes/corners.md).
                const QString joined = joinFollowText(modeler_.lastJoinFollow());
                if (!joined.isEmpty()) setStatus(joined);
              }
            });
          });
  // Lane gui3: 通り芯に付ける / 外す for the part selected, from its 基準 (as the level menu's entries for many).
  connect(panel_, &PropertiesPanel::gridPinRequested, this, [this](const doc::ObjectId& id, bool pin) {
    QTimer::singleShot(0, this, [this, id, pin] {
      if (!pin) {
        const auto freed = modeler_.unpinFromGrid({id});
        if (!freed) {
          reportError(tr("通り芯から外せません: %1").arg(userMessage(QString::fromStdString(freed.error()))));
          return;
        }
        setStatus(tr("通り芯から外しました（その場に残り、通り芯を動かしても付いてきません。Ctrl+Z で戻せます）"));
        return;
      }
      const auto pinned = modeler_.pinToGrid({id}, {});
      if (!pinned) {
        reportError(tr("通り芯に付けられません: %1").arg(userMessage(QString::fromStdString(pinned.error()))));
        return;
      }
      if (pinned->pinned == 0) {
        reportError(tr("通り芯に付けられません：両端が通り芯の交点にありません（柱・梁は交点から 10 mm 以内、壁は線の両端が壁の厚さの内）。"
                       "移動で端を交点に合わせてから、もう一度押します"));
        return;
      }
      setStatus(tr("通り芯に付けました（通り芯・レベルを動かすと付いてきます。Ctrl+Z で戻せます）"));
    });
  });
  connect(panel_, &PropertiesPanel::roofWallsRequested, this, [this](const doc::ObjectId& id, bool fit) {
    QTimer::singleShot(0, this, [this, id, fit] {
      const doc::Object* o = modeler_.document().find(id);
      if (!o) return;
      const bool isRoof = o->attributes.count("kind") && o->attributes.at("kind") == "roof";
      const std::vector<doc::ObjectId> walls =
          !isRoof ? std::vector<doc::ObjectId>{id} : fit ? modeler_.wallsUnderRoof(id) : modeler_.wallsFittedToRoof(id);
      if (walls.empty()) {
        reportError(fit ? tr("この屋根の下に、壁ツールで描いた壁がありません") : tr("この屋根に合わせた壁がありません"));
        return;
      }
      const Status s = fit ? modeler_.fitWallsToRoof(walls, id) : modeler_.releaseWallsFromRoof(walls);
      if (!s) {
        reportError((fit ? tr("壁を屋根に合わせられません: %1") : tr("壁を屋根から外せません: %1"))
                        .arg(userMessage(QString::fromStdString(s.message()))));
      } else {
        setStatus(fit ? tr("壁 %1 枚の上端を屋根に合わせました（Ctrl+Z で戻せます）").arg(walls.size())
                      : tr("壁 %1 枚を、元の高さの平らな上端に戻しました").arg(walls.size()));
      }
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::roofGapsRequested, this, [this](const doc::ObjectId& id) {
    QTimer::singleShot(0, this, [this, id] { closeRoofGaps(id); });
  });
  connect(panel_, &PropertiesPanel::roofEdited, this,
          [this](const doc::ObjectId& id, const QString& key, double value, const QString& kind) {
            QTimer::singleShot(0, this, [this, id, key, value, kind] {
              if (key == QStringLiteral("cut_by_upper_storey")) {  // C1-1 (docs/lanes/roof.md)
                const auto cut = modeler_.cutRoofByUpperStorey(id);
                if (!cut) reportError(tr("屋根を上の階の形で切れません: %1").arg(userMessage(QString::fromStdString(cut.error()))));
                else if (cut->size() > 1) setStatus(tr("屋根を上の階の形で切りました。%1 つの屋根に分かれました（Ctrl+Z で戻せます）").arg(cut->size()));
                else if (const auto now = modeler_.roofInfo(id); now && !now->spec.holes.empty() && now->spec.wallSides.empty())
                  setStatus(tr("屋根を上の階の形で切りました。上の階のまわりを囲む屋根です（Ctrl+Z で戻せます）"));
                else setStatus(tr("屋根を上の階の形で切りました。切った所は「壁に付く辺」です（Ctrl+Z で戻せます）"));
                refreshPanels();
                return;
              }
              if (key == QStringLiteral("join_roofs")) {  // C1-1: roofs that run into each other
                const auto joined = modeler_.joinRoofs({id});
                if (!joined) reportError(tr("屋根を取り合わせられません: %1").arg(userMessage(QString::fromStdString(joined.error()))));
                else setStatus(tr("当たっている屋根 %1 つを取り合わせました。屋根を動かす・変えると取り合わせ直します（Ctrl+Z で戻せます）").arg(joined->size()));
                refreshPanels();
                return;
              }
              if (key == QStringLiteral("release_roof_joins")) {
                if (const Status released = modeler_.releaseRoofJoins({id}); !released)
                  reportError(tr("屋根の取り合わせを外せません: %1").arg(userMessage(QString::fromStdString(released.message()))));
                else setStatus(tr("屋根の取り合わせを外しました。寸法どおりの屋根に戻りました（Ctrl+Z で戻せます）"));
                refreshPanels();
                return;
              }
              if (key == QStringLiteral("flash_roof") || key == QStringLiteral("flashing_rise") || key == QStringLiteral("flashing_width")) {
                // C1-1: the flashing where the roof ends against walls (new, or the one it has with another size).
                const auto had = modeler_.roofFlashing(id);
                const double rise = key == QStringLiteral("flashing_rise") ? value : had ? had->rise : 120.0;
                const double width = key == QStringLiteral("flashing_width") ? value : had ? had->width : 150.0;
                const auto made = modeler_.flashRoof(id, rise, width);
                const auto now = modeler_.roofFlashing(id);
                if (!made || !now) reportError(tr("雨押さえを付けられません: %1").arg(userMessage(QString::fromStdString(made ? std::string() : made.error()))));
                else if (had) setStatus(tr("雨押さえを、立上り %1・幅 %2 に変えました（Ctrl+Z で戻せます）").arg(now->rise).arg(now->width));
                else
                  setStatus(tr("雨押さえを付けました（長さ %1 m、谷 %2 m）。屋根を変える・動かすと付いて来ます（Ctrl+Z で戻せます）")
                                .arg(now->length / 1000.0, 0, 'f', 2)
                                .arg(now->valleyLength / 1000.0, 0, 'f', 2));
                refreshPanels();
                return;
              }
              if (key == QStringLiteral("roof_type")) {  // docs/lanes/rooflayers.md (A8-6): 屋根の構成
                setRoofsType({id}, kind);
                return;
              }
              if (key == QStringLiteral("rafter_layer_fit")) {  // lane nobori4: the 垂木 layer as deep as the frame's 垂木
                const auto done = modeler_.fitRoofRafterLayer({id});
                if (!done) reportError(tr("垂木の層を合わせられません: %1").arg(userMessage(QString::fromStdString(done.error()))));
                else setStatus(tr("垂木の層を %1 mm にしました（同じ構成の屋根がみな変わります。Ctrl+Z で戻せます）").arg(*done));
                refreshPanels();
                return;
              }
              if (key == QStringLiteral("tile_shape") || key == QStringLiteral("tile_nails")) {  // docs/lanes/smallrules.md
                const std::optional<std::string> word = kind.toStdString();
                const auto done = key == QStringLiteral("tile_shape") ? modeler_.setRoofTiles({id}, word, std::nullopt)
                                                                      : modeler_.setRoofTiles({id}, std::nullopt, word);
                if (!done) reportError(tr("瓦を変えられません: %1").arg(userMessage(QString::fromStdString(done.error()))));
                else setStatus(tr("瓦の%1を変えました。申請図の工程 6 の「瓦の留め付け（平部）」で照らします（Ctrl+Z で戻せます）")
                                   .arg(key == QStringLiteral("tile_shape") ? tr("形") : tr("くぎ等の本数")));
                refreshPanels();
                return;
              }
              if (key == QStringLiteral("remove_flashing")) {
                if (const Status removed = modeler_.removeRoofFlashing(id); !removed)
                  reportError(tr("雨押さえを外せません: %1").arg(userMessage(QString::fromStdString(removed.message()))));
                else setStatus(tr("雨押さえを外しました（Ctrl+Z で戻せます）"));
                refreshPanels();
                return;
              }
              const auto info = modeler_.roofInfo(id);
              if (!info) {
                reportError(tr("屋根を変更できません: %1").arg(userMessage(QString::fromStdString(info.error()))));
                refreshPanels();
                return;
              }
              geom::RoofSpec spec = info->spec;
              if (key == QStringLiteral("kind")) spec.kind = kind.toStdString();
              else if (key == QStringLiteral("fall")) {  // lane persona1b (K-06): "x,y"
                const QStringList xy = kind.split(QLatin1Char(','));
                if (xy.size() == 2) {
                  spec.fallX = xy[0].toDouble();
                  spec.fallY = xy[1].toDouble();
                }
              }
              else if (key == QStringLiteral("pitch")) spec.pitch = value;
              else if (key == QStringLiteral("eave")) spec.eave = value;
              else if (key == QStringLiteral("gable_eave")) spec.gableEave = value;
              else if (key == QStringLiteral("thickness")) spec.thickness = value;
              else if (key == QStringLiteral("height")) spec.height = value;
              else if (key == QStringLiteral("gable_sides")) {
                // People count sides from 1; empty: chosen by the program.
                spec.gableSides.clear();
                for (const QString& part : kind.split(QRegularExpression(QStringLiteral("[,、\\s]+")), Qt::SkipEmptyParts)) {
                  bool ok = false;
                  const int side = part.toInt(&ok);
                  if (!ok || side < 1) {
                    reportError(tr("妻の辺は、1 から始まる辺の番号を「1,3」のように入れます"));
                    refreshPanels();
                    return;
                  }
                  spec.gableSides.push_back(side - 1);
                }
              }
              else if (key == QStringLiteral("wall_sides")) {
                spec.wallSides.clear();
                for (const QString& part : kind.split(QRegularExpression(QStringLiteral("[,、\\s]+")), Qt::SkipEmptyParts)) {
                  bool ok = false;
                  const int side = part.toInt(&ok);
                  if (!ok || side < 1) {
                    reportError(tr("壁に付く辺は、1 から始まる辺の番号を「2,3」のように入れます"));
                    refreshPanels();
                    return;
                  }
                  spec.wallSides.push_back(side - 1);
                }
              }
              else if (key == QStringLiteral("fill_holes")) spec.holes.clear();  // C1-1: no roof round an upper storey any more
              else if (key == QStringLiteral("wall_sides_auto")) {
                const std::vector<int> found = modeler_.roofSidesAtWalls(spec);
                if (found.empty()) {
                  reportError(tr("この屋根の外周に沿って、軒の高さより上まで立っている壁が見つかりません"));
                  refreshPanels();
                  return;
                }
                if (found == spec.wallSides) {
                  setStatus(tr("壁に付く辺は、今のままで合っています"));
                  return;
                }
                spec.wallSides = found;
              }
              else if (key == QStringLiteral("side_pitch") || key == QStringLiteral("side_eave")) {
                // docs/160: "side:value" pairs; people count sides from 1; empty: none.
                std::map<int, double>& values = key == QStringLiteral("side_pitch") ? spec.sidePitch : spec.sideEave;
                values.clear();
                QString pairs = kind;
                pairs.replace(QRegularExpression(QStringLiteral("\\s*[:：=]\\s*")), QStringLiteral(":"));
                for (const QString& part : pairs.split(QRegularExpression(QStringLiteral("[,、\\s]+")), Qt::SkipEmptyParts)) {
                  const QStringList pair = part.split(QRegularExpression(QStringLiteral("[:：=]")));
                  bool okSide = false, okValue = false;
                  const int side = pair.value(0).toInt(&okSide);
                  const double value = pair.value(1).toDouble(&okValue);
                  if (pair.size() != 2 || !okSide || !okValue || side < 1) {
                    reportError(tr("辺ごとの値は、辺の番号と値を「1:6, 3:2.5」のように入れます（番号は 1 から）"));
                    refreshPanels();
                    return;
                  }
                  values[side - 1] = value;
                }
              }
              else return;
              const bool frameFollows = frameCanFollowRoof();
              const Status s = modeler_.changeRoof(id, spec);
              if (!s) {
                reportError(tr("屋根を変更できません: %1").arg(userMessage(QString::fromStdString(s.message()))));
                refreshPanels();
              } else if (frameFollows) {
                followRoofWithFrame();
              }
            });
          });
  connect(panel_, &PropertiesPanel::stairEdited, this,
          [this](const doc::ObjectId& id, const QString& key, double value, const QString& text) {
            QTimer::singleShot(0, this, [this, id, key, value, text] {
              const auto info = modeler_.stairInfo(id);
              if (!info) {
                reportError(tr("階段を変更できません: %1").arg(userMessage(QString::fromStdString(info.error()))));
                refreshPanels();
                return;
              }
              geom::StairSpec spec = info->spec;
              if (key == QStringLiteral("width")) spec.width = value;
              else if (key == QStringLiteral("risers")) spec.risers = static_cast<int>(std::lround(value));
              else if (key == QStringLiteral("riser_limit")) spec.riserLimit = value;
              else if (key == QStringLiteral("turn")) spec.turns = {static_cast<int>(std::lround(value))};
              else if (key.startsWith(QStringLiteral("turn"))) {
                // One turn (docs/119): the others keep what they were.
                const int corners = std::max(1, static_cast<int>(spec.path.size()) - 2);
                const int which = key.mid(4).toInt() - 1;
                if (which < 0 || which >= corners) return;
                std::vector<int> turns(static_cast<std::size_t>(corners), 3);
                for (int c = 0; c < corners; ++c)
                  if (!spec.turns.empty()) turns[static_cast<std::size_t>(c)] = spec.turns[std::min<std::size_t>(static_cast<std::size_t>(c), spec.turns.size() - 1)];
                turns[static_cast<std::size_t>(which)] = static_cast<int>(std::lround(value));
                spec.turns = turns;
              }
              else if (key == QStringLiteral("style")) spec.style = text.toStdString();
              else if (key == QStringLiteral("handrail")) {
                spec.handrail = text.toStdString();
                // Lane stairrail1: balusters go with their rail.
                if (spec.handrail == "none" || (spec.handrail != "both" && spec.balusters != "none" && spec.balusters != "both" && spec.balusters != spec.handrail)) spec.balusters = "none";
                else if (spec.balusters == "both") spec.balusters = spec.handrail;
              }
              else if (key == QStringLiteral("balusters") && text == QStringLiteral("open")) {
                const auto open = doc::withOpenSidesRailed(modeler_.document(), spec);
                if (!open) {
                  reportError(tr("階段を変更できません: %1").arg(userMessage(QString::fromStdString(open.error()))));
                  refreshPanels();
                  return;
                }
                spec = open.value();
              }
              else if (key == QStringLiteral("balusters")) {
                spec.balusters = text.toStdString();
                spec.balusterTreads = {};
                if (spec.balusters != "none" && spec.handrail != "both" && spec.handrail != spec.balusters) spec.handrail = spec.handrail == "none" ? spec.balusters : "both";
              }
              else if (key == QStringLiteral("baluster_pitch")) spec.balusterPitch = value;
              else if (key == QStringLiteral("newel_size")) spec.newelSize = value;
              else if (key == QStringLiteral("stringer_inside")) spec.stringerInside = text.toStdString();
              else if (key == QStringLiteral("handrail_height")) spec.handrailHeight = value;
              else if (key == QStringLiteral("stringer")) spec.stringer = text.toStdString();
              else if (key == QStringLiteral("stringer_thickness")) spec.stringerThickness = value;
              else if (key == QStringLiteral("stringer_style")) spec.stringerStyle = text.toStdString();
              else if (key == QStringLiteral("riser_boards")) spec.riserBoards = text == QStringLiteral("true");
              else if (key == QStringLiteral("newels")) spec.newels = text == QStringLiteral("true");
              else if (key == QStringLiteral("nosing")) spec.nosing = value;
              else if (key == QStringLiteral("sweep")) spec.sweep = value;
              else if (key == QStringLiteral("thickness")) spec.thickness = value;
              else if (key == QStringLiteral("rise")) spec.rise = value;
              else if (key == QStringLiteral("reverse")) spec = geom::reversedStair(spec);  // lane blankwalk4
              else return;
              const bool reversed = key == QStringLiteral("reverse");
              if (reversed) modeler_.history().beginGroup("Reverse Stair");
              const Status s = modeler_.changeStair(id, spec);
              if (reversed) {
                if (s) (void)modeler_.openFloorForStair(id);  // (none over it: nothing to open)
                s ? modeler_.history().endGroup() : modeler_.history().abortGroup();
              }
              if (!s) {
                reportError(tr("階段を変更できません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              } else if (const auto now = modeler_.stairInfo(id)) {
                setStatus(tr("階段を変更しました（%1）").arg(StairTool::summary(*now)));
              }
              refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::stairFloorRequested, this, [this](const doc::ObjectId& id, bool open) {
    QTimer::singleShot(0, this, [this, id, open] {
      if (open) {
        const auto slabs = modeler_.openFloorForStair(id);
        if (!slabs) reportError(tr("床に開口をあけられません: %1").arg(userMessage(QString::fromStdString(slabs.error()))));
        else setStatus(tr("上の床 %1 枚に、階段の開口をあけました（Ctrl+Z で戻せます）").arg(slabs->size()));
      } else {
        const Status s = modeler_.closeFloorForStair(id);
        if (!s) reportError(tr("床の開口を閉じられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
        else setStatus(tr("階段のためにあけた床の開口を閉じました"));
      }
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::roofTypesEdited, this, [this](const std::vector<doc::ObjectId>& ids, const QString& type) {
    QTimer::singleShot(0, this, [this, ids, type] { setRoofsType(ids, type); });
  });
  connect(panel_, &PropertiesPanel::levelsAttachmentEdited, this,
          [this](const std::vector<doc::ObjectId>& ids, bool top, const QString& level) {
            QTimer::singleShot(0, this, [this, ids, top, level] {
              const std::optional<std::string> value = level.toStdString();
              const Status s = top ? modeler_.attachToLevels(ids, std::nullopt, value)
                                   : modeler_.attachToLevels(ids, value, std::nullopt);
              if (!s) {
                reportError(tr("レベルに付けられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
                refreshPanels();
              } else {
                setStatus(level.isEmpty() ? tr("壁 %1 枚をレベルから外しました（今の位置のまま）").arg(ids.size())
                                          : tr("壁 %1 枚をレベルに付けました（元に戻す 1 回）。レベルの高さを変えると付いてきます").arg(ids.size()));
              }
            });
          });
  connect(panel_, &PropertiesPanel::levelAttachmentEdited, this,
          [this](const doc::ObjectId& id, bool top, const QString& level) {
            QTimer::singleShot(0, this, [this, id, top, level] {
              const std::optional<std::string> value = level.toStdString();
              const Status s = top ? modeler_.attachToLevels({id}, std::nullopt, value)
                                   : modeler_.attachToLevels({id}, value, std::nullopt);
              if (!s) {
                reportError(tr("レベルに付けられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
                refreshPanels();
              } else {
                setStatus(level.isEmpty() ? tr("レベルから外しました（今の位置のまま）")
                                          : tr("レベルに付けました。レベルの高さを変えると付いてきます"));
              }
            });
          });
  connect(panel_, &PropertiesPanel::wallTypeEdited, this, [this](const doc::ObjectId& id, const QString& type) {
    QTimer::singleShot(0, this, [this, id, type] {
      if (!setWallTypeOfWalls(id, type.toStdString())) refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::doorSwingRequested, this, [this] { activateTool(ToolId::DoorSwing); });
  connect(panel_, &PropertiesPanel::wallMitreEdited, this, [this](const doc::ObjectId& id, bool on) {
    QTimer::singleShot(0, this, [this, id, on] {
      const auto corners = modeler_.mitreWallCorners({id}, on);
      if (!corners) reportError(tr("壁の角を変えられません: %1").arg(userMessage(QString::fromStdString(corners.error()))));
      else
        setStatus(on ? tr("この壁の角を留めにしました（相手の壁にも印がある角だけ。Ctrl+Z で戻せます）")
                     : tr("この壁の角の留めを外しました（Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::openingFittingEdited, this,
          [this](const doc::ObjectId& id, int index, const QString& fitting) {
            QTimer::singleShot(0, this, [this, id, index, fitting] {
              if (!setOpeningFitting(id, index, fitting)) refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::fittingTypeRegistered, this, [this](const doc::ObjectId& id, int index, const QString& fitting) {
    QTimer::singleShot(0, this, [this, id, index, fitting] {
      const nlohmann::json current = nlohmann::json::parse(fitting.toStdString(), nullptr, false);
      const QString suggested = current.is_object() ? QString::fromStdString(current.value("type_name", std::string())) : QString();
      bool ok = false;
      const QString name = QInputDialog::getText(this, tr("建具の型として登録"), tr("型の名前（同じ名前の型があれば、それを直します）"),
                                                 QLineEdit::Normal, suggested, &ok);
      if (!ok || name.trimmed().isEmpty()) return;
      registerFittingType(id, index, fitting, name.trimmed());
    });
  });
  connect(panel_, &PropertiesPanel::fittingTypeRemoved, this, [this](const QString& name) {  // lane mcpaudit2 (remove_fitting_type)
    QTimer::singleShot(0, this, [this, name] {
      const auto unnamed = modeler_.removeFittingType(name.toStdString());
      if (!unnamed) reportError(tr("建具の型の登録を外せません: %1").arg(userMessage(QString::fromStdString(unnamed.error()))));
      else setStatus(tr("建具の型「%1」の登録を外しました（付いていた建具 %2 か所は、寸法も種類もそのまま。Ctrl+Z で戻せます）").arg(name).arg(*unnamed));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::openingMarkEdited, this,
          [this](const doc::ObjectId& id, int index, const QString& mark, const QString& product) {
            QTimer::singleShot(0, this, [this, id, index, mark, product] {
              if (index < 1) return;
              const Status s = modeler_.setOpeningMarks(id, {static_cast<std::size_t>(index)}, mark.toStdString(),
                                                        product.toStdString());
              if (!s) reportError(tr("符号・品番を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else if (mark.isEmpty() && product.isEmpty()) setStatus(tr("開口 %1 の符号を、自動で付ける符号に戻しました").arg(index));
              else setStatus(tr("開口 %1 の符号・品番を決めました（建具表と平面の札に出ます。Ctrl+Z で戻せます）").arg(index));
              refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::openingTypeMatched, this, [this](const doc::ObjectId& id, int index) {
    QTimer::singleShot(0, this, [this, id, index] { matchOpeningType(id, index); });
  });
  connect(panel_, &PropertiesPanel::canopyEdited, this, [this](const doc::ObjectId& id, const QString& key, double value) {
    QTimer::singleShot(0, this, [this, id, key, value] {
      const auto found = modeler_.canopySpec(id);
      if (!found) return;
      doc::Modeler::CanopySpec spec = *found;
      if (key == QStringLiteral("depth")) spec.depth = value;
      else if (key == QStringLiteral("thickness")) spec.thickness = value;
      else if (key == QStringLiteral("extra")) spec.extra = value;
      else if (key == QStringLiteral("above")) spec.above = value;
      const auto changed = modeler_.changeCanopy(id, spec);
      if (!changed) {
        reportError(tr("庇を変えられません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
        refreshPanels();
        return;
      }
      setSelection({*changed});
      setStatus(tr("庇の大きさを変えました（Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::balconyRequested, this, [this](const doc::ObjectId& wall) {
    QTimer::singleShot(0, this, [this, wall] {
      const std::size_t window = selection_.size() == 1 && selection_.front() == wall ? selectedOpening() : 0;  // lane blankwalk4
      const auto spec = modeler_.defaultBalcony(wall, window);
      const auto made = spec ? modeler_.createBalcony(*spec) : Result<doc::ObjectId>::failure(spec.error());
      if (!made) {
        reportError(tr("バルコニーを付けられません: %1").arg(userMessage(QString::fromStdString(made.error()))));
        return;
      }
      setSelection({*made});
      setStatus(tr("バルコニーを付けました（幅 %1・出 %2。掃き出し窓があればその前、無ければ壁の真ん中。位置と大きさは属性で直せます。Ctrl+Z で戻せます）").arg(spec->width, 0, 'f', 0).arg(spec->depth, 0, 'f', 0));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::balconyEdited, this, [this](const doc::ObjectId& id, const QString& key, double value, const QString& text) {
    QTimer::singleShot(0, this, [this, id, key, value, text] {
      const auto found = modeler_.balconySpec(id);
      if (!found) return;
      doc::Modeler::BalconySpec spec = *found;
      if (key == QStringLiteral("along")) spec.along = value;
      else if (key == QStringLiteral("width")) spec.width = value;
      else if (key == QStringLiteral("depth")) spec.depth = value;
      else if (key == QStringLiteral("top")) spec.top = value;
      else if (key == QStringLiteral("thickness")) spec.thickness = value;
      else if (key == QStringLiteral("rail_height")) spec.railHeight = value;
      else if (key == QStringLiteral("side")) spec.side = text.toInt() >= 0 ? 1 : -1;
      else if (key == QStringLiteral("rail")) spec.rail = text.toStdString();
      else if (key == QStringLiteral("floor_area")) spec.floorArea = text.toStdString();
      else if (key == QStringLiteral("posts")) spec.posts = text.toInt();
      else if (key == QStringLiteral("post_size")) spec.postSize = value;
      else if (key == QStringLiteral("wrap")) spec.wrap = text.toStdString();
      else if (key == QStringLiteral("wrap_length")) spec.wrapLength = value;
      else if (key == QStringLiteral("waterproof")) spec.waterproof = text.toStdString();  // lane persona3a (K-11)
      else if (key == QStringLiteral("drain")) spec.drain = text.toStdString();
      else return;
      const auto changed = modeler_.changeBalcony(id, spec);
      if (!changed) {
        reportError(tr("バルコニーを変えられません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
        refreshPanels();
        return;
      }
      setSelection({*changed});
      setStatus(tr("バルコニーを変えました（Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::bayWindowRequested, this, [this](const doc::ObjectId& id, int index) {
    QTimer::singleShot(0, this, [this, id, index] { showBayWindowDialog(id, index); });  // docs/lanes/baywindow.md
  });
  connect(panel_, &PropertiesPanel::roofPartsRequested, this, [this](const doc::ObjectId& id) {
    QTimer::singleShot(0, this, [this, id] { showRoofPartsDialog(id); });  // docs/lanes/roofparts1.md
  });
  // docs/lanes/roofmat1.md
  connect(panel_, &PropertiesPanel::roofMembersRequested, this, [this](const doc::ObjectId& id) {
    QTimer::singleShot(0, this, [this, id] { showRoofMembersDialog(id); });
  });
  connect(panel_, &PropertiesPanel::roofMembersEdited, this, [this](const QString& args) {
    QString why;
    if (!setRoofMembers(args.toStdString(), &why)) {
      reportError(why);
      refreshPanels();  // the fields say what stands
    }
  });
  connect(panel_, &PropertiesPanel::roofMemberRefused, this, [this](const QString& why) { reportError(why); });
  connect(panel_, &PropertiesPanel::structuralMaterialsRequested, this, [this] { QTimer::singleShot(0, this, [this] { showStructureInputsDialog(0); }); });
  connect(panel_, &PropertiesPanel::porchRequested, this, [this](const doc::ObjectId& id, int index, const QString& type) {
    QTimer::singleShot(0, this, [this, id, index, type] { showPorchDialog(id, index, type); });  // docs/lanes/porch.md
  });
  connect(panel_, &PropertiesPanel::canopyRequested, this, [this](const doc::ObjectId& id, int index) {
    QTimer::singleShot(0, this, [this, id, index] {
      if (index < 1) return;
      const auto made = modeler_.makeCanopy(id, static_cast<std::size_t>(index), {});
      if (!made) {
        reportError(tr("庇を付けられません: %1").arg(userMessage(QString::fromStdString(made.error()))));
        return;
      }
      setStatus(tr("開口 %1 に庇を付けました（出 600。Ctrl+Z で戻せます）").arg(index));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::typeNameEdited, this, [this](const doc::ObjectId& id, const QString& name) {
    QTimer::singleShot(0, this, [this, id, name] {
      const Status s = modeler_.setTypeName({id}, name.toStdString());
      if (!s) reportError(tr("種類名を付けられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(name.isEmpty() ? tr("種類名を外しました") : tr("種類名「%1」を付けました（同じ名前の物が 1 つの種類です）").arg(name));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::typeRegistered, this, [this](const doc::ObjectId& id) {
    QTimer::singleShot(0, this, [this, id] {
      const auto changed = modeler_.registerElementType(id);
      if (!changed) reportError(tr("種類を登録できません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
      else setStatus(tr("種類を登録しました（同じ種類のほか %1 個も同じ値に。Ctrl+Z で戻せます）").arg(*changed));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::typeMatched, this, [this](const doc::ObjectId& id) {
    QTimer::singleShot(0, this, [this, id] {
      const auto changed = modeler_.matchElementType(id);
      if (!changed) reportError(tr("同じ種類を揃えられません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
      else setStatus(tr("同じ種類の %1 個を、これと同じにしました（Ctrl+Z で戻せます）").arg(*changed));
      refreshPanels();
    });
  });
  // docs/204: daylight and ventilation inputs (docs/203) from the properties.
  connect(panel_, &PropertiesPanel::roomDaylightEdited, this,
          [this](const doc::ObjectId& id, const QString& kind, const QString& ventilation) {
            QTimer::singleShot(0, this, [this, id, kind, ventilation] {
              const Status s = modeler_.setRoomDaylight(id, kind.toStdString(), ventilation.toStdString());
              if (!s) reportError(tr("居室の区分を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("居室の区分・換気を決めました（申請図の工程の「4 居室・採光・換気」に出ます。Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  // docs/lanes/permit-gaps.md: the 鋼製束 product for the selected steel floor posts.
  connect(panel_, &PropertiesPanel::floorPostProductChosen, this,
          [this](const std::vector<doc::ObjectId>& ids, const QString& product) {
            QTimer::singleShot(0, this, [this, ids, product] {
              const Status s = modeler_.setFloorPostProduct(ids, product.toStdString());
              if (!s) reportError(tr("鋼製束の製品を選べません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("鋼製束 %1 本の製品を決めました（申請図の工程の「8 基礎」の土台・柱の支えで照らします。Ctrl+Z で戻せます）")
                                 .arg(ids.size()));
              refreshPanels();
            });
          });
  // Lane fix3 (docs/lanes/fix3.md): the 金物 put at the selected columns' ends (set_column_joints, one undo step).
  connect(panel_, &PropertiesPanel::columnJointsChosen, this, [this](const QString& items) {
    QTimer::singleShot(0, this, [this, items] {
      std::map<std::string, std::string> map;
      const nlohmann::json j = nlohmann::json::parse(items.toStdString(), nullptr, false);
      if (j.is_object())
        for (auto it = j.begin(); it != j.end(); ++it) map[it.key()] = it->is_string() ? it->get<std::string>() : std::string();
      const Status s = modeler_.setColumnJoints(map);
      if (!s) reportError(tr("柱頭・柱脚の金物を決められません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(tr("柱の端 %1 か所の金物を決めました（N値と照らします：柱頭柱脚金物算定表・構造の確かめ。Ctrl+Z で戻せます）").arg(map.size()));
      refreshPanels();
    });
  });
  // Lane bearingwall (M-5): 耐力壁を入れる from the properties panel (the selected wall's interval or two columns).
  connect(panel_, &PropertiesPanel::bearingWallRequested, this, [this](const QString& args) {
    QTimer::singleShot(0, this, [this, args] { putBearingWall(args.toStdString()); });
  });
  // Lane gui2 (docs/453 §2.3): 耐力壁を外す from the properties panel (a member made for it, or the wall it is on).
  connect(panel_, &PropertiesPanel::frameMemberSectionRequested, this, [this] {  // lane blankwalk6
    QTimer::singleShot(0, this, [this] { changeFrameMemberSections(selection_); });
  });
  connect(panel_, &PropertiesPanel::bearingWallRemoveRequested, this, [this](const QString& id) {
    QTimer::singleShot(0, this, [this, id] { removeBearingWall(id.toStdString()); });
  });
  // Lane wallframe (M-6): 壁から架構を作る from the properties panel (walls selected).
  connect(panel_, &PropertiesPanel::roofFrameRequested, this, [this] { QTimer::singleShot(0, this, [this] { remakeFrameOffRoof(); }); });  // lane roofux1fix
  connect(panel_, &PropertiesPanel::wallFrameRequested, this, [this](const QString& options) {
    QTimer::singleShot(0, this, [this, options] { makeFrameFromWalls(options); });
  });
  connect(panel_, &PropertiesPanel::woodJointPlacesRequested, this, [this](const std::vector<doc::ObjectId>& ids) {  // lane jointsize1
    QTimer::singleShot(0, this, [this, ids] { showWoodJointPlacesDialog(ids); });
  });
  // Lane frame238 (B): the joint (継手の形・緊結) or the cross brace's reinforcement for the selected members.
  connect(panel_, &PropertiesPanel::frameJointChosen, this,
          [this](const std::vector<doc::ObjectId>& ids, const QString& spec, const QString& product, const QString& source,
                 bool wholeRole, double capacityKn) {
            QTimer::singleShot(0, this, [this, ids, spec, product, source, wholeRole, capacityKn] {
              const auto text = construction::frameJointsWith(modeler_.document(), ids, spec.toStdString(),
                                                              product.toStdString(), source.toStdString(), wholeRole, capacityKn);
              const Status s = text ? modeler_.setFrameJointsText(*text) : Status::failure(text.error());
              if (!s) reportError(tr("継手・補強を選べません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(spec.isEmpty() ? tr("継手・補強の選びを外しました（Ctrl+Z で戻せます）")
                                            : tr("継手・補強を決めました（%1。架構チェックの COM-03・COM-01 と、梁の検討が読みます。Ctrl+Z で戻せます）")
                                                  .arg(wholeRole ? tr("同じ役割の全部") : tr("%1 本").arg(ids.size())));
              refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::openingDaylightEdited, this,
          [this](const doc::ObjectId& id, int index, double factor, const QString& basis, double ventilation) {
            QTimer::singleShot(0, this, [this, id, index, factor, basis, ventilation] {
              if (index < 1) return;
              const Status s = modeler_.setOpeningDaylight(id, {static_cast<std::size_t>(index)}, factor,
                                                           basis.toStdString(), ventilation);
              if (!s) reportError(tr("採光・換気の値を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("開口 %1 の採光補正係数・換気の面積を決めました（Ctrl+Z で戻せます）").arg(index));
              refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::roomVentilationEdited, this,
          [this](const doc::ObjectId& id, const QString& joinedWith, double fan, bool joinChanged) {
            QTimer::singleShot(0, this, [this, id, joinedWith, fan, joinChanged] {
              // docs/213: the partner is kept unless it was changed (Modeler: NaN keeps the airflow).
              std::string partner = joinedWith.toStdString();
              if (!joinChanged) {
                if (const doc::Object* o = modeler_.document().find(id)) {
                  const auto it = o->attributes.find("room_daylight");
                  if (it != o->attributes.end()) {
                    const auto j = nlohmann::json::parse(it->second, nullptr, false);
                    if (j.is_object()) partner = j.value("joined_with", std::string());
                  }
                }
              }
              const Status s = modeler_.setRoomVentilation(id, partner, fan);
              if (!s) reportError(tr("一続きの室・機械換気を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(joinChanged ? tr("一続きの室を決めました（相手の室にも入ります。Ctrl+Z で戻せます）")
                                         : tr("機械換気の量を決めました（Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::roomFanUnitEdited, this, [this](const doc::ObjectId& id, const QString& unit) {
    QTimer::singleShot(0, this, [this, id, unit] {
      std::string partner;
      if (const doc::Object* o = modeler_.document().find(id)) {
        const auto it = o->attributes.find("room_daylight");
        if (it != o->attributes.end()) {
          const auto j = nlohmann::json::parse(it->second, nullptr, false);
          if (j.is_object()) partner = j.value("joined_with", std::string());
        }
      }
      const Status s = modeler_.setRoomVentilation(id, partner, std::numeric_limits<double>::quiet_NaN(), unit.toStdString());
      if (!s) reportError(tr("換気設備の名前を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(tr("換気設備の名前を決めました（同じ名前の室は1台として合計で比べます。Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  // A2-3: the kind, air pressure (告示274号 第1 三) and capacity (第1 一) of the room's mechanical ventilation.
  connect(panel_, &PropertiesPanel::roomVentilationBasisEdited, this,
          [this](const doc::ObjectId& id, const QString& method, const QString& pressure, const QString& capacity,
                 const QString& basis) {
            QTimer::singleShot(0, this, [this, id, method, pressure, capacity, basis] {
              std::string partner;
              if (const doc::Object* o = modeler_.document().find(id)) {
                const auto it = o->attributes.find("room_daylight");
                if (it != o->attributes.end()) {
                  const auto j = nlohmann::json::parse(it->second, nullptr, false);
                  if (j.is_object()) partner = j.value("joined_with", std::string());
                }
              }
              const doc::Modeler::VentilationBasis given{method.toStdString(), pressure.toStdString(),
                                                         capacity.toStdString(), basis.toStdString()};
              const Status s = modeler_.setRoomVentilation(id, partner, std::numeric_limits<double>::quiet_NaN(),
                                                           std::nullopt, given);
              if (!s) reportError(tr("換気の方式・空気圧・能力の確かめ方を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("換気の方式・空気圧・能力の確かめ方を決めました（同じ換気設備の室にも入ります。Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  // Lane uxwalk1: one of these for several rooms: what each has of the others stays; one undo step.
  connect(panel_, &PropertiesPanel::roomsVentilationEdited, this,
          [this](const std::vector<doc::ObjectId>& ids, const QString& key, const QString& value) {
            QTimer::singleShot(0, this, [this, ids, key, value] {
              modeler_.history().beginGroup("Room Ventilation");
              Status s = Status::success();
              for (const doc::ObjectId& id : ids) {
                const doc::Object* o = modeler_.document().find(id);
                if (!o) continue;
                const auto it = o->attributes.find("room_daylight");
                auto j = it == o->attributes.end() ? nlohmann::json() : nlohmann::json::parse(it->second, nullptr, false);
                if (!j.is_object()) j = nlohmann::json::object();
                const auto of = [&](const char* k) { return key == QLatin1String(k) ? value.toStdString() : j.value(k, std::string()); };
                const doc::Modeler::VentilationBasis given{of("vent_method"), of("vent_pressure"), of("vent_capacity"), of("vent_capacity_basis")};
                const double fan = key == QLatin1String("fan_m3h") ? value.toDouble() : std::numeric_limits<double>::quiet_NaN();  // lane base522
                const auto unit = key == QLatin1String("fan_unit") ? std::optional<std::string>(value.toStdString()) : std::nullopt;
                s = modeler_.setRoomVentilation(id, j.value("joined_with", std::string()), fan, unit, given);
                if (!s) break;
              }
              if (s) modeler_.history().endGroup();
              else modeler_.history().abortGroup();
              if (!s) reportError(tr("換気の方式・空気圧・能力の確かめ方を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("%1 室の換気の入力を変えました（Ctrl+Z で 1 回で戻せます）").arg(ids.size()));
              refreshPanels();
            });
          });
  // docs/lanes/vent2.md: 告示273号 and 令第20条の3's kitchen / other, for this room only.
  connect(panel_, &PropertiesPanel::roomVentilationRouteEdited, this,
          [this](const doc::ObjectId& id, const QString& route, double openM2, const QString& shinkabe, const QString& fireRoom) {
            QTimer::singleShot(0, this, [this, id, route, openM2, shinkabe, fireRoom] {
              std::string partner;
              if (const doc::Object* o = modeler_.document().find(id)) {
                const auto it = o->attributes.find("room_daylight");
                if (it != o->attributes.end()) {
                  const auto j = nlohmann::json::parse(it->second, nullptr, false);
                  if (j.is_object()) partner = j.value("joined_with", std::string());
                }
              }
              doc::Modeler::VentilationBasis given;
              given.hchoRoute = route.toStdString();
              given.hchoShinkabe = shinkabe.toStdString();
              given.fireRoom = fireRoom.toStdString();
              given.hchoOpenM2 = openM2;
              const Status s = modeler_.setRoomVentilation(id, partner, std::numeric_limits<double>::quiet_NaN(),
                                                           std::nullopt, given);
              if (!s) reportError(tr("告示273号・火を使用する室の区分を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("告示273号・火を使用する室の区分を決めました（この室だけ。Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  // Lane hdraw (docs/439): a room in the whole house's ventilation table or not.
  connect(panel_, &PropertiesPanel::roomWholeHouseEdited, this, [this](const doc::ObjectId& id, const QString& value) {
    QTimer::singleShot(0, this, [this, id, value] {
      std::string partner;
      if (const doc::Object* o = modeler_.document().find(id)) {
        const auto it = o->attributes.find("room_daylight");
        const auto j = it == o->attributes.end() ? nlohmann::json() : nlohmann::json::parse(it->second, nullptr, false);
        if (j.is_object()) partner = j.value("joined_with", std::string());
      }
      doc::Modeler::VentilationBasis given;
      given.wholeHouse = value.toStdString();
      const Status s = modeler_.setRoomVentilation(id, partner, std::numeric_limits<double>::quiet_NaN(), std::nullopt, given);
      if (!s) reportError(tr("全体の換気の計算に入れるかを変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(tr("全体の換気の計算に入れるかを決めました（この室だけ。Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::roomSmokeEdited, this, [this](const doc::ObjectId& id, const QString& exemption, const QString& source) {
    QTimer::singleShot(0, this, [this, id, exemption, source] {  // lane energyfix
      const Status s = modeler_.setRoomSmoke(id, exemption.toStdString(), source.toStdString());
      if (!s) reportError(tr("排煙の扱いを変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(exemption.isEmpty() ? tr("排煙の扱いを未入力に戻しました（Ctrl+Z で戻せます）")
                                         : tr("排煙の扱いを入れました（採光・換気計算表に出ます。Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::detailDrawingEdited, this, [this](const doc::ObjectId& id, bool on) {
    QTimer::singleShot(0, this, [this, id, on] { setDetailDrawingOf(id, on); });  // A6-6 (docs/lanes/kanabakari.md)
  });
  connect(panel_, &PropertiesPanel::ventilationCalcRequested, this, [this](const doc::ObjectId& id) {
    QTimer::singleShot(0, this, [this, id] { showVentilationCalcDialog(id); });  // A2-6 (docs/lanes/vent3.md)
  });
  connect(panel_, &PropertiesPanel::envelopeInputEdited, this,
          [this](const doc::ObjectId& id, const QString& key, const QString& value) {
            QTimer::singleShot(0, this, [this, id, key, value] {  // docs/lanes/energy1.md (A3-2 段1)
              doc::EnvelopeEdit edit;
              edit.id = id;
              const std::string v = value.toStdString();
              if (key == QStringLiteral("adjacent")) edit.adjacent = v;
              else if (key == QStringLiteral("method")) edit.method = v;
              else if (key == QStringLiteral("earth_floor")) edit.earthFloor = v;
              const Status s = doc::setEnvelopeInputs(modeler_, {edit});
              if (!s) reportError(tr("外皮の入力を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(value.isEmpty() ? tr("外皮の入力を推しに戻しました（Ctrl+Z で戻せます）")
                                             : tr("外皮の入力を変えました（外皮の入力表に出ます。Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::insulationRequested, this, [this] {
    QTimer::singleShot(0, this, [this] { showInsulationDialog(); });
  });
  connect(panel_, &PropertiesPanel::openingPerformanceRequested, this, [this](const doc::ObjectId& id, int index) {
    QTimer::singleShot(0, this, [this, id, index] { showOpeningPerformanceDialog(id, index); });
  });
  connect(panel_, &PropertiesPanel::openingSashRequested, this, [this](const doc::ObjectId& id, int index) {
    QTimer::singleShot(0, this, [this, id, index] { showSashDialog(id, index); });  // docs/lanes/sash.md
  });
  connect(panel_, &PropertiesPanel::openingFireRequested, this, [this](const doc::ObjectId& id, int index) {
    QTimer::singleShot(0, this, [this, id, index] { showOpeningFireDialog(id, index); });  // docs/367
  });
  connectOpeningNoFitting();  // lane smallfix8
  connect(panel_, &PropertiesPanel::openingGlassEdited, this, [this](const doc::ObjectId& id, int index, double glass) {  // lane reviewfix1
    QTimer::singleShot(0, this, [this, id, index, glass] {
      if (index < 1) return;
      const double keep = std::numeric_limits<double>::quiet_NaN();
      const Status s = modeler_.setOpeningDaylight(id, {static_cast<std::size_t>(index)}, keep, "", keep, glass);
      if (!s) reportError(tr("ガラスの面積を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(glass >= 0 ? tr("開口 %1 の採光をガラスの面積で数えます（Ctrl+Z で戻せます）").arg(index)
                                : tr("開口 %1 のガラスの面積を消しました（採光は戸の全面で数えます）").arg(index));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::openingVerandaEdited, this, [this](const doc::ObjectId& id, int index, bool veranda) {
    QTimer::singleShot(0, this, [this, id, index, veranda] {
      if (index < 1) return;
      const Status s = modeler_.setOpeningVeranda(id, {static_cast<std::size_t>(index)}, veranda);
      if (!s) reportError(tr("縁側を変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(veranda ? tr("開口 %1 の外に縁側あり（採光補正係数は ×0.7。Ctrl+Z で戻せます）").arg(index)
                             : tr("開口 %1 の縁側を外しました").arg(index));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::roomFinishEdited, this,
          [this](const doc::ObjectId& id, const QString& key, const QString& text, double value) {
            QTimer::singleShot(0, this, [this, id, key, text, value] {
              const doc::Object* marker = modeler_.document().find(id);
              if (!marker) return;
              if (key == QStringLiteral("earth_floor")) {  // docs/lanes/doma.md: 土間にする / 外す
                if (text == QStringLiteral("remove")) removeEarthFloorOf(id);
                else showEarthFloorDialog(id);
                return;
              }
              if (key == QStringLiteral("lower_floor")) {  // docs/lanes/refbuild3.md
                if (text == QStringLiteral("remove")) restoreFloorOf(id);
                else showLowerFloorDialog(id);
                return;
              }
              doc::RoomFinish finish = doc::roomFinishOf(*marker);
              const std::string word = text.trimmed().toStdString();
              if (key.startsWith(QStringLiteral("earth_floor_"))) {  // lane housefix2: a part's earth floor's own finish
                const auto done = doc::setEarthFloorFinish(modeler_, nlohmann::json{{"room", id}, {key.mid(12).toStdString(), word}}.dump());
                if (!done) reportError(tr("室の仕上げを変えられません: %1").arg(userMessage(QString::fromStdString(done.error()))));
                refreshPanels();
                return;
              }
              if (key == QStringLiteral("use")) finish.use = word;
              else if (key == QStringLiteral("floor")) finish.floor = word;
              else if (key == QStringLiteral("wall")) finish.wall = word;
              else if (key == QStringLiteral("ceiling")) finish.ceiling = word;
              else if (key == QStringLiteral("floor_base")) finish.floorBase = word;  // lane sheetnotes
              else if (key == QStringLiteral("wall_base")) finish.wallBase = word;
              else if (key == QStringLiteral("ceiling_base")) finish.ceilingBase = word;
              else if (key == QStringLiteral("skirting")) finish.skirting = word;
              else if (key == QStringLiteral("cornice")) finish.cornice = word;
              else if (key == QStringLiteral("fittings")) finish.fittings = word;  // lane hlast
              else if (key == QStringLiteral("floor_direction")) finish.floorDirection = word;  // lane fitout1
              else if (key == QStringLiteral("floor_start")) finish.floorStart = word;
              else if (key == QStringLiteral("ceiling_direction")) finish.ceilingDirection = word;
              else if (key == QStringLiteral("ceiling_start")) finish.ceilingStart = word;
              else if (key == QStringLiteral("ceiling_height")) finish.ceilingHeight = value;
              else if (key == QStringLiteral("no_ceiling")) finish.noCeiling = value > 0.5;  // docs/lanes/smallrules.md
              else if (key == QStringLiteral("ceiling_shape")) {  // lane nobori4: 水平／勾配
                if (finish.slopedCeiling == (word == "sloped")) return;
                finish.slopedCeiling = word == "sloped";
              }
              else if (key == QStringLiteral("use_class")) {  // docs/325: "08440 物品販売業を営む店舗", or empty
                const QString all = QString::fromStdString(word);
                static const QRegularExpression blank(QStringLiteral("[ \\t\\x{3000}]"));  // a space, also full-width
                const auto space = all.indexOf(blank);
                finish.useCode = (space < 0 ? all : all.left(space)).toStdString();
                finish.useName = space < 0 ? std::string() : all.mid(space).trimmed().toStdString();
              }
              else if (key == QStringLiteral("floor_offset")) {  // docs/321
                if (word.empty()) finish.floorOffset.reset();
                else {
                  bool okay = false;
                  const double offset = QString::fromStdString(word).toDouble(&okay);
                  if (!okay) {
                    reportError(tr("床の高さは数値（mm）で入れます"));
                    refreshPanels();
                    return;
                  }
                  finish.floorOffset = offset;
                }
              }
              else if (key == QStringLiteral("ratio_part")) {
                if (finish.ratioPart == word) return;
                finish.ratioPart = word;
              }
              else if (key == QStringLiteral("kind")) {  // A3-5 (docs/lanes/energy2.md): empty: guessed from the name again
                if (finish.kind == word) return;
                finish.kind = word;
              }
              else return;
              const Status s = modeler_.setRoomFinish(id, finish);
              if (!s) reportError(tr("仕上げを変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
              else setStatus(tr("室の用途・仕上げを変えました（仕上げ表に出ます。Ctrl+Z で戻せます）"));
              refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::bearingWallsRequested, this, [this] { QTimer::singleShot(0, this, [this] { showBearingWallDialog(); }); });
  connect(panel_, &PropertiesPanel::roomsFinishEdited, this, [this](const std::vector<doc::ObjectId>& ids, const QString& key, const QString& text) {
    QTimer::singleShot(0, this, [this, ids, key, text] {
      nlohmann::json args = {{"ids", ids}};
      const std::string name = key.toStdString();
      if (key == QStringLiteral("ceiling_height")) args[name] = text.toDouble();
      else args[name] = text.trimmed().toStdString();
      const auto done = nlohmann::json::parse(aiBridge_->executeForPerson(nlohmann::json{{"command", "set_room_finish"}, {"args", args}}.dump()));
      if (!done.value("ok", false)) reportError(tr("仕上げを変えられません（何も変えていません）: %1").arg(userMessage(QString::fromStdString(done.value("error", std::string())))));
      else setStatus(tr("%1 室の仕上げをまとめて変えました（Ctrl+Z で 1 回で戻せます）").arg(ids.size()));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::roomCeilingRequested, this, [this](const doc::ObjectId& id) {
    QTimer::singleShot(0, this, [this, id] {
      const auto made = modeler_.makeCeilings({id});
      if (!made) reportError(tr("天井を作れません: %1").arg(userMessage(QString::fromStdString(made.error()))));
      else setStatus(tr("天井を作りました（天井高の所、壁の面の内側。Ctrl+Z で戻せます）"));
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::openingPlaced, this,
          [this](const doc::ObjectId& id, int index, double offset, double sill) {
            QTimer::singleShot(0, this, [this, id, index, offset, sill] {
              if (!keepingOpening(id, index, [&] { return placeOpening(id, index, offset, sill); })) refreshPanels();
            });
          });
  connect(panel_, &PropertiesPanel::openingRemoved, this, [this](const doc::ObjectId& id, int index) {
    QTimer::singleShot(0, this, [this, id, index] {
      if (!removeOpening(id, index)) refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::openingSizeEdited, this,
          [this](const doc::ObjectId& id, int index, double width, double height) {
            QTimer::singleShot(0, this, [this, id, index, width, height] {
              if (!keepingOpening(id, index, [&] { return resizeOpening(id, index, width, height); })) refreshPanels();
            });
          });
  // Lane slopewin1 (docs/lanes/slopewin1.md): its top edge not level.
  connect(panel_, &PropertiesPanel::openingTopEdited, this, [this](const doc::ObjectId& id, int index, double left, double right) {
    QTimer::singleShot(0, this, [this, id, index, left, right] {
      if (!keepingOpening(id, index, [&] { return slopeOpening(id, index, left, right); })) refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::openingTopUnderRequested, this, [this](const doc::ObjectId& id, int index, const QString& under) {
    QTimer::singleShot(0, this, [this, id, index, under] {
      const auto to = doc::openingTopUnder(modeler_.document(), id, static_cast<std::size_t>(index), under.toStdString(), std::nullopt);
      if (!to) reportError(QString::fromStdString(to.error()));
      else slopeOpening(id, index, to->first, to->second);
      refreshPanels();
    });
  });
  connect(panel_, &PropertiesPanel::lockToggled, this, [this](const doc::ObjectId& id, bool locked) {
    QTimer::singleShot(0, this, [this, id, locked] { report(modeler_.setLocked({id}, locked)); });
  });
  connect(panel_, &PropertiesPanel::visibilityToggled, this,
          [this](const doc::ObjectId& id, bool visible) {
            QTimer::singleShot(0, this, [this, id, visible] { modeler_.setVisible(id, visible); });
          });
}

void MainWindow::buildMenus() {
  // --- File
  QMenu* file = menuBar()->addMenu(tr("ファイル(&F)"));
  file->addAction(tr("新規(&N)"), QKeySequence::New, this, [this] {
    newDocument();
    if (currentPath_.isEmpty() && modeler_.document().objects().empty()) startNewProject(false);  // lane wording (U-11)
  });
  file->addAction(tr("開く(&O)..."), QKeySequence::Open, this, &MainWindow::open);
  replacedAction_ = file->addAction(tr("置き換える前の作業に戻す"), this, &MainWindow::returnToReplaced);
  replacedAction_->setObjectName(QStringLiteral("returnToReplacedAction"));
  replacedAction_->setToolTip(tr("つないだ AI がほかのファイルを開いた時に残した、保存していなかった作業を開きます（30 日残ります）"));
  connect(file, &QMenu::aboutToShow, this, [this] { replacedAction_->setEnabled(!replacedWorks().empty()); });
  file->addAction(tr("保存(&S)"), QKeySequence::Save, this, &MainWindow::save);
  file->addAction(tr("名前を付けて保存(&A)..."), QKeySequence::SaveAs, this, &MainWindow::saveAs)
      ->setObjectName(QStringLiteral("saveAsAction"));
  QMenu* recent = file->addMenu(tr("最近使ったファイル"));
  recent->setObjectName(QStringLiteral("recentFilesMenu"));
  connect(recent, &QMenu::aboutToShow, this, [this, recent] { fillRecentFilesMenu(recent); });
  file->addSeparator();
  file->addAction(tr("インポート..."),this,&MainWindow::importFile);
  file->addAction(tr("エクスポート..."),this,&MainWindow::exportFile);
  // docs/186: a SketchUp file written from here and changed in SketchUp, back into the model.
  if(geom::skpAvailable()) {
    auto* sync=file->addAction(tr("SketchUp で直した物を戻す..."),this,[this]{syncSkpFile();});
    sync->setObjectName(QStringLiteral("syncSkpAction"));
    sync->setToolTip(tr("SketchBRep から書き出した .skp を SketchUp で直した後に選ぶと、動かした物は同じだけ動かし（壁は壁のまま）、"
                        "新しく描いた物は足します。形を変えた物と消した物は、どうするか聞きます"));
  }
  addDrawingSetMenu(file);  // lane drawhub: 図面一式... (the one door of the drawing set: its preview; DrawingSetMenu.cpp)
  auto* site = file->addMenu(tr("敷地・配置図"));
  site->addAction(tr("選んだ輪郭を敷地境界にする..."), this, &MainWindow::showSiteBoundaryDialog)
      ->setObjectName(QStringLiteral("setSiteBoundaryAction"));
  site->addAction(tr("敷地境界の指定を解除"), this, [this] {
    if (report(modeler_.setSiteBoundary(std::nullopt))) setStatus(tr("敷地境界の指定を解除しました"));
  });
  site->addAction(tr("道路・接道情報..."), this, &MainWindow::showSiteRoadDialog)
      ->setObjectName(QStringLiteral("siteRoadAction"));
  // docs/206: the group of use zones, for the daylight factor (令 20 条 2 項, docs/205).
  site->addAction(tr("用途地域の区分..."), this, [this] {
    const auto& boundary = modeler_.document().settings().siteBoundary;
    if (!boundary) {
      reportError(tr("先に敷地境界を指定します（線 L か矩形 R で敷地を描いて閉じ、選んでから 申請 › 敷地・配置図 › 選んだ輪郭を敷地境界にする）"));
      return;
    }
    const doc::Object* outline = modeler_.document().find(boundary->outline);
    const auto attribute = [&](const char* key) {
      const auto it = outline ? outline->attributes.find(key) : decltype(outline->attributes.end()){};
      return outline && it != outline->attributes.end() ? QString::fromStdString(it->second) : QString();
    };
    const QStringList codes{QStringLiteral("residential"), QStringLiteral("industrial"), QStringLiteral("commercial"), QString()};
    const QStringList labels{tr("住居系（第一種・第二種低層住居専用、第一種・第二種中高層住居専用、第一種・第二種住居、準住居、田園住居）"),
                             tr("工業系（準工業、工業、工業専用）"), tr("商業系・指定なし（近隣商業、商業、用途地域の指定のない区域）"),
                             tr("未入力にする")};
    const int now = std::max(0, static_cast<int>(codes.indexOf(attribute("use_zone"))));
    // Lane blankwalk2 (S5): the 用途地域 of the 計画概要 (or of the height limits) is in one of the three groups.
    std::optional<SameAs> same;
    const auto outlined = doc::projectOutline(modeler_.document());
    const auto heights = doc::siteHeightConditions(modeler_.document());
    const auto district = outlined.find("use_district");
    const bool inOutline = district != outlined.end() && !district->second.empty();
    if (const std::string code = inOutline ? district->second : heights.zone; !code.empty())
      for (const auto& [zoneCode, zoneName] : doc::heightZoneChoices())
        if (zoneCode == code) {
          const int group = code == "quasi_industrial" || code == "industrial" || code == "exclusive_industrial" ? 1
                            : code == "neighborhood_commercial" || code == "commercial" || code == "none" ? 2 : 0;
          const auto noted = outlined.find("source");
          same = SameAs{(inOutline ? tr("計画概要と同じにする（%1）") : tr("高さ制限の条件と同じにする（%1）")).arg(QString::fromStdString(zoneName)), group,
                        QString::fromStdString(!inOutline ? heights.source : noted == outlined.end() ? std::string() : noted->second)};
        }
    // Lane persona1b (F-06): the group and its source in one window.
    const auto given = askChoiceWithSource(this, tr("用途地域の区分"), tr("採光補正係数の式（施行令 第 20 条 2 項 1〜3 号）を選ぶ区分です。"),
                                           tr("区分"), labels, attribute("use_zone").isEmpty() ? 3 : now,  // lane uxreview2: OK registered 住居系 nobody had chosen
                                           tr("確認に使った資料（都市計画図など）"), attribute("use_zone_source"), true,
                                           static_cast<int>(codes.size()) - 1, same);  // lane trialwalk1: refused after it had closed
    if (!given) return;
    const QString zone = codes.at(given->choice);
    const QString source = zone.isEmpty() ? QString() : given->source;
    if (report(modeler_.setSiteZone(zone.toStdString(), source.toStdString())))
      setStatus(zone.isEmpty() ? tr("用途地域の区分を未入力にしました") : tr("用途地域の区分を決めました（Ctrl+Z で戻せます）"));
  })->setObjectName(QStringLiteral("siteZoneAction"));
  site->addAction(tr("防火区画・開口部の確認..."), this, &MainWindow::showFireCompartmentReview)
      ->setObjectName(QStringLiteral("fireCompartmentReviewAction"));
  site->addAction(tr("延焼ライン・防火設備の確認..."), this, &MainWindow::showFireSpreadReview)
      ->setObjectName(QStringLiteral("fireSpreadReviewAction"));
  site->addAction(tr("高さ制限の条件..."), this, &MainWindow::showSiteHeightConditionsDialog)
      ->setObjectName(QStringLiteral("siteHeightConditionsAction"));
  // docs/lanes/region2.md: the region's rules on the site (路地状・がけ・角敷地・高度地区の緩和).
  site->addAction(tr("敷地の条例の条件..."), this, [this] { showSiteOrdinanceDialog(); })
      ->setObjectName(QStringLiteral("siteOrdinanceAction"));
  // Lane district: 地区計画（条例の値・出典）と建築協定（状況）.
  site->addAction(tr("地区計画・建築協定..."), this, [this] { showDistrictPlanDialog(); })
      ->setObjectName(QStringLiteral("districtPlanAction"));
  // docs/214: the project's items that are not in the model, for the project outline.
  site->addAction(tr("確認申請のWord様式..."), this, [this] {
    showPermitForms(modeler_.document(), this, [this] { showProjectOutlineDialog(); },
                    [this](const std::map<std::string, std::string>& items) {  // lane forms2: 案を確定
                      if (!report(modeler_.setProjectOutline(items))) return false;
                      setStatus(tr("申請書の案を %1 個確定しました（Ctrl+Z で戻せます）").arg(items.size()));
                      refreshPanels();
                      return true;
                    },
                    [this](QWidget* over) {  // lane base522: the map's tiles, asked once for the file
                      const auto map = doc::vicinityMapOf(modeler_.document());
                      return map && askForMapTiles(*map, true, over);
                    });
  })->setObjectName(QStringLiteral("permitWordForms"));
  site->addAction(tr("提出図書を照合..."), this, &MainWindow::showPermitSubmission)  // docs/391: the region's forms
      ->setObjectName(QStringLiteral("permitSubmissionAction"));
  site->addAction(tr("計画概要の項目..."), this, [this] { showProjectOutlineDialog(); })
      ->setObjectName(QStringLiteral("projectOutlineAction"));
  // Lane otherlaw1: the applications and notices outside the permit and the scope of the checks, next to the outline.
  site->addAction(tr("その他の申請・届出と照合の範囲..."), this, &MainWindow::showOtherLawsDialog)
      ->setObjectName(QStringLiteral("otherLawsAction"));
  // docs/215: the energy route and region (docs/210).
  site->addAction(tr("省エネの適用ルート・地域..."), this, &MainWindow::showEnergyRouteDialog)
      ->setObjectName(QStringLiteral("energyRouteAction"));
  // docs/226: the equipment for the energy documents (docs/224).
  site->addAction(tr("省エネ適判の図書の照合..."), this, &MainWindow::showEnergyDocumentReview)
      ->setObjectName(QStringLiteral("energyDocumentsAction"));  // docs/lanes/energy3.md
  site->addAction(tr("設備の機器..."), this, &MainWindow::showEquipmentDialog)
      ->setObjectName(QStringLiteral("equipmentAction"));
  // docs/lanes/energy1.md (A3-2 段1): the envelope's input table (the values for the national web programs).
  site->addAction(tr("外皮の入力表..."), this, [this] { showScheduleTab(17); })
      ->setObjectName(QStringLiteral("envelopeTableAction"));
  // docs/lanes/energy4.md (A3-2 段3): the national web program (send to its API after a yes, or write the XML).
  site->addAction(tr("省エネの Web プログラムで計算（送る・XML）..."), this, &MainWindow::showEnergyWebDialog)
      ->setObjectName(QStringLiteral("energyWebAction"));
  // docs/lanes/energy5.md: the 一次エネ (住宅版): the equipment as the program's choices, then send or write the XML.
  site->addAction(tr("一次エネの設備と計算（Web プログラム）..."), this, [this] { showEnergyHouseDialog(); })
      ->setObjectName(QStringLiteral("energyHouseAction"));
  // docs/233: where the vicinity map is centred (国土地理院 tiles when the drawing set is written).
  site->addAction(tr("付近見取図の位置..."), this, &MainWindow::showVicinityMapDialog)
      ->setObjectName(QStringLiteral("vicinityMapAction"));
  // docs/369 (A8-4): the site plan's drainage and retaining walls.
  site->addAction(tr("配置図の排水・擁壁..."), this, &MainWindow::showSiteDrainageDialog)
      ->setObjectName(QStringLiteral("siteDrainageAction"));
  // docs/lanes/roofparts1.md: 軒樋・竪樋・雪止め・トップライト・換気棟.
  site->addAction(tr("屋根の部品（軒樋・竪樋・雪止め・トップライト・換気棟）..."), this,
                  [this] { showRoofPartsDialog(selection_.empty() ? doc::ObjectId() : selection_.front()); })
      ->setObjectName(QStringLiteral("roofPartsAction"));
  // docs/lanes/roofmat1.md: the boards of the frame on each roof.
  site->addAction(tr("屋根の部材（野地板・鼻隠し・けらばの腕木）..."), this,
                  [this] { showRoofMembersDialog(selection_.empty() ? doc::ObjectId() : selection_.front()); })
      ->setObjectName(QStringLiteral("roofMembersAction"));
  // docs/lanes/fence.md: the fences (the selected lines become fences; structure and heights on the screen).
  site->addAction(tr("塀を描く（選んだ線から）..."), this, [this] { showSiteFenceDialog(); })
      ->setObjectName(QStringLiteral("siteFenceAction"));
  // Lane smallfix6 (docs/lanes/fence.md §7 の 1): click the fence's points on the site; its window opens when done.
  site->addAction(tr("塀を描く（敷地でクリック）"), this, [this] { activateTool(ToolId::Fence); })
      ->setObjectName(QStringLiteral("siteFenceToolAction"));
  site->addAction(tr("外構を入れる（選んだ線・輪郭から）..."), this, &MainWindow::showExteriorWorksDialog)  // lane exterior1
      ->setObjectName(QStringLiteral("exteriorWorksAction"));
  site->addAction(tr("境界標（杭）の種類を入れる..."), this, &MainWindow::showSiteMarkersDialog)  // lane refcompare2 (敷地面積求積図)
      ->setObjectName(QStringLiteral("siteMarkersAction"));
  site->addAction(tr("敷地内の通路・主な出入口を入れる..."), this, &MainWindow::showSitePassageDialog)  // lane refcompare1 (令128条)
      ->setObjectName(QStringLiteral("sitePassageAction"));
  site->addAction(tr("道路情報の指定を解除"), this, [this] {
    modeler_.clearSiteRoad();
    setStatus(tr("道路情報の指定を解除しました"));
  });
  site->addAction(tr("建物の接地外周・高さ..."), this, &MainWindow::showSiteGroundDialog)
      ->setObjectName(QStringLiteral("siteGroundAction"));
  site->addAction(tr("接地外周の指定を解除"), this, [this] {
    modeler_.clearSiteGround();
    setStatus(tr("接地外周の指定を解除しました"));
  });
  // Lane drawhub: 配置図をプレビュー is in the preview of ファイル › 図面一式... › 1 枚ずつの図面 (showSitePlanAction).
  file->addAction(tr("申請図の工程..."), this, &MainWindow::showPermitWorkflow)
      ->setObjectName(QStringLiteral("permitWorkflowAction"));
  file->addAction(tr("構造・材料の入力（材料・内装・地盤・構造と防火の仕様・金物・鋼製束・荷重・梁の材）..."), this, [this] { showStructureInputsDialog(); })
      ->setObjectName(QStringLiteral("structureInputsAction"));  // docs/367
  file->addAction(tr("柱と梁の検定（長期・短期、参考）..."), this, &MainWindow::showMemberCheckDialog)
      ->setObjectName(QStringLiteral("memberCheckAction"));  // docs/lanes/member1.md
  file->addAction(tr("土台とアンカーボルトの検定（参考）..."), this, &MainWindow::showSillCheckDialog)
      ->setObjectName(QStringLiteral("sillCheckAction"));  // docs/lanes/structurecalc.md
  // Lane drawhub: the drawing set's PDF, paper, scales, sections, pens and 矩計・展開 are in the preview (ファイル › 図面一式...).
  file->addAction(tr("DWG 変換ソフトの設定..."), this, &MainWindow::configureDwgConverter);
  file->addSeparator();
  file->addAction(tr("自動保存とバックアップの設定..."), this, &MainWindow::showAutosaveDialog);
  file->addAction(tr("終了(&X)"), QKeySequence::Quit, this, &QWidget::close);

  // --- Edit
  QMenu* edit = menuBar()->addMenu(tr("編集(&E)"));
  undoAction_ = edit->addAction(tr("元に戻す"), QKeySequence::Undo, this, &MainWindow::undo);
  undoAction_->setObjectName(QStringLiteral("undoAction"));
  redoAction_ = edit->addAction(tr("やり直し"), this, &MainWindow::redo);
  redoAction_->setShortcuts({QKeySequence(tr("Ctrl+Y")), QKeySequence(tr("Ctrl+Shift+Z"))});
  edit->addSeparator();
  edit->addSeparator();
  edit->addAction(tr("切り取り"), QKeySequence::Cut, this, &MainWindow::cutSelection);
  edit->addAction(tr("コピー"), QKeySequence::Copy, this, &MainWindow::copySelection);
  edit->addAction(tr("貼り付け"), QKeySequence::Paste, this, &MainWindow::paste);
  edit->addAction(tr("同じ位置に貼り付け"), QKeySequence(tr("Ctrl+Shift+V")), this, &MainWindow::pasteInPlace);
  edit->addAction(tr("削除"), QKeySequence::Delete, this, &MainWindow::deleteSelection);
  edit->addAction(tr("ロック"), QKeySequence(tr("Ctrl+L")), this, [this] {
    if (nothingChosen(tr("ロックする物を選択します"))) return;
    if (report(modeler_.setLocked(selection_, true)))  // stays selected, shown red
      setStatus(tr("ロックしました（動かない・消えない。外すのは 編集 › ロック解除）"));
  });
  edit->addAction(tr("ロック解除"), this, [this] {
    if (nothingChosen(tr("ロックを解除する物を選択します（全部なら「ロックをすべて解除」）"))) return;
    if (report(modeler_.setLocked(selection_, false))) setStatus(tr("ロックを解除しました"));
  });
  edit->addAction(tr("ロックをすべて解除"), this, [this] {
    std::vector<doc::ObjectId> locked;
    for (const doc::Object& o : modeler_.document().objects()) {
      if (o.locked) locked.push_back(o.id);
    }
    if (report(modeler_.setLocked(locked, false)))
      setStatus(locked.empty() ? tr("ロックした物はありません") : tr("%1 個のロックを解除しました").arg(locked.size()));
  });
  edit->addAction(tr("穴をふさぐ（開いた形状をソリッドに）"), this, [this] {
    if (nothingChosen(tr("穴をふさぐ形（面を消して開いた形状）を選択します"))) return;
    if (report(modeler_.fillHoles(selection_))) setStatus(tr("穴をふさぎました"));
  });
  edit->addAction(tr("面の向きを反転（表裏）"), this, [this] {
    if (nothingChosen(tr("表裏を反転する面を選択します"))) return;
    if (report(modeler_.reverseFaces(selection_))) setStatus(tr("面の向きを反転しました"));
  });
  edit->addAction(tr("選んだ辺の線を隠す"), this, [this] {
    // Selected edges keep their faces split; only the line goes (消しゴム Shift+クリックと同じ).
    std::map<doc::ObjectId, std::vector<TopoDS_Edge>> byObject;
    for (const ElementRef& el : elementSelection()) {
      if (el.type != TopAbs_EDGE) continue;
      const TopoDS_Shape edge = viewport_->elementShape(el);
      if (!edge.IsNull()) byObject[el.objectId].push_back(TopoDS::Edge(edge));
    }
    if (byObject.empty()) {
      reportError(tr("隠す辺を選択ツールで選びます"));
      return;
    }
    UndoStep step(modeler_, "Hide Edges");  // lane mcpaudit2: edges of several objects, one Ctrl+Z
    for (const auto& [id, edges] : byObject) {
      if (!report(modeler_.setEdgesHidden(id, edges, true))) return;
    }
    step.keep();
    setSelection({});
  });
  edit->addAction(tr("隠した線をすべて表示"), this, [this] {
    std::vector<doc::ObjectId> ids = selection_;
    if (ids.empty()) {
      for (const doc::Object& o : modeler_.document().objects()) {
        if (o.parent.empty()) ids.push_back(o.id);
      }
    }
    const auto sequence = modeler_.document().sequence();
    if (report(modeler_.showHiddenEdges(ids)))
      setStatus(modeler_.document().sequence() == sequence ? tr("隠した線はありません") : tr("隠した線を表示しました"));
  });
  edit->addSeparator();
  addIntersectSoftenActions(edit);  // lane intersect
  edit->addSeparator();
  edit->addAction(tr("すべて選択"), QKeySequence::SelectAll, this, &MainWindow::selectAll);
  addSelectionMenu(this, edit);  // lane smalltools: 反転・似た物・名前を付けた選択
  edit->addAction(tr("選択を非表示"), QKeySequence(tr("Ctrl+H")), this, [this] {
    const std::vector<doc::ObjectId> ids = selection();
    if (ids.empty()) {
      reportError(tr("隠す物を選択します"));
      return;
    }
    const Status s = modeler_.hide(ids);
    if (!s) reportError(QString::fromStdString(s.message()));
    setSelection({});
  });
  edit->addAction(tr("すべて表示"), QKeySequence(tr("Ctrl+Shift+H")), this, [this] {
    const Status s = modeler_.unhideAll();
    if (!s) reportError(QString::fromStdString(s.message()));
  });
  edit->addAction(tr("ガイドをすべて削除"), this, [this] {
    const auto sequence = modeler_.document().sequence();
    if (const Status s = modeler_.clearGuides(); !s) reportError(QString::fromStdString(s.message()));
    else setStatus(modeler_.document().sequence() == sequence ? tr("消すガイドはありません") : tr("ガイドをすべて削除しました"));
  });
  edit->addAction(tr("選択解除"), QKeySequence(tr("Ctrl+T")), this, [this] { setSelection({}); });
  edit->addSeparator();
  edit->addAction(tr("グループ化"), QKeySequence(tr("Ctrl+G")), this, &MainWindow::groupSelection);
  edit->addAction(tr("グループ解除"), QKeySequence(tr("Ctrl+Shift+G")), this,
                  &MainWindow::ungroupSelection);
  edit->addAction(tr("コンポーネントを作成"), QKeySequence(tr("Ctrl+K")), this,
                  &MainWindow::makeComponent);
  edit->addAction(tr("分解（コンポーネント → 個別オブジェクト）"), this,
                  &MainWindow::explodeSelection);
  QMenu* placement = edit->addMenu(tr("コンポーネントの配置"));
  placement->addAction(tr("この配置だけ独立"), this, [this] { placementAction(selection_, QStringLiteral("unique")); });
  placement->addAction(tr("この配置だけの寸法を戻す"), this,
                       [this] { placementAction(selection_, QStringLiteral("reset")); });
  placement->addSeparator();
  placement->addAction(tr("鏡像: 赤軸方向"), this, [this] { placementAction(selection_, QStringLiteral("mirror0")); });
  placement->addAction(tr("鏡像: 緑軸方向"), this, [this] { placementAction(selection_, QStringLiteral("mirror1")); });
  placement->addAction(tr("鏡像: 青軸方向"), this, [this] { placementAction(selection_, QStringLiteral("mirror2")); });
  placement->addSeparator();
  placement->addAction(tr("軸を変更（原点・赤軸）"), this, [this] { placementAction(selection_, QStringLiteral("axes")); });

  // --- Solid tools
  QMenu* solid = menuBar()->addMenu(tr("ソリッド(&S)"));
  solid->addAction(tr("和（結合）"), this, [this] { booleanSelection(doc::BooleanKind::Union); });
  solid->addAction(tr("差（最初に選択したものから他を引く）"), this,
                   [this] { booleanSelection(doc::BooleanKind::Subtract); });
  solid->addAction(tr("積（共通部分）"), this,
                   [this] { booleanSelection(doc::BooleanKind::Intersect); });
  solid->addSeparator();
  solid->addAction(tr("フィレット（辺を丸める）"), this, [this] { activateTool(ToolId::Fillet); })
      ->setObjectName(QStringLiteral("filletAction"));
  solid->addAction(tr("面取り（辺を斜めに落とす）"), this, [this] { activateTool(ToolId::Chamfer); })
      ->setObjectName(QStringLiteral("chamferAction"));
  solid->addAction(tr("シェル（厚みを残してくり抜く）"), this, [this] { activateTool(ToolId::Shell); })
      ->setObjectName(QStringLiteral("shellAction"));
  solid->addSeparator();
  addInterferenceMenu(this, solid);  // lane smalltools: 干渉検査 (the Tools menu stays at 10 groups)

  // --- Freeform (Phase 3)
  QMenu* freeform = menuBar()->addMenu(tr("曲面(&U)"));
  freeform->addAction(tr("ロフト（選択順の断面をつなぐ）"), this, [this] {
    auto id = modeler_.loftObjects(selection_, true);
    if (!id) {
      reportError(tr("ロフトに失敗しました: %1").arg(QString::fromStdString(id.error())));
      return;
    }
    setSelection({id.value()});
  });
  freeform->addAction(tr("回転体（面 → 軸の 2 点をクリック）"), this,
                      [this] { activateTool(ToolId::Revolve); });
  freeform->addAction(tr("スイープ（1 つ目 = 断面、2 つ目 = パス）"), this, [this] {
    if (selection_.size() != 2) {
      reportError(tr("断面とパスの 2 つを選択します"));
      return;
    }
    auto id = modeler_.sweepObject(selection_[0], selection_[1]);
    if (!id) {
      reportError(tr("スイープに失敗しました: %1").arg(QString::fromStdString(id.error())));
      return;
    }
    setSelection({id.value()});
  });

  freeform->addSeparator();
  freeform->addAction(tr("2 レールスイープ（レール 2 本 → 断面）"), this, [this] { activateTool(ToolId::Sweep2); })
      ->setObjectName(QStringLiteral("sweep2Action"));
  freeform->addAction(tr("縁から面（2〜4 本の線）"), this, [this] { activateTool(ToolId::EdgeSurface); })
      ->setObjectName(QStringLiteral("edgeSurfaceAction"));
  freeform->addAction(tr("パッチ（閉じた輪郭に曲面）"), this, [this] { activateTool(ToolId::Patch); })
      ->setObjectName(QStringLiteral("patchAction"));

  // --- View
  QMenu* view = menuBar()->addMenu(tr("表示(&V)"));
  QMenu* workGridMenu = view->addMenu(tr("グリッドと作業軸"));  // C9-1 (docs/lanes/ux4.md)
  workGridMenu->setObjectName(QStringLiteral("workGridViewMenu"));
  connect(workGridMenu, &QMenu::aboutToShow, this, [this, workGridMenu] {
    fillWorkGridMenu(workGridMenu, modeler_, workGridUiHost());
  });
  QMenu* sections = view->addMenu(tr("断面"));
  auto* createSection = sections->addAction(toolIcon(CursorKind::Section), tr("断面平面を配置 (Shift+S)"), this,
                                             [this] { activateTool(ToolId::Section); });
  sectionPlanesAction_ = sections->addAction(toolIcon(CursorKind::SectionPlanes), tr("断面平面を表示"));
  sectionPlanesAction_->setObjectName(QStringLiteral("sectionPlanesAction"));
  sectionPlanesAction_->setCheckable(true);
  sectionPlanesAction_->setToolTip(tr("断面の目印だけを表示／非表示（カットは維持）"));
  sectionVisibleAction_ = sections->addAction(toolIcon(CursorKind::SectionCuts), tr("断面カットを表示"));
  sectionVisibleAction_->setObjectName(QStringLiteral("sectionCutsAction"));
  sectionVisibleAction_->setCheckable(true);
  sectionVisibleAction_->setToolTip(tr("選んだ断面で切って表示。OFFにしても選んだ断面は保持"));
  sectionFillAction_ = sections->addAction(toolIcon(CursorKind::SectionFill), tr("断面塗りつぶしを表示"));
  sectionFillAction_->setObjectName(QStringLiteral("sectionFillAction"));
  sectionFillAction_->setCheckable(true);
  sectionFillAction_->setToolTip(tr("切り口の塗りつぶしを表示／非表示（元の面や断面の目印は消しません）"));
  auto finishPlacement = [this] { if (active_ == sectionTool_.get()) activateTool(ToolId::Select); };
  connect(sectionPlanesAction_, &QAction::toggled, this, [this, finishPlacement](bool on) {
    finishPlacement(); modeler_.setSectionPlanesVisible(on); updateTitle();
  });
  connect(sectionVisibleAction_, &QAction::toggled, this, [this, finishPlacement](bool on) {
    finishPlacement(); modeler_.setSectionVisible(on); updateTitle();
  });
  connect(sectionFillAction_, &QAction::toggled, this, [this, finishPlacement](bool on) {
    finishPlacement(); modeler_.setSectionFillVisible(on); updateTitle();
  });
  auto* sectionPalette = new ToolPaletteDock(tr("断面"), this, 4, true);
  sectionDock_ = sectionPalette;
  sectionDock_->setObjectName(QStringLiteral("sectionToolbox"));
  sectionDock_->setAllowedAreas(Qt::TopDockWidgetArea | Qt::BottomDockWidgetArea);
  for (auto* action : {createSection, sectionPlanesAction_, sectionVisibleAction_, sectionFillAction_})
    sectionPalette->tools()->addTool(action);
  addDockWidget(Qt::TopDockWidgetArea, sectionDock_);
  sectionDock_->setFloating(true);
  sectionDock_->hide();
  sectionDock_->move(80, 100);
  // Lane guidefix1 (不具合 14): never over the menus and toolbars when it comes up (a file with sections opened): to the
  // view's corner, as 「パレットの配置を初期化」 puts it. One placed by hand elsewhere stays.
  connect(sectionDock_, &QDockWidget::visibilityChanged, this, [this](bool shown) {
    if (!shown || !sectionDock_->isFloating()) return;
    QTimer::singleShot(0, this, [this] {
      if (!sectionDock_->isVisible() || !sectionDock_->isFloating() || !viewport_ || !viewport_->isVisible()) return;
      const QRect box = sectionDock_->frameGeometry();
      const auto over = [&](const QWidget* w) { return w && w->isVisible() && QRect(w->mapToGlobal(QPoint(0, 0)), w->size()).intersects(box); };
      bool covers = over(menuBar());
      for (auto* bar : findChildren<QToolBar*>(QString(), Qt::FindDirectChildrenOnly)) covers = covers || (!bar->isFloating() && over(bar));
      if (covers) sectionDock_->move(viewport_->mapToGlobal(QPoint(12, 12)));
    });
  });
  const auto sectionGeometry = QSettings().value("section/toolboxGeometry").toByteArray();
  if (!sectionGeometry.isEmpty()) sectionDock_->restoreGeometry(sectionGeometry);
  sectionPalette->resetSize(); // discard old stretched sizes, preserve the position
  sectionDock_->toggleViewAction()->setText(tr("断面パレットを表示"));
  view->addAction(sectionDock_->toggleViewAction());
  auto* savedSections = sections->addMenu(tr("保存済み断面（SBRファイルに保存）"));
  connect(savedSections, &QMenu::aboutToShow, this, [this, savedSections] {
    savedSections->clear();
    const auto planes = modeler_.document().settings().sections;
    const auto revision = modeler_.history().revision();
    if (planes.empty()) savedSections->addAction(tr("断面はありません"))->setEnabled(false);
    for (std::size_t i = 0; i < planes.size(); ++i) {
      const auto plane = planes[i];
      auto* menu = savedSections->addMenu(QString::fromStdString(plane.name));
      auto* active = menu->addAction(tr("この断面でカット"));
      active->setCheckable(true);
      active->setChecked(plane.active && modeler_.document().settings().sectionDisplay.cuts);
      connect(active, &QAction::toggled, this, [this, i, revision](bool on) {
        if (modeler_.history().revision() != revision) return;
        auto p = modeler_.document().settings().sections.at(i);
        if (on) modeler_.activateSection(i);
        else { p.active = false; modeler_.updateSection(i, p); }
        updateTitle();
      });
      // Lane hdraw: one of the drawing set's sections (断面図), apart from the cut.
      auto* drawing = menu->addAction(tr("図面一式の断面図に出す"));
      drawing->setObjectName(QStringLiteral("sectionDrawing_%1").arg(i));
      drawing->setCheckable(true);
      drawing->setChecked(plane.drawing);
      drawing->setToolTip(tr("印を付けた縦の断面を全部、図面一式の断面図（A-A、B-B…）にします。印が無い時は今カットしている断面、"
                             "それも無い時は建物の中ほどの A-A・B-B です"));
      connect(drawing, &QAction::toggled, this, [this, i, revision](bool on) {
        if (modeler_.history().revision() != revision) return;
        modeler_.setSectionDrawing(i, on);
        setStatus(on ? tr("この断面を図面一式の断面図に出します（Ctrl+Z で戻せます）") : tr("この断面を図面一式の断面図から外しました（Ctrl+Z で戻せます）"));
        updateTitle();
      });
      auto* visible = menu->addAction(tr("断面平面を表示"));
      visible->setCheckable(true);
      visible->setChecked(plane.visible);
      connect(visible, &QAction::toggled, this, [this, i, revision](bool on) {
        if (modeler_.history().revision() != revision) return;
        auto p = modeler_.document().settings().sections.at(i);
        p.visible = on; modeler_.updateSection(i, p); updateTitle();
      });
      menu->addAction(tr("名前を変更..."), this, [this, i, revision] {
        if (modeler_.history().revision() != revision) return;
        auto p = modeler_.document().settings().sections.at(i);
        bool ok = false;
        const auto name = QInputDialog::getText(this, tr("断面の名前"), tr("名前"), QLineEdit::Normal,
                                               QString::fromStdString(p.name), &ok);
        if (ok && modeler_.history().revision() == revision && !name.trimmed().isEmpty()) { p.name = name.trimmed().toStdString(); modeler_.updateSection(i, p); updateTitle(); }
      });
      menu->addAction(tr("位置を移動..."), this, [this, i, revision] {
        if (modeler_.history().revision() != revision) return;
        auto p = modeler_.document().settings().sections.at(i);
        bool ok = false;
        const double offset = QInputDialog::getDouble(this, tr("断面を移動"), tr("法線方向の移動量 (mm)"),
                                                       0, -1e9, 1e9, 3, &ok);
        if (!ok || modeler_.history().revision() != revision) return;
        const gp_Dir n(p.normal[0], p.normal[1], p.normal[2]);
        p.origin[0] += n.X()*offset; p.origin[1] += n.Y()*offset; p.origin[2] += n.Z()*offset;
        modeler_.updateSection(i, p); updateTitle();
      });
      menu->addAction(tr("カット方向を反転"), this, [this, i, revision] {
        if (modeler_.history().revision() != revision) return;
        auto p = modeler_.document().settings().sections.at(i);
        for (auto& n : p.normal) n = -n;
        modeler_.updateSection(i, p); updateTitle();
      });
      menu->addAction(tr("削除"), this, [this, i, revision] {
        if (modeler_.history().revision() == revision) { modeler_.removeSection(i); updateTitle(); }
      });
    }
  });
  sections->addAction(tr("断面をすべて削除"), this, [this] {
    const bool any = !modeler_.document().settings().sections.empty();
    modeler_.clearSections();
    updateTitle();
    setStatus(any ? tr("断面をすべて削除しました") : tr("消す断面はありません"));
  });
  view->addSeparator();
  struct ViewEntry {
    QString label;
    const char* key;
    Viewport::StandardView view;
  };
  const ViewEntry views[] = {
      {tr("アイソメ"), "F2", Viewport::StandardView::Iso},
      {tr("上"), "F3", Viewport::StandardView::Top},  // lane wording2 (U-07): 「平面」 is the mode (parallel, fixed)
      {tr("正面"), "F4", Viewport::StandardView::Front},
      {tr("右側面"), "F5", Viewport::StandardView::Right},
      {tr("背面"), "F6", Viewport::StandardView::Back},
      {tr("左側面"), "F7", Viewport::StandardView::Left},
  };
  for (const ViewEntry& v : views) {
    const Viewport::StandardView sv = v.view;
    view->addAction(v.label, QKeySequence(QString::fromLatin1(v.key)), this,
                    [this, sv] { viewport_->setStandardView(sv); });
  }
  // Plan / elevation mode (docs/44): the same views, fixed in parallel
  // projection, drawing on the view's own plane.
  QMenu* fixedViews = view->addMenu(tr("平面・立面モード（平行投影で固定）"));
  fixedViews->setObjectName(QStringLiteral("fixedViewsMenu"));
  const ViewEntry fixed[] = {
      {tr("上から"), "Alt+1", Viewport::StandardView::Top},   {tr("正面"), "Alt+2", Viewport::StandardView::Front},
      {tr("右側面"), "Alt+3", Viewport::StandardView::Right}, {tr("背面"), "Alt+4", Viewport::StandardView::Back},
      {tr("左側面"), "Alt+5", Viewport::StandardView::Left}};
  for (const ViewEntry& v : fixed) {
    const Viewport::StandardView sv = v.view;
    QAction* a = fixedViews->addAction(v.label, QKeySequence(QString::fromLatin1(v.key)), this,
                                       [this, sv] { viewport_->lockView(sv); });
    a->setObjectName(QStringLiteral("lockView%1").arg(static_cast<int>(sv)));
  }
  fixedViews->addSeparator();
  fixedViews->addAction(tr("次の立面へ（正面→右→背面→左）"), QKeySequence(QStringLiteral("Alt+Right")), this,
                        [this] { viewport_->turnElevation(1); })
      ->setObjectName(QStringLiteral("nextElevationAction"));
  fixedViews->addAction(tr("前の立面へ"), QKeySequence(QStringLiteral("Alt+Left")), this,
                        [this] { viewport_->turnElevation(-1); })
      ->setObjectName(QStringLiteral("previousElevationAction"));
  fixedViews->addSeparator();
  fixedViews->addAction(tr("3D に戻る"), QKeySequence(QStringLiteral("Alt+0")), this, [this] { viewport_->unlockView(); })
      ->setObjectName(QStringLiteral("unlockViewAction"));
  // Lane uifix3: the way to the first scene, its bar being shown only once there is one.
  view->addAction(tr("今のビューをシーンに保存"), this, [this] { addScene(); })->setObjectName(QStringLiteral("addSceneAction"));
  view->addAction(tr("全体表示"), QKeySequence(tr("Shift+Z")), this, [this] { viewport_->fitAll(); });
  auto* hideRoadPlane = view->addAction(tr("高さ制限の試算表示を消す"), this, [this] { viewport_->setRoadHeightPlane({}); });
  hideRoadPlane->setObjectName(QStringLiteral("hideRoadHeightPlaneAction"));
  hideRoadPlane->setEnabled(false);
  connect(viewport_, &Viewport::roadHeightPlaneChanged, hideRoadPlane, &QAction::setEnabled);
  view->addSeparator();
  perspectiveAction_ = view->addAction(tr("透視投影"));
  perspectiveAction_->setCheckable(true);
  perspectiveAction_->setChecked(true);
  perspectiveAction_->setShortcut(QKeySequence(QStringLiteral("F8")));
  connect(perspectiveAction_, &QAction::toggled, this,
          [this](bool on) { viewport_->setPerspective(on); });
  QAction* shaded = view->addAction(tr("シェーディング"));
  shaded->setObjectName(QStringLiteral("shadedAction"));  // lane mcpgap1
  shaded->setCheckable(true);
  shaded->setChecked(true);
  connect(shaded, &QAction::toggled, this, [this](bool on) { viewport_->setShaded(on); });
  QAction* xray = view->addAction(tr("X 線（透かして表示・裏の点にも吸着）"));
  xray->setObjectName(QStringLiteral("xrayAction"));  // lane mcpgap1
  xray->setCheckable(true);
  xray->setShortcut(QKeySequence(tr("Alt+X")));
  connect(xray, &QAction::toggled, this, [this](bool on) { viewport_->setXRay(on); });
  // Materials, sun and shadows (docs/81_realistic_display): display only, edits as usual.
  QAction* realistic = view->addAction(tr("リアル表示（材質・太陽・影）"));
  realistic->setObjectName(QStringLiteral("realisticAction"));
  realistic->setCheckable(true);
  realistic->setShortcut(QKeySequence(QStringLiteral("F9")));
  connect(realistic, &QAction::toggled, this, [this](bool on) { viewport_->setRealistic(on); });
  QAction* groundShadows = view->addAction(tr("リアル表示で地面に影を落とす"));
  groundShadows->setObjectName(QStringLiteral("groundShadowsAction"));
  groundShadows->setCheckable(true);
  groundShadows->setChecked(QSettings().value(QStringLiteral("view/groundShadows"), true).toBool());
  viewport_->setShadowsOnGround(groundShadows->isChecked());
  connect(groundShadows, &QAction::toggled, this, [this](bool on) {
    viewport_->setShadowsOnGround(on);
    QSettings().setValue(QStringLiteral("view/groundShadows"), on);
  });
  QAction* realisticEdges = view->addAction(tr("リアル表示で面の線を表示"));
  realisticEdges->setObjectName(QStringLiteral("realisticEdgesAction"));
  realisticEdges->setCheckable(true);
  realisticEdges->setChecked(QSettings().value(QStringLiteral("view/realisticEdges"), false).toBool());
  viewport_->setRealisticEdges(realisticEdges->isChecked());
  connect(realisticEdges, &QAction::toggled, this, [this](bool on) {
    viewport_->setRealisticEdges(on);
    QSettings().setValue(QStringLiteral("view/realisticEdges"), on);
  });
  // Lane uifix3: in a plan seen from afar the names of devices and fixtures lay over the rooms' (Viewport::layoutPlanLabels).
  QAction* allPlanLabels = view->addAction(tr("平面の字をいつも全部出す（機器・通り芯の名前）"));
  allPlanLabels->setObjectName(QStringLiteral("allPlanLabelsAction"));
  allPlanLabels->setCheckable(true);
  allPlanLabels->setChecked(QSettings().value(QStringLiteral("view/allPlanLabels"), false).toBool());
  allPlanLabels->setToolTip(tr("外すと、離れて見る時に、機器の名前と、くっつく通り芯の名前を隠します。図面と書き出す画像には、いつも全部出ます"));
  viewport_->setAllPlanLabels(allPlanLabels->isChecked());
  connect(allPlanLabels, &QAction::toggled, this, [this](bool on) {
    viewport_->setAllPlanLabels(on);
    QSettings().setValue(QStringLiteral("view/allPlanLabels"), on);
  });
  // docs/lanes/uiwin2.md
  QAction* wallColors = view->addAction(tr("平面の壁を種類で色分けする（外壁・間仕切り・耐力壁）"));
  wallColors->setObjectName(QStringLiteral("wallColorsAction"));
  wallColors->setCheckable(true);
  wallColors->setChecked(QSettings().value(QStringLiteral("view/wallColors"), true).toBool());
  wallColors->setToolTip(tr("画面だけの色です。図面には出ません"));
  viewport_->setWallColors(wallColors->isChecked());
  connect(wallColors, &QAction::toggled, this, [this](bool on) {
    viewport_->setWallColors(on);
    QSettings().setValue(QStringLiteral("view/wallColors"), on);
  });
  // The sun's date, time and place (docs/82_sun_position): shown live while
  // the dialog is open (in the realistic display), kept on OK.
  view->addAction(tr("太陽の位置（日時・場所）..."), this, [this, realistic] {
    realistic->setChecked(true);
    SunDialog dialog(modeler_.document().settings().sun, this);
    if (modeler_.document().settings().siteNorth) dialog.lockNorthToSite();
    connect(&dialog, &SunDialog::changed, this, [this](const geom::SunSettings& sun) { viewport_->previewSun(sun); });
    const bool ok = dialog.exec() == QDialog::Accepted;
    viewport_->previewSun(std::nullopt);
    if (ok) {
      if (const Status s = modeler_.setSun(dialog.settings()); !s) reportError(QString::fromStdString(s.message()));
    }
  })->setObjectName(QStringLiteral("sunAction"));
  auto* siteNorthMenu = view->addMenu(tr("敷地の真北"));
  auto askNorthSource = [this]() -> QString {
    // Lane uxwalk1: OK waits for the source and says so (pressed empty, the window went and the reason was in the bar below).
    const auto& north = modeler_.document().settings().siteNorth;
    const auto given = askSource(this, tr("敷地の真北"), tr("OK の後、平面で真北を示す矢印の根元と先端をクリックします。"),
                                 tr("確認に使った資料（測量図など）"), north ? QString::fromStdString(north->source) : QString(), true);
    return given ? given->source : QString();
  };
  siteNorthMenu->addAction(tr("図面の2点から設定..."), this, [this, askNorthSource] {
    const QString source = askNorthSource();
    if (source.isEmpty()) return;
    viewport_->setStandardView(Viewport::StandardView::Top);
    siteNorthTool_->setSource(source);
    activateTool(ToolId::SiteNorth);
  })->setObjectName(QStringLiteral("siteNorthByPointsAction"));
  siteNorthMenu->addAction(tr("角度を入力..."), this, [this] {
    const auto& settings = modeler_.document().settings();
    // Lane persona1b (F-06): the angle and its source in one window (OK only with the source, as before).
    const auto& north = settings.siteNorth;
    // Lane persona1b (G-18): as the survey gives it, in degrees and minutes and by its side (東へ / 西へ).
    const auto given = askNumberWithSource(this, tr("敷地の真北"),
                                           tr("図面の上（モデルの＋Y）から真北までの角度。測量図のまま「西へ 5°15′」「5度15分」でも、"
                                              "10 進の度（-5.25）でも入ります。＋が東へ、－が西へ"),
                                           tr("図面の上から"), std::remainder(settings.sun.northAngle, 360.0), -180.0, 180.0, 6,
                                           QString(), tr("確認に使った資料（測量図など）"),
                                           north ? QString::fromStdString(north->source) : QString(), true, true);
    if (!given) return;
    const double angle = given->number;
    const QString source = given->source;
    const Status s = modeler_.setSiteNorth(
        {angle, source.toStdString(), QDate::currentDate().toString(Qt::ISODate).toStdString()});
    if (!s) reportError(QString::fromStdString(s.message()));
    else setStatus(tr("敷地の真北を設定しました（図面の上から %1）").arg(QString::fromStdString(units::formatBearing(angle))));
  })->setObjectName(QStringLiteral("siteNorthByAngleAction"));
  focusOnDoubleClick_ = view->addAction(tr("中ボタンのダブルクリックでフォーカス"));
  focusOnDoubleClick_->setCheckable(true);
  focusOnDoubleClick_->setChecked(true);
  view->addAction(tr("ホイールズームの設定..."), this, &MainWindow::showWheelZoomDialog);
  {
    const QSettings settings;
    viewport_->setWheelZoom(settings.value(QStringLiteral("view/wheelZoomRatio"), wheel::kDefaultRatioPerNotch).toDouble(),
                            settings.value(QStringLiteral("view/wheelZoomInverted"), false).toBool());
  }

  QMenu* quality = view->addMenu(tr("表示品質（描画メッシュのみ）"));
  auto* qualityGroup = new QActionGroup(this);
  struct QualityEntry {
    QString label;
    display::DisplayQuality q;
  };
  const QualityEntry qualities[] = {{tr("粗い"), display::DisplayQuality::coarse()},
                                    {tr("標準"), display::DisplayQuality::normal()},
                                    {tr("精細"), display::DisplayQuality::fine()}};
  for (const QualityEntry& e : qualities) {
    QAction* a = quality->addAction(e.label);
    a->setCheckable(true);
    a->setChecked(e.label == tr("標準"));
    qualityGroup->addAction(a);
    const display::DisplayQuality q = e.q;
    connect(a, &QAction::triggered, this, [this, q] { viewport_->setDisplayQuality(q); });
  }

  // --- Tools (menu + left toolbar)
  QMenu* tools = menuBar()->addMenu(tr("ツール(&T)"));
  auto* palette = new ToolPaletteDock(tr("ツール"), this, 3);
  palette->setObjectName(QStringLiteral("toolsPalette"));
  palette->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
  const int savedArea = QSettings().value("tools/area", int(Qt::LeftDockWidgetArea)).toInt();
  const auto area = savedArea == Qt::RightDockWidgetArea ? Qt::RightDockWidgetArea : Qt::LeftDockWidgetArea;
  addDockWidget(area, palette);
  auto* expanded = view->addAction(tr("ツール名を表示"));
  expanded->setObjectName(QStringLiteral("expandedToolsAction"));
  expanded->setCheckable(true);
  expanded->setChecked(QSettings().value("tools/showLabels", false).toBool());
  palette->tools()->setShowLabels(expanded->isChecked());
  palette->toggleViewAction()->setText(tr("ツールパレットを表示"));
  view->addAction(palette->toggleViewAction());
  toolGroup_ = new QActionGroup(this);
  struct ToolEntry {
    QString label;
    QString key;
    ToolId id;
    CursorKind icon;
  };
  const ToolEntry entries[] = {
      {tr("選択"), QStringLiteral("Space"), ToolId::Select, CursorKind::Select},
      {tr("線"), QStringLiteral("L"), ToolId::Line, CursorKind::Pencil},
      {tr("矩形"), QStringLiteral("R"), ToolId::Rectangle, CursorKind::Rectangle},
      {tr("回転矩形"), QStringLiteral("Shift+R"), ToolId::RotatedRectangle, CursorKind::RotatedRectangle},
      {tr("壁"), QStringLiteral("W"), ToolId::Wall, CursorKind::Wall},
      {tr("床"), QStringLiteral("Shift+W"), ToolId::Slab, CursorKind::Slab},
      {tr("開口"), QStringLiteral("O"), ToolId::Opening, CursorKind::Opening},
      {tr("部材"), QStringLiteral("I"), ToolId::Member, CursorKind::Member},
      {tr("円"), QStringLiteral("C"), ToolId::Circle, CursorKind::Circle},
      {tr("円弧"), QStringLiteral("A"), ToolId::Arc, CursorKind::Arc},
      {tr("多角形"), QStringLiteral("Shift+C"), ToolId::Polygon, CursorKind::Polygon},
      {tr("プッシュ/プル"), QStringLiteral("P"), ToolId::PushPull, CursorKind::PushPull},
      {tr("移動"), QStringLiteral("M"), ToolId::Move, CursorKind::Move},
      {tr("回転"), QStringLiteral("Q"), ToolId::Rotate, CursorKind::Rotate},
      {tr("尺度"), QStringLiteral("S"), ToolId::Scale, CursorKind::Scale},
      {tr("オフセット"), QStringLiteral("F"), ToolId::Offset, CursorKind::Offset},
      // lane trimedit: K (切る) and Shift+K. Not X: "x4" after a copy is an array, and a tool on X
      // took the x before the value did (Viewport::valueLeadingChars).
      {tr("トリム・延長"), QStringLiteral("K"), ToolId::Trim, CursorKind::Trim},
      {tr("辺に点"), QStringLiteral("Shift+K"), ToolId::EdgePoint, CursorKind::EdgePoint},
      // lane mirror: Shift+M (鏡 goes with move) and Shift+A (配列). Not x, *, / or digits (typed values).
      {tr("鏡像"), QStringLiteral("Shift+M"), ToolId::Mirror, CursorKind::Mirror},
      {tr("配列"), QStringLiteral("Shift+A"), ToolId::Array, CursorKind::Array},
      // lane stretch: Shift+N (伸 = nobi). Not S (尺度) and not x, *, / or digits (typed values).
      {tr("伸縮"), QStringLiteral("Shift+N"), ToolId::Stretch, CursorKind::Stretch},
      {tr("曲線"), QStringLiteral("N"), ToolId::Curve, CursorKind::Curve},
      {tr("回転体"), QStringLiteral("V"), ToolId::Revolve, CursorKind::Revolve},
      {tr("フォローミー"), QStringLiteral("Shift+F"), ToolId::FollowMe, CursorKind::FollowMe},
      {tr("フィレット"), QStringLiteral("Shift+E"), ToolId::Fillet, CursorKind::Fillet},
      {tr("メジャー"), QStringLiteral("T"), ToolId::Measure, CursorKind::Measure},
      {tr("分度器"), QStringLiteral("Shift+P"), ToolId::Protractor, CursorKind::Protractor},
      {tr("寸法"), QStringLiteral("D"), ToolId::Dimension, CursorKind::Dimension},
      {tr("テキスト"), QStringLiteral("Shift+T"), ToolId::Text, CursorKind::Text},
      {tr("断面"), QStringLiteral("Shift+S"), ToolId::Section, CursorKind::Section},
      {tr("ペイント"), QStringLiteral("B"), ToolId::Paint, CursorKind::Paint},
      {tr("消しゴム"), QStringLiteral("E"), ToolId::Eraser, CursorKind::Eraser},
  };
  // The Tools menu was one long two-column list: group it. The drawing tools live in their own
  // submenu (their shortcuts and the palette are unchanged).
  QMenu* drawing = tools->addMenu(tr("描く・編集する"));
  drawing->setObjectName(QStringLiteral("drawingToolsMenu"));
  for (const ToolEntry& e : entries) {
    QAction* a = new QAction(toolIcon(e.icon), e.label, this);
    a->setCheckable(true);
    a->setShortcut(QKeySequence(e.key));
    a->setToolTip(QStringLiteral("%1 (%2)").arg(e.label, e.key));
    const ToolId id = e.id;
    connect(a, &QAction::triggered, this, [this, id] {
      // Painting goes with the materials panel: bring it up.
      if (id == ToolId::Paint && materialsDock_) {
        materialsDock_->show();
        materialsDock_->raise();
      }
      activateTool(id);
    });
    toolGroup_->addAction(a);
    drawing->addAction(a);
    palette->tools()->addTool(a);
    toolActions_[static_cast<int>(id)] = a;
  }

  connect(expanded, &QAction::toggled, this, [palette](bool on) {
    palette->tools()->setShowLabels(on);
    QSettings().setValue("tools/showLabels", on);
  });
  if (QSettings().value("tools/floating", false).toBool()) {
    palette->setFloating(true);
    palette->restoreGeometry(QSettings().value("tools/geometry").toByteArray());
  }
  // Migrate the old clipped/stretched palette once; keep the user's position.
  if (QSettings().value("tools/layoutVersion", 0).toInt() < 2) palette->resetSize();
  QSettings().setValue("tools/layoutVersion", 2);
  auto* resetPalettes = view->addAction(tr("パレットの配置を初期化"));
  resetPalettes->setObjectName(QStringLiteral("resetPalettesAction"));
  connect(resetPalettes, &QAction::triggered, this, [this, palette, sectionPalette, expanded] {
    expanded->setChecked(false);
    palette->setFloating(false);
    addDockWidget(Qt::LeftDockWidgetArea, palette);
    palette->show(); palette->resetSize();
    const bool sectionShown = sectionPalette->isVisible();
    sectionPalette->setFloating(true); sectionPalette->resetSize();
    sectionPalette->move(viewport_->mapToGlobal(QPoint(12, 12)));
    sectionPalette->setVisible(sectionShown);
    rightColumn_->reset();  // lane uilayout1: one column again, of its first width
  });
  tools->addSeparator();
  QMenu* datums = tools->addMenu(tr("通り芯・レベル"));
  datums->setObjectName(QStringLiteral("datumsMenu"));
  datums->addAction(tr("通り芯を作成..."), this, &MainWindow::showGridDialog)
      ->setObjectName(QStringLiteral("createGridAction"));
  // Lane uxwalk1: made here, not with the storey menu each time it opens: 申請図の工程 2 triggers it too.
  auto* pinToGrid = new QAction(tr("柱・梁・壁を通り芯に付ける"), this);
  pinToGrid->setObjectName(QStringLiteral("pinToGridAction"));
  connect(pinToGrid, &QAction::triggered, this, [this] {
    const auto pinned = modeler_.pinToGrid(selection_, {});
    if (!pinned) {
      reportError(tr("通り芯に付けられません: %1").arg(userMessage(QString::fromStdString(pinned.error()))));
      return;
    }
    QString text = tr("%1 つを通り芯に付けました（うち壁 %2。通り芯・レベルを動かすと付いてきます。Ctrl+Z で戻せます）")
                       .arg(pinned->pinned).arg(pinned->walls);
    if (!pinned->left.empty()) {
      QStringList names;
      for (const std::string& n : pinned->left) names << QString::fromStdString(n);
      text += tr("。付けなかった物（両端が交点に無い・柱梁壁でない）：%1").arg(names.join(QStringLiteral("、")));
    }
    setStatus(text);
  });
  // Lane persona1b (U-10): the grid's own windows were only on the right-click menu. Here too: the grid selected, else the
  // model's only grid; with several and none selected, the person is told to pick one.
  const auto gridToEdit = [this]() -> std::optional<doc::ObjectId> {
    if (const auto grid = selectedGrid()) return grid;
    std::vector<doc::ObjectId> grids;
    for (const doc::Object& o : modeler_.document().objects())
      if (const auto* group = std::get_if<doc::GroupNode>(&o.recipe.base); group && group->grid) grids.push_back(o.id);
    if (grids.size() == 1) return grids.front();
    reportError(grids.empty() ? tr("通り芯がまだありません（ツール › 通り芯・レベル › 通り芯を作成...）")
                              : tr("通り芯が %1 組あります。直す通り芯をクリックで選んでから開きます").arg(grids.size()));
    return std::nullopt;
  };
  datums->addAction(tr("通り芯を編集（間隔・名前・本数）..."), this, [this, gridToEdit] {
    if (const auto id = gridToEdit()) showGridEditDialog(*id);
  })->setObjectName(QStringLiteral("editGridMenuAction"));
  datums->addAction(tr("通り芯に柱・梁を配置..."), this, [this, gridToEdit] {
    if (const auto id = gridToEdit()) showGridMembersDialog(*id);
  })->setObjectName(QStringLiteral("gridMembersMenuAction"));
  datums->addAction(tr("レベル（GL・FL）を編集..."), this, &MainWindow::showLevelsEditDialog)
      ->setObjectName(QStringLiteral("editLevelsAction"));
  datums->addAction(tr("階を割り当て..."), this, &MainWindow::showLevelsDialog);
  datums->addAction(tr("地階の判定（令1条2号・法52条3項）..."), this, &MainWindow::showBasementDialog)
      ->setObjectName(QStringLiteral("basementAction"));  // A4-4
  {
    // docs/90 G-05: on by default; off moves a wall alone (its neighbours stay as they are).
    auto* joins = tools->addAction(tr("壁を動かすと、つながっている壁も付いてくる"));
    joins->setObjectName(QStringLiteral("keepWallJoinsAction"));
    joins->setCheckable(true);
    joins->setChecked(modeler_.keepWallJoins());
    joins->setToolTip(tr("壁を動かした時・長さを変えた時に、角・T 字でつながっている壁と、床の外周を合わせます。"
                         "外すと、動かした壁だけが変わります（アプリを閉じると、付いてくる設定に戻ります）"));
    connect(joins, &QAction::toggled, this, [this](bool on) {
      modeler_.setKeepWallJoins(on);
      setStatus(on ? tr("壁を動かすと、つながっている壁も付いてきます") : tr("壁を動かしても、つながっている壁はそのままにします"));
    });
  }
  {
    // docs/159: mitred corners, for the walls picked or for all of them.
    auto mitre = [this](bool on) {
      std::vector<doc::ObjectId> walls;
      for (const doc::ObjectId& id : selection_)
        if (const doc::Object* o = modeler_.document().find(id); o && o->attributes.count("kind") && o->attributes.at("kind") == "wall")
          walls.push_back(id);
      const auto corners = modeler_.mitreWallCorners(walls, on);
      if (!corners) {
        reportError(tr("壁の角を変えられません: %1").arg(userMessage(QString::fromStdString(corners.error()))));
        return;
      }
      const QString which = walls.empty() ? tr("全部の壁") : tr("選んだ壁 %1 枚").arg(walls.size());
      setStatus(on ? tr("%1の角を留めにしました（留めの角は全部で %2 か所。両方の壁を留めにした角だけ。T 字はそのまま。Ctrl+Z で戻せます）").arg(which).arg(*corners)
                   : tr("%1の角の留めを外しました（Ctrl+Z で戻せます）").arg(which));
      refreshPanels();
    };
    // Lane layout1 (docs/lanes/layout1.md): a storey's walls, openings and rooms from a table of its rooms, as layout_storey. In
    // the walls' submenu with the corners (the Tools menu keeps at most 10 groups, GuiPhase1::toolsMenuIsGrouped...).
    QMenu* corners = tools->addMenu(tr("壁（間取り・角の留め）"));
    corners->setObjectName(QStringLiteral("wallCornersMenu"));
    corners->addAction(tr("間取りから壁・開口・室を作る..."), this, &MainWindow::showLayoutStoreyDialog)
        ->setObjectName(QStringLiteral("layoutStoreyAction"));
    corners->addSeparator();
    auto* on = corners->addAction(tr("壁の角を留めにする（選んだ壁、無ければ全部）"));
    on->setObjectName(QStringLiteral("mitreWallCornersAction"));
    on->setToolTip(tr("2 枚の壁が合う角で、両方の壁の端を角の対角線で切ります。壁の面に継ぎ目の線が出ず、"
                      "斜めの角のすき間・重なりも無くなります。壁は壁のまま（長さ・開口・室はそのまま）で、動かすと留めも作り直します"));
    connect(on, &QAction::triggered, this, [mitre] { mitre(true); });
    auto* off = corners->addAction(tr("壁の角の留めを外す（選んだ壁、無ければ全部）"));
    off->setObjectName(QStringLiteral("squareWallCornersAction"));
    connect(off, &QAction::triggered, this, [mitre] { mitre(false); });
  }
  QMenu* timber = tools->addMenu(tr("木造"));
  timber->setObjectName(QStringLiteral("timberToolsMenu"));
  timber->addAction(tr("木造架構を作成・作り直し..."), this, [this] { showTimberFrameDialog(); })->setObjectName(QStringLiteral("timberFrameAction"));
  {  // lane guide2
    QAction* follow = timber->addAction(tr("窓・戸に、脇の柱を付いて来させる"));
    follow->setObjectName(QStringLiteral("frameFollowsAction"));
    follow->setCheckable(true);
    follow->setChecked(modeler_.frameFollows());
    follow->setToolTip(tr("窓・戸を動かす・大きさを変える・足す・消す時に、両脇の柱・まぐさ・窓台・間柱も一緒に直します。外すと、骨組みはそのまま残ります"));
    connect(follow, &QAction::toggled, this, [this](bool on) { modeler_.setFrameFollows(on); });
  }
  timber->addAction(tr("木材の拾い出し..."), this, &MainWindow::showTakeOffDialog)
      ->setObjectName(QStringLiteral("takeOffAction"));
  timber->addSeparator();
  timber->addAction(tr("木造の壁量..."), this, &MainWindow::showWallQuantityDialog)
      ->setObjectName(QStringLiteral("wallQuantityAction"));
  // Lane wallasd1 (docs/lanes/structurecalc.md): the wall lines by 許容応力度, as check_wall_lines / set_wall_line_inputs.
  timber->addAction(tr("鉛直構面の検討（通りごと・参考）..."), this, [this] {
    WallLineDialog dialog(this);
    dialog.exec();
  })->setObjectName(QStringLiteral("wallLineAction"));
  timber->addAction(tr("風圧力（令87条）..."), this, &MainWindow::showWindLoadDialog)
      ->setObjectName(QStringLiteral("windLoadAction"));  // lane wind1
  timber->addAction(tr("接合部の引抜き力（柱頭・柱脚と筋かい）..."), this, &MainWindow::showJointCheckDialog)
      ->setObjectName(QStringLiteral("jointCheckAction"));  // docs/lanes/structurecalc.md
  timber->addAction(tr("柱の軸力・座屈・めり込み..."), this, &MainWindow::showPostCheckDialog)
      ->setObjectName(QStringLiteral("postCheckAction"));  // docs/lanes/structurecalc.md
  timber->addAction(tr("軒先・けらば・屋根ふき材の風..."), this, &MainWindow::showEaveCheckDialog)
      ->setObjectName(QStringLiteral("eaveCheckAction"));  // docs/lanes/structurecalc.md
  timber->addAction(tr("壁の区間候補（開口を除く）..."), this, &MainWindow::showWallBaysDialog)
      ->setObjectName(QStringLiteral("wallBaysAction"));
  // Lane floor1 (docs/lanes/structurecalc.md): the floors and roofs as 水平構面, as floor_diaphragm.
  timber->addAction(tr("水平構面（床・屋根）の検定..."), this, [this] { FloorDiaphragmDialog(this).exec(); })
      ->setObjectName(QStringLiteral("floorDiaphragmAction"));
  // Lane bearingwall (M-5): one bearing wall on the selected wall (or between two columns), as add_bearing_wall.
  timber->addAction(tr("耐力壁を入れる..."), this, &MainWindow::showBearingWallDialog)
      ->setObjectName(QStringLiteral("bearingWallAction"));
  // Lane wallmove1: those whose wall was moved, deleted or cut since, as fit_bearing_walls.
  timber->addAction(tr("耐力壁を今の壁に合わせる..."), this, [this] { fitBearingWalls(); })
      ->setObjectName(QStringLiteral("fitBearingWallsAction"));
  // Lane wallframe (M-6): the frame from the walls drawn (no grid needed), as generate_frame {from_walls}.
  timber->addAction(tr("壁から架構を作る"), this, [this] { makeFrameFromWalls(); })
      ->setObjectName(QStringLiteral("wallFrameAction"));
  // Lane rebarloft (docs/lanes/rebarloft.md): 小屋裏物置 (階・床面積に入れない判定、壁量への加算).
  timber->addAction(tr("小屋裏物置（ロフト）..."), this, &MainWindow::showAtticStorageDialog)
      ->setObjectName(QStringLiteral("atticStorageAction"));
  // Lane seismic1 (docs/lanes/seismic1.md): the weight by storey and the 地震力 of 令第88条, as seismic_load.
  timber->addAction(tr("建物の重さと地震力（令88条）..."), this, [this] { SeismicLoadDialog(this).exec(); })
      ->setObjectName(QStringLiteral("seismicLoadAction"));
  timber->addAction(tr("架構チェック"), this, &MainWindow::showFrameCheckPanel)->setObjectName(QStringLiteral("frameCheckAction"));
  // Lane fix1 (docs/lanes/fix1.md): the proposals for the structural fails, previewed, put in only when asked.
  timber->addAction(tr("直し案（構造の NG）..."), this, &MainWindow::showStructureFixesDialog)
      ->setObjectName(QStringLiteral("structureFixesAction"));
  timber->addAction(tr("構造の診断（画面に重ねる）..."), this, &MainWindow::showStructureDiagnostics)
      ->setObjectName(QStringLiteral("structureDiagnosticsAction"));
  auto* members3d = timber->addAction(tr("部材の検定を 3D で見る（梁・柱・壁・基礎、参考）..."), this, &MainWindow::showMemberResults);  // lanes structview1, 2
  members3d->setObjectName(QStringLiteral("memberResultsAction"));
  members3d->setStatusTip(tr("梁・柱・壁・基礎を、検定比の色で 3D に出します（前の名前：梁の検定を 3D で見る）"));
  timber->addAction(tr("構造の確かめ方（許容応力度計算の入口）..."), this, &MainWindow::showStructuralRouteDialog)  // lane route1
      ->setObjectName(QStringLiteral("structuralRouteAction"));
  QMenu* foundations = tools->addMenu(tr("基礎"));
  foundations->setObjectName(QStringLiteral("foundationToolsMenu"));
  foundations->addAction(tr("布基礎計画（土台から作成・作り直し）..."), this, &MainWindow::showFoundationDialog)
      ->setObjectName(QStringLiteral("foundationAction"));
  foundations->addAction(tr("べた基礎計画（土台から作成・作り直し）..."), this, &MainWindow::showFoundationMatDialog)
      ->setObjectName(QStringLiteral("foundationMatAction"));
  foundations->addAction(tr("束石・独立基礎計画（床束・柱から）..."), this, &MainWindow::showFoundationPadsDialog)
      ->setObjectName(QStringLiteral("foundationPadsAction"));
  // Lane rebarloft (docs/lanes/rebarloft.md): the rebar and the 人通口 of a strip or mat plan.
  foundations->addAction(tr("配筋・人通口（告示1347号）..."), this, [this] { showFoundationRebarDialog(); })
      ->setObjectName(QStringLiteral("foundationRebarAction"));
  // Lane pile3 (docs/lanes/pile3.md): the piles (基礎ぐい): the panel and the tool that puts them on the view.
  foundations->addAction(tr("杭（基礎ぐい）を置く・仕様..."), this, [this] {
        showFoundationPilesPanel();
        startPilePlacing();
      })
      ->setObjectName(QStringLiteral("foundationPilesAction"));
  foundations->addSeparator();
  foundations->addAction(tr("基礎までの支持先（柱・土台・床束）..."), this, &MainWindow::showFoundationSupportsDialog)
      ->setObjectName(QStringLiteral("foundationSupportsAction"));
  foundations->addAction(tr("地盤・鉄筋・コンクリートの許容応力度と接地圧（参考値）..."), this, [this] { showGroundStressDialog(); })
      ->setObjectName(QStringLiteral("groundStressAction"));  // lane ground2 (docs/lanes/ground2.md)
  foundations->addAction(tr("べた基礎の接地圧と転倒..."), this, &MainWindow::showFoundationPressureDialog)  // docs/lanes/structurecalc.md
      ->setObjectName(QStringLiteral("foundationPressureAction"));
  foundations->addAction(tr("基礎梁と底盤の曲げ・せん断..."), this, &MainWindow::showFoundationBeamDialog)  // docs/lanes/structurecalc.md
      ->setObjectName(QStringLiteral("foundationBeamAction"));
  // Lane doma (docs/lanes/doma.md): a room (or the part a selected rectangle covers) made an earth floor.
  foundations->addSeparator();
  foundations->addAction(tr("土間にする（玄関の土間・上がり框）..."), this, [this] { showEarthFloorDialog(); })
      ->setObjectName(QStringLiteral("earthFloorAction"));
  // Lane sillwall (docs/lanes/sillwall.md): the outer walls' outer layers down past the sills, with the 水切り.
  foundations->addSeparator();
  foundations->addAction(tr("外壁を土台まで下ろす（水切り）"), this, [this] {
    std::vector<doc::ObjectId> walls;  // the walls selected, or every outer wall
    for (const doc::ObjectId& id : selection_) {
      const doc::Object* o = modeler_.document().find(id);
      if (o && o->attributes.count("kind") && o->attributes.at("kind") == "wall") walls.push_back(id);
    }
    const auto fits = modeler_.fitWallsToSill(walls);
    if (!fits) {
      reportError(tr("外壁を土台まで下ろせません: %1").arg(userMessage(QString::fromStdString(fits.error()))));
      return;
    }
    int fitted = 0, noSill = 0;
    for (const auto& f : *fits) {
      if (f.status == "fitted") ++fitted;
      else if (f.status == "no_sill") ++noSill;
    }
    if (fitted == 0)
      reportError(tr("下ろせる外壁がありません（外壁の下に土台がありません。架構を作ってから、もう一度）"));
    else
      setStatus(tr("外壁 %1 枚の外側の層を、土台の外側を通して基礎天端まで下ろし、水切りを付けました（Ctrl+Z で戻せます）%2")
                    .arg(fitted)
                    .arg(noSill > 0 ? tr("。下に土台が無い外壁 %1 枚はそのままです").arg(noSill) : QString()));
    refreshPanels();
  })->setObjectName(QStringLiteral("wallsToSillAction"));
  foundations->addAction(tr("外壁の裾を外す（土台まで下ろす前に戻す）"), this, [this] {
    std::vector<doc::ObjectId> walls;
    for (const doc::ObjectId& id : selection_) {
      const doc::Object* o = modeler_.document().find(id);
      if (o && o->attributes.count("kind") && o->attributes.at("kind") == "wall") walls.push_back(id);
    }
    const Status s = modeler_.releaseWallsFromSill(walls);
    if (!s) reportError(tr("外壁の裾を外せません: %1").arg(userMessage(QString::fromStdString(s.message()))));
    else setStatus(tr("外壁の裾と水切りを外しました（Ctrl+Z で戻せます）"));
    refreshPanels();
  })->setObjectName(QStringLiteral("wallsFromSillAction"));
  tools->addSeparator();
  // Direct entries (spec §4.2): the member tool with each one's own last
  // settings; one palette button stays.
  QMenu* members = tools->addMenu(tr("部材を引く"));
  members->setObjectName(QStringLiteral("membersMenu"));
  const std::pair<QString, std::string> memberEntries[] = {
      {tr("鋼材（断面を選んで2点）"), "steel"}, {tr("柱（脚部＋高さ）"), "column"}, {tr("梁（上端基準で2点）"), "beam"},
      {tr("土台（土台天端の平面で2点）"), "sill"}};
  for (const auto& [label, entry] : memberEntries) {
    QAction* a = members->addAction(label);
    a->setObjectName(QStringLiteral("memberEntry_") + QString::fromStdString(entry));
    connect(a, &QAction::triggered, this, [this, entry = entry] { startMember(entry); });
  }
  tools->addAction(tr("開口を等間隔に配置..."), this, &MainWindow::showOpeningsDialog);
  QMenu* settingsMenu = tools->addMenu(tr("設定（壁・部材・床・開口）"));
  settingsMenu->setObjectName(QStringLiteral("toolSettingsMenu"));
  settingsMenu->addAction(tr("壁の設定..."), this, &MainWindow::showWallSettingsDialog);
  settingsMenu->addAction(tr("部材の設定..."), this, &MainWindow::showMemberSettingsDialog);
  settingsMenu->addAction(tr("床の設定..."), this, &MainWindow::showSlabSettingsDialog);
  settingsMenu->addAction(tr("開口の設定..."), this, &MainWindow::showOpeningSettingsDialog);
  settingsMenu->addAction(tr("床・屋根の種類（登録・層）..."), this, &MainWindow::showElementTypesDialog)
      ->setObjectName(QStringLiteral("elementTypesAction"));
  settingsMenu->addAction(tr("選んだ壁・床・屋根の断熱..."), this, &MainWindow::showInsulationDialog)
      ->setObjectName(QStringLiteral("insulationAction"));  // docs/215
  {  // lane mirror: whether the mirror tool turns doors and windows over with their walls (on by default)
    QAction* hands = settingsMenu->addAction(tr("鏡像で建具の左右も反転"));
    hands->setObjectName(QStringLiteral("mirrorFlipHandsAction"));
    hands->setCheckable(true);
    hands->setChecked(MirrorTool::flipHands());
    connect(hands, &QAction::toggled, this, [](bool on) { MirrorTool::setFlipHands(on); });
  }
  QMenu* alignMenu = tools->addMenu(tr("整列（最初に選んだ物に揃える）"));
  const char* axisNames[] = {"X", "Y", "Z"};
  for (int axis = 0; axis < 3; ++axis) {
    const QString a = QString::fromLatin1(axisNames[axis]);
    alignMenu->addAction(tr("%1 最小").arg(a), this, [this, axis] { alignSelection(axis, -1); });
    alignMenu->addAction(tr("%1 中心").arg(a), this, [this, axis] { alignSelection(axis, 0); });
    alignMenu->addAction(tr("%1 最大").arg(a), this, [this, axis] { alignSelection(axis, 1); });
    if (axis < 2) alignMenu->addSeparator();
  }

  buildArchitectureToolbar(view);

  // --- AI integration (off by default; see docs/06_ai_integration.md)
  QMenu* ai = menuBar()->addMenu(tr("AI 連携(&A)"));
  aiAction_ = ai->addAction(tr("外部 AI からの操作を許可"));
  aiAction_->setCheckable(true);
  aiAction_->setToolTip(tr("ローカルMCPと、有効にしたリモートMCP接続からモデルを操作できるようにします"));
  connect(aiAction_, &QAction::toggled, this, [this](bool on) { setAiAccess(on); });
  {
    // docs/111: a copy as a new file only (never over a file, the user's own file untouched).
    auto* saveCopy = ai->addAction(tr("AI に別名保存を許可（上書きはしない）"));
    saveCopy->setObjectName(QStringLiteral("aiSaveCopyAction"));
    saveCopy->setCheckable(true);
    saveCopy->setToolTip(tr("AI が、今のモデルを新しい名前の .sbr ファイルに保存できます。すでにあるファイルには書きません。"
                            "開いているファイル（あなたの保存）は変わりません"));
    const bool allowed = QSettings().value(QStringLiteral("ai/allowSaveCopy"), true).toBool();
    saveCopy->setChecked(allowed);
    aiBridge_->setAllowSaveCopy(allowed);
    connect(saveCopy, &QAction::toggled, this, [this](bool on) {
      aiBridge_->setAllowSaveCopy(on);
      QSettings().setValue(QStringLiteral("ai/allowSaveCopy"), on);
      setStatus(on ? tr("AI の別名保存を許可しました（上書きはしません）") : tr("AI の別名保存を止めました"));
    });
  }
  {
    // docs/242: everything for the AI on this PC (on by default; not for the ChatGPT connection).
    auto* debug = ai->addAction(tr("この PC の AI にファイル操作と画面操作を許す"));
    debug->setObjectName(QStringLiteral("aiDebugAction"));
    debug->setCheckable(true);
    debug->setToolTip(tr("この PC の MCP（Claude など）が、好きな場所へのファイルの保存・開く・書き出しと、"
                         "メニュー・窓の操作（入力・ボタン）をできます。ChatGPT の接続（クラウドからトンネル経由）には許しません"));
    const bool on = QSettings().value(QStringLiteral("ai/debugMode"), true).toBool();
    debug->setChecked(on);
    aiBridge_->setDebugMode(on);
    connect(debug, &QAction::toggled, this, [this](bool checked) {
      aiBridge_->setDebugMode(checked);
      QSettings().setValue(QStringLiteral("ai/debugMode"), checked);
      setStatus(checked ? tr("この PC の AI に、ファイル操作と画面操作を許しました")
                        : tr("この PC の AI のファイル操作と画面操作を止めました"));
    });
  }
  ai->addAction(tr("MCP 接続設定をコピー"), this, [this] {
    QString exe = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("sbr_mcp"));
#ifdef Q_OS_WIN
    exe += QStringLiteral(".exe");
#endif
    const nlohmann::json config = {
        {"mcpServers", {{"sketchbrep", {{"command", QDir::toNativeSeparators(exe).toStdString()}}}}}};
    QApplication::clipboard()->setText(QString::fromStdString(config.dump(2)));
    setStatus(tr("MCP 設定をコピーしました（Claude Desktop などの設定ファイルに貼り付け）"));
  });
  ai->addAction(tr("リモートMCP接続..."),this,&MainWindow::showChatGptConnection);
  ai->addAction(tr("AI 連携について"), this, [this] {
    QMessageBox::information(
        this, tr("AI 連携"),
        // Lane persona1b (U-20): what each switch of this menu allows, as they are now.
        tr("「外部 AI からの操作を許可」に印を付けると、このパソコン上の AI クライアント（Claude など）が "
           "モデルを操作できます。<br><br>"
           "・AI の操作も画面と同じ道で行われ、形のチェック・失敗した時の取り消し・元に戻す（Ctrl+Z）が効きます<br>"
           "・「この PC の AI にファイル操作と画面操作を許す」に印がある時（初めは印あり）は、ファイルを開く・保存・書き出しと、"
           "メニュー・窓の操作（入力・ボタン）もできます。AI が開いたファイルは窓の題に出ます<br>"
           "・その印が無い時、AI はファイルを開く・上書き保存・書き出しはできません。"
           "「AI に別名保存を許可」に印がある時だけ、新しい名前の .sbr ファイルに写しを保存できます（すでにあるファイルには書きません）<br>"
           "・通常のMCP接続は同じユーザーのローカルプロセスのみです。リモートMCP接続を開始した場合は専用URLからも操作できます<br><br>"
           "AIクライアントは利用者が選べます。特定の AI や有料の AI の契約は要りません。<br>つなぎ方: この PC の AI には「MCP 接続設定をコピー」で写した設定を AI の設定に貼ります。ほかの所の AI は「リモートMCP接続...」を使います。操作の可否はサービス・プラン・環境に依存します。"));
  });

  // Lane wording2 (U-09, docs/406 その 9「全部おすすめで」): the permit's menus on the bar in the order of 申請図の工程 (they
  // were under ファイル › 敷地・配置図, 27 items with the energy ones), and the solid and surface operations as one menu at
  // the back. The same actions moved (their object names, shortcuts and the AI's ui_trigger by name keep working).
  {
    const auto actionOf = [](QMenu* menu, const char* start) -> QAction* {
      for (QAction* a : menu->actions())
        if (a->text().startsWith(QString::fromUtf8(start))) return a;
      return nullptr;
    };
    const auto move = [](QMenu* from, QAction* a, QMenu* to) {
      if (!a) return;
      from->removeAction(a);
      to->addAction(a);
    };
    auto* permit = new QMenu(tr("申請(&P)"), this);
    permit->setObjectName(QStringLiteral("permitMenu"));
    move(file, actionOf(file, "申請図の工程"), permit);
    permit->addSeparator();
    QMenu* siteMenu = permit->addMenu(tr("敷地・配置図"));
    siteMenu->setObjectName(QStringLiteral("siteMenu"));
    for (const char* t : {"選んだ輪郭を敷地境界にする", "敷地境界の指定を解除", "道路・接道情報", "道路情報の指定を解除", "用途地域の区分",
                          "高さ制限の条件", "敷地の条例の条件", "地区計画・建築協定", "建物の接地外周・高さ", "接地外周の指定を解除",
                          "付近見取図の位置", "配置図の排水・擁壁", "塀を描く（選んだ線から）", "塀を描く（敷地でクリック）", "外構を入れる", "敷地内の通路", "境界標（杭）の種類", "屋根の部品", "屋根の部材"})
      move(site, actionOf(site, t), siteMenu);
    move(view, siteNorthMenu->menuAction(), siteMenu);  // 敷地の真北 was under 表示
    permit->addSeparator();
    move(site, actionOf(site, "防火区画・開口部の確認"), permit);
    move(site, actionOf(site, "延焼ライン・防火設備の確認"), permit);
    move(file, actionOf(file, "構造・材料の入力"), permit);
    move(file, actionOf(file, "柱と梁の検定"), permit);  // docs/lanes/member1.md
    move(file, actionOf(file, "土台とアンカーボルトの検定"), permit);  // docs/lanes/structurecalc.md
    permit->addSeparator();
    for (const char* t : {"計画概要の項目", "その他の申請・届出と照合の範囲", "確認申請のWord様式", "提出図書を照合"})
      move(site, actionOf(site, t), permit);
    // Lane change1: after the 確認済証: freeze the set, the changes since and the 軽微な変更説明書.
    permit->addSeparator();
    permit->addAction(tr("確認済の図書と変更（軽微な変更）..."), this, [this] { showPermitChangesDialog(); })
        ->setObjectName(QStringLiteral("permitChangesAction"));
    auto* energy = new QMenu(tr("省エネ(&N)"), this);
    energy->setObjectName(QStringLiteral("energyMenu"));
    for (const char* t : {"省エネの適用ルート・地域", "外皮の入力表", "省エネの Web プログラムで計算", "設備の機器", "一次エネの設備と計算",
                          "省エネ適判の図書の照合"})
      move(site, actionOf(site, t), energy);
    // Lane uxreview2: the four calculations of the structure one after another, whichever menu each also stays in (the
    // members' one was only under 申請, the ground's only under 基礎).
    if (auto* timberMenu = findChild<QMenu*>(QStringLiteral("timberToolsMenu")))
      if (auto* after = findChild<QAction*>(QStringLiteral("frameCheckAction"))) {
        timberMenu->insertSeparator(after);
        for (const char* name : {"seismicLoadAction", "windLoadAction", "memberCheckAction", "groundStressAction"})
          if (auto* action = findChild<QAction*>(QLatin1String(name))) timberMenu->insertAction(after, action);
        timberMenu->insertSeparator(after);
      }
    // Lane uxwalk1: an item added since and not named above belongs with the site too, not in a second menu left under ファイル
    // (the third time one was: 外構, 屋根の部品, then 境界標).
    for (QAction* a : site->actions())
      if (!a->isSeparator()) move(site, a, siteMenu);
    file->removeAction(site->menuAction());
    auto* modeling = new QMenu(tr("モデリング(&M)"), this);
    modeling->setObjectName(QStringLiteral("modelingMenu"));
    for (QAction* a : solid->actions()) move(solid, a, modeling);
    modeling->addSection(tr("曲面"));
    for (QAction* a : freeform->actions()) move(freeform, a, modeling);
    menuBar()->removeAction(solid->menuAction());
    menuBar()->removeAction(freeform->menuAction());
    menuBar()->insertMenu(ai->menuAction(), permit);
    menuBar()->insertMenu(ai->menuAction(), energy);
    menuBar()->insertMenu(ai->menuAction(), modeling);
  }

  QMenu* help = menuBar()->addMenu(tr("ヘルプ(&H)"));
  help->addAction(tr("操作方法・ヘルプ"), QKeySequence(QKeySequence::HelpContents), this, [this] { showHelp(); })
      ->setObjectName(QStringLiteral("helpAction"));
  help->addAction(tr("やりたい事から探す（索引）"), this, [this] { showHelp(QStringLiteral("index")); })
      ->setObjectName(QStringLiteral("helpIndexAction"));
  help->addAction(tr("できない事・まだ見ていない事"), this, [this] { showHelp(QStringLiteral("limits")); })
      ->setObjectName(QStringLiteral("helpLimitsAction"));
  help->addAction(tr("キーの一覧"), this, [this] { showHelp(QStringLiteral("keys")); });
  help->addAction(tr("不具合を報告..."), this, &MainWindow::showBugReport)
      ->setObjectName(QStringLiteral("bugReportAction"));
  help->addSeparator();
  help->addAction(tr("SketchBRep について"), this, &MainWindow::showAbout);
}

// Lane uxwalk1: the lowest thing a level's plan shows. A level that is no floor (軒高) shows the storey under it: the roof is
// drawn on its walls, and nothing of them was in sight.
static double planFloorOf(const doc::Document& document, double elevation, const QString& name) {
  if (doc::floorLevelStorey(name.toStdString()) != 0) return elevation;
  std::optional<double> under;
  for (const doc::FloorLevel& level : document.settings().levels)
    if (doc::floorLevelStorey(level.name) != 0 && level.elevation < elevation - 1.0 && (!under || level.elevation > *under)) under = level.elevation;
  return under.value_or(elevation);
}

void MainWindow::buildArchitectureToolbar(QMenu* viewMenu) {
  auto* bar = new QToolBar(tr("建築"), this);
  bar->setObjectName(QStringLiteral("architectureToolbar"));
  bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  addToolBarBreak(Qt::TopToolBarArea);
  addToolBar(Qt::TopToolBarArea, bar);
  viewMenu->addAction(bar->toggleViewAction());
  // Lane visual1 (docs/406 その 20): 重ねて見せる, in the 表示 menu and on this bar (its last button).
  auto* overlay = viewMenu->addAction(tr("重ねて見せる（余裕の目安・工程の残り）..."), this, &MainWindow::showOverlayPanel);
  overlay->setObjectName(QStringLiteral("overlayAction"));
  overlay->setToolTip(tr("壁量・四分割・柱（N値・小径）の余裕と、申請図の工程の残りを、3D と平面に色で重ねます（基準を満たすという判定ではありません）"));

  // Lane uilayout1 (案 1): the panels on the right in one column of tabs, or two side by side where the window has room.
  auto* columns = viewMenu->addAction(tr("右の列を 2 列に分ける（工程・点検と属性を並べる）"));
  columns->setObjectName(QStringLiteral("rightTwoColumnsAction"));
  columns->setCheckable(true);
  const auto columnsState = [this, columns] {
    const QSignalBlocker quiet(columns);
    columns->setChecked(rightColumn_->two());
    columns->setEnabled(rightColumn_->twoOffered());
    columns->setToolTip(rightColumn_->twoOffered() ? tr("工程・点検と、属性・タグ・素材を、別々の列に並べます。選んだ形は次も同じです")
                                                   : tr("画面の幅が %1 より広い時に選べます（今は 1 列のタブ）").arg(RightColumn::kTwoFrom));
  };
  columnsState();
  connect(rightColumn_, &RightColumn::formChanged, columns, columnsState);
  connect(columns, &QAction::toggled, this, [this](bool on) { rightColumn_->setTwo(on); });

  auto* level = new QToolButton(bar);
  level->setObjectName(QStringLiteral("architecturePlanLevel"));
  level->setPopupMode(QToolButton::InstantPopup);
  auto* menu = new QMenu(level);
  level->setMenu(menu);
  auto showPlane = [this, level] {
    const bool plan = viewport_->lockedView() == Viewport::StandardView::Top;
    const QString height = QString::fromStdString(units::formatLength(viewport_->workOffset(), 0));
    // lane persona1a (U-16): a frame's own level by its label (「木造架構 1 1FL」 → 「1FL」)
    const QString name = QString::fromStdString(doc::levelLabel(modeler_.document(), viewport_->workOffsetName().toStdString()));
    // docs/lanes/uiwin4.md: the level alone on the button; its height and the cut's in the tip (they took a fifth of the row).
    level->setText(plan ? tr("平面 %1").arg(name.isEmpty() ? height : name) : tr("平面で描く"));
    QString tip = tr("レベルを選んで平面で描く。吸着点も選んだ高さにそろえます。高さは作業面から変更できます");
    if (plan) {
      QString now = tr("今：%1").arg(name.isEmpty() ? height : tr("%1（%2）").arg(name, height));
      if (viewport_->planCut())
        now += tr("　FL+%1 で切断").arg(QString::fromStdString(units::formatLength(*viewport_->planCut() - viewport_->workOffset(), 0)));
      tip = now + QLatin1Char('\n') + tip;
    }
    level->setToolTip(tip);
  };
  connect(viewport_, &Viewport::viewLockChanged, this, showPlane);
  connect(viewport_, &Viewport::workPlaneChanged, this, showPlane);
  showPlane();
  connect(menu, &QMenu::aboutToShow, this, [this, menu] {
    menu->clear();
    auto choose = [this](double elevation, const QString& name) { showPlanAt(elevation, name); };
    menu->addAction(tr("地面（Z=0）"), this, [choose] { choose(0, tr("地面")); })
        ->setObjectName(QStringLiteral("architectureGround"));
    // Lane guide2: a timber frame's own heights (「木造架構 1 基礎天端」) stood among the storeys and were pressed for them:
    // they go in a submenu of their own; a storey the frame made itself stays with the storeys.
    for (QMenu* old : menu->findChildren<QMenu*>(QStringLiteral("architectureFrameLevels"), Qt::FindDirectChildrenOnly)) delete old;
    const auto ofFrame = [this](const doc::FloorLevel& l) {
      if (doc::floorLevelStorey(l.name) != 0) return false;
      for (const doc::Object& o : modeler_.document().objects())
        if (const auto* g = std::get_if<doc::GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty() && l.name.rfind(o.name + " ", 0) == 0) return true;
      return false;
    };
    QMenu* frameLevels = nullptr;
    for (const auto& l : modeler_.levels()) {
      QMenu* into = menu;
      if (ofFrame(l)) {
        if (!frameLevels) {
          frameLevels = new QMenu(tr("架構の高さ（基礎天端・土台天端など）"), menu);
          frameLevels->setObjectName(QStringLiteral("architectureFrameLevels"));
        }
        into = frameLevels;
      }
      auto* action = into->addAction(tr("%1（%2）")
          .arg(QString::fromStdString(l.name), QString::fromStdString(units::formatLength(l.elevation, 0))));
      action->setObjectName(QStringLiteral("architectureLevel_") + QString::fromStdString(l.id));
      connect(action, &QAction::triggered, this, [this, choose, id = l.id] {
        // Resolve the stable ID again: a model edit while the menu is open
        // must not apply the removed level's cached height.
        for (const auto& current : modeler_.levels()) {
          if (current.id == id) { choose(current.elevation, QString::fromStdString(current.name)); return; }
        }
      });
    }
    if (frameLevels) menu->addMenu(frameLevels);
    menu->addSeparator();
    auto* below = menu->addAction(tr("下の階を隠す（床面から 400 より下で、床より上に出ない物）"));
    below->setObjectName(QStringLiteral("architectureHideBelow"));
    below->setCheckable(true);
    below->setChecked(hideBelowPlan_);
    below->setToolTip(tr("平面で、下の階の壁・柱や基礎を表示しません。床・床梁と、床を貫く通し柱などは残ります。"
                         "線・通り芯・寸法は隠しません。モデルは変わりません"));
    connect(below, &QAction::toggled, this, [this](bool on) { setHideBelowPlan(on); });
    // docs/120: in 3D, one storey only (the others are not shown; the model is not changed).
    menu->addSeparator();
    // (The menu is made again each time it opens: the old submenu goes, or its actions linger.)
    for (QMenu* old : menu->findChildren<QMenu*>(QStringLiteral("architectureShowStorey"), Qt::FindDirectChildrenOnly)) delete old;
    auto* storeys = menu->addMenu(tr("3D で 1 つの階だけ見せる"));
    storeys->setObjectName(QStringLiteral("architectureShowStorey"));
    auto* all = new QAction(tr("全部の階を見せる"), storeys);
    all->setObjectName(QStringLiteral("architectureShowAllStoreys"));
    all->setEnabled(viewport_->shownStorey().has_value());
    for (const Storey& storey : storeysToShow()) {
      auto* only = storeys->addAction(QString::fromStdString(storey.names.front()));
      only->setObjectName(QStringLiteral("architectureShowStorey_") + QString::fromStdString(storey.ids.front()));
      connect(only, &QAction::triggered, this, [this, storey, all] {
        showStoreyAlone(&storey);
        all->setEnabled(true);
      });
    }
    std::vector<doc::FloorLevel> sorted = modeler_.levels();
    std::stable_sort(sorted.begin(), sorted.end(), [](const doc::FloorLevel& a, const doc::FloorLevel& b) { return a.elevation < b.elevation; });
    // docs/121: a storey copied to the next level up.
    for (QMenu* old : menu->findChildren<QMenu*>(QStringLiteral("architectureCopyStorey"), Qt::FindDirectChildrenOnly)) delete old;
    auto* copyMenu = menu->addMenu(tr("階を上の階へ写す"));
    copyMenu->setObjectName(QStringLiteral("architectureCopyStorey"));
    for (std::size_t i = 0; i < sorted.size(); ++i) {
      if (i > 0 && std::abs(sorted[i].elevation - sorted[i - 1].elevation) < 1e-6) continue;
      const doc::FloorLevel* above = nullptr;
      for (std::size_t j = i + 1; j < sorted.size() && !above; ++j)
        if (sorted[j].elevation > sorted[i].elevation + 1e-6) above = &sorted[j];
      if (!above) continue;
      auto* action = copyMenu->addAction(tr("%1 → %2").arg(QString::fromStdString(sorted[i].name), QString::fromStdString(above->name)));
      action->setObjectName(QStringLiteral("architectureCopyStorey_") + QString::fromStdString(sorted[i].id));
      connect(action, &QAction::triggered, this, [this, from = sorted[i].id, to = above->id, toName = QString::fromStdString(above->name)] {
        const auto copied = modeler_.copyStorey(from, to);
        if (!copied) {
          reportError(tr("階を写せません: %1").arg(userMessage(QString::fromStdString(copied.error()))));
          return;
        }
        QString text = tr("%1 へ写しました（壁 %2・床 %3・室 %4・ほか %5。Ctrl+Z で戻せます）")
                           .arg(toName).arg(copied->walls).arg(copied->slabs).arg(copied->rooms).arg(copied->others);
        if (copied->slabsLeft) text += tr("。%1 には床があったので、床は写していません").arg(toName);
        setStatus(text);
      });
    }
    if (copyMenu->isEmpty()) copyMenu->setEnabled(false);
    storeys->addSeparator();
    storeys->addAction(all);
    connect(all, &QAction::triggered, this, [this, all] {
      showStoreyAlone(nullptr);
      all->setEnabled(false);
    });
    menu->addSeparator();
    menu->addAction(findChild<QAction*>(QStringLiteral("editLevelsAction")));
    menu->addAction(findChild<QAction*>(QStringLiteral("createGridAction")));
    // docs/122: members drawn before, onto the grid's crossings.
    auto* pin = menu->addAction(tr("柱・梁・壁を通り芯に付ける（選んだ物、無ければ全部）"));
    pin->setObjectName(QStringLiteral("architecturePinToGrid"));
    connect(pin, &QAction::triggered, findChild<QAction*>(QStringLiteral("pinToGridAction")), &QAction::trigger);
    // docs/144: and let go again.
    auto* unpin = menu->addAction(tr("通り芯から外す（選んだ物、無ければ全部）"));
    unpin->setObjectName(QStringLiteral("architectureUnpinFromGrid"));
    connect(unpin, &QAction::triggered, this, [this] {
      const auto freed = modeler_.unpinFromGrid(selection_);
      if (!freed) {
        reportError(tr("通り芯から外せません: %1").arg(userMessage(QString::fromStdString(freed.error()))));
        return;
      }
      setStatus(tr("%1 つを通り芯から外しました（その場に残り、通り芯を動かしても付いてきません。Ctrl+Z で戻せます）").arg(*freed));
    });
  });
  bar->addWidget(level);
  bar->addAction(tr("3D"), this, [this] { viewport_->unlockView(); })
      ->setObjectName(QStringLiteral("architecture3D"));
  bar->addSeparator();
  // Reuse the same actions as the palette: tool state and shortcuts stay
  // shared, and geometry edits keep their existing undo contract.
  auto drawing = [this, bar](ToolId tool, const QString& name, auto settings) {
    auto* button = new QToolButton(bar);
    button->setObjectName(name);
    button->setDefaultAction(toolActions_[static_cast<int>(tool)]);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    auto* options = new QMenu(button);
    options->addAction(tr("寸法・配置の設定..."), this, settings);
    button->setMenu(options);
    bar->addWidget(button);
  };
  drawing(ToolId::Wall, QStringLiteral("architectureWall"), &MainWindow::showWallSettingsDialog);
  // docs/lanes/uiwin4.md: what a wall or an opening is made as, at the end of the row and only while it is of use (showBarOptions):
  // the tools keep their places, and half the row was lists not in use.
  std::vector<QWidget*> wallOptions, openingOptions;
  {
    // The wall kind: a timber build-up drawn on the column centre
    // line (outside / inside from the line), or the plain thickness of the settings.
    auto* kind = new QComboBox(bar);
    kind->setObjectName(QStringLiteral("architectureWallType"));
    kind->addItem(tr("壁の仕様：厚さ指定"), QString());
    for (const auto& type : construction::wallTypes())
      kind->addItem(QString::fromStdString(type.name), QString::fromStdString(type.id));
    kind->setToolTip(tr("木造の壁の仕様。柱心の線で描くと、外側・内側の仕上げの厚みが付きます（数値は作図の目安）。"
                        "外壁は進む向きの左が外。閉じた外周は自動で外向き"));
    kind->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    kind->setPlaceholderText(tr("（壁ごとに違う仕様）"));
    wallOptions.push_back(kind);
    auto* flip = new QToolButton(bar);
    flip->setObjectName(QStringLiteral("architectureWallFlip"));
    flip->setText(tr("外⇄内"));
    flip->setCheckable(true);
    flip->setToolTip(tr("外側を進む向きの右にする（開いた線の外壁で、外と内が逆の時）"));
    wallOptions.push_back(flip);
    auto apply = [this, kind, flip](bool flipped) {
      // Walls selected (not drawing): the picker changes them; 外⇄内 turns their outside round.
      // Only with the select tool: a wall is also selected after a window is put in it (docs/lanes/uiwin3.md).
      if (active_ == selectTool_.get() && !kind->currentData().toString().isEmpty()) {
        std::vector<doc::ObjectId> walls;
        for (const doc::ObjectId& s : selection_) {
          const doc::Object* o = modeler_.document().find(s);
          if (o && o->attributes.count("kind") && o->attributes.at("kind") == "wall") walls.push_back(s);
        }
        if (!walls.empty()) {
          WallTool::Settings s = wallTool_->settings();
          s.type = kind->currentData().toString().toStdString();
          wallTool_->setSettings(s);
          flip->setEnabled(true);
          const auto loads = doc::loadsForBuildUp(modeler_.document(), walls, s.type);  // lane guidefix1 (不具合 4)
          const auto r = doc::setWallTypeOnPosts(modeler_, walls, s.type, std::nullopt, s.core, flipped ? "flip" : "auto")  /* lane mcpgap1 */;
          if (r) tellLoads(QString::fromStdString(loads.note));
          if (!r) reportError(tr("壁の仕様を変えられません: %1").arg(QString::fromStdString(r.error())));
          else
            setStatus(tr("選んだ壁 %1 枚を「%2」にしました（Ctrl+Z で戻せます）").arg(walls.size()).arg(kind->currentText()));
          return;
        }
      }
      WallTool::Settings s = wallTool_->settings();
      s.type = kind->currentData().toString().toStdString();
      s.outsideRight = flip->isChecked();
      wallTool_->setSettings(s);
      flip->setEnabled(!s.type.empty());
      if (active_ != wallTool_.get()) activateTool(ToolId::Wall);
      setStatus(wallTool_->settingsText());
    };
    connect(kind, &QComboBox::activated, this, [apply] { apply(false); });
    connect(flip, &QToolButton::toggled, this, [apply] { apply(true); });
    flip->setEnabled(false);
  }
  drawing(ToolId::Slab, QStringLiteral("architectureSlab"), &MainWindow::showSlabSettingsDialog);
  drawing(ToolId::Opening, QStringLiteral("architectureOpening"), &MainWindow::showOpeningSettingsDialog);
  findChild<QToolButton*>(QStringLiteral("architectureOpening"))->setToolTip(
      tr("開口（窓・ドア）: 平面の壁、または3D・立面の壁面をクリック。引違い窓・片開きドアなどは、押すと帯の右の端に出る「建具を選ぶ」から。右の矢印から幅・高さ・腰高を設定"));
  {
    // docs/189: the fitting to put in: choosing one sets the size and
    // the kind and takes the opening tool (a click on a wall puts the opening and the fitting in,
    // then the mouse chooses the way a door opens).
    struct Preset {
      const char* label;
      double width, height, sill;
      const char* fitting;
    };
    static const Preset presets[] = {
        {"片開きドア 800×2000", 800, 2000, 0, R"({"type":"swing_single"})"},
        {"親子ドア 1200×2000", 1200, 2000, 0, R"({"type":"swing_unequal","child":400})"},
        {"両開きドア 1600×2000", 1600, 2000, 0, R"({"type":"swing_double"})"},
        {"片引き戸 1600×2000", 1600, 2000, 0, R"({"type":"sliding_single"})"},
        {"引違い戸 1690×2000", 1690, 2000, 0, R"({"type":"sliding_double"})"},
        {"折れ戸 1200×2000", 1200, 2000, 0, R"({"type":"folding"})"},
        {"引違い窓 1690×1170・腰 900", 1690, 1170, 900, R"({"type":"sliding_double"})"},
        {"掃き出し窓 1690×2000", 1690, 2000, 0, R"({"type":"sliding_double"})"},
        {"はめ殺し窓 600×600・腰 1200", 600, 600, 1200, R"({"type":"window"})"},
        {"開口だけ 900×2100", 900, 2100, 0, R"({"type":"none"})"},
        // Lane fittings1: no sizes of ours: the opening's as they are set (a width of 0), from the floor.
        {"シャッター 巻き上げ（車庫など）", 0, 0, 0, R"({"type":"shutter","form":"roll"})"},
        {"オーバーヘッドドア（車庫など）", 0, 0, 0, R"({"type":"shutter","form":"overhead"})"},
        {"引込み戸", 0, 0, 0, R"({"type":"sliding_pocket","slide":"left"})"},
        {"3枚引き戸", 0, 0, 0, R"({"type":"sliding_triple","slide":"left"})"},
        {"3枚引違い戸", 0, 0, 0, R"({"type":"sliding_triple","slide":"both"})"},
        {"折れ戸 両側へたたむ（収納など）", 0, 0, 0, R"({"type":"folding","fold":"both","swing":"out"})"},
        {"壁の点検口", 0, 0, -1, R"({"type":"hatch"})"},
    };
    auto* fittingKind = new QComboBox(bar);
    fittingKind->setObjectName(QStringLiteral("architectureOpeningFitting"));
    fittingKind->addItem(tr("建具を選ぶ…"));
    for (const Preset& p : presets) fittingKind->addItem(tr(p.label));
    fittingKind->setToolTip(tr("建具の形式と開口寸法を設定します。開口寸法が未登録の型は、今の開口寸法で使います。"
                               "壁をクリックして配置し、開き方のある扉はマウスを動かしてもう一度クリック"));
    fittingKind->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    openingOptions.push_back(fittingKind);
    // docs/lanes/sash.md: a catalog product for the openings to come, the usual ones first; a click on a wall then puts
    // the opening at the product's size with the product on it (one undo step).
    auto* sashButton = new QToolButton(bar);
    sashButton->setObjectName(QStringLiteral("architectureSash"));
    sashButton->setText(tr("サッシ製品"));
    sashButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    sashButton->setPopupMode(QToolButton::InstantPopup);
    sashButton->setToolTip(tr("サッシの製品を選んで置きます：よく使う製品から、またはカタログから。壁をクリックすると、"
                              "製品の大きさで開口をあけ、品番・U 値・η・換気・防火設備まで入ります"));
    auto* sashMenu = new QMenu(sashButton);
    sashMenu->setObjectName(QStringLiteral("architectureSashMenu"));
    sashButton->setMenu(sashMenu);
    connect(sashMenu, &QMenu::aboutToShow, this, [this, sashMenu] { fillSashMenu(sashMenu); });
    openingOptions.push_back(sashButton);
    auto applyType = [this](const std::string& name) {
      const auto registered = modeler_.fittingTypes();
      const auto type = registered.find(name);
      if (type == registered.end()) return;
      auto fitting = nlohmann::json::parse(type->second);
      fitting["type_name"] = name;
      OpeningTool::Settings s = openingTool_->settings();
      s.sash.clear();  // docs/lanes/sash.md: a type, not a product
      s.sashLabel.clear();
      s.fitting = fitting.dump();
      if (const auto size = modeler_.fittingOpeningSize(name)) {
        s.width = size->width;
        s.height = size->height;
        s.sill = size->sill;
      }
      openingTool_->setSettings(s);
      activateTool(ToolId::Opening);
      setStatus(tr("建具の型「%1」（%2）：壁をクリック")
                    .arg(QString::fromStdString(name), openingTool_->settingsText()));
    };
    const int standardCount = fittingKind->count();
    modeler_.document().addListener([this, picker = QPointer<QComboBox>(fittingKind), standardCount,
                                     names = QStringList()]() mutable {
      if (!picker) return;
      QStringList current;
      for (const auto& [name, fitting] : modeler_.fittingTypes())
        current.push_back(QString::fromStdString(name));
      if (names == current) return;
      names = current;
      const QString selectedType = picker->currentData().toString();
      const int selectedStandard = picker->currentIndex();
      const QSignalBlocker block(picker.data());
      while (picker->count() > standardCount) picker->removeItem(picker->count() - 1);
      if (!names.isEmpty()) {
        picker->insertSeparator(standardCount);
        for (const QString& name : names) picker->addItem(tr("登録型：%1").arg(name), name);
      }
      picker->setCurrentIndex(selectedType.isEmpty() ? selectedStandard : std::max(0, picker->findData(selectedType)));
    });
    // docs/lanes/uiwin1.md: a window, a door at one press (「開口」 alone makes a bare hole): the usual ones of the list.
    const struct { const char* name; CursorKind icon; QString word, tip; int index; } usual[] = {
        {"architectureWindow", CursorKind::Window, tr("窓"), tr("引違い窓 1690×1170・腰 900 を置きます：平面の壁をクリック。ほかの窓は、押すと帯の右の端に出る一覧から"), 7},
        {"architectureDoor", CursorKind::Door, tr("戸"), tr("片開きドア 800×2000 を置きます：平面の壁をクリックし、開く側へマウスを動かしてもう一度クリック。ほかの戸は、押すと帯の右の端に出る一覧から"), 1}};
    for (const auto& one : usual) {
      auto* button = new QToolButton(bar);
      button->setObjectName(QLatin1String(one.name));
      button->setText(one.word);
      button->setIcon(toolIcon(one.icon));
      button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
      button->setToolTip(one.tip);
      bar->addWidget(button);
      connect(button, &QToolButton::clicked, this, [fittingKind, index = one.index] {
        fittingKind->setCurrentIndex(index);
        emit fittingKind->activated(index);
      });
    }
    connect(fittingKind, &QComboBox::activated, this, [this, fittingKind, applyType, standardCount](int index) {
      if (index >= standardCount) {
        const QString name = fittingKind->itemData(index).toString();
        if (!name.isEmpty()) applyType(name.toStdString());
        return;
      }
      if (index < 1 || index > static_cast<int>(std::size(presets))) return;
      const Preset& p = presets[index - 1];
      OpeningTool::Settings s = openingTool_->settings();
      s.sash.clear();  // docs/lanes/sash.md: a kind and size, not a product
      s.sashLabel.clear();
      if (p.width > 0) s.width = p.width, s.height = p.height;
      if (p.sill >= 0) s.sill = p.sill;
      s.fitting = p.fitting;
      openingTool_->setSettings(s);
      activateTool(ToolId::Opening);
      setStatus(p.width > 0 ? tr("%1：平面の壁をクリック").arg(fittingKind->itemText(index))
                            : tr("%1（%2。大きさは「1600,2100」のように入力で変更）：平面の壁をクリック").arg(fittingKind->itemText(index), openingTool_->settingsText()));
    });
    // The fitting types registered in the model (docs/171), from the opening button's menu: the
    // kind and sizes, at the opening tool's size.
    if (auto* opening = findChild<QToolButton*>(QStringLiteral("architectureOpening")); opening && opening->menu()) {
      QMenu* products = opening->menu()->addMenu(tr("サッシ製品"));  // docs/lanes/sash.md
      products->setObjectName(QStringLiteral("architectureOpeningSash"));
      connect(products, &QMenu::aboutToShow, this, [this, products] { fillSashMenu(products); });
      QMenu* types = opening->menu()->addMenu(tr("登録した建具の型"));
      types->setObjectName(QStringLiteral("architectureOpeningTypes"));
      connect(types, &QMenu::aboutToShow, this, [this, types, applyType] {
        types->clear();
        const auto registered = modeler_.fittingTypes();
        if (registered.empty()) types->addAction(tr("（登録した型はありません：開口のプロパティの「型として登録」から）"))->setEnabled(false);
        for (const auto& entry : registered) {
          const auto& name = entry.first;
          types->addAction(QString::fromStdString(name), this, [applyType, name] { applyType(name); });
        }
      });
    }
  }
  {
    // docs/188: the way a door opens, chosen in plan by pointing beside it.
    auto* swing = new QAction(tr("開き勝手"), this);
    swing->setObjectName(QStringLiteral("architectureDoorSwingAction"));
    swing->setCheckable(true);
    swing->setToolTip(tr("開き勝手: 扉の横で、開く側・吊元にしたい半分にマウスを乗せると、その開き方を平面に描きます。クリックで決めます"));
    connect(swing, &QAction::triggered, this, [this] { activateTool(ToolId::DoorSwing); });
    toolGroup_->addAction(swing);
    toolActions_[static_cast<int>(ToolId::DoorSwing)] = swing;
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureDoorSwing"));
    button->setDefaultAction(swing);
    bar->addWidget(button);
  }
  {
    // Roof (docs/90 G-08): only here, not in the drawing palette.
    auto* roof = new QAction(toolIcon(CursorKind::Roof), tr("屋根"), this);
    roof->setObjectName(QStringLiteral("architectureRoofAction"));
    roof->setCheckable(true);
    connect(roof, &QAction::triggered, this, [this] { activateTool(ToolId::Roof); });
    toolGroup_->addAction(roof);
    toolActions_[static_cast<int>(ToolId::Roof)] = roof;
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureRoof"));
    roof->setToolTip(tr("屋根: 軒の高さの平面で、屋根が載る壁の外周を順にクリック。右の矢印から種類・勾配・軒の出を設定"));
    button->setDefaultAction(roof);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    button->setToolTip(tr("屋根: 軒の高さの平面で、屋根が載る壁の外周を順にクリック。右の矢印から種類・勾配・軒の出を設定"));
    auto* options = new QMenu(button);
    options->addAction(tr("種類・勾配・軒の出の設定..."), this, &MainWindow::showRoofSettingsDialog)
        ->setObjectName(QStringLiteral("roofSettingsAction"));
    options->addAction(tr("バルコニーを付ける（外壁をクリック）"), this, &MainWindow::wantBalcony)->setObjectName(QStringLiteral("balconyAction"));
    options->addAction(tr("床・屋根の種類（登録・層）..."), this, &MainWindow::showElementTypesDialog);
    button->setMenu(options);
    bar->addWidget(button);
  }
  {
    // Stair (docs/90 G-09): only here, not in the drawing palette.
    auto* stair = new QAction(toolIcon(CursorKind::Stair), tr("階段"), this);
    stair->setObjectName(QStringLiteral("architectureStairAction"));
    stair->setCheckable(true);
    connect(stair, &QAction::triggered, this, [this] { activateTool(ToolId::Stair); });
    toolGroup_->addAction(stair);
    toolActions_[static_cast<int>(ToolId::Stair)] = stair;
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureStair"));
    stair->setToolTip(tr("階段: 下の階の平面で、歩く線（幅の真ん中）を上がり始めから順にクリックして Enter。右の矢印から形と寸法"));
    button->setDefaultAction(stair);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    button->setToolTip(tr("階段: 下の階の平面で、歩く線（幅の真ん中）を上がり始めから順にクリックして Enter。"
                          "曲がり角は踊り場か回り段。右の矢印から幅・段数・回り方を設定"));
    auto* options = new QMenu(button);
    options->addAction(tr("幅・段数・回り方の設定..."), this, &MainWindow::showStairSettingsDialog)
        ->setObjectName(QStringLiteral("stairSettingsAction"));
    button->setMenu(options);
    bar->addWidget(button);
  }
  {
    // Room (docs/90 G-07): only here, not in the drawing palette.
    auto* room = new QAction(toolIcon(CursorKind::Room), tr("室"), this);
    room->setObjectName(QStringLiteral("architectureRoomAction"));
    room->setCheckable(true);
    connect(room, &QAction::triggered, this, [this] { activateTool(ToolId::Room); });
    toolGroup_->addAction(room);
    toolActions_[static_cast<int>(ToolId::Room)] = room;
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureRoom"));
    room->setToolTip(tr("室: 壁で囲まれた所をクリック。壁芯・内法の面積が出ます。右の矢印から、壁の無い所で室を分ける・室の一覧"));
    button->setDefaultAction(room);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    button->setToolTip(tr("室: 壁で囲まれた所をクリック。壁芯・内法の面積が出ます。右の矢印から、壁の無い所で室を分ける・室の一覧"));
    auto* options = new QMenu(button);
    // Lane refbuild2: two clicks from wall to wall; the name of the new room is typed right after.
    auto* divide = options->addAction(tr("壁の無い所で室を分ける（線を引く）"), this, [this] {
      roomTool_->divideNext();
      activateTool(ToolId::Room);
    });
    divide->setObjectName(QStringLiteral("roomDivideAction"));
    divide->setToolTip(tr("LD と K のように、間に壁の無い室を線で分けます。壁から壁へ 2 回クリックして、新しい室の名前を入れます"));
    // Lane refbuild3: the selected room's floor (or a room on the selected floor) let down.
    auto* lower = options->addAction(tr("床を下げる（室ごと）..."), this, [this] { showLowerFloorDialog(); });
    lower->setObjectName(QStringLiteral("lowerFloorAction"));
    lower->setToolTip(tr("室か床を選んでから押すと、その室の床を木の床のまま一段下げます（床組・基礎の立上り・上がり框も一緒に。2 階の室は下げ方を選びます）"));
    options->addSeparator();
    options->addAction(tr("室の一覧と面積..."), this, &MainWindow::showRoomsDialog)
        ->setObjectName(QStringLiteral("roomsListAction"));
    options->addAction(tr("表（建具表・室の表・面積の表）..."), this, &MainWindow::showSchedulesDialog)
        ->setObjectName(QStringLiteral("schedulesAction"));
    button->setMenu(options);
    bar->addWidget(button);
  }
  {
    // docs/367 (U1): the devices the plans show (給気口・換気扇・感知器…), chosen from the button's menu and put with a
    // click (or a drag the way the air goes). The button itself puts the last kind chosen.
    auto* device = new QAction(toolIcon(CursorKind::Device), tr("機器"), this);
    device->setObjectName(QStringLiteral("architectureDeviceAction"));
    device->setCheckable(true);
    connect(device, &QAction::triggered, this, [this] { activateTool(ToolId::Device); });
    toolGroup_->addAction(device);
    toolActions_[static_cast<int>(ToolId::Device)] = device;
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureDevice"));
    device->setToolTip(tr("機器: 給気口・換気扇・レンジフード・感知器・天井点検口・こんろなど（右の矢印で種類）。"
                          "クリックで置く。空気の向きがある物は、押して空気の向きへドラッグ"));
    button->setDefaultAction(device);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    button->setToolTip(tr("機器: 給気口・換気扇・レンジフード・感知器・天井点検口・こんろなど（右の矢印で種類）。"
                          "クリックで置く。空気の向きがある物は、押して空気の向きへドラッグ"));
    auto* kinds = new QMenu(button);
    for (const auto& [key, label] : doc::Modeler::deviceKinds()) {
      if (doc::isMepDeviceKind(key) || doc::isLightDeviceKind(key) || doc::isSiteDeviceKind(key)) continue;  // lane exterior3: 外構; lane mep1: under 設備; lane light1: 照明・電気
      const std::string kind = key;
      if (kind == doc::kCeilingHatchKind) {  // lane ceiling1: its size first (the drawing shows it at its size)
        auto* sizes = kinds->addMenu(QString::fromStdString(label));
        sizes->menuAction()->setObjectName(QStringLiteral("deviceKind_ceiling_hatch"));
        for (const char* size : {"450×450", "600×600"}) {
          const std::string given = size;
          sizes->addAction(QString::fromUtf8(size), this, [this, kind, given] { chooseDevice(kind, given); })
              ->setObjectName(QStringLiteral("deviceKind_ceiling_hatch_%1").arg(QString::fromUtf8(size).left(3)));
        }
        sizes->addAction(tr("ほかの寸法..."), this, [this, kind] {
               bool ok = false;
               const QString text = QInputDialog::getText(this, tr("天井点検口"), tr("寸法（幅×奥行き、mm）"), QLineEdit::Normal, tr("450×600"), &ok);
               if (!ok) return;
               if (!doc::sizeInNote(text.toStdString())) {
                 statusBar()->showMessage(tr("寸法は「450×600」のように入れます"));
                 return;
               }
               chooseDevice(kind, text.trimmed().toStdString());
             })->setObjectName(QStringLiteral("deviceKind_ceiling_hatch_other"));
        sizes->addAction(tr("寸法は後で決める（図面は「未入力」）"), this, [this, kind] { chooseDevice(kind); })
            ->setObjectName(QStringLiteral("deviceKind_ceiling_hatch_later"));
        continue;
      }
      kinds->addAction(QString::fromStdString(label), this, [this, kind] { chooseDevice(kind); })
          ->setObjectName(QStringLiteral("deviceKind_") + QString::fromStdString(kind));
    }
    button->setMenu(kinds);
    bar->addWidget(button);
  }
  {
    auto* line = bar->addSeparator();
    for (auto* w : wallOptions) wallBarOptions_.push_back(bar->addWidget(w));
    for (auto* w : openingOptions) openingBarOptions_.push_back(bar->addWidget(w));
    wallBarOptions_.push_back(line);
    openingBarOptions_.push_back(line);
    // Lane blankwalk5: the kind of roof by its picture, while the roof tool is on: a lean-to was two presses down the button's ▼, and
    // was drawn as a gable.
    roofBarOptions_.push_back(bar->addSeparator());
    for (const char* kind : {"gable", "hip", "shed"}) {
      auto* one = new QToolButton(bar);
      one->setObjectName(QStringLiteral("architectureRoofKind_") + QLatin1String(kind));
      one->setText(RoofTool::kindText(kind));
      one->setIcon(roofKindIcon(QLatin1String(kind)));
      one->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
      one->setCheckable(true);
      one->setToolTip(QLatin1String(kind) == QLatin1String("shed") ? tr("片流れ（下屋など）：最初に描いた辺の側へ下ります")
                      : QLatin1String(kind) == QLatin1String("hip") ? tr("寄棟：四方へ下ります")
                                                                   : tr("切妻：長い方の辺の両側へ下り、残りの 2 辺が妻（三角の壁）になります"));
      connect(one, &QToolButton::clicked, this, [this, k = std::string(kind)] {
        RoofTool::Settings s = roofTool_->settings();
        s.kind = k;
        roofTool_->setSettings(s);
        showRoofKind();
        setStatus(tr("%1で描きます。").arg(RoofTool::kindText(k)) + roofTool_->settingsText());
      });
      roofBarOptions_.push_back(bar->addWidget(one));
    }
    makeSizeBar(bar);
    showBarOptions();
  }
  // Lane handfix (handson-pre §3 の 3): the rest on a second row. On one row, a plan's level and cut buttons pushed
  // 水回り・塀・杭・土台・柱・梁 into the toolbar's overflow (…), where the status bar's "▼" could not be seen.
  bar = new QToolBar(tr("建築（水回り・敷地・部材）"), this);
  bar->setObjectName(QStringLiteral("architectureToolbar2"));
  bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  addToolBarBreak(Qt::TopToolBarArea);
  addToolBar(Qt::TopToolBarArea, bar);
  viewMenu->addAction(bar->toggleViewAction());
  // Lane uilayout1 (案 7): in four groups with their words (設備 / 造作・外 / 構造 / 確かめる); only 造作 changed its place.
  const auto group = [bar](const char* key, const QString& word) {
    if (!bar->actions().isEmpty()) bar->addSeparator();
    auto* label = new QLabel(word, bar);
    label->setObjectName(QStringLiteral("architectureGroup_") + QLatin1String(key));
    label->setForegroundRole(QPalette::PlaceholderText);  // a heading, not a button
    label->setContentsMargins(5, 0, 3, 0);
    bar->addWidget(label);
  };
  group("services", tr("設備"));
  {
    // docs/lanes/fixtures.md: the sanitary fixtures (LIXIL, sizes only): the kind and its size from the button's menu,
    // then a click in the room. The button itself puts the last size chosen.
    auto* fixture = new QAction(tr("水回り"), this);
    fixture->setObjectName(QStringLiteral("architectureFixtureAction"));
    fixture->setCheckable(true);
    connect(fixture, &QAction::triggered, this, [this] { activateTool(ToolId::Fixture); });
    toolGroup_->addAction(fixture);
    toolActions_[static_cast<int>(ToolId::Fixture)] = fixture;
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureFixture"));
    fixture->setToolTip(tr("水回り: ユニットバス・便器・洗面化粧台・キッチン・洗濯機パン（LIXIL）。右の矢印（▼）で器具とサイズを選び、"
                           "室の中をクリック。ユニットバスは室いっぱいに、ほかは近くの壁に付けて置きます"));
    button->setDefaultAction(fixture);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    button->setToolTip(tr("水回り: ユニットバス・便器・洗面化粧台・キッチン・洗濯機パン（LIXIL）。右の矢印で器具とサイズを選び、"
                          "室の中をクリック。ユニットバスは室いっぱいに、ほかは近くの壁に付けて置きます"));
    auto* kinds = new QMenu(button);
    kinds->setObjectName(QStringLiteral("fixtureMenu"));
    if (doc::fixtureCatalog().empty()) {
      kinds->addAction(tr("衛生器具のカタログがありません：SketchBRep.exe と同じフォルダの fixtures フォルダに置きます"))->setEnabled(false);
    }
    for (const auto& [key, label] : doc::fixtureKinds()) {
      const auto products = doc::fixtureProductsOf(key);
      if (products.empty()) continue;
      QMenu* sizes = kinds->addMenu(QString::fromStdString(label));
      sizes->setObjectName(QStringLiteral("fixtureKind_") + QString::fromStdString(key));
      for (const doc::FixtureProduct* p : products) {
        const std::string productId = p->id;
        QString text = tr("%1　%2×%3").arg(QString::fromStdString(p->label)).arg(p->width).arg(p->depth);
        if (key == "unit_bath") text += tr("（据付 %1×%2%3）").arg(p->installW).arg(p->installD).arg(p->onGrid ? QString() : tr("・910 に乗らない"));
        sizes->addAction(text, this, [this, productId] {
          fixtureTool_->setProduct(productId);
          activateTool(ToolId::Fixture);
        })->setObjectName(QStringLiteral("fixtureProduct_") + QString::fromStdString(productId));
      }
    }
    button->setMenu(kinds);
    bar->addWidget(button);
  }
  {
    // Lane mep1 (docs/lanes/mep1.md): the building services' points (電気・給排水・ガス), put with a click like the devices
    // (the 機器 tool), and the 配管設備's tables. The fixtures drain to the nearest basin by themselves.
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureServices"));
    button->setText(tr("設備"));
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setPopupMode(QToolButton::InstantPopup);
    button->setToolTip(tr("設備：分電盤・受電点・水道メーター・止水弁・通気管・ガス栓など（給排水衛生・電気設備図に出ます）。"
                          "種類を選んでクリックで置きます。器具の排水は最寄りの汚水ますへ自動でつながります"));
    auto* menu = new QMenu(button);
    menu->setObjectName(QStringLiteral("servicesMenu"));
    for (const char* system : {"electrical", "plumbing", "gas"}) {
      menu->addSection(QString::fromStdString(doc::mepSystemLabel(system)));
      for (const doc::MepDeviceKind& k : doc::mepDeviceKinds()) {
        if (k.system != system) continue;
        const std::string kind = k.key;
        menu->addAction(QString::fromStdString(k.label), this, [this, kind] { chooseDevice(kind); })
            ->setObjectName(QStringLiteral("serviceKind_") + QString::fromStdString(kind));
      }
    }
    // Lane mep1 段 2: the runs: drawn by hand (the system chosen), or proposed from the connections.
    menu->addSection(tr("配管・配線の経路"));
    auto* draw = menu->addMenu(tr("配管を引く"));
    draw->setObjectName(QStringLiteral("pipeRunMenu"));
    for (const auto& [key, label] : doc::runSystems()) {
      const std::string system = key;
      draw->addAction(QString::fromStdString(label), this, [this, system] {
        pipeRunTool_->setSystem(system);
        activateTool(ToolId::PipeRun);
      })->setObjectName(QStringLiteral("pipeRun_") + QString::fromStdString(system));
    }
    menu->addAction(tr("経路の案を出す（器具・メーター・ますのつながりから）"), this, [this] { proposePipeRoutes(); })
        ->setObjectName(QStringLiteral("proposePipeRoutesAction"));
    menu->addSeparator();
    menu->addAction(tr("配管設備の使用材料表・仕様書・電源の種類..."), this, [this] { showPlumbingDialog(); })
        ->setObjectName(QStringLiteral("plumbingDialogAction"));
    menu->addAction(tr("排水管の太さと勾配の基準..."), this, [this] {  // lane mcpaudit2 (set_drain_basis)
      if (editDrainBasis(modeler_, this)) setStatus(tr("排水の計算書が比べる基準を決めました（Ctrl+Z で戻せます）"));
    })->setObjectName(QStringLiteral("drainBasisAction"));
    button->setMenu(menu);
    bar->addWidget(button);
  }
  addLightToolbarButton(bar);  // lane light1
  group("outfit", tr("造作・外"));
  {
    // Lane furniture1: the 造作: the kind from the button's menu, then a click by a wall of a room.
    auto* furnishing = new QAction(tr("造作"), this);
    furnishing->setObjectName(QStringLiteral("architectureFurnishingAction"));
    furnishing->setCheckable(true);
    connect(furnishing, &QAction::triggered, this, [this] { activateTool(ToolId::Furnishing); });
    toolGroup_->addAction(furnishing);
    toolActions_[static_cast<int>(ToolId::Furnishing)] = furnishing;
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureFurnishing"));
    const QString hint = tr("造作: 玄関収納・カウンター・棚・押入の中段・ハンガーパイプ・洗面台・キッチン・手すり・紙巻器・タオル掛け・鏡・物干し金物・カーテンレール・ニッチ・"
                            "吹抜けと階段の柵。右の矢印（▼）で種類を選び、付けたい壁（柵は床の開口の縁）の近くをクリック。既定の大きさで置き、選択ツールでつかんで直せます。実施図の平面詳細図・展開図・造作の図に出ます");
    furnishing->setToolTip(hint);
    button->setDefaultAction(furnishing);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    button->setToolTip(hint);
    auto* kinds = new QMenu(button);
    kinds->setObjectName(QStringLiteral("furnishingMenu"));
    for (const doc::FurnishingKind& k : doc::furnishingKinds()) {
      const std::string key = k.key;
      kinds->addAction(QString::fromStdString(k.label), this, [this, key] {
        furnishingTool_->setKind(key);
        activateTool(ToolId::Furnishing);
      })->setObjectName(QStringLiteral("furnishingKind_") + QString::fromStdString(key));
    }
    button->setMenu(kinds);
    bar->addWidget(button);
  }
  {
    // Lane smallfix6 (docs/lanes/fence.md §7 の 1): the 塀 tool - a site's fence clicked on the site; its window opens
    // when done.
    auto* fence = new QAction(tr("塀"), this);
    fence->setObjectName(QStringLiteral("architectureFenceAction"));
    fence->setCheckable(true);
    fence->setToolTip(tr("塀: 敷地で塀の点をクリックし、Enter かダブルクリックで終わり。塀の画面で構造・高さを選びます"));
    connect(fence, &QAction::triggered, this, [this] { activateTool(ToolId::Fence); });
    toolGroup_->addAction(fence);
    toolActions_[static_cast<int>(ToolId::Fence)] = fence;
    bar->addAction(fence);
  }
  addExteriorToolbarButton(bar);  // lane exterior3
  group("structure", tr("構造"));
  addPileToolbarButton(bar);  // lane ifix (pile3 の聞く事 5)
  for (const char* entry : {"sill", "column", "beam"}) {
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureMember_") + QLatin1String(entry));
    const QString key = QLatin1String(entry);
    // Its own action (lane handfix): text and tooltip set on a button are overwritten from the menu's action.
    auto* act = new QAction(key == QStringLiteral("sill") ? tr("土台") : key == QStringLiteral("column") ? tr("柱") : tr("梁"), button);
    act->setToolTip(key == QStringLiteral("sill")     ? tr("土台: 土台天端のレベルの平面に切り替えて、通り芯の交点を2点クリック。布基礎・べた基礎の対象になります")
                    : key == QStringLiteral("column") ? tr("柱: 柱の脚の点をクリック（高さは部材の設定）。通り芯の交点に吸い付きます")
                                                      : tr("梁: 上端の高さの平面で、両端の 2 点をクリック（断面は部材の設定）"));
    connect(act, &QAction::triggered, this, [this, e = std::string(entry)] { startMember(e); });
    button->setDefaultAction(act);
    bar->addWidget(button);
  }
  auto* timber = new QToolButton(bar);
  timber->setText(tr("木造"));
  timber->setPopupMode(QToolButton::InstantPopup);
  auto* timberMenu = new QMenu(timber);
  timberMenu->setObjectName(QStringLiteral("architectureTimberMenu"));
  // Lane wording2 (U-09): in groups, as the menu 木造・基礎 are (架構 / 基礎 / 確かめ / 壁量・耐力壁 / 拾い出し).
  for (const char* name : {"timberFrameAction", "", "foundationAction", "foundationMatAction", "foundationPadsAction", "foundationPilesAction", "foundationSupportsAction", "wallsToSillAction", "", "frameCheckAction", "structureDiagnosticsAction", "memberResultsAction", "", "wallBaysAction", "wallFrameAction", "bearingWallAction", "fitBearingWallsAction", "wallQuantityAction", "wallLineAction", "windLoadAction", "jointCheckAction", "floorDiaphragmAction", "postCheckAction", "eaveCheckAction", "", "takeOffAction"})
    if (*name) timberMenu->addAction(findChild<QAction*>(QLatin1String(name)));
    else timberMenu->addSeparator();
  timber->setMenu(timberMenu);
  bar->addWidget(timber);
  if (auto* overlay = findChild<QAction*>(QStringLiteral("overlayAction"))) {  // lane visual1
    group("check", tr("確かめる"));
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureOverlay"));
    button->setDefaultAction(overlay);
    button->setText(tr("重ねて見せる"));
    bar->addWidget(button);
  }
  if (auto* sheets = findChild<QAction*>(QStringLiteral("sheetLayoutAction"))) {  // base511: only in the ファイル menu before
    group("sheets", tr("図面"));
    auto* button = new QToolButton(bar);
    button->setObjectName(QStringLiteral("architectureSheets"));
    button->setDefaultAction(sheets);
    button->setText(tr("図面一式"));
    button->setToolTip(tr("図面一式（%1）: 全部の紙を見て確かめ、PDF・DXF・JWW・画像で書き出します").arg(sheets->shortcut().toString(QKeySequence::NativeText)));
    bar->addWidget(button);
  }
}

void MainWindow::showHelp(const QString& topic) {
  if (!help_) {
    help_ = new HelpWindow(this);
    help_->setAttribute(Qt::WA_DeleteOnClose, false);
  }
  const auto& patches = modeler_.document().settings().constructionOverrides;
  const auto it = patches.find("timber");
  help_->setConstructionOverrides(it == patches.end() ? "{}" : it->second);
  if (!topic.isEmpty()) help_->showTopic(topic);
  help_->show();
  help_->raise();
  help_->activateWindow();
}

void MainWindow::showBugReport() {
  BugReportDialog dialog(this);
  dialog.exec();
}

void MainWindow::reportPreviousCrash(const QStringList& reports) {
  if (reports.isEmpty()) return;
  QMessageBox box(this);
  box.setObjectName(QStringLiteral("previousCrashBox"));
  box.setIcon(QMessageBox::Information);
  box.setWindowTitle(tr("前回の終了について"));
  box.setText(tr("前回、SketchBRep が途中で終了しました。ご迷惑をおかけしました。"));
  box.setInformativeText(
      tr("直前の操作の記録を残しました。不具合の報告に添えていただけると、直す手がかりになります"
         "（自動ではどこにも送りません）。\n\n%1").arg(QDir::toNativeSeparators(reports.front())));
  QPushButton* open = box.addButton(tr("記録のフォルダを開く"), QMessageBox::ActionRole);
  QPushButton* report = box.addButton(tr("報告のしかた..."), QMessageBox::ActionRole);
  box.addButton(QMessageBox::Close);
  box.exec();
  if (box.clickedButton() == open) {
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(reports.front()).absolutePath()));
  } else if (box.clickedButton() == report) {
    showBugReport();
  }
}

void MainWindow::showAbout() {
  // A regular dialog avoids QMessageBox's platform-specific icon/footer
  // layout. Text stays native and crisp at every DPI and on either theme.
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("aboutDialog"));
  dialog.setWindowTitle(tr("SketchBRep について"));
  dialog.setWindowIcon(applicationIcon());
  dialog.setAutoFillBackground(true);
  auto* layout = new QVBoxLayout(&dialog);
  layout->setContentsMargins(24, 24, 24, 20);
  layout->setSpacing(18);
  auto* brand = new QHBoxLayout;
  brand->setSpacing(16);
  auto* symbol = new QLabel(&dialog);
  symbol->setObjectName(QStringLiteral("aboutSymbol"));
  symbol->setFixedSize(80, 80);
  symbol->setPixmap(applicationIcon().pixmap(QSize(80, 80), dialog.devicePixelRatioF()));
  brand->addWidget(symbol);
  auto* identity = new QVBoxLayout;
  identity->setSpacing(3);
  const QColor ink = dialog.palette().color(QPalette::WindowText);
  const QColor accent(dialog.palette().color(QPalette::Window).lightness() < 128 ? "#65add3" : "#28718e");
  auto* wordmark = new QLabel(QStringLiteral("<span style='color:%1'>Sketch</span><span style='color:%2'>BRep</span>")
                                .arg(ink.name(), accent.name()), &dialog);
  wordmark->setObjectName(QStringLiteral("aboutWordmark"));
  QFont font = wordmark->font(); font.setPointSizeF(26); font.setWeight(QFont::DemiBold);
  wordmark->setFont(font);
  identity->addWidget(wordmark);
  auto* version = new QLabel(tr("バージョン %1").arg(QApplication::applicationVersion()), &dialog);
  version->setTextInteractionFlags(Qt::TextSelectableByMouse);
  identity->addWidget(version);
  brand->addLayout(identity);
  brand->addStretch();
  layout->addLayout(brand);
  auto* description = new QLabel(tr("建築設計向けハイブリッド 3D モデラー。\n"
                                    "SketchUpのように気軽に操作し、B-repで正確な形状を扱います。"), &dialog);
  description->setWordWrap(true);
  layout->addWidget(description);
  auto* libraries = new QLabel(tr("Open CASCADE %1  /  Qt %2")
                                  .arg(QStringLiteral(OCC_VERSION_COMPLETE), QString::fromLatin1(qVersion())), &dialog);
  libraries->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(libraries);
  // docs/lanes/smallfix4.md: the GPU the 3D view is drawn on (two-GPU laptops: the high-performance one is asked for).
  auto* gpu = new QLabel(tr("3D の描画：%1").arg(viewport_ && !viewport_->graphicsDevice().isEmpty() ? viewport_->graphicsDevice()
                                                                                                   : tr("（3D ビューがまだ有りません）")),
                         &dialog);
  gpu->setObjectName(QStringLiteral("aboutGraphicsDevice"));
  gpu->setWordWrap(true);
  gpu->setTextInteractionFlags(Qt::TextSelectableByMouse);
  layout->addWidget(gpu);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("閉じる"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  layout->addWidget(buttons);
  dialog.setMinimumWidth(480);
  dialog.exec();
}

void MainWindow::showChatGptConnection() {
  QDialog dialog(this);dialog.setWindowTitle(tr("リモートMCP接続"));dialog.resize(760,680);
  auto* layout=new QVBoxLayout(&dialog);
  auto* intro=new QLabel(tr("MCP対応クライアントから、HTTPで起動中のこのモデルへ接続するための設定です。<br>"
      "1. 接続を開始<br>2. 必要に応じ、認証・アクセス制御を確認したHTTPS到達経路を用意<br>"
      "3. 公開HTTPS URLを入力し、生成した接続URLをMCPクライアントに設定"),&dialog);
  intro->setWordWrap(true);layout->addWidget(intro);
  auto* state=new QLabel(&dialog);layout->addWidget(state);
  auto* buttons=new QHBoxLayout;auto* start=new QPushButton(tr("接続を開始"),&dialog);start->setObjectName("chatGptStart");
  auto* stop=new QPushButton(tr("接続を停止"),&dialog);stop->setObjectName("chatGptStop");
  buttons->addWidget(start);buttons->addWidget(stop);buttons->addStretch();layout->addLayout(buttons);
  auto* form=new QFormLayout;
  auto* tunnel=new QLineEdit(&dialog);tunnel->setObjectName("chatGptTunnelCommand");tunnel->setReadOnly(true);
  auto* copyTunnel=new QPushButton(tr("コマンドをコピー"),&dialog);auto* tunnelRow=new QHBoxLayout;
  tunnelRow->addWidget(tunnel);tunnelRow->addWidget(copyTunnel);form->addRow(tr("HTTPSトンネルの例（ngrok）"),tunnelRow);
  auto* base=new QLineEdit(&dialog);base->setObjectName("chatGptPublicBase");base->setPlaceholderText("https://example.ngrok-free.app");
  if(auto* server=aiBridge_->chatGptServer();server&&!server->publicUrl().isEmpty())base->setText(server->publicUrl().adjusted(QUrl::RemovePath).toString());
  form->addRow(tr("公開HTTPS URL"),base);
  auto* endpoint=new QLineEdit(&dialog);endpoint->setObjectName("chatGptEndpoint");endpoint->setReadOnly(true);
  auto* copyEndpoint=new QPushButton(tr("接続URLをコピー"),&dialog);copyEndpoint->setObjectName("chatGptCopyEndpoint");
  auto* endpointRow=new QHBoxLayout;endpointRow->addWidget(endpoint);endpointRow->addWidget(copyEndpoint);form->addRow(tr("MCPクライアント用接続URL"),endpointRow);
  layout->addLayout(form);
  auto* availability=new QLabel(tr("<b>AIサービスの対応状況について</b><br>"
      "SketchBRepは標準MCPによる外部AI接続に対応しています。"
      "ただし、利用可能な操作はAIサービス、契約プラン、クライアント環境によって異なります。"
      "一部のAIサービスでは、MCPサーバーを登録できても、通常チャットからのモデル作成・編集が利用できない場合があります。"
      "詳細は利用するAIサービスの公式ドキュメントで確かめます。"),&dialog);
  availability->setWordWrap(true);layout->addWidget(availability);
  auto* help=new QLabel(tr("HTTPSの暗号化とアクセス認証は別です。CAD編集命令を受け付けるため、認証なしのインターネット公開には危険があります。"
      "接続URLを秘密にするだけでは、十分なアクセス制御とは限りません。URLを共有せず、公開経路の認証・アクセス制御を確認します。<br><br>"
      "「接続を停止」または「外部 AI からの操作を許可」をOFFにすると切断します。再開後はURLを設定し直します。"
      "AIの操作はCtrl+Zで取り消せます。ファイル操作の制限は従来どおりです。"
      "トンネルの起動やクライアントの登録は、この画面では自動実行しません。"),&dialog);
  help->setWordWrap(true);layout->addWidget(help);
  auto update=[&]{
    auto* server=aiBridge_->chatGptServer();const bool running=server&&server->isListening();
    start->setEnabled(!running);stop->setEnabled(running);copyTunnel->setEnabled(running);base->setEnabled(running);
    tunnel->setText(running?QString("ngrok http http://127.0.0.1:%1").arg(server->port()):QString());
    QString connectionUrl;
    if(!running)state->setText(tr("停止中。開始するとAI連携もONになります。"));
    else if(base->text().trimmed().isEmpty())state->setText(tr("接続口を開始しました。必要なHTTPS到達経路を確認し、公開HTTPS URLを入力します。"));
    else if(!server->setPublicBase(QUrl(base->text().trimmed())))state->setText(tr("公開URLは https://ホスト名 の形で入力します（パス・クエリなし）。"));
    else{connectionUrl=server->publicUrl().toString();state->setText(tr("MCPクライアント用接続URLを生成しました（受信リクエスト %1 件）。画面を閉じても接続口は動作します。").arg(server->requestsHandled()));}
    if(endpoint->text()!=connectionUrl)endpoint->setText(connectionUrl);
    copyEndpoint->setEnabled(!connectionUrl.isEmpty());
  };
  connect(start,&QPushButton::clicked,&dialog,[&]{setAiAccess(true);if(!aiBridge_->isEnabled()){state->setText(tr("AI連携を開始できませんでした：%1").arg(aiBridge_->lastError()));return;}
    if(!aiBridge_->startChatGpt())state->setText(tr("接続を開始できませんでした：%1").arg(aiBridge_->lastError()));else update();});
  connect(stop,&QPushButton::clicked,&dialog,[&]{aiBridge_->stopChatGpt();update();});
  connect(base,&QLineEdit::textChanged,&dialog,[&]{update();});
  connect(copyTunnel,&QPushButton::clicked,&dialog,[&]{QApplication::clipboard()->setText(tunnel->text());});
  connect(copyEndpoint,&QPushButton::clicked,&dialog,[&]{QApplication::clipboard()->setText(endpoint->text());});
  auto* close=new QDialogButtonBox(QDialogButtonBox::Close,&dialog);connect(close,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);layout->addWidget(close);
  QTimer refresh;connect(&refresh,&QTimer::timeout,&dialog,[&]{update();});refresh.start(500);update();dialog.exec();
}

void MainWindow::setAiAccess(bool enabled) {
  if (aiAction_->isChecked() != enabled) {
    aiAction_->setChecked(enabled);  // re-enters through toggled
    return;
  }
  if (!aiBridge_->setEnabled(enabled)) {
    reportError(tr("AI 連携を開始できませんでした: %1").arg(aiBridge_->lastError()));
    const QSignalBlocker block(aiAction_);
    aiAction_->setChecked(false);
    enabled = false;
  }
  QSettings().setValue(QStringLiteral("ai/bridgeEnabled"), enabled);
  aiLabel_->setText(tr("AI 連携 ON"));
  aiLabel_->setVisible(enabled);
  setStatus(enabled ? tr("外部 AI からの操作を受け付けています（Ctrl+Z で AI の操作も元に戻せます）")
                    : tr("AI 連携を停止しました"));
}

namespace {
doc::DrawingSetSpec drawingSetSpecFor(const doc::Document& document, bool tablesWithPlan, QString* tilesMessage, bool mayFetch, const std::string& purpose = {});

// docs/252: a window's picture with the 3D view in it (the view is drawn by OpenGL, which a widget's
// grab leaves black): the view's own picture laid over its place.
QPixmap grabWithView(QWidget* window, Viewport* view) {
  QPixmap picture = window->grab();
  if (!view || !view->isVisible() || view->window() != window) return picture;
  view->syncNow();
  const QString file = answerFile(QStringLiteral("view-for-window.png"));
  if (!view->dumpImage(file)) return picture;
  const QImage shown(file);
  QFile::remove(file);
  if (shown.isNull()) return picture;
  QPainter painter(&picture);
  painter.drawImage(QRect(view->mapTo(window, QPoint(0, 0)), view->size()), shown);
  return picture;
}
}  // namespace

// Lane mcpgap1: go_to_scene / change_scene of a scene that is not there.
static std::string sceneNotFound(const std::vector<doc::Scene>& scenes) {
  if (scenes.empty()) return "シーンがまだありません（go_to_scene に 'save': true と 'name' を渡すと、今のカメラを残します）";
  std::string names;
  for (std::size_t i = 0; i < scenes.size(); ++i) names += (i ? "・" : "") + std::to_string(i) + " " + scenes[i].name;
  return "そのシーンはありません。あるシーン（'index' と 'name'）：" + names;
}

// 平面で、下の階を隠す (lane mcpgap1: the menu's and set_display's).
void MainWindow::setHideBelowPlan(bool on) {
  hideBelowPlan_ = on;
  if (QAction* item = findChild<QAction*>(QStringLiteral("architectureHideBelow"))) item->setChecked(on);
  // In a plan now: applies at once, at the floor being drawn on.
  if (viewport_->planCut())
    viewport_->setPlanFloor(on ? std::optional<double>(planFloorOf(modeler_.document(), viewport_->workOffset(), viewport_->workOffsetName())) : std::nullopt);
  setStatus(on ? tr("平面では下の階を隠します") : tr("平面でも下の階を表示します"));
}

// The plan of one level (the toolbar menu 平面で描く, docs/262 ui_plan): the view locked from above,
// cut 1100 above the floor, the storeys below left out unless switched off.
void MainWindow::showPlanAt(double elevation, const QString& name) {
  viewport_->lockView(Viewport::StandardView::Top);
  viewport_->setProjectSnaps(true);
  // Show this level as a floor plan: cut 1100 mm above the floor (a drawing convention),
  // set before the work plane so the toolbar label already names the cut.
  // The storeys below are left out too (docs/90 G-03), unless switched off in this menu.
  viewport_->setPlan(elevation + 1100, hideBelowPlan_ ? std::optional<double>(planFloorOf(modeler_.document(), elevation, name)) : std::nullopt);
  viewport_->setWorkOffset(elevation, name);
  // Lane trialwalk2: what this plan does not show does not stay chosen (a wall of 2FL in the plan of 1FL: the panel spoke of,
  // and Delete took away, a thing out of sight).
  std::vector<doc::ObjectId> seen;
  for (const doc::ObjectId& id : selection_)
    if (const doc::Object* o = modeler_.document().find(id); o && !viewport_->outOfPlan(*o)) seen.push_back(id);
  if (seen.size() != selection_.size()) setSelection(seen);
  viewport_->setFocus();
  setStatus((hideBelowPlan_
                 ? tr("%1 の高さ %2 で描きます　「3D」：戻る\nFL+1100 より上と、下の階は隠しています。壁・床・柱・土台を選んで配置できます")
                 : tr("%1 の高さ %2 で描きます　「3D」：戻る\nFL+1100 より上は隠しています。壁・床・柱・土台を選んで配置できます"))
                  .arg(name, QString::fromStdString(units::formatLength(elevation, 0))));
}

void MainWindow::buildAiBridge() {
  using nlohmann::json;
  using Extension = api::CommandApi::Extension;
  std::map<std::string, std::function<std::string(const std::string&)>> handlers;
  // Lane snaps (docs/lanes/snaps.md): the status bar's スナップ switches.
  handlers["snap_settings"] = [this](const std::string&) { return snapSettingsJson(snaps_->filter()).dump(); };
  handlers["set_snap_settings"] = [this](const std::string& args) {
    snaps_->setFilter(snapSettingsApplied(snaps_->filter(), args.empty() ? json::object() : json::parse(args)));
    return snapSettingsJson(snaps_->filter()).dump();
  };
  handlers["get_selection"] = [this](const std::string&) {
    json elements = json::array();
    for (const ElementRef& e : elements_) {
      elements.push_back({{"id", e.objectId},
                          {"type", e.type == TopAbs_FACE ? "face" : "edge"},
                          {"index", e.index}});
    }
    return json{{"ids", selection_}, {"elements", elements}, {"editing_group", modeler_.activeGroup()}}
        .dump();
  };
  handlers["select"] = [this](const std::string& args) {
    const json a = json::parse(args);
    std::vector<doc::ObjectId> ids;
    for (const json& id : a.at("ids")) {
      if (!modeler_.document().find(id.get<std::string>())) {
        throw std::runtime_error("no object with id '" + id.get<std::string>() + "'");
      }
      ids.push_back(id.get<std::string>());
    }
    setSelection(ids);
    return json{{"ids", ids}}.dump();
  };
  addSelectionCommands(this, handlers);  // lane smalltools: select_similar, invert_selection, select_saved
  handlers["set_view"] = [this](const std::string& args) {
    const json a = json::parse(args);
    if (a.contains("eye") || a.contains("target")) return setCameraView(*viewport_, a).dump();  // lane mcpaudit2
    if (!a.contains("view")) throw std::runtime_error("'view'（iso・top・front・right・back・left・fit）か、'eye' と 'target'（mm）を渡します");
    const std::string v = a.at("view");
    using SV = Viewport::StandardView;
    if (v == "fit") {
      if (a.contains("ids")) {
        viewport_->fitObjects(a["ids"].get<std::vector<doc::ObjectId>>());
      } else {
        viewport_->fitAll();
      }
    } else {
      static const std::map<std::string, SV> views = {{"iso", SV::Iso},     {"top", SV::Top},
                                                      {"front", SV::Front}, {"right", SV::Right},
                                                      {"back", SV::Back},   {"left", SV::Left}};
      const auto it = views.find(v);
      if (it == views.end()) throw std::runtime_error("unknown view '" + v + "'（iso・top・front・right・back・left・fit のどれか）");
      viewport_->setStandardView(it->second);
    }
    return json{{"view", v}}.dump();
  };
  handlers["set_display"] = [this](const std::string& args) { return setDisplay(args); };  // lane mcpgap1 (DisplayCommand.cpp)
  handlers["capture_view"] = [this](const std::string&) {
    viewport_->syncNow();
    const QString path = answerFile(QStringLiteral("view.png"));
    if (!viewport_->dumpImage(path)) throw std::runtime_error("the view could not be captured");
    return json{{"image_path", QDir::toNativeSeparators(path).toStdString()}}.dump();
  };

  // docs/241: the drawing set as the File menu writes it (PDF), and each sheet as a PNG, into a
  // folder of the app's own under the temporary folder (no path from the AI); 'sheet' (number such
  // as "A-15", or 1-based index) also returns that sheet's picture.
  handlers["render_drawing_set"] = [this](const std::string& args) {
    const json a = args.empty() ? json::object() : json::parse(args);
    QString tilesMessage;
    doc::DrawingSetSpec spec = drawingSetSpecFor(modeler_.document(), a.value("tables_with_plan", false), &tilesMessage,
                                                 mapTilesAnswer().value_or(false), a.contains("purpose") && a.at("purpose").is_string() ? a.at("purpose").get<std::string>() : std::string());
    if (combinedHeightDraft_ && combinedHeightDraft_->sequence == modeler_.document().sequence() && combinedHeightDraft_->evidence)
      spec.heightEvidence = &*combinedHeightDraft_->evidence;
    if (combinedHeightDraft_ && combinedHeightDraft_->sequence == modeler_.document().sequence()) {
      spec.roadSlant = doc::roadSlantOf(combinedHeightDraft_->study);  // docs/317
      spec.heightStudy = combinedHeightDraft_->study;                  // docs/319
    }
    // Lane mcpgap1: 高さ制限の合成 › 図面一式に入れる, from the study kept with the model.
    std::optional<doc::HeightLimitEvidence> evidence;
    if (a.contains("height_evidence") && a["height_evidence"] != false && !a["height_evidence"].is_null()) {
      const json given = a["height_evidence"].is_object() ? a["height_evidence"] : json::object();
      auto made = doc::savedHeightEvidence(modeler_.document(), given.value("part", std::string()), given.value("section", false),
                                           given.contains("road_z") ? std::optional<double>(given["road_z"].get<double>()) : std::nullopt);
      if (!made) throw std::runtime_error(made.error());
      evidence = std::move(made.value());
      spec.heightEvidence = &*evidence;
    }
    // Lane mcpaudit2: the paper and the 工事名 were the person's settings on this computer, and nothing said which.
    if (a.contains("paper")) {
      spec.paper = a["paper"].get<std::string>();
      if (spec.paper != "A3" && spec.paper != "A2" && spec.paper != "auto") throw std::runtime_error("'paper': A3, A2 or auto");
    }
    if (a.contains("project")) spec.title.project = a["project"].get<std::string>();
    const json used = {{"paper", spec.paper}, {"project", spec.title.project}};
    if (a.contains("scale")) spec.scale = a["scale"].get<double>();  // docs/250: e.g. 20 to look at corners
    spec.combineViews = a.value("combine_views", false);  // docs/306
    spec.purpose = a.value("purpose", doc::drawingChoices(modeler_.document()).drawingSetPurpose);  // lane submitset (F-20)
    if (!doc::validDrawingSetPurpose(spec.purpose)) throw std::runtime_error("'purpose': all, submit, keep, construction, structure or structure_figures");
    // Lane perfdrawings2 (docs/lanes/perfdrawings2.md): one sheet asked for by its number or name (no PDF): that sheet
    // alone is made where its place in the set can be known without the rest (doc::drawingSetSheet: the drawings before
    // it are made once, the ones after it are not); 'sheets' then lists it alone and 'partial' is true. Otherwise the
    // whole set, as before (made or kept by then: nothing is made twice).
    if (a.contains("sheet") && a["sheet"].is_string() && !a.value("pdf", false)) {
      const auto one = doc::drawingSetSheet(modeler_.document(), spec, a["sheet"].get<std::string>());
      if (one && !one->whole) {
        QDir folder(answerFile(QStringLiteral("drawing-set")));
        if (folder.exists()) folder.removeRecursively();
        if (!QDir().mkpath(folder.path())) throw std::runtime_error("the folder for the drawings could not be made");
        const draw::Sheet& sheet = one->sheet;
        const double w = std::max(sheet.paperWidth, 1.0), h = std::max(sheet.paperHeight, 1.0);
        const int width = 2400, height = static_cast<int>(std::lround(width * h / w));
        QImage image(width, height, QImage::Format_RGB32);
        image.fill(Qt::white);
        {
          QPainter painter(&image);
          painter.setRenderHint(QPainter::Antialiasing);
          renderSheet(painter, sheet, QRectF(0, 0, width, height));
        }
        const QString png = folder.filePath(QStringLiteral("sheet.png"));
        if (!image.save(png)) throw std::runtime_error("a sheet's picture could not be written");
        const std::string native = QDir::toNativeSeparators(png).toStdString();
        json out = {{"sheets", json::array({json{{"number", one->number}, {"name", one->name}, {"paper", sheet.paper},
                                                 {"notes", sheet.notes}, {"png", native}}})},
                    {"notes", json::array()},
                    {"partial", true},
                    {"image_path", native}};
        out["used"] = used;
        if (!tilesMessage.isEmpty()) out["tiles"] = tilesMessage.toStdString();
        json picked = {{"number", one->number}, {"name", one->name}};
        if (a.value("texts", false)) {
          json texts = json::array();
          for (const auto& item : sheet.items)
            if (item.kind == draw::Item::Kind::Text && !item.text.empty()) texts.push_back(item.text);
          picked["texts"] = texts;
        }
        out["sheet"] = picked;
        return out.dump();
      }
    }
    const auto set = doc::drawingSet(modeler_.document(), spec);
    if (!set) throw std::runtime_error(set.error());
    QDir dir(answerFile(QStringLiteral("drawing-set")));
    if (dir.exists()) dir.removeRecursively();
    if (!QDir().mkpath(dir.path())) throw std::runtime_error("the folder for the drawings could not be made");
    std::string wanted;
    if (a.contains("sheet")) wanted = a["sheet"].is_number() ? std::to_string(a["sheet"].get<int>()) : a["sheet"].get<std::string>();
    const auto isWanted = [&](std::size_t i) {
      return wanted == set->numbers[i] || wanted == std::to_string(i + 1) || wanted == set->names[i];
    };
    // docs/250: with 'sheet', only that sheet is pictured (and no PDF unless 'pdf': true): a whole set
    // for every sheet looked at made the hands-on runs slow.
    const bool all = wanted.empty() || a.value("pdf", false);
    const QString pdf = dir.filePath(QStringLiteral("drawing-set.pdf"));
    if (all)
      if (const Status s = writePdfPages(set->sheets, pdf); !s) throw std::runtime_error(s.message());
    // Lane oneanswer1: what the app did not check, beside the application set (its own PDF and pictures).
    json controlSheet;
    if (all && spec.purpose == "submit") {
      const auto control = doc::submissionControl(modeler_.document(), *set, spec);
      if (!control) throw std::runtime_error(control.error());
      const QString file = dir.filePath(QStringLiteral("control-sheet.pdf"));
      if (const Status s = writePdfPages(control->sheets, file); !s) throw std::runtime_error(s.message());
      const std::string native = QDir::toNativeSeparators(file).toStdString();
      json rows = json::array();
      for (const auto& r : control->rows) rows.push_back({{"kind", r.kind}, {"what", r.what}, {"where", r.where}, {"found", r.found}});
      controlSheet = {{"files", json::array({native})}, {"rows", rows}, {"text", doc::submissionControlLine(*control, native)}};
    }
    json sheets = json::array();
    std::string picked;
    std::size_t pickedIndex = 0;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      const draw::Sheet& sheet = set->sheets[i];
      if (!wanted.empty() && !a.value("pdf", false) && !(picked.empty() && isWanted(i))) {
        sheets.push_back({{"index", i + 1}, {"number", set->numbers[i]}, {"name", set->names[i]}, {"paper", sheet.paper},
                          {"notes", sheet.notes}});
        continue;
      }
      const double w = std::max(sheet.paperWidth, 1.0), h = std::max(sheet.paperHeight, 1.0);
      const int width = 2400, height = static_cast<int>(std::lround(width * h / w));
      QImage image(width, height, QImage::Format_RGB32);
      image.fill(Qt::white);
      {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        renderSheet(painter, sheet, QRectF(0, 0, width, height));
      }
      const QString png = dir.filePath(QStringLiteral("%1.png").arg(i + 1, 2, 10, QChar('0')));
      if (!image.save(png)) throw std::runtime_error("a sheet's picture could not be written");
      const std::string native = QDir::toNativeSeparators(png).toStdString();
      sheets.push_back({{"index", i + 1}, {"number", set->numbers[i]}, {"name", set->names[i]}, {"paper", sheet.paper},
                        {"notes", sheet.notes}, {"png", native}});
      if (!wanted.empty() && picked.empty() && isWanted(i)) {
        picked = native;
        pickedIndex = i;
      }
    }
    if (!wanted.empty() && picked.empty()) throw std::runtime_error("no sheet '" + wanted + "' in the set" + doc::sheetsThereAre(*set));
    json out = {{"sheets", sheets}, {"notes", set->notes}, {"unfinished", set->unfinished}, {"unfinished_sheets", set->unfinishedSheets}};
    if (all) out["pdf"] = QDir::toNativeSeparators(pdf).toStdString();
    if (!controlSheet.is_null()) out["control_sheet"] = controlSheet;  // lane oneanswer1
    if (!tilesMessage.isEmpty()) out["tiles"] = tilesMessage.toStdString();
    if (!picked.empty()) {
      out["image_path"] = picked;
      // docs/246: 'texts': the words on that sheet, for the AI to check against what it expects.
      json sheet = {{"number", set->numbers[pickedIndex]}, {"name", set->names[pickedIndex]}};
      if (a.value("texts", false)) {
        json texts = json::array();
        for (const auto& item : set->sheets[pickedIndex].items)
          if (item.kind == draw::Item::Kind::Text && !item.text.empty()) texts.push_back(item.text);
        sheet["texts"] = texts;
      }
      out["sheet"] = sheet;
    }
    out["used"] = used;
    return out.dump();
  };
  // docs/241: a picture of the main window or of one of its windows as the user sees it (the
  // window opened, pictured and closed with Cancel: nothing changes).
  handlers["capture_window"] = [this](const std::string& args) {
    const json a = args.empty() ? json::object() : json::parse(args);
    const std::string target = a.value("window", std::string("main"));
    const QString path = answerFile(QStringLiteral("window.png"));
    QFile::remove(path);
    if (target == "main") {
      QApplication::processEvents();
      if (!grabWithView(this, viewport_).save(path)) throw std::runtime_error("the window could not be captured");
      return json{{"window", target}, {"title", windowTitle().toStdString()}, {"image_path", QDir::toNativeSeparators(path).toStdString()}}.dump();
    }
    const std::map<std::string, std::function<void()>> windows = {
        {"project_outline", [this] { showProjectOutlineDialog(); }},
        {"spec_inputs", [this] { showSpecInputsDialog(); }},  // docs/lanes/interior1.md
        {"finish_materials", [this] { showFinishMaterialsDialog(); }},  // docs/lanes/finishspec1.md
        {"wood_joint_places", [this] { showWoodJointPlacesDialog(); }},  // docs/lanes/jointsize1.md
        {"standard_specs", [this] { showStandardSpecsDialog(); }},  // docs/lanes/stdspec1.md
        {"energy_route", [this] { showEnergyRouteDialog(); }},
        {"vicinity_map", [this] { showVicinityMapDialog(); }},
        {"equipment", [this] { showEquipmentDialog(); }},
        {"energy_documents", [this] { showEnergyDocumentReview(); }},  // docs/lanes/energy3.md
        {"energy_web", [this] { showEnergyWebDialog(); }},  // docs/lanes/energy4.md
        {"energy_house", [this] { showEnergyHouseDialog(); }},  // docs/lanes/energy5.md
        {"insulation", [this] { showInsulationDialog(); }},
        {"schedules", [this] { showSchedulesDialog(); }},
        {"rooms", [this] { showRoomsDialog(); }},
        {"seismic_load", [this] { SeismicLoadDialog(this).exec(); }},  // docs/lanes/seismic1.md
        {"floor_diaphragm", [this] { FloorDiaphragmDialog(this).exec(); }},  // docs/lanes/structurecalc.md
        {"levels", [this] { showLevelsDialog(); }},
        {"site_road", [this] { showSiteRoadDialog(); }},
        {"site_drainage", [this] { showSiteDrainageDialog(); }},
        {"roof_parts", [this, a] { showRoofPartsDialog(a.value("id", std::string())); }},  // docs/lanes/roofparts1.md
        {"roof_members", [this, a] { showRoofMembersDialog(a.value("id", std::string())); }},  // docs/lanes/roofmat1.md
        {"site_fence", [this] { showSiteFenceDialog(); }},  // docs/lanes/fence.md
        {"exterior_works", [this] { showExteriorWorksDialog(); }},  // lane exterior1
        {"site_markers", [this] { showSiteMarkersDialog(); }},  // lane refcompare2
        {"site_passage", [this] { showSitePassageDialog(); }},  // lane refcompare1
        {"plumbing", [this] { showPlumbingDialog(); }},  // lane mep1
        // docs/lanes/porch.md: {"id": a porch} or {"host": a wall, "index": its door's number, "type": canopy / ground}.
        // docs/lanes/baywindow.md: {"id": a bay window} or {"host": a wall, "index": its window's number}.
        {"bay_window", [this, a] { showBayWindowDialog(a.value("id", a.value("host", std::string())), a.value("index", 0)); }},
        {"porch", [this, a] {
           showPorchDialog(a.value("id", a.value("host", std::string())), a.value("index", 0),
                           QString::fromStdString(a.value("type", std::string())));
         }},
        {"site_height_conditions", [this] { showSiteHeightConditionsDialog(); }},
        {"sash", [this, a] { showSashDialog(a.value("host", std::string()), a.value("index", 1)); }},  // docs/lanes/sash.md
        {"site_ordinance", [this, a] { showSiteOrdinanceDialog(QString::fromStdString(a.value("part", std::string()))); }},
        {"district_plan", [this, a] { showDistrictPlanDialog(QString::fromStdString(a.value("part", std::string()))); }},  // lane district
        {"road_zones", [this] { showRoadZonesDialog(); }},          // docs/lanes/height2.md
        {"shadow_conditions", [this] { showShadowConditionsDialog(); }},  // docs/lanes/height2.md
        {"site_ground", [this] { showSiteGroundDialog(); }},
        {"opening_performance", [this, a] {
           showOpeningPerformanceDialog(a.value("host", std::string()), a.value("index", 1));
         }},
    };
    const auto it = windows.find(target);
    if (it == windows.end()) {
      std::string names = "main";
      for (const auto& entry : windows) names += ", " + entry.first;
      throw std::runtime_error("'window': one of " + names);
    }
    // Which windows are up before, so a window that opens without blocking is found too.
    QSet<QWidget*> before;
    for (QWidget* w : QApplication::topLevelWidgets())
      if (w->isVisible()) before.insert(w);
    std::string title;
    bool captured = false;
    int ticks = 0, seen = 0;
    QTimer timer;
    timer.setInterval(100);
    connect(&timer, &QTimer::timeout, this, [&] {
      ++ticks;
      QWidget* w = QApplication::activeModalWidget();
      if (!w) {
        if (ticks > 100) timer.stop();
        return;
      }
      if (++seen < 4) return;  // laid out and painted
      captured = w->grab().save(path);
      title = w->windowTitle().toStdString();
      timer.stop();
      if (auto* d = qobject_cast<QDialog*>(w)) d->reject();
      else w->close();
    });
    timer.start();
    it->second();
    timer.stop();
    if (!captured) {
      QElapsedTimer wait;
      wait.start();
      while (wait.elapsed() < 400) QApplication::processEvents();
      for (QWidget* w : QApplication::topLevelWidgets())
        if (w->isVisible() && !before.contains(w) && w != this) {
          captured = w->grab().save(path);
          title = w->windowTitle().toStdString();
          w->close();
          break;
        }
    }
    if (!captured) throw std::runtime_error("no window opened (the status bar says: " + statusText().toStdString() + ")");
    return json{{"window", target}, {"title", title}, {"image_path", QDir::toNativeSeparators(path).toStdString()}}.dump();
  };

  // docs/242: the verification mode's commands: the app's windows read and worked as a person
  // would. A press of a button or menu item happens just after the answer (a window it opens waits
  // for its own answer, and the next commands work in it).
  const auto debugOnly = [this] {
    if (!aiBridge_ || !aiBridge_->debugMode())
      throw std::runtime_error("the owner has turned off 'この PC の AI にファイル操作と画面操作を許す' in the AI menu");
  };
  const auto windowOf = [this](const json& a) {
    const std::string which = a.value("window", std::string("top"));
    QWidget* w = ui::window(this, which);
    if (!w) throw std::runtime_error("no window '" + which + "' (ui_windows lists them)");
    return w;
  };
  // Lane codereview21: whether the site's place may go out is the person's to say (VicinityAsk.cpp): an AI that had opened the window
  // from a menu could press its 「地図を取る」 as well.
  const auto notThePersons = [](const QWidget* target) {
    if (target->window()->objectName() == QLatin1String("vicinityFetchConfirm"))
      throw std::runtime_error("この窓（敷地の場所を外へ出してよいか）に答えられるのは、画面の前の人だけです。人に聞きます (only the person at the screen answers this window)");
  };
  const auto state = [this] {
    // docs/256: the tool's own words (the status label), and the measurement box.
    json out = {{"windows", ui::windows(this)}, {"status", statusText().toStdString()}, {"measurement", measurement_->text().toStdString()}};
    if (const snap::SnapResult& s = viewport_->shownSnap(); s.valid())
      out["snap"] = {{"kind", static_cast<int>(s.kind)}, {"point", {s.point.X(), s.point.Y(), s.point.Z()}}};
    // docs/262: what a tool could not do (reportError's words, shown for a few seconds in the status bar).
    if (const QString message = statusBar()->currentMessage(); !message.isEmpty()) out["message"] = message.toStdString();
    out["refused"] = {{"count", errorsTold_}, {"text", lastError_.toStdString()}};
    return out;
  };
  handlers["ui_windows"] = [this, debugOnly, state](const std::string& args) {
    debugOnly();
    json out = state();
    const json a = args.empty() ? json::object() : json::parse(args);
    if (a.value("model", false)) {
      // Lane base523 (tools/monkey): whether a refusal left the model as it was: what is saved, part by part, without the view and the
      // app's own words. (Not kept by the document's sequence: a section or a scene changes without it.)
      const json saved = json::parse(doc::serializeDocument(modeler_.document()));
      json& parts = out["model"] = json::object();
      for (const auto& [part, value] : saved.items()) {
        if (part == "camera" || part == "app") continue;
        const QByteArray text = QByteArray::fromStdString(value.dump());
        parts[part] = QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex().left(32).toStdString();
      }
    }
    return out.dump();
  };
  handlers["ui_list"] = [debugOnly, windowOf](const std::string& args) {
    debugOnly();
    const json a = args.empty() ? json::object() : json::parse(args);
    QWidget* w = windowOf(a);
    return ui::list(w, a.value("filter", std::string()), a.value("menus", false), a.value("limit", 300)).dump();
  };
  handlers["ui_capture"] = [this, debugOnly, windowOf](const std::string& args) {
    debugOnly();
    const json a = args.empty() ? json::object() : json::parse(args);
    QWidget* w = windowOf(a);
    const QString path = answerFile(QStringLiteral("ui.png"));
    if (!grabWithView(w, viewport_).save(path)) throw std::runtime_error("the window could not be captured");
    return json{{"title", w->windowTitle().toStdString()}, {"image_path", QDir::toNativeSeparators(path).toStdString()}}.dump();
  };
  handlers["ui_set"] = [debugOnly, windowOf, state](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    QWidget* w = windowOf(a);
    QWidget* target = ui::find(w, a.value("widget", std::string()));
    if (!target) throw std::runtime_error("no widget '" + a.value("widget", std::string()) + "' (ui_list gives the refs)");
    if (!a.contains("value")) throw std::runtime_error("'value' is required");
    ui::set(target, a["value"], a.value("row", -1), a.value("column", -1));
    return state().dump();
  };
  handlers["ui_click"] = [debugOnly, windowOf, state, notThePersons](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    QWidget* w = windowOf(a);
    auto* button = qobject_cast<QAbstractButton*>(ui::find(w, a.value("widget", std::string())));
    if (!button) throw std::runtime_error("no button '" + a.value("widget", std::string()) + "' (ui_list gives the refs)");
    if (!button->isEnabled()) throw std::runtime_error("the button is greyed out (disabled)");
    notThePersons(button);
    QTimer::singleShot(0, button, [button] {
      // A file window it opens is the app's own (an AI can fill it), not Windows'.
      QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);
      button->click();
      QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
    });
    json out = state();
    out["pressed"] = button->text().toStdString();
    out["next"] = "the press happens just after this answer: call ui_windows / ui_list to see what it did";
    return out.dump();
  };
  handlers["ui_trigger"] = [this, debugOnly, state](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    QAction* item = ui::action(this, a.value("action", std::string()));
    if (!item) throw std::runtime_error("no menu item '" + a.value("action", std::string()) + "' (ui_list with menus: true lists them)");
    if (!item->isEnabled()) throw std::runtime_error("the menu item is greyed out (disabled)");
    QPointer<QAction> guard(item);
    QTimer::singleShot(0, this, [guard] {
      if (!guard) return;
      QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, true);  // the app's own file window
      guard->trigger();
      QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, false);
    });
    json out = state();
    out["triggered"] = item->text().toStdString();
    out["next"] = "the menu item runs just after this answer: call ui_windows / ui_list to see what it did";
    return out.dump();
  };
  handlers["ui_key"] = [debugOnly, windowOf, state, notThePersons](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    QWidget* w = windowOf(a);
    QWidget* target = a.contains("widget") ? ui::find(w, a["widget"].get<std::string>()) : (w->focusWidget() ? w->focusWidget() : w);
    if (!target) throw std::runtime_error("no widget '" + a.value("widget", std::string()) + "'");
    notThePersons(target);
    const QKeySequence keys(QString::fromStdString(a.value("key", std::string())));
    if (keys.isEmpty()) throw std::runtime_error("'key': e.g. Escape, Return, Delete, Ctrl+Z");
    const QKeyCombination combo = keys[0];
    QPointer<QWidget> guard(target);
    QTimer::singleShot(0, target, [guard, combo] {
      if (!guard) return;
      QKeyEvent press(QEvent::KeyPress, combo.key(), combo.keyboardModifiers());
      QApplication::sendEvent(guard, &press);
      if (!guard) return;
      QKeyEvent release(QEvent::KeyRelease, combo.key(), combo.keyboardModifiers());
      QApplication::sendEvent(guard, &release);
    });
    return state().dump();
  };

  // docs/252: the 3D view worked with the mouse and the keyboard as a person would: a tool chosen,
  // clicks and drags at model points (put on the screen the way the view shows them now), keys typed
  // into the measurement box. Like ui_click, it happens just after the answer.
  const auto viewPoint = [this](const json& p) {
    if (!p.is_array() || p.size() < 2) throw std::runtime_error("a point is [x, y] or [x, y, z] (mm)");
    const gp_Pnt at(p[0].get<double>(), p[1].get<double>(), p.size() > 2 ? p[2].get<double>() : 0.0);
    const QPoint pos = viewport_->toWidget(at);
    if (!viewport_->rect().contains(pos))
      throw std::runtime_error("the point is outside the view (" + std::to_string(pos.x()) + ", " + std::to_string(pos.y()) +
                               "): use set_view (e.g. fit or top) first");
    return pos;
  };
  const auto modifiersOf = [](const json& a) {
    Qt::KeyboardModifiers m;
    for (const auto& k : a.value("modifiers", json::array())) {
      const std::string key = k.get<std::string>();
      if (key == "ctrl") m |= Qt::ControlModifier;
      else if (key == "shift") m |= Qt::ShiftModifier;
      else if (key == "alt") m |= Qt::AltModifier;
      else throw std::runtime_error("'modifiers': ctrl, shift, alt");
    }
    return m;
  };
  const auto buttonOf = [](const json& a) {
    const std::string b = a.value("button", std::string("left"));
    if (b == "left") return Qt::LeftButton;
    if (b == "right") return Qt::RightButton;
    if (b == "middle") return Qt::MiddleButton;
    throw std::runtime_error("'button': left, right or middle");
  };
  const auto sendMouse = [](QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons,
                            Qt::KeyboardModifiers mods) {
    QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, mods);
    QApplication::sendEvent(w, &event);
  };
  handlers["ui_tool"] = [this, debugOnly, state](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    static const std::map<std::string, ToolId> tools = {
        {"select", ToolId::Select}, {"line", ToolId::Line}, {"rectangle", ToolId::Rectangle}, {"push_pull", ToolId::PushPull},
        {"move", ToolId::Move}, {"rotate", ToolId::Rotate}, {"offset", ToolId::Offset}, {"measure", ToolId::Measure},
        {"circle", ToolId::Circle}, {"paint", ToolId::Paint}, {"eraser", ToolId::Eraser}, {"arc", ToolId::Arc},
        {"dimension", ToolId::Dimension}, {"text", ToolId::Text}, {"section", ToolId::Section}, {"polygon", ToolId::Polygon},
        {"scale", ToolId::Scale}, {"wall", ToolId::Wall}, {"slab", ToolId::Slab}, {"opening", ToolId::Opening},
        {"member", ToolId::Member}, {"room", ToolId::Room}, {"roof", ToolId::Roof}, {"stair", ToolId::Stair},
        {"door_swing", ToolId::DoorSwing}, {"site_north", ToolId::SiteNorth}, {"device", ToolId::Device},
        {"fixture", ToolId::Fixture}, {"furnishing", ToolId::Furnishing}, {"fence", ToolId::Fence}, {"pile", ToolId::Pile}, {"pipe_run", ToolId::PipeRun},
        {"edge_point", ToolId::EdgePoint}, {"trim", ToolId::Trim} /* lane trimedit */,
        {"mirror", ToolId::Mirror}, {"array", ToolId::Array} /* lane mirror */,
        {"stretch", ToolId::Stretch} /* lane stretch */, {"light", ToolId::Light} /* lane light1 */,
        // lane mcpgap1: the rest of the toolbar
        {"curve", ToolId::Curve}, {"revolve", ToolId::Revolve}, {"follow_me", ToolId::FollowMe}, {"sweep2", ToolId::Sweep2},
        {"edge_surface", ToolId::EdgeSurface}, {"patch", ToolId::Patch}, {"fillet", ToolId::Fillet}, {"chamfer", ToolId::Chamfer},
        {"shell", ToolId::Shell}, {"protractor", ToolId::Protractor}, {"rotated_rectangle", ToolId::RotatedRectangle},
        {"work_axis", ToolId::WorkAxis}, {"exterior", ToolId::Exterior}};
    const std::string name = a.value("tool", std::string());
    const auto it = tools.find(name);
    if (it == tools.end()) {
      std::string names;
      for (const auto& t : tools) names += (names.empty() ? "" : ", ") + t.first;
      throw std::runtime_error("'tool': one of " + names);
    }
    activateTool(it->second);
    json out = state();
    out["tool"] = name;
    return out.dump();
  };
  handlers["ui_view_click"] = [this, debugOnly, state, viewPoint, modifiersOf, buttonOf, sendMouse](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    std::vector<QPoint> points;
    if (a.contains("points"))
      for (const auto& p : a["points"]) points.push_back(viewPoint(p));
    else
      points.push_back(viewPoint(a.value("at", json())));
    const Qt::KeyboardModifiers mods = modifiersOf(a);
    const Qt::MouseButton button = buttonOf(a);
    const bool twice = a.value("double", false);
    QPointer<QWidget> view(viewport_);
    const auto clicks = [view, points, mods, button, twice, sendMouse] {
      // A person's pace: the mouse comes to the point, the view works out what is under it (snaps),
      // then the button.
      const auto settle = [] {
        QElapsedTimer t;
        t.start();
        while (t.elapsed() < 40) QApplication::processEvents();
      };
      for (const QPoint& pos : points) {
        if (!view) return;
        sendMouse(view, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton, mods);
        settle();
        if (!view) return;
        sendMouse(view, QEvent::MouseButtonPress, pos, button, button, mods);
        sendMouse(view, QEvent::MouseButtonRelease, pos, button, Qt::NoButton, mods);
        if (twice && view) {
          sendMouse(view, QEvent::MouseButtonDblClick, pos, button, button, mods);
          sendMouse(view, QEvent::MouseButtonRelease, pos, button, Qt::NoButton, mods);
        }
        settle();
      }
    };
    // Done before the answer (the next request must not come in between the clicks); 'async' (a click
    // that opens a window waiting for an answer) just after it instead.
    const bool async = a.value("async", false);
    if (async) QTimer::singleShot(0, viewport_, clicks);
    else clicks();
    json at = json::array();
    for (const QPoint& p : points) at.push_back({p.x(), p.y()});
    json out = state();
    out["screen"] = at;
    if (async) out["next"] = "the clicks happen just after this answer: read the model or ui_windows to see what they did";
    return out.dump();
  };
  handlers["ui_view_drag"] = [this, debugOnly, state, viewPoint, modifiersOf, buttonOf, sendMouse](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    const QPoint from = viewPoint(a.value("from", json())), to = viewPoint(a.value("to", json()));
    const Qt::KeyboardModifiers mods = modifiersOf(a);
    const Qt::MouseButton button = buttonOf(a);
    QPointer<QWidget> view(viewport_);
    const auto drag = [view, from, to, mods, button, sendMouse] {
      if (!view) return;
      sendMouse(view, QEvent::MouseMove, from, Qt::NoButton, Qt::NoButton, mods);
      sendMouse(view, QEvent::MouseButtonPress, from, button, button, mods);
      for (int i = 1; i <= 10 && view; ++i) {
        const QPoint p = from + (to - from) * i / 10;
        sendMouse(view, QEvent::MouseMove, p, Qt::NoButton, button, mods);
        QApplication::processEvents();
      }
      if (view) sendMouse(view, QEvent::MouseButtonRelease, to, button, Qt::NoButton, mods);
      QApplication::processEvents();
    };
    if (a.value("async", false)) QTimer::singleShot(0, viewport_, drag);
    else drag();
    json out = state();
    out["screen"] = {{from.x(), from.y()}, {to.x(), to.y()}};
    return out.dump();
  };
  handlers["ui_view_hover"] = [this, debugOnly, state, viewPoint](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    const QPoint pos = viewPoint(a.value("at", json()));
    QMouseEvent event(QEvent::MouseMove, QPointF(pos), QPointF(viewport_->mapToGlobal(pos)), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(viewport_, &event);
    QElapsedTimer settled;
    settled.start();
    while (settled.elapsed() < 40) QApplication::processEvents();
    json out = state();
    out["screen"] = {pos.x(), pos.y()};
    return out.dump();
  };
  // docs/262: the plan of a level as the toolbar's 平面で描く menu shows it (cut at FL+1100), or 'off' back to 3D.
  handlers["ui_plan"] = [this, debugOnly, state](const std::string& args) {
    debugOnly();
    const json a = args.empty() ? json::object() : json::parse(args);
    if (a.value("off", false)) {
      viewport_->unlockView();
    } else {
      const std::string wanted = a.value("level", std::string());
      double elevation = 0.0;
      QString name = tr("地面");
      if (!wanted.empty()) {
        bool found = false;
        for (const auto& l : modeler_.levels())
          if (l.name == wanted || l.id == wanted) {
            elevation = l.elevation;
            name = QString::fromStdString(l.name);
            found = true;
          }
        if (!found) throw std::runtime_error("no level '" + wanted + "' (get_levels lists them)");
      }
      showPlanAt(elevation, name);
    }
    json out = state();
    out["plan_cut"] = viewport_->planCut() ? json(*viewport_->planCut()) : json(nullptr);
    return out.dump();
  };
  handlers["ui_type"] = [this, debugOnly, state](const std::string& args) {
    debugOnly();
    const json a = json::parse(args);
    const QString text = QString::fromStdString(a.value("text", std::string()));
    const bool enter = a.value("enter", !a.contains("keys") || !text.isEmpty());
    // docs/262: keys pressed in the view before the text (Ctrl alone: the move tool's copy).
    std::vector<int> keys;
    for (const auto& k : a.value("keys", json::array())) {
      const QString name = QString::fromStdString(k.get<std::string>());
      static const std::map<QString, int> modifierKeys = {{QStringLiteral("ctrl"), Qt::Key_Control},
                                                         {QStringLiteral("shift"), Qt::Key_Shift},
                                                         {QStringLiteral("alt"), Qt::Key_Alt}};
      if (const auto m = modifierKeys.find(name.toLower()); m != modifierKeys.end()) {
        keys.push_back(m->second);
        continue;
      }
      const QKeySequence seq(name);
      if (seq.isEmpty()) throw std::runtime_error("'keys': key names such as Ctrl, Delete, Up, Escape");
      keys.push_back(seq[0].key());
    }
    QPointer<QWidget> target(viewport_);  // typed in the view, as a person types a length: it goes to the measurement box
    const auto typing = [target, text, enter, keys] {
      for (const int key : keys) {
        if (!target) return;
        QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
        QApplication::sendEvent(target, &press);
        if (!target) return;
        QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier);
        QApplication::sendEvent(target, &release);
        QApplication::processEvents();
      }
      for (const QChar c : text) {
        if (!target) return;
        // The key as well as the character (ASCII keys are their upper-case code, as QTest sends them).
        const int key = c.unicode() < 128 ? c.toUpper().unicode() : 0;
        QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, QString(c));
        QApplication::sendEvent(target, &press);
        QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier, QString(c));
        QApplication::sendEvent(target, &release);
      }
      if (enter && target) {
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
        QApplication::sendEvent(target, &press);
        QKeyEvent release(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r"));
        QApplication::sendEvent(target, &release);
      }
      QApplication::processEvents();
    };
    if (a.value("async", false)) QTimer::singleShot(0, viewport_, typing);
    else typing();
    json out = state();
    out["typed"] = text.toStdString();
    return out.dump();
  };

  handlers["list_scenes"] = [this](const std::string&) {
    json list = json::array();
    for (const doc::Scene& s : modeler_.document().settings().scenes) list.push_back(s.name);
    return json{{"scenes", list}}.dump();
  };
  handlers["go_to_scene"] = [this](const std::string& args) {
    const json a = json::parse(args);
    if (a.value("save", false)) {
      addScene(QString::fromStdString(a.value("name", std::string())));
      return json{{"saved", modeler_.document().settings().scenes.back().name}}.dump();
    }
    const auto& scenes = modeler_.document().settings().scenes;
    int index = a.value("index", -1);
    if (a.contains("name")) {
      for (std::size_t i = 0; i < scenes.size(); ++i) {
        if (scenes[i].name == a["name"].get<std::string>()) index = static_cast<int>(i);
      }
    }
    if (!goToScene(index)) throw std::runtime_error(sceneNotFound(scenes));
    return json{{"scene", scenes[index].name}}.dump();
  };
  handlers["export_permit_form"] = [this](const std::string& args) {  // lane mcpaudit1: the File menu's Word forms
    const json a = json::parse(args);
    const std::string form = a.at("form").get<std::string>();
    if (form != "application" && form != "summary" && form != "agreement")
      throw std::runtime_error("'form' は application（確認申請書）・summary（計画概要書）・agreement（協定等届出書）のどれかです");
    const QString path = QString::fromStdString(a.at("path").get<std::string>());
    const QFileInfo target(path);
    if (!target.isAbsolute() || target.suffix().toLower() != QStringLiteral("docx"))
      throw std::runtime_error("'path' は .docx で終わる、フォルダからの全部の道すじ（絶対パス）です");
    if (!target.dir().exists()) throw std::runtime_error("フォルダがありません：" + QDir::toNativeSeparators(target.dir().path()).toStdString() + "。先に作るか、あるフォルダを渡します");
    if (target.exists() && !a.value("overwrite", false) && !a.value("replace", false))
      throw std::runtime_error("同じ名前のファイルがもうあります（別の名前にするか、上書きしてよければ 'overwrite': true）");
    json out = {{"path", a.at("path")}, {"form", form}};
    QByteArray bytes;
    if (form == "agreement") {
      QStringList unfilled;
      bytes = buildAgreementForm(modeler_.document(), &unfilled);
      json names = json::array();
      for (const QString& name : unfilled) names.push_back(name.toStdString());
      out["unfilled"] = names;
    } else {
      PermitFormOptions options;
      options.summary = form == "summary";
      options.transferAreas = a.value("transfer_areas", false);
      if (options.transferAreas && !doc::permitFormTransfer(modeler_.document(), false).newBuilding)
        throw std::runtime_error("'transfer_areas' は新築 1 棟の時だけです（set_project_outline の items の work_kind が new の時）");
      options.includeSitePlan = options.summary && a.value("site_plan", true);
      options.includeVicinityMap = options.summary && a.value("vicinity_map", false);
      options.fetchMap = mapTilesAnswer().value_or(false);
      const PermitFormDraft draft = buildPermitForm(modeler_.document(), options);
      bytes = draft.docx;
      if (options.summary) {
        out["site_plan"] = draft.hasSitePlan;
        out["vicinity_map"] = draft.hasVicinityMap;
      }
    }
    if (bytes.isEmpty()) throw std::runtime_error("The form could not be made");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
      throw std::runtime_error("The form could not be saved (the folder, or the file is open in Word)");
    return out.dump();
  };
  handlers["preset_materials"] = [this](const std::string&) { return presetMaterials(modeler_.document()).dump(); };  // lane mcpaudit2
  handlers["add_preset_material"] = [this](const std::string& args) { return addPresetMaterials(modeler_, json::parse(args)).dump(); };
  handlers["change_scene"] = [this](const std::string& args) {  // lane mcpaudit1: as the scene tab's menu (sceneMenu)
    const json a = json::parse(args);
    auto& scenes = modeler_.document().settings().scenes;
    int index = a.value("index", -1);
    if (!a.contains("index") && a.contains("name")) {
      for (std::size_t i = 0; i < scenes.size(); ++i) {
        if (scenes[i].name == a["name"].get<std::string>()) index = static_cast<int>(i);
      }
    }
    if (index < 0 || index >= static_cast<int>(scenes.size())) throw std::runtime_error(sceneNotFound(scenes));
    const bool update = a.value("update", false), remove = a.value("delete", false);
    if (!update && !remove && !a.contains("new_name")) throw std::runtime_error("変える物がありません：new_name（名前）・update（今のカメラで取り直す）・delete（消す）のどれかを渡します");
    if (remove && (update || a.contains("new_name"))) throw std::runtime_error("'delete' goes alone");
    const QString name = QString::fromStdString(a.value("new_name", std::string())).trimmed();
    if (a.contains("new_name") && name.isEmpty()) throw std::runtime_error("Name must not be empty");
    if (remove) {
      scenes.erase(scenes.begin() + index);
    } else {
      if (update) {
        viewport_->storeCamera(scenes[index].camera);
        scenes[index].realistic = viewport_->realistic();
      }
      if (!name.isEmpty()) scenes[index].name = name.toStdString();
    }
    modeler_.history().markDirty();
    refreshScenes();
    updateTitle();
    json list = json::array();
    for (const doc::Scene& s : scenes) list.push_back(s.name);
    return json{{"scenes", list}}.dump();
  };

  handlers["propose"] = [this](const std::string& args) {
    const json a = json::parse(args);
    if (!a.contains("commands") || !a["commands"].is_array()) throw std::runtime_error("'commands' must be an array");
    // Try it on a copy first: never show a proposal that cannot be applied.
    doc::Modeler scratch;
    scratch.copyFrom(modeler_);
    api::CommandApi tryApi(scratch, api::CommandApi::Options{false});
    const json tried = json::parse(tryApi.execute(json{{"command", "batch"}, {"args", {{"commands", a["commands"]}}}}.dump()));
    if (!tried.value("ok", false)) {
      proposal_ = Proposal{a["commands"].dump(), modeler_.history().revision(), "failed", tried.value("error", std::string()), {}};
      throw std::runtime_error("the proposal cannot be applied: " + proposal_->error);
    }
    // What the proposal adds or changes (blue ghost) and removes or hides
    // (red ghost), from the change set its trial run recorded: the same one
    // preview reports and the commit records (review B).
    const json& changes = tried["result"]["changes"];
    json warnings = json::array(), supports = json::array(), sideColumns = json::array(), alignment = json::array();
    json roofFit = json::array();  // lane frame-roof (generate_frame): what each roof zone followed
    json nobori = json::array();   // lane nobori1 (generate_frame): the 登り梁 zones
    for (const auto& step : tried["result"].value("results", json::array())) {
      const auto result = step.value("result", json::object());
      if (result.is_object() && result.contains("warnings") && result["warnings"].is_array())
        for (const auto& warning : result["warnings"])
          if (warning.is_string()) warnings.push_back(warning);
      if (result.is_object() && result.contains("added_supports") && result["added_supports"].is_array())
        for (const auto& s : result["added_supports"]) supports.push_back(s);  // lane struct3 (generate_frame)
      // Lane opening-columns (generate_frame): the side columns added and the alignment proposals.
      if (result.is_object() && result.contains("added_side_columns") && result["added_side_columns"].is_array())
        for (const auto& s : result["added_side_columns"]) sideColumns.push_back(s);
      if (result.is_object() && result.contains("opening_alignment") && result["opening_alignment"].is_array())
        for (const auto& s : result["opening_alignment"]) alignment.push_back(s);
      if (result.is_object() && result.contains("roof_fit") && result["roof_fit"].is_array())
        for (const auto& s : result["roof_fit"]) roofFit.push_back(s);
      if (result.is_object() && result.contains("noboribari") && result["noboribari"].is_array())
        for (const auto& s : result["noboribari"]) nobori.push_back(s);
    }
    BRep_Builder builder;
    TopoDS_Compound ghost, removedGhost;
    builder.MakeCompound(ghost);
    builder.MakeCompound(removedGhost);
    QList<NameAndKind> added, changed, removed;
    auto addGhost = [&](TopoDS_Compound& into, const doc::Modeler& from, const doc::ObjectId& id) {
      const doc::Object* o = from.document().find(id);
      if (o && !o->shape.IsNull() && from.document().isVisible(id))
        builder.Add(into, BRepBuilderAPI_Copy(from.document().worldShape(*o), true, false).Shape());
    };
    for (const json& id : changes["added"]) {
      added << nameAndKind(scratch.document(), id.get<std::string>());
      addGhost(ghost, scratch, id.get<std::string>());
    }
    for (const json& m : changes["modified"]) {
      const doc::ObjectId id = m["id"];
      changed << nameAndKind(scratch.document(), id);
      if (scratch.document().isVisible(id)) {
        addGhost(ghost, scratch, id);
      } else {
        addGhost(removedGhost, modeler_, id);  // about to be hidden
      }
    }
    for (const json& id : changes["removed"]) {
      removed << nameAndKind(modeler_.document(), id.get<std::string>());
      addGhost(removedGhost, modeler_, id.get<std::string>());
    }
    viewport_->setProposalGhost(ghost, removedGhost);
    proposal_ = Proposal{a["commands"].dump(), modeler_.history().revision(), "pending", {}, changes.dump(), personAsks_};
    const QString text = QString::fromStdString(a.value("description", std::string()));
    const QString counts = tr("追加 %1 / 変更 %2 / 削除 %3").arg(added.size()).arg(changed.size()).arg(removed.size());
    proposalLabel_->setText(text.isEmpty() ? tr("AI の提案: %1").arg(counts)
                            : personAsks_  ? tr("%1（%2）").arg(text, counts)
                                           : tr("AI の提案: %1（%2）").arg(text, counts));
    // docs/lanes/uxreview1.md: the warnings first; the objects by kind and number (a frame listed hundreds of inner names,
    // over the whole height of the screen).
    QStringList details;
    for (const auto& warning : warnings) details << tr("・%1").arg(QString::fromStdString(warning.get<std::string>()));
    if (!changes["settings"].empty()) details << tr("モデル設定（レベル・タグ・断面・シーンなど）も変わります");
    if (!added.isEmpty()) details << tr("追加: %1").arg(kindsInShort(added));
    if (!changed.isEmpty()) details << tr("変更: %1").arg(kindsInShort(changed));
    if (!removed.isEmpty()) details << tr("削除: %1").arg(kindsInShort(removed));
    for (const auto& s : supports)
      details << tr("梁を継ぐための支え: %1 %2（%3 のため）")
                     .arg(QString::fromStdString(s.value("at", std::string())), QString::fromStdString(s.value("key", std::string())),
                          QString::fromStdString(s.value("for", std::string())));
    for (const auto& s : sideColumns)
      details << tr("開口の脇の柱: %1 %2（%3 開口%4）")
                     .arg(QString::fromStdString(s.value("at", std::string())), QString::fromStdString(s.value("key", std::string())),
                          QString::fromStdString(s.value("opening", std::string())))
                     .arg(s.value("index", 0));
    for (const auto& s : alignment) details << tr("揃える案: %1").arg(QString::fromStdString(s.value("text", std::string())));
    for (const auto& s : roofFit) details << tr("屋根: %1").arg(QString::fromStdString(s.value("text", std::string())));
    proposalLabel_->setToolTip(details.join(QStringLiteral("\n")));
    proposalBar_->show();
    setStatus(personAsks_ ? tr("プレビューを表示しています（青: 追加・変更、赤: 削除）。「適用」か「却下」を選びます")
                          : tr("AI の提案を表示しています（青: 追加・変更、赤: 削除）。「適用」か「却下」を選びます"));
    return json{{"state", "pending"},
                {"revision", proposal_->revision},
                {"added", added.size()},
                {"changed", changed.size()},
                {"removed", removed.size()},
                {"changes", changes},
                {"warnings", warnings},
                {"added_supports", supports},
                {"added_side_columns", sideColumns},
                {"opening_alignment", alignment},
                {"roof_fit", roofFit},
                {"noboribari", nobori}}
        .dump();
  };
  handlers["proposal_status"] = [this](const std::string&) {
    if (!proposal_) return json{{"state", "none"}}.dump();
    json r = {{"state", proposal_->state}};
    if (!proposal_->error.empty()) r["error"] = proposal_->error;
    return r.dump();
  };

  // docs/lanes/energy4.md (A3-2 段3): the AI sends only with 'confirm': true (the person's yes, asked by the AI after
  // showing what goes where); without it the answer is that preview and nothing goes out.
  handlers["send_envelope_xml"] = [this](const std::string& args) {
    const json a = args.empty() ? json::object() : json::parse(args);
    if (!a.value("confirm", false)) {
      const json info = json::parse(doc::energyWebJson(modeler_.document(), true));
      return json{{"sent", false},
                  {"message", "Nothing was sent: show the person what goes where (url, rows, values, the credit) and send "
                              "with 'confirm': true only after they say yes."},
                  {"url", energyWebUrl().toStdString()},
                  {"can_send", info.at("can_send")},
                  {"rows", info.at("rows")},
                  {"missing", info.at("missing")},
                  {"what_is_sent", info.at("what_is_sent")},
                  {"credit", info.at("credit")},
                  {"xml", info.at("xml")}}
          .dump();
    }
    const EnergyWebSend done = sendEnvelopeXmlNow();
    if (!done.result.ok || !done.message.empty()) throw std::runtime_error(done.message);
    const json info = json::parse(doc::energyWebJson(modeler_.document(), false));
    return json{{"sent", true},
                {"url", done.url},
                {"ua", done.result.ua ? json(*done.result.ua) : json(nullptr)},
                {"ua_standard", done.result.uaStandard ? json(*done.result.uaStandard) : json(nullptr)},
                {"eta_ac", done.result.etaAC ? json(*done.result.etaAC) : json(nullptr)},
                {"eta_ac_standard", done.result.etaACStandard ? json(*done.result.etaACStandard) : json(nullptr)},
                {"eta_ah", done.result.etaAH ? json(*done.result.etaAH) : json(nullptr)},
                {"total_area_m2", done.result.totalArea ? json(*done.result.totalArea) : json(nullptr)},
                {"parts", [&] {
                   // the program's U (Ψ) per part beside the reference calculation's (matched by the row's Name)
                   json parts = json::array();
                   for (const auto& c : doc::compareEnergyWebParts(modeler_.document(), done.result)) {
                     const auto num = [](const std::optional<double>& v) { return v ? json(*v) : json(nullptr); };
                     parts.push_back({{"name", c.name}, {"input_row", c.matched ? json(c.inputRow) : json(nullptr)},
                                      {"web_u", num(c.webU)}, {"web_psi", num(c.webPsi)}, {"ref_u", num(c.refU)},
                                      {"ref_psi", num(c.refPsi)}});
                   }
                   return parts;
                 }()},
                {"last_result", info.at("last_result")},
                {"reference", info.at("reference")},
                {"credit", doc::energyWebCredit()}}
        .dump();
  };

  // docs/lanes/energy5.md: the 一次エネ (住宅版) the same way: nothing goes without 'confirm': true.
  handlers["send_house_xml"] = [this](const std::string& args) {
    const json a = args.empty() ? json::object() : json::parse(args);
    if (!a.value("confirm", false)) {
      const json info = json::parse(doc::energyHouseJson(modeler_.document(), true));
      return json{{"sent", false},
                  {"message", "Nothing was sent: show the person what goes where (url, the xml, the credit) and send with "
                              "'confirm': true only after they say yes."},
                  {"url", energyHouseUrl().toStdString()},
                  {"can_send", info.at("can_send")},
                  {"missing", info.at("missing")},
                  {"credit", info.at("credit")},
                  {"xml", info.at("xml")}}
          .dump();
    }
    const HouseWebSend done = sendHouseXmlNow();
    if (!done.result.ok || !done.message.empty()) throw std::runtime_error(done.message);
    json values = json::object();
    for (const auto& l : doc::houseResultLines())
      if (const auto it = done.result.values.find(l.key); it != done.result.values.end())
        values[l.key] = {{"label", l.label}, {"value", it->second}, {"unit", l.unit}};
    return json{{"sent", true},
                {"url", done.url},
                {"version", done.result.text("ProgramVersion")},
                {"bei", done.result.text("BEI_gn_du")},
                {"status", done.result.text("STATUS_gn_p")},
                {"values", values},
                {"last_result", json::parse(doc::energyHouseJson(modeler_.document(), false)).at("last_result")},
                {"comparison", json::parse(doc::houseHistoryJson(modeler_.document())).at("comparison")},  // docs/lanes/energy6.md §3
                {"credit", doc::energyWebCredit()}}
        .dump();
  };

  std::vector<Extension> ext = api::CommandApi::appCommandSpecs();
  for (Extension& e : ext) e.run = handlers.at(e.name);
  aiBridge_ = std::make_unique<AiBridge>(modeler_, std::move(ext));
  // An AI command must not land in the middle of a half-drawn rectangle.
  aiBridge_->setHooks([this] { if (active_) active_->cancel(); },
                      [this] { if (active_) active_->activate(); });
  replacementsSeen_ = modeler_.replacements();
  aiBridge_->setReplaceGuard([this](const QString& opens, QString& why) { return beforeAiReplaces(opens, why); });
  connect(aiBridge_.get(), &AiBridge::commandExecuted, this,
          [this](const QString& command, bool ok, const QString& error, api::CommandApi::Effect effect) {
            if (effect == api::CommandApi::Effect::ExternalIo) afterAiFiles();
            if (ok) {
              // docs/254: a person's actions done by the AI (ui_*) and reads leave the tool's own words
              // in the status bar (they were covered by "AI: ui_type" and the like).
              if (effect == api::CommandApi::Effect::Read || command.startsWith(QStringLiteral("ui_"))) return;
              setTransientStatus(tr("AI が操作しました（%1）").arg(command), 6000);  // lane wording2 (U-05): in words  // lane persona1b (U-13): not left behind
            } else {
              // Lane persona1b (U-05・U-13): in words, short-lived; the program's message (English) on the tooltip only.
              setTransientStatus(tr("AI の操作が 1 つ通りませんでした（画面とモデルは変わっていません）"), 8000,
                                 tr("%1：%2").arg(command, error));
            }
          });
  connect(aiBridge_.get(), &AiBridge::clientCountChanged, this, [this](int count) {
    aiLabel_->setText(count > 0 ? tr("AI 接続中") : tr("AI 連携 ON"));
  });
}

void MainWindow::refreshScenes() {
  const QSignalBlocker block(sceneBar_);
  while (sceneBar_->count() > 0) sceneBar_->removeTab(0);
  for (const doc::Scene& s : modeler_.document().settings().scenes) {
    sceneBar_->addTab(QString::fromStdString(s.name));
  }
  showScenesBar();
}

void MainWindow::showScenesBar() {
  auto* bar = findChild<QToolBar*>(QStringLiteral("scenesBar"));
  if (!bar || bar->isHidden() == (sceneBar_->count() == 0)) return;
  if (QApplication::mouseButtons() != Qt::NoButton) {
    QTimer::singleShot(50, this, &MainWindow::showScenesBar);
    return;
  }
  bar->setVisible(sceneBar_->count() > 0);
}

void MainWindow::addScene(const QString& name) {
  auto& scenes = modeler_.document().settings().scenes;
  doc::Scene scene;
  scene.name = name.isEmpty() ? tr("シーン %1").arg(scenes.size() + 1).toStdString() : name.toStdString();
  viewport_->storeCamera(scene.camera);
  scene.realistic = viewport_->realistic();
  scenes.push_back(scene);
  modeler_.history().markDirty();
  refreshScenes();
  sceneBar_->setCurrentIndex(sceneBar_->count() - 1);
  updateTitle();
  setStatus(tr("シーン「%1」を保存しました（右クリックで更新・名前変更・削除）").arg(QString::fromStdString(scene.name)));
}

bool MainWindow::goToScene(int index) {
  const auto& scenes = modeler_.document().settings().scenes;
  if (index < 0 || index >= static_cast<int>(scenes.size())) return false;
  viewport_->restoreCamera(scenes[index].camera);
  perspectiveAction_->setChecked(scenes[index].camera.perspective);
  if (scenes[index].realistic) {
    if (QAction* realistic = findChild<QAction*>(QStringLiteral("realisticAction"))) {
      realistic->setChecked(*scenes[index].realistic);
    }
  }
  sceneBar_->setCurrentIndex(index);
  return true;
}

void MainWindow::sceneMenu(int index, const QPoint& globalPos) {
  auto& scenes = modeler_.document().settings().scenes;
  QMenu menu(this);
  QAction* update = menu.addAction(tr("今のビューで更新"));
  QAction* rename = menu.addAction(tr("名前の変更..."));
  QAction* remove = menu.addAction(tr("削除"));
  QAction* chosen = menu.exec(globalPos);
  if (!chosen || index >= static_cast<int>(scenes.size())) return;
  if (chosen == update) {
    viewport_->storeCamera(scenes[index].camera);
    scenes[index].realistic = viewport_->realistic();
  } else if (chosen == rename) {
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("シーン名"), tr("名前"), QLineEdit::Normal,
                                               QString::fromStdString(scenes[index].name), &ok);
    if (!ok || name.trimmed().isEmpty()) return;
    scenes[index].name = name.trimmed().toStdString();
  } else if (chosen == remove) {
    scenes.erase(scenes.begin() + index);
  }
  modeler_.history().markDirty();
  refreshScenes();
  updateTitle();
}

void MainWindow::applyProposal() {
  clearSiteFitLight();
  if (!hasPendingProposal()) return;
  const QString whose = proposal_->byPerson ? tr("プレビューの内容") : tr("AI の提案");
  proposalBar_->hide();
  viewport_->setProposalGhost(TopoDS_Shape());
  // Same command path as everything else; refused if the model changed.
  api::CommandApi api(modeler_, api::CommandApi::Options{false});
  const nlohmann::json request = {
      {"command", "batch"},
      {"args", {{"name", proposal_->byPerson ? "Applied Preview" : "AI proposal"}, {"commands", nlohmann::json::parse(proposal_->commandsJson)},
                {"expected_revision", proposal_->revision}}}};
  const auto result = nlohmann::json::parse(api.execute(request.dump()));
  if (result.value("ok", false)) {
    proposal_->state = "applied";
    // What was committed must be what was shown (ids of new objects differ
    // between the trial copy and the model, so those are compared by count).
    auto comparable = [](nlohmann::json c) {
      c["added"] = c["added"].size();
      return c;
    };
    const nlohmann::json committed = result["result"]["changes"];
    if (comparable(committed) != comparable(nlohmann::json::parse(proposal_->changesJson))) {
      setStatus(tr("%1を適用しましたが、表示した内容と結果が異なります。確認します（Ctrl+Z で元に戻せます）").arg(whose));
      return;
    }
    setStatus(tr("%1を適用しました（Ctrl+Z で元に戻せます）").arg(whose));
  } else {
    proposal_->state = "failed";
    proposal_->error = result.value("error", std::string());
    reportError(tr("%1を適用できませんでした: %2").arg(whose, QString::fromStdString(proposal_->error)));
  }
}

void MainWindow::rejectProposal() {
  clearSiteFitLight();
  if (!hasPendingProposal()) return;
  proposal_->state = "rejected";
  proposalBar_->hide();
  viewport_->setProposalGhost(TopoDS_Shape());
  setStatus(proposal_->byPerson ? tr("プレビューを取り消しました（モデルは変更されていません）")
                                : tr("AI の提案を却下しました（モデルは変更されていません）"));
}

void MainWindow::activateTool(ToolId id) {
  escapedIdle_ = false;  // lane uifuzz1
  roadSideWanted_ = false;  // lane blankwalk1
  balconyWanted_ = false;   // lane blankwalk4
  // docs/lanes/uxreview1.md: an error of the step before hid the new tool's guidance for 8 seconds (one of this very step stays).
  if (errorShown_.isValid() && errorShown_.elapsed() > 300) statusBar()->clearMessage();
  if (active_) {
    active_->deactivate();
    active_->recentEdit().clear();  // typing after switching tools changes nothing earlier
  }
  viewport_->hideSnap();  // no marker or label left from the previous tool
  if (memberPanel_ && id != ToolId::Member) memberPanel_->hide();
  viewport_->clearGrips();
  // While drawing outlines, show where loose lines/arcs are still open.
  viewport_->setShowOpenEnds(id == ToolId::Line || id == ToolId::Arc || id == ToolId::Curve);
  switch (id) {
    case ToolId::Select: active_ = selectTool_.get(); break;
    case ToolId::Line: active_ = lineTool_.get(); break;
    case ToolId::Rectangle: active_ = rectangleTool_.get(); break;
    case ToolId::PushPull: active_ = pushPullTool_.get(); break;
    case ToolId::Move: active_ = moveTool_.get(); break;
    case ToolId::Rotate: active_ = rotateTool_.get(); break;
    case ToolId::Offset: active_ = offsetTool_.get(); break;
    case ToolId::Curve: active_ = curveTool_.get(); break;
    case ToolId::Revolve: active_ = revolveTool_.get(); break;
    case ToolId::Measure: active_ = measureTool_.get(); break;
    case ToolId::SiteNorth: active_ = siteNorthTool_.get(); break;
    case ToolId::Protractor: active_ = protractorTool_.get(); break;
    case ToolId::Circle: active_ = circleTool_.get(); break;
    case ToolId::Arc: active_ = arcTool_.get(); break;
    case ToolId::Dimension: active_ = dimensionTool_.get(); break;
    case ToolId::Text: active_ = textTool_.get(); break;
    case ToolId::Section:
      active_ = sectionTool_.get();
      if (sectionDock_) { sectionDock_->show(); sectionDock_->raise(); }
      break;
    case ToolId::FollowMe: active_ = followMeTool_.get(); break;
    case ToolId::Sweep2: active_ = sweep2Tool_.get(); break;
    case ToolId::EdgeSurface: active_ = edgeSurfaceTool_.get(); break;
    case ToolId::Patch: active_ = patchTool_.get(); break;
    case ToolId::Fillet: active_ = filletTool_.get(); break;
    case ToolId::Chamfer: active_ = chamferTool_.get(); break;
    case ToolId::Shell: active_ = shellTool_.get(); break;
    case ToolId::Paint: active_ = paintTool_.get(); break;
    case ToolId::Eraser: active_ = eraserTool_.get(); break;
    case ToolId::Paste: active_ = pasteTool_.get(); break;
    case ToolId::ComponentAxes: active_ = componentAxesTool_.get(); break;
    case ToolId::Polygon: active_ = polygonTool_.get(); break;
    case ToolId::RotatedRectangle: active_ = rotatedRectangleTool_.get(); break;
    case ToolId::Scale: active_ = scaleTool_.get(); break;
    case ToolId::Wall: active_ = wallTool_.get(); break;
    case ToolId::Member:
      active_ = memberTool_.get();
      showMemberPanel();
      break;
    case ToolId::Slab: active_ = slabTool_.get(); break;
    case ToolId::Opening: active_ = openingTool_.get(); break;
    case ToolId::DoorSwing: active_ = doorSwingTool_.get(); break;
    case ToolId::Room: active_ = roomTool_.get(); break;
    case ToolId::Device: active_ = deviceTool_.get(); break;  // docs/367
    case ToolId::Fixture: active_ = fixtureTool_.get(); break;  // docs/lanes/fixtures.md
    case ToolId::Furnishing: active_ = furnishingTool_.get(); break;  // docs/lanes/furniture1.md
    case ToolId::Fence: active_ = fenceTool_.get(); break;  // lane smallfix6
    case ToolId::Exterior: active_ = exteriorTool_.get(); break;  // lane exterior3
    case ToolId::PipeRun: active_ = pipeRunTool_.get(); break;  // lane mep1 段 2
    case ToolId::Pile: active_ = pileTool_.get(); break;  // lane pile3
    case ToolId::Light: active_ = lightTool_.get(); break;  // lane light1
    case ToolId::EdgePoint: active_ = edgePointTool_.get(); break;  // lane trimedit
    case ToolId::Trim: active_ = trimTool_.get(); break;            // lane trimedit
    case ToolId::Mirror: active_ = mirrorTool_.get(); break;  // lane mirror
    case ToolId::Array: active_ = arrayTool_.get(); break;    // lane mirror
    case ToolId::Stretch: active_ = stretchTool_.get(); break;  // lane stretch
    case ToolId::WorkAxis: active_ = workAxisTool_.get(); break;  // C9-1 段4 (docs/lanes/ux4.md)
    case ToolId::Roof: active_ = roofTool_.get(); break;
    case ToolId::Stair: active_ = stairTool_.get(); break;
    case ToolId::Count: return;
  }
  // Tools without a toolbar button (paste) leave the toolbar unchecked.
  if (QAction* a = toolActions_[static_cast<int>(id)]) {
    a->setChecked(true);
  } else if (QAction* checked = toolGroup_->checkedAction()) {
    toolGroup_->setExclusionPolicy(QActionGroup::ExclusionPolicy::ExclusiveOptional);
    checked->setChecked(false);
    toolGroup_->setExclusionPolicy(QActionGroup::ExclusionPolicy::Exclusive);
  }
  viewport_->setTool(active_);
  viewport_->setToolCursor(active_->cursor());
  showBarOptions();
  userTyping_ = false;
  noteActivity(QStringLiteral("tool: ") + active_->name());
  active_->activate();
  refreshConstraints();
  viewport_->setFocus();
}

// --- ToolHost ---------------------------------------------------------------------

void MainWindow::setStatus(const QString& text) {
  // docs/lanes/uxreview1.md: an error stays long enough to read, then gives way to the next words (they were said behind it).
  if (errorShown_.isValid() && errorShown_.elapsed() > 2500 && text != status_->text()) statusBar()->clearMessage();
  status_->setText(text);
  status_->setDetail(QString());  // the label shows the whole text itself when it is cut (ElidedLabel)
  refreshConstraints();  // tools report on (nearly) every input
}

// Lane persona1b (U-13): a word that goes away by itself after `ms` when nothing else was said since (an AI command's
// name, a fetch under way): the status bar no longer keeps an old notice until the next action.
void MainWindow::setTransientStatus(const QString& text, int ms, const QString& detail) {
  // Lane guidefix1 (不具合 22): what was said before (the tool's own next step) comes back, not an empty bar.
  if (status_->text() != transient_) beforeTransient_ = status_->text();
  const Tool* tool = active_;
  setStatus(text);
  transient_ = text;
  status_->setDetail(detail);
  QTimer::singleShot(ms, this, [this, text, tool] {
    if (status_->text() == text && transient_ == text) {
      status_->setText(tool == active_ ? beforeTransient_ : QString());
      status_->setDetail(QString());
      transient_.clear();
    }
  });
}

WorkGridUiHost MainWindow::workGridUiHost() {  // C9-1 (docs/lanes/ux4.md)
  return {[this](const QString& t) { setStatus(t); }, [this](const QString& t) { reportError(t); },
          [this] { activateTool(ToolId::WorkAxis); }};
}

void MainWindow::refreshConstraints() {
  if (!constraintLabel_) return;
  const QString text = active_ ? active_->constraintText() : QString();
  constraintLabel_->setText(text);
  constraintLabel_->setVisible(!text.isEmpty());
  // Lane modeltools1
  const bool drawing = active_ && active_->underway();
  if (!userTyping_ && !drawing) viewport_->setTipValue(QString());
  if (drawing != drawingShown_) showUndoState();
}

QString MainWindow::constraintText() const { return constraintLabel_ ? constraintLabel_->text() : QString(); }

QString MainWindow::statusText() const { return status_->text(); }

namespace {
// The value as the box shows it and its unit, shown beside the box: "1000.0
// mm" -> "1000" + "mm"; a plain number gets the unit its label implies
// (lengths in mm, angles in degrees). Text with a unit of its own (e.g.
// "2.00 m²") stays as it is.
std::pair<QString, QString> splitUnit(const QString& label, const QString& value) {
  QString v = value.trimmed();
  QString unit;
  static const QRegularExpression mmSuffix(QStringLiteral("\\s*mm\\b"));
  if (v.contains(mmSuffix)) {
    v.remove(mmSuffix);
    unit = QStringLiteral("mm");
  }
  static const QRegularExpression numeric(QStringLiteral("^[-+0-9.,\\s]*$"));
  if (!numeric.match(v).hasMatch()) return {value, QString()};
  if (unit.isEmpty()) {
    if (label.contains(QObject::tr("角度"))) unit = QStringLiteral("°");
    else if (label == QObject::tr("勾配")) unit = QObject::tr("寸");  // the roof selected (showSizeBar)
    else if (label.contains(QObject::tr("倍率")) || label.contains(QObject::tr("テキスト"))) unit.clear();
    else unit = QStringLiteral("mm");
  }
  // "1000.0" -> "1000": nothing to delete before typing a whole number.
  static const QRegularExpression zeroDecimals(QStringLiteral("\\.0+(?=$|[,\\s])"));
  v.replace(zeroDecimals, QString());
  return {v, unit};
}
}  // namespace

void MainWindow::setMeasurement(const QString& label, const QString& value) {
  measurementLabel_->setText(label);
  if (userTyping_) return;
  const auto [shown, unit] = splitUnit(label, value);
  // Lane modeltools1: the size also by the cursor while something is being drawn.
  const bool drawing = active_ && active_->underway() && !shown.isEmpty();
  viewport_->setTipValue(!drawing ? QString() : unit.isEmpty() || unit == QStringLiteral("°") ? shown + unit : shown + QStringLiteral(" ") + unit);
  measurement_->setText(shown);
  shownValue_ = measurement_->text();
  measurementUnit_->setText(shown.isEmpty() && label.isEmpty() ? QString() : unit);
  measurementFresh_ = !shown.isEmpty();
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
  if (watched == measurement_ && measurementFresh_) {
    // A value the program put there: clicking into the box selects it all,
    // and the first key typed replaces it (no deleting first).
    if (event->type() == QEvent::FocusIn || event->type() == QEvent::MouseButtonRelease) {
      QTimer::singleShot(0, measurement_, [this] {
        if (measurementFresh_) measurement_->selectAll();
      });
    } else if (event->type() == QEvent::KeyPress) {
      auto* key = static_cast<QKeyEvent*>(event);
      const bool typing = !key->text().isEmpty() && key->text().at(0).isPrint();
      if (typing || key->key() == Qt::Key_Backspace || key->key() == Qt::Key_Delete) {
        measurement_->clear();
        measurementFresh_ = false;
        userTyping_ = true;
        if (!typing) return true;
      }
    }
  }
  return QMainWindow::eventFilter(watched, event);
}

void MainWindow::reportError(const QString& raw) {
  static_cast<GuiProgress*>(progress_.get())->finish();
  const QString text = userMessage(withoutAiWords(raw));  // lane uxwalk1
  lastError_ = text;
  ++errorsTold_;
  statusBar()->showMessage(text, 8000);
  // docs/lanes/uxreview1.md: a refusal looked like any guidance; now it stands out until it goes away.
  statusBar()->setStyleSheet(QStringLiteral("QStatusBar { background: %1; color: #ffffff; }"
                                             "QStatusBar QWidget#viewBar QToolButton { color: #ffffff; }")
                               .arg(meaningSolid(Meaning::Bad).name()));
  errorShown_.start();
  QApplication::beep();
}

void MainWindow::setSelection(const std::vector<doc::ObjectId>& ids) {
  selection_ = ids;
  elements_.clear();
  viewport_->setHighlightedElements({});
  viewport_->setSelection(ids);
  refreshPanels();
  showPropertiesTab();
}

// docs/lanes/uiwin4.md: the lists of the architecture toolbar, while they are of use: the walls' with the wall tool, or with walls
// selected (it shows theirs, and changes them); the openings' with the opening tool.
void MainWindow::showBarOptions() {
  if (wallBarOptions_.empty()) return;
  std::set<std::string> types;
  const bool selecting = active_ && active_ == selectTool_.get();
  if (selecting && !selectedOpening())  // a window selected: its own sizes (showSizeBar), not its wall's kind
    for (const doc::ObjectId& id : selection_)
      if (const doc::Object* o = modeler_.document().find(id); o && o->attributes.count("kind") && o->attributes.at("kind") == "wall") {
        const auto type = o->attributes.find("wall_type");
        types.insert(type == o->attributes.end() ? std::string() : type->second);
      }
  const bool drawing = active_ && active_ == wallTool_.get();
  const bool walls = drawing || !types.empty(), openings = active_ && active_ == openingTool_.get();
  if (walls) {
    auto* kind = findChild<QComboBox*>(QStringLiteral("architectureWallType"));
    auto* flip = findChild<QToolButton*>(QStringLiteral("architectureWallFlip"));
    const std::string type = drawing ? wallTool_->settings().type : types.size() == 1 ? *types.begin() : std::string("?");
    kind->setCurrentIndex(kind->findData(QString::fromStdString(type)));  // several kinds: none of them
    flip->setEnabled(!type.empty() && type != "?");
  }
  // What goes first: both at once would ask for more room than the row has.
  const auto show = [](const std::vector<QAction*>& actions, bool on) {
    for (QAction* a : actions)
      if (a->isVisible() != on) a->setVisible(on);
  };
  const bool roofs = active_ && active_ == roofTool_.get();
  show(roofBarOptions_, roofs);
  if (roofs) showRoofKind();
  if (!walls) show(wallBarOptions_, false);
  if (!openings) show(openingBarOptions_, false);
  if (walls) show(wallBarOptions_, true);
  if (openings) show(openingBarOptions_, true);
  showSizeBar(selecting);
}

void MainWindow::makeSizeBar(QToolBar* bar) {
  const auto field = [&](std::vector<QAction*>& row, NumberSpinBox* spin, const char* name, const QString& prefix, const QString& tip) {
    spin->setObjectName(QLatin1String(name));
    spin->setPrefix(prefix);
    spin->setToolTip(tip);
    spin->setKeyboardTracking(false);
    row.push_back(bar->addWidget(spin));
    return spin;
  };
  roofSizeBar_.push_back(bar->addSeparator());
  auto* pitch = new NumberSpinBox(NumberSpinBox::Kind::Plain, bar);
  pitch->setDecimals(2);
  pitch->setSingleStep(0.5);
  pitch->setSuffix(tr(" 寸"));
  pitch->setRange(0.1, 30.0);
  field(roofSizeBar_, pitch, "barRoofPitch", tr("勾配 "), tr("選んだ屋根の勾配（4 寸 = 4/10）。ここを押さなくても、屋根を選んで数字と Enter で変わります"));
  auto* eave = makeLengthField(0, bar);
  eave->setRange(0, 1e5);
  field(roofSizeBar_, eave, "barRoofEave", tr("軒の出 "), tr("選んだ屋根の、外周の線から軒先まで（水平）"));
  openingSizeBar_.push_back(bar->addSeparator());
  auto* width = makeLengthField(1, bar);
  auto* height = makeLengthField(1, bar);
  width->setRange(1, 1e5);
  height->setRange(1, 1e5);
  field(openingSizeBar_, width, "barOpeningWidth", tr("幅 "), tr("選んだ窓・戸の開口の幅"));
  field(openingSizeBar_, height, "barOpeningHeight", tr("高さ "), tr("選んだ窓・戸の開口の高さ"));
  // As the fields of 属性 do it: the same signals, so the frame follows the roof and one undo step takes both back.
  const auto roof = [this](NumberSpinBox* spin, const char* key) {
    connect(spin, &QDoubleSpinBox::editingFinished, this, [this, spin, key] {
      if (sizeBarObject_.empty() || sizeBarOpening_) return;
      const auto info = modeler_.roofInfo(sizeBarObject_);
      if (!info) return;
      const double had = QLatin1String(key) == QLatin1String("pitch") ? info->spec.pitch : info->spec.eave;
      if (std::abs(spin->value() - had) > 0.005) emit panel_->roofEdited(sizeBarObject_, QLatin1String(key), spin->value(), QString());
    });
  };
  roof(pitch, "pitch");
  roof(eave, "eave");
  const auto opening = [this, width, height] {
    if (sizeBarObject_.empty() || !sizeBarOpening_) return;
    const auto all = modeler_.openings(sizeBarObject_);
    if (!all) return;
    for (const auto& o : *all)
      if (static_cast<int>(o.index) == sizeBarOpening_ && (std::abs(width->value() - o.width) > 0.05 || std::abs(height->value() - o.height) > 0.05))
        emit panel_->openingSizeEdited(sizeBarObject_, sizeBarOpening_, width->value(), height->value());
  };
  connect(width, &QDoubleSpinBox::editingFinished, this, opening);
  connect(height, &QDoubleSpinBox::editingFinished, this, opening);
}

std::optional<doc::ObjectId> MainWindow::selectedRoof() const {
  if (selection_.size() != 1) return std::nullopt;
  const doc::Object* o = modeler_.document().find(selection_.front());
  if (!o || !o->attributes.count("kind") || o->attributes.at("kind") != "roof") return std::nullopt;
  if (!elements_.empty()) {  // a click takes a part with all its faces: that is the roof; one face of it (Alt) is not
    TopTools_IndexedMapOfShape faces;
    TopExp::MapShapes(o->shape, TopAbs_FACE, faces);
    const auto picked = std::count_if(elements_.begin(), elements_.end(), [](const ElementRef& e) { return e.type == TopAbs_FACE; });
    if (picked < faces.Extent()) return std::nullopt;
  }
  return o->id;
}

void MainWindow::showSizeBar(bool selecting) {
  const auto fill = [this](const char* name, double value, bool enabled) {
    auto* spin = findChild<NumberSpinBox*>(QLatin1String(name));
    const QSignalBlocker block(spin);
    spin->setValue(value);
    spin->setEnabled(enabled);
  };
  const auto show = [](const std::vector<QAction*>& actions, bool on) {
    for (QAction* a : actions)
      if (a->isVisible() != on) a->setVisible(on);
  };
  sizeBarObject_.clear();
  sizeBarOpening_ = 0;
  bool roofs = false, openings = false;
  double pitch = 0;
  if (const auto id = selecting ? selectedRoof() : std::nullopt) {
    if (const auto info = modeler_.roofInfo(*id)) {
      const bool free = !modeler_.document().find(*id)->locked;
      pitch = info->spec.pitch;
      fill("barRoofPitch", pitch, free);
      fill("barRoofEave", info->spec.eave, free);
      sizeBarObject_ = *id;
      roofs = true;
    }
  } else if (const auto at = selecting && !elements_.empty() ? selectedOpeningOf(*this) : std::nullopt) {
    if (const auto all = modeler_.openings(at->first))
      for (const auto& o : *all)
        if (o.index == at->second) {
          const doc::Object* host = modeler_.document().find(at->first);
          fill("barOpeningWidth", o.width, host && !host->locked);
          fill("barOpeningHeight", o.height, host && !host->locked);
          sizeBarObject_ = at->first;
          sizeBarOpening_ = static_cast<int>(at->second);
          openings = true;
        }
  }
  if (!roofs) show(roofSizeBar_, false);
  if (!openings) show(openingSizeBar_, false);
  if (roofs) show(roofSizeBar_, true);
  if (openings) show(openingSizeBar_, true);
  // The box below says what a number typed now is for.
  if (roofs) {
    setMeasurement(tr("勾配"), QString::number(pitch, 'g', 4));
    pitchInBox_ = true;
  } else if (pitchInBox_) {
    pitchInBox_ = false;
    // Lane blankwalk1 (S31): a tool with no number of its own (機器) kept the roof's 「勾配 4 寸」 in the box.
    if (selecting || measurementLabel_->text() == tr("勾配")) setMeasurement(QString(), QString());
  }
}

bool MainWindow::typedRoofPitch(const QString& text) {
  const auto id = active_ == selectTool_.get() ? selectedRoof() : std::nullopt;
  if (!id) return false;
  const auto value = numberFromText(text);
  if (!value || *value < 0.1 || *value > 30.0) {
    reportError(tr("屋根の勾配を寸で入れます（0.1～30）。4 寸なら 4: %1").arg(text));
    return true;
  }
  emit panel_->roofEdited(*id, QStringLiteral("pitch"), *value, QString());
  return true;
}

// docs/lanes/uiwin1.md: a thing clicked in the view brings its attributes over the stages (「属性を見る」 had to be pressed each time);
// clicked away, the stages are back. The lists of a check stay (one goes through them by clicking their things).
void MainWindow::clickedInView() {
  if (balconyWanted_) {  // lane blankwalk4
    if (selection_.size() == 1 && modeler_.defaultBalcony(selection_.front())) {
      balconyWanted_ = false;
      emit panel_->balconyRequested(selection_.front());
    } else if (!selection_.empty()) {
      setStatus(tr("壁ではありません。バルコニーを付ける外壁か、その掃き出し窓をクリックします（やめる時は Esc）"));
    }
    return;
  }
  if (roadSideWanted_) {  // lane blankwalk1
    const auto& site = modeler_.document().settings().siteBoundary;
    const auto picked = elementSelection();
    if (site && picked.size() == 1 && picked.front().objectId == site->outline && picked.front().type == TopAbs_EDGE) {
      roadSideWanted_ = false;
      QTimer::singleShot(0, this, [this] { showSiteRoadDialog(); });
    } else {
      setStatus(tr("敷地の線ではありません。道路に面した敷地の線を 1 本クリックします（やめる時は Esc か、ほかの道具）"));
    }
    return;
  }
  QTimer::singleShot(0, this, [this] {
    auto* stages = findChild<PanelDock*>(QStringLiteral("permitWorkflowDock"));
    if (!stages || stages->isHidden() || stages->isFloating()) {
      stagesBehind_ = false;
      // Lane blankwalk2 (S2, the owner's choice): with the stages in front they stay there; the line at their foot names what
      // is picked and has 「属性を見る」. (The attributes came in front, and the stage's row had to be found again.)
    } else if (selection_.empty() && stagesBehind_) {
      stages->raise();
      stagesBehind_ = false;
    }
  });
}

void MainWindow::showAttributes() { rightColumn_->showAttributes(); }

void MainWindow::showPropertiesTab() {
  if (selection_.empty() || (paintTool_ && active_ == paintTool_.get())) return;
  // Lane uilayout1: a list worked through (工程・点検...) stays in front: it is gone through by clicking its things in the model
  // one after another, and each click would have taken it away. The line at its foot names what is picked.
  if (rightColumn_->workInFront()) return;
  auto* dock = findChild<QDockWidget*>(QStringLiteral("propertiesDock"));
  if (dock && !dock->isFloating() && !tabifiedDockWidgets(dock).isEmpty()) dock->raise();
}

// What a selected face / edge index refers to: the object's shape and where
// it is. When either changes the index means something else (or nothing).
std::string MainWindow::elementBasis(const doc::ObjectId& id) const {
  const doc::Object* o = modeler_.document().find(id);
  if (!o) return {};
  const gp_Trsf t = modeler_.document().worldTransform(*o);
  std::string key = std::to_string(reinterpret_cast<std::uintptr_t>(o->shape.TShape().get()));
  for (int r = 1; r <= 3; ++r) {
    for (int c = 1; c <= 4; ++c) key += "," + std::to_string(t.Value(r, c));
  }
  return key;
}

void MainWindow::setElementSelection(const std::vector<ElementRef>& elements) {
  takeElements(elements);
  refreshPanels();
  showPropertiesTab();
}

void MainWindow::takeElements(const std::vector<ElementRef>& elements) {
  elements_ = elements;
  elementBases_.clear();
  // Owners become the object selection (panel, Move/Rotate targets) but are
  // not highlighted as a whole: only the picked faces/edges are.
  selection_.clear();
  for (const ElementRef& e : elements_) {
    if (elementBases_.count(e.objectId)) continue;  // owner seen already
    elementBases_[e.objectId] = elementBasis(e.objectId);
    selection_.push_back(e.objectId);
  }
  viewport_->setSelection({});
  viewport_->setHighlightedElements(elements);
}

void MainWindow::setMixedSelection(const std::vector<ElementRef>& elements, const std::vector<doc::ObjectId>& whole) {
  if (elements.empty()) {
    setSelection(whole);
    return;
  }
  takeElements(elements);
  std::unordered_set<doc::ObjectId> chosen(selection_.begin(), selection_.end());
  for (const doc::ObjectId& id : whole) {
    if (chosen.insert(id).second) selection_.push_back(id);
  }
  viewport_->setSelection(wholeSelection());
  refreshPanels();
  showPropertiesTab();
}

// Selected objects taken whole (none of their faces / edges picked).
std::vector<doc::ObjectId> MainWindow::wholeSelection() const {
  std::unordered_set<doc::ObjectId> parts;
  for (const ElementRef& e : elements_) parts.insert(e.objectId);
  std::vector<doc::ObjectId> out;
  for (const doc::ObjectId& id : selection_) {
    if (!parts.count(id)) out.push_back(id);
  }
  return out;
}

void MainWindow::enterGroup(const doc::ObjectId& id) {
  doc::ObjectId groupId = id;
  const doc::Object* target = modeler_.document().find(id);
  if (target && target->kind() == doc::ObjectKind::Instance) {
    // Components are edited in place; the change reaches every instance.
    if (active_) active_->cancel();
    auto group = modeler_.beginComponentEdit(id);
    if (!group) {
      reportError(QString::fromStdString(group.error()));
      return;
    }
    groupId = *group;
  } else if (!report(modeler_.setActiveGroup(groupId))) {
    return;
  }
  const doc::Object* g = modeler_.document().find(groupId);
  const auto* node = g ? std::get_if<doc::GroupNode>(&g->recipe.base) : nullptr;
  if (node && !node->editingDefinition.empty()) {
    // Make the scope visible: every instance changes (spec 07 §6.2).
    const int count = modeler_.instanceCount(node->editingDefinition) + 1;
    QString text = tr("コンポーネント編集中: %1（終了すると %2 個すべてに反映 / Esc・空白ダブルクリックで終了）")
                       .arg(QString::fromStdString(doc::shownName(g->name)))
                       .arg(count);
    // The definition is edited as stored; this placement's own settings come back afterwards.
    if (!node->editingOverrides.empty() || node->editingMirrored) {
      text += tr("　※この配置だけの寸法・鏡像は元の形で表示中、終了後も保たれます");
    }
    contextLabel_->setText(text);
    contextLabel_->setStyleSheet(statusChipStyle(StatusChip::ComponentEdit));
  } else {
    contextLabel_->setText(tr("グループ編集中: %1（Esc・空白ダブルクリックで終了）").arg(QString::fromStdString(doc::shownName(g->name))));
    contextLabel_->setStyleSheet(statusChipStyle(StatusChip::GroupEdit));
  }
  contextLabel_->setToolTip(tr("選択ツールで空白をダブルクリック、または Esc で編集終了。作図中のダブルクリックは作図の確定です。"));
  contextLabel_->show();
  viewport_->setEditContext(groupId);
  setSelection({});
  if (active_) active_->activate();
}

void MainWindow::exitGroup() {
  const doc::ObjectId group = modeler_.activeGroup();
  if (group.empty()) return;
  doc::ObjectId select = group;
  if (const auto editing = modeler_.componentEditGroup(group)) {
    const auto* node = std::get_if<doc::GroupNode>(&modeler_.document().find(*editing)->recipe.base);
    const doc::ObjectId instance = node->editingInstance;
    if (!report(modeler_.endComponentEdit(*editing))) return;  // stay inside, nothing lost
    select = instance;
  }
  modeler_.setActiveGroup({});
  contextLabel_->hide();
  viewport_->setEditContext({});
  setSelection(modeler_.document().find(select) ? std::vector<doc::ObjectId>{select}
                                                : std::vector<doc::ObjectId>{});
}

std::size_t MainWindow::selectedOpening() const {
  if (elements_.empty() || selection_.size() != 1) return 0;
  std::size_t found = 0;
  for (const ElementRef& e : elements_) {
    if (e.type != TopAbs_FACE || e.objectId != selection_.front()) return 0;
    const TopoDS_Shape face = viewport_->elementShape(e);
    if (face.IsNull() || face.ShapeType() != TopAbs_FACE) return 0;
    const auto index = modeler_.openingOfFace(e.objectId, TopoDS::Face(face));
    if (!index || (found && *index != found)) return 0;
    found = *index;
  }
  return found;
}

QString MainWindow::elementSummary() const {
  if (const std::size_t opening = selectedOpening()) {
    QString text = tr("開口 %1").arg(opening);
    for (const doc::OpeningRow& r : doc::openingSchedule(modeler_.document()).rows)
      if (r.host == selection_.front() && r.index == opening)
        text = tr("開口 %1（%2  %3 × %4）").arg(opening).arg(r.forStair ? tr("階段が通る所") : QString::fromStdString(r.mark)).arg(r.width, 0, 'f', 0).arg(r.height, 0, 'f', 0);
    return text;
  }
  if (elements_.empty()) return {};
  int faces = 0, edges = 0;
  for (const ElementRef& e : elements_) (e.type == TopAbs_FACE ? faces : edges)++;
  return tr("面 %1 / エッジ %2").arg(faces).arg(edges);
}

// --- document ---------------------------------------------------------------------

void MainWindow::onDocumentChanged() {
  if (frameCheckPanel_) frameCheckPanel_->invalidate();
  if (wallFrameStaleTimer_) wallFrameStaleTimer_->start();  // lane gui2: is a frame made from walls still theirs?
  if (structurePanel_) structurePanel_->invalidate();
  if (overlayPanel_) overlayPanel_->invalidate();  // lane visual1
  static_cast<GuiProgress*>(progress_.get())->finish();
  viewport_->scheduleSync();
  if (refreshPending_) return;
  refreshPending_ = true;
  QTimer::singleShot(0, this, [this] {
    refreshPending_ = false;
    const BusyCursor busy(modeler_.document());  // lane guispeed1
    if (help_) {
      const auto& patches = modeler_.document().settings().constructionOverrides;
      const auto it = patches.find("timber");
      help_->setConstructionOverrides(it == patches.end() ? "{}" : it->second);
    }
    if (modeler_.history().revision() != loggedRevision_) {
      loggedRevision_ = modeler_.history().revision();
      noteActivity(QStringLiteral("edit: %1 (rev %2)")
                       .arg(QString::fromStdString(modeler_.history().undoName()))
                       .arg(loggedRevision_));
    }
    frameFollowed();  // lane guide2
    // docs/90 G-10 (lane modeler-c): a wall edited into a shape that is a wall no longer: said once.
    if (modeler_.editedWallsSerial() != shownEditedWalls_) {
      shownEditedWalls_ = modeler_.editedWallsSerial();
      QStringList names;
      for (const std::string& n : modeler_.lastEditedWalls()) names << QString::fromStdString(n);
      setStatus(tr("%1 は、形を直接変えたので「壁」として扱えなくなりました（長さ・厚さ・壁の種類は変えられず、壁のつながり・室・壁量が読みません）。"
                   "壁のままにするには Ctrl+Z で戻し、プロパティの長さ・厚さ・高さか、壁の端・横・上の面のプッシュ/プルで変えます")
                    .arg(names.join(QStringLiteral("、"))));
    }
    // Lane modeler-c (C1-1): roofs cut by the upper storey were cut again after its walls changed.
    if (modeler_.recutRoofsSerial() != shownRecutRoofs_) {
      shownRecutRoofs_ = modeler_.recutRoofsSerial();
      QStringList names;
      for (const std::string& n : modeler_.lastRecutRoofs()) names << QString::fromStdString(n);
      setStatus(tr("上の階の壁が変わったので、屋根 %1 を上の階の形で切り直しました（同じ Ctrl+Z で一緒に戻ります。"
                   "切り直したくない屋根は、プロパティで外周を直すと、描いたままの屋根になります）")
                    .arg(names.join(QStringLiteral("、"))));
    }
    // A pending AI proposal is based on the model as it was: once the user
    // edits, it is withdrawn (it would be refused anyway, spec 07 §9.2).
    if (hasPendingProposal() && modeler_.history().revision() != proposal_->revision) {
      proposal_->state = "failed";
      proposal_->error = "the model changed before the proposal was applied";
      proposalBar_->hide();
      viewport_->setProposalGhost(TopoDS_Shape());
      setStatus(proposal_->byPerson ? tr("モデルが変更されたためプレビューを取り下げました。もう一度プレビューします")
                                    : tr("モデルが変更されたため AI の提案を取り下げました"));
    }
    // Drop selected ids that no longer exist.
    selection_.erase(std::remove_if(selection_.begin(), selection_.end(),
                                    [this](const doc::ObjectId& id) {
                                      return modeler_.document().find(id) == nullptr;
                                    }),
                     selection_.end());
    // Selected faces / edges of objects that are gone or changed shape or
    // place (push/pull, move, reshape...) are dropped: their highlight
    // would stay drawn where the geometry was (a stale line).
    const std::size_t before = elements_.size();
    elements_.erase(std::remove_if(elements_.begin(), elements_.end(),
                                   [this](const ElementRef& e) {
                                     const auto basis = elementBases_.find(e.objectId);
                                     return modeler_.document().find(e.objectId) == nullptr ||
                                            basis == elementBases_.end() ||
                                            basis->second != elementBasis(e.objectId);
                                   }),
                    elements_.end());
    if (elements_.size() != before) {
      viewport_->syncNow();
      viewport_->setHighlightedElements(elements_);
    }
    viewport_->setSelection(wholeSelection());
    refreshPanels();
    emit fireReviewModelChanged();
    updateTitle();
  });
}

void MainWindow::refreshTags() {
  const QSignalBlocker block(tagList_);
  tagList_->clear();
  const auto& hidden = modeler_.document().settings().hiddenTags;
  for (const std::string& tag : modeler_.tags()) {
    const QString name = QString::fromStdString(tag);
    auto* item = new QListWidgetItem(name == QStringLiteral("Default")       ? tr("標準 (Default)")
                                     : name == QStringLiteral("Annotations") ? tr("注記 (Annotations)")
                                                                             : name);
    item->setData(Qt::UserRole, name);
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    item->setCheckState(hidden.count(tag) ? Qt::Unchecked : Qt::Checked);
    tagList_->addItem(item);
  }
  if (sectionVisibleAction_) {
    const QSignalBlocker blockAction(sectionVisibleAction_);
    const auto& settings = modeler_.document().settings();
    sectionVisibleAction_->setChecked(settings.sectionDisplay.cuts);
    const QSignalBlocker planesBlock(sectionPlanesAction_), fillBlock(sectionFillAction_);
    sectionPlanesAction_->setChecked(settings.sectionDisplay.planes);
    sectionFillAction_->setChecked(settings.sectionDisplay.fill);
    if (!hadSections_ && !settings.sections.empty() && sectionDock_) sectionDock_->show();
    hadSections_ = !settings.sections.empty();
  }
  refreshSectionChip();
}

void MainWindow::refreshPanels() {
  clearSiteFitLight(false);
  if (selectTool_ && active_ == selectTool_.get()) selectTool_->selectionChanged();  // lane uxwalk3
  showBarOptions();
  refreshTags();
  if (materialsPanel_) {
    materialsPanel_->refresh(modeler_.document(), paintTool_->hasMaterial()
                                                      ? std::optional<std::string>(paintTool_->material())
                                                      : std::nullopt);
  }
  panel_->refresh(modeler_, selection_, elementSummary(), selectedOpening());
  if (structurePanel_) structurePanel_->selectionChanged(selection_);  // lane structview1: a beam pressed in 3D tells its result
  if (rightColumn_) rightColumn_->setPicked(panel_->pickedWords());  // lane uilayout1: at the foot of the lists worked through
  // Lane wording2 (U-12, persona_4): the room picked in a plan shows its area (its name alone turned light blue).
  {
    TopoDS_Shape area;
    if (viewport_->planCut() && selection_.size() == 1)
      for (const doc::RoomInfo& room : doc::Modeler::roomsIn(modeler_.document())) {
        if (room.id != selection_.front()) continue;
        const std::vector<gp_Pnt>& outline = room.innerKnown && room.inner.size() >= 3 ? room.inner : room.centre;
        if (outline.size() < 3) break;
        BRepBuilderAPI_MakePolygon polygon;
        for (const gp_Pnt& p : outline) polygon.Add(gp_Pnt(p.X(), p.Y(), room.at.Z() + 5.0));
        polygon.Close();
        if (polygon.IsDone())
          if (BRepBuilderAPI_MakeFace face(polygon.Wire(), true); face.IsDone()) area = face.Shape();
        break;
      }
    if (!area.IsNull() || viewport_->selectedRoomAreaShown()) viewport_->setSelectedRoomArea(area);
  }
  if (fields_) fields_->again();
  showUndoState();
}

void MainWindow::showUndoState() {
  if (!undoAction_ || !redoAction_) return;
  const auto& h = modeler_.history();
  drawingShown_ = active_ && active_->underway();
  if (drawingShown_) {  // lane modeltools1: Ctrl+Z takes back from what is being drawn, also before anything was made
    undoAction_->setEnabled(true);
    undoAction_->setText(tr("元に戻す: 作図の途中"));
    redoAction_->setEnabled(false);
    return;
  }
  undoAction_->setEnabled(h.canUndo());
  redoAction_->setEnabled(h.canRedo());
  undoAction_->setText(h.canUndo() ? tr("元に戻す: %1").arg(stepName(h.undoName()))
                                   : tr("元に戻す"));
  redoAction_->setText(h.canRedo() ? tr("やり直し: %1").arg(stepName(h.redoName()))
                                   : tr("やり直し"));
}

void MainWindow::updateTitle() {
  const QString name = currentPath_.isEmpty() ? tr("無題") : QFileInfo(currentPath_).fileName();
  setWindowTitle(QStringLiteral("%1[*] - SketchBRep").arg(name));
  setWindowModified(!modeler_.history().isClean());
}

void MainWindow::beginTextEntry(const QString& label, const QString& text) {
  userTyping_ = false;
  setMeasurement(label, text);
  userTyping_ = true;  // keep the text while the user edits it
  measurementFresh_ = !measurement_->text().isEmpty();  // ...and the first key typed replaces it
  measurement_->setFocus();
  measurement_->selectAll();
}

bool MainWindow::exportImage(const QString& path) {
  viewport_->hideSnap();
  viewport_->syncNow();
  if (!viewport_->dumpImage(path, true)) {
    reportError(tr("画像を書き出せませんでした: %1").arg(path));
    return false;
  }
  statusBar()->showMessage(tr("画像を書き出しました: %1").arg(path), 5000);
  return true;
}

bool MainWindow::copySelection() {
  // A face of an opening's hole picked stands for the opening (docs/110): Ctrl+V pastes the
  // opening into a wall (docs/126), not the faces.
  if (const std::size_t index = selectedOpening()) {
    if (const auto list = modeler_.openings(selection_.front()))
      for (const auto& o : *list)
        if (o.index == index) {
          copiedOpening_ = PasteTool::CopiedOpening{selection_.front(), o.id, index};
          setStatus(tr("開口 %1 をコピーしました（Ctrl+V で、貼る壁の位置をクリック）").arg(index));
          return true;
        }
  }
  // Faces / edges picked on their own copy just those (CLIP-01), whole
  // objects copy whole: the same targets as Delete.
  const std::vector<doc::DeleteTarget> targets = selectionTargets();
  auto clip = targets.empty() ? Result<doc::Modeler::Clipboard>::failure("Nothing selected")
                              : modeler_.copyToClipboard(targets);
  if (!clip) {
    reportError(tr("コピーする物を選択します"));
    return false;
  }
  clipboard_ = std::move(clip.value());
  copiedOpening_.reset();
  const bool partial = std::any_of(targets.begin(), targets.end(), [](const doc::DeleteTarget& t) { return !t.whole; });
  setStatus(partial ? tr("選んだ面・辺をコピーしました（Ctrl+V で貼り付け）")
                    : tr("%1 個をコピーしました（Ctrl+V で貼り付け）").arg(targets.size()));
  return true;
}

bool MainWindow::cutSelection() {
  // Copy, then the same Delete as the Delete key (CLIP-02): a face cut
  // from a box takes that face only; refused, nothing changes and the
  // clipboard keeps what it had.
  if (selectedOpening()) {
    reportError(tr("開口は切り取れません。移動ツールで動かすか、Ctrl+C でコピーします"));
    return false;
  }
  const std::vector<doc::DeleteTarget> targets = selectionTargets();
  doc::Modeler::Clipboard previous = clipboard_;
  if (!copySelection()) return false;
  const auto outcome = modeler_.deleteSelection(targets);
  if (!outcome) {
    clipboard_ = std::move(previous);
    reportError(tr("切り取れませんでした: %1").arg(userMessage(QString::fromStdString(outcome.error()))));
    return false;
  }
  setSelection({});
  return true;
}

void MainWindow::paste() {
  pasteTool_->setOpening(copiedOpening_);
  if (copiedOpening_) {
    activateTool(ToolId::Paste);
    return;
  }
  if (clipboard_.empty()) {
    reportError(tr("貼り付ける物がありません。先にコピーします"));
    return;
  }
  activateTool(ToolId::Paste);
}

bool MainWindow::pasteInPlace() {
  if (copiedOpening_) {
    reportError(tr("開口は同じ位置には貼れません。Ctrl+V で、貼る壁の位置をクリックします"));
    return false;
  }
  if (clipboard_.empty()) {
    reportError(tr("貼り付ける物がありません。先にコピーします"));
    return false;
  }
  auto ids = modeler_.paste(clipboard_);
  if (!ids) {
    reportError(QString::fromStdString(ids.error()));
    return false;
  }
  setSelection(*ids);
  return true;
}

bool MainWindow::createGrid(const QString& xSpacings, const QString& ySpacings, const gp_Pnt& origin) {
  const auto xs = units::parseSpacingList(xSpacings.toStdString());
  const auto ys = units::parseSpacingList(ySpacings.toStdString());
  if (!xs || !ys) {
    reportError(tr("間隔を解釈できません（例: 3600*3, 2700）"));
    return false;
  }
  auto grid = modeler_.createGridLines(origin, *xs, *ys);
  if (!grid) {
    reportError(QString::fromStdString(grid.error()));
    return false;
  }
  setSelection({grid->grid});
  setStatus(tr("通り芯を作成しました（X %1 本・Y %2 本）。間隔の編集、柱・梁の配置は ツール › 通り芯・レベル か右クリックから")
                .arg(xs->size() + 1)
                .arg(ys->size() + 1));
  return true;
}

void MainWindow::changeSelectedMembersSection() {
  std::vector<doc::ObjectId> members;
  for (const doc::ObjectId& id : selection_) {
    const doc::Object* o = modeler_.document().find(id);
    if (o && std::holds_alternative<doc::LinearMember>(o->recipe.base)) members.push_back(id);
  }
  if (members.empty()) return;
  // The member settings dialog, starting from the first one's section; the
  // member tool's own settings are put back afterwards.
  const MemberTool::Settings kept = memberTool_->settings();
  MemberTool::Settings start = kept;
  start.section = std::get<doc::LinearMember>(modeler_.document().find(members.front())->recipe.base).section;
  memberTool_->setSettings(start);
  const bool taken = showMemberSettingsDialog();
  const geom::Section chosen = memberTool_->settings().section;
  memberTool_->setSettings(kept);
  refreshMemberPanel();
  if (!taken) return;
  doc::Modeler::MemberChange change;
  change.section = chosen;
  modeler_.history().beginGroup("Member Section");
  for (const doc::ObjectId& id : members) {
    const auto changed = (BusyCursor(modeler_.document()), modeler_.changeMember(id, change));
    if (!changed) {
      modeler_.history().abortGroup();
      reportError(tr("断面を変えられませんでした: %1").arg(QString::fromStdString(changed.error())));
      return;
    }
  }
  modeler_.history().endGroup();
  setStatus(tr("%1 本の断面を %2 にしました").arg(members.size()).arg(QString::fromStdString(geom::sectionName(chosen))));
}

void MainWindow::showLevelsEditDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("levelsEditDialog"));
  dialog.setWindowTitle(tr("レベル（GL・FL）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* t = new QTableWidget(0, 2, &dialog);
  t->setObjectName(QStringLiteral("levelsTable"));
  t->setHorizontalHeaderLabels({tr("名前"), tr("高さ（Z）")});
  t->horizontalHeader()->setStretchLastSection(true);
  t->verticalHeader()->hide();
  // Lane persona1b (U-15): the names whole (「木造架構 1 土台天端」 was cut at 175%), every row without scrolling.
  t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  t->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
  auto addRow = [t](const QString& name, double elevation, const QString& id) {
    const int row = t->rowCount();
    t->insertRow(row);
    auto* item = new QTableWidgetItem(name);
    item->setData(Qt::UserRole, id);
    t->setItem(row, 0, item);
    // Lane persona1b (G-11): the height as given (500.4 stays 500.4), the value kept beside the words: a row not changed
    // is taken back as it was, not rounded to what is shown.
    auto* z = new QTableWidgetItem(QString::fromStdString(units::formatLength(elevation, std::abs(elevation - std::round(elevation)) > 1e-9 ? 1 : 0)));
    z->setData(Qt::UserRole, elevation);
    z->setData(Qt::UserRole + 1, z->text());
    t->setItem(row, 1, z);
  };
  // Highest first, as drawn in a section; a start when there are none.
  const auto& levels = modeler_.levels();
  for (auto it = levels.rbegin(); it != levels.rend(); ++it) {
    addRow(QString::fromStdString(it->name), it->elevation, QString::fromStdString(it->id));
  }
  if (levels.empty()) {
    // docs/lanes/uxreview1.md: 1FL 150 left no room for the sill and the floor of a timber frame, which then made a 1FL of
    // its own (two sets of storeys and plans). 550 has room; both are only what the window starts from.
    addRow(QStringLiteral("2FL"), 3450, QString());
    addRow(QStringLiteral("1FL"), 550, QString());
    addRow(QStringLiteral("GL"), 0, QString());
  }
  // docs/lanes/uxreview1.md: every row in sight (GL, the third, was below the edge), up to ten.
  int tall = t->horizontalHeader()->sizeHint().height() + 2 * t->frameWidth() + 2;
  for (int r = 0; r < std::min(t->rowCount(), 10); ++r) tall += t->rowHeight(r);
  t->setMinimumHeight(tall);
  layout->addWidget(t);
  auto* row = new QHBoxLayout;
  auto* add = new QPushButton(tr("レベルを追加"), &dialog);
  add->setObjectName(QStringLiteral("levelsAdd"));
  auto* remove = new QPushButton(tr("選んだレベルを削除"), &dialog);
  connect(add, &QPushButton::clicked, t, [t, addRow] {
    // One storey up from the top row, named after it (2FL -> 3FL).
    double top = 0;
    QString name = QStringLiteral("FL");
    if (t->rowCount() > 0 && t->item(0, 1)) {
      top = units::parseLength(t->item(0, 1)->text().toStdString()).value_or(0) + 3000;
      const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("^(\\d+)(.*)$")).match(t->item(0, 0)->text());
      name = m.hasMatch() ? QString::number(m.captured(1).toInt() + 1) + m.captured(2) : t->item(0, 0)->text() + QStringLiteral("'");
    }
    t->insertRow(0);
    t->setItem(0, 0, new QTableWidgetItem(name));
    t->setItem(0, 1, new QTableWidgetItem(QString::fromStdString(units::formatLength(top, 0))));
    t->setCurrentCell(0, 0);  // lane uxwalk1: the name typed next is the new row's (軒高), not the row's chosen before
    (void)addRow;
  });
  connect(remove, &QPushButton::clicked, t, [t] {
    if (t->currentRow() >= 0) t->removeRow(t->currentRow());
  });
  row->addWidget(add);
  row->addWidget(remove);
  row->addStretch();
  layout->addLayout(row);
  layout->addWidget(new DetailNote(tr("階として数えるのは、名前が「FL」で終わるレベル（1FL・2FL）だけです。"),
                             tr("高さは地面（Z=0）から。単位 m も可。立面では横の一点鎖線で出て、吸着できます。\nツールバーの「平面で描く」でレベルを選ぶと、そのレベルの高さで描けます。\n平屋の時は 2FL の行を削除し、屋根の載る高さは「軒高」「桁上」などの名前にします。"), &dialog));
  dialog.resize(std::max(dialog.sizeHint().width(), 640), dialog.sizeHint().height());
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("レベルを決める"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  std::vector<doc::FloorLevel> next;
  for (int r = 0; r < t->rowCount(); ++r) {
    const QTableWidgetItem* name = t->item(r, 0);
    // Lane persona1b (G-11・G-06): an untouched height is the value it had; a typed one takes full-width digits and m.
    const QTableWidgetItem* zItem = t->item(r, 1);
    std::optional<double> z;
    if (zItem && zItem->data(Qt::UserRole).isValid() && zItem->text() == zItem->data(Qt::UserRole + 1).toString())
      z = zItem->data(Qt::UserRole).toDouble();
    else if (zItem)
      z = lengthFromText(zItem->text());
    if (!name || name->text().trimmed().isEmpty() || !z) {
      reportError(zItem && !zItem->text().trimmed().isEmpty() && !z
                      ? tr("%1 行目の高さ「%2」は数値として読めません（例：3150、3.15m）").arg(r + 1).arg(zItem->text().trimmed())
                      : tr("%1 行目：名前と高さを入力します").arg(r + 1));
      return;
    }
    doc::FloorLevel level{name->data(Qt::UserRole).toString().toStdString(), name->text().trimmed().toStdString(), *z};
    // A4-4: a kept level keeps its basement word and ground part (edited in 地階の判定).
    for (const doc::FloorLevel& old : levels)
      if (!level.id.empty() && old.id == level.id) level.basement = old.basement, level.groundZone = old.groundZone;
    next.push_back(level);
  }
  // Lane persona1b (G-11): nothing changed, nothing done (no step to undo).
  bool same = next.size() == levels.size();
  for (std::size_t i = 0; same && i < next.size(); ++i) {
    const auto old = std::find_if(levels.begin(), levels.end(), [&](const doc::FloorLevel& l) { return l.id == next[i].id; });
    same = !next[i].id.empty() && old != levels.end() && old->name == next[i].name && std::abs(old->elevation - next[i].elevation) < 1e-9;
  }
  if (same) {
    setStatus(tr("レベルは変わっていません"));
    return;
  }
  if (report(modeler_.setLevels(next))) setStatus(tr("レベルを %1 つにしました").arg(next.size()));
}

bool MainWindow::guideToLevel(const doc::ObjectId& guide, const QString& name) {
  const doc::Object* o = modeler_.document().find(guide);
  if (!o || o->kind() != doc::ObjectKind::Guide) return false;
  const auto& line = std::get<doc::GuideLine>(o->recipe.base);
  const gp_Trsf world = modeler_.document().worldTransform(*o);
  if (std::abs(line.direction.Transformed(world).Z()) > 1e-9) {
    reportError(tr("水平なガイド線だけがレベルになります"));
    return false;
  }
  std::vector<doc::FloorLevel> levels = modeler_.levels();
  levels.push_back({std::string(), name.trimmed().toStdString(), line.point.Transformed(world).Z()});
  // One step: the level made and the guide it came from taken away.
  modeler_.history().beginGroup("Guide to Level");
  if (!report(modeler_.setLevels(levels)) || !report(modeler_.remove({guide}))) {
    modeler_.history().abortGroup();
    return false;
  }
  modeler_.history().endGroup();
  setStatus(tr("レベル「%1」を作りました（高さ %2）")
                .arg(name.trimmed(), QString::fromStdString(units::formatLength(levels.back().elevation, 0))));
  return true;
}

std::vector<MainWindow::WorkPlaneChoice> MainWindow::workPlaneChoices() const {
  std::vector<WorkPlaneChoice> out;
  const auto locked = viewport_->lockedView();
  if (!locked) return out;
  if (*locked == Viewport::StandardView::Top) {
    // A plan: the levels (docs/45).
    for (const doc::FloorLevel& l : modeler_.levels()) out.push_back({QString::fromStdString(l.name), l.elevation});
    return out;
  }
  // An elevation along y (front / back) takes grid lines running along x,
  // and the other way round; a line askew to the view is no plane of it.
  const bool alongX = *locked == Viewport::StandardView::Front || *locked == Viewport::StandardView::Back;
  const doc::Document& d = modeler_.document();
  for (const doc::Object& o : d.objects()) {
    if (o.kind() != doc::ObjectKind::Guide || o.layer != "Grid" || !d.isVisible(o.id)) continue;
    const auto& line = std::get<doc::GuideLine>(o.recipe.base);
    const gp_Trsf world = d.worldTransform(o);
    const gp_Dir dir = line.direction.Transformed(world);
    if (!dir.IsParallel(alongX ? gp::DX() : gp::DY(), 1e-9)) continue;
    const gp_Pnt p = line.point.Transformed(world);
    out.push_back({QString::fromStdString(o.name), alongX ? p.Y() : p.X()});
  }
  std::sort(out.begin(), out.end(), [](const WorkPlaneChoice& a, const WorkPlaneChoice& b) { return a.offset < b.offset; });
  return out;
}

std::optional<doc::ObjectId> MainWindow::selectedGrid() const {
  if (selection_.size() != 1) return std::nullopt;
  const doc::Object* o = modeler_.document().find(selection_.front());
  for (int up = 0; o && up < 2; ++up, o = o->parent.empty() ? nullptr : modeler_.document().find(o->parent)) {
    if (modeler_.gridSpec(o->id)) return o->id;
  }
  return std::nullopt;
}

void MainWindow::showGridEditDialog(const doc::ObjectId& gridId) {
  const doc::GridSpec* current = modeler_.gridSpec(gridId);
  if (!current) return;
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("gridEditDialog"));
  dialog.setWindowTitle(tr("通り芯の編集"));
  auto* layout = new QVBoxLayout(&dialog);
  // One table per direction: name, and the spacing from the line before
  // (the first row: its place from the grid's origin). Ids ride on the
  // names, so renamed or moved lines stay the same lines (pins kept).
  auto table = [&](const QString& title, const QString& objectName, std::vector<doc::GridAxis> axes) {
    std::sort(axes.begin(), axes.end(), [](const doc::GridAxis& a, const doc::GridAxis& b) { return a.offset < b.offset; });
    layout->addWidget(new QLabel(title, &dialog));
    auto* t = new QTableWidget(static_cast<int>(axes.size()), 2, &dialog);
    t->setObjectName(objectName);
    t->setHorizontalHeaderLabels({tr("名前"), tr("間隔（前の通りから）")});
    t->horizontalHeader()->setStretchLastSection(true);
    t->verticalHeader()->hide();
    for (std::size_t i = 0; i < axes.size(); ++i) {
      auto* name = new QTableWidgetItem(QString::fromStdString(axes[i].name));
      name->setData(Qt::UserRole, QString::fromStdString(axes[i].id));
      t->setItem(static_cast<int>(i), 0, name);
      const double value = i == 0 ? axes[i].offset : axes[i].offset - axes[i - 1].offset;
      t->setItem(static_cast<int>(i), 1, new QTableWidgetItem(QString::fromStdString(units::formatLength(value, 0))));
    }
    auto* buttons = new QHBoxLayout;
    auto* add = new QPushButton(tr("通りを追加"), &dialog);
    add->setObjectName(objectName + QStringLiteral("Add"));
    auto* remove = new QPushButton(tr("選んだ通りを削除"), &dialog);
    remove->setObjectName(objectName + QStringLiteral("Remove"));
    connect(add, &QPushButton::clicked, t, [t] {
      const int row = t->rowCount();
      t->insertRow(row);
      // A name not taken yet, after the last one's pattern (X3 -> X4).
      QString last = row > 0 && t->item(row - 1, 0) ? t->item(row - 1, 0)->text() : QStringLiteral("X0");
      QRegularExpressionMatch m = QRegularExpression(QStringLiteral("^(.*?)(\\d+)$")).match(last);
      const QString name = m.hasMatch() ? m.captured(1) + QString::number(m.captured(2).toInt() + 1) : last + QStringLiteral("'");
      t->setItem(row, 0, new QTableWidgetItem(name));
      const QString spacing = row > 1 && t->item(row - 1, 1) ? t->item(row - 1, 1)->text() : QStringLiteral("3600");
      t->setItem(row, 1, new QTableWidgetItem(row == 0 ? QStringLiteral("0") : spacing));
    });
    connect(remove, &QPushButton::clicked, t, [t] {
      if (t->currentRow() >= 0) t->removeRow(t->currentRow());
    });
    buttons->addWidget(add);
    buttons->addWidget(remove);
    buttons->addStretch();
    layout->addWidget(t);
    layout->addLayout(buttons);
    return t;
  };
  QTableWidget* xTable = table(tr("X 方向に並ぶ通り（Y 方向に伸びる線）"), QStringLiteral("gridXTable"), current->x);
  QTableWidget* yTable = table(tr("Y 方向に並ぶ通り（X 方向に伸びる線）"), QStringLiteral("gridYTable"), current->y);
  layout->addWidget(new QLabel(tr("間隔は前の通りから（1 行目は通り芯の原点からの位置）。単位 m も可。\n"
                                  "通り芯に乗せた柱・梁は一緒に動きます"),
                               &dialog));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("通り芯を直す"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  doc::GridSpec next = *modeler_.gridSpec(gridId);
  auto read = [&](QTableWidget* t, std::vector<doc::GridAxis>& out) -> bool {
    out.clear();
    double at = 0.0;
    for (int row = 0; row < t->rowCount(); ++row) {
      const QTableWidgetItem* name = t->item(row, 0);
      const QTableWidgetItem* value = t->item(row, 1);
      const auto length = value ? lengthFromText(value->text()) : std::nullopt;
      if (!name || name->text().trimmed().isEmpty() || !length || (row > 0 && *length <= 0)) {
        reportError(tr("%1 行目：名前と、正の間隔を入力します").arg(row + 1));
        return false;
      }
      at = row == 0 ? *length : at + *length;
      doc::GridAxis axis;
      axis.id = name->data(Qt::UserRole).toString().toStdString();
      if (axis.id.empty()) axis.id = "a" + std::to_string(next.nextId++);
      axis.name = name->text().trimmed().toStdString();
      axis.offset = at;
      out.push_back(axis);
    }
    return true;
  };
  if (!read(xTable, next.x) || !read(yTable, next.y)) return;
  if (report(modeler_.setGrid(gridId, next))) setStatus(tr("通り芯を変更しました"));
}

void MainWindow::showGridMembersDialog(const doc::ObjectId& gridId) {
  if (!modeler_.gridSpec(gridId)) return;
  MemberTool::Settings column = memberTool_->settingsFor("column");
  MemberTool::Settings beam = memberTool_->settingsFor("beam");
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("gridMembersDialog"));
  dialog.setWindowTitle(tr("通り芯に柱・梁を配置"));
  auto* form = new QFormLayout(&dialog);
  auto* columns = new QCheckBox(tr("柱：%1").arg(QString::fromStdString(geom::sectionName(column.section))), &dialog);
  columns->setObjectName(QStringLiteral("gridColumns"));
  columns->setChecked(true);
  auto* xBeams = new QCheckBox(tr("X 通りの梁（Y 方向に架ける）"), &dialog);
  xBeams->setObjectName(QStringLiteral("gridXBeams"));
  xBeams->setChecked(true);
  auto* yBeams = new QCheckBox(tr("Y 通りの梁（X 方向に架ける）"), &dialog);
  yBeams->setObjectName(QStringLiteral("gridYBeams"));
  yBeams->setChecked(true);
  form->addRow(columns);
  form->addRow(xBeams);
  form->addRow(yBeams);
  auto* beamLabel = new QLabel(tr("梁：%1").arg(QString::fromStdString(geom::sectionName(beam.section))), &dialog);
  beamLabel->setObjectName(QStringLiteral("gridBeamSection"));
  form->addRow(beamLabel);
  // The sections chosen here are the member tool's column / beam entries
  // (the member panel's 柱 / 梁): changed here, they stay for next time.
  auto editEntry = [this](const std::string& entry) {
    const std::string was = memberTool_->entry();
    memberTool_->useEntry(entry);
    const bool taken = showMemberSettingsDialog();
    const MemberTool::Settings now = memberTool_->settings();
    memberTool_->useEntry(was);
    refreshMemberPanel();
    return taken ? std::optional<MemberTool::Settings>(now) : std::nullopt;
  };
  auto* sections = new QHBoxLayout;
  auto* columnSection = new QPushButton(tr("柱の断面を変更..."), &dialog);
  columnSection->setObjectName(QStringLiteral("gridColumnSectionButton"));
  auto* beamSection = new QPushButton(tr("梁の断面を変更..."), &dialog);
  beamSection->setObjectName(QStringLiteral("gridBeamSectionButton"));
  connect(columnSection, &QPushButton::clicked, &dialog, [&, editEntry] {
    if (const auto s = editEntry("column")) {
      column = *s;
      columns->setText(tr("柱：%1").arg(QString::fromStdString(geom::sectionName(column.section))));
    }
  });
  connect(beamSection, &QPushButton::clicked, &dialog, [&, editEntry] {
    if (const auto s = editEntry("beam")) {
      beam = *s;
      beamLabel->setText(tr("梁：%1").arg(QString::fromStdString(geom::sectionName(beam.section))));
    }
  });
  sections->addWidget(columnSection);
  sections->addWidget(beamSection);
  sections->addStretch();
  form->addRow(sections);
  auto* base = new QLineEdit(QStringLiteral("0"), &dialog);
  base->setObjectName(QStringLiteral("gridBase"));
  auto* height = new QLineEdit(QString::fromStdString(units::formatLength(column.columnHeight, 0)), &dialog);
  height->setObjectName(QStringLiteral("gridHeight"));
  // Levels (docs/45): between two of them, the members then follow them.
  auto* baseLevel = new QComboBox(&dialog);
  baseLevel->setObjectName(QStringLiteral("gridBaseLevel"));
  auto* topLevel = new QComboBox(&dialog);
  topLevel->setObjectName(QStringLiteral("gridTopLevel"));
  baseLevel->addItem(tr("（数値で指定）"), QString());
  topLevel->addItem(tr("（数値で指定）"), QString());
  for (const doc::FloorLevel& l : modeler_.levels()) {
    const QString text = QStringLiteral("%1（%2）").arg(QString::fromStdString(l.name),
                                                       QString::fromStdString(units::formatLength(l.elevation, 0)));
    baseLevel->addItem(text, QString::fromStdString(l.id));
    topLevel->addItem(text, QString::fromStdString(l.id));
  }
  if (modeler_.levels().size() >= 2) {
    // The lowest storey by default: the second level up (1FL over GL), and the next.
    const int count = static_cast<int>(modeler_.levels().size());
    baseLevel->setCurrentIndex(count >= 3 ? 2 : 1);
    topLevel->setCurrentIndex(count >= 3 ? 3 : 2);
  }
  auto levelled = [baseLevel, base, height] {
    const bool on = !baseLevel->currentData().toString().isEmpty();
    base->setEnabled(!on);
    height->setEnabled(!on);
  };
  connect(baseLevel, &QComboBox::currentIndexChanged, &dialog, levelled);
  levelled();
  if (!modeler_.levels().empty()) {
    form->addRow(tr("柱の下端のレベル"), baseLevel);
    form->addRow(tr("柱の上端のレベル（梁はここ）"), topLevel);
  }
  form->addRow(tr("柱の下端（通り芯の面から）"), base);
  form->addRow(tr("柱の高さ（梁はその上に置く）"), height);
  form->addRow(new QLabel(tr("断面・基準は部材パネルの「柱」「梁」の設定を使います。\n"
                             "置いた柱・梁は通り芯に付いていて、通り芯を直すと一緒に動きます"),
                          &dialog));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("柱・梁を置く"));
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  const auto b = units::parseLength(base->text().toStdString());
  const auto h = units::parseLength(height->text().toStdString());
  if (!b || !h || *h <= 0) {
    reportError(tr("高さは正の長さで入力します"));
    return;
  }
  auto spec = [](const MemberTool::Settings& s) {
    doc::Modeler::MemberSpec m;
    m.section = s.section;
    m.anchor = s.anchor;
    m.roll = s.roll * M_PI / 180.0;
    m.role = s.role;
    m.materialClass = s.materialClass;
    if (m.materialClass.empty() && !m.section.catalog.empty()) m.materialClass = "steel";
    return m;
  };
  doc::Modeler::GridMemberOptions options;
  options.base = *b;
  options.height = *h;
  options.baseLevel = baseLevel->currentData().toString().toStdString();
  options.topLevel = topLevel->currentData().toString().toStdString();
  if (options.baseLevel.empty() != options.topLevel.empty()) {
    reportError(tr("レベルで指定する時は、下端と上端の両方を選びます"));
    return;
  }
  if (columns->isChecked()) options.columns = spec(column);
  if (xBeams->isChecked()) options.xBeams = spec(beam);
  if (yBeams->isChecked()) options.yBeams = spec(beam);
  const auto made = modeler_.placeMembersOnGrid(gridId, options);
  if (!made) {
    reportError(QString::fromStdString(made.error()));
    return;
  }
  QString text = tr("柱 %1 本・梁 %2 本を配置しました").arg(made->columns.size()).arg(made->beams.size());
  if (made->skipped) text += tr("（すでにある %1 本は飛ばしました）").arg(made->skipped);
  setStatus(text);
}

void MainWindow::showGridDialog() {
  QDialog dialog(this);
  dialog.setWindowTitle(tr("通り芯を作成"));
  auto* form = new QFormLayout(&dialog);
  auto* xEdit = new QLineEdit(QStringLiteral("3600*3"), &dialog);
  auto* yEdit = new QLineEdit(QStringLiteral("3600*2"), &dialog);
  xEdit->setPlaceholderText(tr("例: 3600*3, 2700"));
  form->addRow(tr("X 方向の間隔 (mm)"), xEdit);
  form->addRow(tr("Y 方向の間隔 (mm)"), yEdit);
  // Lane guidefix1 (不具合 13): where X1 / Y1 cross, so the site need not be moved to the grid afterwards.
  auto* originX = new QLineEdit(QStringLiteral("0"), &dialog);
  originX->setObjectName(QStringLiteral("gridOriginX"));
  auto* originY = new QLineEdit(QStringLiteral("0"), &dialog);
  originY->setObjectName(QStringLiteral("gridOriginY"));
  form->addRow(tr("X1 の位置 X (mm)"), originX);
  form->addRow(tr("Y1 の位置 Y (mm)"), originY);
  form->addRow(new QLabel(tr("X1・Y1 の交点から並べます（0, 0 はモデルの原点）。「910*8」で 910 が 8 つ（木造の半間）。単位 m も可"), &dialog));
  // Lane blankwalk5: with a site, where the house stands on it: the distances one thinks in, and the room left on the far sides
  // (they were worked out by hand from the model's zero).
  if (const auto& site = modeler_.document().settings().siteBoundary)
    if (const auto outline = modeler_.document().siteBoundaryGeometry(site->outline)) {
      double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
      for (const gp_Pnt& p : outline->vertices) x0 = std::min(x0, p.X()), y0 = std::min(y0, p.Y()), x1 = std::max(x1, p.X()), y1 = std::max(y1, p.Y());
      auto* left = new QLineEdit(&dialog);
      left->setObjectName(QStringLiteral("gridFromSiteLeft"));
      left->setPlaceholderText(tr("例：2500（入れると上の X が決まる）"));
      auto* below = new QLineEdit(&dialog);
      below->setObjectName(QStringLiteral("gridFromSiteBottom"));
      below->setPlaceholderText(tr("例：3000（入れると上の Y が決まる）"));
      auto* words = new QLabel(&dialog);
      words->setObjectName(QStringLiteral("gridOnSite"));
      words->setWordWrap(true);
      form->addRow(tr("敷地の左の端から X1 まで (mm)"), left);
      form->addRow(tr("敷地の下の端から Y1 まで (mm)"), below);
      form->addRow(words);
      const auto total = [](const QLineEdit* edit) {
        const auto all = units::parseSpacingList(edit->text().toStdString());
        return all ? std::accumulate(all->begin(), all->end(), 0.0) : std::nan("");
      };
      const auto tell = [=] {
        const auto x = units::parseLength(originX->text().toStdString()), y = units::parseLength(originY->text().toStdString());
        const double w = total(xEdit), h = total(yEdit);
        if (!x || !y || std::isnan(w) || std::isnan(h)) return words->setText(QString());
        const double l = *x - x0, r = x1 - *x - w, b = *y - y0, t = y1 - *y - h;
        const auto mm = [](double v) { return QString::number(v, 'f', 0); };
        words->setText(tr("敷地の端まで：左 %1・右 %2・下 %3・上 %4 mm%5").arg(mm(l), mm(r), mm(b), mm(t), std::min({l, r, b, t}) < 0 ? tr("　<b>敷地からはみ出します</b>") : QString()));
      };
      const auto follow = [](QLineEdit* from, QLineEdit* to, double base) {
        connect(from, &QLineEdit::textEdited, to, [from, to, base] {
          if (const auto v = units::parseLength(from->text().toStdString())) to->setText(QString::number(base + *v, 'f', 0));
        });
        connect(to, &QLineEdit::textEdited, from, [from, to, base] {
          if (const auto v = units::parseLength(to->text().toStdString())) from->setText(QString::number(*v - base, 'f', 0));
        });
      };
      follow(left, originX, x0);
      follow(below, originY, y0);
      for (QLineEdit* edit : {xEdit, yEdit, originX, originY}) connect(edit, &QLineEdit::textChanged, words, tell);
      tell();
    }
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("通り芯を作る"));
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  dialog.setObjectName(QStringLiteral("gridDialog"));
  xEdit->setObjectName(QStringLiteral("gridSpacingX"));
  yEdit->setObjectName(QStringLiteral("gridSpacingY"));
  if (dialog.exec() != QDialog::Accepted) return;
  const auto x = units::parseLength(originX->text().toStdString()), y = units::parseLength(originY->text().toStdString());
  if (!x || !y) {
    reportError(tr("X1・Y1 の位置を解釈できません（例: 2000、-910）"));
    return;
  }
  createGrid(xEdit->text(), yEdit->text(), gp_Pnt(*x, *y, 0));
}

void MainWindow::showWallSettingsDialog() {
  QDialog dialog(this);
  dialog.setWindowTitle(tr("壁の設定"));
  auto* form = new QFormLayout(&dialog);
  const WallTool::Settings current = wallTool_->settings();
  auto* thickness = new QLineEdit(QString::fromStdString(units::formatLength(current.thickness, 0)), &dialog);
  auto* height = new QLineEdit(QString::fromStdString(units::formatLength(current.height, 0)), &dialog);
  auto* justification = new QComboBox(&dialog);
  justification->addItems({tr("線の左に寄せる"), tr("線を中心にする"), tr("線の右に寄せる")});
  justification->setCurrentIndex(current.justification + 1);
  auto* type = new QComboBox(&dialog);
  type->addItem(tr("厚さ指定（下の厚さ・基準線）"), QString());
  for (const auto& t : construction::wallTypes())
    type->addItem(QString::fromStdString(t.name), QString::fromStdString(t.id));
  type->setCurrentIndex(std::max(0, type->findData(QString::fromStdString(current.type))));
  auto* core = new QComboBox(&dialog);
  core->addItems({QStringLiteral("105"), QStringLiteral("120")});
  core->setCurrentIndex(current.core > 112 ? 1 : 0);
  auto* outside = new QComboBox(&dialog);
  outside->addItems({tr("進む向きの左"), tr("進む向きの右")});
  outside->setCurrentIndex(current.outsideRight ? 1 : 0);
  auto* mitre = new QCheckBox(tr("2 枚の壁が合う角を留め（対角線）にする"), &dialog);
  mitre->setObjectName(QStringLiteral("wallSettingsMitre"));
  mitre->setChecked(current.mitre);
  mitre->setToolTip(tr("外すと、片方の壁が通り、もう片方が突き付く角になります（ツール > 壁（間取り・角の留め）で後から変えられます）"));
  auto syncEnabled = [type, core, outside, thickness, justification] {
    const bool typed = !type->currentData().toString().isEmpty();
    core->setEnabled(typed);
    outside->setEnabled(typed);
    thickness->setEnabled(!typed);
    justification->setEnabled(!typed);
  };
  connect(type, &QComboBox::currentIndexChanged, &dialog, syncEnabled);
  syncEnabled();
  form->addRow(tr("仕様"), type);
  form->addRow(tr("柱の幅"), core);
  form->addRow(tr("外側"), outside);
  form->addRow(tr("厚さ"), thickness);
  // Lane guifix4 (hands-on 2-1): the top on the level just above, the height only where there is none.
  auto* topToLevel = new QCheckBox(tr("上端をすぐ上のレベルに付ける（上のレベルが無い時は下の高さ）"), &dialog);
  topToLevel->setObjectName(QStringLiteral("wallSettingsTopToLevel"));
  topToLevel->setChecked(current.topToNextLevel);
  topToLevel->setToolTip(tr("1FL の平面で描くと 2FL まで、2FL では軒（上のレベル）まで。レベルの高さを変えると壁も伸び縮みします"));
  form->addRow(tr("上端"), topToLevel);
  form->addRow(tr("高さ"), height);
  form->addRow(tr("基準線"), justification);
  form->addRow(tr("角"), mitre);
  form->addRow(new QLabel(tr("進む向きに見て左右。単位 m も可"), &dialog));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  const auto t = units::parseLength(thickness->text().toStdString());
  const auto h = units::parseLength(height->text().toStdString());
  if (!t || !h || *t <= 0 || *h <= 0) {
    reportError(tr("厚さと高さは正の長さで入力します"));
    return;
  }
  WallTool::Settings next{*t, *h, justification->currentIndex() - 1};
  next.type = type->currentData().toString().toStdString();
  next.core = core->currentIndex() == 1 ? 120.0 : 105.0;
  next.outsideRight = outside->currentIndex() == 1;
  next.mitre = mitre->isChecked();
  next.topToNextLevel = topToLevel->isChecked();
  wallTool_->setSettings(next);
  if (auto* bar = findChild<QComboBox*>(QStringLiteral("architectureWallType")))
    bar->setCurrentIndex(std::max(0, bar->findData(QString::fromStdString(next.type))));
  if (auto* flip = findChild<QToolButton*>(QStringLiteral("architectureWallFlip"))) {
    const QSignalBlocker block(flip);
    flip->setChecked(next.outsideRight);
    flip->setEnabled(!next.type.empty());
  }
  setStatus(wallTool_->settingsText());
}

void MainWindow::startMember(const std::string& entry) {
  if (entry == "sill") {
    // Draw sills on the sill-top level when the model has one (the timber recipe names it
    // "<frame> 土台天端"); otherwise on the current work plane, and say so.
    const doc::FloorLevel* sillTop = nullptr;
    for (const auto& l : modeler_.levels())
      if (QString::fromStdString(l.name).endsWith(QStringLiteral("土台天端")) && (!sillTop || l.elevation < sillTop->elevation))
        sillTop = &l;
    viewport_->lockView(Viewport::StandardView::Top);
    viewport_->setProjectSnaps(true);
    if (sillTop) {
      viewport_->setPlanCut(sillTop->elevation + 1);  // just above: the floor over the sills is hidden
      viewport_->setWorkOffset(sillTop->elevation, QString::fromStdString(sillTop->name));
    }
    memberTool_->useEntry(entry);
    activateTool(ToolId::Member);
    refreshMemberPanel();
    setStatus(sillTop ? tr("土台天端（%1）の平面で、土台の始点と終点をクリック（通り芯の交点に吸着）  %2")
                            .arg(QString::fromStdString(units::formatLength(sillTop->elevation, 0)), memberTool_->settingsText())
                      : tr("土台天端のレベルがないため、作業面の高さ %1 に引きます。レベルは「レベル（GL・FL）を編集...」で作れます  %2")
                            .arg(QString::fromStdString(units::formatLength(viewport_->workOffset(), 0)), memberTool_->settingsText()));
    return;
  }
  memberTool_->useEntry(entry);
  activateTool(ToolId::Member);
  setStatus(memberTool_->settingsText());
  refreshMemberPanel();
}

void MainWindow::showTakeOffDialog() {
  TakeOffDialog dialog(modeler_.document(), this);
  dialog.exec();
}

void MainWindow::showWallQuantityDialog() {
  if (!wallQuantityAhead(this, modeler_.document())) return;  // lane guispeed1
  WallQuantityDialog dialog(this);
  dialog.exec();
}

void MainWindow::showWallBaysDialog() {
  if (auto* current = findChild<WallBaysDialog*>()) { current->show(); current->raise(); return; }
  auto* dialog = new WallBaysDialog(this);
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->show();
}

void MainWindow::showFoundationSupportsDialog() {
  if(auto* current=findChild<FoundationSupportsDialog*>()) {current->show();current->raise();return;}
  auto* dialog=new FoundationSupportsDialog(this);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->show();
}

void MainWindow::showStructureDiagnostics() {
  if (!structurePanel_) structurePanel_ = new StructureDiagnosticsPanel(this);
  structurePanel_->showMembers(false);
  rightColumn_->add(structurePanel_, tr("点検"), 40, RightColumn::Role::Check);  // lane uilayout1 (案 4)
  rightColumn_->open(structurePanel_);
  structurePanel_->refresh();
}

// Lane structview1 (docs/lanes/structurecalc.md): the 許容応力度計算's result of each beam in colour over the model, in the same panel.
void MainWindow::showMemberResults() {
  if (!structurePanel_) structurePanel_ = new StructureDiagnosticsPanel(this);
  rightColumn_->add(structurePanel_, tr("点検"), 40, RightColumn::Role::Check);
  structurePanel_->showMembers(true);
  rightColumn_->open(structurePanel_);
}

void MainWindow::showMemberSteps() {
  showMemberResults();
  structurePanel_->members().showSteps();
}

// Lane visual1 (docs/lanes/visual1.md): the margins and the stages' rows in colour over the model.
void MainWindow::showOverlayPanel() {
  if (!overlayPanel_) overlayPanel_ = new OverlayPanel(this);
  rightColumn_->add(overlayPanel_, tr("点検"), 40, RightColumn::Role::Check);
  rightColumn_->open(overlayPanel_);
  overlayPanel_->refresh();
}

void MainWindow::showFrameCheckPanel() {
  if (!frameCheckPanel_) frameCheckPanel_ = new FrameCheckPanel(this);
  rightColumn_->add(frameCheckPanel_, tr("点検"), 40, RightColumn::Role::Check);
  rightColumn_->open(frameCheckPanel_);
  frameCheckPanel_->invalidate();
}

void MainWindow::showMemberPanel() {
  if (!memberPanel_) {
    // A floating panel (a window of its own, like the section toolbox): a
    // widget inside the native 3D view would be drawn over.
    auto* dock = new PanelDock(tr("部材"), this);
    memberPanel_ = dock;
    dock->setObjectName(QStringLiteral("memberPanel"));
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    dock->setAllowedAreas(Qt::NoDockWidgetArea);  // never takes room from the view
    auto* content = new QWidget(dock);
    auto* layout = new QVBoxLayout(content);
    layout->setContentsMargins(8, 6, 8, 8);
    auto* entries = new QHBoxLayout;
    entries->setSpacing(4);
    const std::pair<QString, std::string> list[] = {
        {tr("汎用"), ""}, {tr("鋼材"), "steel"}, {tr("柱"), "column"}, {tr("梁"), "beam"}};
    for (const auto& [label, entry] : list) {
      auto* button = new QToolButton(content);
      button->setText(label);
      button->setCheckable(true);
      button->setAutoExclusive(true);
      button->setFocusPolicy(Qt::NoFocus);  // typed lengths keep going to the view
      button->setObjectName(QStringLiteral("memberPanelEntry_") +
                            (entry.empty() ? QStringLiteral("plain") : QString::fromStdString(entry)));
      button->setProperty("entry", QString::fromStdString(entry));
      connect(button, &QToolButton::clicked, this, [this, entry = entry] { startMember(entry); });
      entries->addWidget(button);
    }
    layout->addLayout(entries);
    memberSummary_ = new QLabel(content);
    memberSummary_->setObjectName(QStringLiteral("memberPanelSummary"));
    memberSummary_->setTextFormat(Qt::PlainText);
    layout->addWidget(memberSummary_);
    auto* settings = new QPushButton(tr("断面・基準の設定..."), content);
    settings->setObjectName(QStringLiteral("memberPanelSettings"));
    settings->setFocusPolicy(Qt::NoFocus);
    connect(settings, &QPushButton::clicked, this, [this] {
      showMemberSettingsDialog();
      viewport_->setFocus();
    });
    layout->addWidget(settings);
    dock->setWidget(content);
    addDockWidget(Qt::TopDockWidgetArea, dock);
    dock->setFloating(true);
    const auto geometry = QSettings().value("member/panelGeometry").toByteArray();
    if (geometry.isEmpty() || !dock->restoreGeometry(geometry)) dock->move(viewport_->mapToGlobal(QPoint(12, 12)));
  }
  refreshMemberPanel();
  memberPanel_->show();
  memberPanel_->raise();
}

void MainWindow::refreshMemberPanel() {
  if (!memberPanel_) return;
  const MemberTool::Settings& s = memberTool_->settings();
  const QString entry = QString::fromStdString(memberTool_->entry());
  for (auto* button : memberPanel_->findChildren<QToolButton*>())
    if (button->property("entry").isValid()) button->setChecked(button->property("entry").toString() == entry);
  static const char* across[] = {"右", "中心", "左"};
  static const char* up[] = {"下端", "芯", "上端"};
  QString anchor = QString::fromUtf8(up[s.anchor.up + 1]);
  if (s.anchor.across != 0) anchor += QStringLiteral("・") + QString::fromUtf8(across[s.anchor.across + 1]);
  const QString material = s.materialClass == "timber" ? tr("木")
                           : s.materialClass == "steel" ? tr("鋼")
                           : s.materialClass == "rc"    ? tr("RC")
                                                        : tr("未設定");
  const QString role = s.role == "column" ? tr("柱")
                       : s.role == "beam" ? tr("梁")
                       : s.role == "brace" ? tr("筋かい")
                                           : tr("なし");
  QStringList lines;
  lines << tr("断面：%1").arg(QString::fromStdString(geom::sectionName(s.section)));
  lines << tr("材料：%1　用途：%2").arg(material, role);
  lines << tr("基準：%1　回転：%2°").arg(anchor, QString::number(s.roll));
  lines << (s.role == "column"
                ? tr("脚部をクリック → Enter で高さ %1").arg(QString::fromStdString(units::formatLength(s.columnHeight, 0)))
                : tr("2点をクリック（長さは数値でも入力可）"));
  memberSummary_->setText(lines.join(QLatin1Char('\n')));
  memberPanel_->adjustSize();
}

bool MainWindow::showMemberSettingsDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("memberSettingsDialog"));
  dialog.setWindowTitle(tr("部材の設定"));
  auto* form = new QFormLayout(&dialog);
  const MemberTool::Settings current = memberTool_->settings();
  // The section: a family, then a size found by typing part of its name.
  auto* family = new QComboBox(&dialog);
  family->setObjectName(QStringLiteral("memberFamily"));
  family->addItem(tr("長方形（木・RC）"), QStringLiteral("rectangle"));
  family->addItem(tr("円形（RC丸柱など）"), QStringLiteral("circle"));
  QStringList families;
  for (const geom::CatalogSection& c : geom::sectionCatalog()) {
    if (!families.contains(QString::fromStdString(c.family))) families << QString::fromStdString(c.family);
  }
  const std::pair<QString, QString> familyNames[] = {
      {QStringLiteral("H"), tr("H形鋼")},       {QStringLiteral("I"), tr("I形鋼")},
      {QStringLiteral("BOX"), tr("角形鋼管")},  {QStringLiteral("PIPE"), tr("鋼管")},
      {QStringLiteral("ANGLE"), tr("山形鋼")},  {QStringLiteral("CHANNEL"), tr("溝形鋼")},
      {QStringLiteral("C"), tr("リップ溝形鋼")}, {QStringLiteral("CT"), tr("CT形鋼")},
      {QStringLiteral("FB"), tr("平鋼")},       {QStringLiteral("SB"), tr("角鋼")},
      {QStringLiteral("RB"), tr("丸鋼")},       {QStringLiteral("HB"), tr("六角鋼")}};
  for (const auto& [key, label] : familyNames) {
    if (families.removeAll(key)) family->addItem(label + QStringLiteral(" (") + key + QStringLiteral(")"), key);
  }
  for (const QString& rest : families) family->addItem(rest, rest);
  auto* search = new QLineEdit(&dialog);
  search->setObjectName(QStringLiteral("memberSearch"));
  search->setPlaceholderText(tr("サイズを検索（例 400x200、BCP-350）"));
  auto* sizes = new QListWidget(&dialog);
  sizes->setObjectName(QStringLiteral("memberSizes"));
  sizes->setMinimumHeight(160);
  auto length = [&](double v) { return new QLineEdit(QString::fromStdString(units::formatLength(v, 0)), &dialog); };
  const bool own = current.section.kind == geom::Section::Kind::Rectangle || current.section.kind == geom::Section::Kind::Circle;
  auto* width = length(own ? current.section.width : 105);
  auto* depth = length(current.section.kind == geom::Section::Kind::Rectangle ? current.section.depth : 105);
  auto* diameter = length(current.section.kind == geom::Section::Kind::Circle ? current.section.width : 600);
  width->setObjectName(QStringLiteral("memberWidth"));
  depth->setObjectName(QStringLiteral("memberDepth"));
  diameter->setObjectName(QStringLiteral("memberDiameter"));
  auto fill = [=] {
    const QString key = family->currentData().toString();
    const bool catalog = key != QStringLiteral("rectangle") && key != QStringLiteral("circle");
    width->setEnabled(key == QStringLiteral("rectangle"));
    depth->setEnabled(key == QStringLiteral("rectangle"));
    diameter->setEnabled(key == QStringLiteral("circle"));
    search->setEnabled(catalog);
    sizes->setEnabled(catalog);
    const QString previous = sizes->currentItem() ? sizes->currentItem()->data(Qt::UserRole).toString() : QString();
    sizes->clear();
    if (!catalog) return;
    const std::string text = search->text().trimmed().toStdString();
    for (const geom::CatalogSection& c : geom::sectionCatalog()) {
      if (QString::fromStdString(c.family) != key) continue;
      if (!text.empty() && c.name.find(text) == std::string::npos && c.id.find(text) == std::string::npos) continue;
      auto* item = new QListWidgetItem(QString::fromStdString(c.name), sizes);
      item->setData(Qt::UserRole, QString::fromStdString(c.id));
      item->setToolTip(QString::fromStdString(c.id + "  " + c.standard + " " + c.subtype));
      if (item->data(Qt::UserRole).toString() == previous) sizes->setCurrentItem(item);
    }
    if (!sizes->currentItem() && sizes->count() > 0) sizes->setCurrentRow(0);
  };
  connect(family, &QComboBox::currentIndexChanged, &dialog, fill);
  connect(search, &QLineEdit::textChanged, &dialog, fill);
  // Start where the tool is: its family and size.
  if (current.section.kind == geom::Section::Kind::Circle) {
    family->setCurrentIndex(1);
  } else if (const geom::CatalogSection* entry = geom::findSection(current.section.catalog)) {
    family->setCurrentIndex(std::max(0, family->findData(QString::fromStdString(entry->family))));
  } else {
    family->setCurrentIndex(0);
  }
  fill();
  for (int i = 0; i < sizes->count(); ++i) {
    if (sizes->item(i)->data(Qt::UserRole).toString().toStdString() == current.section.catalog) sizes->setCurrentRow(i);
  }
  auto* up = new QComboBox(&dialog);
  up->setObjectName(QStringLiteral("memberAnchorUp"));
  up->addItems({tr("下端"), tr("芯（中心）"), tr("上端")});
  up->setCurrentIndex(current.anchor.up + 1);
  auto* across = new QComboBox(&dialog);
  across->setObjectName(QStringLiteral("memberAnchorAcross"));
  across->addItems({tr("右"), tr("中心"), tr("左")});
  across->setCurrentIndex(current.anchor.across + 1);
  auto* roll = new QLineEdit(QString::number(current.roll), &dialog);
  roll->setObjectName(QStringLiteral("memberRoll"));
  auto* role = new QComboBox(&dialog);
  role->setObjectName(QStringLiteral("memberRole"));
  const std::pair<QString, QString> roles[] = {{tr("なし"), QString()}, {tr("柱"), QStringLiteral("column")},
                                               {tr("梁"), QStringLiteral("beam")}, {tr("筋かい"), QStringLiteral("brace")},
                                               {tr("土台"), QStringLiteral("sill")}};
  for (const auto& [label, key] : roles) role->addItem(label, key);
  role->setCurrentIndex(std::max(0, role->findData(QString::fromStdString(current.role))));
  auto* material = new QComboBox(&dialog);
  material->setObjectName(QStringLiteral("memberMaterialClass"));
  const std::pair<QString, QString> materials[] = {{tr("未設定"), QString()}, {tr("木"), QStringLiteral("timber")},
                                                   {tr("鋼"), QStringLiteral("steel")}, {tr("RC"), QStringLiteral("rc")}};
  for (const auto& [label, key] : materials) material->addItem(label, key);
  material->setCurrentIndex(std::max(0, material->findData(QString::fromStdString(current.materialClass))));
  auto* height = length(current.columnHeight);
  height->setObjectName(QStringLiteral("memberColumnHeight"));
  // Picking a role suggests its usual anchor (beams: top edge, others:
  // centre), shown in the boxes, unless the anchor was set in this dialog.
  auto anchorTouched = std::make_shared<bool>(false);
  connect(up, &QComboBox::activated, &dialog, [=] { *anchorTouched = true; });
  connect(across, &QComboBox::activated, &dialog, [=] { *anchorTouched = true; });
  connect(role, &QComboBox::currentIndexChanged, &dialog, [=] {
    if (*anchorTouched) return;
    up->setCurrentIndex(role->currentData().toString() == QStringLiteral("beam") ? 2 : 1);
    across->setCurrentIndex(1);
  });
  form->addRow(tr("断面の種類"), family);
  form->addRow(tr("サイズ"), search);
  form->addRow(QString(), sizes);
  form->addRow(tr("幅"), width);
  form->addRow(tr("せい"), depth);
  form->addRow(tr("直径"), diameter);
  form->addRow(tr("基準（上下）"), up);
  form->addRow(tr("基準（左右）"), across);
  form->addRow(tr("回転（度）"), roll);
  form->addRow(tr("用途"), role);
  form->addRow(tr("材料種別"), material);
  form->addRow(tr("柱の高さ"), height);
  form->addRow(new DetailNote(tr("基準は、クリックした線が断面のどこを通るか。左右は始点から終点を見て。\n鋼材のサイズ: %1").arg(QString::fromStdString(geom::sectionCatalogSource())),
                             tr("柱は 1 点目のあと Enter で「柱の高さ」の鉛直材、2 点目のクリックで傾けて配置します。\n作った後も通常の形状として自由に編集できます。"), &dialog));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return false;
  MemberTool::Settings next = current;
  const QString key = family->currentData().toString();
  if (key == QStringLiteral("rectangle")) {
    const auto w = units::parseLength(width->text().toStdString());
    const auto d = units::parseLength(depth->text().toStdString());
    if (!w || !d || *w <= 0 || *d <= 0) {
      reportError(tr("幅とせいは正の長さで入力します"));
      return false;
    }
    next.section = geom::Section{};
    next.section.width = *w;
    next.section.depth = *d;
  } else if (key == QStringLiteral("circle")) {
    const auto d = units::parseLength(diameter->text().toStdString());
    if (!d || *d <= 0) {
      reportError(tr("直径は正の長さで入力します"));
      return false;
    }
    next.section = geom::Section{};
    next.section.kind = geom::Section::Kind::Circle;
    next.section.width = next.section.depth = *d;
  } else {
    if (!sizes->currentItem()) {
      reportError(tr("サイズを選びます"));
      return false;
    }
    next.section = geom::findSection(sizes->currentItem()->data(Qt::UserRole).toString().toStdString())->section;
  }
  bool ok = false;
  next.roll = roll->text().toDouble(&ok);
  if (!ok) {
    reportError(tr("回転は角度（度）で入力します"));
    return false;
  }
  const auto h = units::parseLength(height->text().toStdString());
  if (!h || *h <= 0) {
    reportError(tr("柱の高さは正の長さで入力します"));
    return false;
  }
  next.columnHeight = *h;
  next.anchor = {across->currentIndex() - 1, up->currentIndex() - 1};
  next.role = role->currentData().toString().toStdString();
  next.materialClass = material->currentData().toString().toStdString();
  // A catalog (steel) section without a material class given: steel.
  if (next.materialClass.empty() && !next.section.catalog.empty()) next.materialClass = "steel";
  memberTool_->setSettings(next);
  setStatus(memberTool_->settingsText());
  refreshMemberPanel();
  return true;
}

namespace {
// The registered types of one part (docs/150), first "none": picking one fills the values in.
QComboBox* typeChooser(QDialog* dialog, const doc::Modeler& m, const std::string& part, const std::string& current) {
  auto* box = new QComboBox(dialog);
  box->setObjectName(QStringLiteral("toolTypeName"));
  box->addItem(QObject::tr("なし"), QString());
  for (const auto& t : m.elementTypes())
    if (t.part == part) box->addItem(QString::fromStdString(t.name), QString::fromStdString(t.name));
  box->setCurrentIndex(std::max(0, box->findData(QString::fromStdString(current))));
  box->setEnabled(box->count() > 1);
  box->setToolTip(box->count() > 1 ? QObject::tr("登録した種類で描きます。描いた物にその種類名が付き、登録した値になります")
                                   : QObject::tr("登録した種類がありません（床・屋根を選んで、プロパティの「…を登録する」で登録できます）"));
  return box;
}
std::optional<doc::Modeler::ElementTypeDefinition> typeNamed(const doc::Modeler& m, const QString& name) {
  for (const auto& t : m.elementTypes())
    if (QString::fromStdString(t.name) == name) return t;
  return std::nullopt;
}
}  // namespace

void MainWindow::showSlabSettingsDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("slabSettingsDialog"));
  dialog.setWindowTitle(tr("床の設定"));
  auto* form = new QFormLayout(&dialog);
  auto* chooser = typeChooser(&dialog, modeler_, "floor", slabTool_->typeName());
  auto* thickness = new QLineEdit(QString::fromStdString(units::formatLength(slabTool_->thickness(), 0)), &dialog);
  thickness->setObjectName(QStringLiteral("slabToolThickness"));
  connect(chooser, &QComboBox::currentIndexChanged, &dialog, [this, chooser, thickness] {
    const auto t = typeNamed(modeler_, chooser->currentData().toString());
    if (t && t->values.thickness) thickness->setText(QString::fromStdString(units::formatLength(*t->values.thickness, 0)));
  });
  form->addRow(tr("種類"), chooser);
  form->addRow(tr("厚さ（天端はクリックした高さ。単位 m も可）"), thickness);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form->addRow(buttons);
  if (dialog.exec() != QDialog::Accepted) return;
  const auto t = units::parseLength(thickness->text().toStdString());
  if (!t || *t <= 0) {
    reportError(tr("厚さは正の長さで入力します"));
    return;
  }
  slabTool_->setThickness(*t);
  slabTool_->setTypeName(chooser->currentData().toString().toStdString());
  setStatus(slabTool_->settingsText());
}

void MainWindow::showOpeningSettingsDialog() {
  QDialog dialog(this);
  dialog.setWindowTitle(tr("開口の設定"));
  auto* form = new QFormLayout(&dialog);
  const OpeningTool::Settings current = openingTool_->settings();
  auto field = [&](double v) {
    return new QLineEdit(QString::fromStdString(units::formatLength(v, 0)), &dialog);
  };
  auto* width = field(current.width);
  auto* height = field(current.height);
  auto* sill = field(current.sill);
  auto* preset = new QComboBox(&dialog);
  preset->addItems({tr("（そのまま）"), tr("ドア 900×2100"), tr("引き戸 1600×2100"), tr("腰窓 1600×1100・腰 900"),
                    tr("掃き出し窓 1600×2000")});
  connect(preset, &QComboBox::currentIndexChanged, &dialog, [=](int i) {
    const double sizes[][3] = {{0, 0, 0}, {900, 2100, 0}, {1600, 2100, 0}, {1600, 1100, 900}, {1600, 2000, 0}};
    if (i < 1 || i > 4) return;
    width->setText(QString::number(sizes[i][0]));
    height->setText(QString::number(sizes[i][1]));
    sill->setText(QString::number(sizes[i][2]));
  });
  form->addRow(tr("よく使う大きさ"), preset);
  form->addRow(tr("幅"), width);
  form->addRow(tr("高さ"), height);
  form->addRow(tr("腰高（壁の下端から）"), sill);
  auto* kind = new QComboBox(&dialog);
  kind->setObjectName(QStringLiteral("openingToolFitting"));
  for (const auto& c : draw::fittingChoices()) {
    kind->addItem(QString::fromStdString(c.label), QString::fromStdString(c.fitting));
    if (nlohmann::json::parse(c.fitting) == nlohmann::json::parse(current.fitting, nullptr, false))
      kind->setCurrentIndex(kind->count() - 1);
  }
  kind->setToolTip(tr("あける開口の建具。平面（切断）と平面図に記号が出ます。外＝クリックした面の側。"
                      "あけた後はプロパティパネルの「開口 n」でも変えられます"));
  form->addRow(tr("建具"), kind);
  auto* top = new QComboBox(&dialog);  // lane slopewin1
  top->setObjectName(QStringLiteral("openingToolTop"));
  top->addItem(tr("水平"), QString());
  top->addItem(tr("屋根なり"), QStringLiteral("roof"));
  top->addItem(tr("勾配天井なり"), QStringLiteral("ceiling"));
  top->setCurrentIndex(std::max(0, top->findData(QString::fromStdString(current.topUnder))));
  top->setToolTip(tr("上の辺を、上にある屋根・勾配天井と平行にして開けます（高い側が上の「高さ」）。三角や、好きな傾きは、置いた後に上の角のつまみか左右の高さで"));
  form->addRow(tr("上の辺"), top);
  {  // docs/lanes/sash.md: the size from a catalog product (the usual ones first)
    auto* row = new QHBoxLayout;
    auto* product = new TallLabel(current.sash.empty()
                                   ? tr("（なし：幅・高さだけの開口）")
                                   : tr("製品「%1」（幅・高さ・建具を変えると製品は外れます）").arg(QString::fromStdString(current.sashLabel)),
                               &dialog);
    product->setWordWrap(true);
    auto* fromProduct = new QToolButton(&dialog);
    fromProduct->setObjectName(QStringLiteral("openingToolFromProduct"));
    fromProduct->setText(tr("製品から..."));
    fromProduct->setPopupMode(QToolButton::InstantPopup);
    fromProduct->setToolTip(tr("よく使う製品・カタログから選ぶと、その大きさと品番・性能・防火設備で開口を置きます"));
    auto* menu = new QMenu(fromProduct);
    fromProduct->setMenu(menu);
    connect(menu, &QMenu::aboutToShow, &dialog, [this, menu] { fillSashMenu(menu); });
    // A product chosen here is the tool's setting already: the dialog closes without overwriting it.
    connect(menu, &QMenu::triggered, &dialog, [&dialog] { QTimer::singleShot(0, &dialog, [&dialog] { dialog.done(QDialog::Rejected + 2); }); });
    row->addWidget(product, 1);
    row->addWidget(fromProduct);
    form->addRow(tr("製品"), row);
  }
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  const auto w = units::parseLength(width->text().toStdString());
  const auto h = units::parseLength(height->text().toStdString());
  const auto s = units::parseLength(sill->text().toStdString());
  if (!w || !h || !s || *w <= 0 || *h <= 0 || *s < 0) {
    reportError(tr("幅・高さは正の長さ、腰は 0 以上で入力します"));
    return;
  }
  OpeningTool::Settings next{*w, *h, *s};
  next.fitting = kind->currentData().toString().toStdString();
  next.topUnder = top->currentData().toString().toStdString();
  // docs/lanes/sash.md: the product stays while its size and kind do (the sill is the person's).
  if (!current.sash.empty() && std::abs(*w - current.width) < 0.5 && std::abs(*h - current.height) < 0.5 &&
      next.fitting == current.fitting && next.topUnder.empty()) {
    next.sash = current.sash;
    next.sashLabel = current.sashLabel;
  }
  openingTool_->setSettings(next);
  setStatus(openingTool_->settingsText());
}

void MainWindow::materialPicked(const std::string& id) {
  if (materialsPanel_) materialsPanel_->refresh(modeler_.document(), id);
}

void MainWindow::showMaterials() {
  if (!materialsDock_) return;
  materialsDock_->show();
  materialsDock_->raise();
}

void MainWindow::chooseMaterial(const std::string& id) {
  paintTool_->setMaterial(id);
  if (materialsPanel_) materialsPanel_->refresh(modeler_.document(), id);
  if (active_ == paintTool_.get()) {
    paintTool_->activate();  // status shows the new material
  } else {
    activateTool(ToolId::Paint);
  }
}

std::optional<std::string> MainWindow::addPresetMaterial(int index) {
  if (index < 0 || index >= static_cast<int>(MaterialsPanel::presets().size())) return std::nullopt;
  const auto id = makePresetMaterial(modeler_, index);  // lane mcpaudit2: shared with add_preset_material
  if (!id) {
    reportError(QString::fromStdString(id.error()));
    return std::nullopt;
  }
  chooseMaterial(id.value());
  return id.value();
}

Result<doc::MaterialTexture> MainWindow::presetTexture(int index) {
  return app::presetTexture(modeler_, index);
}

bool MainWindow::applyPresetPicture(const std::string& id, int index, bool replaceOwn) {
  const auto& presets = MaterialsPanel::presets();
  const doc::Material* current = modeler_.document().findMaterial(id);
  if (!current || index < 0 || index >= static_cast<int>(presets.size())) return false;
  const auto& p = presets[static_cast<std::size_t>(index)];
  if (current->texture && !replaceOwn) {
    // A picture of its own is kept unless replacing it is confirmed.
    if (QMessageBox::question(this, tr("定番の画像を適用"),
                              tr("「%1」にはすでに画像があります。定番「%2」の画像に置き換えますか？")
                                  .arg(QString::fromStdString(current->name), QString::fromUtf8(p.name)),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
      return false;
    }
  }
  auto texture = presetTexture(index);
  if (!texture) {
    reportError(QString::fromStdString(texture.error()));
    return false;
  }
  // The same material (id, name, colour, opacity, where it is used): only
  // the picture and its size are added.
  doc::Material changed = *current;
  changed.texture = *texture;
  if (!report(modeler_.editMaterial(changed))) return false;
  setStatus(tr("「%1」に定番の画像を適用しました").arg(QString::fromStdString(changed.name)));
  return true;
}

void MainWindow::editMaterialDialog(const std::string& id) {
  const doc::Material* current = modeler_.document().findMaterial(id);
  QDialog dialog(this);
  dialog.setWindowTitle(current ? tr("マテリアルを変更") : tr("新しいマテリアル"));
  auto* form = new QFormLayout(&dialog);
  auto* name = new QLineEdit(current ? QString::fromStdString(current->name)
                                     : tr("マテリアル %1").arg(modeler_.document().materials().size() + 1),
                             &dialog);
  QColor color = current ? QColor::fromRgbF(current->color.r, current->color.g, current->color.b) : QColor(200, 170, 130);
  auto* pick = new QPushButton(&dialog);
  auto showColor = [pick, &color] {
    pick->setText(color.name());
    pick->setStyleSheet(QStringLiteral("QPushButton { background: %1; }").arg(color.name()));
  };
  showColor();
  connect(pick, &QPushButton::clicked, &dialog, [&] {
    const QColor chosen = QColorDialog::getColor(color, &dialog, tr("マテリアルの色"));
    if (chosen.isValid()) color = chosen;
    showColor();
  });
  form->addRow(tr("名前"), name);
  form->addRow(tr("色"), pick);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(current ? tr("変更する") : tr("マテリアルを作る"));
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  const doc::Color c{color.redF(), color.greenF(), color.blueF()};
  if (current) {
    report(modeler_.updateMaterial(id, name->text().trimmed().toStdString(), c));
    return;
  }
  auto created = modeler_.createMaterial(name->text().trimmed().toStdString(), c);
  if (!created) {
    reportError(QString::fromStdString(created.error()));
    return;
  }
  chooseMaterial(created.value());
}

namespace {
// Lane importfuzz1: a picture's file through the same door as the AI's commands (size, whole, number of points), then shown
// once. Null, with `why`: it is not used.
QImage wholePicture(const QString& path, std::string& bytes, QString& why) {
  auto read = wholeFile(utf8(path));
  if (!read) {
    why = QString::fromStdString(read.error());
    return {};
  }
  if (const PictureHead head = pictureHead(*read); !head.broken.empty()) {
    why = QString::fromStdString(refusedFile(utf8(path), head.broken));
    return {};
  }
  const QImage picture = QImage::fromData(reinterpret_cast<const uchar*>(read->data()), static_cast<int>(read->size()));
  if (picture.isNull()) why = QString::fromStdString(refusedFile(utf8(path), "画像ではないか、中身が壊れています"));
  bytes = std::move(read.value());
  return picture;
}
}  // namespace

bool MainWindow::setMaterialTexture(const std::string& id, const QString& path) {
  std::string bytes;
  QString why;
  const QImage picture = wholePicture(path, bytes, why);
  if (picture.isNull()) {
    reportError(why);
    return false;
  }
  const doc::Material* current = modeler_.document().findMaterial(id);
  if (!current) return false;
  doc::Material changed = *current;
  // Keep a size already set; a new texture starts 1 m wide, in proportion.
  const double width = current->texture ? current->texture->width : 1000.0;
  changed.texture = doc::MaterialTexture{
      modeler_.addTextureImage(bytes, QFileInfo(path).fileName().toStdString()), width,
      width * picture.height() / std::max(1, picture.width()), current->texture && current->texture->colorize};
  return report(modeler_.editMaterial(changed));
}

bool MainWindow::applyMaterialToSelection(const std::string& id) {
  if (selection_.empty()) {
    reportError(tr("マテリアルを割り当てる部材（または面）を選びます"));
    return false;
  }
  // Faces selected: those faces; otherwise the selected objects as a whole.
  std::map<doc::ObjectId, std::vector<TopoDS_Face>> faces;
  for (const ElementRef& e : elements_) {
    if (e.type != TopAbs_FACE) continue;
    const TopoDS_Shape f = viewport_->elementShape(e);
    if (!f.IsNull()) faces[e.objectId].push_back(TopoDS::Face(f));
  }
  if (faces.empty()) return report(modeler_.assignMaterial(selection_, id));
  modeler_.history().beginGroup("Paint Faces");
  for (const auto& [object, list] : faces) {
    if (!report(modeler_.paintFaces(object, list, id))) {
      modeler_.history().abortGroup();
      return false;
    }
  }
  modeler_.history().endGroup();
  return true;
}

// --- autosave and recovery ------------------------------------------------------

QString MainWindow::recoveryDir() {
  const QString overridden = qEnvironmentVariable("SBR_RECOVERY_DIR");
  QString dir = !overridden.isEmpty() ? overridden
                                      : QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                                            .filePath(QStringLiteral("recovery"));
  QDir().mkpath(dir);
  return dir;
}

void MainWindow::showWheelZoomDialog() {
  QDialog dialog(this);
  dialog.setWindowTitle(tr("ホイールズームの設定"));
  auto* form = new QFormLayout(&dialog);
  auto* ratio = new NumberSpinBox(NumberSpinBox::Kind::Plain, &dialog);
  ratio->setRange(1.05, 2.0);
  ratio->setSingleStep(0.05);
  ratio->setDecimals(2);
  ratio->setValue(viewport_->wheelRatioPerNotch());
  ratio->setToolTip(tr("1 ノッチで、カーソルの下の点までの距離を何分の 1 にするか（既定 %1）")
                        .arg(wheel::kDefaultRatioPerNotch));
  form->addRow(tr("1 ノッチの寄り（距離 ÷）"), ratio);
  auto* inverted = new QCheckBox(tr("ホイールの向きを逆にする"), &dialog);
  inverted->setChecked(viewport_->wheelInverted());
  form->addRow(inverted);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults,
                                       &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, &dialog, [&] {
    ratio->setValue(wheel::kDefaultRatioPerNotch);
    inverted->setChecked(false);
  });
  form->addRow(buttons);
  if (dialog.exec() != QDialog::Accepted) return;
  viewport_->setWheelZoom(ratio->value(), inverted->isChecked());
  QSettings settings;
  settings.setValue(QStringLiteral("view/wheelZoomRatio"), viewport_->wheelRatioPerNotch());
  settings.setValue(QStringLiteral("view/wheelZoomInverted"), viewport_->wheelInverted());
}

void MainWindow::startSession() {
  const QSettings settings;
  autosaveMinutes_ = settings.value(QStringLiteral("autosave/minutes"), 5).toInt();
  backupGenerations_ = settings.value(QStringLiteral("backup/generations"), 3).toInt();
  const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
  const QDir dir(recoveryDir());
  // The lock says "this session is running": its recovery file is not
  // offered to other windows while it is held.
  sessionLock_ = std::make_unique<QLockFile>(dir.filePath(id + QStringLiteral(".lock")));
  sessionLock_->setStaleLockTime(0);
  sessionLock_->tryLock(0);
  // What a crash in the middle of an autosave left half written (never offered back): gone after a day.
  for (const QFileInfo& half : dir.entryInfoList({QStringLiteral("*.sbr.*tmp"), QStringLiteral("*.sbr.part")}, QDir::Files))
    if (half.lastModified().daysTo(QDateTime::currentDateTime()) >= 1) QFile::remove(half.absoluteFilePath());
  for (const Recoverable& old : replacedWorks())
    if (old.saved.daysTo(QDateTime::currentDateTime()) > 30) discardRecovery(old);
  if (replacedAction_) replacedAction_->setEnabled(!replacedWorks().empty());
  recoveryFile_ = dir.filePath(id + QStringLiteral(".sbr"));
  autosavedSequence_ = modeler_.document().sequence();
  autosaveTimer_ = new QTimer(this);
  connect(autosaveTimer_, &QTimer::timeout, this, [this] { autosaveInBackground(); });
  setAutosaveMinutes(autosaveMinutes_);
}

void MainWindow::setAutosaveMinutes(int minutes) {
  autosaveMinutes_ = std::max(0, minutes);
  if (!autosaveTimer_) return;
  if (autosaveMinutes_ == 0) {
    autosaveTimer_->stop();
  } else {
    autosaveTimer_->start(autosaveMinutes_ * 60 * 1000);
  }
}

namespace {
// What stands beside a recovery file: whose work it is, and that file as this window last saw it (docs/lanes/exchange2.md: what
// is recovered must not go over what another wrote there meanwhile).
QByteArray recoveryNote(const QString& original, const std::optional<FileStamp>& seen, const std::string& newer, bool replaced = false) {
  nlohmann::json j = {{"original", utf8(original)}, {"saved", QDateTime::currentDateTime().toString(Qt::ISODate).toStdString()}};
  if (seen) j["seen"] = {{"size", seen->size}, {"time", seen->time}, {"hash", seen->hash}};
  if (!newer.empty()) j["newer"] = newer;
  if (replaced) j["replaced"] = true;
  return QByteArray::fromStdString(j.dump());
}
}  // namespace

bool MainWindow::autosaveNow() {
  if (recoveryFile_.isEmpty()) return false;
  if (GuiProgress::busy()) {
    // In the middle of a long operation: save once it is over (P0-04).
    QTimer::singleShot(2000, this, [this] { autosaveNow(); });
    return false;
  }
  const doc::Document& document = modeler_.document();
  if (modeler_.history().isClean()) {  // nothing that is not in a file
    clearRecovery();
    return true;
  }
  if (document.sequence() == autosavedSequence_ && QFileInfo::exists(recoveryFile_)) return true;
  viewport_->storeCamera(modeler_.document().settings().camera);
  const Status s = doc::saveDocument(document, utf8(recoveryFile_));
  if (!s) {
    statusBar()->showMessage(tr("自動保存できませんでした: %1").arg(QString::fromStdString(s.message())), 8000);
    return false;
  }
  QFile meta(recoveryFile_.chopped(4) + QStringLiteral(".json"));
  if (meta.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    meta.write(recoveryNote(currentPath_, currentPath_.isEmpty() ? std::nullopt : modeler_.fileSeen(utf8(currentPath_)), modeler_.newerApp()));
  }
  autosavedSequence_ = document.sequence();
  statusBar()->showMessage(tr("自動保存しました（復旧用）"), 2500);
  return true;
}

void MainWindow::autosaveInBackground() {
  if (recoveryFile_.isEmpty() || autosaving_) return;
  if (GuiProgress::busy()) {
    QTimer::singleShot(2000, this, [this] { autosaveInBackground(); });
    return;
  }
  const doc::Document& document = modeler_.document();
  if (modeler_.history().isClean()) {
    clearRecovery();
    return;
  }
  if (document.sequence() == autosavedSequence_ && QFileInfo::exists(recoveryFile_)) return;
  viewport_->storeCamera(modeler_.document().settings().camera);
  if (autosaveThread_.joinable()) autosaveThread_.join();
  // A copy (objects share their shapes, which are not changed in place).
  auto snapshot = std::make_shared<const doc::Document>(document);
  const std::uint64_t sequence = document.sequence();
  const int generation = recoveryGeneration_;
  const QString target = recoveryFile_;
  const QString part = recoveryFile_ + QStringLiteral(".part");
  const QString original = currentPath_;
  const std::optional<FileStamp> seen = original.isEmpty() ? std::nullopt : modeler_.fileSeen(utf8(original));
  const std::string newer = modeler_.newerApp();
  autosaving_ = true;
  autosaveThread_ = std::thread([this, snapshot, sequence, generation, target, part, original, seen, newer] {
    // Nothing may leave the thread (that ends the program): a failure is
    // reported like any other failed autosave, the recovery file kept.
    Status s = Status::failure("unknown error");
    try {
      const doc::FilesAlone alone;  // lane guispeed2
      s = doc::saveDocument(*snapshot, utf8(part));
    } catch (const Standard_Failure& e) {
      s = Status::failure(sbr::kernelMessage(e));
    } catch (const std::exception& e) {
      s = Status::failure(e.what());
    } catch (...) {
    }
    QMetaObject::invokeMethod(
        this,
        [this, s, sequence, generation, target, part, original, seen, newer] {
          autosaving_ = false;
          if (generation != recoveryGeneration_ || target != recoveryFile_) {
            QFile::remove(part);  // dropped meanwhile: not to come back
            return;
          }
          if (!s) {
            QFile::remove(part);
            statusBar()->showMessage(tr("自動保存できませんでした: %1").arg(QString::fromStdString(s.message())), 8000);
            return;
          }
          // In one step: removed first, a crash (or a failed rename) here left no recovery file at all.
          std::error_code error;
          std::filesystem::rename(std::filesystem::u8path(utf8(part)), std::filesystem::u8path(utf8(target)), error);
          if (error) {
            QFile::remove(part);
            statusBar()->showMessage(tr("自動保存できませんでした: %1").arg(QString::fromLocal8Bit(error.message().c_str())), 8000);
            return;
          }
          QFile meta(target.chopped(4) + QStringLiteral(".json"));
          if (meta.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            meta.write(recoveryNote(original, seen, newer));
          }
          autosavedSequence_ = sequence;
          statusBar()->showMessage(tr("自動保存しました（復旧用）"), 2500);
        },
        Qt::QueuedConnection);
  });
}

void MainWindow::clearRecovery() {
  ++recoveryGeneration_;  // an autosave under way is not put in place
  if (recoveryFile_.isEmpty()) return;
  QFile::remove(recoveryFile_);
  QFile::remove(recoveryFile_.chopped(4) + QStringLiteral(".json"));
  autosavedSequence_ = modeler_.document().sequence();
}

void MainWindow::abandonSessionForTest() {
  if (autosaveTimer_) autosaveTimer_->stop();
  sessionLock_.reset();  // unlocks; the recovery files stay as after a crash
  recoveryFile_.clear();
}

std::vector<MainWindow::Recoverable> MainWindow::findRecoverable() {
  std::vector<Recoverable> out;
  const QDir dir(recoveryDir());
  for (const QFileInfo& model : dir.entryInfoList({QStringLiteral("*.sbr")}, QDir::Files)) {
    const QString base = model.completeBaseName();
    // A session still running holds its lock.
    QLockFile lock(dir.filePath(base + QStringLiteral(".lock")));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0)) continue;
    lock.unlock();
    Recoverable r{model.absoluteFilePath(), QString(), model.lastModified()};
    QFile meta(dir.filePath(base + QStringLiteral(".json")));
    if (meta.open(QIODevice::ReadOnly)) {
      meta.close();
      try {
        const auto note = wholeJson(utf8(meta.fileName()));
        const nlohmann::json j = nlohmann::json::parse(note ? *note : std::string());
        r.originalPath = QString::fromStdString(j.value("original", std::string()));
        if (const auto seen = j.find("seen"); seen != j.end())
          r.seen = FileStamp{seen->value("size", std::uintmax_t{0}), seen->value("time", std::int64_t{0}), seen->value("hash", std::uint64_t{0})};
        r.newer = QString::fromStdString(j.value("newer", std::string()));
        r.replaced = j.value("replaced", false);
      } catch (...) {
      }
    }
    out.push_back(r);
  }
  std::sort(out.begin(), out.end(), [](const Recoverable& a, const Recoverable& b) { return a.saved > b.saved; });
  return out;
}

// --- lane worksafe1 (docs/lanes/worksafe1.md): an agent's open and the work it takes the place of ---

std::vector<MainWindow::Recoverable> MainWindow::replacedWorks() {
  std::vector<Recoverable> out = findRecoverable();
  out.erase(std::remove_if(out.begin(), out.end(), [](const Recoverable& r) { return !r.replaced; }), out.end());
  return out;
}

void MainWindow::returnToReplaced() {
  if (replacedWorks().empty()) return setStatus(tr("AI が置き換えた作業は残っていません"));
  if (!maybeSave()) return;
  const auto works = replacedWorks();
  if (!works.empty()) recover(works.front());
  replacedAction_->setEnabled(!replacedWorks().empty());
}

// The work as it is, beside the recovery files but for no session: nothing clears it until it is taken back.
bool MainWindow::parkWork(QString& why) {
  const QString base = QDir(recoveryDir()).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces));
  viewport_->storeCamera(modeler_.document().settings().camera);
  const Status s = doc::saveDocument(modeler_.document(), utf8(base + QStringLiteral(".sbr")));
  const auto seen = currentPath_.isEmpty() ? std::nullopt : modeler_.fileSeen(utf8(currentPath_));
  const QByteArray note = recoveryNote(currentPath_, seen, modeler_.newerApp(), true);
  QFile meta(base + QStringLiteral(".json"));
  const bool noted = s && meta.open(QIODevice::WriteOnly | QIODevice::Truncate) && meta.write(note) == note.size() && meta.flush();
  meta.close();
  if (!noted) {
    QFile::remove(base + QStringLiteral(".sbr"));
    QFile::remove(base + QStringLiteral(".json"));
    why = s ? meta.errorString() : QString::fromStdString(s.message());
    return false;
  }
  parked_ = Recoverable{base + QStringLiteral(".sbr"), currentPath_, QDateTime::currentDateTime()};
  return true;
}

AiReplacing MainWindow::beforeAiReplaces(const QString& opens, QString& why) {
  if (active_) active_->cancel();
  if (modeler_.history().isClean()) return AiReplacing::AsSent;  // nothing that is not in a file
  // Nobody at the PC (a tool's own run of the app, docs/lanes/worksafe1.md): the request's own 'discard' decides.
  const bool unattended = qEnvironmentVariableIntValue("SBR_UNATTENDED") == 1;
  if (!unattended) {
    const QString now = currentPath_.isEmpty() ? tr("無題のモデル") : QFileInfo(currentPath_).fileName();
    QMessageBox box(QMessageBox::Warning, tr("AI がほかのファイルを開きます"),
                    (opens.isEmpty() ? tr("つないだ AI が、新しいモデルを始めようとしています。") : tr("つないだ AI が、「%1」を開こうとしています。").arg(QFileInfo(opens).fileName())) +
                        tr("\n\n今の「%1」には、保存していない変更があります。").arg(now),
                    QMessageBox::NoButton, this);
    box.setObjectName(QStringLiteral("aiReplaceBox"));
    box.setInformativeText(tr("保存しないで開いた時も、今の作業は残します（ファイル › 置き換える前の作業に戻す）。%1 秒たっても返事が無ければ、開きません。").arg(askSeconds_));
    QPushButton* keep = box.addButton(tr("保存して開く"), QMessageBox::AcceptRole);
    QPushButton* leave = box.addButton(tr("保存しないで開く"), QMessageBox::DestructiveRole);
    QPushButton* stop = box.addButton(tr("開かない"), QMessageBox::RejectRole);
    box.setDefaultButton(stop);
    box.setEscapeButton(stop);
    bool nobody = false;
    QTimer wait;
    wait.setSingleShot(true);
    connect(&wait, &QTimer::timeout, &box, [&] {
      nobody = true;
      box.reject();
    });
    wait.start(askSeconds_ * 1000);
    QApplication::alert(this);
    box.exec();
    wait.stop();
    if (box.clickedButton() == keep && !nobody) {
      if (save() && modeler_.history().isClean()) return AiReplacing::AsSent;
      why = tr("今の作業を保存できなかったので、開きませんでした（モデルはそのままです）");
      return AiReplacing::Refused;
    }
    if (nobody || box.clickedButton() != leave) {
      why = nobody ? tr("保存していない変更があるので、開いてよいか人に聞きましたが、返事がありませんでした。開いていません（モデルはそのままです）。人に聞いてから、もう一度送ります")
                   : tr("人が「開かない」を選びました。保存していない変更があります。開いていません（モデルはそのままです）");
      return AiReplacing::Refused;
    }
  }
  QString trouble;
  if (!parkWork(trouble)) {
    why = tr("今の作業を残せなかったので、開きませんでした（モデルはそのままです）：%1").arg(trouble);
    return AiReplacing::Refused;
  }
  return unattended ? AiReplacing::AsSent : AiReplacing::Allowed;
}

void MainWindow::afterAiFiles() {
  const bool replaced = modeler_.replacements() != replacementsSeen_;
  replacementsSeen_ = modeler_.replacements();
  if (parked_) {
    if (!replaced) discardRecovery(*parked_);  // (the command was refused: the work is still here)
    else setStatus(tr("AI がほかのファイルを開きました。前の作業は ファイル › 置き換える前の作業に戻す で開けます"));
    if (replaced) replacedAction_->setEnabled(true);
    parked_.reset();
  }
  const QString own = QString::fromStdString(modeler_.loadedPath());
  if (replaced) {
    if (permitWorkflow_) permitWorkflow_->forgetEffects();  // lane codereview14
    refreshScenes();  // lane mcpaudit1: the tabs of the file now open, not of the one before
    if (modeler_.history().isClean()) clearRecovery();  // the session's own file held the work before, kept above
    if (!own.isEmpty()) {  // docs/lanes/uiwin3.md: seen as when a person opens it
      leaveSectionCut();
      showOpened();
    }
  }
  // Lane persona1b (K-20): opened by the AI, the window says which file it is (it stayed 「無題」); saved by it, too.
  // The mark of changes, too: saved by the AI to the same file, the star stayed.
  currentPath_ = own;
  if (replaced) untitledTiles_.reset();  // lane base522: another model: its own question
  updateTitle();
  if (!replaced && modeler_.history().isClean()) clearRecovery();  // saved to its file
}

void MainWindow::discardRecovery(const Recoverable& r) {
  QFile::remove(r.file);
  QFile::remove(r.file.chopped(4) + QStringLiteral(".json"));
}

bool MainWindow::recover(const Recoverable& r) {
  if (active_) active_->cancel();
  exitGroup();
  std::vector<std::string> warnings;
  const Status s = modeler_.load(utf8(r.file), &warnings, false);
  if (!s) {
    reportError(tr("復旧できませんでした: %1").arg(QString::fromStdString(s.message())));
    return false;
  }
  if (permitWorkflow_) permitWorkflow_->forgetEffects();  // lane codereview14
  startRecipeVerification();
  currentPath_ = r.originalPath;
  untitledTiles_.reset();  // lane codereview21: another work: its own question (a yes for the one without a file stayed for it)
  modeler_.setCurrentFile(utf8(r.originalPath));
  modeler_.setNewerApp(utf8(r.newer));
  replacementsSeen_ = modeler_.replacements();
  // Its own file as it was then: written since by another window, it is asked about before it is saved over. (No note of
  // it, from the version before: a file newer than the work recovered counts as changed.)
  if (r.seen) modeler_.expectFile(utf8(r.originalPath), *r.seen);
  else if (!r.originalPath.isEmpty() && QFileInfo(r.originalPath).lastModified() > r.saved) modeler_.expectFile(utf8(r.originalPath), {});
  modeler_.history().markDirty();  // not saved to its file yet
  setSelection({});
  viewport_->syncNow();
  viewport_->restoreCamera(modeler_.document().settings().camera);
  refreshScenes();
  updateTitle();
  // This session keeps it safe from now on; the old file can go.
  autosavedSequence_ = 0;
  if (autosaveNow()) discardRecovery(r);  // (not when that failed, the disk full: it is the only copy)
  if (!warnings.empty()) {
    QStringList lines;
    for (const auto& w : warnings) lines << QString::fromStdString(w);
    QMessageBox::warning(this, tr("読み込み時の警告"), lines.join(QStringLiteral("\n")));
  }
  setStatus((r.replaced ? tr("AI が開く前の作業に戻しました。") : tr("前回の作業を復旧しました。")) + tr("保存すると %1 に書き込みます")
                .arg(r.originalPath.isEmpty() ? tr("新しいファイル") : r.originalPath));
  return true;
}

void MainWindow::offerRecovery(const QString& opened) {
  std::vector<Recoverable> found = findRecoverable();
  // Kept on purpose, the person told where: in the File menu, not asked about at every start.
  found.erase(std::remove_if(found.begin(), found.end(), [](const Recoverable& r) { return r.replaced; }), found.end());
  if (!opened.isEmpty()) {
    const std::size_t all = found.size();
    const QString file = QFileInfo(opened).canonicalFilePath();
    found.erase(std::remove_if(found.begin(), found.end(), [&](const Recoverable& r) {
      return r.originalPath.isEmpty() || QFileInfo(r.originalPath).canonicalFilePath() != file;
    }), found.end());
    if (found.empty() && all > 0)
      setStatus(tr("正しく終了しなかった、ほかの作業が %1 件残っています。ファイルを選ばずにアプリを起動すると、復旧できます").arg(all));
  }
  if (found.empty()) return;
  const Recoverable& newest = found.front();
  const QString what = newest.originalPath.isEmpty() ? tr("無題のモデル") : QFileInfo(newest.originalPath).fileName();
  QMessageBox box(QMessageBox::Question, tr("作業の復旧"),
                  tr("前回、正しく終了しなかった作業があります。\n%1（%2 に自動保存）\n\n復旧しますか？")
                      .arg(what, QLocale().toString(newest.saved, QLocale::ShortFormat)),
                  QMessageBox::NoButton, this);
  QPushButton* restore = box.addButton(tr("復旧する"), QMessageBox::AcceptRole);
  QPushButton* discard = box.addButton(tr("破棄する"), QMessageBox::DestructiveRole);
  box.addButton(tr("あとで"), QMessageBox::RejectRole);
  if (found.size() > 1) box.setInformativeText(tr("ほかに %1 件あります（次回の起動でも確認できます）").arg(found.size() - 1));
  box.exec();
  if (box.clickedButton() == restore) {
    recover(newest);
  } else if (box.clickedButton() == discard) {
    discardRecovery(newest);
  }
}

void MainWindow::showAutosaveDialog() {
  QDialog dialog(this);
  dialog.setWindowTitle(tr("自動保存とバックアップ"));
  auto* form = new QFormLayout(&dialog);
  auto* minutes = new QSpinBox(&dialog);
  minutes->setRange(0, 60);
  minutes->setSuffix(tr(" 分ごと"));
  minutes->setSpecialValueText(tr("しない"));
  minutes->setValue(autosaveMinutes_);
  auto* generations = new QSpinBox(&dialog);
  generations->setRange(0, 20);
  generations->setSuffix(tr(" 世代"));
  generations->setSpecialValueText(tr("残さない"));
  generations->setValue(backupGenerations_);
  form->addRow(tr("自動保存（復旧用）"), minutes);
  form->addRow(tr("保存時に前の版を残す"), generations);
  form->addRow(new QLabel(tr("自動保存は元のファイルを書き換えません（復旧用の別ファイル）。\n"
                             "前の版は「ファイル名.sbr.bak1」（新しい順）として同じフォルダに残ります。"),
                          &dialog));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  setAutosaveMinutes(minutes->value());
  backupGenerations_ = generations->value();
  QSettings settings;
  settings.setValue(QStringLiteral("autosave/minutes"), autosaveMinutes_);
  settings.setValue(QStringLiteral("backup/generations"), backupGenerations_);
}

bool MainWindow::importUnderlay(const QString& path) {
  std::string bytes;
  QString why;
  const QImage picture = wholePicture(path, bytes, why);
  if (picture.isNull()) {
    reportError(why);
    return false;
  }
  if (active_) active_->cancel();
  const auto id = modeler_.addImageUnderlay(bytes, utf8(QFileInfo(path).fileName()), picture.width(),
                                            picture.height(), geom::SketchPlane::ground(), 10000.0);
  if (!id) {
    reportError(QString::fromStdString(id.error()));
    return false;
  }
  setSelection({id.value()});
  viewport_->fitAll();
  // Straight into the calibration: two points on the picture, then the
  // real distance between them.
  activateTool(ToolId::Scale);
  setStatus(tr("実寸合わせ：画像の上で寸法の分かる 2 点をクリックし、その実際の距離を入力（例: 7280 か 7.28m）。"
               "合わせたら 編集 > ロック（Ctrl+L）で固定して、上からなぞれます"));
  return true;
}

bool MainWindow::placeOpeningsOnSelection(int count, double width, double height, double sill,
                                          std::optional<double> spacing) {
  if (selection_.size() != 1) {
    reportError(tr("開口を入れる壁を 1 つ選びます（面を選ぶとその面に入ります）"));
    return false;
  }
  const doc::ObjectId host = selection_.front();
  // The face picked, else the largest vertical planar face of the object.
  std::optional<gp_Dir> normal;
  for (const ElementRef& e : elements_) {
    if (e.objectId != host || e.type != TopAbs_FACE) continue;
    const TopoDS_Shape f = viewport_->elementShape(e);
    if (f.IsNull()) continue;
    if (const auto ref = geom::FaceRef::fromFace(TopoDS::Face(f)); ref && std::abs(ref->normal.Z()) < 1e-6) {
      normal = ref->normal;
      break;
    }
  }
  if (!normal) {
    const doc::Object* o = modeler_.document().find(host);
    if (!o || o->shape.IsNull()) return false;
    double best = 0;
    for (TopExp_Explorer x(modeler_.document().worldShape(*o), TopAbs_FACE); x.More(); x.Next()) {
      const TopoDS_Face f = TopoDS::Face(x.Current());
      const auto ref = geom::FaceRef::fromFace(f);
      if (!ref || std::abs(ref->normal.Z()) > 1e-6) continue;
      const double a = geom::area(f);
      if (a > best + 1e-6) {
        best = a;
        normal = ref->normal;
      }
    }
  }
  if (!normal) {
    reportError(tr("この物には縦の平らな面がありません"));
    return false;
  }
  const auto r = modeler_.placeOpenings(host, *normal, count, width, height, sill, spacing);
  if (!r) {
    reportError(QString::fromStdString(r.error()));
    return false;
  }
  elements_.clear();
  setSelection({r.value()});
  QString status = tr("開口を %1 か所あけました（サイズはプロパティで変更できます）").arg(count);
  QStringList meeting;
  for (const auto& [index, wall] : modeler_.wallsMeetingOpenings(host)) meeting << QString::fromStdString(wall);
  meeting.removeDuplicates();
  if (!meeting.isEmpty())
    status += tr("。注意：%1 の端が、開口の所に当たっています（壁の端が穴の中に来ます）").arg(meeting.join(QStringLiteral("、")));
  setStatus(status);
  return true;
}

void MainWindow::showOpeningsDialog() {
  QDialog dialog(this);
  dialog.setWindowTitle(tr("開口を等間隔に配置"));
  auto* form = new QFormLayout(&dialog);
  auto* count = new QSpinBox(&dialog);
  count->setRange(1, 200);
  count->setValue(3);
  auto* width = new QLineEdit(QStringLiteral("1600"), &dialog);
  auto* height = new QLineEdit(QStringLiteral("1100"), &dialog);
  auto* sill = new QLineEdit(QStringLiteral("900"), &dialog);
  auto* spacing = new QLineEdit(&dialog);
  spacing->setPlaceholderText(tr("空欄なら面に均等"));
  form->addRow(tr("個数"), count);
  form->addRow(tr("幅"), width);
  form->addRow(tr("高さ"), height);
  form->addRow(tr("腰高（壁の下端から）"), sill);
  form->addRow(tr("中心の間隔"), spacing);
  form->addRow(new QLabel(tr("選んだ壁の面（面を選んでいなければ一番大きい縦の面）に開けます"), &dialog));
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("開口を並べる"));
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  const auto w = units::parseLength(width->text().toStdString());
  const auto h = units::parseLength(height->text().toStdString());
  const auto s = units::parseLength(sill->text().toStdString());
  std::optional<double> gap;
  if (!spacing->text().trimmed().isEmpty()) {
    gap = units::parseLength(spacing->text().toStdString());
    if (!gap) {
      reportError(tr("間隔を長さとして読めません"));
      return;
    }
  }
  if (!w || !h || !s) {
    reportError(tr("幅・高さ・腰の高さを長さで入力します"));
    return;
  }
  placeOpeningsOnSelection(count->value(), *w, *h, *s, gap);
}

// Lane guidefix1 (docs/lanes/guide2.md 不具合 4): another build-up of a roof (wall) changes which load is taken for it: what
// became of the loads the person entered stays on the screen until read, with the way to the table of loads.
void MainWindow::tellLoads(const QString& note) {
  if (note.isEmpty()) return;
  if (auto* old = findChild<QMessageBox*>(QStringLiteral("loadsNoteBox"))) delete old;  // the last one's words are of before
  auto* box = new QMessageBox(QMessageBox::Information, tr("入れてあった荷重"), withoutAiWords(note), QMessageBox::NoButton, this);
  box->setObjectName(QStringLiteral("loadsNoteBox"));
  box->setAttribute(Qt::WA_DeleteOnClose);
  box->setWindowModality(Qt::NonModal);
  QPushButton* open = box->addButton(tr("荷重の表を開く..."), QMessageBox::AcceptRole);
  open->setObjectName(QStringLiteral("loadsNoteOpen"));
  box->addButton(tr("閉じる"), QMessageBox::RejectRole);
  connect(open, &QPushButton::clicked, this, [this] {
    QTimer::singleShot(0, this, [this] { showStructureInputsDialog(7); });
  });
  box->show();
}

bool MainWindow::setWallTypeOfWalls(const doc::ObjectId& id, const std::string& type) {
  std::vector<doc::ObjectId> walls;
  const bool selected = std::find(selection_.begin(), selection_.end(), id) != selection_.end();
  for (const doc::ObjectId& s : selected ? selection_ : std::vector<doc::ObjectId>{id}) {
    const doc::Object* o = modeler_.document().find(s);
    if (o && o->attributes.count("kind") && o->attributes.at("kind") == "wall") walls.push_back(s);
  }
  if (walls.empty()) {
    reportError(tr("壁を選びます"));
    return false;
  }
  const double core = wallTool_->settings().core;
  const auto loads = doc::loadsForBuildUp(modeler_.document(), walls, type);  // lane guidefix1 (不具合 4)
  const auto r = doc::setWallTypeOnPosts(modeler_, walls, type, std::nullopt, core)  /* lane mcpgap1 */;
  if (r) tellLoads(QString::fromStdString(loads.note));
  if (!r) {
    reportError(tr("壁の仕様を変えられません: %1").arg(QString::fromStdString(r.error())));
    return false;
  }
  const auto t = construction::wallType(type, core);
  setStatus(tr("壁 %1 枚を「%2」にしました（取り合いを直した隣の壁を含め %3 枚。Ctrl+Z で戻せます）")
                .arg(walls.size())
                .arg(t ? QString::fromStdString(t->name) : QString::fromStdString(type))
                .arg(r->size()));
  return true;
}

namespace {
// Lane detailfix1: what the edit took away besides (the former fitting's values), after its own words.
QString toldWords() {
  const std::string told = draw::takeTold();
  return told.empty() ? QString() : QStringLiteral("。") + QString::fromStdString(told);
}
}  // namespace

bool MainWindow::registerFittingType(const doc::ObjectId& host, int index, const QString& fitting, const QString& name) {
  draw::takeTold();
  const auto changed = modeler_.defineFittingType(name.toStdString(), fitting.toStdString(), host, static_cast<std::size_t>(std::max(index, 1)));
  if (!changed) {
    reportError(tr("建具の型を登録できません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
    refreshPanels();
    return false;
  }
  setStatus(tr("建具の型「%1」を登録しました（この型の建具 %2 か所。Ctrl+Z で戻せます）").arg(name).arg(*changed) + toldWords());
  refreshPanels();
  return true;
}

bool MainWindow::setOpeningFitting(const doc::ObjectId& host, int index, const QString& fitting) {
  if (index < 1) return false;
  draw::takeTold();
  // Lane comparefix1: a type chosen by its name: the opening's size and product go with it.
  const nlohmann::json given = nlohmann::json::parse(fitting.toStdString(), nullptr, false);
  if (given.is_object() && given.contains("type_name") && given.at("type_name").is_string() && !given.contains("type")) {
    std::string id, said;
    if (const auto list = modeler_.openings(host))
      for (const auto& o : *list)
        if (static_cast<int>(o.index) == index) id = o.id;
    doc::FittingTypeGiven hands;
    hands.hands = fitting.toStdString();
    const Status changed = doc::applyFittingType(modeler_, {{host, id}}, given.at("type_name").get<std::string>(), hands, &said);
    if (!changed) {
      reportError(tr("開口の型を替えられません（何も変えていません）: %1").arg(userMessage(QString::fromStdString(changed.message()))));
      return false;
    }
    setStatus(QString::fromStdString(said) + toldWords());
    return true;
  }
  const Status s = modeler_.setOpeningFittings(host, {static_cast<std::size_t>(index)}, fitting.toStdString());
  if (!s) {
    reportError(tr("開口の建具を設定できません: %1").arg(QString::fromStdString(s.message())));
    return false;
  }
  setStatus(tr("開口 %1 の建具を設定しました（平面の切断表示と平面図に記号が出ます）").arg(index) + toldWords());
  return true;
}

void MainWindow::showRoofKind() {
  for (const char* kind : {"gable", "hip", "shed"})
    if (auto* one = findChild<QToolButton*>(QStringLiteral("architectureRoofKind_") + QLatin1String(kind)))
      one->setChecked(roofTool_->settings().kind == kind);
}

// Lane blankwalk5: the stretch of a long outer wall under this roof, up to it.
void MainWindow::closeRoofGaps(const doc::ObjectId& roof) {
  const auto walls = doc::Modeler::wallsWithGapUnderRoof(modeler_.document(), roof);
  if (walls.empty()) {
    setStatus(tr("この屋根の下に、閉じるすき間はありません"));
    return;
  }
  if (const Status s = modeler_.fitWallsToRoof(walls, roof); !s) {
    reportError(tr("壁を屋根まで伸ばせません（何も変えていません）: %1").arg(userMessage(QString::fromStdString(s.message()))));
    return;
  }
  setStatus(tr("外壁 %1 枚の、屋根の下に入る部分だけを屋根の下面まで伸ばしました（三角のすき間が閉じました。Ctrl+Z で戻せます）").arg(walls.size()));
  refreshPanels();
}

void MainWindow::showRoofSettingsDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("roofSettingsDialog"));
  dialog.setWindowTitle(tr("屋根の設定"));
  auto* form = new QFormLayout(&dialog);
  const RoofTool::Settings current = roofTool_->settings();
  auto* kind = new QComboBox(&dialog);
  kind->setObjectName(QStringLiteral("roofToolKind"));
  for (const char* k : {"gable", "hip", "shed"})
    kind->addItem(roofKindIcon(QLatin1String(k)), RoofTool::kindText(k), QString::fromLatin1(k));
  kind->setCurrentIndex(std::max(0, kind->findData(QString::fromStdString(current.kind))));
  auto* pitch = new NumberSpinBox(NumberSpinBox::Kind::Plain, &dialog);
  pitch->setObjectName(QStringLiteral("roofToolPitch"));
  pitch->setRange(0.1, 30.0);
  pitch->setDecimals(2);
  pitch->setSingleStep(0.5);
  pitch->setSuffix(tr(" 寸"));
  pitch->setValue(current.pitch);
  auto field = [&](double v, const char* name) {
    auto* edit = new QLineEdit(QString::fromStdString(units::formatLength(v, 0)), &dialog);
    edit->setObjectName(QLatin1String(name));
    return edit;
  };
  auto* eave = field(current.eave, "roofToolEave");
  auto* gableEave = field(current.gableEave, "roofToolGableEave");
  auto* thickness = field(current.thickness, "roofToolThickness");
  auto* chooser = typeChooser(&dialog, modeler_, "roof", current.typeName);
  connect(chooser, &QComboBox::currentIndexChanged, &dialog, [this, chooser, pitch, eave, gableEave, thickness] {
    const auto t = typeNamed(modeler_, chooser->currentData().toString());
    if (!t) return;
    auto put = [](QLineEdit* edit, const std::optional<double>& v) {
      if (v) edit->setText(QString::fromStdString(units::formatLength(*v, 0)));
    };
    if (t->values.pitch) pitch->setValue(*t->values.pitch);
    put(eave, t->values.eave);
    put(gableEave, t->values.gableEave);
    put(thickness, t->values.thickness);
  });
  form->addRow(tr("登録した種類"), chooser);
  form->addRow(tr("種類"), kind);
  form->addRow(tr("勾配（10 に対する立ち上がり）"), pitch);
  form->addRow(tr("軒の出"), eave);
  form->addRow(tr("けらばの出"), gableEave);
  form->addRow(tr("厚さ（勾配に直角）"), thickness);
  // Lane modeler-c (C1-1): cut by the upper storey as it is drawn.
  auto* cutUpper = new QCheckBox(tr("上の階の形で切る（描いた外周の中に、屋根より高い階がある時）"), &dialog);
  cutUpper->setObjectName(QStringLiteral("roofToolCutByUpperStorey"));
  cutUpper->setChecked(current.cutByUpperStorey);
  cutUpper->setToolTip(tr("1 階の外周をそのままなぞって下屋を描いても、2 階の下に入る所が切り取られ、切った所は「壁に付く辺」になります。"
                          "後から上の階の壁を動かす・消すと、屋根を切り直します。外すと、描いた外周どおりの屋根になります"
                          "（後からでも、屋根のプロパティの「上の階の形で切る」で切れます）"));
  form->addRow(cutUpper);
  // Lane guifix4 (hands-on 5-1).
  auto* fitWalls = new QCheckBox(tr("下の壁の上端を屋根に合わせる（妻の三角を閉じる）"), &dialog);
  fitWalls->setObjectName(QStringLiteral("roofToolFitWalls"));
  fitWalls->setChecked(current.fitWalls);
  fitWalls->setToolTip(tr("屋根を描いた時に、その下の壁（壁ツールで描いた壁）の上端を屋根の下面まで伸ばします（屋根と同じ 1 回の元に戻す）。"
                          "後からでも、屋根のプロパティの「壁」の「合わせる」「外す」で変えられます"));
  form->addRow(fitWalls);
  auto* note = new QLabel(tr("屋根の下面が、描いた外周の線の上を、描いた平面の高さで通ります。片流れは、最初に描いた辺の側へ下ります。"), &dialog);
  note->setWordWrap(true);
  form->addRow(note);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form->addRow(buttons);
  if (dialog.exec() != QDialog::Accepted) return;
  const auto e = units::parseLength(eave->text().toStdString());
  const auto g = units::parseLength(gableEave->text().toStdString());
  const auto t = units::parseLength(thickness->text().toStdString());
  if (!e || !g || !t || *e < 0 || *g < 0 || *t < 1) {
    reportError(tr("軒の出・けらばの出は 0 以上、厚さは 1 以上の長さで入力します"));
    return;
  }
  RoofTool::Settings next;
  next.kind = kind->currentData().toString().toStdString();
  next.pitch = pitch->value();
  next.eave = *e;
  next.gableEave = *g;
  next.thickness = *t;
  next.typeName = chooser->currentData().toString().toStdString();
  next.cutByUpperStorey = cutUpper->isChecked();
  next.fitWalls = fitWalls->isChecked();
  roofTool_->setSettings(next);
  showRoofKind();
  // Lane uxwalk1: the values given, the tool is the next thing wanted (the line spoke of them with 「選択」 still on).
  if (active_ != roofTool_.get()) activateTool(ToolId::Roof);
  else setStatus(roofTool_->settingsText());
}

void MainWindow::showElementTypesDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("elementTypesDialog"));
  dialog.setWindowTitle(tr("床・屋根の種類"));
  auto* layout = new QHBoxLayout(&dialog);
  auto* list = new QListWidget(&dialog);
  list->setObjectName(QStringLiteral("typesList"));
  list->setMinimumWidth(140);
  layout->addWidget(list);
  auto* right = new QVBoxLayout;
  layout->addLayout(right, 1);
  auto* form = new QFormLayout;
  right->addLayout(form);
  auto* name = new QLineEdit(&dialog);
  name->setObjectName(QStringLiteral("typeEditName"));
  name->setMaxLength(40);
  name->setPlaceholderText(tr("例 F1、R1"));
  auto* part = new QComboBox(&dialog);
  part->setObjectName(QStringLiteral("typeEditPart"));
  part->addItem(tr("床"), QStringLiteral("floor"));
  part->addItem(tr("屋根"), QStringLiteral("roof"));
  auto field = [&](const char* objectName, const QString& hint) {
    auto* edit = new QLineEdit(&dialog);
    edit->setObjectName(QLatin1String(objectName));
    edit->setPlaceholderText(hint);
    return edit;
  };
  auto* thickness = field("typeEditThickness", tr("層を入れると、その合計"));
  auto* pitch = field("typeEditPitch", tr("空：決めない（寸）"));
  auto* eave = field("typeEditEave", tr("空：決めない"));
  auto* gableEave = field("typeEditGableEave", tr("空：決めない"));
  form->addRow(tr("種類名"), name);
  form->addRow(tr("部位"), part);
  form->addRow(tr("厚さ"), thickness);
  form->addRow(tr("勾配（寸）"), pitch);
  form->addRow(tr("軒の出"), eave);
  form->addRow(tr("けらばの出"), gableEave);
  auto* layers = new QTableWidget(0, 2, &dialog);
  layers->setObjectName(QStringLiteral("typeEditLayers"));
  layers->setHorizontalHeaderLabels({tr("層（上から）"), tr("厚さ")});
  layers->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  layers->verticalHeader()->setVisible(false);
  layers->setMinimumHeight(140);
  right->addWidget(layers);
  auto* layerButtons = new QHBoxLayout;
  auto* addLayer = new QPushButton(tr("層を足す"), &dialog);
  addLayer->setObjectName(QStringLiteral("typeLayerAdd"));
  auto* removeLayer = new QPushButton(tr("選んだ層を消す"), &dialog);
  removeLayer->setObjectName(QStringLiteral("typeLayerRemove"));
  auto* sum = new QLabel(&dialog);
  sum->setObjectName(QStringLiteral("typeLayerSum"));
  layerButtons->addWidget(addLayer);
  layerButtons->addWidget(removeLayer);
  layerButtons->addWidget(sum, 1);
  right->addLayout(layerButtons);
  auto* note = new DetailNote(tr("登録すると、その種類名の床・屋根が全部その値になります（Ctrl+Z 1 回で戻せます）。"),
                             tr("登録した種類は、図面といっしょに保存されます。\n層は断面図に境目の線として出ます（屋根は勾配に直角の厚さ）。"), &dialog);
  right->addWidget(note);
  auto* buttons = new QHBoxLayout;
  auto* fresh = new QPushButton(tr("新しく"), &dialog);
  fresh->setObjectName(QStringLiteral("typeNew"));
  auto* apply = new QPushButton(tr("登録する"), &dialog);
  apply->setObjectName(QStringLiteral("typeApply"));
  apply->setDefault(true);
  auto* drop = new QPushButton(tr("登録を外す"), &dialog);
  drop->setObjectName(QStringLiteral("typeRemove"));
  auto* close = new QPushButton(tr("閉じる"), &dialog);
  close->setObjectName(QStringLiteral("typeClose"));
  buttons->addWidget(fresh);
  buttons->addWidget(apply);
  buttons->addWidget(drop);
  buttons->addStretch(1);
  buttons->addWidget(close);
  right->addLayout(buttons);
  connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);

  auto length = [](double v) { return QString::fromStdString(units::formatLength(v, 0)); };
  // The sum of the layers; with layers, the thickness is theirs.
  auto layerSum = [layers](bool* ok) {
    double total = 0.0;
    *ok = true;
    int rows = 0;
    for (int r = 0; r < layers->rowCount(); ++r) {
      const QString text = layers->item(r, 1) ? layers->item(r, 1)->text().trimmed() : QString();
      const QString what = layers->item(r, 0) ? layers->item(r, 0)->text().trimmed() : QString();
      if (text.isEmpty() && what.isEmpty()) continue;
      const auto t = units::parseLength(text.toStdString());
      if (!t) *ok = false;
      else total += *t;
      ++rows;
    }
    return rows == 0 ? -1.0 : total;
  };
  auto showSum = [=] {
    bool ok = true;
    const double total = layerSum(&ok);
    thickness->setEnabled(total < 0);
    if (total < 0) sum->setText(tr("層なし"));
    else if (!ok) sum->setText(tr("厚さの読めない層があります"));
    else {
      sum->setText(tr("合計 %1").arg(length(total)));
      thickness->setText(length(total));
    }
  };
  connect(layers, &QTableWidget::itemChanged, &dialog, [=] { showSum(); });
  auto addRow = [layers](const QString& what, const QString& t) {
    const int r = layers->rowCount();
    layers->insertRow(r);
    layers->setItem(r, 0, new QTableWidgetItem(what));
    layers->setItem(r, 1, new QTableWidgetItem(t));
  };
  connect(addLayer, &QPushButton::clicked, &dialog, [=] {
    addRow(QString(), QString());
    layers->setCurrentCell(layers->rowCount() - 1, 0);
    showSum();
  });
  connect(removeLayer, &QPushButton::clicked, &dialog, [=] {
    if (layers->currentRow() >= 0) layers->removeRow(layers->currentRow());
    showSum();
  });
  auto roofFields = [=] {
    const bool roof = part->currentData().toString() == QStringLiteral("roof");
    pitch->setEnabled(roof);
    eave->setEnabled(roof);
    gableEave->setEnabled(roof);
  };
  connect(part, &QComboBox::currentIndexChanged, &dialog, [=] { roofFields(); });
  auto load = [=](const QString& which) {
    const QSignalBlocker block(layers);
    name->clear();
    thickness->clear();
    pitch->clear();
    eave->clear();
    gableEave->clear();
    layers->setRowCount(0);
    part->setCurrentIndex(0);
    for (const auto& t : modeler_.elementTypes()) {
      if (QString::fromStdString(t.name) != which) continue;
      name->setText(which);
      part->setCurrentIndex(std::max(0, part->findData(QString::fromStdString(t.part))));
      if (t.values.thickness) thickness->setText(length(*t.values.thickness));
      if (t.values.pitch) pitch->setText(QString::number(*t.values.pitch));
      if (t.values.eave) eave->setText(length(*t.values.eave));
      if (t.values.gableEave) gableEave->setText(length(*t.values.gableEave));
      for (const auto& l : t.layers) addRow(QString::fromStdString(l.name), length(l.thickness));
    }
    roofFields();
    showSum();
  };
  auto refill = [=](const QString& select) {
    const QSignalBlocker block(list);
    list->clear();
    for (const auto& t : modeler_.elementTypes())
      list->addItem(QStringLiteral("%1（%2）").arg(QString::fromStdString(t.name), t.part == "roof" ? tr("屋根") : tr("床")));
    const auto all = modeler_.elementTypes();
    for (std::size_t i = 0; i < all.size(); ++i)
      if (QString::fromStdString(all[i].name) == select) list->setCurrentRow(static_cast<int>(i));
    drop->setEnabled(list->currentRow() >= 0);
  };
  connect(list, &QListWidget::currentRowChanged, &dialog, [=](int row) {
    const auto all = modeler_.elementTypes();
    if (row >= 0 && row < static_cast<int>(all.size())) load(QString::fromStdString(all[static_cast<std::size_t>(row)].name));
    drop->setEnabled(row >= 0);
  });
  connect(fresh, &QPushButton::clicked, &dialog, [=] {
    list->setCurrentRow(-1);
    load(QString());
    name->setFocus();
  });
  connect(apply, &QPushButton::clicked, &dialog, [=] {
    const std::string typeName = name->text().trimmed().toStdString();
    const std::string partName = part->currentData().toString().toStdString();
    doc::Modeler::ElementTypeChange values;
    auto read = [&](QLineEdit* edit, std::optional<double>& into, bool isLength) {
      const QString text = edit->text().trimmed();
      if (text.isEmpty() || !edit->isEnabled()) return true;
      if (isLength) {
        const auto v = units::parseLength(text.toStdString());
        if (!v) return false;
        into = *v;
      } else {
        bool ok = false;
        into = text.toDouble(&ok);
        if (!ok) return false;
      }
      return true;
    };
    std::vector<doc::Modeler::TypeLayer> given;
    for (int r = 0; r < layers->rowCount(); ++r) {
      const QString what = layers->item(r, 0) ? layers->item(r, 0)->text().trimmed() : QString();
      const QString text = layers->item(r, 1) ? layers->item(r, 1)->text().trimmed() : QString();
      if (what.isEmpty() && text.isEmpty()) continue;
      const auto t = units::parseLength(text.toStdString());
      if (!t) {
        reportError(tr("層「%1」の厚さが読めません").arg(what));
        return;
      }
      given.push_back({what.toStdString(), *t});
    }
    if ((given.empty() && !read(thickness, values.thickness, true)) || !read(pitch, values.pitch, false) ||
        !read(eave, values.eave, true) || !read(gableEave, values.gableEave, true)) {
      reportError(tr("厚さ・勾配・出が読めません"));
      return;
    }
    const auto changed = modeler_.defineElementType(typeName, partName, values, given);
    if (!changed) {
      reportError(tr("種類を登録できません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
      return;
    }
    setStatus(tr("種類 %1 を登録しました（その種類名の %2 個がその値に。Ctrl+Z で戻せます）")
                  .arg(QString::fromStdString(typeName))
                  .arg(*changed));
    refill(QString::fromStdString(typeName));
    load(QString::fromStdString(typeName));
  });
  connect(drop, &QPushButton::clicked, &dialog, [=] {
    const auto all = modeler_.elementTypes();
    const int row = list->currentRow();
    if (row < 0 || row >= static_cast<int>(all.size())) return;
    const std::string typeName = all[static_cast<std::size_t>(row)].name;
    if (const Status s = modeler_.removeElementType(typeName); !s) {
      reportError(tr("登録を外せません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      return;
    }
    setStatus(tr("種類 %1 の登録を外しました（床・屋根の種類名と寸法はそのまま。Ctrl+Z で戻せます）").arg(QString::fromStdString(typeName)));
    refill(QString());
    load(QString());
  });
  refill(QString());
  if (list->count() > 0) list->setCurrentRow(0);
  else load(QString());
  dialog.exec();
  refreshPanels();
}

void MainWindow::showStairSettingsDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("stairSettingsDialog"));
  dialog.setWindowTitle(tr("階段の設定"));
  auto* form = new QFormLayout(&dialog);
  const StairTool::Settings current = stairTool_->settings();
  auto field = [&](double v, const char* name) {
    auto* edit = new QLineEdit(QString::fromStdString(units::formatLength(v, 0)), &dialog);
    edit->setObjectName(QLatin1String(name));
    return edit;
  };
  auto* width = field(current.width, "stairToolWidth");
  auto* turn = new QComboBox(&dialog);
  turn->setObjectName(QStringLiteral("stairToolTurn"));
  for (int t = 1; t <= 6; ++t) turn->addItem(StairTool::turnText(t), t);
  turn->setCurrentIndex(std::max(0, turn->findData(current.turn)));
  auto* risers = new QSpinBox(&dialog);
  risers->setObjectName(QStringLiteral("stairToolRisers"));
  risers->setRange(0, 200);
  risers->setSpecialValueText(tr("自動"));
  risers->setValue(current.risers);
  auto* limit = field(current.riserLimit, "stairToolRiserLimit");
  auto* rise = field(current.rise, "stairToolRise");
  auto* style = new QComboBox(&dialog);
  style->setObjectName(QStringLiteral("stairToolStyle"));
  style->addItem(tr("段々の塊（1 つの立体）"), QStringLiteral("block"));
  style->addItem(tr("踏板だけ"), QStringLiteral("boards"));
  style->setCurrentIndex(std::max(0, style->findData(QString::fromStdString(current.style))));
  auto* thickness = field(current.thickness, "stairToolThickness");
  auto* open = new QCheckBox(tr("上の床に開口をあける"), &dialog);
  open->setObjectName(QStringLiteral("stairToolOpenFloor"));
  open->setChecked(current.openFloor);
  // docs/143: a spiral stair drawn by its centre and foot.
  auto* shape = new QComboBox(&dialog);
  shape->setObjectName(QStringLiteral("stairToolShape"));
  shape->addItem(tr("歩く線（直線・曲がり角）"), false);
  shape->addItem(tr("らせん（中心 → 上がり始め）"), true);
  shape->setCurrentIndex(current.spiral ? 1 : 0);
  auto* sweep = new NumberSpinBox(NumberSpinBox::Kind::Plain, &dialog);
  sweep->setObjectName(QStringLiteral("stairToolSweep"));
  sweep->setRange(-720, 720);
  sweep->setDecimals(1);
  sweep->setSuffix(tr(" °"));
  sweep->setValue(current.sweep);
  sweep->setToolTip(tr("らせん階段が上りながら回る角度（90〜720、正：反時計回り、負：時計回り）"));
  form->addRow(tr("階段の形"), shape);
  form->addRow(tr("らせんの回る角度"), sweep);
  form->addRow(tr("幅"), width);
  form->addRow(tr("曲がり角"), turn);
  form->addRow(tr("段数（蹴上の数）"), risers);
  form->addRow(tr("自動の時の蹴上の上限"), limit);
  form->addRow(tr("上がる高さ（0 = 上の階まで）"), rise);
  form->addRow(tr("形"), style);
  form->addRow(tr("踏板の厚さ"), thickness);
  form->addRow(open);
  auto* note = new DetailNote(tr("描いた線が、階段の幅の真ん中になります。"),
                             tr("曲がり角の四角（幅 × 幅）を、踊り場にするか、内側の角から三角の段（回り段）に分けます。\n折り返しは、角を 2 つ続けて描きます（間を幅と同じ長さにすると、1 点を中心に回る形になります）。"), &dialog);
  form->addRow(note);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この設定にする"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form->addRow(buttons);
  if (dialog.exec() != QDialog::Accepted) return;
  const auto w = units::parseLength(width->text().toStdString());
  const auto l = units::parseLength(limit->text().toStdString());
  const auto r = units::parseLength(rise->text().toStdString());
  const auto t = units::parseLength(thickness->text().toStdString());
  if (!w || !l || !r || !t || *w < 300 || *l < 50 || *r < 0 || *t < 5) {
    reportError(tr("幅は 300 以上、蹴上の上限は 50 以上、上がる高さは 0 以上、厚さは 5 以上の長さで入力します"));
    return;
  }
  StairTool::Settings next;
  next.width = *w;
  next.turn = turn->currentData().toInt();
  next.risers = risers->value();
  next.riserLimit = *l;
  next.rise = *r;
  next.style = style->currentData().toString().toStdString();
  next.thickness = *t;
  next.openFloor = open->isChecked();
  next.spiral = shape->currentData().toBool();
  next.sweep = sweep->value();
  if (next.spiral && !(std::abs(next.sweep) >= 90.0 && std::abs(next.sweep) <= 720.0)) {
    reportError(tr("らせん階段の回る角度は 90〜720° にします"));
    return;
  }
  stairTool_->setSettings(next);
  // Lane uxwalk1: the values given, the tool is the next thing wanted (the line spoke of them with 「選択」 still on).
  if (active_ != stairTool_.get()) activateTool(ToolId::Stair);
  else setStatus(stairTool_->settingsText());
}

namespace {
// The table as the bytes of its file (UTF-8 with a byte order mark, which a spreadsheet needs
// to read the Japanese headings; QString would drop it).
std::string scheduleBytes(const doc::Document& d, int table) {
  return table == 0   ? doc::openingScheduleCsv(doc::openingSchedule(d))
         : table == 1 ? doc::roomScheduleCsv(doc::roomSchedule(d))
         : table == 2 ? doc::areaTableCsv(doc::areaTable(d))
                      : doc::tableCsv(doc::scheduleTable(d, table));
}
}  // namespace

QString MainWindow::scheduleCsv(int table) const { return QString::fromStdString(scheduleBytes(modeler_.document(), table)); }

bool MainWindow::saveScheduleCsv(int table, const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(QByteArray::fromStdString(scheduleBytes(modeler_.document(), table))) < 0) {
    reportError(tr("表を保存できませんでした: %1").arg(path));
    return false;
  }
  file.close();
  setStatus(tr("表を CSV に保存しました: %1").arg(QDir::toNativeSeparators(path)));
  return true;
}

bool MainWindow::matchOpeningType(const doc::ObjectId& host, int index) {
  if (index < 1) return false;
  const auto changed = modeler_.matchOpeningType(host, static_cast<std::size_t>(index));
  if (!changed) {
    reportError(tr("同じ符号の開口を揃えられません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
    refreshPanels();
    return false;
  }
  setStatus(tr("同じ符号の開口 %1 個を、開口 %2 と同じ大きさ・建具・品番にしました（Ctrl+Z で戻せます）").arg(*changed).arg(index));
  refreshPanels();
  return true;
}

namespace {
// The drawing set's settings as the File menu uses them; docs/233: the vicinity map's picture from
// 国土地理院's tiles (cache, else fetched when the person said yes: lane base522).
doc::DrawingSetSpec drawingSetSpecFor(const doc::Document& document, bool tablesWithPlan, QString* tilesMessage, bool mayFetch, const std::string& purpose) {
  doc::DrawingSetSpec spec;
  spec.tablesWithPlan = tablesWithPlan;
  // docs/378: the paper chosen in ファイル › 図面一式... › 紙と縮尺 (A3, the permit set's, unless the person chose another).
  spec.paper = QSettings().value(QStringLiteral("drawing/paper"), QStringLiteral("A3")).toString().toStdString();
  spec.title.project = drawingProjectName(document);  // lane mcpaudit2: the project's own before the one typed last
  spec.title.author = QSettings().value(QStringLiteral("drawing/author")).toString().toStdString();
  spec.title.date = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")).toStdString();
  spec.purpose = purpose.empty() ? doc::drawingChoices(document).drawingSetPurpose : purpose;  // lane submitset (F-20): the project's choice
  if (const auto map = doc::vicinityMapOf(document); map && !doc::structureBookPurpose(spec.purpose))  // (the structural book has no such map)
    spec.vicinity = fetchVicinityPicture(*map, tilesMessage, mayFetch);
  // Lane perfdrawings: the app's one cache: what F6 made is what is written, and written again while nothing changed.
  spec.cache = doc::sharedDrawingSetCache();
  return spec;
}
}  // namespace

void MainWindow::showPermitSubmission() {
  // The file list can be checked offline. A registered map is a drawing candidate until export.
  doc::DrawingSetSpec spec;
  spec.cache = doc::sharedDrawingSetCache();  // lane perfdrawings
  std::optional<doc::HeightLimitEvidence> evidence;
  if (combinedHeightDraft_ && combinedHeightDraft_->sequence == modeler_.document().sequence())
    evidence = combinedHeightDraft_->evidence;
  if (evidence) spec.heightEvidence = &*evidence;
  // A5-3 (docs/lanes/intake.md): a row of the filled forms opens the screen its value comes from; when that screen
  // closes, the review comes back at the same table.
  bool focusSheets = false;
  for (;;) {
    std::optional<std::pair<std::string, std::string>> chosen;
    showPermitSubmissionReview(modeler_.document(), spec, this,
                               [&chosen](const std::string& screen, const std::string& key) { chosen = std::make_pair(screen, key); },
                               focusSheets);
    if (!chosen) break;
    if (chosen->first == "outline" || chosen->first == "region")
      showProjectOutlineDialog(QString::fromStdString(chosen->first == "region" ? std::string("region") : chosen->second));
    else if (chosen->first == "area")
      showAreaEvidence();
    else
      break;
    refreshPanels();
    if (evidence && combinedHeightDraft_ && combinedHeightDraft_->sequence != modeler_.document().sequence())
      spec.heightEvidence = nullptr;
    focusSheets = true;
  }
}

int MainWindow::saveDrawingSet(const QString& path, bool tablesWithPlan, bool combineViews) {
  QString tilesMessage;
  const auto map = doc::vicinityMapOf(modeler_.document());
  const bool fetch = map && askForMapTiles(*map, false);
  if (fetch) {
    setTransientStatus(tr("付近見取図の地図タイルを国土地理院から取っています..."), 20000);  // lane persona1b (U-13)
    QApplication::processEvents();
  }
  doc::DrawingSetSpec spec = drawingSetSpecFor(modeler_.document(), tablesWithPlan, &tilesMessage, fetch);
  spec.combineViews = combineViews;
  if (combinedHeightDraft_ && combinedHeightDraft_->sequence == modeler_.document().sequence() && combinedHeightDraft_->evidence)
    spec.heightEvidence = &*combinedHeightDraft_->evidence;
  if (combinedHeightDraft_ && combinedHeightDraft_->sequence == modeler_.document().sequence()) {
    spec.roadSlant = doc::roadSlantOf(combinedHeightDraft_->study);  // docs/317
    spec.heightStudy = combinedHeightDraft_->study;                  // docs/319
  }
  const auto set = doc::drawingSet(modeler_.document(), spec);
  if (!set) {
    reportError(tr("図面一式を作れませんでした: %1").arg(userMessage(QString::fromStdString(set.error()))));
    return 0;
  }
  const Status s = writePdfPages(set->sheets, path);
  if (!s) {
    reportError(tr("図面一式を保存できませんでした: %1").arg(userMessage(QString::fromStdString(s.message()))));
    return 0;
  }
  QString controlSaid;
  if (spec.purpose == "submit") {  // lane oneanswer1: what the app did not check, beside the application set
    const auto control = doc::submissionControl(modeler_.document(), *set, spec);
    const QString file = QFileInfo(path).dir().filePath(QStringLiteral("控え-1_") + QFileInfo(path).completeBaseName() + QLatin1Char('_') +
                                                        QString::fromUtf8(doc::kSubmissionControlTitle) + QStringLiteral(".pdf"));
    const Status c = control ? writePdfPages(control->sheets, file) : Status::failure(control.error());
    if (!c) {
      reportError(tr("控え「アプリが照らしていない物の一覧」を保存できませんでした: %1").arg(userMessage(QString::fromStdString(c.message()))));
      return 0;
    }
    controlSaid = QString::fromStdString(doc::submissionControlLine(*control, QFileInfo(file).fileName().toStdString()));
  }
  QString text = tr("図面一式（%1 枚、%2〜%3）を保存しました: %4")
                     .arg(set->sheets.size())
                     .arg(QString::fromStdString(set->numbers.front()), QString::fromStdString(set->numbers.back()),
                          QDir::toNativeSeparators(path));
  if (!set->notes.empty()) text += tr("（注意 %1 件。図面リストに出ていない図面があります）").arg(set->notes.size());
  if (!tilesMessage.isEmpty()) text += QStringLiteral("　") + tilesMessage;  // docs/233
  if (!controlSaid.isEmpty()) text += QStringLiteral("　") + controlSaid;
  setStatus(text);
  return static_cast<int>(set->sheets.size());
}

bool MainWindow::saveScheduleDrawing(int table, const QString& path) {
  const draw::Table t = doc::scheduleTable(modeler_.document(), table);
  draw::SheetSpec spec;
  spec.title.drawing = t.title;
  spec.title.project = drawingProjectName(modeler_.document());
  // Lane rule13b (規則第1条の3 第1項第一号): the case's designer first, as the drawing set's sheets (docs/363).
  spec.title.author = doc::designerOnDrawings(modeler_.document());
  if (spec.title.author.empty()) spec.title.author = QSettings().value(QStringLiteral("drawing/author")).toString().toStdString();
  const auto sheet = draw::tableSheet(t, spec);
  if (!sheet) {
    reportError(tr("表の図面を作れませんでした: %1").arg(userMessage(QString::fromStdString(sheet.error()))));
    return false;
  }
  const QString ext = QFileInfo(path).suffix().toLower();
  Status s = Status::failure("Choose .pdf, .dxf or .jww");
  if (ext == QLatin1String("pdf")) s = writePdf(*sheet, path);
  else if (ext == QLatin1String("dxf")) s = draw::writeDxf(*sheet, path.toStdString());
  else if (ext == QLatin1String("jww")) s = draw::writeJww(*sheet, path.toStdString());
  if (!s) {
    reportError(tr("表の図面を保存できませんでした: %1").arg(userMessage(QString::fromStdString(s.message()))));
    return false;
  }
  setStatus(tr("表を図面（%1）に保存しました: %2").arg(QString::fromStdString(sheet->paper), QDir::toNativeSeparators(path)));
  return true;
}

void MainWindow::showAreaEvidence() {
  auto made = doc::areaEvidenceSheets(modeler_.document());
  if (!made) {
    reportError(QString::fromStdString(made.error()));
    return;
  }
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("areaEvidenceDialog"));
  dialog.setWindowTitle(tr("床面積・建築面積の求積図"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* controls = new QHBoxLayout;
  auto* sheets = new QComboBox;
  sheets->setObjectName(QStringLiteral("areaEvidencePages"));
  for (const auto& sheet : *made) sheets->addItem(QString::fromStdString(sheet.title));
  controls->addWidget(sheets, 1);
  auto* scale = new QComboBox;
  for (int denominator : {50, 100, 200, 300, 500}) scale->addItem(QStringLiteral("1:%1").arg(denominator), denominator);
  scale->setCurrentIndex(1);
  controls->addWidget(scale);
  layout->addLayout(controls);
  auto* preview = new QLabel;
  preview->setObjectName(QStringLiteral("areaEvidencePreview"));
  preview->setAlignment(Qt::AlignCenter);
  preview->setMinimumSize(810, 515);
  layout->addWidget(preview, 1);
  auto* status = new QLabel;
  status->setTextFormat(Qt::PlainText);
  status->setWordWrap(true);
  layout->addWidget(status);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto* save = buttons->addButton(tr("求積図をPDFに保存…"), QDialogButtonBox::ActionRole);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  layout->addWidget(buttons);
  const auto display = [&](int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= made->size()) return;
    const auto& sheet = (*made)[static_cast<std::size_t>(index)];
    const qreal density = preview->devicePixelRatioF();
    QImage image(qRound(810 * density), qRound(515 * density), QImage::Format_RGB32);
    image.setDevicePixelRatio(density);
    image.fill(QColor(109, 115, 123));
    QPainter painter(&image);
    renderSheet(painter, sheet, QRectF(0, 0, 810, 515));
    painter.end();
    preview->setPixmap(QPixmap::fromImage(image));
    status->setText(sheet.notes.empty() ? QString() : QString::fromStdString(sheet.notes.front()));
  };
  connect(sheets, &QComboBox::currentIndexChanged, &dialog, display);
  connect(scale, &QComboBox::currentIndexChanged, &dialog, [&](int) {
    auto changed = doc::areaEvidenceSheets(modeler_.document(), scale->currentData().toDouble());
    if (!changed) {
      status->setText(QString::fromStdString(changed.error()));
      return;
    }
    const auto chosen = sheets->currentText();
    made = std::move(changed);
    const QSignalBlocker block(sheets);
    sheets->clear();
    for (const auto& sheet : *made) sheets->addItem(QString::fromStdString(sheet.title));
    sheets->setCurrentIndex(std::max(0, sheets->findText(chosen)));
    display(sheets->currentIndex());
  });
  connect(save, &QPushButton::clicked, &dialog, [&] {
    QFileDialog destination(&dialog, tr("求積図をPDFに保存"), QString(), tr("PDF (*.pdf)"));
    destination.setObjectName(QStringLiteral("areaEvidencePdfDestination"));
    destination.setAcceptMode(QFileDialog::AcceptSave);
    destination.setDefaultSuffix(QStringLiteral("pdf"));
    destination.selectFile(tr("求積図.pdf"));
    if (destination.exec() != QDialog::Accepted || destination.selectedFiles().isEmpty()) return;
    const auto saved = writePdfPages(*made, destination.selectedFiles().front());
    status->setText(saved ? tr("求積図と求積表を保存しました。") : QString::fromStdString(saved.message()));
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  display(0);
  dialog.resize(870, 650);
  dialog.exec();
}

void MainWindow::showScheduleTab(int which) {
  scheduleTab_ = which;
  showSchedulesDialog();
}

void MainWindow::showSchedulesDialog() {
  const auto ahead = schedulesAhead(this, modeler_.document());  // lane guispeed1: said and stoppable while it is worked out
  if (!ahead) {
    scheduleTab_ = -1;
    return;
  }
  const doc::Document& document = *ahead;
  doc::OpeningSchedule openings = doc::openingSchedule(document);
  openings.rows.erase(std::remove_if(openings.rows.begin(), openings.rows.end(), [](const doc::OpeningRow& r) { return r.forStair; }),
                      openings.rows.end());  // lane detailrest2: not in the 建具表
  const doc::RoomSchedule rooms = doc::roomSchedule(document);
  const doc::AreaTable areas = doc::areaTable(document);
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("schedulesDialog"));
  dialog.setWindowTitle(tr("表（モデルから読んだ今の値）"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* tabs = new QTabWidget(&dialog);
  tabs->setObjectName(QStringLiteral("schedulesTabs"));
  layout->addWidget(tabs);
  auto makeTable = [&](const char* name, const QStringList& headers, int rowCount) {
    auto* table = new QTableWidget(rowCount, static_cast<int>(headers.size()));
    table->setObjectName(QLatin1String(name));
    table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    return table;
  };
  auto note = [&](const char* name, const QString& text) {
    auto* label = new QLabel(withoutAiWords(text));
    label->setObjectName(QLatin1String(name));
    label->setWordWrap(true);
    return label;
  };
  auto area = [](double mm2) { return QString::number(mm2 / 1e6, 'f', 2); };
  auto length = [](double mm) { return QString::number(mm, 'f', 0); };
  auto kindText = [&](const std::string& kind) { return kind == "window" ? tr("窓") : kind == "door" ? tr("扉") : tr("開口"); };
  {
    // Doors and windows: one line per mark, then every opening.
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    auto* types = makeTable("openingTypesTable", {tr("符号"), tr("種類"), tr("建具"), tr("幅"), tr("高さ"), tr("数"), tr("腰高"), tr("品番"), tr("注"), tr("材質・金物など")},
                            static_cast<int>(openings.types.size()));
    // Lane refcompare5: what the order needs, as given; a mark of plain openings has none.
    const auto fillSpecs = [this, types, marks = openings.types] {
      const auto specs = doc::joinerySpecs(modeler_.document());
      for (int row = 0; row < types->rowCount(); ++row) {
        const auto it = specs.find(marks[static_cast<std::size_t>(row)].mark);
        types->setItem(row, 9, new QTableWidgetItem(it == specs.end() ? QStringLiteral("―") : QString::fromStdString(it->second.line())));
      }
      types->resizeColumnToContents(9);
    };
    int total = 0;
    for (int row = 0; row < static_cast<int>(openings.types.size()); ++row) {
      const doc::OpeningTypeRow& t = openings.types[static_cast<std::size_t>(row)];
      QStringList sills;
      for (double s : t.sills) sills << length(s);
      const QStringList cells{QString::fromStdString(t.mark), kindText(t.kind), QString::fromStdString(t.fitting), length(t.width),
                              length(t.height), QString::number(t.count), sills.join(QStringLiteral(" / ")), QString::fromStdString(t.product),
                              t.mixed ? tr("種類・建具・大きさ・品番の違う開口が混ざっています")
                              : !t.products.empty() ? tr("品番の違う開口が混ざっています（品番なしを含む）")  // lane persona3a (K-09)
                              : t.fixedMark ? tr("固定した符号") : t.ownMark ? tr("手で決めた符号") : QString()};
      for (int c = 0; c < cells.size(); ++c) types->setItem(row, c, new QTableWidgetItem(cells[c]));
      total += t.count;
    }
    types->resizeColumnsToContents();
    fillSpecs();
    auto* spec = new QPushButton(tr("材質・金物…"));
    spec->setObjectName(QStringLiteral("joinerySpecButton"));
    spec->setToolTip(tr("上の表で選んだ符号（複数可）の建具に、材質・仕上げ・色・金物・網戸・備考を入れます。行のダブルクリックでも開きます"));
    const auto askSpec = [this, &dialog, types, marks = openings.types, fillSpecs] {
      std::vector<std::string> chosen;
      for (const QModelIndex& i : types->selectionModel()->selectedRows()) {
        const doc::OpeningTypeRow& t = marks[static_cast<std::size_t>(i.row())];
        if (t.kind != "opening") chosen.push_back(t.mark);
      }
      if (chosen.empty()) {
        setStatus(tr("材質・金物を入れる建具の行を、上の表で選びます（建具の無い開口には入りません）"));
        return;
      }
      const QString done = askJoinerySpec(&dialog, modeler_, chosen);
      if (done.isEmpty()) return;
      fillSpecs();
      setStatus(done);
      refreshPanels();
    };
    const auto anyChosen = [types, spec] { spec->setEnabled(types->selectionModel()->hasSelection()); };
    connect(types->selectionModel(), &QItemSelectionModel::selectionChanged, spec, anyChosen);
    anyChosen();
    connect(spec, &QPushButton::clicked, &dialog, askSpec);
    connect(types, &QTableWidget::cellDoubleClicked, &dialog, [askSpec](int, int) { askSpec(); });
    auto* each = makeTable("openingRowsTable", {tr("符号"), tr("階"), tr("壁"), tr("幅"), tr("高さ"), tr("腰高")},
                           static_cast<int>(openings.rows.size()));
    for (int row = 0; row < static_cast<int>(openings.rows.size()); ++row) {
      const doc::OpeningRow& r = openings.rows[static_cast<std::size_t>(row)];
      const QStringList cells{QString::fromStdString(r.mark), QString::fromStdString(r.level), QString::fromStdString(r.hostName),
                              length(r.width), length(r.height), length(r.sill)};
      for (int c = 0; c < cells.size(); ++c) each->setItem(row, c, new QTableWidgetItem(cells[c]));
    }
    each->resizeColumnsToContents();
    connect(each, &QTableWidget::cellClicked, this, [this, openings](int row, int) {
      if (row >= 0 && row < static_cast<int>(openings.rows.size())) setSelection({openings.rows[static_cast<std::size_t>(row)].host});
    });
    box->addWidget(types, 1);
    box->addWidget(spec, 0, Qt::AlignLeft);
    box->addWidget(new QLabel(tr("開口ごと（行をクリックすると、その壁を選びます）")));
    box->addWidget(each, 1);
    box->addWidget(note("openingScheduleTotal",
                        tr("合計 %1 か所・符号 %2 種類。符号は、種類・建具・幅・高さが同じ開口に同じものを付けます（W = 窓、D = 扉、O = 建具のない開口）。"
                           "平面に出る符号と同じです。モデルを変えると付け直します。手で決めた符号と品番（壁のプロパティの「開口」で入れる）は、そのまま残ります。")
                            .arg(total).arg(openings.types.size())));
    // Lane persona3a (K-08): the marks kept as they are (drawings given out), so that openings added later do not move them.
    const bool anyFixed = std::any_of(openings.rows.begin(), openings.rows.end(), [](const doc::OpeningRow& r) { return r.fixedMark; });
    auto* fix = new QPushButton(anyFixed ? tr("符号の固定を外す") : tr("今の符号を固定する"));
    fix->setObjectName(QStringLiteral("fixOpeningMarks"));
    fix->setToolTip(anyFixed ? tr("固定した符号を外し、モデルから付け直す符号に戻します（手で決めた符号はそのまま）。Ctrl+Z で戻せます")
                             : tr("図を出した後に開口を足しても、今の符号が動かないようにします。同じ種類・大きさの開口は同じ符号に入り、"
                                  "新しい物は後ろの番号になります。Ctrl+Z で戻せます"));
    connect(fix, &QPushButton::clicked, &dialog, [this, &dialog, anyFixed] {
      const auto changed = modeler_.fixOpeningMarks(anyFixed);
      if (!changed) {
        reportError(tr("符号を固定できません: %1").arg(userMessage(QString::fromStdString(changed.error()))));
        return;
      }
      setStatus(anyFixed ? tr("符号の固定を外しました（開口 %1 か所。Ctrl+Z で戻せます）").arg(*changed)
                         : tr("今の符号を固定しました（開口 %1 か所。Ctrl+Z で戻せます）").arg(*changed));
      refreshPanels();
      dialog.accept();
    });
    box->addWidget(fix, 0, Qt::AlignLeft);
    tabs->addTab(page, tr("建具表"));
  }
  {
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    auto* table = makeTable("roomScheduleTable", {tr("室名"), tr("階"), tr("壁芯 ㎡"), tr("内法 ㎡"), tr("内法の周長 m"), tr("天井高 mm"), tr("状態")},
                            static_cast<int>(rooms.rows.size()));
    for (int row = 0; row < static_cast<int>(rooms.rows.size()); ++row) {
      const doc::RoomRow& r = rooms.rows[static_cast<std::size_t>(row)];
      const QStringList cells{QString::fromStdString(r.name), r.level.empty() ? tr("—") : QString::fromStdString(r.level),
                              r.closed ? area(r.centreArea) : tr("—"),
                              r.closed ? (r.innerKnown ? area(r.innerArea) : tr("未評価")) : tr("—"),
                              r.closed && r.innerKnown ? QString::number(r.innerPerimeter / 1e3, 'f', 2) : tr("—"),
                              QString::fromStdString(doc::roomCeilingWords(r)),  // lane review10: as the sheet's
                              r.counted ? tr("閉じている") : !r.closed ? tr("閉じていない") : tr("ほかの室と同じ場所")};
      for (int c = 0; c < cells.size(); ++c) table->setItem(row, c, new QTableWidgetItem(cells[c]));
    }
    table->resizeColumnsToContents();
    connect(table, &QTableWidget::cellClicked, this, [this, rooms](int row, int) {
      if (row >= 0 && row < static_cast<int>(rooms.rows.size())) setSelection({rooms.rows[static_cast<std::size_t>(row)].id});
    });
    QString sum = tr("合計（閉じている室だけ）: 壁芯 %1 ㎡").arg(area(rooms.centreTotal));
    sum += rooms.innerMissing == 0 ? tr(" ／ 内法 %1 ㎡").arg(area(rooms.innerTotal))
                                   : tr(" ／ 内法は %1 室が未評価のため合計しません").arg(rooms.innerMissing);
    if (rooms.notCounted > 0) sum += tr("\n合計に入れていない室: %1（閉じていない・同じ場所）").arg(rooms.notCounted);
    sum += tr("\n壁芯＝壁を描いた線の内側、内法＝壁の面の内側。画面と図面の室の札には、壁芯の面積が出ます。");
    box->addWidget(table, 1);
    box->addWidget(note("roomScheduleTotal", sum));
    tabs->addTab(page, tr("室の表"));
  }
  {
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    auto* table = makeTable("areaTable", {tr("階"), tr("壁で囲まれた面積（壁芯）㎡"), tr("室の数"), tr("室のない閉じた所"), tr("室の合計（壁芯）㎡"),
                                          tr("室の合計（内法）㎡"), tr("床の部材 ㎡"), tr("法の床面積")},
                            static_cast<int>(areas.rows.size()) + 3);
    for (int row = 0; row < static_cast<int>(areas.rows.size()); ++row) {
      const doc::AreaRow& r = areas.rows[static_cast<std::size_t>(row)];
      const QStringList cells{r.level.empty() ? tr("（レベルなし）") : QString::fromStdString(r.level),
                              r.enclosedKnown ? area(r.enclosedArea) : tr("—"), QString::number(r.rooms),
                              r.enclosedKnown ? QString::number(r.regionsWithoutRoom) : tr("—"), area(r.roomCentre),
                              r.innerMissing == 0 ? area(r.roomInner) : tr("未評価"), area(r.slabArea),
                              !r.enclosedKnown ? tr("—") : r.legalKnown ? area(r.legalFloor) : tr("未評価")};
      for (int c = 0; c < cells.size(); ++c) table->setItem(row, c, new QTableWidgetItem(cells[c]));
    }
    const int last = static_cast<int>(areas.rows.size());
    bool allKnown = true;
    for (const doc::AreaRow& r : areas.rows) allKnown = allKnown && (!r.enclosedKnown || r.legalKnown);
    // docs/141: the total of the floor areas is the 延べ面積; the 建築面積 under it.
    const QStringList totals{tr("合計（延べ面積）"), area(areas.enclosedTotal), QString(), QString(), area(areas.roomCentreTotal), QString(),
                             area(areas.slabTotal), allKnown ? area(areas.legalTotal) : tr("未評価")};
    for (int c = 0; c < totals.size(); ++c) table->setItem(last, c, new QTableWidgetItem(totals[c]));
    // docs/162: the total the floor area ratio is worked out from.
    table->setItem(last + 1, 0, new QTableWidgetItem(tr("容積率の算定の延べ面積")));
    table->setItem(last + 1, 7, new QTableWidgetItem(areas.ratioKnown ? area(areas.ratioTotal) : tr("未評価")));
    table->setItem(last + 2, 0, new QTableWidgetItem(tr("建築面積")));
    table->setItem(last + 2, 7, new QTableWidgetItem(areas.buildingKnown ? area(areas.buildingArea) : tr("未評価")));
    table->resizeColumnsToContents();
    int unreadable = 0;
    for (const doc::AreaRow& r : areas.rows) unreadable += r.unreadableWalls;
    QString text = tr("モデルから測った面積です。「壁で囲まれた面積」は、その階に立つ壁（壁ツールの壁）が囲む所の全部（室を置いていない所も含む）。"
                      "法の床面積・延べ面積・建築面積は、下の決まりで出しました（確認申請に使う時は、特定行政庁・確認検査機関の取扱いを確かめます）。");
    for (const std::string& n : areas.legalNotes) text += QStringLiteral("\n") + QString::fromStdString(n);
    if (unreadable > 0) text += tr("\n形を直接変えた壁が %1 枚あり、壁として読んでいません（面積に入っていない所があるかもしれません）。").arg(unreadable);
    box->addWidget(table, 1);
    box->addWidget(note("areaTableNote", text));
    auto* evidence = new QPushButton(tr("求積図を見る…"));
    connect(evidence, &QPushButton::clicked, this, &MainWindow::showAreaEvidence);
    box->addWidget(evidence, 0, Qt::AlignLeft);
    auto* basements = new QPushButton(tr("地階の判定…"));  // A4-4
    basements->setObjectName(QStringLiteral("areaTableBasements"));
    connect(basements, &QPushButton::clicked, this, &MainWindow::showBasementDialog);
    box->addWidget(basements, 0, Qt::AlignLeft);
    tabs->addTab(page, tr("面積の表"));
  }
  {
    // docs/115: the finishes given on the rooms (in each room's properties).
    const draw::Table finishes = keptScheduleTable(document, 3);
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    QStringList headers;
    for (const std::string& h : finishes.headers) headers << QString::fromStdString(h);
    auto* table = makeTable("finishTable", headers, static_cast<int>(finishes.rows.size()));
    for (int row = 0; row < static_cast<int>(finishes.rows.size()); ++row)
      for (int c = 0; c < static_cast<int>(finishes.rows[static_cast<std::size_t>(row)].size()); ++c)
        table->setItem(row, c, new QTableWidgetItem(QString::fromStdString(finishes.rows[static_cast<std::size_t>(row)][static_cast<std::size_t>(c)])));
    table->resizeColumnsToContents();
    connect(table, &QTableWidget::cellClicked, this, [this, rooms](int row, int) {
      if (row >= 0 && row < static_cast<int>(rooms.rows.size())) setSelection({rooms.rows[static_cast<std::size_t>(row)].id});
    });
    box->addWidget(table, 1);
    box->addWidget(note("finishTableNote", tr("用途・床・壁・天井・天井高・下地・巾木・廻り縁は、室を選んでプロパティで入れます。「未入力」は、まだ入れていない所です。")));
    tabs->addTab(page, tr("仕上げ表"));
  }
  {
    // docs/136: the types of floors and roofs (type names given in their properties).
    const draw::Table types = keptScheduleTable(document, 4);
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    QStringList headers;
    for (const std::string& h : types.headers) headers << QString::fromStdString(h);
    auto* table = makeTable("typeTable", headers, static_cast<int>(types.rows.size()));
    for (int row = 0; row < static_cast<int>(types.rows.size()); ++row)
      for (int c = 0; c < static_cast<int>(types.rows[static_cast<std::size_t>(row)].size()); ++c)
        table->setItem(row, c, new QTableWidgetItem(QString::fromStdString(types.rows[static_cast<std::size_t>(row)][static_cast<std::size_t>(c)])));
    table->resizeColumnsToContents();
    // A row clicked: those of that type selected.
    connect(table, &QTableWidget::cellClicked, this, [this, types](int row, int) {
      if (row < 0 || row >= static_cast<int>(types.rows.size())) return;
      const std::string name = types.rows[static_cast<std::size_t>(row)][0];
      const std::string part = types.rows[static_cast<std::size_t>(row)][1] == "屋根" ? "roof" : "slab";
      std::vector<doc::ObjectId> ids;
      for (const doc::Object& o : modeler_.document().objects()) {
        const auto n = o.attributes.find("type_name");
        const auto k = o.attributes.find("kind");
        if (n != o.attributes.end() && n->second == name && k != o.attributes.end() && k->second == part) ids.push_back(o.id);
      }
      setSelection(ids);
    });
    QString text;
    for (const std::string& n : types.notes) text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + QString::fromStdString(n);
    box->addWidget(table, 1);
    box->addWidget(note("typeTableNote", text));
    tabs->addTab(page, tr("種類の表"));
  }
  {
    // docs/172: the quantities of the layers of walls, floors and roofs.
    const draw::Table layers = keptScheduleTable(document, 5);
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    QStringList headers;
    for (const std::string& h : layers.headers) headers << QString::fromStdString(h);
    auto* table = makeTable("layerQuantityTable", headers, static_cast<int>(layers.rows.size()));
    for (int row = 0; row < static_cast<int>(layers.rows.size()); ++row)
      for (int c = 0; c < static_cast<int>(layers.rows[static_cast<std::size_t>(row)].size()); ++c)
        table->setItem(row, c, new QTableWidgetItem(QString::fromStdString(layers.rows[static_cast<std::size_t>(row)][static_cast<std::size_t>(c)])));
    table->resizeColumnsToContents();
    QString text;
    for (const std::string& n : layers.notes) text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + QString::fromStdString(n);
    box->addWidget(table, 1);
    box->addWidget(note("layerQuantityNote", text));
    tabs->addTab(page, tr("層の数量"));
  }
  {
    // docs/207: daylight and ventilation of the rooms given a kind (tab 6 = table 6 for the CSV).
    const draw::Table light = keptScheduleTable(document, 6);
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    QStringList headers;
    for (const std::string& h : light.headers) headers << QString::fromStdString(h);
    auto* table = makeTable("daylightTable", headers, static_cast<int>(light.rows.size()));
    for (int row = 0; row < static_cast<int>(light.rows.size()); ++row)
      for (int c = 0; c < static_cast<int>(light.rows[static_cast<std::size_t>(row)].size()); ++c)
        table->setItem(row, c, new QTableWidgetItem(QString::fromStdString(light.rows[static_cast<std::size_t>(row)][static_cast<std::size_t>(c)])));
    table->resizeColumnsToContents();
    QString text = light.rows.empty() ? tr("居室の区分を入れた室がありません（室のプロパティの「居室の区分」）。\n") : QString();
    for (const std::string& n : light.notes) text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + QString::fromStdString(n);
    box->addWidget(table, 1);
    box->addWidget(note("daylightTableNote", text));
    tabs->addTab(page, tr("採光・換気"));
  }
  // docs/208: the wall quantity forms (tabs 7-9 = tables 7-9 for the CSV).
  for (const auto& [which, name, label] : {std::tuple<int, const char*, QString>{7, "wallQuantityTable", tr("壁量計算表")},
                                         std::tuple<int, const char*, QString>{8, "bracingWallTable", tr("耐力壁")},
                                         std::tuple<int, const char*, QString>{9, "quarterTable", tr("四分割")},
                                         std::tuple<int, const char*, QString>{10, "summaryTable", tr("計画概要")},
                                         std::tuple<int, const char*, QString>{11, "energyTable", tr("省エネ仕様")},
                                         std::tuple<int, const char*, QString>{12, "bracingSpecTable", tr("耐力壁仕様")},  // docs/332
                                         std::tuple<int, const char*, QString>{13, "existingWallTable", tr("存在壁量")},
                                         // docs/366 (A6-5): the air's way (docs/338) and the N値 table (docs/358) too; the tab's
                                         // place is the table's number (the CSV and drawing buttons take it), so both go in.
                                         std::tuple<int, const char*, QString>{14, "airPathTable", tr("換気経路")},
                                         std::tuple<int, const char*, QString>{15, "columnJointTable", tr("柱頭柱脚金物")},
                                         std::tuple<int, const char*, QString>{16, "ventilationCalcTable", tr("換気能力")},  // A2-6
                                         // docs/lanes/energy1.md (A3-2 段1): the envelope's input table and the floor areas.
                                         std::tuple<int, const char*, QString>{17, "envelopeInputTable", tr("外皮の入力")},
                                         std::tuple<int, const char*, QString>{18, "floorAreaClassTable", tr("床面積の区分")},
                                         // docs/lanes/energy2b.md (A3-2 段2): UA・ηAC (参考値), the parts by heat loss.
                                         std::tuple<int, const char*, QString>{19, "envelopePerformanceTable", tr("外皮の参考計算")}}) {
    const draw::Table form = keptScheduleTable(document, which);
    auto* page = new QWidget;
    auto* box = new QVBoxLayout(page);
    QStringList headers;
    for (const std::string& h : form.headers) headers << QString::fromStdString(h);
    auto* table = makeTable(name, headers, static_cast<int>(form.rows.size()));
    for (int row = 0; row < static_cast<int>(form.rows.size()); ++row)
      for (int c = 0; c < static_cast<int>(form.rows[static_cast<std::size_t>(row)].size()); ++c)
        table->setItem(row, c, new QTableWidgetItem(QString::fromStdString(form.rows[static_cast<std::size_t>(row)][static_cast<std::size_t>(c)])));
    table->resizeColumnsToContents();
    QString text = !form.rows.empty() ? QString()
                   : which == 11      ? tr("断熱・建具の性能がまだ入っていません（壁・床・屋根を選んで ツール › 設定 › 選んだ壁・床・屋根の断熱...、窓を選んで属性の開口の「性能...」）。\n")
                   : which == 14      ? tr("給気口・換気扇がまだ置かれていません（建築のツールバーの「機器」で平面に置きます）。\n")
                   : which == 15      ? tr("N値の計算の結果がありません（木造架構と、壁量の計算の入力）。\n")
                   : which == 16      ? tr("換気能力の計算の入力がありません（室のプロパティの「能力の計算…」）。\n")
                   : which == 17      ? tr("外皮の部位（外壁・床・天井・屋根）がまだありません。\n")
                   : which == 18      ? tr("閉じた室がまだありません（室ツール）。\n")
                   : which == 19      ? tr("外皮の部位（外壁・床・天井・屋根）がまだありません。\n")
                                      : tr("壁量の計算の入力がありません（木造 › 木造の壁量... の窓で入れます）。\n");
    for (const std::string& n : form.notes) text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + QString::fromStdString(n);
    box->addWidget(table, 1);
    box->addWidget(note((std::string(name) + "Note").c_str(), text));
    tabs->addTab(page, label);
    if (which == 17 || which == 19) {
      // docs/lanes/energy2b.md: UA・ηAC (参考値) and the parts losing the most heat, on top of the input table and the
      // reference calculation; from the input table one button to the parts by heat loss.
      const doc::EnvelopePerformance perf = doc::envelopePerformance(document);
      QString line = QString::fromStdString(doc::envelopePerformanceSummary(perf));
      if (const std::string top = doc::envelopeTopLosses(perf); !top.empty())
        line += QStringLiteral("\n") + QString::fromStdString(top);
      auto* summary = new QLabel(line);
      summary->setObjectName(which == 17 ? QStringLiteral("envelopeInputSummary") : QStringLiteral("envelopePerformanceSummary"));
      summary->setWordWrap(true);
      QFont bold = summary->font();
      bold.setBold(true);
      summary->setFont(bold);
      box->insertWidget(0, summary);
      // docs/lanes/energy4.md (A3-2 段3): the two ways to the national web program, next to the values they are about.
      auto* ways = new QHBoxLayout;
      if (which == 17) {
        auto* go = new QPushButton(tr("熱の逃げの大きい順を見る（外皮の参考計算）"));
        go->setObjectName(QStringLiteral("envelopePerformanceOpen"));
        connect(go, &QPushButton::clicked, tabs, [tabs] { tabs->setCurrentIndex(19); });
        ways->addWidget(go);
      }
      auto* web = new QPushButton(tr("Web プログラムで計算する（送る）…"));
      web->setObjectName(which == 17 ? QStringLiteral("envelopeWebOpen17") : QStringLiteral("envelopeWebOpen19"));
      web->setToolTip(tr("国の Web プログラム（外皮性能の計算プログラム）の API へ送って、正式な値（UA・ηAC）を受け取ります。送る前に、送る値と送り先を見せます"));
      connect(web, &QPushButton::clicked, &dialog, [this] { showEnergyWebDialog(); });
      auto* xml = new QPushButton(tr("XML を書き出す…"));
      xml->setObjectName(which == 17 ? QStringLiteral("envelopeXmlExport17") : QStringLiteral("envelopeXmlExport19"));
      xml->setToolTip(tr("同じ値を外皮の XML（Ver.3.11.0）としてファイルに保存します（送りません）"));
      connect(xml, &QPushButton::clicked, &dialog, [this, &dialog] { writeEnvelopeXml(&dialog); });
      ways->addWidget(web);
      ways->addWidget(xml);
      ways->addStretch(1);
      box->insertLayout(1, ways);
    }
    if (which == 17 || which == 18 || which == 19) {
      // docs/lanes/energy1.md: a row selects its part (an opening: its wall; a room); double-click or the button below
      // takes in what the row still needs, right there; the table is read again after. docs/lanes/energy2b.md: a row of
      // the reference calculation takes in its part's row of the input table (17).
      const std::vector<doc::ObjectId> targets =
          which == 19 ? doc::envelopePerformanceTargets(document) : doc::envelopeTableTargets(document, which);
      const std::vector<int> inputRows = which == 19 ? doc::envelopePerformanceInputRows(document) : std::vector<int>{};
      connect(table, &QTableWidget::cellClicked, this, [this, targets](int row, int) {
        if (row >= 0 && row < static_cast<int>(targets.size()) && !targets[static_cast<std::size_t>(row)].empty())
          setSelection({targets[static_cast<std::size_t>(row)]});
      });
      setEnvelopeTableTips(table, which);
      const auto take = [this, table, which, &dialog, targets, inputRows](int row) {
        if (row < 0 || row >= static_cast<int>(targets.size()) ||
            (which == 19 && inputRows[static_cast<std::size_t>(row)] < 0)) {
          setStatus(tr("入れる行（部位・室）を選びます"));
          return;
        }
        if (editEnvelopeRow(which == 19 ? 17 : which, which == 19 ? inputRows[static_cast<std::size_t>(row)] : row, &dialog)) {
          dialog.done(0);
          QTimer::singleShot(0, this, [this, which] { showScheduleTab(which); });
        }
      };
      connect(table, &QTableWidget::cellDoubleClicked, this, [take](int row, int) { take(row); });
      auto* edit = new QPushButton(which == 18 ? tr("この室の種類を選ぶ…") : tr("この行を入れる…"));
      edit->setObjectName(which == 17   ? QStringLiteral("envelopeRowEdit")
                          : which == 19 ? QStringLiteral("envelopePerformanceRowEdit")
                                        : QStringLiteral("floorAreaRowEdit"));
      edit->setToolTip(tr("選んだ行の足りない値（未入力の列）を、ここで入れます"));
      connect(edit, &QPushButton::clicked, this, [take, table] { take(table->currentRow()); });
      if (which == 17 || which == 18) {
        // Lane blankwalk5: the rows that still lack a value stood among some forty, and the table opened at its top.
        const auto lacking = [table] {
          std::vector<int> rows;
          for (int r = 0; r < table->rowCount(); ++r)
            for (int c = 0; c < table->columnCount(); ++c)
              if (const auto* cell = table->item(r, c);
                  cell && (cell->text().contains(QStringLiteral("未入力")) ||
                           // (the column 「未入力」 names what is lacking)
                           (!cell->text().isEmpty() && table->horizontalHeaderItem(c) && table->horizontalHeaderItem(c)->text() == QStringLiteral("未入力")))) {
                rows.push_back(r);
                break;
              }
          return rows;
        };
        // (lane base522: with nothing picked only shown. Picking the row took the row 「この場所を見る」 had come back to on
        // another table with it, and every window of tables opened with a row picked on a table not seen.)
        const auto goNext = [table, lacking](bool pick) {
          const auto rows = lacking();
          if (rows.empty() || (!pick && table->currentRow() >= 0)) return;
          const auto next = pick ? std::upper_bound(rows.begin(), rows.end(), table->currentRow()) : rows.begin();
          const int row = next == rows.end() ? rows.front() : *next;
          if (pick) table->setCurrentCell(row, 0);
          table->scrollToItem(table->item(row, 0), QAbstractItemView::PositionAtCenter);
        };
        const int count = static_cast<int>(lacking().size());
        auto* line = new QHBoxLayout;
        auto* next = new QPushButton(count > 0 ? tr("次の未入力へ（残り %1 行）").arg(count) : tr("未入力の行はありません"));
        next->setObjectName(which == 17 ? QStringLiteral("envelopeNextOpen") : QStringLiteral("floorAreaNextOpen"));
        next->setEnabled(count > 0);
        connect(next, &QPushButton::clicked, this, [goNext] { goNext(true); });
        line->addWidget(edit);
        line->addWidget(next);
        line->addStretch();
        box->addLayout(line);
        if (count > 0) {
          const auto seen = [tabs, table, goNext] {
            if (tabs->currentWidget() && tabs->currentWidget()->isAncestorOf(table)) goNext(false);
          };
          QTimer::singleShot(0, table, seen);
          connect(tabs, &QTabWidget::currentChanged, table, [table, seen] { QTimer::singleShot(0, table, seen); });
        }
      } else {
        box->addWidget(edit, 0, Qt::AlignLeft);
      }
    }
  }
  if (scheduleTab_ >= 0 && scheduleTab_ < tabs->count()) tabs->setCurrentIndex(scheduleTab_);  // docs/lanes/energy1.md
  scheduleTab_ = -1;
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
  auto* save = buttons->addButton(tr("この表を CSV に保存..."), QDialogButtonBox::ActionRole);
  save->setObjectName(QStringLiteral("scheduleSaveCsv"));
  connect(save, &QPushButton::clicked, &dialog, [this, tabs, &dialog] {
    // docs/332: the tab's own name (the list of six names ran out at the seventh tab).
    const QString name = tabs->tabText(tabs->currentIndex()).remove(QLatin1Char('&'));
    const QString path = QFileDialog::getSaveFileName(&dialog, tr("表を CSV に保存"), name + QStringLiteral(".csv"),
                                                      tr("CSV (*.csv)"));
    if (!path.isEmpty()) saveScheduleCsv(tabs->currentIndex(), path);
  });
  auto* drawing = buttons->addButton(tr("この表を図面に保存..."), QDialogButtonBox::ActionRole);
  drawing->setObjectName(QStringLiteral("scheduleSaveDrawing"));
  connect(drawing, &QPushButton::clicked, &dialog, [this, tabs, &dialog] {
    // docs/332: the tab's own name (the list of six names ran out at the seventh tab).
    const QString name = tabs->tabText(tabs->currentIndex()).remove(QLatin1Char('&'));
    const QString path = QFileDialog::getSaveFileName(&dialog, tr("表を図面に保存"), name + QStringLiteral(".pdf"),
                                                      tr("PDF (*.pdf);;DXF (*.dxf);;Jw_cad (*.jww)"));
    if (!path.isEmpty()) saveScheduleDrawing(tabs->currentIndex(), path);
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);
  arrangeSchedules(&dialog, tabs);  // lane uiwin5
  addShowPlace(&dialog, buttons, tabs);
  dialog.exec();
}

void MainWindow::showRoomsDialog() {
  const std::vector<doc::RoomInfo> rooms = modeler_.rooms();
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("roomsDialog"));
  dialog.setWindowTitle(tr("室の一覧と面積"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* table = new QTableWidget(static_cast<int>(rooms.size()), 5, &dialog);
  table->setObjectName(QStringLiteral("roomsTable"));
  table->setHorizontalHeaderLabels({tr("室名"), tr("階"), tr("壁芯 ㎡"), tr("内法 ㎡"), tr("状態")});
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  double centre = 0.0, inner = 0.0;
  int notCounted = 0, innerMissing = 0;
  for (int row = 0; row < static_cast<int>(rooms.size()); ++row) {
    const doc::RoomInfo& r = rooms[static_cast<std::size_t>(row)];
    QString level = tr("—");
    for (const doc::FloorLevel& l : modeler_.levels())
      if (l.id == r.level) level = QString::fromStdString(l.name);
    const bool counted = r.closed && r.problem.empty();
    auto cell = [&](int column, const QString& text) { table->setItem(row, column, new QTableWidgetItem(text)); };
    cell(0, QString::fromStdString(r.name));
    cell(1, level);
    cell(2, r.closed ? QString::number(r.centreArea / 1e6, 'f', 2) : tr("—"));
    cell(3, r.closed ? (r.innerKnown ? QString::number(r.innerArea / 1e6, 'f', 2) : tr("未評価")) : tr("—"));
    cell(4, counted ? tr("閉じている") : !r.closed ? tr("閉じていない") : tr("ほかの室と同じ場所"));
    if (counted) {
      centre += r.centreArea;
      if (r.innerKnown) inner += r.innerArea;
      else ++innerMissing;
    } else {
      ++notCounted;
    }
  }
  table->resizeColumnsToContents();
  layout->addWidget(table);
  QString sum = tr("合計（閉じている室だけ）: 壁芯 %1 ㎡").arg(centre / 1e6, 0, 'f', 2);
  sum += innerMissing == 0 ? tr(" ／ 内法 %1 ㎡").arg(inner / 1e6, 0, 'f', 2)
                           : tr(" ／ 内法は %1 室が未評価のため合計しません").arg(innerMissing);
  if (notCounted > 0) sum += tr("\n合計に入れていない室: %1（閉じていない・同じ場所）").arg(notCounted);
  sum += tr("\n壁芯＝壁を描いた線の内側、内法＝壁の面の内側。法の床面積（算入・不算入の決まり）ではありません。");
  auto* total = new QLabel(sum, &dialog);
  total->setObjectName(QStringLiteral("roomsTotal"));
  total->setWordWrap(true);
  layout->addWidget(total);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  layout->addWidget(buttons);
  connect(table, &QTableWidget::cellClicked, this, [this, rooms](int row, int) {
    if (row >= 0 && row < static_cast<int>(rooms.size())) setSelection({rooms[static_cast<std::size_t>(row)].id});
  });
  markStates(table);  // lane uiwin5
  auto* show = addShowPlace(&dialog, buttons);
  connect(table, &QTableWidget::cellDoubleClicked, show, [show] { show->click(); });
  dialog.resize(640, 520);
  dialog.exec();
}

// docs/lanes/compare8.md: a size of the opening selected changed: it is selected still (its faces are new ones, and the selection fell
// back to the wall), so that the next size can be given.
bool MainWindow::keepingOpening(const doc::ObjectId& host, int index, const std::function<bool()>& change) {
  std::string opening;
  if (const auto at = selectedOpeningOf(*this); at && at->first == host && static_cast<int>(at->second) == index)
    if (const auto all = modeler_.openings(host))
      for (const auto& o : *all)
        if (static_cast<int>(o.index) == index) opening = o.id;
  if (!change()) return false;
  if (opening.empty()) return true;
  viewport_->syncNow();
  const auto now = modeler_.openingIndices(host, {opening});
  if (!now || now->empty()) return true;
  if (const std::vector<ElementRef> hole = openingHoleFaces(*this, host, now->front()); !hole.empty()) setElementSelection(hole);
  return true;
}

bool MainWindow::resizeOpening(const doc::ObjectId& host, int index, double width, double height) {
  if (index < 1) return false;  // numbered from 1
  const Status s = modeler_.setOpeningSize(host, {static_cast<std::size_t>(index)}, width, height);
  if (!s) {
    reportError(tr("開口のサイズを変更できません: %1").arg(QString::fromStdString(s.message())));
    return false;
  }
  return true;
}

bool MainWindow::slopeOpening(const doc::ObjectId& host, int index, double left, double right) {
  if (index < 1) return false;
  const Status s = modeler_.setOpeningTop(host, {static_cast<std::size_t>(index)}, left, right);
  if (!s) {
    reportError(tr("開口の上の辺を変えられません: %1").arg(QString::fromStdString(s.message())));
    return false;
  }
  return true;
}

bool MainWindow::placeOpening(const doc::ObjectId& host, int index, double offset, double sill) {
  if (index < 1) return false;
  const Status s = modeler_.placeOpening(host, static_cast<std::size_t>(index), offset, sill);
  if (!s) {
    reportError(tr("開口を動かせません: %1").arg(QString::fromStdString(s.message())));
    return false;
  }
  return true;
}

bool MainWindow::removeOpening(const doc::ObjectId& host, int index) {
  if (index < 1) return false;
  const Status s = modeler_.removeOpenings(host, {static_cast<std::size_t>(index)});
  if (!s) {
    reportError(tr("開口を削除できません: %1").arg(QString::fromStdString(s.message())));
    return false;
  }
  return true;
}

bool MainWindow::assignLevelsFromText(const QString& text) {
  std::vector<doc::Modeler::Level> levels;
  for (const QString& part : text.split(QRegularExpression(QStringLiteral("[,\\n、]")), Qt::SkipEmptyParts)) {
    const int eq = part.indexOf(QLatin1Char('='));
    const QString name = part.left(eq).trimmed();
    const auto z = eq > 0 ? units::parseLength(part.mid(eq + 1).trimmed().toStdString()) : std::nullopt;
    if (name.isEmpty() || !z) {
      reportError(tr("「%1」を読めません（例: 1F=0, 2F=3000）").arg(part.trimmed()));
      return false;
    }
    levels.push_back({name.toStdString(), *z});
  }
  if (levels.empty()) {
    reportError(tr("階を 1 つ以上入力します（例: 1F=0, 2F=3000）"));
    return false;
  }
  const auto r = modeler_.assignLevels(selection_, levels);
  if (!r) {
    reportError(QString::fromStdString(r.error()));
    return false;
  }
  setStatus(tr("%1 個に階を割り当てました（属性 level）").arg(r.value().size()));
  return true;
}

void MainWindow::showLevelsDialog() {
  bool ok = false;
  const QString text = QInputDialog::getText(
      this, tr("階を割り当て"),
      tr("階の名前と床の高さ（例: 1F=0, 2F=3000, RF=6000）\n選んだ物（なければ全体）の一番低い点で決めます"),
      QLineEdit::Normal, QStringLiteral("1F=0, 2F=3000"), &ok);
  if (ok) assignLevelsFromText(text);
}

bool MainWindow::alignSelection(int axis, int edge) {
  if (selection_.size() < 2) {
    reportError(tr("2 つ以上選びます（最初に選んだ物に揃えます）"));
    return false;
  }
  if (!report(modeler_.align(selection_, axis, edge))) return false;
  setStatus(tr("%1 個を整列しました").arg(selection_.size() - 1));
  return true;
}

void MainWindow::commitMeasurement() {
  // Lane modeltools1: a value set in the box without keys counts as typed too (only for the line, whose bare Enter is new).
  const bool typed = userTyping_ || (active_ == lineTool_.get() && measurement_->text() != shownValue_);
  shownValue_ = measurement_->text();
  viewport_->setTipValue(QString());
  QString text = measurement_->text().trimmed();
  // Typed with a Japanese IME: full-width digits, signs and unit letters
  // and the ideographic comma read as the plain ones ("３０００，" =
  // "3000,"); only for values (a note's text stays as typed).
  QString plain = text;
  for (QChar& c : plain) {
    const char16_t u = c.unicode();
    if (u >= 0xFF01 && u <= 0xFF5E) c = QChar(u - 0xFEE0);
    if (u == 0x3000) c = QLatin1Char(' ');
    if (u == 0x3001) c = QLatin1Char(',');  // 、
    if (u == 0x2212) c = QLatin1Char('-');  // − minus sign
  }
  static const QRegularExpression value(QStringLiteral("^[0-9\\s.,;+\\-*/xXmMcCsS\\[\\]<>]*$"));
  if (plain != text && value.match(plain).hasMatch()) text = plain;
  userTyping_ = false;
  // Enter without typing finishes a wall run / slab outline (the box only
  // shows the current length then).
  if (!typed && (active_ == lineTool_.get() || active_ == wallTool_.get() || active_ == slabTool_.get() || active_ == roofTool_.get() || active_ == stairTool_.get() ||
                 active_ == memberTool_.get() || active_ == fenceTool_.get() || active_ == exteriorTool_.get() || active_ == pipeRunTool_.get() ||
                 dynamic_cast<SurfaceTool*>(active_))) {
    viewport_->toolCall([&] { active_->applyMeasurement(QString()); });
    refreshConstraints();
    viewport_->setFocus();
    return;
  }
  if (text.isEmpty() || !active_) return;
  if (typed && typedRoofPitch(text)) {
    viewport_->setFocus();
    return;
  }
  viewport_->toolCall([&] { active_->applyMeasurement(text); });
  refreshConstraints();
  viewport_->setFocus();
}

void MainWindow::showTyped() {
  viewport_->setTipValue(measurement_->text().isEmpty() ? QString() : tr("入力 %1").arg(measurement_->text()));
}

bool MainWindow::takeBackInput() {
  if (!active_ || !active_->underway()) return false;
  userTyping_ = false;
  measurementFresh_ = true;  // a number half typed goes with it
  shownValue_ = measurement_->text();
  viewport_->setTipValue(QString());
  if (!active_->takeBackPoint()) {
    dropInput();
    setStatus(tr("いまの操作をやめました（もう一度 Ctrl+Z で、その前の操作を戻します）"));
  }
  refreshConstraints();
  return true;
}

void MainWindow::dropInput() {
  if (!active_) return;
  userTyping_ = false;
  // Point by point first: the line's cancel keeps what was drawn.
  for (int guard = 0; guard < 10000 && active_->underway() && active_->takeBackPoint(); ++guard) {}
  active_->cancel();
  active_->activate();
  refreshConstraints();
}

QMenu* MainWindow::buildDrawingMenu() {
  auto* menu = new QMenu(this);
  menu->setObjectName(QStringLiteral("drawingMenu"));
  if (active_->canFinishHere()) {
    menu->addAction(tr("ここで終える（Enter）"), this, [this] {
      if (!active_ || !active_->canFinishHere()) return;
      userTyping_ = false;
      shownValue_ = measurement_->text();
      QKeyEvent key(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);  // as the key does it, each tool its own way
      QApplication::sendEvent(viewport_, &key);
    })->setObjectName(QStringLiteral("drawingFinishAction"));
  }
  menu->addAction(tr("1 つ戻す（Ctrl+Z）"), this, [this] { takeBackInput(); })
      ->setObjectName(QStringLiteral("drawingBackAction"));
  menu->addAction(tr("やめる"), this, [this] { dropInput(); })->setObjectName(QStringLiteral("drawingDropAction"));
  menu->addSeparator();
  menu->addAction(tr("全体表示"), this, [this] { viewport_->fitAll(); });
  return menu;
}

void MainWindow::undo() {
  // Lane modeltools1: while something is being drawn, Ctrl+Z is about that: it used to drop all of it and undo the step
  // before as well.
  if (takeBackInput()) return;
  if (active_) active_->cancel();
  modeler_.undo();
  syncEditContext();
  if (active_) active_->activate();
}

void MainWindow::redo() {
  if (active_ && active_->underway()) {  // lane modeltools1: a line half drawn was kept, and what was to be redone was gone
    setStatus(tr("作図の途中です。Enter で終えるか Esc でやめてから、やり直します"));
    return;
  }
  if (active_) active_->cancel();
  modeler_.redo();
  syncEditContext();
  if (active_) active_->activate();
}

void MainWindow::syncEditContext() {
  // Undo/redo can remove the group being edited (e.g. entering a component).
  const doc::ObjectId group = modeler_.activeGroup();
  if (group.empty() || modeler_.document().find(group)) return;
  modeler_.setActiveGroup({});
  contextLabel_->hide();
  viewport_->setEditContext({});
}

std::vector<doc::DeleteTarget> MainWindow::selectionTargets() const {
  // Per object: the faces and edges picked on it, or the whole object
  // (picked as an object: group, component, triple-click, box selection).
  std::map<doc::ObjectId, doc::DeleteTarget> byObject;
  for (const ElementRef& e : elements_) {
    const TopoDS_Shape shape = viewport_->elementShape(e);
    if (shape.IsNull()) continue;
    doc::DeleteTarget& t = byObject[e.objectId];
    t.id = e.objectId;
    if (e.type == TopAbs_FACE) {
      t.faces.push_back(TopoDS::Face(shape));
    } else {
      t.edges.push_back(TopoDS::Edge(shape));
    }
  }
  std::vector<doc::DeleteTarget> targets;
  for (const doc::ObjectId& id : selection_) {
    auto it = byObject.find(id);
    if (it == byObject.end()) {
      targets.push_back(doc::DeleteTarget{id, true, {}, {}});
      continue;
    }
    // Every face and edge picked: the object as a whole.
    const auto all = viewport_->allElements(id);
    const bool complete = !all.empty() && std::all_of(all.begin(), all.end(), [this](const ElementRef& el) {
      return std::find(elements_.begin(), elements_.end(), el) != elements_.end();
    });
    if (complete) it->second = doc::DeleteTarget{id, true, {}, {}};
    targets.push_back(it->second);
  }
  return targets;
}

bool MainWindow::partOfObjectsSelected() const {
  const auto targets = selectionTargets();
  return std::any_of(targets.begin(), targets.end(), [](const doc::DeleteTarget& t) { return !t.whole; });
}

void MainWindow::deleteSelection() {
  if (deleteChosenPile()) return;  // lane pile3: Delete with the pile tool takes the chosen pile away
  if (selection_.empty()) {
    setStatus(tr("何も選ばれていません。消す物を選択ツールでクリックしてから削除します"));
    return;
  }
  // What is selected, resolved now (selectionTargets). One shared Modeler
  // call (also the API's "delete"): one undo step, all or nothing, the
  // reason when refused.
  const std::vector<doc::DeleteTarget> targets = selectionTargets();
  const auto outcome = modeler_.deleteSelection(targets);
  if (!outcome) {
    reportError(tr("削除できませんでした: %1").arg(userMessage(QString::fromStdString(outcome.error()))));
    return;
  }
  setSelection({});
  bool opened = false;
  for (const doc::DeleteTarget& t : targets) {
    const doc::Object* o = modeler_.document().find(t.id);
    opened |= o && o->kind() == doc::ObjectKind::Shell;
  }
  QString status = tr("削除しました");
  if (outcome->openings > 0) status = tr("開口を %1 つふさぎました（壁はそのまま。ほかの開口の建具・寸法は変わりません）").arg(outcome->openings);
  if (!outcome->lines.empty()) status += tr("（面の輪郭は線として残っています）");
  if (outcome->merged > 0) status += tr("（%1 本の線を消して面をつなげました）").arg(outcome->merged);
  if (const auto* step = modeler_.history().lastCommand())  // lane detailrest2: pipes left without their fixture
    if (const auto left = doc::runsCutLooseText(doc::runsCutLoose(*step)); !left.empty()) status += tr("。%1").arg(QString::fromStdString(left));
  if (opened) status += tr("。開いた形状はそのまま編集を続けられます（編集 > 穴をふさぐ でソリッドに戻すこともできます）");
  setStatus(status);
}

// docs/lanes/uxreview1.md: a command on what is selected, with nothing selected, did nothing and said nothing.
bool MainWindow::nothingChosen(const QString& words) {
  if (!selection_.empty()) return false;
  reportError(words);
  return true;
}

bool MainWindow::report(const Status& status) {
  if (!status) reportError(QString::fromStdString(status.message()));
  return status.ok();
}

void MainWindow::selectAll() {
  std::vector<doc::ObjectId> roots;
  for (const doc::Object& o : modeler_.document().objects()) {
    if (o.parent.empty()) roots.push_back(o.id);
  }
  setSelection(roots);
  setStatus(roots.empty() ? tr("選べる物がまだありません") : tr("%1 個を選択しました").arg(roots.size()));
}

void MainWindow::groupSelection() {
  if (partOfObjectsSelected()) {
    reportError(tr("選んだ面・辺だけをグループにすることはまだできません。オブジェクト全体を選びます（トリプルクリック）"));
    return;
  }
  auto id = modeler_.group(selection_);
  if (!id) {
    reportError(tr("グループ化できません: %1").arg(QString::fromStdString(id.error())));
    return;
  }
  setSelection({id.value()});
}

void MainWindow::ungroupSelection() {
  if (nothingChosen(tr("グループ解除する物を選択します"))) return;
  std::vector<doc::ObjectId> children;
  bool any = false;
  UndoStep step(modeler_, "Ungroup");  // lane mcpaudit2: several groups, one Ctrl+Z
  for (const doc::ObjectId& id : selection_) {
    const doc::Object* o = modeler_.document().find(id);
    if (!o || o->kind() != doc::ObjectKind::Group) continue;
    any = true;
    for (const doc::ObjectId& c : modeler_.document().children(id)) children.push_back(c);
    report(modeler_.ungroup(id));
  }
  step.keep();
  if (!any) {
    setStatus(tr("選んだ物はグループではありません（コンポーネントは 編集 › 分解）"));
    return;
  }
  setSelection(children);
}

void MainWindow::makeComponent() {
  if (partOfObjectsSelected()) {
    reportError(tr("選んだ面・辺だけをコンポーネントにすることはまだできません。オブジェクト全体を選びます（トリプルクリック）"));
    return;
  }
  auto id = modeler_.makeComponent(selection_);
  if (!id) {
    reportError(tr("コンポーネントを作成できません: %1").arg(QString::fromStdString(id.error())));
    return;
  }
  setSelection({id.value()});
}

void MainWindow::explodeSelection() {
  if (nothingChosen(tr("分解するコンポーネントかグループを選択します"))) return;
  if (std::none_of(selection_.begin(), selection_.end(), [this](const doc::ObjectId& id) {
        const doc::Object* o = modeler_.document().find(id);
        return o && (o->kind() == doc::ObjectKind::Instance || o->kind() == doc::ObjectKind::Group);
      })) {
    setStatus(tr("選んだ物はコンポーネントでもグループでもありません（分解する中身がありません）"));
    return;
  }
  std::vector<doc::ObjectId> parts;
  UndoStep step(modeler_, "Explode");  // lane mcpaudit2: several placements, one Ctrl+Z
  for (const doc::ObjectId& id : selection_) {
    const doc::Object* o = modeler_.document().find(id);
    if (!o) continue;
    if (o->kind() == doc::ObjectKind::Instance) {
      auto exploded = modeler_.explode(id);
      if (!exploded) {
        reportError(QString::fromStdString(exploded.error()));
        continue;
      }
      parts.insert(parts.end(), exploded->begin(), exploded->end());
    } else if (o->kind() == doc::ObjectKind::Group) {
      for (const doc::ObjectId& c : modeler_.document().children(id)) parts.push_back(c);
      report(modeler_.ungroup(id));
    }
  }
  step.keep();
  setSelection(parts);
}

QMenu* MainWindow::buildContextMenu(const QPoint& pos) {
  // Lane modeltools1: while drawing, what to do with it; not the menu (and the selection) of whatever lies under the cursor.
  if (active_ && active_->underway()) return buildDrawingMenu();
  auto* menu = new QMenu(this);
  const doc::Document& document = modeler_.document();
  // What was right-clicked, at the level being edited (a group / component
  // as a whole from outside it); selected first unless already selected.
  if (const auto element = viewport_->elementAt(pos)) {
    doc::ObjectId target = element->objectId;
    const doc::ObjectId level = modeler_.activeGroup();
    for (const doc::Object* o = document.find(target); o && !o->parent.empty() && o->parent != level;
         o = document.find(o->parent)) {
      target = o->parent;
    }
    const bool selected = std::find(selection_.begin(), selection_.end(), target) != selection_.end();
    const bool elementSelected = std::find(elements_.begin(), elements_.end(), *element) != elements_.end();
    if (!selected && !elementSelected) setSelection({target});
  }
  const std::vector<doc::ObjectId> ids = selection_;
  const doc::Object* single = ids.size() == 1 ? document.find(ids.front()) : nullptr;

  if (ids.empty()) {
    menu->addAction(tr("貼り付け"), this, &MainWindow::paste);
    menu->addAction(tr("すべて選択"), this, &MainWindow::selectAll);
  } else if (std::all_of(ids.begin(), ids.end(), [&](const doc::ObjectId& id) {
               const doc::Object* o = document.find(id);
               return o && o->locked;
             })) {
    // Locked (SketchUp): selected and shown red, only unlocked from here.
    menu->addAction(tr("ロック解除"), this, [this] { report(modeler_.setLocked(selection_, false)); });
  } else {
    addPileMenuActions(menu, single);  // lane pile3: a foundation plan or a pile: 杭を置く・直す
    menu->addAction(tr("削除"), this, &MainWindow::deleteSelection);
    menu->addAction(tr("切り取り"), this, [this] { cutSelection(); });
    menu->addAction(tr("コピー"), this, [this] { copySelection(); });
    menu->addSeparator();
    // Groups and components.
    const bool curveBoundary = std::all_of(ids.begin(), ids.end(), [&](const doc::ObjectId& id) {
      const auto* o = document.find(id); return o && o->kind() == doc::ObjectKind::Curve;
    }) && std::none_of(elements_.begin(), elements_.end(), [](const ElementRef& e) { return e.type != TopAbs_EDGE; });
    if (curveBoundary) {
      menu->addAction(tr("選択した線から面を生成"), this, [this] {
        auto face = modeler_.faceFromSelection(selectionTargets());
        if (!face) { reportError(QString::fromStdString(face.error())); return; }
        setSelection({*face});
        viewport_->syncNow();
        setStatus(tr("選択した輪郭から面を作成しました（元の線図は保持しています）"));
      });
      // Rhino-style surfaces from the curves (docs/47).
      if (elements_.empty() && ids.size() >= 2 && ids.size() <= 4) {
        menu->addAction(tr("縁から面"), this, [this] { activateTool(ToolId::EdgeSurface); })
            ->setObjectName(QStringLiteral("contextEdgeSurfaceAction"));
      }
      menu->addAction(tr("パッチ（曲面）"), this, [this] { activateTool(ToolId::Patch); })
          ->setObjectName(QStringLiteral("contextPatchAction"));
      if (elements_.empty() && ids.size() >= 3) {
        menu->addAction(tr("2 レールスイープ（選んだ順: レール, レール, 断面）"), this,
                        [this] { activateTool(ToolId::Sweep2); })
            ->setObjectName(QStringLiteral("contextSweep2Action"));
      }
      menu->addSeparator();
    }
    // Edges / faces of one solid (docs/47).
    if (single && single->kind() == doc::ObjectKind::Solid && !single->locked) {
      const bool edges = !elements_.empty() && std::all_of(elements_.begin(), elements_.end(), [](const ElementRef& e) {
        return e.type == TopAbs_EDGE;
      });
      const bool faces = !elements_.empty() && std::all_of(elements_.begin(), elements_.end(), [](const ElementRef& e) {
        return e.type == TopAbs_FACE;
      });
      if (edges || elements_.empty()) {
        menu->addAction(edges ? tr("この辺をフィレット") : tr("フィレット..."), this, [this] { activateTool(ToolId::Fillet); })
            ->setObjectName(QStringLiteral("contextFilletAction"));
        menu->addAction(edges ? tr("この辺を面取り") : tr("面取り..."), this, [this] { activateTool(ToolId::Chamfer); })
            ->setObjectName(QStringLiteral("contextChamferAction"));
      }
      if (faces || elements_.empty()) {
        menu->addAction(faces ? tr("この面を開けてシェル") : tr("シェル（くり抜き）..."), this,
                        [this] { activateTool(ToolId::Shell); })
            ->setObjectName(QStringLiteral("contextShellAction"));
      }
      menu->addSeparator();
    }
    addIntersectSoftenActions(menu);  // lane intersect: 面の交差・柔らかく
    menu->addSeparator();
    menu->addAction(tr("グループ化"), this, &MainWindow::groupSelection);
    menu->addAction(tr("コンポーネントを作成"), this, &MainWindow::makeComponent);
    // Following (docs/42): only when asked, the first one picked the host.
    if (ids.size() >= 2) {
      const doc::Object* host = document.find(ids.front());
      QAction* follow = menu->addAction(
          tr("最初に選んだ「%1」に追従させる").arg(host ? QString::fromStdString(doc::shownName(host->name)) : QString()), this, [this] {
            const std::vector<doc::ObjectId> followers(selection_.begin() + 1, selection_.end());
            if (report(modeler_.setFollow(followers, selection_.front()))) {
              setStatus(tr("%1 個が「%2」に追従します（手で動かしても追従は続きます）")
                            .arg(followers.size())
                            .arg(QString::fromStdString(modeler_.document().find(selection_.front())->name)));
            }
          });
      follow->setObjectName(QStringLiteral("followFirstAction"));
    }
    if (std::any_of(ids.begin(), ids.end(), [&](const doc::ObjectId& id) {
          const doc::Object* o = document.find(id);
          return o && o->follow;
        })) {
      QAction* stop = menu->addAction(tr("追従を止める"), this, [this] { report(modeler_.setFollow(selection_, std::nullopt)); });
      stop->setObjectName(QStringLiteral("stopFollowingAction"));
    }
    // Lane frameinputs (例題I 抜-2): pieces of a generated timber frame: their section kept as the frame's input.
    {
      bool framePieces = !ids.empty();
      try {
        if (framePieces) (void)construction::frameMemberKeys(document, ids);
      } catch (const std::exception&) {
        framePieces = false;
      }
      if (framePieces) {
        menu->addAction(ids.size() == 1 ? tr("架構の部材の断面（作り直しても残す）...")
                                        : tr("架構の部材 %1 本の断面（作り直しても残す）...").arg(ids.size()),
                        this, [this] { changeFrameMemberSections(selection_); })
            ->setObjectName(QStringLiteral("frameMemberSectionAction"));
        menu->addSeparator();
      }
    }
    // Members (columns, beams): their section changed together.
    if (std::all_of(ids.begin(), ids.end(), [&](const doc::ObjectId& id) {
          const doc::Object* o = document.find(id);
          return o && std::holds_alternative<doc::LinearMember>(o->recipe.base);
        })) {
      menu->addAction(ids.size() == 1 ? tr("部材の断面を変更...") : tr("%1 本の部材の断面をまとめて変更...").arg(ids.size()),
                      this, [this] { changeSelectedMembersSection(); })
          ->setObjectName(QStringLiteral("memberSectionAction"));
      menu->addSeparator();
    }
    // A level line drawn as a guide (the tape measure in an elevation).
    if (single && single->kind() == doc::ObjectKind::Guide && !single->attributes.count("grid_part") &&
        std::abs(std::get<doc::GuideLine>(single->recipe.base)
                     .direction.Transformed(document.worldTransform(*single))
                     .Z()) < 1e-9) {
      const doc::ObjectId id = single->id;
      menu->addAction(tr("このガイド線をレベルにする..."), this, [this, id] {
            bool ok = false;
            const QString name = QInputDialog::getText(this, tr("レベルにする"), tr("レベルの名前（例: 2FL）"),
                                                       QLineEdit::Normal, QString(), &ok);
            if (ok && !name.trimmed().isEmpty()) guideToLevel(id, name);
          })
          ->setObjectName(QStringLiteral("guideToLevelAction"));
      menu->addSeparator();
    }
    // A grid (docs/43): its lines edited, members placed on it.
    if (const auto grid = selectedGrid()) {
      const doc::ObjectId id = *grid;
      menu->addAction(tr("通り芯を編集（間隔・名前・本数）..."), this, [this, id] { showGridEditDialog(id); })
          ->setObjectName(QStringLiteral("editGridAction"));
      menu->addAction(tr("通り芯に柱・梁を配置..."), this, [this, id] { showGridMembersDialog(id); })
          ->setObjectName(QStringLiteral("gridMembersAction"));
      menu->addSeparator();
    }
    if (single && single->kind() == doc::ObjectKind::Group) {
      const doc::ObjectId id = single->id;
      menu->addAction(tr("グループを編集（中に入る）"), this, [this, id] { enterGroup(id); });
      menu->addAction(tr("グループ解除"), this, &MainWindow::ungroupSelection);
    }
    if (single && single->kind() == doc::ObjectKind::Instance) {
      const doc::ObjectId id = single->id;
      const auto& ref = std::get<doc::ComponentInstance>(single->recipe.base);
      menu->addAction(tr("コンポーネントを編集（%1 個すべてに反映）").arg(modeler_.instanceCount(ref.definitionId)),
                      this, [this, id] { enterGroup(id); });
      menu->addAction(tr("分解（コンポーネント → 個別オブジェクト）"), this, &MainWindow::explodeSelection);  // lane wording2: as the menu
      QMenu* placement = menu->addMenu(tr("この配置"));
      placement->addAction(tr("この配置だけ独立"), this, [this, id] { placementAction({id}, QStringLiteral("unique")); });
      placement->addAction(tr("この配置だけの寸法を戻す"), this,
                           [this, id] { placementAction({id}, QStringLiteral("reset")); });
      placement->addAction(tr("鏡像: 赤軸方向"), this, [this, id] { placementAction({id}, QStringLiteral("mirror0")); });
      placement->addAction(tr("鏡像: 緑軸方向"), this, [this, id] { placementAction({id}, QStringLiteral("mirror1")); });
      placement->addAction(tr("鏡像: 青軸方向"), this, [this, id] { placementAction({id}, QStringLiteral("mirror2")); });
      placement->addAction(tr("軸を変更（原点・赤軸）"), this, [this, id] { placementAction({id}, QStringLiteral("axes")); });
    }
    menu->addSeparator();
    // Materials of the selection as a whole (faces: the paint tool).
    QMenu* materials = menu->addMenu(tr("マテリアル"));
    for (const doc::Material& mat : document.materials()) {
      QPixmap swatch(16, 12);
      swatch.fill(QColor::fromRgbF(mat.color.r, mat.color.g, mat.color.b));
      const std::string mid = mat.id;
      materials->addAction(QIcon(swatch), QString::fromStdString(mat.name), this,
                           [this, mid] { applyMaterialToSelection(mid); });
    }
    materials->addAction(tr("（なし：継承に戻す）"), this, [this] { applyMaterialToSelection({}); });
    materials->addSeparator();
    materials->addAction(tr("マテリアルパネルを開く..."), this, [this] { showMaterials(); });
    materials->addAction(tr("新しいマテリアル..."), this, [this] { editMaterialDialog({}); });
    const bool anyEdge =
        std::any_of(elements_.begin(), elements_.end(), [](const ElementRef& el) { return el.type == TopAbs_EDGE; });
    if (anyEdge) {
      menu->addAction(tr("選んだ辺の線を隠す"), this, [this] {
        std::map<doc::ObjectId, std::vector<TopoDS_Edge>> byObject;
        for (const ElementRef& el : elementSelection()) {
          if (el.type != TopAbs_EDGE) continue;
          const TopoDS_Shape edge = viewport_->elementShape(el);
          if (!edge.IsNull()) byObject[el.objectId].push_back(TopoDS::Edge(edge));
        }
        UndoStep step(modeler_, "Hide Edges");  // lane mcpaudit2
        for (const auto& [id, edges] : byObject) report(modeler_.setEdgesHidden(id, edges, true));
        step.keep();
      });
    }
    if (std::any_of(ids.begin(), ids.end(), [&](const doc::ObjectId& id) {  // lane mcpaudit2 (clear_face_materials)
          const doc::Object* o = document.find(id);
          return o && !o->faceMaterials.empty();
        }))
      menu->addAction(tr("面ごとに塗った素材を外す（部材の素材に戻す）"), this, [this] {
        if (report(modeler_.clearFaceMaterials(selection_))) setStatus(tr("面ごとに塗った素材を外しました（Ctrl+Z で戻せます）"));
      })->setObjectName(QStringLiteral("clearFaceMaterialsAction"));
    if (single && single->kind() == doc::ObjectKind::Shell) {
      menu->addAction(tr("穴をふさぐ（開いた形状をソリッドに）"), this, [this] { report(modeler_.fillHoles(selection_)); });
    }
    menu->addAction(tr("選択を非表示"), this, [this] {
      const std::vector<doc::ObjectId> hide = selection_;
      setSelection({});
      report(modeler_.hide(hide));
    });
    menu->addAction(tr("ロック"), this, [this] { report(modeler_.setLocked(selection_, true)); });
    if (std::any_of(ids.begin(), ids.end(), [&](const doc::ObjectId& id) {
          const doc::Object* o = document.find(id);
          return o && o->locked;
        })) {
      menu->addAction(tr("ロック解除"), this, [this] { report(modeler_.setLocked(selection_, false)); });
    }
  }
  // Lane smalltools: 似た物を選ぶ・選択を反転・名前を付けた選択・干渉を調べる (the ones not above).
  addSelectionContextActions(this, menu, !ids.empty());
  menu->addSeparator();
  if (!modeler_.activeGroup().empty()) menu->addAction(tr("グループ・コンポーネントの編集を終了"), this, [this] { exitGroup(); });
  menu->addAction(tr("全体表示"), this, [this] { viewport_->fitAll(); });
  return menu;
}

void MainWindow::placementAction(const std::vector<doc::ObjectId>& ids, const QString& action) {
  std::vector<doc::ObjectId> instances;
  for (const doc::ObjectId& id : ids) {
    const doc::Object* o = modeler_.document().find(id);
    if (o && o->kind() == doc::ObjectKind::Instance) instances.push_back(id);
  }
  if (instances.empty()) {
    reportError(tr("コンポーネントの配置を選びます"));
    return;
  }
  if (action == QStringLiteral("axes")) {
    setSelection({instances.front()});
    activateTool(ToolId::ComponentAxes);
    return;
  }
  UndoStep step(modeler_, "Placements");  // lane mcpaudit2: several placements, one Ctrl+Z
  for (const doc::ObjectId& id : instances) {
    if (action == QStringLiteral("unique")) {
      const auto unique = modeler_.makeUnique(id);
      if (!unique) {
        reportError(QString::fromStdString(unique.error()));
        continue;
      }
      setStatus(tr("この配置を「%1」として独立させました")
                           .arg(QString::fromStdString(modeler_.document().findDefinition(*unique)->name)));
    } else if (action == QStringLiteral("reset")) {
      report(modeler_.clearPlacementParameters(id));
    } else if (action.startsWith(QStringLiteral("mirror"))) {
      report(modeler_.mirrorPlacement(id, action.back().digitValue()));
    }
  }
  step.keep();
  setSelection(instances);
}

void MainWindow::booleanSelection(doc::BooleanKind kind) {
  auto id = modeler_.boolean(kind, selection_);
  if (!id) {
    reportError(tr("ソリッド演算に失敗しました: %1").arg(QString::fromStdString(id.error())));
    return;
  }
  setSelection({id.value()});
}

// --- files ------------------------------------------------------------------------

bool MainWindow::confirm(const QString& title, const QString& question) {
  return QMessageBox::question(this, title, question, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) ==
         QMessageBox::Yes;
}

bool MainWindow::maybeSave() {
  if (modeler_.history().isClean()) return true;
  const auto answer = QMessageBox::question(
      this, tr("SketchBRep"), tr("変更を保存しますか？"),
      QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
  if (answer == QMessageBox::Cancel) return false;
  if (answer == QMessageBox::Save) return save();
  return true;
}

void MainWindow::newDocument() {
  if (!maybeSave()) return;
  if (active_) active_->cancel();
  exitGroup();
  modeler_.newDocument();
  if (permitWorkflow_) permitWorkflow_->forgetEffects();  // lane codereview14
  sources_->clear();
  combinedHeightDraft_.reset();
  currentPath_.clear();
  untitledTiles_.reset();
  clearRecovery();
  setSelection({});
  viewport_->setStandardView(Viewport::StandardView::Iso);
  refreshScenes();
  updateTitle();
}

bool MainWindow::openFile(const QString& path, bool inSlices) {
  if (active_) active_->cancel();
  exitGroup();
  noteActivity(QStringLiteral("open: ") + QFileInfo(path).fileName());
  std::vector<std::string> warnings;
  // Stored geometry first (quick even for large models); the recipes are
  // checked afterwards in the background.
  const Status s = modeler_.load(utf8(path), &warnings, false);
  if (!s) {
    reportError(tr("開けませんでした: %1").arg(QString::fromStdString(s.message())));
    return false;
  }
  const bool wasCut = leaveSectionCut();
  if (permitWorkflow_) permitWorkflow_->forgetEffects();  // lane codereview14
  startRecipeVerification();
  sources_->clear();
  combinedHeightDraft_.reset();
  currentPath_ = path;
  rememberRecentFile(path);
  if (!inSlices) setSelection({});
  // Lane uxwalk1: a model opened is looked at first: a click to see something must not draw a rectangle on it.
  // Lane guispeed2: before the model is displayed: afterwards what can be picked of every part was made ready a second time.
  activateTool(ToolId::Select);
  showOpened(inSlices);
  if (inSlices) setSelection({});  // (it asks for a slice itself: after what the slices wait for has been started)
  refreshScenes();
  if (!warnings.empty()) {
    QStringList lines;
    for (const auto& w : warnings) lines << QString::fromStdString(w);
    QMessageBox::warning(this, tr("読み込み時の警告"), lines.join(QStringLiteral("\n")));
  }
  updateTitle();
  if (inSlices) tellReadTrouble();
  if (wasCut) setStatus(tr("全体を表示して開きました（保存した時の断面で切るには：表示 › 断面 › 断面カットを表示）"));
  return true;
}

bool MainWindow::leaveSectionCut() {
  // docs/lanes/uiwin1.md: a house opened is seen whole: saved cut by a section, it opened with its front half gone. The section
  // stays as it was chosen (表示 › 断面 › 断面カットを表示); how it is looked at is no change to the file.
  auto& settings = modeler_.document().settings();
  if (!settings.sectionDisplay.cuts || std::none_of(settings.sections.begin(), settings.sections.end(), [](const auto& p) { return p.active; })) return false;
  settings.sectionDisplay.cuts = false;
  return true;
}

void MainWindow::showOpened(bool inSlices) {
  if (inSlices) {  // lane guispeed2: seen from where it was saved from the start; what is out of it is known once it is all there
    const doc::CameraState camera = modeler_.document().settings().camera;
    viewport_->restoreCamera(camera);
    if (!(camera.scale > 0)) viewport_->fitModel();  // (saved with no scale: all of it is looked at, and nothing of it is displayed yet)
    doc::CameraState saved;
    viewport_->storeCamera(saved);
    viewport_->showOpenedInSlices([this, saved, camera] {
      doc::CameraState now;
      viewport_->storeCamera(now);
      if (now.eye == saved.eye && now.target == saved.target && now.scale == saved.scale) {  // (not when looked round meanwhile)
        if (!(camera.scale > 0)) viewport_->restoreCamera(camera);
        viewport_->fitWhenCropped();
      }
    });
  } else {
    viewport_->syncNow();
    viewport_->restoreCamera(modeler_.document().settings().camera);
    viewport_->fitWhenCropped();
  }
  perspectiveAction_->setChecked(modeler_.document().settings().camera.perspective);
}

void MainWindow::startRecipeVerification() {
  stopRecipeVerification();
  recipeWarnings_.clear();
  // A copy of what to check (objects as loaded, component definitions):
  // the thread never touches the document, which the user goes on editing.
  struct Job {
    std::string prefix;
    doc::Object object;
  };
  const doc::Document& document = modeler_.document();
  auto definitions = std::make_shared<const std::vector<doc::ComponentDefinition>>(document.definitions());
  std::vector<Job> jobs;
  for (const doc::ComponentDefinition& d : *definitions) {
    for (const doc::Object& o : d.objects) {
      if (!o.shape.IsNull() && !o.isContainer()) jobs.push_back({d.name + ": ", o});
    }
  }
  for (const doc::Object& o : document.objects()) {
    if (o.shape.IsNull() || o.isContainer() || std::holds_alternative<doc::ComponentInstance>(o.recipe.base)) continue;
    jobs.push_back({{}, o});
  }
  auto cancel = std::make_shared<std::atomic<bool>>(false);
  verifyCancel_ = cancel;
  verifying_ = true;
  verifyThread_ = std::thread([this, cancel, definitions, jobs = std::move(jobs)] {
    doc::useKeptShapes(false);
    auto find = [definitions](const std::string& id) -> const doc::ComponentDefinition* {
      for (const doc::ComponentDefinition& d : *definitions) {
        if (d.id == id) return &d;
      }
      return nullptr;
    };
    doc::RegenContext plain;
    plain.definitionShape = [find](const std::string& id) -> std::optional<TopoDS_Shape> {
      const doc::ComponentDefinition* d = find(id);
      if (!d || d->shape.IsNull()) return std::nullopt;
      return d->shape;
    };
    doc::RegenContext context = plain;
    context.instanceShape = [find, plain](const doc::ComponentInstance& instance) -> Result<TopoDS_Shape> {
      const doc::ComponentDefinition* d = find(instance.definitionId);
      if (!d) return Result<TopoDS_Shape>::failure("Unknown component definition " + instance.definitionId);
      return doc::buildInstanceShape(*d, instance, plain);
    };
    QStringList warnings;
    for (const Job& job : jobs) {
      if (*cancel) return;
      // Nothing may leave the thread: a failing check is one more note.
      try {
        if (auto w = doc::checkRecipe(job.object, context)) warnings << QString::fromStdString(job.prefix + *w);
      } catch (const Standard_Failure& e) {
        warnings << QString::fromStdString(job.prefix + job.object.name + ": " + sbr::kernelMessage(e));
      } catch (const std::exception& e) {
        warnings << QString::fromStdString(job.prefix + job.object.name + ": " + e.what());
      } catch (...) {
        warnings << QString::fromStdString(job.prefix + job.object.name + ": unknown error");
      }
    }
    QMetaObject::invokeMethod(
        this,
        [this, cancel, warnings] {
          if (*cancel) return;
          verifying_ = false;
          recipeWarnings_ = warnings;
          if (!recipeWarnings_.isEmpty()) {
            statusBar()->showMessage(tr("レシピの確認で %1 件の注意（保存された形状を使っています）")
                                         .arg(recipeWarnings_.size()),
                                     15000);
            statusBar()->setToolTip(recipeWarnings_.join(QStringLiteral("\n")));
          }
        },
        Qt::QueuedConnection);
  });
}

void MainWindow::stopRecipeVerification() {
  if (verifyCancel_) *verifyCancel_ = true;
  // Stops between objects: waits for the one being checked at most.
  if (verifyThread_.joinable()) verifyThread_.join();
  verifyCancel_.reset();
  verifying_ = false;
}

bool MainWindow::saveFile(const QString& path) {
  viewport_->storeCamera(modeler_.document().settings().camera);
  noteActivity(QStringLiteral("save: ") + QFileInfo(path).fileName());
  // Previous versions of the file stay as .bak1 .. .bakN.
  std::string backupProblem;
  bool overChanged = false;
  if (modeler_.changedOnDisk(utf8(path))) {  // docs/lanes/exchange2.md: the same file open in two windows
    QMessageBox box(QMessageBox::Warning, tr("ほかで書き替えられたファイル"),
                    tr("「%1」は、ここで開いた（保存した）後に、ほかのウィンドウかアプリが書き替えています（%2）。\n\n"
                       "上書きすると、そちらの変更が消えます。まだ何も書いていません。")
                        .arg(QFileInfo(path).fileName(), QLocale().toString(QFileInfo(path).lastModified(), QLocale::ShortFormat)),
                    QMessageBox::NoButton, this);
    box.setObjectName(QStringLiteral("changedOnDiskBox"));
    box.setInformativeText(tr("別の名前で保存すれば、両方が残ります。上書きした時も、今あるファイルは「%1.bak1」に残します。").arg(QFileInfo(path).fileName()));
    QPushButton* other = box.addButton(tr("別の名前で保存..."), QMessageBox::AcceptRole);
    QPushButton* over = box.addButton(tr("上書きする"), QMessageBox::DestructiveRole);
    QPushButton* stop = box.addButton(tr("やめる"), QMessageBox::RejectRole);
    box.setDefaultButton(other);
    box.setEscapeButton(stop);
    box.exec();
    if (box.clickedButton() == other) return saveAs();
    if (box.clickedButton() != over) return false;
    overChanged = true;
  }
  if (!overChanged && !modeler_.newerApp().empty() && modeler_.isCurrentFile(utf8(path))) {  // docs/lanes/worksafe1.md
    QMessageBox box(QMessageBox::Warning, tr("新しい版のファイル"),
                    tr("「%1」は、新しい版の SketchBRep（%2）で保存したファイルです。\n\nこの版で上書きすると、この版の知らない項目が消えます。まだ何も書いていません。")
                        .arg(QFileInfo(path).fileName(), QString::fromStdString(modeler_.newerApp())),
                    QMessageBox::NoButton, this);
    box.setObjectName(QStringLiteral("newerFileBox"));
    box.setInformativeText(tr("別の名前で保存すれば、両方が残ります。上書きした時も、今あるファイルは「%1.bak1」に残します。").arg(QFileInfo(path).fileName()));
    QPushButton* other = box.addButton(tr("別の名前で保存..."), QMessageBox::AcceptRole);
    QPushButton* over = box.addButton(tr("上書きする"), QMessageBox::DestructiveRole);
    QPushButton* stop = box.addButton(tr("やめる"), QMessageBox::RejectRole);
    box.setDefaultButton(other);
    box.setEscapeButton(stop);
    box.exec();
    if (box.clickedButton() == other) return saveAs();
    if (box.clickedButton() != over) return false;
    overChanged = true;
  }
  // The other's version stays as .bak1 even where no versions are kept.
  const Status s = modeler_.save(utf8(path), overChanged ? std::max(1, backupGenerations_) : backupGenerations_, &backupProblem, overChanged);
  if (!backupProblem.empty()) reportError(QString::fromStdString(backupProblem));
  if (!s) {
    reportError(tr("保存できませんでした: %1").arg(QString::fromStdString(s.message())));
    QMessageBox::critical(this, tr("保存エラー"), QString::fromStdString(s.message()));
    return false;
  }
  const auto tiles = currentPath_.isEmpty() ? untitledTiles_ : std::nullopt;  // lane base522: answered before it had a file
  currentPath_ = path;
  if (tiles) keepMapTilesAnswer(*tiles), untitledTiles_.reset();
  rememberRecentFile(path);
  updateTitle();
  clearRecovery();  // the work is in its file now
  statusBar()->showMessage(tr("保存しました: %1").arg(path), 4000);
  return true;
}

void MainWindow::open() {
  if (!maybeSave()) return;
  const QString path = QFileDialog::getOpenFileName(this, tr("開く"), QString(),
                                                    tr("SketchBRep (*.sbr)"));
  if (!path.isEmpty()) openFile(path, true);
}

bool MainWindow::save() {
  if (currentPath_.isEmpty()) return saveAs();
  return saveFile(currentPath_);
}

// Lane blankwalk2 (S36): the project's name (計画概要の工事名) as the first file name, without what a file name cannot have.
QString MainWindow::firstFileName() const {
  const auto given = doc::projectOutline(modeler_.document());
  const auto it = given.find("project_name");
  QString name = it == given.end() ? QString() : QString::fromStdString(it->second);
  static const QRegularExpression refused(QStringLiteral("[\\x00-\\x1f\\\\/:*?\"<>|]"));
  name.replace(refused, QStringLiteral("_"));
  name = name.trimmed();
  while (name.endsWith(QLatin1Char('.')) || name.endsWith(QLatin1Char(' '))) name.chop(1);
  return name.isEmpty() ? QString() : name + QStringLiteral(".sbr");
}

bool MainWindow::saveAs() {
  QString start = currentPath_;
  if (start.isEmpty()) {  // lane trialwalk1: the first save began in the app's own folder, gone with the next version of it
    start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (start.isEmpty() || !QFileInfo(start).isDir()) start = QDir::homePath();
    if (const QString name = firstFileName(); !name.isEmpty()) start = QDir(start).filePath(name);
  }
  const QString path = QFileDialog::getSaveFileName(this, tr("名前を付けて保存"), start,
                                              tr("SketchBRep (*.sbr)"));
  return saveAsTo(path);
}

bool MainWindow::saveAsTo(const QString& typed) {
  const QString path = withExtensionAsked(this, typed, QStringLiteral("sbr"));  // docs/lanes/worksafe1.md
  return !path.isEmpty() && saveFile(path);
}

void MainWindow::configureDwgConverter() {
  const auto path = QFileDialog::getOpenFileName(this, tr("ODA File Converter の実行ファイルを選択"),
                                                QSettings().value("import/odaConverter").toString());
  if (path.isEmpty()) return;
  if (!QFileInfo(path).isExecutable()) { reportError(tr("実行ファイルを選択します。")); return; }
  QSettings().setValue("import/odaConverter", path);
  setStatus(tr("DWG 変換ソフトを設定しました"));
}

void MainWindow::importFile() {
  const auto formats=exchangeFormats(true);
  QStringList filters,patterns;
  for(const auto& format:formats) {
    filters<<format.filter;
    for(const auto& extension:format.extensions)patterns<<"*."+extension;
  }
  filters.prepend(tr("対応するすべてのファイル (%1)").arg(patterns.join(' ')));
  QFileDialog file(this,tr("インポート"),QSettings().value("files/importDirectory").toString());
  file.setObjectName("importFileDialog");file.setFileMode(QFileDialog::ExistingFile);file.setNameFilters(filters);
  if(file.exec()!=QDialog::Accepted || file.selectedFiles().isEmpty())return;
  const auto path=file.selectedFiles().front();
  QSettings().setValue("files/importDirectory",QFileInfo(path).absolutePath());
  const auto suffix=QFileInfo(path).suffix().toLower();
  const auto format=std::find_if(formats.begin(),formats.end(),[&](const auto& f){return f.extensions.contains(suffix);});
  if(format==formats.end()){reportError(tr("この形式のインポートには対応していません：%1").arg(suffix));return;}
  noteActivity(QStringLiteral("import: ")+QFileInfo(path).fileName());
  switch(format->type) {
    case ExchangeType::Step:importStepFile(path);break;
    case ExchangeType::Dxf:case ExchangeType::Dwg:importDrawingFile(path);break;
    case ExchangeType::Jww:importJwwFile(path);break;
    case ExchangeType::Iges:importGeometryFile(path,GeometryFormat::Iges);break;
    case ExchangeType::Brep:importGeometryFile(path,GeometryFormat::Brep);break;
    case ExchangeType::Rhino:import3dmFile(path);break;
    case ExchangeType::Collada:importColladaFile(path);break;
    case ExchangeType::Skp:importSkpFile(path);break;
    case ExchangeType::Gltf:break; // not offered by the import dialog
    case ExchangeType::Ifc:break; // not offered by the import dialog
    case ExchangeType::Image:importUnderlay(path);break;
    case ExchangeType::Stl:break; // not offered by the import dialog
  }
  tellReadTrouble();
}

// Lane base522: a file read in this program because the one that reads apart (sbr_cli.exe) is not there, or was not let run (an
// antivirus): said once, with what it means and the way back. It is no failure: what was asked for is done.
void MainWindow::tellReadTrouble() {
  const std::string words = readWorkerTroubleWords();
  if (words.empty() || readTroubleTold_ == words) return;
  readTroubleTold_ = words;
  auto* box = new QMessageBox(QMessageBox::Information, tr("読み取りを分けて動かせません"), QString::fromStdString(words), QMessageBox::NoButton, this);
  box->setObjectName(QStringLiteral("readTroubleBox"));
  box->addButton(tr("閉じる"), QMessageBox::RejectRole);
  box->setAttribute(Qt::WA_DeleteOnClose);
  box->setWindowModality(Qt::NonModal);
  box->show();
}

void MainWindow::exportFile() {
  const auto formats=exchangeFormats(false);
  QStringList filters;for(const auto& format:formats)filters<<format.filter;
  QFileDialog file(this,tr("エクスポート"),QSettings().value("files/exportDirectory").toString());
  file.setObjectName("exportFileDialog");file.setAcceptMode(QFileDialog::AcceptSave);
  file.setFileMode(QFileDialog::AnyFile);file.setNameFilters(filters);
  // Confirm the final, normalized filename ourselves, including when the
  // chosen format changes an extension typed in the filename field.
  file.setOption(QFileDialog::DontConfirmOverwrite,true);
  auto updateSuffix=[&](const QString& filter){for(const auto& format:formats)if(format.filter==filter)file.setDefaultSuffix(format.extensions.front());};
  const auto last=QSettings().value("files/exportFormat",QStringLiteral("step")).toString();
  for(const auto& format:formats)if(format.extensions.front()==last)file.selectNameFilter(format.filter);
  updateSuffix(file.selectedNameFilter());
  connect(&file,&QFileDialog::filterSelected,&file,updateSuffix);
  if(file.exec()!=QDialog::Accepted || file.selectedFiles().isEmpty())return;
  const auto format=std::find_if(formats.begin(),formats.end(),[&](const auto& f){return f.filter==file.selectedNameFilter();});
  if(format==formats.end())return;
  QString path=file.selectedFiles().front();const auto suffix=QFileInfo(path).suffix().toLower();
  if(!format->extensions.contains(suffix)) {
    const bool known=std::any_of(formats.begin(),formats.end(),[&](const auto& f){return f.extensions.contains(suffix);});
    if(known)path.chop(suffix.size()+1);
    path+='.'+format->extensions.front();
  }
  if(QFileInfo::exists(path) && QMessageBox::question(this,tr("上書きの確認"),
      tr("このファイルは既に存在します。上書きしますか？\n%1").arg(path),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
  QSettings().setValue("files/exportDirectory",QFileInfo(path).absolutePath());
  QSettings().setValue("files/exportFormat",format->extensions.front());
  noteActivity(QStringLiteral("export: ")+QFileInfo(path).fileName());
  switch(format->type) {
    case ExchangeType::Step:exportStepFile(path);break;
    case ExchangeType::Stl:exportStl(path);break;
    case ExchangeType::Iges:exportGeometry(path,GeometryFormat::Iges);break;
    case ExchangeType::Brep:exportGeometry(path,GeometryFormat::Brep);break;
    case ExchangeType::Rhino:export3dmFile(path);break;
    case ExchangeType::Collada:exportColladaFile(path);break;
    case ExchangeType::Skp:exportSkpFile(path);break;
    case ExchangeType::Gltf:exportGltfFile(path);break;
    case ExchangeType::Ifc:
      exportIfcFile(path);
      // What was assumed or left out: shown once, so it is not missed.
      if(!lastIfcNotes_.isEmpty())
        QMessageBox::information(this,tr("IFC の書き出し"),tr("書き出しました。\n%1\n\n次の点に注意します。\n・%2").arg(lastIfcSummary_,lastIfcNotes_.join(QStringLiteral("\n・"))));
      break;
    case ExchangeType::Image:exportImage(path);break;
    case ExchangeType::Dxf:case ExchangeType::Dwg:case ExchangeType::Jww:break; // not offered for export (drawings: File > 図面を書き出す)
  }
}

void MainWindow::importDrawingFile(const QString& path) {
  if (path.endsWith(".dwg", Qt::CaseInsensitive)) {
    QString converter = QSettings().value("import/odaConverter").toString();
    if (converter.isEmpty()) {
      QMessageBox::information(this, tr("DWG の取り込み"),
          tr("DWG の取り込みには ODA File Converter の別途インストールが必要です。\n"
             "インストール済みの場合は、次の画面で実行ファイルを選択します。\n"
             "公式配布元: https://www.opendesign.com/guestfiles/oda_file_converter"));
      configureDwgConverter();
      converter = QSettings().value("import/odaConverter").toString();
      if (converter.isEmpty()) return;
    }
    QTemporaryDir output;
    if (!output.isValid()) { reportError(tr("一時フォルダーを作成できません。")); return; }
    auto converted = convertDwgToDxf(path, converter, output.path(), this);
    if (!converted) { reportError(QString::fromStdString(converted.error())); return; }
    importDxfFile(*converted);
  } else importDxfFile(path);
}

bool MainWindow::importDxfFile(const QString& path) {
  geom::DxfImportOptions options;
  geom::DxfImportReport report;
  QProgressDialog progress(tr("DXF の線図を読み取り中…"), QString(), 0, 0, this);
  progress.setCancelButton(nullptr);
  progress.setWindowModality(Qt::ApplicationModal);
  progress.setMinimumDuration(0);
  progress.show();
  QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
  // Inspect before committing, so neither cancelling units nor partial import adds history.
  {
    auto inspected = geom::readDxf(utf8(path), options, &report);
    if (!inspected) { reportError(QString::fromStdString(inspected.error())); return false; }
  }
  progress.hide();
  if (!report.unitsKnown) {
    bool ok = false;
    options.unitlessScaleToMm = QInputDialog::getDouble(this, tr("図面の単位"),
        tr("図面に単位の指定がありません。1 図面単位は何 mm ですか？\n"
           "mm: 1 / cm: 10 / m: 1000 / inch: 25.4"), 1, 0.000001, 1000000, 6, &ok);
    if (!ok) return false;
  }
  if (report.incomplete() || report.imported > 1000) {
    QStringList omitted;
    for (const auto& [type, count] : report.omitted)
      omitted << tr("%1: %2 個").arg(QString::fromStdString(type)).arg(count);
    QMessageBox confirm(QMessageBox::Question, tr("2D図面の取り込み"),
        tr("読み込める線図: %1 本\n%2\n取り込みますか？")
            .arg(report.imported).arg(omitted.empty() ? QString() :
                tr("次の要素は読み込めません。\n%1\n").arg(omitted.join('\n'))),
        QMessageBox::Yes | QMessageBox::No, this);
    confirm.setDefaultButton(QMessageBox::No);
    auto* grouped = new QCheckBox(tr("レイヤごとにまとめる（大きな図面向け・線の形状は保持）"), &confirm);
    grouped->setChecked(report.imported > 1000);
    grouped->setToolTip(tr("まとめるとレイヤ単位で選択・移動します。個別の線図として扱う場合はチェックを外します。"));
    confirm.setCheckBox(grouped);
    if (confirm.exec() != QMessageBox::Yes)
      return false;
    options.groupByLayer = grouped->isChecked();
    options.allowPartial = true;
  }
  progress.setLabelText(tr("%1 本の線図を登録して表示を準備中…").arg(report.imported));
  progress.show();
  QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
  auto ids = modeler_.importDxf(utf8(path), options, &report);
  if (!ids) { reportError(QString::fromStdString(ids.error())); return false; }
  setSelection(*ids);
  viewport_->syncNow();
  viewport_->setStandardView(Viewport::StandardView::Top);
  viewport_->fitAll();
  progress.hide();
  setStatus(tr("取り込み完了: %1 本の線図 → %2 オブジェクト（単位 mm、レイヤはタグ）。%3")
      .arg(report.imported).arg(ids->size()).arg(report.incomplete() ? tr("未対応の要素は除外しました。") : QString()) +
      (report.paperSpace ? tr(" ペーパー空間の %1 個は対象外です。").arg(report.paperSpace) : QString()));
  return true;
}

void MainWindow::importStepFile(const QString& path) {
  std::string missing;
  auto ids = modeler_.importStep(utf8(path), &missing);
  if (!ids) {
    reportError(QString::fromStdString(ids.error()));
    return;
  }
  setSelection(ids.value());
  viewport_->syncNow();
  viewport_->fitAll();
  if (!missing.empty()) QMessageBox::warning(this, tr("STEP の取り込み"), QString::fromStdString(missing));  // lane importfuzz1
}

void MainWindow::exportIfcFile(const QString& path) {
  const auto done = doc::exportIfc(modeler_, utf8(path));
  lastIfcSummary_.clear();
  lastIfcNotes_.clear();
  if (!done) {
    reportError(tr("IFC を書き出せませんでした: %1").arg(userMessage(QString::fromStdString(done.error()))));
    return;
  }
  const doc::IfcSummary& s = done.value();
  const QString counts = tr("階 %1・壁 %2・開口 %3（窓 %4・扉 %5）・床 %6・屋根 %7・柱 %8・梁 %9")
                             .arg(s.storeys).arg(s.walls).arg(s.openings).arg(s.windows).arg(s.doors)
                             .arg(s.slabs).arg(s.roofs).arg(s.columns).arg(s.beams) +
                         tr("・階段 %5・天井 %6・その他の部材 %1・室 %2・通り芯 %3・その他の立体 %4").arg(s.members).arg(s.spaces).arg(s.grids).arg(s.proxies).arg(s.stairs).arg(s.coverings) +
                         // docs/lanes/exchange1.md: only what the model has
                         (s.footings + s.plates + s.hardware > 0 ? tr("・基礎 %1・面材 %2・金物と継手 %3").arg(s.footings).arg(s.plates).arg(s.hardware) : QString()) +
                         (s.fixtures + s.devices + s.pipes > 0 ? tr("・衛生器具 %1・機器 %2・配管と配線 %3").arg(s.fixtures).arg(s.devices).arg(s.pipes) : QString());
  lastIfcSummary_ = counts;
  lastIfcNotes_.clear();
  statusBar()->showMessage(tr("IFC を書き出しました: %1（%2）").arg(path, counts), 8000);
  // What was assumed or left out, for the caller to show.
  QStringList notes;
  for (const std::string& n : s.notes) notes << userMessage(QString::fromStdString(n));
  lastIfcNotes_ = notes;
}

void MainWindow::exportStepFile(const QString& path) {
  const Status s = modeler_.exportStep(utf8(path), selection_);
  if (!s) {
    reportError(QString::fromStdString(s.message()));
  } else {
    statusBar()->showMessage(tr("STEP を書き出しました: %1").arg(path), 4000);
  }
}

void MainWindow::exportStl(const QString& path) {
  QDialog dialog(this); dialog.setWindowTitle(tr("STL エクスポート"));
  auto* form = new QFormLayout(&dialog);
  form->addRow(new QLabel(selection_.empty() ? tr("出力範囲：表示中のモデル全体") :
      tr("出力範囲：選択したオブジェクト %1 個").arg(selection_.size()), &dialog));
  auto* tolerance = new NumberSpinBox(NumberSpinBox::Kind::Plain, &dialog);
  tolerance->setDecimals(3); tolerance->setRange(0.001,1000); tolerance->setValue(0.1);
  tolerance->setSuffix(tr(" mm")); tolerance->setSingleStep(0.05);
  form->addRow(tr("曲面の近似精度（小さいほど細かい）"), tolerance);
  auto* info = new QLabel(tr("バイナリSTLで書き出します。単位はmmとして読み込みます。\n"
      "線・色・テクスチャは含みません。面だけの形状には厚みがありません。"), &dialog);
  info->setWordWrap(true); form->addRow(info);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("書き出す..."));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form->addRow(buttons);
  if (dialog.exec()!=QDialog::Accepted) return;
  exportStlFile(path,tolerance->value());
}

bool MainWindow::exportStlFile(const QString& path, double linearDeflection) {
  geom::StlExportOptions options; options.linearDeflection=linearDeflection;
  const auto result=modeler_.exportStl(utf8(path),selection_,options);
  if (!result) { reportError(QString::fromStdString(result.message())); return false; }
  setStatus(tr("STLを書き出しました（mm）：%1").arg(path));
  return true;
}

bool MainWindow::importGeometryFile(const QString& path,GeometryFormat format) {
  const bool iges=format==GeometryFormat::Iges;
  std::string missing;
  auto ids=iges?modeler_.importIges(utf8(path),&missing):modeler_.importBrep(utf8(path));
  if(!ids){reportError(QString::fromStdString(ids.error()));return false;}
  setSelection(*ids);viewport_->syncNow();viewport_->fitAll();
  setStatus(tr("%1から%2個のオブジェクトを読み込みました（形状のみ、mm）。")
      .arg(iges?QStringLiteral("IGES"):QStringLiteral("BREP")).arg(ids->size()));
  if(!missing.empty())QMessageBox::warning(this,tr("IGES の取り込み"),QString::fromStdString(missing));  // lane importfuzz1
  return true;
}

void MainWindow::exportGeometry(const QString& path, GeometryFormat format) {
  const bool iges=format==GeometryFormat::Iges;
  QDialog settings(this);settings.setWindowTitle(iges?tr("IGES エクスポート"):tr("BREP エクスポート"));
  auto* form=new QFormLayout(&settings);
  form->addRow(new QLabel(selection_.empty()?tr("出力範囲：表示中のモデル全体"):
      tr("出力範囲：選択したオブジェクト %1 個").arg(selection_.size()),&settings));
  form->addRow(new QLabel(tr("正確な曲線・面・立体をmm基準で書き出します。\n"
      "形状のみの出力です。編集履歴・名前・タグ・マテリアルはSBR形式で保存します。"),&settings));
  auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&settings);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("書き出す..."));
  connect(buttons,&QDialogButtonBox::accepted,&settings,&QDialog::accept);
  connect(buttons,&QDialogButtonBox::rejected,&settings,&QDialog::reject);form->addRow(buttons);
  if(settings.exec()!=QDialog::Accepted)return;
  exportGeometryFile(path,format);
}

bool MainWindow::exportGeometryFile(const QString& path,GeometryFormat format) {
  const bool iges=format==GeometryFormat::Iges;
  const auto status=iges?modeler_.exportIges(utf8(path),selection_):modeler_.exportBrep(utf8(path),selection_);
  if(!status){reportError(QString::fromStdString(status.message()));return false;}
  setStatus(tr("%1を書き出しました（形状のみ、mm）：%2").arg(iges?QStringLiteral("IGES"):QStringLiteral("BREP")).arg(path));
  return true;
}

QString MainWindow::describe3dmReport(const geom::Import3dmReport& r) {
  static const std::map<std::string, QString> kinds = {
      {"mesh", tr("メッシュ")}, {"subd", tr("SubD")}, {"point", tr("点")}, {"curve", tr("曲線")},
      {"annotation", tr("注釈")}, {"block", tr("ブロック")}, {"surface", tr("サーフェス")}, {"other", tr("その他")}};
  QStringList lines;
  lines << tr("オブジェクト %1 個のうち、読み込めるのは %2 個").arg(r.objects).arg(r.imported);
  if (r.partial > 0) {
    lines << tr("・%1 個は一部が欠けます（面 %2 枚・トリム %3 本を変換できず）")
                 .arg(r.partial).arg(r.skippedFaces).arg(r.skippedTrims);
  }
  if (r.failed > 0) lines << tr("・%1 個は変換に失敗しました").arg(r.failed);
  if (r.unsupportedCount() > 0) {
    QStringList parts;
    for (const auto& [kind, count] : r.unsupported) {
      const auto k = kinds.find(kind);
      parts << tr("%1 %2 個").arg(k != kinds.end() ? k->second : QString::fromStdString(kind)).arg(count);
    }
    lines << tr("・未対応の種類（読み込みません）：%1").arg(parts.join(tr("、")));
  }
  return lines.join(QLatin1Char('\n'));
}

void MainWindow::import3dmFile(const QString& path) {
  geom::Import3dmReport report;
  auto ids = modeler_.import3dm(utf8(path), false, &report);
  if (!ids && report.incomplete() && report.imported > 0) {
    // Not everything came through: say what, and let the user decide.
    const auto answer = QMessageBox::question(
        this, tr("Rhino 3DM インポート"),
        tr("このファイルは一部を読み込めませんでした。\n\n%1\n\n読めた分だけ読み込みますか？")
            .arg(describe3dmReport(report)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) {
      setStatus(tr("3DM の読み込みを取りやめました"));
      return;
    }
    ids = modeler_.import3dm(utf8(path), true, &report);
  }
  if (!ids) {
    QString message = QString::fromStdString(ids.error());
    if (report.objects > 0) message = describe3dmReport(report) + QLatin1Char('\n') + message;
    reportError(message);
    return;
  }
  setSelection(ids.value());
  viewport_->syncNow();
  viewport_->fitAll();
  if (report.incomplete()) {
    setStatus(tr("3DM から %1 個を読み込みました（一部欠落あり：%2 個は読み込めず）")
                  .arg(ids->size()).arg(report.objects - report.imported));
  } else {
    setStatus(tr("3DM から %1 個を読み込みました（単位は mm に換算、レイヤはタグに）").arg(ids->size()));
  }
}

void MainWindow::importColladaFile(const QString& path) {
  geom::ColladaReport report;
  const auto ids = modeler_.importCollada(utf8(path), &report);
  if (!ids) {
    reportError(tr("COLLADA を読み込めませんでした: %1").arg(QString::fromStdString(ids.error())));
    return;
  }
  setSelection(*ids);
  viewport_->fitObjects(*ids);
  QString text = tr("COLLADA から %1 個を読み込みました（うち立体 %2 個、単位 %3 → mm）")
                     .arg(ids->size())
                     .arg(report.solids)
                     .arg(QString::fromStdString(report.units));
  if (report.degenerate > 0) text += tr("。小さすぎる面など %1 枚は省きました").arg(report.degenerate);
  if (report.textured > 0) text += tr("。テクスチャ %1 個は色で表示します").arg(report.textured);
  for (const auto& [what, count] : report.unsupported)  // lane robust1: what was left out is said, not only to the AI
    text += tr("。読めない物: %1 %2 個").arg(QString::fromStdString(what)).arg(count);
  setStatus(text);
}

void MainWindow::exportColladaFile(const QString& path) {
  const Status s = modeler_.exportCollada(utf8(path), selection_);
  if (!s) {
    reportError(tr("COLLADA を書き出せませんでした: %1").arg(QString::fromStdString(s.message())));
    return;
  }
  statusBar()->showMessage(tr("COLLADA を書き出しました（SketchUp の ファイル > インポート で開けます）: %1").arg(path), 5000);
}

void MainWindow::importSkpFile(const QString& path) {
  geom::SkpReport report;
  const auto ids = modeler_.importSkp(utf8(path), &report);
  if (!ids) {
    reportError(tr("SketchUp のファイルを読み込めませんでした: %1").arg(QString::fromStdString(ids.error())));
    return;
  }
  setSelection(*ids);
  viewport_->fitObjects(*ids);
  QString text = tr("SketchUp から %1 個を読み込みました（グループ %2・コンポーネント %3、うち立体 %4 個、単位はインチ → mm）")
                     .arg(ids->size())
                     .arg(report.groups)
                     .arg(report.instances)
                     .arg(report.solids);
  if (report.leftOut > 0) text += tr("。作れない面 %1 枚は省きました").arg(report.leftOut);
  if (report.hidden > 0) text += tr("。隠した物 %1 個は省きました").arg(report.hidden);
  if (report.textured > 0) text += tr("。テクスチャ %1 個は色で表示します").arg(report.textured);
  setStatus(text);
}

void MainWindow::syncSkpFile() {
  const QString path = QFileDialog::getOpenFileName(this, tr("SketchUp で直した物を戻す"), QSettings().value("files/importDirectory").toString(),
                                                    tr("SketchUp (*.skp)"));
  if (path.isEmpty()) return;
  // Keep the initial changes unrecorded until we know whether confirmation is needed.
  auto& history = modeler_.history();
  history.beginGroup("Update from SketchUp");
  const auto look = modeler_.syncSkp(utf8(path), false, false);
  if (!look) {
    history.abortGroup();
    reportError(tr("SketchUp のファイルを読めませんでした: %1").arg(QString::fromStdString(look.error())));
    return;
  }
  bool replace = false, remove = false;
  if (!look->edited.empty() || !look->missing.empty()) {
    history.abortGroup();  // Restore the model before asking, without touching undo or redo.
    QMessageBox box(this);
    box.setWindowTitle(tr("SketchUp で直した物を戻す"));
    box.setText(tr("動かした物 %1 個、新しい物 %2 個を戻します。").arg(look->moved.size()).arg(look->added.size()));
    QStringList more;
    if (!look->edited.empty()) more << tr("形を変えた物 %1 個：SketchUp の形に置き換えますか（壁ツールの壁などではなくなります）").arg(look->edited.size());
    if (!look->missing.empty()) more << tr("SketchUp で消した物 %1 個：こちらでも消しますか").arg(look->missing.size());
    box.setInformativeText(more.join(QLatin1Char('\n')));
    auto* both = box.addButton(tr("はい（置き換え・消す）"), QMessageBox::AcceptRole);
    auto* keep = box.addButton(tr("いいえ（動かす・足すだけ）"), QMessageBox::RejectRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != both && box.clickedButton() != keep) return;
    replace = remove = box.clickedButton() == both;
    const auto done = modeler_.syncSkp(utf8(path), replace, remove);
    if (!done) {
      reportError(tr("SketchUp の変更を戻せませんでした: %1").arg(QString::fromStdString(done.error())));
      return;
    }
    setStatus(tr("SketchUp から戻しました：動かした %1・足した %2・置き換えた %3・消した %4（Ctrl+Z で戻せます）")
                  .arg(done->moved.size()).arg(done->added.size()).arg(done->replaced.size()).arg(done->removed.size()));
  } else {
    history.endGroup();
    setStatus(tr("SketchUp から戻しました：動かした %1・足した %2・変わらない %3（Ctrl+Z で戻せます）")
                  .arg(look->moved.size()).arg(look->added.size()).arg(look->unchanged.size()));
  }
  refreshPanels();
}

void MainWindow::exportSkpFile(const QString& path) {
  const Status s = modeler_.exportSkp(utf8(path), selection_);
  if (!s) {
    reportError(tr("SketchUp のファイルを書き出せませんでした: %1").arg(QString::fromStdString(s.message())));
    return;
  }
  statusBar()->showMessage(tr("SketchUp のファイルを書き出しました（物ごとにグループ）: %1").arg(path), 5000);
}

bool MainWindow::exportGltfFile(const QString& path) {
  const Status s = modeler_.exportGltf(utf8(path), selection_);
  if (!s) {
    reportError(tr("glTF を書き出せませんでした: %1").arg(QString::fromStdString(s.message())));
    return false;
  }
  statusBar()->showMessage(tr("glTF を書き出しました（材質の色・透明度・金属感・粗さ付き）: %1").arg(path), 5000);
  return true;
}

void MainWindow::export3dmFile(const QString& path) {
  const Status s = modeler_.export3dm(utf8(path), selection_);
  if (!s) {
    reportError(QString::fromStdString(s.message()));
  } else {
    statusBar()->showMessage(tr("3DM を書き出しました（正確な NURBS、タグはレイヤ）: %1").arg(path), 5000);
  }
}

void MainWindow::keyPressEvent(QKeyEvent* event) {
  // Lane uifuzz1: Esc with the cursor in a panel, the measurement box or on a button did nothing: the tool could not be left
  // until the view was clicked, which draws. What has no use of its own for Esc hands it on to here.
  if (event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier) {
    // Lane panelfix1: a field's value half typed is given up, not taken; that was this Esc (what is selected stays, the
    // next one is the tool's).
    if (fields_->giveUp(viewport_)) return;
    emit viewport_->escapePressed();
    return;
  }
  QMainWindow::keyPressEvent(event);
}

void MainWindow::closeEvent(QCloseEvent* event) {
  if (maybeSave()) {
    event->accept();
  } else {
    event->ignore();
  }
}

}  // namespace sbr::app

namespace sbr::app {
QString MainWindow::openInputPlace(const QString& target) {
  lastError_.clear();
  if (target.startsWith(QStringLiteral("structure:"))) showStructureInputsDialog(target.mid(10).toInt());
  else if (target.startsWith(QStringLiteral("outline:"))) showProjectOutlineDialog(target.mid(8));
  else if (target == QStringLiteral("site_values")) showSiteOrdinanceDialog(QStringLiteral("values"));
  else if (target == QStringLiteral("levels")) showLevelsEditDialog();
  // The status bar is behind the window that asked: what it says is said there.
  const QString why = lastError_;
  if (!why.isEmpty()) statusBar()->clearMessage();
  return why;
}

// Lane blankwalk4: no toolbar, menu or stage said 「バルコニー」; it was a button far down a wall's attributes. With a wall (or its
// window) selected it is made at once; else the next click on one makes it, in the plan of the highest storey.
void MainWindow::wantBalcony() {
  if (selection_.size() == 1 && modeler_.defaultBalcony(selection_.front())) {
    emit panel_->balconyRequested(selection_.front());
    return;
  }
  const doc::FloorLevel* at = nullptr;
  for (const doc::FloorLevel& level : modeler_.document().settings().levels)
    if (doc::floorLevelStorey(level.name) > 0 && (!at || level.elevation > at->elevation)) at = &level;
  if (at) showPlanAt(at->elevation, QString::fromStdString(at->name));
  activateTool(ToolId::Select);
  balconyWanted_ = true;
  setStatus(tr("バルコニーを付ける外壁か、その掃き出し窓をクリックします（やめる時は Esc）"));
}

void MainWindow::setRoofsType(const std::vector<doc::ObjectId>& ids, const QString& type) {
  const auto loads = doc::loadsForBuildUp(modeler_.document(), ids, type.toStdString());  // lane guidefix1 (不具合 4)
  const auto done = modeler_.setRoofType(ids, type.toStdString());
  if (done) tellLoads(QString::fromStdString(loads.note));
  if (!done) reportError(tr("屋根の構成を変えられません: %1").arg(userMessage(QString::fromStdString(done.error()))));
  else if (type.isEmpty()) setStatus(tr("屋根の構成を外しました（寸法はそのまま。Ctrl+Z で戻せます）"));
  else setStatus(tr("屋根の構成を選びました。同じ構成の屋根 %1 つの層と厚さが変わりました（Ctrl+Z で戻せます）").arg(*done));
  refreshPanels();
}

// Lane blankwalk4: a storey's floor in the outline its walls stand round: it was traced corner by corner over them.
void MainWindow::floorFromWalls(const QString& level) {
  for (const doc::FloorLevel& l : modeler_.document().settings().levels) {
    if (QString::fromStdString(l.name) != level) continue;
    const auto outlines = doc::storeyFloorOutlines(modeler_.document(), l.elevation);
    if (outlines.empty()) {
      reportError(tr("%1 の壁が閉じていないので、床の形を決められません。床の道具で角をクリックします").arg(level));
      return;
    }
    showPlanAt(l.elevation, level);
    modeler_.history().beginGroup("Floor From Walls");
    QString stairs;
    for (const auto& outline : outlines) {
      const auto made = slabTool_->make(outline);
      if (!made) {
        modeler_.history().abortGroup();
        reportError(tr("床を作れません: %1").arg(userMessage(QString::fromStdString(made.error()))));
        return;
      }
      if (slabTool_->stairsOpened() > 0) stairs = tr("下の階段の上には開口をあけました。");
    }
    modeler_.history().endGroup();
    setStatus(tr("%1 の床を、外壁の内側の形で作りました（厚さ %2 mm）。%3Ctrl+Z 1 回で戻せます").arg(level, QString::number(slabTool_->thickness()), stairs));
    refreshPanels();
    return;
  }
}

std::vector<doc::ObjectId> MainWindow::outlinesOnGround(const doc::ObjectId& within) const {
  const doc::Document& d = modeler_.document();
  double ground = 0.0;
  for (const doc::FloorLevel& level : d.settings().levels)
    if (doc::isGroundLevelName(level.name)) ground = level.elevation;
  const doc::Object* site = within.empty() ? nullptr : d.find(within);
  const Bnd_Box round = site ? d.worldBounds(*site) : Bnd_Box();
  std::vector<doc::ObjectId> out;
  for (const auto& o : d.objects()) {
    if (o.id == within || o.attributes.count("kind") || !o.parent.empty() || !d.isVisible(o.id)) continue;
    if (o.kind() != doc::ObjectKind::Curve && o.kind() != doc::ObjectKind::Face) continue;
    const Bnd_Box box = d.worldBounds(o);
    if (box.IsVoid() || std::abs(box.CornerMin().Z() - ground) > 1000) continue;
    if (!within.empty() && (round.IsVoid() || box.CornerMin().X() < round.CornerMin().X() - 1 || box.CornerMin().Y() < round.CornerMin().Y() - 1 ||
                            box.CornerMax().X() > round.CornerMax().X() + 1 || box.CornerMax().Y() > round.CornerMax().Y() + 1))
      continue;
    if (d.siteBoundaryGeometry(o.id)) out.push_back(o.id);
  }
  return out;
}

void MainWindow::showSiteBoundaryDialog() {
  // Lane blankwalk1 (S1): refused with nothing chosen, even just after the site was drawn. The one outline on the ground is it; with
  // none, the ground's plan and the rectangle; of several, one is chosen first.
  if (selection_.size() != 1 || !modeler_.document().siteBoundaryGeometry(selection_.front())) {
    const auto drawn = outlinesOnGround();
    if (drawn.size() == 1) {
      setSelection(drawn);
    } else if (selection_.size() != 1) {
      double ground = 0.0;
      for (const doc::FloorLevel& level : modeler_.document().settings().levels)
        if (doc::isGroundLevelName(level.name)) ground = level.elevation;
      showPlanAt(ground, QStringLiteral("GL"));
      if (drawn.empty()) {
        activateTool(ToolId::Rectangle);
        setStatus(tr("敷地の形を線 L か矩形 R で描きます（いまは矩形：2 つの角をクリック。大きさは「12000,11000」のように打って Enter。四角でない時は線 L で閉じます）。描けたら、工程 1 の「描いた輪郭を敷地境界にする」を押します"));
      } else {
        activateTool(ToolId::Select);
        reportError(tr("地面に閉じた輪郭が %1 つあります。敷地の輪郭をクリックしてから、もう一度押します").arg(drawn.size()));
      }
      return;
    }
  }
  const auto outline = selection_.front();
  const auto geometry = modeler_.document().siteBoundaryGeometry(outline);
  if (!geometry) {
    reportError(QString::fromStdString(geometry.error()));
    return;
  }
  const auto& previous = modeler_.document().settings().siteBoundary;
  // Lane persona1b (F-06): the outline's area and the source in one window.
  const auto given = askSource(this, tr("敷地境界"), tr("選んだ輪郭を敷地境界にします（敷地面積 %1 m²）。").arg(geometry->areaMm2 / 1e6, 0, 'f', 3),
                               tr("確認に使った資料（測量図など）"), previous ? QString::fromStdString(previous->source) : QString(), true);
  const bool ok = given.has_value();
  const QString source = given ? given->source : QString();
  if (ok && report(modeler_.setSiteBoundary(doc::SiteBoundary{outline, source.toStdString()})))
    setStatus(tr("敷地境界を設定しました。敷地面積 %1 m²").arg(geometry->areaMm2 / 1e6, 0, 'f', 3));
}

void MainWindow::showSiteRoadDialog() {
  const auto& doc = modeler_.document();
  const auto& boundary = doc.settings().siteBoundary;
  if (!boundary) {
    reportError(tr("先に敷地境界を指定します（線 L か矩形 R で敷地を描いて閉じ、選んでから 申請 › 敷地・配置図 › 選んだ輪郭を敷地境界にする）"));
    return;
  }
  const auto geometry = doc.siteBoundaryGeometry(boundary->outline);
  if (!geometry) {
    reportError(QString::fromStdString(geometry.error()));
    return;
  }
  const auto current = doc.siteRoadEdge(*geometry);
  auto edge = current;
  const auto selected = elementSelection();
  if (!selected.empty()) {
    edge.reset();
    if (selected.size() == 1 && selected.front().objectId == boundary->outline &&
        selected.front().type == TopAbs_EDGE) {
      const auto shape = viewport_->elementShape(selected.front());
      if (!shape.IsNull()) {
        const BRepAdaptor_Curve curve(TopoDS::Edge(shape));
        if (curve.GetType() == GeomAbs_Line)
          edge = geometry->matchEdge(curve.Value(curve.FirstParameter()), curve.Value(curve.LastParameter()));
      }
    }
  }
  if (!edge) {
    // Lane blankwalk1 (S3): asked for the side and was done: it had to be chosen and the button pressed again. It waits for it.
    double ground = 0.0;
    for (const doc::FloorLevel& level : doc.settings().levels)
      if (doc::isGroundLevelName(level.name)) ground = level.elevation;
    if (!viewport_->planCut() || std::abs(viewport_->workOffset() - ground) > 1) showPlanAt(ground, QStringLiteral("GL"));
    setSelection({});
    viewport_->fitObjects({boundary->outline});
    activateTool(ToolId::Select);
    roadSideWanted_ = true;
    setStatus(tr("道路に面した敷地の線を 1 本クリックします（クリックすると、道路の窓が開きます。やめる時は Esc か、ほかの道具）"));
    return;
  }
  // docs/369: the road already on the chosen edge (the first road or another road of a corner site).
  doc::SiteRoad road;
  bool onEdge = false;
  for (const auto& r : doc.siteRoadEdges(*geometry))
    if (r.edge[0].Distance((*edge)[0]) <= tolerance::kLinear && r.edge[1].Distance((*edge)[1]) <= tolerance::kLinear) {
      road = *r.road;
      onEdge = true;
    }
  QDialog dialog(this);
  dialog.setWindowTitle(tr("道路・接道情報"));
  auto* form = new QFormLayout(&dialog);
  form->addRow(new QLabel(tr("選んだ境界辺 %1 m。接道長は確認した値を入力します。")
                             .arg((*edge)[0].Distance((*edge)[1]) / 1000.0, 0, 'f', 3)));
  // docs/369: a corner site (角地) has a road on more than one edge. With a road on another edge already, the new one is
  // added beside it (checked) or takes the first road's place (unchecked, as before).
  auto* another = new QCheckBox(tr("角地：今の道路を残し、別の道路として足す"));
  another->setObjectName(QStringLiteral("siteRoadAnother"));
  another->setChecked(current && !onEdge);
  another->setEnabled(current && !onEdge);
  form->addRow(another);
  // Lane persona1b (F-08): the kinds of 法第42条 to pick, words of one's own still allowed.
  auto* kind = roadKindBox(QString::fromStdString(road.kind));
  kind->setObjectName(QStringLiteral("siteRoadKind"));
  auto* source = new QLineEdit(QString::fromStdString(road.source));
  source->setObjectName(QStringLiteral("siteRoadSource"));
  auto addLength = [&](const QString& label, const char* name, double valueMm, QWidget* beside = nullptr) {
    auto* field = new NumberSpinBox(NumberSpinBox::Kind::Plain);
    field->setObjectName(QString::fromLatin1(name));
    field->setDecimals(3);
    field->setRange(0, 10000);
    field->setSuffix(QStringLiteral(" m"));
    field->setSpecialValueText(tr("未入力"));
    field->setValue(valueMm / 1000.0);
    if (!beside) {
      form->addRow(label, field);
      return field;
    }
    auto* both = new QWidget;
    auto* line = new QHBoxLayout(both);
    line->setContentsMargins(0, 0, 0, 0);
    line->addWidget(field, 1);
    line->addWidget(beside);
    form->addRow(label, both);
    return field;
  };
  form->addRow(tr("道路種別"), kind);
  auto* kindNote = new QLabel(tr("2項道路で幅員 4 m 未満の時は、道路の中心線から 2 m の後退線を配置図に描き、敷地の境界として測ります。"));
  kindNote->setWordWrap(true);
  form->addRow(kindNote);
  auto* width = addLength(tr("幅員"), "siteRoadWidth", road.widthMm);
  if (road.widthMm <= 200e3) width->setMaximum(200);  // lane lawsafe1: as Modeler::setSiteRoad
  // Lane blankwalk2 (S4): the side's own length in faint letters beside the field; a press writes it (never by itself: the
  // length checked may be less, where a neighbour's land or a ditch lies between).
  const double side = std::round((*edge)[0].Distance((*edge)[1])) / 1000.0;
  auto* sideLength = new QToolButton;
  sideLength->setObjectName(QStringLiteral("siteRoadFrontageSide"));
  sideLength->setAutoRaise(true);
  sideLength->setText(tr("辺の長さ %1 m を入れる").arg(side, 0, 'f', 3));
  sideLength->setToolTip(tr("敷地のこの辺の長さです。全部が道路に接している事を確かめてから押します"));
  {
    QPalette faint = sideLength->palette();
    faint.setColor(QPalette::ButtonText, faint.color(QPalette::PlaceholderText));
    sideLength->setPalette(faint);
  }
  auto* frontage = addLength(tr("接道長（確認した値）"), "siteRoadFrontage", road.frontageMm, sideLength);
  connect(sideLength, &QToolButton::clicked, frontage, [frontage, side] { frontage->setValue(side); });
  // Lane auditfix1 (審査 A-3): the road surface's height at its centre (model Z), written on the site plan and the sections.
  auto* surface = new QLineEdit(road.surfaceZ ? QString::number(*road.surfaceZ, 'g', 10) : QString());
  surface->setObjectName(QStringLiteral("siteRoadSurfaceZ"));
  surface->setPlaceholderText(tr("未入力（高さの検討の道路の高さがあれば使う）"));
  form->addRow(tr("路面の中心の高さ：モデル高さ Z（mm）"), surface);
  form->addRow(tr("確認資料"), source);
  source->setPlaceholderText(tr("例：道路台帳の写し、市の道路課で確認（日付）"));
  auto* reason = new QLabel;  // lane uxreview2: OK was grey without a word
  reason->setObjectName(QStringLiteral("siteRoadReason"));
  form->addRow(reason);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("道路を決める"));
  auto* submit = buttons->button(QDialogButtonBox::Ok);
  const auto refresh = [submit, source, surface, reason] {
    bool number = true;
    const auto z = surface->text().trimmed();
    if (!z.isEmpty()) number = std::isfinite(z.toDouble(&number)) && number;
    const bool sourced = !source->text().trimmed().isEmpty();
    submit->setEnabled(sourced && number);
    reason->setText(!number ? tr("路面の高さは数で入れると「道路を決める」を押せます") : !sourced ? tr("確認に使った資料を書くと「道路を決める」を押せます") : QString());
  };
  refresh();
  connect(source, &QLineEdit::textChanged, &dialog, refresh);
  connect(surface, &QLineEdit::textChanged, &dialog, refresh);
  // docs/369: take the road on this edge away (the next road, if any, becomes the first).
  bool remove = false;
  QPushButton* roadRemoveButton = nullptr;
  if (onEdge) {
    // Lane persona1b (U-14): taking the road away sits apart at the left, not between OK and キャンセル.
    auto* removeButton = new QPushButton(tr("この辺の道路を外す..."));
    removeButton->setObjectName(QStringLiteral("siteRoadRemove"));
    removeButton->setAutoDefault(false);
    roadRemoveButton = removeButton;
    connect(removeButton, &QPushButton::clicked, &dialog, [&dialog, &remove] {
      if (QMessageBox::question(&dialog, tr("道路を外す"), tr("この辺の道路の入力（種別・幅員・接道長・確認資料）を外しますか？"
                                                             "（編集 › 元に戻す で戻せます）")) != QMessageBox::Yes)
        return;
      remove = true;
      dialog.accept();
    });
  }
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  {
    auto* row = new QHBoxLayout;
    if (roadRemoveButton) row->addWidget(roadRemoveButton);
    row->addStretch(1);
    row->addWidget(buttons);
    form->addRow(row);
  }
  if (dialog.exec() != QDialog::Accepted) return;
  if (remove) {
    if (report(modeler_.clearSiteRoadAt(*edge))) setStatus(tr("道路を外しました（Ctrl+Z で戻せます）"));
    return;
  }
  road.kind = kind->currentText().trimmed().toStdString();
  road.source = source->text().trimmed().toStdString();
  road.widthMm = width->value() * 1000.0;
  road.frontageMm = frontage->value() * 1000.0;
  road.surfaceZ.reset();
  if (const auto z = surface->text().trimmed(); !z.isEmpty()) road.surfaceZ = z.toDouble();
  if (report(modeler_.setSiteRoad(*edge, std::move(road), another->isChecked())))
    setStatus(tr("道路・接道情報を設定しました（Ctrl+Z で戻せます）"));
}

void MainWindow::showSiteGroundDialog() {
  const auto& doc = modeler_.document();
  const auto& site = doc.settings().siteBoundary;
  if (!site) {
    reportError(tr("先に敷地境界を指定します（線 L か矩形 R で敷地を描いて閉じ、選んでから 申請 › 敷地・配置図 › 選んだ輪郭を敷地境界にする）"));
    return;
  }
  const auto& previous = site->ground;
  auto outline = selection_.size() == 1 ? selection_.front() :
      selection_.empty() && previous ? previous->outline : doc::ObjectId{};
  doc::ObjectId selectedBuilding;
  if (selection_.size() == 2) {
    for (std::size_t i = 0; i < selection_.size(); ++i) {
      const auto& perimeter = selection_[i];
      const auto& candidate = selection_[1 - i];
      if (perimeter != site->outline && doc.siteGroundBuildingPlacement(perimeter, candidate) &&
          doc.siteBoundaryGeometry(perimeter)) {
        outline = perimeter;
        selectedBuilding = candidate;
        break;
      }
    }
  }
  long long fromWalls = -1;  // lane blankwalk1: the outline was made from the walls just now (the revision it made)
  // Lane uxwalk1: whatever happened to be selected (the frame, a wall) was refused with the kind of line wanted, and nothing
  // told where to draw it. The one given before is opened again; with none, the ground's plan and the rectangle tool.
  double ground = 0.0;
  for (const doc::FloorLevel& level : doc.settings().levels)
    if (level.name == "GL") ground = level.elevation;
  // Lane codereview4: a line or a face drawn to be the outline, that does not close or crosses itself, is refused below: not the one
  // given before in its place without a word.
  const auto* chosen = selection_.size() == 1 ? doc.find(selection_.front()) : nullptr;
  const bool drawnOutline = chosen && chosen->id != site->outline && !chosen->attributes.count("kind") &&
                            (chosen->kind() == doc::ObjectKind::Curve || chosen->kind() == doc::ObjectKind::Face);
  if (selectedBuilding.empty() && !drawnOutline && (outline.empty() || outline == site->outline || !doc.siteBoundaryGeometry(outline))) {
    if (previous && doc.siteBoundaryGeometry(previous->outline)) {
      outline = previous->outline;
    } else {
      // Drawn already: the one plain outline on the ground within the site (under the walls it can hardly be clicked). Lane
      // codereview4: of several (a parking space, a terrace) the last was taken, and its heights made the 地盤面: which one is asked.
      const auto drawn = outlinesOnGround(site->outline);
      const auto candidates = drawn.size();
      outline = drawn.empty() ? doc::ObjectId{} : drawn.back();
      if (candidates > 1) {
        showPlanAt(ground, QStringLiteral("GL"));
        reportError(tr("敷地の中に閉じた輪郭が %1 つあります。建物が地面に接する輪郭を1つ選んでから、もう一度押します").arg(candidates));
        return;
      }
    }
    // Lane blankwalk1 (S33): not drawn a second time: the outer walls of the lowest storey stand round it.
    if (const auto round = outline.empty() ? doc::Modeler::lowestStoreyOutline(doc) : std::vector<gp_Pnt>{}; !round.empty()) {
      std::vector<gp_Pnt> at;
      for (const gp_Pnt& p : round) at.emplace_back(p.X(), p.Y(), ground);
      if (const auto made = modeler_.createPolygon(at, tr("接地外周（1 階の外壁の通り芯）").toStdString())) outline = *made, fromWalls = modeler_.history().revision();
    }
    if (outline.empty() || outline == site->outline) {
      showPlanAt(ground, QStringLiteral("GL"));
      activateTool(ToolId::Rectangle);
      setTransientStatus(tr("建物が地面に接する輪郭（外壁の通り芯の四角など）を描きます。描いたら、もう一度「接地外周・高さを開く」を押します（四角でない時は線 L で閉じます）"), 30000);
      return;
    }
  }
  if (outline.empty() || outline == site->outline) {
    reportError(tr("敷地境界とは別に、建物が地面に接する閉じた輪郭を1つ選びます"));
    return;
  }
  const auto geometry = doc.siteBoundaryGeometry(outline);
  if (!geometry) {
    reportError(tr("接地外周には、交差しない閉じた水平の折れ線か水平面を指定します"));
    return;
  }
  doc::SiteGround input{outline, {}, {}, {}};
  auto vertices = geometry->vertices;
  if (previous && previous->outline == outline) {
    if (const auto saved = doc.siteGroundReport(*previous)) {
      input = *previous;
      vertices = saved->vertices;
    }
  }
  QDialog dialog(this);
  dialog.setWindowTitle(tr("建物の接地外周・高さ"));
  auto* form = new QFormLayout(&dialog);
  if (fromWalls >= 0) form->addRow(new QLabel(tr("接地外周は、1 階の外壁の通り芯から作りました。違う時はキャンセルして、地面に輪郭を描いて選びます。")));
  form->addRow(new QLabel(tr("図で測点を選び、基準点からの高さを mm で入力します。")));
  auto* datum = new QLineEdit(QString::fromStdString(input.datum));
  datum->setObjectName(QStringLiteral("siteGroundDatum"));
  auto* source = new QLineEdit(QString::fromStdString(input.source));
  source->setObjectName(QStringLiteral("siteGroundSource"));
  form->addRow(tr("高さの基準点"), datum);
  // docs/293: the datum's height in the model (optional): the ground level then gets a model height.
  auto* datumZ = new QLineEdit(input.datumZ ? QString::number(*input.datumZ, 'f', 0) : QString());
  datumZ->setObjectName(QStringLiteral("siteGroundDatumZ"));
  datumZ->setPlaceholderText(tr("未入力でもよい"));
  form->addRow(tr("基準点のモデル高さ Z（mm）"), datumZ);
  form->addRow(tr("確認資料"), source);

  const doc::ObjectId linked = previous && previous->placement ? previous->placement->building : doc::ObjectId{};
  auto* building = new QComboBox;
  building->setObjectName(QStringLiteral("siteGroundBuilding"));
  building->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  building->setMinimumContentsLength(26);
  if (linked.empty()) building->addItem(tr("未指定"), QString());
  for (const auto& object : doc.objects()) {
    if (!doc.siteGroundBuildingPlacement(outline, object.id)) continue;
    const auto id = QString::fromStdString(object.id);
    const auto name = QString::fromStdString(doc::shownName(object.name));
    building->addItem(name.isEmpty() ? id : tr("%1  [%2]").arg(name, id.left(8)), id);
  }
  if (!linked.empty()) {
    const auto id = QString::fromStdString(linked);
    if (building->findData(id) < 0) building->addItem(tr("以前の建物を参照できません（消えたか、入れ替わりました）"), id);
    building->setCurrentIndex(building->findData(id));
  }
  if (selectedBuilding.empty() && !previous) selectedBuilding = doc.frameOnSiteGround(outline);  // lane guidefix1 (不具合 18)
  if (!selectedBuilding.empty())
    building->setCurrentIndex(building->findData(QString::fromStdString(selectedBuilding)));
  form->addRow(tr("関連する建物"), building);
  auto* placementMessage = new QLabel;
  placementMessage->setWordWrap(true);
  form->addRow(placementMessage);
  auto* confirmPlacement = new QCheckBox(tr("現在の建物位置と接地外周・測点を照合した"));
  confirmPlacement->setObjectName(QStringLiteral("siteGroundConfirmPlacement"));
  form->addRow(confirmPlacement);
  const auto refreshPlacement = [&] {
    const auto chosen = building->currentData().toString().toStdString();
    const auto status = previous ? doc.checkSiteGroundPlacement(*previous) : Status::success();
    const bool changed = previous && chosen != linked;
    confirmPlacement->setChecked(false);
    confirmPlacement->setVisible(changed || !status);
    if (!status) {
      placementMessage->setText(QString::fromStdString(status.message()));
    } else if (changed) {
      placementMessage->setText(tr("新しく選んだ建物と測点を照合します。"));
    } else {
      placementMessage->setText(tr("建物を関連付けると、配置が変わったときに再照合を案内します。"));
    }
  };
  connect(building, &QComboBox::currentIndexChanged, &dialog, refreshPlacement);
  refreshPlacement();

  auto* diagram = new QLabel;
  diagram->setFixedSize(460, 175);
  diagram->setAccessibleName(tr("接地外周の平面図"));
  auto* diagramRow = new QHBoxLayout;
  diagramRow->addWidget(diagram, 0, Qt::AlignHCenter);
  form->addRow(diagramRow);
  double minX = vertices.front().X(), maxX = minX;
  double minY = vertices.front().Y(), maxY = minY;
  for (const auto& p : vertices) {
    minX = std::min(minX, p.X());
    maxX = std::max(maxX, p.X());
    minY = std::min(minY, p.Y());
    maxY = std::max(maxY, p.Y());
  }
  const double scale = std::min(380 / (maxX - minX), 117 / (maxY - minY));
  QPolygonF trace;
  for (const auto& p : vertices)
    trace.append(QPointF(230 + (p.X() - (minX / 2 + maxX / 2)) * scale,
                         87.5 - (p.Y() - (minY / 2 + maxY / 2)) * scale));
  auto* table = new QTableWidget(static_cast<int>(vertices.size()), 3);
  table->setObjectName(QStringLiteral("siteGroundSamples"));
  table->setHorizontalHeaderLabels({tr("X (mm)"), tr("Y (mm)"), tr("高さ (mm)")});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  QStringList names;
  for (int i = 0; i < table->rowCount(); ++i) {
    names << QStringLiteral("P%1").arg(i + 1);
    const auto& p = vertices[static_cast<std::size_t>(i)];
    const auto fixed = [](double value) {
      auto* item = new QTableWidgetItem(QString::number(value, 'f', 3));
      item->setFlags(item->flags() & ~Qt::ItemIsEditable);
      return item;
    };
    table->setItem(i, 0, fixed(p.X()));
    table->setItem(i, 1, fixed(p.Y()));
    const QString height = input.samples.empty() ? QString() :
        QString::number(input.samples[static_cast<std::size_t>(i)][2], 'g', 17);
    table->setItem(i, 2, new QTableWidgetItem(height));
  }
  table->setVerticalHeaderLabels(names);
  form->addRow(table);
  // A4-1: the parts within 3 m (the designer's), one a line; checked against the perimeter on OK.
  auto* zones = new QPlainTextEdit(QString::fromStdString(doc::groundZonesText(vertices, input.zones)));
  zones->setObjectName(QStringLiteral("siteGroundZones"));
  zones->setPlaceholderText(tr("高低差が 3 m を超える時の区分（1 行に 1 区分。接地外周を測点の順に 1 周、重ならずに覆う）\n"
                               "例）南: P4+3000 > P2+3000\n　　北: P2+3000 > P4+3000"));
  zones->setToolTip(tr("点は P3（測点）、P2+3000（P2 から次の測点へ 3000 mm）、(X, Y)（mm）。1 つの区分に範囲が 2 つ以上ある時は ; で区切る"));
  zones->setFixedHeight(zones->fontMetrics().lineSpacing() * 4 + 12);
  form->addRow(tr("区分（3 m 以内ごと）"), zones);

  std::vector<QToolButton*> markers;
  for (int row = 0; row < table->rowCount(); ++row) {
    auto* marker = new QToolButton(diagram);
    marker->setText(names[row]);
    marker->setObjectName(QStringLiteral("siteGroundPoint%1").arg(row + 1));
    marker->setToolTip(tr("%1 の高さを入力").arg(names[row]));
    marker->setAccessibleName(marker->toolTip());
    marker->setFocusPolicy(Qt::NoFocus);
    marker->setCheckable(true);
    marker->setCursor(Qt::PointingHandCursor);
    marker->adjustSize();
    const QPoint at = trace[row].toPoint();
    const int w = marker->width(), h = marker->height();
    const std::array<QPoint, 8> offsets{QPoint(6, -h - 3), QPoint(-w - 6, -h - 3),
        QPoint(6, 3), QPoint(-w - 6, 3), QPoint(12, -h / 2), QPoint(-w - 12, -h / 2),
        QPoint(-w / 2, -h - 13), QPoint(-w / 2, 13)};
    for (const QPoint& offset : offsets) {
      QRect rect(at + offset, marker->size());
      rect.moveLeft(std::clamp(rect.left(), 0, diagram->width() - w));
      rect.moveTop(std::clamp(rect.top(), 0, diagram->height() - h));
      marker->move(rect.topLeft());
      if (std::none_of(markers.begin(), markers.end(), [&](const auto* placed) {
            return placed->geometry().adjusted(-2, -2, 2, 2).intersects(rect);
          })) break;
    }
    markers.push_back(marker);
    connect(marker, &QToolButton::clicked, &dialog, [table, row] {
      table->setFocus();
      table->setCurrentCell(row, 2);
      table->editItem(table->item(row, 2));
    });
  }
  const auto paintDiagram = [&] {
    const auto palette = diagram->palette();
    QPixmap pixmap(diagram->size());
    pixmap.fill(palette.color(QPalette::Base));
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor ink = palette.color(QPalette::Text);
    const QColor accent = palette.color(QPalette::Highlight);
    painter.setPen(QPen(ink, 1.4));
    painter.drawPolygon(trace);
    for (int row = 0; row < table->rowCount(); ++row) {
      auto* marker = markers[static_cast<std::size_t>(row)];
      const bool active = row == table->currentRow();
      marker->setChecked(active);
      if (active) marker->raise();
      const QColor color = active ? accent : ink;
      painter.setPen(QPen(color, active ? 2 : 1));
      painter.drawLine(trace[row], marker->geometry().center());
      painter.setBrush(active ? accent : palette.color(QPalette::Base));
      painter.drawEllipse(trace[row], active ? 5 : 3, active ? 5 : 3);
    }
    painter.end();
    diagram->setPixmap(pixmap);
  };
  connect(table, &QTableWidget::currentCellChanged, &dialog, paintDiagram);
  for (auto* marker : markers)
    connect(marker, &QToolButton::clicked, &dialog, paintDiagram);
  paintDiagram();

  const QString legalStatus = tr("法令上の地盤面（令2条2項）は、保存後に図面一式の地盤面算出表で確かめます。高低差が3mを超える時の区分は設計者が決めます。");
  auto* message = new QLabel(legalStatus);
  message->setObjectName(QStringLiteral("siteGroundMessage"));
  message->setWordWrap(true);
  form->addRow(message);
  const auto clearValidation = [message, legalStatus] { message->setText(legalStatus); };
  connect(table, &QTableWidget::itemChanged, &dialog, clearValidation);
  connect(datum, &QLineEdit::textEdited, &dialog, clearValidation);
  connect(source, &QLineEdit::textEdited, &dialog, clearValidation);
  connect(zones, &QPlainTextEdit::textChanged, &dialog, clearValidation);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("接地外周を決める"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    input.datum = datum->text().trimmed().toStdString();
    input.source = source->text().trimmed().toStdString();
    input.datumZ.reset();
    if (const auto zText = datumZ->text().trimmed(); !zText.isEmpty()) {
      bool zOk = false;
      const double z = zText.toDouble(&zOk);
      if (!zOk || !std::isfinite(z)) {
        message->setText(tr("基準点のモデル高さは数値（mm）で入力します。"));
        return;
      }
      input.datumZ = z;
    }
    input.samples.clear();
    for (int i = 0; i < table->rowCount(); ++i) {
      bool ok = false;
      const double value = table->item(i, 2)->text().trimmed().toDouble(&ok);
      if (!ok || !std::isfinite(value)) {
        message->setText(tr("P%1 の高さを入力します。").arg(i + 1));
        table->setCurrentCell(i, 2);
        return;
      }
      const auto& p = vertices[static_cast<std::size_t>(i)];
      input.samples.push_back({p.X(), p.Y(), value});
    }
    const auto parsed = doc::parseGroundZones(vertices, zones->toPlainText().toStdString());
    if (!parsed) {
      message->setText(tr("区分：%1").arg(QString::fromStdString(parsed.error())));
      return;
    }
    input.zones = *parsed;
    const auto status = modeler_.setSiteGround(input, building->currentData().toString().toStdString(),
                                              confirmPlacement->isChecked());
    if (!status) {
      message->setText(QString::fromStdString(status.message()));
      return;
    }
    dialog.accept();
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form->addRow(buttons);
  dialog.resize(620, 720);
  if (dialog.exec() == QDialog::Accepted) setStatus(tr("接地外周と高さを設定しました。配置図で参考平均を確認できます。"));
  else if (fromWalls >= 0 && modeler_.history().revision() == fromWalls) modeler_.undo();  // the outline goes with it
}

void MainWindow::startNewProject(bool wallToo) {
  if (auto* kind = wallToo ? findChild<QComboBox*>(QStringLiteral("architectureWallType")) : nullptr) {
    const int siding = kind->findData(QStringLiteral("exterior_siding"));
    if (siding >= 0 && (kind->currentIndex() != siding || wallTool_->settings().type != "exterior_siding")) {
      kind->setCurrentIndex(siding);
      emit kind->activated(siding);  // as the person's pick: the wall tool takes it (and becomes the tool)
    }
  }
  activateTool(ToolId::Select);  // after the wall's pick, which turns the wall tool on
  showPermitWorkflow();  // its list opens at 「1 敷地」
}

void MainWindow::showPermitWorkflow() {
  const auto name = QStringLiteral("permitWorkflowDock");
  if (auto* existing = findChild<PanelDock*>(name)) return rightColumn_->open(existing);
  auto* dock = new PanelDock(tr("申請図の工程"), this);
  dock->setObjectName(name);
  rightColumn_->add(dock, tr("工程"), 0, RightColumn::Role::Work);
  using Action = PermitWorkflowPanel::Action;
  auto* panel = new PermitWorkflowPanel(modeler_.document(), [this](Action action, const QString& target) {
    const auto trigger = [this](const char* id) {
      if (auto* menuAction = findChild<QAction*>(QString::fromLatin1(id))) menuAction->trigger();
    };
    switch (action) {
      case Action::Boundary: trigger("setSiteBoundaryAction"); break;
      case Action::North: trigger("siteNorthByAngleAction"); break;
      case Action::Levels: trigger("editLevelsAction"); break;  // docs/lanes/uxreview1.md
      case Action::Grid: trigger("createGridAction"); break;
      case Action::LayoutStorey: trigger("layoutStoreyAction"); break;  // lane uxwalk1
      case Action::MenuCommand: {  // the action's name, then what it works on (each on a line): selected first
        const QStringList parts = target.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        if (parts.isEmpty()) break;
        if (parts.size() > 1) {
          std::vector<doc::ObjectId> on;
          for (const QString& id : parts.mid(1)) on.push_back(id.toStdString());
          setSelection(on);
        }
        trigger(parts.front().toLatin1().constData());
        break;
      }
      case Action::OpeningPerformance: {
        const doc::OpeningSchedule schedule = doc::openingSchedule(modeler_.document());
        const doc::OpeningRow* first = nullptr;
        for (const auto& r : schedule.rows) {
          if (target == QStringLiteral("sun")) {  // lane blankwalk5: the ones whose sun is not told (告示266号 1(3)ロ)
            if (r.inner || doc::energyDoor(r) || r.solarGain >= 0 || r.glassSolarGain >= 0 || !r.shading.empty()) continue;
          } else if (r.inner || r.uValue >= 0) {
            continue;
          }
          if (!first || (first->kind != "window" && r.kind == "window")) first = &r;
        }
        if (!first) {  // (「sun」: all told, one falls short: the schedule shows which)
          if (target == QStringLiteral("sun")) showSchedulesDialog();
          break;
        }
        const doc::ObjectId host = first->host;
        const int index = static_cast<int>(first->index);
        setSelection({host});
        showOpeningPerformanceDialog(host, index);
        refreshPanels();
        break;
      }
      case Action::Balcony: wantBalcony(); break;             // lane blankwalk4
      case Action::FloorFromWalls: floorFromWalls(target); break;  // lane blankwalk4
      case Action::DrawInPlan: {
        // A stair starts on the lowest floor, a roof on the highest level (軒高): their plan, then the tool.
        // Lane blankwalk2: "tool\nlevel": that level's plan.
        const doc::FloorLevel* at = nullptr;
        const QString what = target.section(QLatin1Char('\n'), 0, 0), named = target.section(QLatin1Char('\n'), 1);
        const bool roof = what == QStringLiteral("roof");
        for (const doc::FloorLevel& level : modeler_.document().settings().levels)
          if (!named.isEmpty() ? QString::fromStdString(level.name) == named : roof ? !at || level.elevation > at->elevation
                   : doc::floorLevelStorey(level.name) > 0 && (!at || level.elevation < at->elevation))
            at = &level;
        if (at) showPlanAt(at->elevation, QString::fromStdString(at->name));
        activateTool(roof ? ToolId::Roof : what == QStringLiteral("wall") ? ToolId::Wall : what == QStringLiteral("room") ? ToolId::Room
                     : what == QStringLiteral("slab") ? ToolId::Slab : ToolId::Stair);
        break;
      }
      case Action::Zone: trigger("siteZoneAction"); break;  // docs/206
      case Action::Outline:  // docs/214; docs/390: `target` an item to open at
        if (target.isEmpty()) trigger("projectOutlineAction");
        else showProjectOutlineDialog(target);
        break;
      case Action::WordForms: trigger("permitWordForms"); break;
      case Action::Submission: trigger("permitSubmissionAction"); break;
      case Action::EnergyRoute: trigger("energyRouteAction"); break;  // docs/215
      case Action::HeightConditions: showSiteHeightConditionsDialog(); break;
      case Action::RoadHeightPlane: showRoadHeightPlaneDialog(); break;
      case Action::NeighborHeight: showBoundaryHeightDialog(BoundaryHeightStudy::Neighbor); break;
      case Action::NorthHeight: showBoundaryHeightDialog(BoundaryHeightStudy::North); break;
      case Action::HeightDistrict: showBoundaryHeightDialog(BoundaryHeightStudy::District); break;
      case Action::CombinedHeight: showCombinedHeightDialog(); break;
      case Action::FireSpread: showFireSpreadReview(); break;
      case Action::FireCompartment: showFireCompartmentReview(); break;
      case Action::Equipment: trigger("equipmentAction"); break;      // docs/226
      case Action::StructureInputs:  // docs/367; lane uxwalk3: "tab\nfield"
        showStructureInputsDialog(target.section(QLatin1Char('\n'), 0, 0).toInt(), target.section(QLatin1Char('\n'), 1));
        break;
      case Action::ShowOpening: showOpeningInTheWay(target); break;  // lane uxwalk3
      case Action::Device: {  // docs/367; docs/lanes/rules-fire.md: "kind\nid…" also selects the places still short
        QStringList parts = target.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        const std::string kind = parts.isEmpty() ? std::string() : parts.takeFirst().toStdString();
        chooseDevice(kind);
        if (!parts.isEmpty()) {  // after the tool is in hand, so the places stay selected
          std::vector<doc::ObjectId> ids;
          for (const QString& id : parts) ids.push_back(id.toStdString());
          // Lane uxwalk1: a click puts it on the plan's storey, and 1FL's was open with every place still short on 2FL: the
          // plan of the lowest storey still short, unless the one open is short of it too. (A stair: at its upper end.)
          const doc::FloorLevel* go = nullptr;
          bool here = false;
          for (const doc::ObjectId& id : ids) {
            const doc::Object* o = modeler_.document().find(id);
            const Bnd_Box box = o ? modeler_.document().worldBounds(*o) : Bnd_Box();
            if (box.IsVoid()) continue;
            const auto kindOf = o->attributes.find("kind");
            const bool stair = kindOf != o->attributes.end() && kindOf->second == "stair";
            const double z = stair ? box.CornerMax().Z() : box.CornerMin().Z();
            const doc::FloorLevel* at = nullptr;
            for (const doc::FloorLevel& level : modeler_.document().settings().levels)
              if (doc::floorLevelStorey(level.name) != 0 && level.elevation < z + 300 && (!at || level.elevation > at->elevation)) at = &level;
            if (!at) continue;
            here = here || (viewport_->planCut() && std::abs(viewport_->workOffset() - at->elevation) < 1);
            if (!go || at->elevation < go->elevation) go = at;
          }
          if (go && !here) {
            showPlanAt(go->elevation, QString::fromStdString(go->name));
            chooseDevice(kind);
          }
          setSelection(ids);
        }
        break;
      }
      case Action::SavedRoad:
        setSelection({});
        [[fallthrough]];
      case Action::Road: showSiteRoadDialog(); break;
      case Action::SavedGround:
        if (const auto& site = modeler_.document().settings().siteBoundary; site && site->ground)
          setSelection({site->ground->outline});
        [[fallthrough]];
      case Action::Ground: showSiteGroundDialog(); break;
      case Action::SiteDrainage: showSiteDrainageDialog(); break;  // docs/369
      case Action::SiteFence:  // docs/lanes/fence.md. Lane smallfix6: nothing selected and no fence yet: draw one on the site
        if (const auto given = nlohmann::json::parse(modeler_.document().settings().siteFences, nullptr, false);
            !given.is_object() || given.value("fences", nlohmann::json::array()).empty()) {
          // Lane guidefix1 (不具合 8): the row says 「塀が無い時は『塀なし』」, and its button only drew: asked which.
          QMessageBox box(QMessageBox::Question, tr("塀"), tr("敷地に塀はありますか？"), QMessageBox::Cancel, this);
          box.setObjectName(QStringLiteral("siteFenceChoice"));
          auto* draw = box.addButton(tr("塀を描く"), QMessageBox::AcceptRole);
          draw->setObjectName(QStringLiteral("siteFenceChoiceDraw"));
          // Lane uxwalk1: a line still selected (the drain's, given just before) became a fence at once: asked too.
          bool line = false;
          for (const doc::ObjectId& id : selection_)
            if (const auto* o = modeler_.document().find(id)) line = line || o->kind() == doc::ObjectKind::Curve;
          auto* lines = line ? box.addButton(tr("選んでいる線を塀にする"), QMessageBox::AcceptRole) : nullptr;
          if (lines) lines->setObjectName(QStringLiteral("siteFenceChoiceLines"));
          auto* none = box.addButton(tr("塀なし（確認した）"), QMessageBox::AcceptRole);
          none->setObjectName(QStringLiteral("siteFenceChoiceNone"));
          box.exec();
          if (lines && box.clickedButton() == lines) {
            showSiteFenceDialog();
            refreshPanels();
          } else if (box.clickedButton() == draw) {
            viewport_->setStandardView(Viewport::StandardView::Top);
            activateTool(ToolId::Fence);
          } else if (box.clickedButton() == none) {
            nlohmann::json out = given.is_object() ? given : nlohmann::json::object();
            out["none"] = true;
            if (report(modeler_.setSiteFences(out.dump()))) setStatus(tr("「塀なし（確認した）」にしました（Ctrl+Z で戻せます）"));
            refreshPanels();
          }
          break;
        }
        showSiteFenceDialog();
        refreshPanels();
        break;
      case Action::Porch:  // docs/lanes/porch.md: a porch's row: that porch; the empty row: how to add one
        if (!target.isEmpty() && modeler_.document().find(target.toStdString())) {
          setSelection({target.toStdString()});
          showPorchDialog(target.toStdString());
        } else {
          setStatus(tr("玄関・勝手口の扉を選びます（平面なら扉の記号をクリック、または扉のある壁を選ぶ）。プロパティの開口の行の「この扉に付ける ▾」から「ポーチを付ける...」「外に段を付ける...」を押します"));
        }
        refreshPanels();
        break;
      case Action::Basement: showBasementDialog(); refreshPanels(); break;  // A4-4
      case Action::SiteOrdinance: showSiteOrdinanceDialog(target); refreshPanels(); break;  // docs/lanes/region2.md
      case Action::DistrictPlan: showDistrictPlanDialog(target); refreshPanels(); break;  // lane district
      // docs/lanes/smallfix4.md: stage 8's foundation plan whose sills changed: the same inputs, previewed; or its dialog.
      case Action::RegenerateFoundation:
        if (addSillsToFoundation(target.toStdString())) break;  // lane sameid1
        if (!previewFoundation("{}", target.toStdString())) reportError(lastError_);
        break;
      case Action::FoundationPlan: {
        const doc::Object* plan = modeler_.document().find(target.toStdString());
        std::string type = "strip";
        if (plan && plan->attributes.count("foundation_plan")) {
          const nlohmann::json manifest = nlohmann::json::parse(plan->attributes.at("foundation_plan"), nullptr, false);
          if (manifest.is_object() && manifest.contains("inputs")) type = manifest.at("inputs").value("type", std::string("strip"));
        }
        setSelection({target.toStdString()});
        if (type == "pads") showFoundationPadsDialog();
        else if (type == "mat") showFoundationMatDialog();
        else showFoundationDialog();
        refreshPanels();
        break;
      }
      case Action::RoadZones: showRoadZonesDialog(); refreshPanels(); break;  // docs/lanes/height2.md
      case Action::ShadowConditions: showShadowConditionsDialog(); refreshPanels(); break;  // docs/lanes/height2.md
      case Action::VentilationCalc: showVentilationCalcDialog(target.toStdString()); break;  // A2-6 (docs/lanes/vent3.md)
      case Action::EnvelopeTable: showScheduleTab(target.toInt()); refreshPanels(); break;  // docs/lanes/energy1.md
      case Action::EnergyDocuments: showEnergyDocumentReview(); refreshPanels(); break;  // docs/lanes/energy3.md
      case Action::EnergyWeb: showEnergyWebDialog(); refreshPanels(); break;  // docs/lanes/energy4.md
      case Action::EnergyHouse: showEnergyHouseDialog(); refreshPanels(); break;  // docs/lanes/energy5.md
      case Action::GoToStage: break;  // docs/371: the panel shows the stage itself
      case Action::Preview: trigger("showSitePlanAction"); break;
      case Action::Rooms: showRoomsDialog(); break;
      case Action::AreaEvidence: showAreaEvidence(); break;
      case Action::Openings: showSchedulesDialog(); break;
      case Action::SelectRoom:  // lane blankwalk1 (S14): in the plan of its storey, its fields in front
        showThings({target.toStdString()}, true);
        rightColumn_->showAttributes();
        stagesBehind_ = true;
        break;
      case Action::InteriorSill: showTimberFrameDialog(QStringLiteral("timberInteriorSills")); break;  // lane blankwalk6
      case Action::ColumnSize: showTimberFrameDialog(QStringLiteral("timberColumnSection")); break;  // lane blankwalk1
      case Action::ApplyDaylightFactors: {  // docs/205
        const auto given = doc::applyDaylightFactors(modeler_, {});
        if (!given) reportError(tr("採光補正係数を入れられません: %1").arg(userMessage(QString::fromStdString(given.error()))));
        else setStatus(tr("%1 個の開口に、モデルから求めた採光補正係数を入れました（Ctrl+Z で戻せます）").arg(*given));
        refreshPanels();
        break;
      }
      case Action::RoomFan: {  // lane base522
        std::vector<doc::ObjectId> ids;
        for (const QString& id : target.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) ids.push_back(id.toStdString());
        showThings(ids, true);
        rightColumn_->showAttributes();
        stagesBehind_ = true;
        panel_->goToField({QStringLiteral("rooms_fan_unit"), QStringLiteral("roomFanUnit")});
        setStatus(tr("属性の「24 時間換気」に、換気設備の名前と、その 1 台の有効換気量（m³/h）を入れます"));
        break;
      }
      case Action::ApplyVentilation: {  // lane blankwalk5
        const auto given = doc::applyVentilationAreas(modeler_);
        if (!given) reportError(tr("換気に有効な面積を入れられません: %1").arg(userMessage(QString::fromStdString(given.error()))));
        else setStatus(tr("%1 個の開口に、建具の開き方から換気に有効な面積を入れました（引違い・片引きは片側、開き戸・開き窓は全面。枠の見付は引いていません。Ctrl+Z で戻せます）").arg(*given));
        refreshPanels();
        break;
      }
      case Action::CloseRoofGaps: closeRoofGaps(target.toStdString()); break;
      case Action::SeismicInputs: {
        SeismicLoadDialog dialog(this);
        dialog.showInputs();
        dialog.exec();
        break;
      }
      case Action::ConfirmStage:
      case Action::ClearConfirmation: {  // docs/212
        const bool confirm = action == Action::ConfirmStage;
        const auto done = modeler_.setPermitConfirmation(target.toInt(), confirm);
        if (!done) reportError(tr("工程の確認を記録できません: %1").arg(userMessage(QString::fromStdString(done.message()))));
        else setStatus(confirm ? tr("工程 %1 に確認の印を付けました（モデルが変わると「要再確認」に戻ります。Ctrl+Z で戻せます）").arg(target)
                               : tr("工程 %1 の確認の印を外しました").arg(target));
        refreshPanels();
        break;
      }
      case Action::NoteStage:  // lane mcpaudit2: who, when and why (confirm_permit_stage's by, note, on)
        if (confirmStageWithNote(modeler_, target.toInt(), this))
          setStatus(tr("工程 %1 に、確認の印と記録を付けました（モデルが変わると「要再確認」に戻ります。Ctrl+Z で戻せます）").arg(target));
        refreshPanels();
        break;
      case Action::ShowSiteFit: showSiteFitPlace(target.toStdString()); break;
      case Action::FixSiteFit: previewSiteFitFix(target.toStdString()); break;  // lane sitefix1b
      case Action::ShowObjects:
      case Action::SelectObjects: {
        std::vector<doc::ObjectId> ids;
        for (const QString& id : target.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) ids.push_back(id.toStdString());
        showThings(ids, action == Action::ShowObjects);  // lane houses5, uxwalk3
        break;
      }
      case Action::None: break;
    }
  }, dock);
  permitWorkflow_ = panel;
  dock->setWidget(panel);
  dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
  connect(dock, &QDockWidget::visibilityChanged, panel, [panel](bool shown) { if (shown) panel->broughtToFront(); });
  rightColumn_->open(dock);

}

// docs/214: one line per item of the project outline; fixed lists as choices. OK gives what changed
// as one undo step.
void MainWindow::showProjectOutlineDialog(const QString& focusKey) {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("projectOutlineDialog"));
  dialog.setWindowTitle(tr("計画概要の項目"));
  auto* layout = new QVBoxLayout(&dialog);
  dialog.resize(850, 620);
  auto* note = new QLabel(tr("申請書に転記する計画の条件と連絡先を登録します。既存の担当者メモも参照できます。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  // Lane persona1b (U-13): what is not given yet, as the energy window shows it: the count, the list (a double click goes
  // to the field), a red ● on the field's name; they follow what is typed. Fields that not every project has are left out.
  auto* unfilledLabel = new QLabel;
  unfilledLabel->setObjectName(QStringLiteral("projectOutlineUnfilled"));
  auto* unfilledList = new QListWidget;
  unfilledList->setObjectName(QStringLiteral("projectOutlineUnfilledList"));
  unfilledList->setMaximumHeight(96);
  layout->addWidget(unfilledLabel);
  layout->addWidget(unfilledList);
  auto* tabs = new QTabWidget;
  tabs->setObjectName(QStringLiteral("projectOutlineTabs"));
  layout->addWidget(tabs);
  struct Needed {
    QString label;
    int section;
    QWidget* editor;
    QLabel* name;
    std::string key;
    bool optional;  // asked only as projectOutlineAsked says
  };
  auto needed = std::make_shared<std::vector<Needed>>();
  // Lane formcheck1: the other 設計者・工事監理者 and the people asked about the 建築設備 (第二面 3〜5), each in a tab of their own.
  // Lane blankwalk5: the 計画 tab's 70 fields in three by when they are wanted (projectOutlineWhen): none is taken away.
  constexpr int kSections = 12;
  QFormLayout* sections[kSections];
  const QString names[kSections] = {tr("今の工程で要る物"), tr("分かっていて入れられる物"), tr("後でよい物"), tr("建築主"), tr("代理者"), tr("設計者"), tr("工事監理者"), tr("工事施工者"), tr("建築物"),
                                    tr("その他の設計者"), tr("その他の工事監理者"), tr("意見を聴いた者")};
  const std::string prefixes[kSections - 3] = {"form_client_", "form_agent_", "form_designer_", "form_supervisor_", "form_contractor_",
                                               "form_building_", "form_designer", "form_supervisor", "form_consulted"};
  for (int i = 0; i < kSections; ++i) {
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* page = new QWidget;
    sections[i] = new QFormLayout(page);
    sections[i]->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    scroll->setWidget(page);
    tabs->addTab(scroll, names[i]);
    if (i < 3) {
      auto* when = new QLabel(i == 0   ? tr("建蔽率・容積率・高さ・防火・構造の照合が、この欄の値を使います。先に入れます。")
                              : i == 1 ? tr("照合は待ちませんが、もう分かっていれば入れておくと、図面と申請書に出ます。")
                                       : tr("申請書を出す時（工程 12）に要る物です。今は空のままで先へ進めます。"));
      when->setObjectName(QStringLiteral("projectOutlineWhen_%1").arg(i));
      when->setWordWrap(true);
      sections[i]->addRow(when);
    }
  }
  const char* partHeading = nullptr;  // the 計画's heading the fields are under, in the order of the form
  const char* headed[3] = {nullptr, nullptr, nullptr};  // and the last one each of the three tabs shows
  QLabel* straddleHeading = nullptr;
  auto straddled = std::make_shared<std::vector<QWidget*>>();  // 「もう一つの用途地域」: shown when the site is in two
  const auto given = doc::projectOutline(modeler_.document());
  std::vector<std::pair<std::string, QWidget*>> editors;
  for (const doc::ProjectOutlineField& f : doc::projectOutlineFields()) {
    const auto it = given.find(f.key);
    const QString now = it == given.end() ? QString() : QString::fromStdString(it->second);
    QWidget* editor = nullptr;
    if (!f.choices.empty()) {
      auto* box = new QComboBox;
      // docs/390: 地域のデータ not given is found from the 地名地番.
      box->addItem(f.key == "region" ? tr("地名地番から自動") : tr("未入力"), QString());
      for (const auto& [code, label] : f.choices) box->addItem(QString::fromStdString(label), QString::fromStdString(code));
      box->setCurrentIndex(std::max(0, box->findData(now)));
      editor = box;
    } else {
      auto* line = new QLineEdit(now);
      line->setMaxLength(100);
      line->setPlaceholderText(QString::fromStdString(f.hint));
      editor = line;
    }
    editor->setObjectName(QStringLiteral("projectOutline_") + QString::fromStdString(f.key));
    if (!f.hint.empty()) editor->setToolTip(QString::fromStdString(f.hint));
    int section = f.key == "client" ? 3 : f.key == "agent" ? 4 : f.key == "designer" ? 5 :
        f.key == "supervisor" ? 6 : f.key == "contractor" ? 7 : static_cast<int>(doc::projectOutlineWhen(f.key));
    for (int i = kSections - 4; i >= 0; --i)  // the last found: 「form_designer_」 before 「form_designer」(2_)
      if (f.key.compare(0, prefixes[i].size(), prefixes[i]) == 0) section = i + 3;
    // Lane persona1b (U-18): the 計画 tab's 43 rows under headings, as the form's parts.
    if (section < 3) {
      static const std::map<std::string, const char*> headings = {
          {"project_name", QT_TR_NOOP("申請書 第二面：名前・関わる人・手続き")},
          {"energy_web_result", QT_TR_NOOP("省エネの結果（Web プログラム）")},
          {"review_exception", QT_TR_NOOP("審査の特例・建物の区分")},
          {"address", QT_TR_NOOP("申請書 第三面：敷地（1〜7）")},
          {"supply_water", QT_TR_NOOP("設備概要")},
          {"main_use", QT_TR_NOOP("申請書 第三面：建物と工事（8〜18）")},
          {"source", QT_TR_NOOP("確認資料")},
          {"form_periodic_survey", QT_TR_NOOP("建築計画概要書 第二面：定期の調査・検査（18・19）")},
          {"form_application_to", QT_TR_NOOP("申請書 第一面：宛先・日付")},
          {"power_frequency", QT_TR_NOOP("図面の表に書く物（換気設備の表・外部仕上表）")}};
      if (const auto h = headings.find(f.key); h != headings.end()) partHeading = h->second;
      // Lane blankwalk5: its heading in each of the tabs that has fields of it, by the heading's name or the field's.
      if (partHeading && headed[section] != partHeading) {
        auto* title = new QLabel(QStringLiteral("<b>%1</b>").arg(tr(partHeading)));
        title->setObjectName(QStringLiteral("projectOutlineHeading_") + QString::fromStdString(f.key));
        title->setContentsMargins(0, 8, 0, 0);
        sections[section]->addRow(title);
        headed[section] = partHeading;
      }
      if (f.key == "zone2_district") {
        straddleHeading = new QLabel(tr("（「2 つの用途地域にまたがる」を選ぶと、もう一つの用途地域と境の線の欄がここに出ます）"));
        straddleHeading->setObjectName(QStringLiteral("projectOutlineStraddle"));
        straddleHeading->setWordWrap(true);
        sections[section]->addRow(straddleHeading);
      }
    }
    // Lane formcheck1: a heading per person in the three tabs of 「その他」, per face of the form in the 建築物's.
    if (section >= 8) {
      QString title;
      const bool person = section >= 9 && f.key.size() > 5 && f.key.compare(f.key.size() - 5, 5, "_name") == 0;
      if (person) {
        const char digit = f.key[f.key.size() - 6];
        const int n = digit >= '2' && digit <= '4' ? digit - '0' : 1;
        title = section == 11 ? (n == 1 ? tr("代表となる者") : tr("その他の者 %1").arg(n - 1)) : tr("%1 %2").arg(names[section]).arg(n - 1);
      }
      static const std::map<std::string, const char*> faces = {
          {"form_building_above", QT_TR_NOOP("申請書 第三面 10〜13・第四面 8・9：数・高さ・同じ敷地の他の建築物")},
          {"form_building_floor_height", QT_TR_NOOP("申請書 第四面・第五面：建築物の概要")},
          {"form_building_calc_kind", QT_TR_NOOP("申請書 第六面：構造計算（構造計算で確かめた時だけ）")},
          {"form_building_ratio_site", QT_TR_NOOP("建蔽率・容積率の確認済みの面積")}};
      if (const auto h = faces.find(f.key); h != faces.end()) title = tr(h->second);
      if (!title.isEmpty()) {
        auto* heading = new QLabel(QStringLiteral("<b>%1</b>").arg(title));
        heading->setObjectName(QStringLiteral("projectOutlineHeading_") + QString::fromStdString(f.key));
        heading->setContentsMargins(0, sections[section]->rowCount() ? 8 : 0, 0, 0);
        sections[section]->addRow(heading);
      }
    }
    auto* name = new QLabel(QString::fromStdString(f.label));
    // Lane blankwalk2 (S6): the supervisor is mostly the designer: written over from there with one press, never by itself.
    if (f.key == "form_supervisor_name") {
      auto* sameAsDesigner = new QPushButton(tr("設計者と同じ"));
      sameAsDesigner->setObjectName(QStringLiteral("projectOutlineSupervisorSame"));
      sameAsDesigner->setToolTip(tr("設計者のタブの氏名・資格・登録・事務所・連絡先を、この下の欄に写します（工事と照合する設計図書は写しません）"));
      sameAsDesigner->setAutoDefault(false);
      connect(sameAsDesigner, &QPushButton::clicked, &dialog, [&dialog] {
        for (const doc::ProjectOutlineField& from : doc::projectOutlineFields()) {
          if (from.key.rfind("form_designer_", 0) != 0 || from.key == "form_designer_documents") continue;
          const QString what = QString::fromStdString(from.key).mid(14);
          QWidget* a = dialog.findChild<QWidget*>(QStringLiteral("projectOutline_form_designer_") + what);
          QWidget* b = dialog.findChild<QWidget*>(QStringLiteral("projectOutline_form_supervisor_") + what);
          if (auto *la = qobject_cast<QLineEdit*>(a), *lb = qobject_cast<QLineEdit*>(b); la && lb) lb->setText(la->text());
          if (auto *ca = qobject_cast<QComboBox*>(a), *cb = qobject_cast<QComboBox*>(b); ca && cb)
            cb->setCurrentIndex(std::max(0, cb->findData(ca->currentData())));
        }
      });
      sections[section]->addRow(QString(), sameAsDesigner);
    }
    // Lane blankwalk2 (S5): the 用途地域 given for the height limits.
    if (const std::string zone = f.key == "use_district" ? doc::siteHeightConditions(modeler_.document()).zone : std::string(); !zone.empty() && zone != now.toStdString()) {
      auto* box = qobject_cast<QComboBox*>(editor);
      auto* both = new QWidget;
      auto* line = new QHBoxLayout(both);
      line->setContentsMargins(0, 0, 0, 0);
      line->addWidget(editor, 1);
      const int at = box->findData(QString::fromStdString(zone));
      auto* take = new QPushButton(tr("高さ制限の条件と同じにする（%1）").arg(box->itemText(at)));
      take->setObjectName(QStringLiteral("projectOutlineZoneSame"));
      take->setAutoDefault(false);
      connect(take, &QPushButton::clicked, box, [box, at] { box->setCurrentIndex(at); });
      line->addWidget(take);
      sections[section]->addRow(name, both);
    } else {
      sections[section]->addRow(name, editor);
    }
    editors.emplace_back(f.key, editor);
    if (f.key.rfind("zone2_", 0) == 0 || f.key.rfind("zone_line_", 0) == 0) straddled->push_back(editor);
    if (!f.optional || section == 0) needed->push_back({QString::fromStdString(f.label), section, editor, name, f.key, f.optional});
    if (!focusKey.isEmpty() && focusKey == QString::fromStdString(f.key)) {
      tabs->setCurrentIndex(section);
      QTimer::singleShot(0, editor, [editor] { editor->setFocus(); });
    }
  }
  // Lane blankwalk5: the one-line 設計者・工事監理者・代理者・工事施工者 (the covers and the lists read it) was typed a second time
  // beside the same person's fields: made from those while it is empty or still what was made of them.
  for (const char* role : {"agent", "designer", "supervisor", "contractor"}) {
    const auto field = [&dialog, role = QString::fromLatin1(role)](const char* what) {
      return dialog.findChild<QWidget*>(QStringLiteral("projectOutline_form_%1_%2").arg(role, QString::fromLatin1(what)));
    };
    auto* line = dialog.findChild<QLineEdit*>(QStringLiteral("projectOutline_") + QString::fromLatin1(role));
    if (!line) continue;
    const auto made = [field] {
      const auto text = [&](const char* what) {
        QWidget* w = field(what);
        if (auto* box = qobject_cast<QComboBox*>(w)) return box->currentData().toString().isEmpty() ? QString() : box->currentText();
        auto* edit = qobject_cast<QLineEdit*>(w);
        return edit ? edit->text().trimmed() : QString();
      };
      const QString name = text("name");
      if (name.isEmpty()) return QString();
      QStringList words;
      if (const QString grade = text("grade"); !grade.isEmpty())
        words << QObject::tr("%1建築士").arg(grade) + (text("number").isEmpty() ? QString() : QObject::tr("（%1登録）第%2号").arg(text("authority"), text("number")));
      words << name;
      if (!text("office").isEmpty()) words << text("office");
      return words.join(QChar(0x3000)).left(100);
    };
    auto last = std::make_shared<QString>(made());
    const auto follow = [line, made, last] {
      const QString now = made();
      if (now == *last) return;
      if (line->text().trimmed().isEmpty() || line->text() == *last) line->setText(now);
      *last = now;
    };
    line->setPlaceholderText(tr("下の欄から自動で入ります（直す事もできます）"));
    for (const char* what : {"name", "grade", "authority", "number", "office"}) {
      QWidget* w = field(what);
      if (auto* box = qobject_cast<QComboBox*>(w)) connect(box, &QComboBox::currentIndexChanged, line, follow);
      else if (auto* edit = qobject_cast<QLineEdit*>(w)) connect(edit, &QLineEdit::textChanged, line, follow);
    }
  }
  const auto valueOf = [](const QWidget* editor) {
    const auto* box = qobject_cast<const QComboBox*>(editor);
    return box ? box->currentData().toString() : qobject_cast<const QLineEdit*>(editor)->text().trimmed();
  };
  const bool straddleAsked = QString(focusKey).startsWith(QStringLiteral("zone2_")) || QString(focusKey).startsWith(QStringLiteral("zone_line_"));
  const auto refreshUnfilled = [needed, unfilledLabel, unfilledList, names, tabs, straddled, straddleHeading, straddleAsked, valueOf, form = sections[0]] {
    std::map<std::string, std::string> values;
    for (const Needed& n : *needed)
      if (const QString v = valueOf(n.editor); !v.isEmpty()) values[n.key] = v.toStdString();
    const auto straddle = values.find("zone_straddle");
    const bool two = straddleAsked || (straddle != values.end() && straddle->second == "two") ||
                     std::any_of(straddled->begin(), straddled->end(), [&](QWidget* w) { return !valueOf(w).isEmpty(); });
    for (QWidget* w : *straddled) form->setRowVisible(w, two);
    if (straddleHeading) straddleHeading->setVisible(!two);
    std::vector<int> left(static_cast<std::size_t>(tabs->count()), 0);
    unfilledList->clear();
    for (std::size_t i = 0; i < needed->size(); ++i) {
      const Needed& n = (*needed)[i];
      const auto* box = qobject_cast<QComboBox*>(n.editor);
      const bool empty = (!n.optional || doc::projectOutlineAsked(n.key, values)) &&
                         (box ? box->currentData().toString().isEmpty() : qobject_cast<QLineEdit*>(n.editor)->text().trimmed().isEmpty());
      n.name->setText(empty ? n.label + QLatin1Char(' ') + meaningSpan(Meaning::Attention, meaningMark(Meaning::Attention), true) : n.label);
      n.name->setToolTip(empty ? QObject::tr("未入力") : QString());
      if (!empty) continue;
      ++left[static_cast<std::size_t>(n.section)];
      auto* item = new QListWidgetItem(QObject::tr("%1（%2）").arg(n.label, names[n.section]), unfilledList);
      item->setData(Qt::UserRole, static_cast<int>(i));
    }
    const int count = unfilledList->count();
    for (int i = 0; i < tabs->count(); ++i)
      tabs->setTabText(i, left[static_cast<std::size_t>(i)] > 0 ? QObject::tr("%1（残り %2）").arg(names[i]).arg(left[static_cast<std::size_t>(i)])
                                                              : i < 3 ? QObject::tr("%1（残り 0）").arg(names[i]) : names[i]);
    unfilledLabel->setText(count == 0 ? QObject::tr("未入力はありません（任意の欄を除く）")
                                      : QObject::tr("<b>未入力 %1 件</b>（うち今の工程で要る物 %2 件。任意の欄を除く。ダブルクリックでその欄へ）").arg(count).arg(left[0]));
    unfilledList->setVisible(count > 0);
  };
  for (const Needed& n : *needed) {
    if (auto* box = qobject_cast<QComboBox*>(n.editor)) connect(box, &QComboBox::currentIndexChanged, &dialog, refreshUnfilled);
    else connect(qobject_cast<QLineEdit*>(n.editor), &QLineEdit::textChanged, &dialog, refreshUnfilled);
  }
  connect(unfilledList, &QListWidget::itemDoubleClicked, &dialog, [needed, tabs](QListWidgetItem* item) {
    const Needed& n = (*needed)[static_cast<std::size_t>(item->data(Qt::UserRole).toInt())];
    tabs->setCurrentIndex(n.section);
    n.editor->setFocus();
  });
  refreshUnfilled();
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("計画概要を決める"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  std::map<std::string, std::string> changed;
  for (const auto& [key, editor] : editors) {
    const QString value = qobject_cast<QComboBox*>(editor) ? qobject_cast<QComboBox*>(editor)->currentData().toString()
                                                          : qobject_cast<QLineEdit*>(editor)->text().trimmed();
    const auto it = given.find(key);
    if (value.toStdString() != (it == given.end() ? std::string() : it->second)) changed[key] = value.toStdString();
  }
  if (changed.empty()) return;
  if (report(modeler_.setProjectOutline(changed)))
    setStatus(tr("計画概要の項目を %1 個決めました（Ctrl+Z で戻せます）").arg(changed.size()));
  refreshPanels();
}

// Lane otherlaw1 (docs/lanes/otherlaw1.md): one place for the applications and notices outside the permit (the designer's
// record: 要・申請済み・許可済み・該当なし, the document's number and date) and the scope's questions. The app never decides
// whether one is needed; OK writes them in one undo step (Modeler::setOtherLaws), as the AI's other_laws does.
void MainWindow::showOtherLawsDialog() {
  const doc::OtherLawsState state = doc::otherLaws(modeler_.document());
  const auto scopeState = [](const std::string& words) {  // 「入力どおり」 is a note; any other is the person's to look at
    const Meaning meaning = words == "入力どおり" ? Meaning::Aside : Meaning::Attention;
    return meaningSpan(meaning, QStringLiteral("（%1）").arg(meaning == Meaning::Aside ? QString::fromStdString(words) : marked(meaning, QString::fromStdString(words))));
  };
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("otherLawsDialog"));
  dialog.setWindowTitle(tr("その他の申請・届出と照合の範囲"));
  dialog.resize(1000, 640);
  auto* layout = new QVBoxLayout(&dialog);
  auto* scopeBox = new QGroupBox(tr("照合の範囲（アプリが照らすのは 新築・一戸建ての住宅・木造軸組 だけ）"));
  auto* scopeForm = new QFormLayout(scopeBox);
  const QString verdictText =
      state.verdict == "範囲内" ? tr("今の答え：範囲内")
      : state.verdict == "判定の範囲外"
          ? meaningSpan(Meaning::Attention, marked(Meaning::Attention, tr("今の答え：判定の範囲外")), true) + tr("（アプリの照合の結果は、この建物の合格を表しません）")
          : meaningSpan(Meaning::Attention, marked(Meaning::Attention, tr("今の答え：未回答")), true) + tr("（答えるまで、照合の結果は範囲内と言えません）");
  auto* verdict = new QLabel(verdictText);
  verdict->setObjectName(QStringLiteral("otherLawsVerdict"));
  scopeForm->addRow(verdict);
  std::vector<std::pair<std::string, QComboBox*>> scopeBoxes;
  for (const doc::ScopeQuestion& q : doc::scopeQuestions()) {
    const auto s = std::find_if(state.scope.begin(), state.scope.end(), [&](const auto& x) { return x.key == q.key; });
    auto* box = new QComboBox;
    box->setObjectName(QStringLiteral("otherLawsScope_") + QString::fromStdString(q.key));
    // An answer read from the outline (主要用途・構造 in the form's words) is shown as such; choosing writes an answer.
    const bool derived = s != state.scope.end() && !s->value.empty() && s->from != "回答" && q.outlineKey.empty();
    box->addItem(derived ? tr("%1（%2）").arg(QString::fromStdString(s->valueLabel), QString::fromStdString(s->from)) : tr("未回答"),
                 QString());
    for (const auto& [code, label] : q.choices) box->addItem(QString::fromStdString(label), QString::fromStdString(code));
    if (s != state.scope.end() && !derived) box->setCurrentIndex(std::max(0, box->findData(QString::fromStdString(s->value))));
    box->setToolTip(QString::fromStdString(q.hint));
    QString label = QString::fromStdString(q.label);
    if (s != state.scope.end() && s->state != "範囲内")
      label += QLatin1Char(' ') + scopeState(s->state);
    auto* name = new QLabel(label);
    if (s != state.scope.end() && !s->basis.empty()) name->setToolTip(QString::fromStdString(s->basis));
    scopeForm->addRow(name, box);
    scopeBoxes.emplace_back(q.key, box);
  }
  // Lane otherlaw2: the size by 建築基準法 第20条第1項 (read from the outline and the model), and the record of an attached
  // structural calculation (the route the structure checks read: StructureRoute). Typed from the engineer's book.
  const doc::StructureRouteState route = doc::structureRoute(modeler_.document());
  {
    const auto s = std::find_if(state.scope.begin(), state.scope.end(), [](const auto& x) { return x.key == "structure_scale"; });
    QString text = s == state.scope.end() ? QString() : QString::fromStdString(s->valueLabel);
    if (s != state.scope.end() && s->state != "範囲内")
      text += QLatin1Char(' ') + scopeState(s->state);
    auto* scale = new QLabel(text);
    scale->setObjectName(QStringLiteral("otherLawsScale"));
    scale->setWordWrap(true);
    if (route.reference()) scale->setToolTip(QString::fromStdString(route.sentence()));
    scopeForm->addRow(tr("規模（建築基準法 第20条第1項）"), scale);
  }
  layout->addWidget(scopeBox);
  auto* calcBox = new QGroupBox(tr("添付する構造計算書（許容応力度計算など）：構造設計者の書類から写します"));
  auto* calcForm = new QFormLayout(calcBox);
  auto* calcTitle = new QLineEdit(QString::fromStdString(route.calculation.title));
  calcTitle->setObjectName(QStringLiteral("otherLawsCalcTitle"));
  calcTitle->setPlaceholderText(tr("構造計算書の名前・番号"));
  auto* calcBy = new QLineEdit(QString::fromStdString(route.calculation.by));
  calcBy->setObjectName(QStringLiteral("otherLawsCalcBy"));
  calcBy->setPlaceholderText(tr("作成者（構造設計者の氏名・資格・登録番号）"));
  auto* calcDate = new QLineEdit(QString::fromStdString(route.calculation.date));
  calcDate->setObjectName(QStringLiteral("otherLawsCalcDate"));
  calcDate->setPlaceholderText(tr("日付"));
  for (QLineEdit* e : {calcTitle, calcBy, calcDate}) e->setMaxLength(100);
  calcForm->addRow(tr("名前・番号"), calcTitle);
  calcForm->addRow(tr("作成者"), calcBy);
  calcForm->addRow(tr("日付"), calcDate);
  auto* calcNote = new QLabel(tr("入れると、壁量・四分割・N値・柱の小径・横架材の照合は「構造計算書による（入力どおり）」の参考になります。"
                                 "アプリは計算書の中身を照らしません。名前・番号と作成者の両方を入れます（空にすると記録を外します）。"));
  calcNote->setWordWrap(true);
  calcForm->addRow(calcNote);
  layout->addWidget(calcBox);
  auto* note = new QLabel(tr("確認申請の外で要る申請・届出を、設計者が記録する一覧です。アプリは要るかどうかを判定しません。"
                             "★は建築基準関係規定（建築基準法施行令 第9条）：未入力の間は、提出用の図面一式の表「その他の申請・届出」"
                             "（計画概要の次）に「未入力」と出て、図面一式は未完のままです。答えた物もその表に出ます（★でない物の「該当なし」は出しません）。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* table = new QTableWidget(static_cast<int>(state.rows.size()), 6);
  table->setObjectName(QStringLiteral("otherLawsTable"));
  table->setHorizontalHeaderLabels({tr("申請・届出"), tr("根拠"), tr("状態"), tr("書類の番号"), tr("日付"), tr("注")});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
  table->horizontalHeader()->setStretchLastSection(true);
  table->setColumnWidth(0, 300);
  table->setColumnWidth(1, 240);
  table->setColumnWidth(2, 130);
  for (int r = 0; r < static_cast<int>(state.rows.size()); ++r) {
    const auto& row = state.rows[static_cast<std::size_t>(r)];
    auto* name = new QTableWidgetItem((row.item.standardRelated ? QStringLiteral("★ ") : QString()) + QString::fromStdString(row.item.name));
    name->setFlags(name->flags() & ~Qt::ItemIsEditable);
    name->setToolTip(QString::fromStdString(row.item.hint));
    name->setData(Qt::UserRole, QString::fromStdString(row.item.key));
    table->setItem(r, 0, name);
    auto* basis = new QTableWidgetItem(QString::fromStdString(row.item.basis));
    basis->setFlags(basis->flags() & ~Qt::ItemIsEditable);
    basis->setToolTip(QString::fromStdString(row.item.basis));
    table->setItem(r, 1, basis);
    auto* status = new QComboBox;
    status->setObjectName(QStringLiteral("otherLawsStatus_") + QString::fromStdString(row.item.key));
    status->addItem(tr("未入力"), QString());
    for (const auto& [code, label] : doc::otherLawStatuses()) status->addItem(QString::fromStdString(label), QString::fromStdString(code));
    status->setCurrentIndex(std::max(0, status->findData(QString::fromStdString(row.status))));
    table->setCellWidget(r, 2, status);
    table->setItem(r, 3, new QTableWidgetItem(QString::fromStdString(row.doc)));
    table->setItem(r, 4, new QTableWidgetItem(QString::fromStdString(row.date)));
    table->setItem(r, 5, new QTableWidgetItem(QString::fromStdString(row.note)));
  }
  layout->addWidget(table, 1);
  auto* source = new QLabel(tr("根拠の本文：%1").arg(QString::fromUtf8(doc::kOtherLawsCitation)));
  source->setWordWrap(true);
  showMeaning(source, Meaning::Aside);
  layout->addWidget(source);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("この内容にする"));
  buttons->setObjectName(QStringLiteral("otherLawsButtons"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  nlohmann::json apps = nlohmann::json::object(), scope = nlohmann::json::object();
  for (int r = 0; r < table->rowCount(); ++r) {
    const std::string key = table->item(r, 0)->data(Qt::UserRole).toString().toStdString();
    const std::string status = qobject_cast<QComboBox*>(table->cellWidget(r, 2))->currentData().toString().toStdString();
    if (status.empty()) {
      apps[key] = nullptr;
      continue;
    }
    nlohmann::json entry = {{"status", status}};
    const char* fields[] = {"doc", "date", "note"};
    for (int c = 3; c < 6; ++c)
      if (const auto* item = table->item(r, c)) entry[fields[c - 3]] = item->text().trimmed().toStdString();
    apps[key] = entry;
  }
  const auto given = doc::projectOutline(modeler_.document());
  for (const auto& [key, box] : scopeBoxes) {
    const std::string value = box->currentData().toString().toStdString();
    const auto q = std::find_if(doc::scopeQuestions().begin(), doc::scopeQuestions().end(), [&](const auto& x) { return x.key == key; });
    if (!q->outlineKey.empty()) {  // the outline's own field: written only when changed
      const auto it = given.find(q->outlineKey);
      if (value != (it == given.end() ? std::string() : it->second)) scope[key] = value;
    } else {
      scope[key] = value;
    }
  }
  nlohmann::json patch = {{"apps", apps}, {"scope", scope}};
  {
    const std::string t = calcTitle->text().trimmed().toStdString(), b = calcBy->text().trimmed().toStdString(),
                      d = calcDate->text().trimmed().toStdString();
    patch["structure_calc"] = t.empty() && b.empty() && d.empty() ? nlohmann::json() : nlohmann::json{{"title", t}, {"by", b}, {"date", d}};
  }
  // Nothing changed: no undo step.
  std::string record;
  std::map<std::string, std::string> outline;
  if (doc::mergeOtherLaws(modeler_.document(), patch.dump(), &record, &outline).empty() && outline.empty()) {
    const nlohmann::json all = nlohmann::json::parse(modeler_.document().settings().projectOutline, nullptr, false);
    const nlohmann::json now = all.is_object() && all.contains(doc::kOtherLawsKey) ? all.at(doc::kOtherLawsKey) : nlohmann::json::object();
    if (nlohmann::json::parse(record) == now) return;
  }
  if (report(modeler_.setOtherLaws(patch.dump()))) {
    const doc::OtherLawsState after = doc::otherLaws(modeler_.document());
    setStatus(tr("その他の申請・届出と照合の範囲を記録しました：照合の範囲 %1・建築基準関係規定の未入力 %2 件（Ctrl+Z で戻せます）")
                  .arg(QString::fromStdString(after.verdict))
                  .arg(after.unansweredStandard.size()));
  }
  refreshPanels();
}

void MainWindow::showSiteHeightConditionsDialog() {
  if (!modeler_.document().settings().siteBoundary) {
    reportError(tr("先に敷地境界を指定します（線 L か矩形 R で敷地を描いて閉じ、選んでから 申請 › 敷地・配置図 › 選んだ輪郭を敷地境界にする）"));
    return;
  }
  const auto current = doc::siteHeightConditions(modeler_.document());
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("siteHeightConditionsDialog"));
  dialog.setWindowTitle(tr("高さ制限の条件"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* note = new QLabel(tr("都市計画図で確認した条件を入力します。\n高さの照合は未評価です。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  // docs/lanes/region-layers.md: which region's districts these are, at a glance; its districts first in the list.
  const auto regionChoice = doc::regionChoiceOf(modeler_.document());
  auto* regionNote = new QLabel(regionChoice.region
      ? tr("地域：%1（%2）。違う時は計画概要の「地域のデータ」で選び直します。")
            .arg(QString::fromStdString(regionChoice.region->fullName), QString::fromStdString(regionChoice.how))
      : tr("地域：データのある地域が見つかりません（地名地番を入れるか、計画概要の「地域のデータ」で選びます）。"));
  regionNote->setObjectName(QStringLiteral("siteHeightRegion"));
  regionNote->setWordWrap(true);
  layout->addWidget(regionNote);
  auto districtChoices = doc::heightDistrictChoices();
  if (regionChoice.region)
    std::stable_partition(districtChoices.begin(), districtChoices.end(), [&](const auto& choice) {
      const doc::Region* of = nullptr;
      return doc::heightDistrictByCode(choice.first, &of) && of == regionChoice.region;
    });
  auto* form = new QFormLayout;
  layout->addLayout(form);
  const auto combo = [&](const auto& choices, const std::string& selected, const QString& objectName) {
    auto* box = new QComboBox;
    box->setObjectName(objectName);
    box->addItem(tr("未入力"), QString());
    for (const auto& [code, label] : choices) box->addItem(QString::fromStdString(label), QString::fromStdString(code));
    box->setCurrentIndex(std::max(0, box->findData(QString::fromStdString(selected))));
    return box;
  };
  // Lane uxwalk1: the 用途地域 given in the 計画概要 (the same choices) was asked again from 「未入力」: it stands here, told, to be saved.
  const auto outlined = doc::projectOutline(modeler_.document());
  const auto fromOutline = [&](const char* key) { const auto it = outlined.find(key); return it == outlined.end() ? std::string() : it->second; };
  const bool carried = current.zone.empty() && !fromOutline("use_district").empty();
  auto* zone = combo(doc::heightZoneChoices(), carried ? fromOutline("use_district") : current.zone, QStringLiteral("siteHeightZone"));
  auto* district = combo(districtChoices, current.district, QStringLiteral("siteHeightDistrict"));
  auto* source = new QLineEdit(QString::fromStdString(carried && current.source.empty() ? fromOutline("source") : current.source));
  source->setObjectName(QStringLiteral("siteHeightSource"));
  source->setMaxLength(100);
  source->setPlaceholderText(tr("資料名・確認日"));
  form->addRow(tr("用途地域"), zone);
  form->addRow(tr("高度地区"), district);
  form->addRow(tr("確認資料"), source);
  if (carried && zone->currentIndex() > 0) {
    auto* told = new QLabel(tr("用途地域と資料は、計画概要の項目から写しました。合っていれば高度地区を選んで保存します。"));
    told->setObjectName(QStringLiteral("siteHeightCarried"));
    told->setWordWrap(true);
    form->addRow(told);
  }
  auto* error = new QLabel;
  error->setTextFormat(Qt::PlainText);
  error->setWordWrap(true);
  error->hide();
  layout->addWidget(error);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Save)->setText(tr("保存"));
  buttons->button(QDialogButtonBox::Cancel)->setText(tr("キャンセル"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    const auto status = modeler_.setSiteHeightConditions(zone->currentData().toString().toStdString(),
                                                          district->currentData().toString().toStdString(),
                                                          source->text().trimmed().toStdString());
    if (status) {
      dialog.accept();
    } else {
      error->setText(userMessage(QString::fromStdString(status.message())));
      error->show();
    }
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  setStatus(tr("高さ制限の条件を保存しました"));
  refreshPanels();
}

void MainWindow::showRoadHeightPlaneDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("roadHeightPlaneDialog"));
  dialog.setWindowTitle(tr("道路側の斜線試算"));
  const auto selectedIds = selection_;
  auto* layout = new QVBoxLayout(&dialog);
  auto* note = new QLabel(tr("選択した%1部材を、入力した斜線と比較します。法令上の適否は未評価です。")
                              .arg(selectedIds.size()));
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* height = new QLineEdit;
  height->setObjectName(QStringLiteral("roadPlaneEdgeHeight"));
  auto* slope = new QLineEdit;
  slope->setObjectName(QStringLiteral("roadPlaneSlope"));
  slope->setPlaceholderText(tr("水平1に対して上がる高さ"));
  auto* roadWidth = new QLineEdit;
  roadWidth->setObjectName(QStringLiteral("roadPlaneWidth"));
  roadWidth->setPlaceholderText(tr("適用距離と一緒に入力"));
  auto* applicationDistance = new QLineEdit;
  applicationDistance->setObjectName(QStringLiteral("roadPlaneApplicationDistance"));
  applicationDistance->setPlaceholderText(tr("後退を反映した起点から"));
  auto* setback = new QLineEdit;
  setback->setObjectName(QStringLiteral("roadPlaneBuildingSetback"));
  setback->setPlaceholderText(tr("確認済みの最小距離。空欄なら0"));
  auto* heightFields = new QWidget;
  auto* heightLayout = new QHBoxLayout(heightFields);
  heightLayout->setContentsMargins(0, 0, 0, 0);
  heightLayout->addWidget(height, 1);
  auto* datumButton = new QPushButton(tr("路面と地盤から算定"));
  datumButton->setObjectName(QStringLiteral("roadHeightDatumButton"));
  heightLayout->addWidget(datumButton);
  // Lane persona1b (G-15): what this height is, said where it is typed (a road's surface, 0, was put here): the slant
  // line's height over the site-side boundary, the road's datum + its width × the slope.
  form->addRow(tr("敷地側の道路境界での斜線の高さ（後退前・mm）"), heightFields);
  height->setPlaceholderText(tr("路面ではなく、路面の基準の高さ＋幅員×勾配（右のボタンで算定）"));
  height->setToolTip(tr("道路斜線が敷地側の道路境界線の上を通る高さ（モデルの Z、mm）。路面の高さそのものではありません。"
                        "「路面と地盤から算定」で、路面の基準の高さ＋道路幅員×勾配を入れます"));
  form->addRow(tr("敷地内へ上がる勾配"), slope);
  form->addRow(tr("採用する道路幅員（m）"), roadWidth);
  auto* distanceFields = new QWidget;
  auto* distanceLayout = new QHBoxLayout(distanceFields);
  distanceLayout->setContentsMargins(0, 0, 0, 0);
  distanceLayout->addWidget(applicationDistance, 1);
  auto* tableValues = new QPushButton(tr("別表第三を参照"));
  tableValues->setObjectName(QStringLiteral("roadHeightTableButton"));
  distanceLayout->addWidget(tableValues);
  form->addRow(tr("適用距離（m）"), distanceFields);
  auto* setbackFields = new QWidget;
  auto* setbackLayout = new QHBoxLayout(setbackFields);
  setbackLayout->setContentsMargins(0, 0, 0, 0);
  setbackLayout->addWidget(setback, 1);
  auto* measureSetback = new QPushButton(tr("選択部材から採寸"));
  measureSetback->setObjectName(QStringLiteral("measureRoadSetbackButton"));
  setbackLayout->addWidget(measureSetback);
  form->addRow(tr("建物の後退距離（m）"), setbackFields);
  auto* result = new QLabel;
  result->setObjectName(QStringLiteral("roadPlaneStatus"));
  result->setTextFormat(Qt::PlainText);
  result->setWordWrap(true);
  result->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
  result->setMinimumHeight(2 * result->fontMetrics().lineSpacing());
  layout->addWidget(result);
  auto* table = new QTableWidget(0, 2);
  table->setObjectName(QStringLiteral("roadPlaneResults"));
  table->setHorizontalHeaderLabels({tr("選択した部材"), tr("斜線との鉛直差")});
  table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  table->verticalHeader()->hide();
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  layout->addWidget(table);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  auto* calculate = buttons->addButton(tr("試算"), QDialogButtonBox::ActionRole);
  auto* locate = buttons->addButton(tr("3Dで見る"), QDialogButtonBox::ActionRole);
  locate->setEnabled(false);
  layout->addWidget(buttons);
  TopoDS_Shape displayPlane;
  bool displayIncludesSetback = false;
  std::optional<std::uint64_t> measuredAt;
  std::optional<doc::RoadHeightTableValues> adoptedTableValues;
  std::optional<std::pair<double, double>> datumWidthAndSlope;
  std::string adoptedZone;
  double adoptedFloorAreaLimit = 0;
  std::uint64_t comparedAt = 0;
  const auto invalidate = [&] {
    table->setRowCount(0);
    result->clear();
    locate->setEnabled(false);
    displayPlane.Nullify();
  };
  connect(height, &QLineEdit::textChanged, &dialog, [&] {
    datumWidthAndSlope.reset();
    invalidate();
  });
  connect(datumButton, &QPushButton::clicked, &dialog, [&] {
    bool widthOk = false, slopeOk = false;
    const double widthM = roadWidth->text().toDouble(&widthOk);
    const double gradient = slope->text().toDouble(&slopeOk);
    if (!widthOk || !slopeOk || !doc::roadHeightDatum(0, 0, widthM * 1000, gradient)) {
      QMessageBox::information(&dialog, tr("路面と地盤から算定"), tr("先に有効な道路幅員と勾配を入力します。"));
      return;
    }

    QDialog datumDialog(&dialog);
    datumDialog.setObjectName(QStringLiteral("roadHeightDatumDialog"));
    datumDialog.setWindowTitle(tr("路面と地盤から算定"));
    auto* datumLayout = new QVBoxLayout(&datumDialog);
    auto* basis = new QLabel(tr("幅員 %1 m・勾配 %2。高さはモデルと同じ基準のZ座標を入力します。").arg(widthM).arg(gradient));
    basis->setWordWrap(true);
    datumLayout->addWidget(basis);
    auto* datumForm = new QFormLayout;
    datumLayout->addLayout(datumForm);
    auto* roadZ = new QLineEdit;
    roadZ->setObjectName(QStringLiteral("roadHeightRoadCenterZ"));
    auto* groundZ = new QLineEdit;
    groundZ->setObjectName(QStringLiteral("roadHeightSiteGroundZ"));
    datumForm->addRow(tr("道路の路面中心（モデルZ・mm）"), roadZ);
    datumForm->addRow(tr("確認した敷地地盤面（モデルZ・mm）"), groundZ);
    // docs/293: the ground level worked out by the 地盤面算出表 as the first value, when it has a model height.
    if (const auto study = doc::groundLevelStudy(modeler_.document()); study.state == "算出" && study.levelZ) {
      groundZ->setText(QString::number(*study.levelZ, 'f', 0));
      groundZ->setToolTip(tr("地盤面算出表（令2条2項）の値。確認して必要なら書き換えます。"));
    }
    auto* datumResult = new QLabel;
    datumResult->setObjectName(QStringLiteral("roadHeightDatumResult"));
    datumResult->setWordWrap(true);
    datumResult->setMinimumHeight(3 * datumResult->fontMetrics().lineSpacing());
    datumLayout->addWidget(datumResult);
    auto* scope = new QLabel(tr("直線で幅と高さが一定の道路1本、地盤面の高さが一つの場合の標準算定です。地形による特例は別途確認します。"));
    scope->setWordWrap(true);
    datumLayout->addWidget(scope);
    auto* source = new QLabel(tr("出典　<a href='%1'>建築基準法施行令 第2条・第135条の2</a>（%2 照合）")
                                  .arg(QString::fromLatin1(doc::kRoadHeightDatumSource),
                                       QString::fromLatin1(doc::kRoadHeightDatumCheckedOn)));
    source->setOpenExternalLinks(true);
    datumLayout->addWidget(source);
    auto* datumButtons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    datumButtons->button(QDialogButtonBox::Cancel)->setText(tr("戻る"));
    auto* use = datumButtons->addButton(tr("この高さを使う"), QDialogButtonBox::AcceptRole);
    datumLayout->addWidget(datumButtons);
    std::optional<doc::RoadHeightDatum> candidate;
    const auto update = [&] {
      candidate.reset();
      bool roadOk = false, groundOk = false;
      const double road = roadZ->text().toDouble(&roadOk);
      const double ground = groundZ->text().toDouble(&groundOk);
      const auto datum = doc::roadHeightDatum(road, ground, widthM * 1000, gradient);
      QString description = tr("道路と地盤の高さを入力します。");
      if (roadOk && groundOk && datum) {
        candidate = *datum;
        description = tr("地盤面 − 路面中心　%1 mm\n路面の補正　+%2 mm（採用する路面 Z %3 mm）"
                         "\n敷地側の道路境界での斜線高さ　Z %4 mm")
                          .arg(datum->groundDifferenceMm, 0, 'g', 12).arg(datum->roadRiseMm, 0, 'g', 12)
                          .arg(datum->adoptedRoadZMm, 0, 'g', 12).arg(datum->edgeHeightMm, 0, 'g', 12);
      } else if (roadOk && groundOk) {
        description = QString::fromStdString(datum.error());
      }
      datumResult->setText(description);
      use->setEnabled(candidate.has_value());
    };
    connect(roadZ, &QLineEdit::textChanged, &datumDialog, update);
    connect(groundZ, &QLineEdit::textChanged, &datumDialog, update);
    connect(datumButtons, &QDialogButtonBox::accepted, &datumDialog, &QDialog::accept);
    connect(datumButtons, &QDialogButtonBox::rejected, &datumDialog, &QDialog::reject);
    update();
    datumDialog.resize(550, 310);
    if (datumDialog.exec() != QDialog::Accepted || !candidate) return;
    height->setText(QString::number(candidate->edgeHeightMm, 'g', 12));
    datumWidthAndSlope = std::pair{widthM, gradient};
    invalidate();
  });
  const auto tableInputChanged = [&] {
    adoptedTableValues.reset();
    invalidate();
  };
  connect(slope, &QLineEdit::textChanged, &dialog, tableInputChanged);
  connect(roadWidth, &QLineEdit::textChanged, &dialog, invalidate);
  connect(applicationDistance, &QLineEdit::textChanged, &dialog, tableInputChanged);
  connect(tableValues, &QPushButton::clicked, &dialog, [&] {
    const auto zone = doc::siteHeightConditions(modeler_.document()).zone;
    const auto& zones = doc::heightZoneChoices();
    const auto zoneEntry = std::find_if(zones.begin(), zones.end(), [&](const auto& entry) { return entry.first == zone; });
    if (zoneEntry == zones.end() || zone == "none") {
      const auto unavailable = doc::roadHeightTableValues(zone, 100);
      QMessageBox::information(&dialog, tr("別表第三を参照"), QString::fromStdString(unavailable.error()));
      return;
    }

    QDialog lookup(&dialog);
    lookup.setObjectName(QStringLiteral("roadHeightTableDialog"));
    lookup.setWindowTitle(tr("建築基準法 別表第三"));
    auto* lookupLayout = new QVBoxLayout(&lookup);
    auto* lookupForm = new QFormLayout;
    lookupLayout->addLayout(lookupForm);
    auto* zoning = new QLabel(QString::fromStdString(zoneEntry->second));
    lookupForm->addRow(tr("敷地に登録した用途地域"), zoning);
    auto* floorAreaLimit = new QLineEdit;
    floorAreaLimit->setObjectName(QStringLiteral("roadHeightFloorAreaLimit"));
    floorAreaLimit->setPlaceholderText(tr("前面道路幅員による制限等を反映した値"));
    lookupForm->addRow(tr("法第52条による容積率の限度（%）"), floorAreaLimit);
    auto* values = new QLabel;
    values->setObjectName(QStringLiteral("roadHeightTableResult"));
    values->setWordWrap(true);
    lookupLayout->addWidget(values);
    auto* scope = new QLabel(tr("一つの用途地域内に収まる敷地の標準値です。指定区域、高層住居誘導地区、複数の用途地域にまたがる場合は個別に確認します。"));
    scope->setWordWrap(true);
    lookupLayout->addWidget(scope);
    auto* source = new QLabel(tr("出典　<a href='%1'>建築基準法 別表第三</a>（%2 照合）")
                                  .arg(QString::fromLatin1(doc::kRoadHeightTableSource),
                                       QString::fromLatin1(doc::kRoadHeightTableCheckedOn)));
    source->setOpenExternalLinks(true);
    lookupLayout->addWidget(source);
    auto* lookupButtons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    lookupButtons->button(QDialogButtonBox::Cancel)->setText(tr("戻る"));
    auto* use = lookupButtons->addButton(tr("勾配と適用距離に入力"), QDialogButtonBox::AcceptRole);
    lookupLayout->addWidget(lookupButtons);
    std::optional<doc::RoadHeightTableValues> candidate;
    const auto update = [&] {
      candidate.reset();
      bool ok = false;
      const double limit = floorAreaLimit->text().toDouble(&ok);
      const auto row = doc::roadHeightTableValues(zone, limit);
      QString description = tr("容積率の限度を入力すると、参照値を表示します。");
      if (ok && row) {
        candidate = *row;
        description = tr("第%1項　勾配 %2　適用距離 %3 m")
                          .arg(row->item).arg(row->slope).arg(row->applicationDistanceMm / 1000);
        if (row->hasWideRoadRule) description += tr("\n幅員12 m以上では第56条第3・4項を別に確認します。");
      } else if (!floorAreaLimit->text().trimmed().isEmpty()) {
        description = QString::fromStdString(row.error());
      }
      values->setText(description);
      use->setEnabled(candidate.has_value());
    };
    connect(floorAreaLimit, &QLineEdit::textChanged, &lookup, update);
    connect(lookupButtons, &QDialogButtonBox::accepted, &lookup, &QDialog::accept);
    connect(lookupButtons, &QDialogButtonBox::rejected, &lookup, &QDialog::reject);
    update();
    lookup.resize(550, 240);
    if (lookup.exec() != QDialog::Accepted || !candidate) return;
    if (doc::siteHeightConditions(modeler_.document()).zone != zone) {
      result->setText(tr("用途地域が変わりました。別表第三を参照し直します。"));
      return;
    }
    slope->setText(QString::number(candidate->slope));
    applicationDistance->setText(QString::number(candidate->applicationDistanceMm / 1000));
    adoptedTableValues = candidate;
    adoptedZone = zone;
    adoptedFloorAreaLimit = floorAreaLimit->text().toDouble();
    invalidate();
  });
  connect(setback, &QLineEdit::textChanged, &dialog, [&] {
    measuredAt.reset();
    invalidate();
  });
  connect(measureSetback, &QPushButton::clicked, &dialog, [&] {
    const auto& document = modeler_.document();
    const auto sequence = document.sequence();
    const auto measured = doc::measureRoadBuildingSetback(document, selectedIds);
    if (!measured) {
      QMessageBox::information(&dialog, tr("後退距離の採寸"), QString::fromStdString(measured.error()));
      return;
    }
    const QString metres = QString::number(measured->distanceMm / 1000, 'g', 12);
    QMessageBox candidate(QMessageBox::NoIcon, tr("後退距離の採寸"),
                          tr("最短距離は %1 m です。\n最短の部材　%2")
                              .arg(metres, QString::fromStdString(doc::shownName(measured->name))),
                          QMessageBox::NoButton, &dialog);
    candidate.setObjectName(QStringLiteral("roadSetbackCandidateDialog"));
    candidate.setTextFormat(Qt::PlainText);
    candidate.setInformativeText(tr("選択した部材の形状をすべて測りました。地下部分など、算定から除く部分が選択に含まれていないか確認します。"));
    auto* use = candidate.addButton(tr("この値を使う"), QMessageBox::AcceptRole);
    auto* cancel = candidate.addButton(tr("戻る"), QMessageBox::RejectRole);
    candidate.setDefaultButton(cancel);
    candidate.exec();
    if (candidate.clickedButton() != use) return;
    if (modeler_.document().sequence() != sequence) {
      invalidate();
      result->setText(tr("モデルが変わりました。後退距離を採寸し直します。"));
      return;
    }
    setback->setText(metres);
    measuredAt = sequence;
  });
  connect(calculate, &QPushButton::clicked, &dialog, [&] {
    invalidate();
    bool heightOk = false, slopeOk = false;
    const double edgeHeight = height->text().toDouble(&heightOk);
    const double gradient = slope->text().toDouble(&slopeOk);
    if (!heightOk || !slopeOk) {
      result->setText(tr("高さと勾配を数値で入力します。"));
      return;
    }
    if (datumWidthAndSlope) {
      bool widthOk = false;
      const double widthM = roadWidth->text().toDouble(&widthOk);
      if (!widthOk || widthM != datumWidthAndSlope->first || gradient != datumWidthAndSlope->second) {
        result->setText(tr("道路幅員または勾配が変わりました。「路面と地盤から算定」で高さを見直します。"));
        return;
      }
    }
    std::optional<doc::RoadHeightPlaneRange> range;
    const bool hasSetback = !setback->text().trimmed().isEmpty();
    if (!roadWidth->text().trimmed().isEmpty() || !applicationDistance->text().trimmed().isEmpty() || hasSetback) {
      bool widthOk = false, distanceOk = false;
      const double widthM = roadWidth->text().toDouble(&widthOk);
      const double distanceM = applicationDistance->text().toDouble(&distanceOk);
      if (!widthOk || !distanceOk) {
        result->setText(tr("採用する道路幅員と適用距離を両方入力します。"));
        return;
      }
      if (adoptedTableValues && adoptedTableValues->hasWideRoadRule && widthM >= 12) {
        result->setText(tr("道路幅員12 m以上では第56条第3・4項の確認が必要です。この参照値での試算はできません。"));
        return;
      }
      if (adoptedTableValues && doc::siteHeightConditions(modeler_.document()).zone != adoptedZone) {
        result->setText(tr("用途地域が変わりました。別表第三を参照し直します。"));
        return;
      }
      bool setbackOk = !hasSetback;
      const double setbackM = hasSetback ? setback->text().toDouble(&setbackOk) : 0;
      if (!setbackOk) {
        result->setText(tr("建物の後退距離を数値で入力します。"));
        return;
      }
      range = doc::RoadHeightPlaneRange{widthM * 1000, distanceM * 1000, setbackM * 1000};
    }
    if (measuredAt && *measuredAt != modeler_.document().sequence()) {
      result->setText(tr("モデルが変わりました。後退距離を採寸し直します。"));
      return;
    }
    const auto comparison = doc::compareRoadHeightPlane(modeler_.document(), selectedIds, edgeHeight, gradient, range);
    if (!comparison) {
      result->setText(QString::fromStdString(comparison.error()));
      return;
    }
    comparedAt = modeler_.document().sequence();
    displayPlane = comparison->plane;
    displayIncludesSetback = comparison->edgeHeightRiseMm > 0;
    table->setRowCount(static_cast<int>(comparison->rows.size()));
    for (int i = 0; i < table->rowCount(); ++i) {
      const auto& row = comparison->rows[static_cast<std::size_t>(i)];
      auto* name = new QTableWidgetItem(QString::fromStdString(row.name));
      name->setData(Qt::UserRole, QString::fromStdString(row.id));
      table->setItem(i, 0, name);
      QString difference = tr("適用範囲外");
      if (row.excessMm) {
        const double rounded = std::round(*row.excessMm * 10) / 10;
        const QString distance = QString::number(std::abs(rounded), 'f', 1);
        difference = rounded > 0 ? tr("超過 %1 mm").arg(distance) :
            rounded < 0 ? tr("余裕 %1 mm").arg(distance) : tr("差 0.0 mm");
      }
      table->setItem(i, 1, new QTableWidgetItem(difference));
    }
    QString summary = tr("距離を区切らない試算");
    if (range) {
      const double end = *comparison->siteApplicationEndMm / 1000;
      summary = displayIncludesSetback
          ? tr("起点は反対側の道路境界から %1 m 外側です。斜線は %2 m 上がります。")
                .arg(range->buildingSetbackMm / 1000).arg(comparison->edgeHeightRiseMm / 1000)
          : tr("起点は反対側の道路境界です。");
      if (end > 0)
        summary += tr("\n起点から %1 m まで（敷地側の道路境界から %2 m）")
                       .arg(range->applicationDistanceMm / 1000).arg(end);
      else
        summary += tr("\n適用端は道路内または道路境界上です。敷地内に表示する面がありません。");
    }
    if (datumWidthAndSlope)
      summary += tr("\n路面と敷地地盤から算定した高さ　Z %1 mm（後退前）").arg(edgeHeight, 0, 'g', 12);
    if (adoptedTableValues)
      summary = tr("別表第三 第%1項の標準値（容積率の限度 %2%）\n%3")
                    .arg(adoptedTableValues->item).arg(adoptedFloorAreaLimit).arg(summary);
    result->setText(summary);
    table->selectRow(0);
    locate->setEnabled(!displayPlane.IsNull());
  });
  connect(locate, &QPushButton::clicked, &dialog, [&] {
    if (comparedAt != modeler_.document().sequence()) {
      invalidate();
      result->setText(tr("モデルが変わりました。もう一度試算します。"));
      return;
    }
    if (const auto* item = table->item(table->currentRow(), 0)) {
      setSelection({item->data(Qt::UserRole).toString().toStdString()});
      viewport_->unlockView();
      viewport_->showStorey(std::nullopt);
      viewport_->setRoadHeightPlane(displayPlane);
      viewport_->setStandardView(Viewport::StandardView::Iso);
      setStatus(displayIncludesSetback ? tr("青い面は建物の後退を反映した斜線です。表示メニューから消せます。")
                                      : tr("青い面は試算した斜線の表示範囲です。表示メニューから消せます。"));
      dialog.accept();
    }
  });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  dialog.resize(610, 435);
  dialog.exec();
}

void MainWindow::showHeightDistrictLegend() {
  if (findChild<QToolBar*>(QStringLiteral("heightDistrictLegend"))) return;
  auto* bar = new QToolBar(tr("高度地区の試算"), this);
  bar->setObjectName(QStringLiteral("heightDistrictLegend"));
  bar->setMovable(false);
  bar->setFloatable(false);
  const auto key = [&](const QString& color, const QString& symbol, const QString& text) {
    auto* label = new QLabel(QStringLiteral(" <span style='color:%1'>%2</span> %3  ").arg(color, symbol, text), bar);
    return bar->addWidget(label);
  };
  auto* cap = key(QStringLiteral("#4d79e2"), QStringLiteral("■"), tr("最高高さ"));
  auto* slant = key(QStringLiteral("#159b7c"), QStringLiteral("■"), tr("北側斜線"));
  auto* unconfirmed = key(QStringLiteral("#e68124"), QStringLiteral("□"), tr("未確認の範囲"));
  bar->addSeparator();
  bar->addAction(tr("表示を消す"), this, [this] { viewport_->setRoadHeightPlane({}); });
  addToolBar(Qt::BottomToolBarArea, bar);
  bar->hide();
  connect(viewport_, &Viewport::roadHeightPlaneChanged, bar, [this, bar, cap, slant, unconfirmed] {
    bar->setVisible(viewport_->heightDistrictVisible());
    cap->setVisible(!viewport_->heightDistrictCapShape().IsNull());
    slant->setVisible(!viewport_->roadHeightPlaneShape().IsNull());
    unconfirmed->setVisible(!viewport_->neighborHeightBoundaryShape().IsNull());
  });
}

namespace {

struct HeightBoundaryPicker {
  QLabel* diagram;
  QListWidget* list;
};

HeightBoundaryPicker addHeightBoundaryPicker(QVBoxLayout* layout, const doc::SiteBoundaryGeometry& geometry,
                                             const std::optional<std::array<gp_Pnt, 2>>& road,
                                             bool north, double angle) {
  auto* edgesLayout = new QHBoxLayout;
  layout->addLayout(edgesLayout);
  class BoundaryDiagram : public QLabel {
   public:
    std::function<void(const QPointF&)> pickBoundary;

   protected:
    void mouseReleaseEvent(QMouseEvent* event) override {
      if (event->button() == Qt::LeftButton && pickBoundary) {
        pickBoundary(event->position());
        event->accept();
        return;
      }
      QLabel::mouseReleaseEvent(event);
    }
  };
  auto* diagram = new BoundaryDiagram;
  diagram->setObjectName(QStringLiteral("heightBoundaryDiagram"));
  diagram->setFixedSize(280, 205);
  edgesLayout->addWidget(diagram);
  auto* edges = new QListWidget;
  edges->setObjectName(QStringLiteral("neighborHeightEdges"));
  edges->setMinimumHeight(diagram->height());
  edgesLayout->addWidget(edges, 1);
  const auto& vertices = geometry.vertices;
  const auto endpoints = [&](std::size_t i) {
    return std::array<gp_Pnt, 2>{vertices[i], vertices[(i + 1) % vertices.size()]};
  };
  Bnd_Box limits;
  for (const auto& vertex : vertices) limits.Add(vertex);
  const auto lo = limits.CornerMin(), hi = limits.CornerMax();
  const double scale = std::min((diagram->width() - 58) / (hi.X() - lo.X()), (diagram->height() - 54) / (hi.Y() - lo.Y()));
  QPolygonF outline;
  for (std::size_t i = 0; i < vertices.size(); ++i) {
    const auto& p = vertices[i];
    outline << QPointF(diagram->width() / 2.0 + ((p.X() - lo.X()) - (hi.X() - lo.X()) / 2) * scale,
                       diagram->height() / 2.0 - ((p.Y() - lo.Y()) - (hi.Y() - lo.Y()) / 2) * scale);
    const auto edge = endpoints(i);
    const bool isRoad = road && edge[0].Distance((*road)[0]) <= sbr::tolerance::kLinear &&
                                edge[1].Distance((*road)[1]) <= sbr::tolerance::kLinear;
    const double length = std::hypot(edge[1].X() - edge[0].X(), edge[1].Y() - edge[0].Y());
    auto* item = new QListWidgetItem(isRoad ? MainWindow::tr("辺 %1　道路").arg(i + 1)
                                            : MainWindow::tr("辺 %1　%2 m").arg(i + 1).arg(length / 1000, 0, 'g', 5), edges);
    if (isRoad) item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
    else item->setCheckState(Qt::Unchecked);
  }
  diagram->pickBoundary = [outline, edges](const QPointF& point) {
    int closest = -1;
    double distanceSquared = 12 * 12;
    for (int i = 0; i < edges->count(); ++i) {
      const QPointF a = outline[i], direction = outline[(i + 1) % edges->count()] - a;
      const double lengthSquared = QPointF::dotProduct(direction, direction);
      if (lengthSquared <= 0) continue;
      const double t = std::clamp(QPointF::dotProduct(point - a, direction) / lengthSquared, 0.0, 1.0);
      const auto delta = point - (a + t * direction);
      const double distance = QPointF::dotProduct(delta, delta);
      if (distance >= distanceSquared) continue;
      closest = i;
      distanceSquared = distance;
    }
    if (closest < 0) return;
    auto* item = edges->item(closest);
    if (!(item->flags() & Qt::ItemIsEnabled)) return;
    edges->setCurrentItem(item);
    item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
  };
  const auto redrawDiagram = [diagram, edges, outline, north, angle] {
    const auto palette = diagram->palette();
    const auto base = palette.color(QPalette::Base);
    const auto ink = palette.color(QPalette::Text);
    const auto purple = base.lightness() < 128 ? QColor(190, 139, 245) : QColor(112, 46, 174);
    const auto blue = base.lightness() < 128 ? QColor(95, 172, 242) : QColor(27, 95, 171);
    QPixmap pixmap(diagram->size());
    pixmap.fill(base);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(ink, 1));
    painter.setBrush(palette.color(QPalette::AlternateBase));
    painter.drawPolygon(outline);
    for (int i = 0; i < edges->count(); ++i) {
      const auto a = outline[i], b = outline[(i + 1) % edges->count()];
      const bool isRoad = !(edges->item(i)->flags() & Qt::ItemIsEnabled);
      const bool chosen = edges->item(i)->checkState() == Qt::Checked;
      const auto color = isRoad ? blue : chosen ? purple : ink;
      painter.setPen(QPen(color, isRoad || chosen ? 3 : 1));
      painter.drawLine(a, b);
      const auto centre = (a + b) / 2;
      const QRectF label(centre.x() - 10, centre.y() - 9, 20, 18);
      painter.fillRect(label, base);
      painter.setPen(color);
      painter.drawText(label, Qt::AlignCenter, QString::number(i + 1));
    }
    if (north) {
      const double a = angle * std::acos(-1.0) / 180.0;
      const QPointF direction(std::sin(a), -std::cos(a));
      const QPointF centre(23, 27), tip = centre + 13 * direction;
      const QPointF across(-direction.y(), direction.x());
      painter.setPen(QPen(ink, 1.4));
      painter.drawLine(centre - 9 * direction, tip);
      painter.drawLine(tip, tip - 5 * direction + 3 * across);
      painter.drawLine(tip, tip - 5 * direction - 3 * across);
      painter.drawText(QRectF(2, 42, 43, 17), Qt::AlignCenter, MainWindow::tr("真北"));
    }
    painter.end();
    diagram->setPixmap(pixmap);
  };
  QObject::connect(edges, &QListWidget::itemChanged, diagram, redrawDiagram);
  redrawDiagram();
  return {diagram, edges};
}

std::vector<std::array<gp_Pnt, 2>> checkedHeightBoundaries(const doc::SiteBoundaryGeometry& geometry,
                                                        const QListWidget* list) {
  const auto& vertices = geometry.vertices;
  std::vector<std::array<gp_Pnt, 2>> result;
  for (int i = 0; i < list->count(); ++i)
    if (list->item(i)->checkState() == Qt::Checked)
      result.push_back({vertices[i], vertices[(i + 1) % vertices.size()]});
  return result;
}

}  // namespace

void MainWindow::editFireSpreadConditions() {
  const auto& document = modeler_.document();
  const auto& site = document.settings().siteBoundary;
  if (!site) {
    reportError(tr("先に敷地境界を登録します。"));
    return;
  }
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) {
    reportError(QString::fromStdString(geometry.error()));
    return;
  }
  const auto roadEdge = document.siteRoadEdge(*geometry);
  const auto saved = doc::fireSpreadStudy(document, false, false);
  const auto sequence = document.sequence();
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("fireSpreadConditionsDialog"));
  dialog.setWindowTitle(tr("延焼の基準線"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* prompt = new QLabel(tr("測量図等に基づき、通常の隣地境界線を図または一覧で選びます。"
                               "水路等の取扱い・敷地内の別棟・角度による除外がある場合は個別に確認します。"));
  prompt->setWordWrap(true);
  layout->addWidget(prompt);
  const auto picker = addHeightBoundaryPicker(layout, *geometry, roadEdge, false, 0);
  picker.list->setObjectName(QStringLiteral("fireSpreadNeighbors"));
  for (auto i : saved.conditions.neighbors) picker.list->item(static_cast<int>(i))->setCheckState(Qt::Checked);
  // Lane blankwalk5: the same sides were picked a second time here: those of the kept 高さ制限の合成, and said so.
  if (saved.conditions.neighbors.empty())
    if (const auto study = doc::heightStudyToReopen(document); study && !study->boundaries.empty()) {
      const auto& vertices = geometry->vertices;
      int same = 0;
      for (int i = 0; i < picker.list->count(); ++i)
        if (std::any_of(study->boundaries.begin(), study->boundaries.end(), [&](const auto& edge) {
              return edge[0].IsEqual(vertices[i], tolerance::kLinear) && edge[1].IsEqual(vertices[(i + 1) % vertices.size()], tolerance::kLinear);
            }) && (picker.list->item(i)->flags() & Qt::ItemIsEnabled))
          picker.list->item(i)->setCheckState(Qt::Checked), ++same;
      if (same > 0) prompt->setText(prompt->text() + tr("\n高さ制限の合成で選んだ %1 辺に、もう印を付けてあります。違う辺だけ直します。").arg(same));
    }
  auto* parallelRoad = new QCheckBox(tr("道路の中心線が道路境界と平行で、登録幅員の中央にあることを確認した"));
  parallelRoad->setObjectName(QStringLiteral("fireSpreadParallelRoad"));
  parallelRoad->setEnabled(roadEdge && site->road && site->road->widthMm > 0);
  parallelRoad->setChecked(saved.conditions.parallelRoad && parallelRoad->isEnabled());
  layout->addWidget(parallelRoad);
  auto* form = new QFormLayout;
  auto* source = new QLineEdit(QString::fromStdString(saved.conditions.source));
  source->setObjectName(QStringLiteral("fireSpreadSource"));
  source->setPlaceholderText(tr("例　確定測量図 2026-11-20、道路台帳平面図"));
  form->addRow(tr("基準線の確認資料"), source);
  layout->addLayout(form);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
  auto* clear = buttons->addButton(tr("登録を解除"), QDialogButtonBox::ResetRole);
  clear->setEnabled(saved.configured);
  layout->addWidget(buttons);
  auto* error = new QLabel;
  error->setWordWrap(true);
  layout->addWidget(error);
  const auto save = [&](bool reset) {
    if (sequence != document.sequence()) {
      error->setText(tr("モデルが変わりました。この画面を開き直します。"));
      return;
    }
    doc::FireSpreadConditions conditions;
    if (!reset) {
      for (int i = 0; i < picker.list->count(); ++i)
        if (picker.list->item(i)->checkState() == Qt::Checked) conditions.neighbors.push_back(static_cast<std::size_t>(i));
      conditions.parallelRoad = parallelRoad->isChecked();
      conditions.source = source->text().trimmed().toStdString();
      if (conditions.neighbors.empty() && !conditions.parallelRoad) {
        error->setText(tr("延焼距離を測る基準線を選びます。"));
        return;
      }
    }
    const auto result = modeler_.setFireSpreadConditions(conditions);
    if (!result) error->setText(QString::fromStdString(result.message()));
    else dialog.accept();
  };
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [save] { save(false); });
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(clear, &QPushButton::clicked, &dialog, [save] { save(true); });
  dialog.exec();
}

void MainWindow::showFireSpreadReview() {
  const auto name = QStringLiteral("fireSpreadDock");
  if (auto* existing = findChild<PanelDock*>(name)) return rightColumn_->open(existing);
  auto* dock = new PanelDock(tr("延焼ライン・防火設備"), this);
  dock->setObjectName(name);
  rightColumn_->add(dock, tr("延焼"), 50, RightColumn::Role::Work);
  auto* panel = new QWidget(dock);
  auto* layout = new QVBoxLayout(panel);
  auto* controls = new QHBoxLayout;
  auto* edit = new QPushButton(tr("基準線を設定…"));
  edit->setObjectName(QStringLiteral("editFireSpreadConditions"));
  auto* display = new QCheckBox(tr("3Dに表示"));
  display->setObjectName(QStringLiteral("showFireSpreadOverlay"));
  display->setChecked(true);
  controls->addWidget(edit);
  controls->addWidget(display);
  controls->addStretch(1);
  layout->addLayout(controls);
  auto* legend = new QLabel;
  legend->setWordWrap(true);
  layout->addWidget(legend);
  auto* table = new QTableWidget(0, 4, panel);
  table->setObjectName(QStringLiteral("fireSpreadOpenings"));
  table->setHorizontalHeaderLabels({tr("符号"), tr("階"), tr("距離"), tr("状態")});
  table->horizontalHeader()->setStretchLastSection(true);
  table->verticalHeader()->hide();
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setAlternatingRowColors(true);
  layout->addWidget(table, 1);
  auto* detail = new QLabel;
  detail->setObjectName(QStringLiteral("fireSpreadDetail"));
  detail->setWordWrap(true);
  detail->setTextFormat(Qt::PlainText);
  detail->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  detail->setMinimumHeight(detail->fontMetrics().lineSpacing() * 3);
  layout->addWidget(detail);
  // docs/391: the site's region's handling (region data); none: say so.
  const doc::Region* region = doc::regionOf(modeler_.document());
  const QString handling = region && !region->fireSpreadSource.url.empty()
      ? tr("<a href=\"%1\">%2の取扱い</a>").arg(QString::fromStdString(region->fireSpreadSource.url),
                                                QString::fromStdString(region->name).toHtmlEscaped())
      : tr("地域の取扱い：地域データ無し（未確認）");
  auto* sources = new QLabel(tr("<a href=\"%1\">建築基準法 第2条・第61条</a>　%2").arg(QString::fromLatin1(doc::kFireSpreadLaw), handling));
  sources->setObjectName(QStringLiteral("fireSpreadSources"));
  sources->setTextFormat(Qt::RichText);
  sources->setOpenExternalLinks(true);
  layout->addWidget(sources);
  auto study = std::make_shared<doc::FireSpreadStudy>();
  const Quantity_Color orange(.87, .38, .11, Quantity_TOC_RGB);
  const Quantity_Color violet(.67, .40, .87, Quantity_TOC_RGB);
  const Quantity_Color openingColor(.91, .22, .12, Quantity_TOC_RGB);
  const auto overlay = [this, dock, display, table, detail, study, orange, violet, openingColor] {
    std::vector<std::pair<TopoDS_Shape, Quantity_Color>> shapes;
    if (dock->isVisible() && display->isChecked()) {
      for (const auto& floor : study->floors) {
        const auto& line = floor.metres == 3 ? study->limits3 : study->limits5;
        const auto& band = floor.metres == 3 ? study->band3 : study->band5;
        const auto& color = floor.metres == 3 ? orange : violet;
        gp_Trsf shift;
        shift.SetTranslation(gp_Vec(0, 0, floor.z + 10));
        if (!band.IsNull()) shapes.emplace_back(band.Moved(TopLoc_Location(shift)), color);
        shift.SetTranslation(gp_Vec(0, 0, floor.z + 12));
        if (!line.IsNull()) shapes.emplace_back(line.Moved(TopLoc_Location(shift)), color);
      }
      BRep_Builder builder;
      TopoDS_Compound highlighted;
      builder.MakeCompound(highlighted);
      for (const auto& entry : study->openings)
        if ((entry.status == doc::FireSpreadStudy::Status::EquipmentReview ||
             entry.status == doc::FireSpreadStudy::Status::EquipmentMissing) && !entry.marker.IsNull())
          builder.Add(highlighted, entry.marker);
      if (highlighted.NbChildren() > 0) shapes.emplace_back(highlighted, openingColor);
    }
    const int row = table->currentRow();
    if (row >= 0 && row < static_cast<int>(study->openings.size())) {
      const auto& entry = study->openings[static_cast<std::size_t>(row)];
      detail->setText(tr("%1　%2\n%3").arg(QString::fromStdString(entry.row.hostName),
           QString::fromStdString(entry.basis), QString::fromStdString(entry.note)));
      if (dock->isVisible() && display->isChecked() && !entry.marker.IsNull())
        shapes.emplace_back(entry.marker, Quantity_Color(.98, .74, .13, Quantity_TOC_RGB));
    } else {
      detail->setText(tr("行を選ぶと、モデル上の窓・扉の位置と確認事項が分かります。"));
    }
    viewport_->setFireSpreadShapes(shapes);
  };
  const auto refresh = [this, dock, legend, table, display, study, overlay] {
    if (!dock->isVisible()) { viewport_->setFireSpreadShapes({}); return; }
    *study = doc::fireSpreadStudy(modeler_.document(), display->isChecked());
    const auto columns = doc::fireSpreadTable(*study);
    const QString basics = tr("橙  1階 3 m　　紫  2階以上 5 m　　赤  防火設備を照合");
    const QString state = !study->configured ? tr("敷地のどの線から距離を測るかを設定します。")
                          : !study->issue.empty() ? QString::fromStdString(study->issue)
                          : tr("登録した %1 本の基準線を使用　%2").arg(study->bases.size()).arg(QString::fromStdString(study->conditions.source));
    legend->setTextFormat(Qt::PlainText);
    legend->setText(basics + QLatin1Char('\n') + state);
    const QSignalBlocker block(table);
    table->setRowCount(0);
    table->setRowCount(static_cast<int>(columns.rows.size()));
    for (std::size_t i = 0; i < columns.rows.size(); ++i) {
      const auto& cells = columns.rows[i];
      const int row = static_cast<int>(i);
      table->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(cells[0])));
      table->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(cells[1])));
      table->setItem(row, 2, new QTableWidgetItem(cells[4].empty() ? QStringLiteral("—") : QString::fromStdString(cells[4]) + tr(" m")));
      table->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(cells[6])));
    }
    markStates(table);  // lane uiwin5
    overlay();
  };
  connect(edit, &QPushButton::clicked, this, &MainWindow::editFireSpreadConditions);
  connect(display, &QCheckBox::toggled, panel, refresh);
  connect(dock, &QDockWidget::visibilityChanged, panel, refresh);
  connect(this, &MainWindow::fireReviewModelChanged, panel, refresh);
  connect(table, &QTableWidget::currentCellChanged, panel, [this, table, study, overlay] {
    const int row = table->currentRow();
    if (row >= 0 && row < static_cast<int>(study->openings.size())) {
      const auto& entry = study->openings[static_cast<std::size_t>(row)];
      setSelection({entry.row.host});
      showMarkedRow(entry.row.host, entry.marker);  // lane uiwin5
    }
    overlay();
  });
  dock->setWidget(panel);
  rightColumn_->open(dock);
  refresh();
}

void MainWindow::showBoundaryHeightDialog(BoundaryHeightStudy study) {
  const auto& document = modeler_.document();
  const bool district = study == BoundaryHeightStudy::District;
  const auto districtCode = district ? doc::siteHeightConditions(document).district : std::string();
  const auto rule = doc::heightDistrictRule(districtCode);
  if (district && !rule) return;
  const bool north = study == BoundaryHeightStudy::North || (rule && rule->northRiseMm);
  const bool hasSlant = !district || north;
  const auto& site = document.settings().siteBoundary;
  if (!site) return;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) {
    reportError(QString::fromStdString(geometry.error()));
    return;
  }
  const auto road = document.siteRoadEdge(*geometry);
  const auto sequence = document.sequence();
  QDialog dialog(this);
  dialog.setObjectName(district ? QStringLiteral("heightDistrictDialog")
                                : north ? QStringLiteral("northHeightDialog") : QStringLiteral("neighborHeightDialog"));
  const auto selectedIds = selection_;
  // docs/391・docs/lanes/region-layers.md: the district's region's name and its row's name (region data).
  const QString districtTitle =
      rule ? tr("%1の%2").arg(QString::fromStdString(rule->regionName), QString::fromStdString(rule->label)) : tr("高度地区");
  dialog.setWindowTitle(district ? districtTitle : north ? tr("北側斜線") : tr("隣地斜線"));
  auto* layout = new QVBoxLayout(&dialog);
  const auto& savedNorth = document.settings().siteNorth;
  const double angle = savedNorth ? savedNorth->angle : 0;
  auto* instructions = new QLabel;
  if (district) {
    QString text = QString::fromStdString(rule->name) +
        (rule->heightCapMm > 0 ? tr("　最高高さ %1 m").arg(rule->heightCapMm / 1000) : tr("　最高高さ なし"));
    if (rule->northRiseMm)
      text += tr("　北側斜線 %1\n確認した隣地辺を図か一覧で選びます。真北は図面の上から %2。")
          .arg(QString::fromStdString(doc::slantText(rule->slant))).arg(QString::fromStdString(units::formatBearing(angle)));
    if (rule->northRiseMm && rule->roadOppositeSide) text += tr("\n北側が道路の時は、道路の反対側の境界線から測ります。");
    instructions->setText(text);
  } else {
    instructions->setText(north
        ? tr("確認した隣地辺を選び、地盤面と立上りを入力します。真北は図面の上から %1。").arg(QString::fromStdString(units::formatBearing(angle)))
        : tr("確認した隣地の境界辺を選び、地盤面・立上り・勾配を入力します。"));
  }
  instructions->setWordWrap(true);
  layout->addWidget(instructions);
  const auto picker = addHeightBoundaryPicker(layout, *geometry, road, north, angle);
  auto* edges = picker.list;
  picker.diagram->setVisible(hasSlant);
  edges->setVisible(hasSlant);

  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* ground = new QLineEdit;
  ground->setObjectName(QStringLiteral("neighborHeightGround"));
  auto* base = new QLineEdit(&dialog);
  base->setObjectName(QStringLiteral("neighborHeightBase"));
  auto* slope = new QLineEdit(&dialog);
  slope->setObjectName(QStringLiteral("neighborHeightSlope"));
  form->addRow(tr("敷地の地盤面（モデルZ・mm）"), ground);
  if (!district) {
    form->addRow(north ? tr("確認した立上り（5 m または10 m）") : tr("地盤面からの立上り（m）"), base);
    if (north) {
      slope->setText(QStringLiteral("1.25"));
      slope->setReadOnly(true);
    }
    form->addRow(tr("勾配（水平1に対して）"), slope);
  } else {
    base->hide();
    slope->hide();
    for (const auto& level : document.settings().levels)
      if (doc::isGroundLevelName(level.name)) ground->setText(QString::number(level.elevation, 'g', 15));
    // docs/293: the ground level of the 地盤面算出表 first, when it has a model height.
    if (const auto study = doc::groundLevelStudy(document); study.state == "算出" && study.levelZ) {
      ground->setText(QString::number(*study.levelZ, 'f', 0));
      ground->setToolTip(tr("地盤面算出表（令2条2項）の値。確認して必要なら書き換えます。"));
    }
  }
  auto* roadConfirmed = new QCheckBox(tr("登録道路の幅員と、単独で両側が平行な道路であることを確認した"), &dialog);
  roadConfirmed->setObjectName(QStringLiteral("heightDistrictRoadConfirmed"));
  if (district && north && road && site->road->widthMm > 0 && !(rule && rule->roadOppositeSide)) {
    roadConfirmed->setText(tr("登録道路（幅 %1 m）が単独で、両側が平行と確認した").arg(site->road->widthMm / 1000));
    roadConfirmed->setToolTip(tr("北側の出口がこの道路に面する範囲で、真北方向に測った道路幅の半分を使います。"));
    layout->addWidget(roadConfirmed);
  } else {
    roadConfirmed->hide();
  }
  auto* note = new QLabel(district
      ? tr("単一の高度地区として試算します。適用除外・高低差の緩和は個別確認。法規の適合は未評価です。")
      : north ? tr("法第56条の試算です。出口の辺や道路幅員が未確認の範囲は面を表示しません。")
              : tr("紫の線は選んだ隣地辺です。表示は試算用の近似面で、適否は未評価です。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* error = new QLabel;
  error->setWordWrap(true);
  layout->addWidget(error);
  auto* table = new QTableWidget(0, district ? 4 : 3);
  table->setObjectName(QStringLiteral("neighborHeightParts"));
  QStringList headers{tr("部材"), tr("照合結果"), tr("最大鉛直差（mm）")};
  if (district) headers << tr("上限を決めた面");
  table->setHorizontalHeaderLabels(headers);
  if (district) table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
  table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
  table->verticalHeader()->hide();
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setMinimumHeight(120);
  layout->addWidget(table);
  table->hide();
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  auto* compare = buttons->addButton(tr("選択部材を照合"), QDialogButtonBox::ActionRole);
  compare->setObjectName(district ? QStringLiteral("compareHeightDistrictParts")
                                 : north ? QStringLiteral("compareNorthHeightParts") : QStringLiteral("compareNeighborHeightParts"));
  compare->setEnabled(!selectedIds.empty());
  if (selectedIds.empty()) compare->setToolTip(tr("モデルで部材を選んでから、この画面を開きます。"));
  auto* show = buttons->addButton(tr("3Dで見る"), QDialogButtonBox::ActionRole);
  show->setObjectName(QStringLiteral("showNeighborHeight"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  const auto invalidate = [&] {
    table->setRowCount(0);
    table->hide();
    error->clear();
  };
  connect(edges, &QListWidget::itemChanged, &dialog, invalidate);
  connect(ground, &QLineEdit::textChanged, &dialog, invalidate);
  connect(base, &QLineEdit::textChanged, &dialog, invalidate);
  connect(slope, &QLineEdit::textChanged, &dialog, invalidate);
  connect(roadConfirmed, &QCheckBox::toggled, &dialog, invalidate);
  const auto runStudy = [&](bool preview3d) {
    error->clear();
    if (document.sequence() != sequence) {
      error->setText(tr("モデルが変わりました。画面を開き直します。"));
      return;
    }
    bool groundOk = false, baseOk = false, slopeOk = false;
    const double groundZ = ground->text().toDouble(&groundOk);
    const double baseM = base->text().toDouble(&baseOk);
    const double gradient = slope->text().toDouble(&slopeOk);
    if (!groundOk || (!district && (!baseOk || !slopeOk))) {
      error->setText(district ? tr("地盤面のモデルZを mm で入力します。")
                              : tr("地盤面・立上り・勾配を数値で入力します。"));
      return;
    }
    const auto selectedEdges = checkedHeightBoundaries(*geometry, edges);
    if (!preview3d) {
      const auto signedMm = [](double value) {
        return (value > 0 ? QStringLiteral("+") : QString()) + QString::number(value, 'f', 2);
      };
      const auto addRow = [&](int i, const auto& row, const QString& difference) {
        auto* name = new QTableWidgetItem(QString::fromStdString(row.name));
        name->setData(Qt::UserRole, QString::fromStdString(row.id));
        table->setItem(i, 0, name);
        table->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(row.state)));
        table->setItem(i, 2, new QTableWidgetItem(difference));
      };
      if (north || district) {
        const auto rows = district
            ? doc::compareHeightDistrict(document, selectedEdges, selectedIds, groundZ, roadConfirmed->isChecked())
            : doc::compareNorthHeight(document, selectedEdges, selectedIds, groundZ, baseM * 1000);
        if (!rows) {
          error->setText(QString::fromStdString(rows.error()));
          return;
        }
        table->setRowCount(static_cast<int>(rows->size()));
        for (int i = 0; i < table->rowCount(); ++i) {
          const auto& row = (*rows)[static_cast<std::size_t>(i)];
          QString difference = tr("—");
          if (row.excessMm)
            difference = row.needsReview ? tr("%1（確認済み範囲）").arg(signedMm(*row.excessMm)) : signedMm(*row.excessMm);
          addRow(i, row, difference);
          if (district) {
            table->item(i, 2)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            auto* surface = new QTableWidgetItem(row.excessMm ? (row.heightCap ? tr("最高高さ") : tr("北側斜線")) : tr("—"));
            if (row.excessMm) {
              QPixmap swatch(10, 10);
              swatch.fill(row.heightCap ? QColor(QStringLiteral("#4d79e2")) : QColor(QStringLiteral("#159b7c")));
              surface->setIcon(QIcon(swatch));
            }
            table->setItem(i, 3, surface);
          }
        }
        table->selectRow(0);
        table->show();
        return;
      }
      const auto rows = doc::compareNeighborHeight(document, selectedEdges, selectedIds, groundZ, baseM * 1000, gradient);
      if (!rows) {
        error->setText(QString::fromStdString(rows.error()));
        return;
      }
      table->setRowCount(static_cast<int>(rows->size()));
      for (int i = 0; i < table->rowCount(); ++i) {
        const auto& row = (*rows)[static_cast<std::size_t>(i)];
        QString difference = tr("%1 以下").arg(signedMm(row.upperExcessMm));
        if (row.exact) difference = signedMm(*row.lowerExcessMm);
        else if (row.lowerExcessMm) difference = tr("%1 〜 %2").arg(signedMm(*row.lowerExcessMm), signedMm(row.upperExcessMm));
        addRow(i, row, difference);
      }
      table->selectRow(0);
      table->show();
      return;
    }
    if (district) {
      const auto preview = doc::heightDistrictPreview(document, selectedEdges, groundZ, roadConfirmed->isChecked());
      if (!preview) {
        error->setText(QString::fromStdString(preview.error()));
        return;
      }
      viewport_->unlockView();
      viewport_->showStorey(std::nullopt);
      if (const auto* row = table->item(table->currentRow(), 0))
        setSelection({row->data(Qt::UserRole).toString().toStdString()});
      showHeightDistrictLegend();
      viewport_->setHeightDistrictSurface(preview->slant, preview->cap, preview->unconfirmedOutline);
      viewport_->setStandardView(Viewport::StandardView::Iso);
      if (preview->unconfirmedAreaMm2 > 0)
        setStatus(tr("未確認の範囲 %1 m²").arg(preview->unconfirmedAreaMm2 / 1e6, 0, 'f', 2));
      else
        setStatus(tr("第%1種高度地区の制限面を表示中").arg(QString::fromStdString(districtCode.substr(districtCode.size() - 1))));
      dialog.accept();
      return;
    }
    if (north) {
      const auto preview = doc::northHeightPreview(document, selectedEdges, groundZ, baseM * 1000);
      if (!preview) {
        error->setText(QString::fromStdString(preview.error()));
        return;
      }
      viewport_->unlockView();
      viewport_->showStorey(std::nullopt);
      if (const auto* row = table->item(table->currentRow(), 0))
        setSelection({row->data(Qt::UserRole).toString().toStdString()});
      viewport_->setBoundaryHeightSurface(preview->surface, preview->referenceLines, true);
      viewport_->setStandardView(Viewport::StandardView::Iso);
      setStatus(preview->omittedAreaMm2 > 0
          ? tr("北側斜線の試算を表示。未確認の範囲 %1 m² は表示していません。").arg(preview->omittedAreaMm2 / 1e6, 0, 'f', 2)
          : tr("緑の面は北側斜線の試算、緑の線は真北方向の距離を測る先です。"));
      dialog.accept();
      return;
    }
    const auto preview = doc::neighborHeightPreview(document, selectedEdges, groundZ, baseM * 1000, gradient);
    if (!preview) {
      error->setText(QString::fromStdString(preview.error()));
      return;
    }
    viewport_->unlockView();
    viewport_->showStorey(std::nullopt);
    if (const auto* row = table->item(table->currentRow(), 0))
      setSelection({row->data(Qt::UserRole).toString().toStdString()});
    viewport_->setBoundaryHeightSurface(preview->surface, preview->boundaryLines);
    viewport_->setStandardView(Viewport::StandardView::Iso);
    setStatus(tr("紫の面は隣地斜線の試算、紫の線は採用した隣地辺です。"));
    dialog.accept();
  };
  connect(compare, &QPushButton::clicked, &dialog, [&] { runStudy(false); });
  connect(show, &QPushButton::clicked, &dialog, [&] { runStudy(true); });
  dialog.resize(610, district && !hasSlant ? 205 : 425);
  dialog.exec();
}

void MainWindow::showCombinedHeightLegend() {
  if (findChild<QToolBar*>(QStringLiteral("combinedHeightLegend"))) return;
  auto* bar = new QToolBar(tr("高さ制限の合成"), this);
  bar->setObjectName(QStringLiteral("combinedHeightLegend"));
  bar->setMovable(false);
  bar->setFloatable(false);
  const std::array<QString, 5> names{tr("道路斜線"), tr("隣地斜線"), tr("北側斜線"), tr("高度地区"), tr("未確認")};
  std::array<QAction*, 5> keys{};
  for (std::size_t i = 0; i < names.size(); ++i) {
    auto* label = new QLabel(QStringLiteral(" <span style='color:%1'>■</span> %2  ")
                              .arg(Viewport::combinedHeightColor(i).name(), names[i]), bar);
    keys[i] = bar->addWidget(label);
  }
  bar->addSeparator();
  bar->addAction(tr("表示を消す"), this, [this] { viewport_->setRoadHeightPlane({}); });
  addToolBar(Qt::BottomToolBarArea, bar);
  bar->hide();
  connect(viewport_, &Viewport::roadHeightPlaneChanged, bar, [this, bar, keys] {
    for (std::size_t i = 0; i < keys.size(); ++i) keys[i]->setVisible(viewport_->combinedHeightLayerVisible(i));
    bar->setVisible(viewport_->combinedHeightVisible());
  });
}

void MainWindow::showCombinedHeightDialog() {
  const auto& document = modeler_.document();
  const auto& site = document.settings().siteBoundary;
  if (!site) return;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) {
    reportError(QString::fromStdString(geometry.error()));
    return;
  }
  const auto road = document.siteRoadEdge(*geometry);
  const auto heightConditions = doc::siteHeightConditions(document);
  const auto& districtCode = heightConditions.district;
  const auto districtRule = doc::heightDistrictRule(districtCode);
  const auto& trueNorth = document.settings().siteNorth;
  const auto sequence = document.sequence();
  CombinedHeightDraft::SiteContext context{*site, {}, trueNorth, std::nullopt,
      heightConditions.zone, districtCode, heightConditions.source};
  for (const auto& point : geometry->vertices) context.vertices.push_back({point.X(), point.Y(), point.Z()});
  for (const auto& level : document.settings().levels)
    if (doc::isGroundLevelName(level.name)) context.groundZ = level.elevation;
  // docs/293: the ground level of the 地盤面算出表 first, when it has a model height.
  if (const auto study = doc::groundLevelStudy(document); study.state == "算出" && study.levelZ)
    context.groundZ = *study.levelZ;
  const auto* draft = combinedHeightDraft_ && combinedHeightDraft_->context == context
      ? combinedHeightDraft_.get() : nullptr;

  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("combinedHeightDialog"));
  dialog.setWindowTitle(tr("高さ制限の合成"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* intro = new QLabel(tr("確認した制限にチェックを入れます。敷地の各位置で、最も低い制限面を表示します。"));
  intro->setWordWrap(true);
  layout->addWidget(intro);
  auto* datum = new QFormLayout;
  layout->addLayout(datum);
  auto* ground = new QLineEdit;
  ground->setObjectName(QStringLiteral("combinedHeightGround"));
  if (context.groundZ) ground->setText(QString::number(*context.groundZ, 'g', 15));
  datum->addRow(tr("地盤面（モデルZ・mm）"), ground);

  // Lane blankwalk5: what each field wants was nowhere said: put in from the site's own conditions, with the article beside.
  auto* fromSite = new QPushButton(tr("敷地の条件から入れる（法第56条・別表第三）"));
  fromSite->setObjectName(QStringLiteral("combinedHeightFill"));
  fromSite->setAutoDefault(false);
  auto* fromSiteWords = new QLabel(tr("用途地域・容積率・道路の幅員から、掛かる制限にチェックを入れ、勾配・立上り・適用距離・後退を下の欄に入れます。入れた後で直せます。"));
  fromSiteWords->setObjectName(QStringLiteral("combinedHeightFillWords"));
  fromSiteWords->setWordWrap(true);
  auto* fillRow = new QHBoxLayout;
  fillRow->addWidget(fromSite, 0, Qt::AlignTop);
  fillRow->addWidget(fromSiteWords, 1);
  layout->addLayout(fillRow);

  auto* rules = new QGridLayout;
  layout->addLayout(rules);
  const auto group = [&](const QString& title, const QString& name, int row, int column) {
    auto* box = new QGroupBox(title);
    box->setObjectName(name);
    box->setCheckable(true);
    box->setChecked(false);
    rules->addWidget(box, row, column);
    return box;
  };
  const auto field = [](QFormLayout* form, const QString& caption, const QString& name) {
    auto* input = new QLineEdit;
    input->setObjectName(name);
    form->addRow(caption, input);
    return input;
  };
  auto* roadBox = group(tr("道路斜線"), QStringLiteral("combinedRoadRule"), 0, 0);
  auto* roadForm = new QFormLayout(roadBox);
  auto* roadZ = field(roadForm, tr("敷地と道路の境での斜線の高さ（モデルZ・mm）"), QStringLiteral("combinedRoadZ"));
  roadZ->setToolTip(tr("地面の高さではなく、道路境界線の真上での斜線の高さです：道路の中心の高さ ＋ 幅員 × 勾配。\n例：道路の中心が Z=0、幅員 6 m、勾配 1.25 なら 7500。"));
  roadZ->setPlaceholderText(tr("道路の中心の高さ＋幅員×勾配（例 7500）"));
  auto* roadSlope = field(roadForm, tr("勾配"), QStringLiteral("combinedRoadSlope"));
  auto* roadWidth = field(roadForm, tr("幅員（m）"), QStringLiteral("combinedRoadWidth"));
  auto* roadDistance = field(roadForm, tr("適用距離（m）"), QStringLiteral("combinedRoadDistance"));
  auto* roadSetback = field(roadForm, tr("建物後退（m）"), QStringLiteral("combinedRoadSetback"));
  roadSetback->setText(QStringLiteral("0"));
  if (road && site->road->widthMm > 0) roadWidth->setText(QString::number(site->road->widthMm / 1000, 'g', 12));
  if (!road) roadBox->setToolTip(tr("工程1で道路辺を登録します。"));

  auto* neighborBox = group(tr("隣地斜線"), QStringLiteral("combinedNeighborRule"), 0, 1);
  auto* neighborForm = new QFormLayout(neighborBox);
  auto* neighborRise = field(neighborForm, tr("立上り（m）"), QStringLiteral("combinedNeighborRise"));
  auto* neighborSlope = field(neighborForm, tr("勾配"), QStringLiteral("combinedNeighborSlope"));
  auto* neighborHint = new QLabel(tr("隣地として確認した辺を敷地図で選びます。"));
  neighborHint->setWordWrap(true);
  neighborForm->addRow(neighborHint);

  auto* northBox = group(tr("北側斜線（法56条）"), QStringLiteral("combinedNorthRule"), 1, 0);
  auto* northForm = new QFormLayout(northBox);
  auto* northRise = new QComboBox;
  northRise->setObjectName(QStringLiteral("combinedNorthRise"));
  northRise->addItem(tr("立上りを選ぶ"));
  northRise->addItem(tr("5 m"), 5000);
  northRise->addItem(tr("10 m"), 10000);
  northForm->addRow(tr("採用する立上り"), northRise);
  northForm->addRow(new QLabel(trueNorth ? tr("登録真北：図面の上から %1").arg(QString::fromStdString(units::formatBearing(trueNorth->angle))) : tr("工程1で真北を登録します。")));

  auto* districtBox = group(tr("高度地区（地域のデータ）"), QStringLiteral("combinedDistrictRule"), 1, 1);  // docs/391
  auto* districtForm = new QFormLayout(districtBox);
  auto* districtLabel = new QLabel(districtRule
      ? QString::fromStdString(districtRule->regionName + " " + districtRule->name) +
            (districtRule->heightCapMm > 0 ? tr("　最高高さ %1 m").arg(districtRule->heightCapMm / 1000) : tr("　最高高さ なし")) +
            (districtRule->slant.empty() ? QString() : tr("\n北側斜線 %1").arg(QString::fromStdString(doc::slantText(districtRule->slant))))
      : tr("「高さ制限の条件」で地区を登録します。"));
  districtLabel->setWordWrap(true);
  districtForm->addRow(districtLabel);
  auto* districtRoad = new QCheckBox(tr("登録道路は単独で両側が平行と確認済み"));
  districtRoad->setToolTip(tr("高度地区の斜線に、真北方向へ測った道路幅の半分を用います。"));
  if (districtRule && districtRule->northRiseMm && !districtRule->roadOppositeSide && road && site->road->widthMm > 0)
    districtForm->addRow(districtRoad);
  else { districtRoad->setParent(&dialog); districtRoad->hide(); }

  auto* boundaries = new QWidget;
  auto* boundaryLayout = new QVBoxLayout(boundaries);
  boundaryLayout->setContentsMargins(0, 0, 0, 0);
  boundaryLayout->addWidget(new QLabel(tr("確認済みの隣地辺をクリック")));
  const auto picker = addHeightBoundaryPicker(boundaryLayout, *geometry, road, trueNorth.has_value(),
                                             trueNorth ? trueNorth->angle : 0);
  layout->addWidget(boundaries);
  const auto updateBoundaries = [&] {
    boundaries->setEnabled(neighborBox->isChecked() || northBox->isChecked() ||
        (districtBox->isChecked() && districtRule && districtRule->northRiseMm));
  };
  for (auto* box : {neighborBox, northBox, districtBox})
    connect(box, &QGroupBox::toggled, &dialog, updateBoundaries);
  // docs/318: the study typed before: this session's, else the one kept with the model for this site.
  // docs/lanes/heightstale.md: after a road changed, the kept one with the first road's width as it is now.
  const auto studyStatus = doc::heightStudyStatus(document);
  const std::optional<doc::HeightLimitStudy> previous = draft ? std::optional<doc::HeightLimitStudy>(draft->study)
                                                              : doc::heightStudyToReopen(document);
  if (previous) {
    const auto& saved = *previous;
    const auto display = [](QLineEdit* input, double value) { input->setText(QString::number(value, 'g', 15)); };
    if (saved.road) {
      roadBox->setChecked(true);
      display(roadZ, saved.road->edgeHeightMm);
      display(roadSlope, saved.road->slope);
      display(roadWidth, saved.road->range.roadWidthMm / 1000);
      display(roadDistance, saved.road->range.applicationDistanceMm / 1000);
      display(roadSetback, saved.road->range.buildingSetbackMm / 1000);
    }
    if (saved.neighbor) {
      neighborBox->setChecked(true);
      display(neighborRise, saved.neighbor->riseMm / 1000);
      display(neighborSlope, saved.neighbor->slope);
    }
    if (saved.northRiseMm) {
      northBox->setChecked(true);
      northRise->setCurrentIndex(*saved.northRiseMm == 5000 ? 1 : 2);
    }
    districtBox->setChecked(saved.district);
    districtRoad->setChecked(saved.singleNorthRoadConfirmed);
    if (saved.neighbor || saved.northRiseMm || saved.district) display(ground, saved.groundZMm);
    const auto& vertices = geometry->vertices;
    for (int i = 0; i < picker.list->count(); ++i) {
      const auto& a = vertices[i];
      const auto& b = vertices[(i + 1) % vertices.size()];
      if (std::any_of(saved.boundaries.begin(), saved.boundaries.end(), [&](const auto& edge) {
            return edge[0].IsEqual(a, tolerance::kLinear) && edge[1].IsEqual(b, tolerance::kLinear);
          })) picker.list->item(i)->setCheckState(Qt::Checked);
    }
    intro->setText(draft && draft->sequence == sequence
        ? tr("前回の入力を表示しています。確認した条件で再試算できます。")
        : !draft && studyStatus.state == doc::HeightStudyState::RoadChanged
        ? tr("道路の条件が変わりました。前回の入力に今の道路1 の幅員を入れて表示しています。後退距離・道路斜線の高さなども確かめて「合成面を3Dで見る」で保存し直します。")
        : tr("前回の入力を表示しています。建物の後退距離などを確認してから再試算します。"));
  }
  updateBoundaries();
  connect(fromSite, &QPushButton::clicked, &dialog, [&, fromSiteWords] {
    bool known = false;
    const double groundZ = ground->text().toDouble(&known);
    if (!known) {
      fromSiteWords->setText(tr("先に「地盤面（モデルZ・mm）」を入れます。"));
      ground->setFocus();
      return;
    }
    const auto made = doc::proposedHeightStudy(document, groundZ);
    if (!made) {
      fromSiteWords->setText(QString::fromStdString(made.error()));
      return;
    }
    const auto display = [](QLineEdit* input, double value) { input->setText(QString::number(value, 'g', 15)); };
    const auto& s = made->study;
    roadBox->setChecked(s.road.has_value());
    if (s.road) {
      display(roadZ, s.road->edgeHeightMm);
      display(roadSlope, s.road->slope);
      display(roadWidth, s.road->range.roadWidthMm / 1000);
      display(roadDistance, s.road->range.applicationDistanceMm / 1000);
      display(roadSetback, s.road->range.buildingSetbackMm / 1000);
    }
    neighborBox->setChecked(s.neighbor.has_value());
    if (s.neighbor) {
      display(neighborRise, s.neighbor->riseMm / 1000);
      display(neighborSlope, s.neighbor->slope);
    }
    northBox->setChecked(s.northRiseMm.has_value());
    if (s.northRiseMm) northRise->setCurrentIndex(*s.northRiseMm == 5000 ? 1 : 2);
    districtBox->setChecked(s.district);
    QStringList words;
    for (const auto& line : made->text) words << QString::fromStdString(line);
    // The neighbours' sides: as given for the 延焼の基準線, else every side but the road's.
    bool any = false;
    for (int i = 0; i < picker.list->count(); ++i) any = any || picker.list->item(i)->checkState() == Qt::Checked;
    if (!any) {
      const auto fire = doc::fireSpreadStudy(document, false, false);
      const auto& given = fire.conditions.neighbors;
      for (int i = 0; i < picker.list->count(); ++i) {
        auto* item = picker.list->item(i);
        if (!(item->flags() & Qt::ItemIsEnabled)) continue;
        if (given.empty() || std::any_of(given.begin(), given.end(), [i](auto at) { return static_cast<int>(at) == i; })) item->setCheckState(Qt::Checked);
      }
      words << (given.empty() ? tr("隣地の辺：道路の辺のほか全部に印を付けました。隣地でない辺（水路・公園・別の道路）は外します。") : tr("隣地の辺：延焼の基準線で選んだ辺と同じにしました。"));
    }
    for (const auto& line : made->doubts) words << tr("確かめる事：%1。").arg(QString::fromStdString(line));
    fromSiteWords->setText(words.join(QLatin1Char('\n')));
    updateBoundaries();
  });

  auto* note = new QLabel(tr("選んだ制限だけの試算です。隣地斜線は近似表示。法規の適合は未評価です。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* feedback = new QLabel;
  feedback->setWordWrap(true);
  layout->addWidget(feedback);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  buttons->button(QDialogButtonBox::Close)->setText(tr("閉じる"));
  auto* show = buttons->addButton(tr("合成面を3Dで見る"), QDialogButtonBox::ActionRole);
  show->setObjectName(QStringLiteral("showCombinedHeight"));
  auto* compare = buttons->addButton(tr("選択部材を照合"), QDialogButtonBox::ActionRole);
  compare->setObjectName(QStringLiteral("compareCombinedHeight"));
  const auto selectedIds = selection_;
  compare->setEnabled(!selectedIds.empty());
  if (selectedIds.empty()) compare->setToolTip(tr("先にモデルで屋根や壁などを選択します。"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  const auto readStudy = [&]() -> std::optional<doc::HeightLimitStudy> {
    feedback->clear();
    if (document.sequence() != sequence) {
      feedback->setText(tr("モデルが変わりました。画面を開き直します。"));
      return std::nullopt;
    }
    doc::HeightLimitStudy study;
    bool numeric = true;
    const auto number = [&](QLineEdit* input) {
      bool okay = false;
      const double value = input->text().toDouble(&okay);
      numeric = numeric && okay && std::isfinite(value);
      return value;
    };
    if (neighborBox->isChecked() || northBox->isChecked() || districtBox->isChecked()) study.groundZMm = number(ground);
    if (roadBox->isChecked())
      study.road = doc::HeightLimitStudy::Road{number(roadZ), number(roadSlope),
          {number(roadWidth) * 1000, number(roadDistance) * 1000, number(roadSetback) * 1000}};
    if (neighborBox->isChecked())
      study.neighbor = doc::HeightLimitStudy::Neighbor{number(neighborRise) * 1000, number(neighborSlope)};
    if (!numeric) {
      feedback->setText(tr("チェックした制限の空欄に数値を入れます。"));
      return std::nullopt;
    }
    if (northBox->isChecked()) {
      if (northRise->currentIndex() == 0) {
        feedback->setText(tr("北側斜線の立上りを選びます。"));
        return std::nullopt;
      }
      study.northRiseMm = northRise->currentData().toDouble();
    }
    study.district = districtBox->isChecked();
    study.singleNorthRoadConfirmed = districtRoad->isChecked();
    study.boundaries = checkedHeightBoundaries(*geometry, picker.list);
    if (const auto saved = doc::heightStudyToReopen(document)) study.roads = saved->roads, study.park134 = saved->park134;  // docs/lanes/height2.md, heightstale
    return study;
  };
  const auto showPreview = [&](const doc::HeightLimitPreview& preview) {
    viewport_->unlockView();
    viewport_->showStorey(std::nullopt);
    showCombinedHeightLegend();
    viewport_->setCombinedHeightSurface(preview);
    viewport_->setStandardView(Viewport::StandardView::Iso);
    QString summary = tr("高さ制限の合成試算");
    if (preview.unconfirmedAreaMm2 > 0)
      summary += tr("　未確認 %1 m²").arg(preview.unconfirmedAreaMm2 / 1e6, 0, 'f', 2);
    if (preview.noLimitAreaMm2 > 0)
      summary += tr("　今回の条件で適用される制限面なし %1 m²").arg(preview.noLimitAreaMm2 / 1e6, 0, 'f', 2);
    setStatus(summary);
    dialog.accept();
  };
  connect(show, &QPushButton::clicked, &dialog, [&] {
    const auto study = readStudy();
    if (!study) return;
    const auto preview = doc::heightLimitPreview(document, *study);
    if (!preview) {
      feedback->setText(QString::fromStdString(preview.error()));
      return;
    }
    const bool anyLimit = std::any_of(preview->surfaces.begin(), preview->surfaces.end(),
                                     [](const auto& shape) { return !shape.IsNull(); });
    if (!anyLimit && preview->unconfirmed.IsNull()) {
      feedback->setText(tr("選んだ制限の適用範囲が敷地内にありません。"));
      return;
    }
    combinedHeightDraft_ = std::make_unique<CombinedHeightDraft>(CombinedHeightDraft{context, *study, sequence});
    showPreview(*preview);
  });
  connect(compare, &QPushButton::clicked, &dialog, [&] {
    const auto study = readStudy();
    if (!study) return;
    auto measured = doc::compareCombinedHeight(document, *study, selectedIds);
    if (!measured) {
      feedback->setText(QString::fromStdString(measured.error()));
      return;
    }
    combinedHeightDraft_ = std::make_unique<CombinedHeightDraft>(CombinedHeightDraft{context, *study, sequence});
    auto& rows = measured.value().rows;
    std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
      const auto priority = [](const auto& row) {
        if (row.excessMm && *row.excessMm > 0.01) return 0;
        if (row.needsReview) return 1;
        return row.excessMm ? 2 : 3;
      };
      if (priority(a) != priority(b)) return priority(a) < priority(b);
      return a.excessMm > b.excessMm;
    });
    QDialog results(&dialog);
    results.setWindowTitle(tr("合成面と部材の照合"));
    auto* resultLayout = new QVBoxLayout(&results);
    auto* details = new QLabel(measured->approximate
        ? tr("隣地斜線を含む近似面との鉛直差です。適合は未評価です。")
        : tr("正の差は超過、負の差は余裕です。適合は未評価です。"));
    if (!measured->zones.empty()) details->setText(details->text() + QLatin1Char('\n') + QString::fromStdString(measured->zones));  // lane twozones1
    details->setWordWrap(true);
    resultLayout->addWidget(details);
    auto* table = new QTableWidget(static_cast<int>(rows.size()), 4);
    table->setObjectName(QStringLiteral("combinedHeightParts"));
    table->setHorizontalHeaderLabels({tr("部材"), tr("照合結果"), tr("最大鉛直差（mm）"), tr("差を決めた制限")});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int i = 1; i < table->columnCount(); ++i)
      table->horizontalHeader()->setSectionResizeMode(i, QHeaderView::ResizeToContents);
    table->verticalHeader()->hide();
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    const std::array<QString, 4> names{tr("道路斜線"), tr("隣地斜線"), tr("北側斜線"), tr("高度地区")};
    for (int i = 0; i < table->rowCount(); ++i) {
      const auto& row = rows[static_cast<std::size_t>(i)];
      table->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(row.name)));
      table->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(row.state)));
      QString difference = tr("—");
      if (row.excessMm) {
        const double value = std::abs(*row.excessMm) <= 0.01 ? 0 : *row.excessMm;
        difference = (value > 0 ? QStringLiteral("+") : QString()) + QString::number(value, 'f', 2);
        if (row.needsReview) difference = tr("%1（確認済み範囲）").arg(difference);
      }
      auto* differenceItem = new QTableWidgetItem(difference);
      differenceItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
      table->setItem(i, 2, differenceItem);
      auto* source = new QTableWidgetItem(tr("—"));
      if (row.controllingSource) {
        const auto index = static_cast<std::size_t>(*row.controllingSource);
        QPixmap swatch(10, 10);
        swatch.fill(Viewport::combinedHeightColor(index));
        source->setIcon(QIcon(swatch));
        source->setText(names[index]);
      }
      table->setItem(i, 3, source);
    }
    table->selectRow(0);
    resultLayout->addWidget(table);
    auto* savedStatus = new QLabel;
    savedStatus->setWordWrap(true);
    resultLayout->addWidget(savedStatus);
    auto* resultButtons = new QDialogButtonBox;
    auto* saveCsv = resultButtons->addButton(tr("CSVに保存…"), QDialogButtonBox::ActionRole);
    saveCsv->setObjectName(QStringLiteral("saveCombinedHeightCsv"));
    connect(saveCsv, &QPushButton::clicked, &results, [&] {
      QFileDialog destination(&results, tr("照合結果をCSVに保存"), QString(), tr("CSV (*.csv)"));
      destination.setObjectName(QStringLiteral("combinedHeightCsvDestination"));
      destination.setAcceptMode(QFileDialog::AcceptSave);
      destination.setDefaultSuffix(QStringLiteral("csv"));
      destination.selectFile(tr("高さ制限の照合.csv"));
      if (destination.exec() != QDialog::Accepted || destination.selectedFiles().isEmpty()) return;
      const QString path = destination.selectedFiles().front();
      if (document.sequence() != sequence) {
        savedStatus->setText(tr("モデルが変わりました。再試算します。"));
        return;
      }
      QSaveFile output(path);
      const auto csv = QByteArray::fromStdString(doc::combinedHeightCsv(document, *study, *measured));
      if (!output.open(QIODevice::WriteOnly) || output.write(csv) != csv.size() || !output.commit()) {
        savedStatus->setText(tr("CSVを保存できませんでした。"));
        return;
      }
      savedStatus->setText(tr("照合結果と採用条件をCSVに保存しました。"));
    });
    auto* evidence = resultButtons->addButton(tr("根拠図・計算表…"), QDialogButtonBox::ActionRole);
    evidence->setObjectName(QStringLiteral("showCombinedHeightEvidence"));
    auto* fromSection = new QCheckBox(tr("有効な鉛直断面を使う"));
    const auto& sections = document.settings().sections;
    fromSection->setEnabled(std::any_of(sections.begin(), sections.end(), [](const auto& plane) {
      return plane.active && std::hypot(plane.normal[0], plane.normal[1]) > 1e-8 && std::abs(plane.normal[2]) <= 1e-8;
    }));
    resultLayout->addWidget(fromSection);
    auto* roadDisplay = new QLineEdit;
    roadDisplay->setObjectName(QStringLiteral("heightEvidenceRoadSurface"));
    roadDisplay->setPlaceholderText(tr("未入力"));
    roadDisplay->setEnabled(road.has_value());
    auto* drawingInputs = new QFormLayout;
    drawingInputs->addRow(tr("断面に示す路面Z（mm・任意）"), roadDisplay);
    resultLayout->addLayout(drawingInputs);
    connect(evidence, &QPushButton::clicked, &results, [&] {
      if (table->currentRow() < 0 || document.sequence() != sequence) {
        savedStatus->setText(tr("モデルが変わりました。再試算します。"));
        return;
      }
      std::optional<double> roadSurface;
      if (roadDisplay->isEnabled() && !roadDisplay->text().trimmed().isEmpty()) {
        bool valid = false;
        roadSurface = roadDisplay->text().toDouble(&valid);
        if (!valid || !std::isfinite(*roadSurface)) {
          savedStatus->setText(tr("断面に示す路面Zを確認します。"));
          return;
        }
      }
      auto report = doc::heightLimitEvidence(document, *study, *measured,
          rows[static_cast<std::size_t>(table->currentRow())].id, fromSection->isChecked(), roadSurface);
      if (!report) {
        savedStatus->setText(QString::fromStdString(report.error()));
        return;
      }

      draw::SheetSpec sheetSpec;
      sheetSpec.scale = report->scale;
      sheetSpec.title.project = drawingProjectName(document);
      sheetSpec.title.author = doc::designerOnDrawings(document);  // lane rule13b: the case's designer first
      if (sheetSpec.title.author.empty())
        sheetSpec.title.author = QSettings().value(QStringLiteral("drawing/author")).toString().toStdString();
      sheetSpec.title.date = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")).toStdString();
      sheetSpec.title.drawing = report->section.spec.title;
      auto sectionSheet = draw::layoutSheet(report->section, sheetSpec);
      if (!sectionSheet) {
        savedStatus->setText(QString::fromStdString(sectionSheet.error()));
        return;
      }
      std::vector<draw::Sheet> pages{std::move(sectionSheet.value())};
      for (const auto& page : report->tables) {
        sheetSpec.title.drawing = page.title;
        auto sheet = draw::tableSheet(page, sheetSpec);
        if (!sheet) {
          savedStatus->setText(QString::fromStdString(sheet.error()));
          return;
        }
        pages.push_back(std::move(sheet.value()));
      }
      QDialog sheets(&results);
      sheets.setObjectName(QStringLiteral("combinedHeightEvidenceDialog"));
      sheets.setWindowTitle(tr("高さ制限の根拠図・計算表"));
      auto* sheetLayout = new QVBoxLayout(&sheets);
      auto* tabs = new QTabWidget;
      tabs->setObjectName(QStringLiteral("combinedHeightEvidenceTabs"));
      sheetLayout->addWidget(tabs, 1);
      for (std::size_t i = 0; i < pages.size(); ++i) {
        const QString caption = QString::fromStdString(pages[i].title);
        auto* preview = new QLabel;
        preview->setAlignment(Qt::AlignCenter);
        const int index = tabs->addTab(preview, i == 0 ? tr("断面図") : QString::number(i + 1) + QStringLiteral("  ") +
            (caption.startsWith(QStringLiteral("H-H")) ? tr("計算表") :
             caption.contains(QStringLiteral("部材")) ? tr("部材照合") : tr("採用条件")));
        tabs->setTabToolTip(index, caption);
      }
      const auto drawPage = [&](int index) {
        if (index < 0) return;
        auto* preview = qobject_cast<QLabel*>(tabs->widget(index));
        QImage image(738, 460, QImage::Format_RGB32);
        image.fill(QColor(112, 116, 122));
        QPainter painter(&image);
        renderSheet(painter, pages[static_cast<std::size_t>(index)], QRectF(0, 0, image.width(), image.height()));
        painter.end();
        preview->setPixmap(QPixmap::fromImage(image));
      };
      connect(tabs, &QTabWidget::currentChanged, &sheets, drawPage);
      drawPage(0);
      auto* sheetStatus = new QLabel;
      sheetStatus->setWordWrap(true);
      if (std::any_of(pages.begin(), pages.end(), [](const auto& page) { return !page.notes.empty(); }))
        sheetStatus->setText(tr("図面の注意があります。用紙内の表示を確かめます。"));
      sheetLayout->addWidget(sheetStatus);
      auto* actions = new QDialogButtonBox(QDialogButtonBox::Close);
      auto* pdf = actions->addButton(tr("PDFに保存…"), QDialogButtonBox::ActionRole);
      pdf->setObjectName(QStringLiteral("saveHeightEvidencePdf"));
      auto* attach = actions->addButton(tr("図面一式に入れる"), QDialogButtonBox::ActionRole);
      attach->setObjectName(QStringLiteral("attachHeightEvidence"));
      sheetLayout->addWidget(actions);
      connect(actions, &QDialogButtonBox::rejected, &sheets, &QDialog::reject);
      connect(pdf, &QPushButton::clicked, &sheets, [&] {
        QFileDialog destination(&sheets, tr("高さ制限の根拠図をPDFに保存"), QString(), tr("PDF (*.pdf)"));
        destination.setObjectName(QStringLiteral("heightEvidencePdfDestination"));
        destination.setAcceptMode(QFileDialog::AcceptSave);
        destination.setDefaultSuffix(QStringLiteral("pdf"));
        destination.selectFile(tr("高さ制限の根拠図.pdf"));
        if (destination.exec() != QDialog::Accepted || destination.selectedFiles().isEmpty()) return;
        const auto saved = writePdfPages(pages, destination.selectedFiles().front());
        sheetStatus->setText(saved ? tr("断面図と計算表をPDFに保存しました。") : QString::fromStdString(saved.message()));
      });
      connect(attach, &QPushButton::clicked, &sheets, [&] {
        if (!combinedHeightDraft_ || document.sequence() != sequence) {
          sheetStatus->setText(tr("モデルが変わりました。再試算します。"));
          return;
        }
        combinedHeightDraft_->evidence = report.value();
        sheetStatus->setText(tr("次の図面一式に断面図と計算表を追加します。"));
        savedStatus->setText(sheetStatus->text());
      });
      sheets.resize(780, 555);
      sheets.exec();
    });
    auto* back = resultButtons->addButton(tr("条件に戻る"), QDialogButtonBox::RejectRole);
    auto* locate = resultButtons->addButton(tr("選んだ部材を3Dで見る"), QDialogButtonBox::ActionRole);
    markMain(locate);
    locate->setObjectName(QStringLiteral("showCombinedHeightPart"));
    resultLayout->addWidget(resultButtons);
    connect(back, &QPushButton::clicked, &results, &QDialog::reject);
    connect(locate, &QPushButton::clicked, &results, &QDialog::accept);
    connect(table, &QTableWidget::cellDoubleClicked, &results, [&] { results.accept(); });
    results.resize(640, 275);
    if (results.exec() != QDialog::Accepted || table->currentRow() < 0) return;
    if (document.sequence() != sequence) {
      feedback->setText(tr("モデルが変わりました。画面を開き直します。"));
      return;
    }
    setSelection({rows[static_cast<std::size_t>(table->currentRow())].id});
    showPreview(measured->preview);
  });
  dialog.resize(660, 570);
  dialog.exec();
  // docs/318: the study tried here is kept with the model (for this site), so the drawing set has it after the
  // file is opened again; only the settings change, so the draft stays current.
  if (combinedHeightDraft_ && combinedHeightDraft_->context == context && combinedHeightDraft_->sequence == sequence &&
      modeler_.document().sequence() == sequence) {
    const auto text = doc::heightStudyText(modeler_.document(), combinedHeightDraft_->study);
    if (modeler_.setHeightStudyText(text)) combinedHeightDraft_->sequence = modeler_.document().sequence();
  }
}

// docs/215: the route the energy documents follow, the region and the source (docs/210).
void MainWindow::showEnergyRouteDialog() {
  const auto& boundary = modeler_.document().settings().siteBoundary;
  if (!boundary) {
    reportError(tr("先に敷地境界を指定します（地域の区分は敷地に持たせます）"));
    return;
  }
  const doc::Object* outline = modeler_.document().find(boundary->outline);
  const auto attribute = [&](const char* key) {
    if (!outline) return QString();
    const auto it = outline->attributes.find(key);
    return it == outline->attributes.end() ? QString() : QString::fromStdString(it->second);
  };
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("energyRouteDialog"));
  dialog.setWindowTitle(tr("省エネの適用ルート・地域"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* note = new QLabel(tr("工程 9 の照合と、省エネの説明図・仕様の表に使います。\n仕様基準：断熱材の熱抵抗・窓の熱貫流率・設備の種類を、表の値と 1 つずつ照らす方法。計算は要りません。迷う時はこちらから始めます。\n性能基準：外皮の性能と一次エネルギー消費量を、国の Web プログラムで計算する方法。入れる値は多いですが、表の値を満たさない所があっても全体で見られます。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* route = new QComboBox;
  route->setObjectName(QStringLiteral("energyRoute"));
  route->addItem(tr("未入力"), QString());
  route->addItem(tr("仕様基準"), QStringLiteral("spec"));
  route->addItem(tr("性能基準"), QStringLiteral("performance"));
  route->addItem(tr("その他"), QStringLiteral("other"));
  route->setCurrentIndex(std::max(0, route->findData(attribute("energy_route"))));
  auto* region = new QSpinBox;
  region->setObjectName(QStringLiteral("energyRegion"));
  region->setRange(0, 8);
  region->setSpecialValueText(tr("未入力"));
  region->setValue(attribute("energy_region").toInt());
  region->setToolTip(tr("省エネの地域の区分（1〜8）。建設地の市町村ごとに、国の告示の別表で決まっています。下の「地域のデータ」に値がある時は、それで入ります。"));
  auto* source = new QLineEdit(attribute("energy_source"));
  source->setObjectName(QStringLiteral("energySource"));
  source->setMaxLength(100);
  source->setPlaceholderText(tr("確かめた資料（地域の区分の告示・申請先の案内など）"));
  form->addRow(tr("適用ルート"), route);
  form->addRow(tr("地域の区分"), region);
  {  // lane blankwalk5: where the number is to be found
    auto* where = new QLabel(tr("市町村ごとに告示の別表で決まる 1〜8 の番号です（数が小さいほど寒い地域）。") +
                             (doc::siteEnergyZone(modeler_.document()).zone > 0 ? tr("この敷地の値は、下のボタンで入ります。") : tr("計画概要の地名地番に市町村まで入れると、ここに値が出る所があります。")));
    where->setObjectName(QStringLiteral("energyRegionWhere"));
    where->setWordWrap(true);
    form->addRow(QString(), where);
  }
  form->addRow(tr("確認資料"), source);
  // docs/lanes/regionhiro.md: the region's data (告示の別表第10, by the part of the city): its value, put in at a click.
  if (const auto zone = doc::siteEnergyZone(modeler_.document()); zone.zone > 0 || doc::regionOf(modeler_.document())) {
    auto* fromData = new QPushButton(zone.zone > 0 ? tr("地域のデータの値（%1 地域）を入れる").arg(zone.zone) : tr("地域のデータの値は出せません"));
    fromData->setObjectName(QStringLiteral("energyRegionFromData"));
    fromData->setEnabled(zone.zone > 0);
    fromData->setToolTip(QString::fromStdString(zone.zone > 0 ? zone.basis : zone.missing));
    connect(fromData, &QPushButton::clicked, &dialog, [region, source, zone] {
      region->setValue(zone.zone);
      source->setText(QString::fromStdString(zone.basis).left(100));
    });
    form->addRow(tr("地域のデータ"), fromData);
  }
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("ルート・地域を決める"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  if (report(modeler_.setEnergyRoute(route->currentData().toString().toStdString(), region->value(),
                                     source->text().trimmed().toStdString())))
    setStatus(tr("省エネの適用ルート・地域を決めました（Ctrl+Z で戻せます）"));
  refreshPanels();
}

// docs/226: the equipment list (docs/224) as a table: kind, name, model, 性能値, count, source; rows
// added and taken away; OK replaces the whole list in one undo step. Rows without a name are left out.
// docs/233: where the vicinity map is centred: latitude / longitude (the person reads them off a map:
// no lookup from the address), the tile zoom and the map. The tiles are fetched from 国土地理院 when
// the drawing set is written. 「付近見取図を作らない」 takes it away.
void MainWindow::showVicinityMapDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("vicinityMapDialog"));
  dialog.setWindowTitle(tr("付近見取図の位置"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* note = new QLabel(tr("図面一式を作る時に、この位置の国土地理院の地図タイル（地理院タイル）を取って付近見取図にします。"
                             "敷地の位置が国土地理院のサーバーに送られるので、取りに行く前に 1 回聞きます。取ったタイルはこの PC に残します。\n"
                             "標準地図・淡色地図は基本測量成果です。図面として使う時の申請の要否は、国土地理院「地図の利用手続」で確かめます。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  const auto current = doc::vicinityMapOf(modeler_.document());
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* lat = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  lat->setObjectName(QStringLiteral("vicinityLat"));
  lat->setRange(20.0, 46.0);
  lat->setDecimals(6);
  lat->setValue(current ? current->lat : 35.681236);
  auto* lon = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  lon->setObjectName(QStringLiteral("vicinityLon"));
  lon->setRange(122.0, 154.0);
  lon->setDecimals(6);
  lon->setValue(current ? current->lon : 139.767125);
  auto* zoom = new QSpinBox;
  zoom->setObjectName(QStringLiteral("vicinityZoom"));
  zoom->setRange(14, 18);
  zoom->setValue(current ? current->zoom : 16);
  auto* layer = new QComboBox;
  layer->setObjectName(QStringLiteral("vicinityLayer"));
  for (const auto& l : doc::vicinityLayers()) layer->addItem(QString::fromStdString(l.name), QString::fromStdString(l.key));
  layer->setCurrentIndex(std::max(0, layer->findData(QString::fromStdString(current ? current->layer : std::string("std")))));
  form->addRow(tr("緯度（北緯、度）"), lat);
  form->addRow(tr("経度（東経、度）"), lon);
  form->addRow(tr("ズーム（14〜18。16 で 1:15000 ほど）"), zoom);
  form->addRow(tr("地図"), layer);
  // docs/235: landmarks, one a line: name, latitude, longitude.
  auto* marks = new QPlainTextEdit;
  marks->setObjectName(QStringLiteral("vicinityMarks"));
  marks->setPlaceholderText(tr("目標物を 1 行に 1 つ：名前, 緯度, 経度（例：○○駅, 35.6812, 139.7671）。"
                               "道路名は道の上の 2 点：名前, 緯度, 経度, 緯度2, 経度2（名前を道に沿って書きます）"));
  if (current)
    for (const auto& m : current->marks)
      marks->appendPlainText(m.road ? QStringLiteral("%1, %2, %3, %4, %5").arg(QString::fromStdString(m.name)).arg(m.lat, 0, 'f', 6)
                                          .arg(m.lon, 0, 'f', 6).arg(m.lat2, 0, 'f', 6).arg(m.lon2, 0, 'f', 6)
                                    : QStringLiteral("%1, %2, %3").arg(QString::fromStdString(m.name)).arg(m.lat, 0, 'f', 6).arg(m.lon, 0, 'f', 6));
  marks->setMaximumHeight(110);
  form->addRow(tr("目標物"), marks);
  // A6-4 (docs/lanes/intake.md): the map with the site on it; dragging the site moves it onto the right place.
  auto* preview = new VicinityMapPreview;
  auto* moveEast = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  auto* moveNorth = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  moveEast->setObjectName(QStringLiteral("vicinityMoveEast"));
  moveNorth->setObjectName(QStringLiteral("vicinityMoveNorth"));
  for (auto* spin : {moveEast, moveNorth}) {
    spin->setRange(-2000.0, 2000.0);
    spin->setDecimals(1);
    spin->setSuffix(tr(" m"));
  }
  auto* look = new QPushButton(tr("地図を見る"));
  look->setObjectName(QStringLiteral("vicinityLook"));
  look->setToolTip(tr("この位置の地図タイルを出します（この PC に無ければ国土地理院から取ります。敷地の位置が送られるので、先に聞きます）"));
  auto* lookMessage = new QLabel;
  lookMessage->setObjectName(QStringLiteral("vicinityLookMessage"));
  lookMessage->setWordWrap(true);
  auto* moveRow = new QHBoxLayout;
  moveRow->addWidget(look);
  moveRow->addWidget(new QLabel(tr("敷地を東へ")));
  moveRow->addWidget(moveEast);
  moveRow->addWidget(new QLabel(tr("北へ")));
  moveRow->addWidget(moveNorth);
  moveRow->addStretch(1);
  form->addRow(tr("地図に合わせる"), moveRow);
  layout->addWidget(preview, 1);
  layout->addWidget(lookMessage);
  connect(look, &QPushButton::clicked, &dialog, [&, preview, lookMessage] {
    doc::VicinityMap map;
    map.lat = lat->value();
    map.lon = lon->value();
    map.zoom = zoom->value();
    map.layer = layer->currentData().toString().toStdString();
    QString message;
    const bool fetch = askForMapTiles(map, true, &dialog);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auto picture = fetchVicinityPicture(map, &message, fetch);
    QApplication::restoreOverrideCursor();
    preview->setPicture(picture, doc::vicinitySiteOutline(modeler_.document()));
    preview->setMove(moveEast->value(), moveNorth->value());
    lookMessage->setText(picture ? tr("地図タイル：%1。敷地（赤）をつかんで動かすと、下の「位置を決める」で位置を直します").arg(message)
                                 : tr("地図タイルを出せません：%1").arg(message));
  });
  connect(preview, &VicinityMapPreview::moved, &dialog, [moveEast, moveNorth](double e, double n) {
    moveEast->setValue(e);
    moveNorth->setValue(n);
  });
  for (auto* spin : {moveEast, moveNorth})
    connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog,
            [preview, moveEast, moveNorth](double) { preview->setMove(moveEast->value(), moveNorth->value()); });
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("位置を決める"));
  auto* none = buttons->addButton(tr("付近見取図を作らない"), QDialogButtonBox::DestructiveRole);
  none->setObjectName(QStringLiteral("vicinityClear"));
  layout->addWidget(buttons);
  bool clear = false;
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(none, &QPushButton::clicked, &dialog, [&] {
    clear = true;
    dialog.accept();
  });
  if (dialog.exec() != QDialog::Accepted) return;
  if (clear) {
    if (report(modeler_.clearVicinityMap())) setStatus(tr("付近見取図を作らないようにしました（Ctrl+Z で戻せます）"));
  } else {
    std::vector<doc::VicinityMark> given;
    for (const QString& line : marks->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
      const QStringList parts = line.split(QRegularExpression(QStringLiteral("[,、，]")));
      bool okLat = false, okLon = false;
      if (parts.size() < 3) {
        reportError(tr("目標物は「名前, 緯度, 経度」（道路は「名前, 緯度, 経度, 緯度2, 経度2」）で書きます：%1").arg(line));
        return;
      }
      // A6-4: a road's name: the last four numbers are two points on the road.
      bool road = false;
      double la2 = 0, lo2 = 0;
      if (parts.size() >= 5) {
        bool a = false, b = false, c = false;
        la2 = parts.at(parts.size() - 2).trimmed().toDouble(&a);
        lo2 = parts.last().trimmed().toDouble(&b);
        parts.at(parts.size() - 4).trimmed().toDouble(&c);
        road = a && b && c;
      }
      const int numbers = road ? 4 : 2;
      const double la = parts.at(parts.size() - numbers).trimmed().toDouble(&okLat),
                   lo = parts.at(parts.size() - numbers + 1).trimmed().toDouble(&okLon);
      const QString name = parts.mid(0, parts.size() - numbers).join(QLatin1Char(',')).trimmed();
      if (!okLat || !okLon || name.isEmpty()) {
        reportError(tr("目標物は「名前, 緯度, 経度」（道路は「名前, 緯度, 経度, 緯度2, 経度2」）で書きます：%1").arg(line));
        return;
      }
      doc::VicinityMark mark{name.toStdString(), la, lo};
      mark.road = road;
      mark.lat2 = la2;
      mark.lon2 = lo2;
      given.push_back(mark);
    }
    // A6-4: the site moved on the map moves the position.
    doc::VicinityMap at;
    at.lat = lat->value();
    at.lon = lon->value();
    at.zoom = zoom->value();
    const bool move = std::abs(moveEast->value()) > 1e-9 || std::abs(moveNorth->value()) > 1e-9;
    if (move) at = doc::vicinityMoved(at, moveEast->value(), moveNorth->value());
    if (report(modeler_.setVicinityMap(at.lat, at.lon, zoom->value(), layer->currentData().toString().toStdString(), given)))
      setStatus(move ? tr("敷地を地図に合わせて、付近見取図の位置を北緯 %1・東経 %2 にしました（Ctrl+Z で戻せます）")
                           .arg(at.lat, 0, 'f', 6).arg(at.lon, 0, 'f', 6)
                     : tr("付近見取図の位置を決めました。図面一式を作る時に、聞いてから地図を取ります（Ctrl+Z で戻せます）"));
  }
  refreshPanels();
}

void MainWindow::showEquipmentDialog() {
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("equipmentDialog"));
  dialog.setWindowTitle(tr("設備の機器"));
  auto* layout = new QVBoxLayout(&dialog);
  auto* note = new QLabel(tr("機器表（断熱範囲図の紙）と、申請図の工程 9 に出ます。性能値はカタログの書き方のまま 1 行で。"
                             "基準値との照合・一次エネルギー消費量の計算はしていません。名前の無い行は入れません。"
                             "省エネ適判（性能基準）の機器表は、位置と制御方法も要ります（規則第3条 表（は））。"));
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* table = new QTableWidget(0, 8);
  table->setObjectName(QStringLiteral("equipmentTable"));
  // docs/lanes/energy3.md: 位置・制御方法 after the columns there were (their numbers stay).
  table->setHorizontalHeaderLabels({tr("種類"), tr("名前"), tr("型番"), tr("性能値"), tr("台数"), tr("資料"), tr("位置"), tr("制御方法")});
  if (QTableWidgetItem* h = table->horizontalHeaderItem(6))
    h->setToolTip(tr("置き場（例：LDK 壁付け、屋外 北側）。空なら平面図の機器の記号から"));
  if (QTableWidgetItem* h = table->horizontalHeaderItem(7))
    h->setToolTip(tr("例：リモコン（温度・時間）、人感センサー、24時間連続運転"));
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
  table->horizontalHeader()->setStretchLastSection(true);
  const auto addRow = [table](const doc::Modeler::EquipmentItem& e) {
    const int row = table->rowCount();
    table->insertRow(row);
    auto* kind = new QComboBox;
    for (const auto& [key, label] : doc::Modeler::equipmentKinds())
      kind->addItem(QString::fromStdString(label), QString::fromStdString(key));
    kind->setCurrentIndex(std::max(0, kind->findData(QString::fromStdString(e.kind))));
    table->setCellWidget(row, 0, kind);
    table->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(e.name)));
    table->setItem(row, 2, new QTableWidgetItem(QString::fromStdString(e.model)));
    table->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(e.value)));
    auto* count = new QSpinBox;
    count->setRange(1, 999);
    count->setValue(e.count);
    table->setCellWidget(row, 4, count);
    table->setItem(row, 5, new QTableWidgetItem(QString::fromStdString(e.source)));
    table->setItem(row, 6, new QTableWidgetItem(QString::fromStdString(e.location)));
    table->setItem(row, 7, new QTableWidgetItem(QString::fromStdString(e.control)));
  };
  for (const auto& e : doc::Modeler::equipmentOf(modeler_.document())) addRow(e);
  if (table->rowCount() == 0)  // the four kinds the energy documents ask for, to fill in
    for (const char* kind : {"heating_cooling", "ventilation", "hot_water", "lighting"}) {
      doc::Modeler::EquipmentItem e;
      e.kind = kind;
      addRow(e);
    }
  table->resizeColumnsToContents();
  // docs/246: the name, model and value columns wide enough to read (empty rows made them a few
  // pixels wide: the AI's look at the window found "ル..."); by the font, so it holds at 175 %.
  const int zenkaku = table->fontMetrics().horizontalAdvance(QChar(0x3042));
  const int least[] = {0, 12, 8, 12, 0, 0, 10, 10};
  for (int column : {1, 2, 3, 6, 7})
    table->setColumnWidth(column, std::max(table->columnWidth(column), least[column] * zenkaku));
  layout->addWidget(table);
  auto* rowButtons = new QHBoxLayout;
  auto* add = new QPushButton(tr("行を足す"));
  add->setObjectName(QStringLiteral("equipmentAddRow"));
  auto* remove = new QPushButton(tr("選んだ行を消す"));
  remove->setObjectName(QStringLiteral("equipmentRemoveRow"));
  rowButtons->addWidget(add);
  rowButtons->addWidget(remove);
  rowButtons->addStretch();
  layout->addLayout(rowButtons);
  connect(add, &QPushButton::clicked, table, [addRow] {
    doc::Modeler::EquipmentItem e;
    e.kind = "other";
    addRow(e);
  });
  connect(remove, &QPushButton::clicked, table, [table] {
    if (table->currentRow() >= 0) table->removeRow(table->currentRow());
  });
  // docs/lanes/energy5.md: the same equipment as the 一次エネ program's choices (for its calculation), one button away.
  auto* house = new QPushButton(tr("一次エネの設備（Web プログラムの選択肢）と計算…"));
  house->setObjectName(QStringLiteral("equipmentEnergyHouse"));
  house->setToolTip(tr("暖冷房・換気・給湯・照明・太陽光を、国の Web プログラム（住宅版）の選択肢で入れて、一次エネルギー消費量（BEI）を計算します"));
  connect(house, &QPushButton::clicked, &dialog, [this, &dialog] {
    dialog.reject();
    QTimer::singleShot(0, this, [this] { showEnergyHouseDialog(); });
  });
  layout->addWidget(house, 0, Qt::AlignLeft);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("設備の機器を決める"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  dialog.resize(std::max(980, 82 * zenkaku), 360);
  if (dialog.exec() != QDialog::Accepted) return;
  std::vector<doc::Modeler::EquipmentItem> items;
  const auto text = [table](int row, int column) {
    const auto* item = table->item(row, column);
    return item ? item->text().trimmed().toStdString() : std::string();
  };
  for (int row = 0; row < table->rowCount(); ++row) {
    doc::Modeler::EquipmentItem e;
    e.name = text(row, 1);
    if (e.name.empty()) continue;
    if (const auto* kind = qobject_cast<QComboBox*>(table->cellWidget(row, 0))) e.kind = kind->currentData().toString().toStdString();
    e.model = text(row, 2);
    e.value = text(row, 3);
    if (const auto* count = qobject_cast<QSpinBox*>(table->cellWidget(row, 4))) e.count = count->value();
    e.source = text(row, 5);
    e.location = text(row, 6);  // docs/lanes/energy3.md
    e.control = text(row, 7);
    items.push_back(std::move(e));
  }
  if (report(modeler_.setEquipment(items))) {
    const auto differs = doc::equipmentMismatches(modeler_.document());  // lane energyfix
    setStatus(differs.empty() ? tr("設備の機器を %1 つにしました（Ctrl+Z で戻せます）").arg(items.size())
                              : tr("設備の機器を入れましたが、要確認：%1").arg(QString::fromStdString(differs.front().text)));
  }
  refreshPanels();
}

// docs/215: one insulation for the selected walls, slabs and roofs (docs/210); the first one's as
// it is now. Material emptied: taken away.
void MainWindow::showInsulationDialog() {
  std::vector<doc::ObjectId> ids;
  for (const auto& id : selection_) {
    const doc::Object* o = modeler_.document().find(id);
    if (!o) continue;
    const auto kind = o->attributes.find("kind");
    if (kind != o->attributes.end() &&
        (kind->second == "wall" || kind->second == "slab" || kind->second == "roof" || kind->second == "ceiling" ||
         kind->second == "foundation_stem"))  // docs/236; docs/lanes/energy3.md: 基礎の立上り
      ids.push_back(id);
  }
  if (ids.empty()) {
    reportError(tr("断熱を入れる壁・床・屋根・天井・基礎の立上りを選びます"));
    return;
  }
  nlohmann::json now = nlohmann::json::object();
  if (const doc::Object* first = modeler_.document().find(ids.front()))
    if (const auto it = first->attributes.find("insulation"); it != first->attributes.end()) {
      now = nlohmann::json::parse(it->second, nullptr, false);
      if (!now.is_object()) now = nlohmann::json::object();
    }
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("insulationDialog"));
  dialog.setWindowTitle(tr("断熱（%1 個）").arg(ids.size()));
  auto* layout = new QVBoxLayout(&dialog);
  auto* note = new QLabel(tr("選んだ壁・床・屋根 %1 個に同じ断熱を入れます。材料を空にすると消します。"
                             "熱伝導率か熱抵抗のどちらかと、資料（カタログ・仕様書）を入れます。").arg(ids.size()));
  note->setWordWrap(true);
  layout->addWidget(note);
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* material = new QLineEdit(QString::fromStdString(now.value("material", std::string())));
  material->setObjectName(QStringLiteral("insulationMaterial"));
  material->setMaxLength(60);
  material->setPlaceholderText(tr("例：グラスウール 16K"));
  auto* thickness = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  thickness->setObjectName(QStringLiteral("insulationThickness"));
  thickness->setRange(0.0, 1000.0);
  thickness->setDecimals(1);
  thickness->setSuffix(QStringLiteral(" mm"));
  thickness->setValue(now.value("thickness_mm", 0.0));
  auto* conductivity = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  conductivity->setObjectName(QStringLiteral("insulationConductivity"));
  conductivity->setRange(0.0, 10.0);
  conductivity->setDecimals(3);
  conductivity->setSingleStep(0.001);
  conductivity->setSpecialValueText(tr("未入力"));
  conductivity->setSuffix(QStringLiteral(" W/(m·K)"));
  conductivity->setValue(now.value("conductivity", 0.0));
  auto* resistance = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  resistance->setObjectName(QStringLiteral("insulationResistance"));
  resistance->setRange(0.0, 100.0);
  resistance->setDecimals(2);
  resistance->setSpecialValueText(tr("未入力（厚さ÷熱伝導率）"));
  resistance->setSuffix(QStringLiteral(" m²·K/W"));
  resistance->setValue(now.value("resistance", 0.0));
  auto* placement = new QComboBox;
  placement->setObjectName(QStringLiteral("insulationPlacement"));
  placement->addItem(tr("未入力"), QString());
  placement->addItem(tr("充填"), QStringLiteral("fill"));
  placement->addItem(tr("外張り"), QStringLiteral("outside"));
  placement->addItem(tr("内張り"), QStringLiteral("inside"));
  placement->setCurrentIndex(std::max(0, placement->findData(QString::fromStdString(now.value("placement", std::string())))));
  auto* source = new QLineEdit(QString::fromStdString(now.value("source", std::string())));
  source->setObjectName(QStringLiteral("insulationSource"));
  source->setMaxLength(100);
  source->setPlaceholderText(tr("カタログ・仕様書など"));
  form->addRow(tr("材料"), material);
  form->addRow(tr("厚さ"), thickness);
  form->addRow(tr("熱伝導率 λ"), conductivity);
  form->addRow(tr("熱抵抗 R"), resistance);
  form->addRow(tr("入れ方"), placement);
  // docs/lanes/rooflayers.md (A3-4): a ceiling's insulation lies on the board (天井断熱) or on the 桁 (桁上断熱).
  bool ceilings = true;
  for (const auto& id : ids)
    if (const doc::Object* o = modeler_.document().find(id); !o || !o->attributes.count("kind") || o->attributes.at("kind") != "ceiling")
      ceilings = false;
  QComboBox* position = nullptr;
  if (ceilings) {
    position = new QComboBox;
    position->setObjectName(QStringLiteral("insulationPosition"));
    position->addItem(tr("天井の上（天井断熱）"), QStringLiteral("ceiling"));
    position->addItem(tr("桁の上（桁上断熱）"), QStringLiteral("beam_top"));
    position->setCurrentIndex(now.value("position", std::string()) == "beam_top" ? 1 : 0);
    position->setToolTip(tr("天井断熱：天井板の上に断熱材の層を置きます（告示266号の充填：天井面）。\n"
                            "桁上断熱：桁・梁の上の面材の上に断熱材の層を置きます（告示266号の外張断熱：小屋梁・軒桁の室外側）。入れ方は外張りになります"));
    connect(position, &QComboBox::activated, &dialog, [position, placement] {
      if (position->currentData().toString() == QStringLiteral("beam_top"))
        placement->setCurrentIndex(std::max(0, placement->findData(QStringLiteral("outside"))));
    });
    form->addRow(tr("位置"), position);
  }
  form->addRow(tr("資料"), source);
  // Lane energyext: floors and foundation stems: 外気に接する部分 / その他の部分 (告示第266号 1(2)ロ(イ)), for the 仕様基準's
  // values (設計内容説明書・断熱仕様表).
  bool floorsOrStems = true;
  for (const auto& id : ids)
    if (const doc::Object* o = modeler_.document().find(id);
        !o || !o->attributes.count("kind") || (o->attributes.at("kind") != "slab" && o->attributes.at("kind") != "foundation_stem"))
      floorsOrStems = false;
  QComboBox* exposure = nullptr;
  if (floorsOrStems) {
    std::string was;
    if (const doc::Object* first = modeler_.document().find(ids.front()))
      if (const auto it = first->attributes.find("insulation_exposure"); it != first->attributes.end()) was = it->second;
    exposure = new QComboBox;
    exposure->setObjectName(QStringLiteral("insulationExposure"));
    exposure->addItem(tr("未入力"), QString());
    exposure->addItem(tr("外気に接する部分"), QStringLiteral("outside_air"));
    exposure->addItem(tr("その他の部分"), QStringLiteral("other"));
    exposure->setCurrentIndex(std::max(0, exposure->findData(QString::fromStdString(was))));
    exposure->setToolTip(tr("省エネの仕様基準（告示第266号）の部位の分け方。\n"
                            "床：跳ね出し・ピロティの上など下が外気の床は「外気に接する部分」、床下に面する床は「その他の部分」。\n"
                            "基礎壁（土間床等の外周部分）：外気に面する基礎壁は「外気に接する部分」、それ以外は「その他の部分」。\n"
                            "外気に接する床のうち床面積の合計の 5％以下の部分は、その他の部分とみなせます（同告示 備考6）。"));
    form->addRow(tr("外気に接するか"), exposure);
  }
  // Lane blankwalk5: what 告示第266号 asks of this part with this way of putting it in, and what the numbers typed come to: one had
  // to put it in, go to stage 9 and come back to learn that it was short.
  auto* needed = new QLabel;
  needed->setObjectName(QStringLiteral("insulationNeeded"));
  needed->setWordWrap(true);
  layout->addWidget(needed);
  {
    std::vector<std::string> kinds;
    double layer = -1;
    for (const auto& id : ids)
      if (const doc::Object* o = modeler_.document().find(id)) {
        if (const std::string kind = o->attributes.at("kind"); std::find(kinds.begin(), kinds.end(), kind) == kinds.end()) kinds.push_back(kind);
        if (const double depth = doc::insulationLayerDepth(modeler_.document(), *o); depth > 0) layer = layer < 0 ? depth : std::min(layer, depth);
      }
    // Lane codereview21: floors the shape has over the outside air: with 「外気に接するか」 not chosen, the lower value is not enough to say
    // 「足ります」 (the table of stage 9 says 要確認 for them).
    bool overAir = false;
    if (std::find(kinds.begin(), kinds.end(), "slab") != kinds.end())
      for (const doc::EnvelopePart& p : doc::envelopeInputs(modeler_.document()).parts)
        overAir = overAir || (p.part == "floor" && p.adjacent == "outside" && std::find(ids.begin(), ids.end(), p.id) != ids.end());
    const auto tell = [this, needed, kinds, layer, thickness, conductivity, resistance, placement, exposure, overAir] {
      const double r = resistance->value() > 0 ? resistance->value() : conductivity->value() > 0 ? thickness->value() / 1000 / conductivity->value() : 0.0;
      QStringList lines;
      const bool spec = doc::envelopeRoute(modeler_.document()) == "spec" && doc::energyRegion(modeler_.document()) > 0;
      const std::map<std::string, QString> names = {{"wall", tr("壁")}, {"slab", tr("床")}, {"roof", tr("屋根")}, {"ceiling", tr("天井")}, {"foundation_stem", tr("基礎の立上り")}};
      for (const std::string& kind : kinds) {
        const std::string how = placement->currentData().toString().toStdString();
        const double need = doc::insulationNeeded(doc::energyRegion(modeler_.document()), kind, how, exposure && exposure->currentData().toString() == QStringLiteral("outside_air"));
        if (!spec) continue;
        if (how.empty()) lines << tr("%1：入れ方を選ぶと、仕様基準で要る熱抵抗 R が出ます。").arg(names.at(kind));
        else if (const double air = kind == "slab" && overAir && exposure && exposure->currentData().toString().isEmpty()
                                        ? doc::insulationNeeded(doc::energyRegion(modeler_.document()), kind, how, true) : -1;
                 need > 0 && air > 0 && r + 1e-9 >= need && r + 1e-9 < air)
          lines << tr("%1：下が外気の床なので、仕様基準（%2 地域）は R %3 以上。今の値は R=%4 で、届きません（床面積の 5％以下の部分なら R %5 以上）。上の「外気に接するか」を選びます。")
                       .arg(names.at(kind)).arg(doc::energyRegion(modeler_.document())).arg(air, 0, 'f', 1).arg(r, 0, 'f', 2).arg(need, 0, 'f', 1);
        else if (need > 0)
          lines << tr("%1：仕様基準（%2 地域）は R %3 以上%4").arg(names.at(kind)).arg(doc::energyRegion(modeler_.document())).arg(need, 0, 'f', 1)
                       .arg(r <= 0 ? QString() : r + 1e-9 >= need ? tr("。今の値は R=%1：足ります").arg(r, 0, 'f', 2) : tr("。今の値は R=%1：足りません").arg(r, 0, 'f', 2));
      }
      if (layer > 0 && placement->currentData().toString() == QStringLiteral("fill") && thickness->value() > layer + 0.5)
        lines << tr("入る層は %1 mm です：厚さ %2 mm は納まりません（薄くして λ の小さい材にするか、層を厚くします）。").arg(layer, 0, 'f', 0).arg(thickness->value(), 0, 'f', 0);
      needed->setText(lines.join(QLatin1Char('\n')));
      needed->setVisible(!lines.isEmpty());
    };
    for (NumberSpinBox* box : {thickness, conductivity, resistance}) connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, tell);
    connect(placement, &QComboBox::currentIndexChanged, &dialog, tell);
    if (exposure) connect(exposure, &QComboBox::currentIndexChanged, &dialog, tell);
    tell();
  }
  auto* why = new QLabel;
  why->setObjectName(QStringLiteral("insulationWhy"));
  why->setWordWrap(true);
  layout->addWidget(why);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("断熱を入れる"));
  layout->addWidget(buttons);
  // Lane trialwalk1: a material with no 資料 was refused after the window had closed, and all that was typed was gone.
  const auto canGo = [material, thickness, source, why, buttons] {
    QString lacking;
    if (!material->text().trimmed().isEmpty()) {
      if (thickness->value() <= 0) lacking = tr("厚さを入れると「断熱を入れる」を押せます");
      else if (source->text().trimmed().isEmpty()) lacking = tr("資料（カタログ・仕様書など）を書くと「断熱を入れる」を押せます");
    }
    why->setText(lacking);
    buttons->button(QDialogButtonBox::Ok)->setEnabled(lacking.isEmpty());
  };
  connect(material, &QLineEdit::textChanged, &dialog, canGo);
  connect(source, &QLineEdit::textChanged, &dialog, canGo);
  connect(thickness, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, canGo);
  canGo();
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  const std::string name = material->text().trimmed().toStdString();
  if (report(modeler_.setInsulation(ids, name, thickness->value(), conductivity->value(), resistance->value(),
                                    placement->currentData().toString().toStdString(), source->text().trimmed().toStdString(),
                                    position ? position->currentData().toString().toStdString() : std::string(),
                                    exposure ? std::optional<std::string>(exposure->currentData().toString().toStdString())
                                             : std::nullopt))) {
    const QString over = QString::fromStdString(doc::insulationDepthWarning(modeler_.document(), ids));  // lane energyfix
    setStatus(name.empty()     ? tr("%1 個の断熱を消しました").arg(ids.size())
              : !over.isEmpty() ? tr("断熱を入れましたが、要確認：%1").arg(over)
                                : tr("%1 個に断熱を入れました（Ctrl+Z で戻せます）").arg(ids.size()));
  }
  refreshPanels();
}

// docs/215: one opening's heat transmittance, glass and source (docs/210).
void MainWindow::chooseDevice(const std::string& kind, const std::string& note) {
  std::string given = note;
  if (kind == "cooking_appliance" && given.empty()) {
    bool ok = false;
    const QString text = QInputDialog::getText(this, tr("こんろ等"), tr("種別と発熱量（平面図の凡例に出ます）"), QLineEdit::Normal,
                                               tr("ガスこんろ 都市ガス 10.78kW"), &ok);
    if (!ok || text.trimmed().isEmpty()) return;
    given = text.trimmed().toStdString();
  }
  deviceTool_->setKind(kind, given);
  activateTool(ToolId::Device);
}

void MainWindow::showOpeningFireDialog(const doc::ObjectId& host, int index) {
  if (index < 1) return;
  const doc::OpeningSchedule schedule = doc::openingSchedule(modeler_.document());
  const doc::OpeningRow* row = nullptr;
  for (const auto& r : schedule.rows)
    if (r.host == host && static_cast<int>(r.index) == index) row = &r;
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("openingFireDialog"));
  dialog.setWindowTitle(tr("防火設備（開口 %1）").arg(index));
  auto* layout = new QVBoxLayout(&dialog);
  auto* explain = new QLabel(tr("延焼のおそれのある部分の開口などを防火設備にする時に入れます。製品の仕様と、認定番号（または従う告示）、"
                                "資料（カタログ・認定書）。要るかどうか・認定が正しいかは、ここでは判断しません。仕様を空にすると外します。"));
  explain->setWordWrap(true);
  layout->addWidget(explain);
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* spec = new QLineEdit(row ? QString::fromStdString(row->fireSpec) : QString());
  spec->setObjectName(QStringLiteral("openingFireSpec"));
  spec->setMaxLength(180);
  spec->setPlaceholderText(tr("例：アルミサッシ＋複層ガラス A12（網入厚6.8含）"));
  auto* certification = new QLineEdit(row ? QString::fromStdString(row->fireCertification) : QString());
  certification->setObjectName(QStringLiteral("openingFireCertification"));
  certification->setMaxLength(120);
  certification->setPlaceholderText(tr("認定番号、または従う告示"));
  auto* source = new QLineEdit(row ? QString::fromStdString(row->fireSource) : QString());
  source->setObjectName(QStringLiteral("openingFireSource"));
  source->setMaxLength(300);
  source->setPlaceholderText(tr("カタログ・認定書など（仕様を入れた時は必須）"));
  form->addRow(tr("仕様"), spec);
  form->addRow(tr("認定番号・告示"), certification);
  form->addRow(tr("資料"), source);
  auto* message = new QLabel;
  message->setObjectName(QStringLiteral("openingFireMessage"));
  message->setWordWrap(true);
  layout->addWidget(message);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("防火設備にする"));
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
    const Status s = modeler_.setOpeningFireEquipment(host, {static_cast<std::size_t>(index)}, spec->text().trimmed().toStdString(),
                                                      certification->text().trimmed().toStdString(),
                                                      source->text().trimmed().toStdString());
    if (!s) {
      message->setText(userMessage(QString::fromStdString(s.message())));
      return;
    }
    dialog.accept();
  });
  if (dialog.exec() != QDialog::Accepted) return;
  setStatus(spec->text().trimmed().isEmpty() ? tr("開口 %1 の防火設備を外しました（Ctrl+Z で戻せます）").arg(index)
                                             : tr("開口 %1 を防火設備にしました（Ctrl+Z で戻せます）").arg(index));
  refreshPanels();
}

void MainWindow::showOpeningPerformanceDialog(const doc::ObjectId& host, int index) {
  if (index < 1) return;
  const doc::OpeningRow* row = nullptr;
  const doc::OpeningSchedule schedule = doc::openingSchedule(modeler_.document());
  for (const auto& r : schedule.rows)
    if (r.host == host && static_cast<int>(r.index) == index) row = &r;
  QDialog dialog(this);
  dialog.setObjectName(QStringLiteral("openingPerformanceDialog"));
  dialog.setWindowTitle(row && !row->mark.empty() ? tr("建具の性能（%1・%2）").arg(QString::fromStdString(row->mark), QString::fromStdString(row->hostName))
                                                  : tr("建具の性能（開口 %1）").arg(index));
  auto* layout = new QVBoxLayout(&dialog);
  // Lane blankwalk5: which opening it is, and what the 仕様基準 asks of it.
  if (row) {
    QString words = tr("%1　幅 %2 × 高さ %3　%4").arg(QString::fromStdString(row->mark)).arg(row->width, 0, 'f', 0).arg(row->height, 0, 'f', 0)
                        .arg(QString::fromStdString(row->fitting.empty() ? std::string("建具の種類 未入力") : row->fitting));
    if (doc::envelopeRoute(modeler_.document()) == "spec")
      for (const auto& line : doc::openingSpecificationTable(modeler_.document()).rows)
        if (line.size() >= 8 && line[1] == row->mark && !row->mark.empty()) {
          words += tr("\n仕様基準で要る値：%1").arg(QString::fromStdString(line[6]));
          break;
        }
    auto* which = new QLabel(words);
    which->setObjectName(QStringLiteral("openingPerformanceWhich"));
    which->setWordWrap(true);
    layout->addWidget(which);
  }
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* u = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  u->setObjectName(QStringLiteral("openingUValue"));
  u->setRange(0.0, 10.0);  // lane lawsafe1 E9: 0 is 未入力, the smallest value 0.01
  u->setDecimals(2);
  u->setSingleStep(0.01);
  u->setSpecialValueText(tr("未入力（消す）"));
  u->setSuffix(QStringLiteral(" W/(m²·K)"));
  u->setValue(row && row->uValue > 0 ? row->uValue : 0.0);
  auto* eta = new NumberSpinBox(NumberSpinBox::Kind::Plain);  // docs/227
  eta->setObjectName(QStringLiteral("openingSolarGain"));
  eta->setRange(0.0, 1.0);
  eta->setDecimals(2);
  eta->setSingleStep(0.01);
  eta->setSpecialValueText(tr("未入力"));
  eta->setValue(row && row->solarGain > 0 ? row->solarGain : 0.0);
  auto* glass = new QLineEdit(row ? QString::fromStdString(row->glass) : QString());
  glass->setObjectName(QStringLiteral("openingGlass"));
  glass->setMaxLength(60);
  glass->setPlaceholderText(tr("例：Low-E 複層ガラス"));
  auto* source = new QLineEdit(row ? QString::fromStdString(row->performanceSource) : QString());
  source->setObjectName(QStringLiteral("openingPerformanceSource"));
  source->setMaxLength(100);
  source->setPlaceholderText(tr("カタログ・性能表示など"));
  // docs/396 (A3-3): the other ways of the solar shading (告示第266号 1(3)ロ): the glass's η and 付属部材.
  auto* glassEta = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  glassEta->setObjectName(QStringLiteral("openingGlassSolarGain"));
  glassEta->setRange(0.0, 1.0);
  glassEta->setDecimals(2);
  glassEta->setSingleStep(0.01);
  glassEta->setSpecialValueText(tr("未入力"));
  glassEta->setValue(row && row->glassSolarGain > 0 ? row->glassSolarGain : 0.0);
  glassEta->setToolTip(tr("ガラスの日射熱取得率（JIS R 3106）。5〜7 地域 0.73 以下・8 地域 0.66 以下で日射遮蔽を満たす"));
  auto* shading = new QComboBox;
  shading->setObjectName(QStringLiteral("openingShading"));
  shading->addItem(tr("なし"), QString());
  shading->addItem(tr("紙障子"), QStringLiteral("shoji"));
  shading->addItem(tr("外付けブラインド"), QStringLiteral("blind"));
  shading->addItem(tr("その他（同等以上で開口部に建築的に取り付ける物）"), QStringLiteral("other"));
  shading->setCurrentIndex(std::max(0, shading->findData(row ? QString::fromStdString(row->shading) : QString())));
  form->addRow(tr("熱貫流率 U"), u);
  form->addRow(tr("日射熱取得率 η"), eta);
  form->addRow(tr("ガラスの η"), glassEta);
  form->addRow(tr("付属部材"), shading);
  // docs/lanes/energy1.md (A3-2 段1): 枠の種類 for the envelope's input table (ηd from the glass's η: 建研 第三章第四節 付録C).
  auto* frame = new QComboBox;
  frame->setObjectName(QStringLiteral("openingFrame"));
  frame->addItem(tr("未入力"), QString());
  for (const auto& c : doc::envelopeFrameChoices()) frame->addItem(QString::fromUtf8(c.label), QString::fromLatin1(c.code));
  const QString frameBefore =
      row ? QString::fromStdString(doc::envelopeFrameOf(modeler_.document(), host, row->openingId)) : QString();
  frame->setCurrentIndex(std::max(0, frame->findData(frameBefore)));
  frame->setEnabled(row != nullptr);
  frame->setToolTip(tr("窓の枠の種類。ガラスの日射熱取得率から開口部の η を出す時に要ります（外皮の入力表に出ます）"));
  form->addRow(tr("枠の種類"), frame);
  // A3-3 (docs/lanes/energy2.md): ひさし、軒等 is read from the model, not given: what it finds over this opening.
  {
    QString found = tr("（外壁の窓だけ）");
    for (const doc::OverhangCheck& c : doc::overhangChecks(modeler_.document()))
      if (c.host == host && static_cast<int>(c.index) == index) {
        found = QString::fromStdString(doc::overhangText(c));
        if (!c.over.empty() && c.verdict != "none") found += tr("：%1").arg(QString::fromStdString(c.over));
        if (!c.problem.empty()) found += tr("（%1）").arg(QString::fromStdString(c.problem));
      }
    auto* eave = new QLabel(found);
    eave->setObjectName(QStringLiteral("openingOverhang"));
    eave->setWordWrap(true);
    eave->setToolTip(tr("告示第266号 1(3)ロ ニ：外壁からの出 D が、その下端から開口部の下端までの高さ H の 0.3 倍以上の"
                        "ひさし・軒等。モデルの屋根の軒・庇・バルコニーなどから、窓の幅の両端・1/4・中央で測ります。"
                        "庇を足す・軒の出を変えると変わります"));
    form->addRow(tr("ひさし・軒等（形から）"), eave);
  }
  form->addRow(tr("ガラス"), glass);
  form->addRow(tr("資料"), source);
  // Lane mcpaudit2 (set_opening_smoke): the part that opens for 排煙, which 「未判定」 rows ask for and only MCP could give.
  auto* smoke = new NumberSpinBox(NumberSpinBox::Kind::Plain);
  smoke->setObjectName(QStringLiteral("openingSmokeRatio"));
  smoke->setRange(-0.05, 1.0);
  smoke->setDecimals(2);
  smoke->setSingleStep(0.05);
  smoke->setSpecialValueText(tr("未入力"));
  const double smokeBefore = row && row->smokeRatio >= 0 ? row->smokeRatio : -0.05;
  smoke->setValue(smokeBefore);
  smoke->setToolTip(tr("天井の近くの帯に入る開口の面積のうち、実際に開く割合（0〜1、令第116条の2）。すべり出し窓などは、メーカーの開く角度から読みます。\n"
                       "引違い・片引き・開き戸・FIX は、入れなくても形から数えます"));
  auto* smokeBasis = new QLineEdit(row ? QString::fromStdString(row->smokeBasis) : QString());
  smokeBasis->setObjectName(QStringLiteral("openingSmokeBasis"));
  smokeBasis->setMaxLength(200);
  smokeBasis->setPlaceholderText(tr("例：カタログの開く角度 45°、面積×角度/90"));
  form->addRow(tr("排煙で開く割合"), smoke);
  form->addRow(tr("その根拠"), smokeBasis);
  // Lane uxwalk1: a house has fifteen windows of one series: the others with nothing given take the same at one time
  // (off until ticked; windows with windows, doors with doors; what was given stays).
  std::vector<const doc::OpeningRow*> others;
  if (row && !row->inner)
    for (const auto& r : schedule.rows)
      if (&r != row && !r.inner && r.kind == row->kind && r.uValue < 0) others.push_back(&r);
  auto* alsoOthers = new QCheckBox(tr("まだ値の無い、ほかの外部の%1 %2 か所にも同じ値を入れる")
                                       .arg(row && row->kind == "door" ? tr("ドア") : tr("窓")).arg(others.size()));
  alsoOthers->setObjectName(QStringLiteral("openingPerformanceOthers"));
  alsoOthers->setToolTip(tr("熱貫流率を入れ終えた開口は変えません。取り消しは Ctrl+Z 1 回です"));
  alsoOthers->setVisible(!others.empty() && row->kind != "opening");
  layout->addWidget(alsoOthers);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("性能を入れる"));
  layout->addWidget(buttons);
  // Lane uxwalk1: a U value with no 資料 was refused after the window had closed, and all that was typed was gone.
  // Lane mcpaudit2: 未入力 is 0, not below it: the frame alone could not be given. Without a U the η's and 付属部材 are not
  // kept (Modeler::setOpeningPerformance), so they ask for it instead of going without a word.
  const auto canGo = [u, eta, glassEta, shading, source, smoke, smokeBasis, buttons] {
    const bool rest = eta->value() > 0 || glassEta->value() > 0 || shading->currentIndex() > 0;
    const bool smokeReady = smoke->value() < 0 || !smokeBasis->text().trimmed().isEmpty();
    const bool ready = smokeReady && (u->value() <= 0 ? !rest : !source->text().trimmed().isEmpty());
    buttons->button(QDialogButtonBox::Ok)->setEnabled(ready);
    buttons->button(QDialogButtonBox::Ok)->setToolTip(ready ? QString()
                                                      : !smokeReady ? tr("排煙で開く割合の根拠も書くと押せます")
                                                      : u->value() <= 0 ? tr("η・付属部材は熱貫流率 U と一緒に残します。U と資料も入れると押せます")
                                                                        : tr("資料（カタログなど）を書くと押せます"));
  };
  connect(smokeBasis, &QLineEdit::textChanged, &dialog, canGo);
  for (auto* box : {eta, glassEta, smoke}) connect(box, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, canGo);
  connect(shading, qOverload<int>(&QComboBox::currentIndexChanged), &dialog, canGo);
  connect(u, qOverload<double>(&QDoubleSpinBox::valueChanged), &dialog, canGo);
  connect(source, &QLineEdit::textChanged, &dialog, canGo);
  canGo();
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  if (dialog.exec() != QDialog::Accepted) return;
  const double value = u->value() <= 0 ? -1.0 : u->value();
  const auto writeSmoke = [&] {  // this opening's alone (the others open as they do)
    const QString basis = smokeBasis->text().trimmed();
    if (std::abs(smoke->value() - smokeBefore) < 1e-9 && (smoke->value() < 0 || basis == QString::fromStdString(row ? row->smokeBasis : std::string())))
      return Status::success();
    return modeler_.setOpeningSmoke(host, {static_cast<std::size_t>(index)}, smoke->value() < 0 ? -1.0 : smoke->value(), smoke->value() < 0 ? std::string() : basis.toStdString());
  };
  if (alsoOthers->isVisibleTo(&dialog) && alsoOthers->isChecked() && value >= 0) {
    std::map<doc::ObjectId, std::vector<std::size_t>> at{{host, {static_cast<std::size_t>(index)}}};
    for (const auto* r : others) at[r->host].push_back(r->index);
    std::vector<doc::EnvelopeEdit> frames;
    // Lane codereview4: the frame of the opening itself as it is chosen (「未入力」 too); the others' only where none is given.
    const std::string chosenFrame = frame->currentData().toString().toStdString();
    for (const auto& [wall, indices] : at)
      for (const std::size_t i : indices) {
        const bool itself = wall == host && static_cast<int>(i) == index;
        if (itself ? frame->currentData().toString() == frameBefore
                   : chosenFrame.empty() || std::any_of(others.begin(), others.end(), [&](const doc::OpeningRow* r) {
                       return r->host == wall && r->index == i && !doc::envelopeFrameOf(modeler_.document(), wall, r->openingId).empty();
                     }))
          continue;
        doc::EnvelopeEdit edit;
        edit.id = wall;
        edit.index = i;
        edit.frame = chosenFrame;
        frames.push_back(std::move(edit));
      }
    modeler_.history().beginGroup("Opening Performance");
    Status done = Status::success();
    for (const auto& [wall, indices] : at) {
      done = modeler_.setOpeningPerformance(wall, indices, value, glass->text().trimmed().toStdString(), source->text().trimmed().toStdString(),
                                            eta->value() <= 0 ? -1.0 : eta->value(), glassEta->value() <= 0 ? -1.0 : glassEta->value(),
                                            shading->currentData().toString().toStdString());
      if (!done) break;
    }
    if (done && !frames.empty()) done = doc::setEnvelopeInputs(modeler_, frames);
    if (done) done = writeSmoke();
    if (done) modeler_.history().endGroup();
    else modeler_.history().abortGroup();
    if (report(done)) setStatus(tr("開口 %1 か所の性能を決めました（Ctrl+Z で戻せます）").arg(others.size() + 1));
    refreshPanels();
    return;
  }
  UndoStep step(modeler_, "Opening Performance");  // lane mcpaudit2: with the frame, one Ctrl+Z; refused, neither is written
  if (!report(modeler_.setOpeningPerformance(host, {static_cast<std::size_t>(index)}, value, glass->text().trimmed().toStdString(),
                                             source->text().trimmed().toStdString(), eta->value() <= 0 ? -1.0 : eta->value(),
                                             glassEta->value() <= 0 ? -1.0 : glassEta->value(),
                                             shading->currentData().toString().toStdString())))
    return;
  if (row && frame->currentData().toString() != frameBefore) {  // docs/lanes/energy1.md
    doc::EnvelopeEdit edit;
    edit.id = host;
    edit.index = static_cast<std::size_t>(index);
    edit.frame = frame->currentData().toString().toStdString();
    if (!report(doc::setEnvelopeInputs(modeler_, {edit}))) return;
  }
  if (!report(writeSmoke())) return;
  step.keep();
  setStatus(value < 0 && frame->currentIndex() == 0 && smoke->value() < 0 ? tr("開口 %1 の性能を消しました（Ctrl+Z で戻せます）").arg(index)
                    : tr("開口 %1 の性能を決めました（Ctrl+Z で戻せます）").arg(index));
  refreshPanels();
}

void MainWindow::showSheetLayoutDialog(int arrangement, const std::string& purpose) {  // lane f6 (docs/428 F6); lane drawhub: 図面一式
  noteActivity(QStringLiteral("sheet layout dialog"));
  QString tilesMessage;
  const auto map = doc::vicinityMapOf(modeler_.document());
  const bool fetch = map && !doc::structureBookPurpose(purpose) && askForMapTiles(*map, false);
  if (fetch) {
    setTransientStatus(tr("付近見取図の地図タイルを国土地理院から取っています..."), 20000);  // lane persona1b (U-13)
    QApplication::processEvents();
  }
  doc::DrawingSetSpec spec = drawingSetSpecFor(modeler_.document(), false, &tilesMessage, fetch, purpose);
  // Lane drawhub: what is written from here is what saveDrawingSet writes (the height study's evidence too).
  if (combinedHeightDraft_ && combinedHeightDraft_->sequence == modeler_.document().sequence() && combinedHeightDraft_->evidence)
    spec.heightEvidence = &*combinedHeightDraft_->evidence;
  if (combinedHeightDraft_ && combinedHeightDraft_->sequence == modeler_.document().sequence()) {
    spec.roadSlant = doc::roadSlantOf(combinedHeightDraft_->study);  // docs/317
    spec.heightStudy = combinedHeightDraft_->study;                  // docs/319
  }
  SheetLayoutDialog dialog(modeler_, spec, this);
  DrawingSetHub hub;
  hub.sheetScales = [this] { showSheetScaleDialog(); };
  hub.sections = [this] { showSectionDrawingsDialog(); };
  hub.pen = [this] { showDrawingPenDialog(); };
  hub.detail = [this] { showDetailDrawingsDialog(); };
  hub.specInputs = [this] { showSpecInputsDialog(); };
  hub.finishMaterials = [this] { showFinishMaterialsDialog(); };
  hub.standardSpecs = [this] { showStandardSpecsDialog(); };  // lane stdspec1
  hub.singleDrawing = [this] { showDrawingDialog(); };
  hub.sitePlan = [this] { showSitePlanPreview(); };
  hub.areaEvidence = [this] { showAreaEvidence(); };
  dialog.setHub(std::move(hub));
  dialog.setArrangement(arrangement);
  dialog.resize(1440, 900);
  dialog.exec();
  refreshPanels();
}

void MainWindow::showDrawingDialog() {
  noteActivity(QStringLiteral("drawing dialog"));
  DrawingDialog dialog(modeler_.document(), this);
  dialog.setLabelMover([this](const std::string& key, std::optional<std::pair<double, double>> offset) {
    return modeler_.setLabelPlacement(key, offset);  // docs/365
  });
  connectDrawingSettings(dialog);  // lane layout
  dialog.resize(1100, 720);
  dialog.exec();
}
}  // namespace sbr::app

namespace sbr::app {
QStringList MainWindow::recentFiles() const {
  QStringList out;
  for (const QString& p : QSettings().value("file/recent").toStringList()) {
    if (QFileInfo::exists(p)) out << p;
  }
  return out;
}

void MainWindow::rememberRecentFile(const QString& path) {
  QStringList list = QSettings().value("file/recent").toStringList();
  const QString absolute = QFileInfo(path).absoluteFilePath();
  list.removeAll(absolute);
  list.prepend(absolute);
  while (list.size() > 10) list.removeLast();
  QSettings().setValue("file/recent", list);
}

void MainWindow::fillRecentFilesMenu(QMenu* menu) {
  menu->clear();
  const QStringList files = recentFiles();
  if (files.isEmpty()) {
    menu->addAction(tr("（まだありません）"))->setEnabled(false);
    return;
  }
  int n = 1;
  for (const QString& p : files) {
    // Lane persona1b (U-21): two files of one name say which folder each is in.
    int same = 0;
    for (const QString& q : files) same += QFileInfo(q).fileName() == QFileInfo(p).fileName() ? 1 : 0;
    const QString shown = same > 1 ? tr("%1（%2）").arg(QFileInfo(p).fileName(), QDir::toNativeSeparators(QFileInfo(p).absolutePath()))
                                   : QFileInfo(p).fileName();
    const QString label = QStringLiteral("&%1 %2").arg(n % 10).arg(shown);
    QAction* a = menu->addAction(label, this, [this, p] {
      if (maybeSave()) openFile(p, true);
    });
    a->setToolTip(QDir::toNativeSeparators(p));
    a->setStatusTip(QDir::toNativeSeparators(p));
    ++n;
  }
  menu->addSeparator();
  menu->addAction(tr("一覧を消去"), this, [] { QSettings().remove("file/recent"); });
}
}  // namespace sbr::app

namespace sbr::app {
bool MainWindow::importJwwFile(const QString& path) {
  geom::JwwImportOptions options;
  geom::JwwImportReport report;
  {
    // Look first: nothing is added when the import is not wanted.
    options.allowPartial = true;
    auto inspected = geom::readJww(utf8(path), options, &report);
    if (!inspected) { reportError(QString::fromStdString(inspected.error())); return false; }
  }
  if (report.incomplete() || report.imported > 1000) {
    static const std::map<std::string, const char*> names{
        {"text", "文字"}, {"points", "点"}, {"solid fills", "塗りつぶし（ソリッド）"},
        {"dimension values", "寸法値の文字"}, {"blocks without a definition", "定義のないブロック"},
        {"invalid curves", "形が壊れた線"}};
    QStringList omitted;
    for (const auto& [type, count] : report.omitted) {
      const auto n = names.find(type);
      omitted << tr("%1: %2 個").arg(n == names.end() ? QString::fromStdString(type) : tr(n->second)).arg(count);
    }
    QMessageBox confirm(QMessageBox::Question, tr("Jw_cad 図面の取り込み"),
        tr("読み込める線・円弧: %1 本（実寸 mm、レイヤはタグ）\n%2\n取り込みますか？")
            .arg(report.imported).arg(omitted.empty() ? QString() :
                tr("次の要素は読み込みません。\n%1\n").arg(omitted.join('\n'))),
        QMessageBox::Yes | QMessageBox::No, this);
    confirm.setDefaultButton(QMessageBox::Yes);
    auto* grouped = new QCheckBox(tr("レイヤごとにまとめる（大きな図面向け・線の形状は保持）"), &confirm);
    grouped->setChecked(report.imported > 1000);
    confirm.setCheckBox(grouped);
    if (confirm.exec() != QMessageBox::Yes) return false;
    options.groupByLayer = grouped->isChecked();
  }
  auto ids = modeler_.importJww(utf8(path), options, &report);
  if (!ids) { reportError(QString::fromStdString(ids.error())); return false; }
  setSelection(*ids);
  viewport_->syncNow();
  viewport_->setStandardView(Viewport::StandardView::Top);
  viewport_->fitAll();
  setStatus(tr("Jw_cad 図面を取り込みました: %1 本 → %2 オブジェクト（実寸 mm、レイヤはタグ）")
                .arg(report.imported).arg(ids->size()));
  return true;
}

// Lane smallfix8 (docs/444 見た目の小さな直し): an opening left without a fitting, decided to have none (建具なし).
void MainWindow::connectOpeningNoFitting() {
  connect(panel_, &PropertiesPanel::openingNoFittingEdited, this, [this](const doc::ObjectId& id, int index, bool noFitting) {
    QTimer::singleShot(0, this, [this, id, index, noFitting] {
      if (index < 1) return;
      const Status s = modeler_.setOpeningNoFitting(id, {static_cast<std::size_t>(index)}, noFitting);
      if (!s) reportError(tr("建具なしを変えられません: %1").arg(userMessage(QString::fromStdString(s.message()))));
      else setStatus(noFitting ? tr("開口 %1 を建具なしと決めました（申請図の工程 3 の要確認から外れます。Ctrl+Z で戻せます）").arg(index)
                               : tr("開口 %1 の建具なしの印を外しました").arg(index));
      refreshPanels();
    });
  });
}

}  // namespace sbr::app
