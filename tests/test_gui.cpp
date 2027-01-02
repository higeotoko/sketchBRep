#include "GuiWindow.h"
#include "TakeOffDialog.h"
#include "WallQuantityDialog.h"
#include "WallBaysDialog.h"
#include <QDateTime>
#include <QTextBrowser>
#include "FoundationSupportsDialog.h"
#include "sbr/ConstructionQuantity.h"
#include <QPainter>
#include "FrameCheckPanel.h"
// Phase 1 acceptance test driving the real main window with synthetic input:
// draw a rectangle, push/pull it 3000 mm, save, reopen and re-edit.

#include <algorithm>
#include <cmath>

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRep_Tool.hxx>
#include <GProp_GProps.hxx>
#include <QWheelEvent>

#include <set>

#include <BRepGProp.hxx>
#include <TopExp.hxx>
#include <TopoDS_Vertex.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <gp_Lin.hxx>

#include <QApplication>
#include <QClipboard>
#include <QThread>
#include <QColorDialog>
#include <QComboBox>
#include <QSlider>
#include <QMenu>
#include <QMenuBar>
#include <QProgressBar>
#include <QMessageBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>

#include <nlohmann/json.hpp>
#include <QImage>
#include <QSettings>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QTabBar>
#include <QTemporaryDir>
#include <QFileDialog>
#include <QStandardPaths>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QAction>
#include <QDockWidget>
#include <QTreeWidget>
#include <QToolButton>
#include <QToolBar>
#include <QGroupBox>
#include <QScrollArea>
#include <QLocalSocket>
#include <QMouseEvent>
#include <QScreen>
#include <QVariantAnimation>
#include <QtTest/QtTest>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>

#include "AiBridge.h"
#include "GuiGroups.h"
#include "CrashLog.h"
#include "sbr/geom/Sun.h"
#include "SunDialog.h"
#include "HelpWindow.h"
#include <QPlainTextEdit>
#include <QPrinter>
#include <QScopeGuard>
#include <V3d_Light.hxx>
#include <QTextBrowser>
#include "McpHttpServer.h"
#include "ProgressDialog.h"
#include "WheelZoom.h"
#include "ToolPalette.h"
#include "DrawingExport.h"
#include "PermitForms.h"
#include <QDataStream>
#include <QXmlStreamReader>
#include "MainWindow.h"
#include "VicinityMapFetcher.h"
#include "MaterialEditor.h"
#include "MaterialsPanel.h"
#include "PropertiesPanel.h"
#include "sbr/geom/FaceRef.h"
#include "Viewport.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/OtherLaws.h"  // lane otherlaw1
#include "sbr/doc/GroundLevel.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFence.h"  // docs/lanes/fence.md
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/ChangeSummary.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/Validation.h"

using namespace sbr;
using namespace sbr::app;

namespace {

void send(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button,
          Qt::MouseButtons buttons, Qt::KeyboardModifiers mods = Qt::NoModifier) {
  QMouseEvent event(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, mods);
  QApplication::sendEvent(w, &event);
}

// Where a point of the model is in a picture of the view: in the screen's pixels, not in the widget's (docs/lanes/dpi175.md).
QPoint inPicture(const Viewport* vp, const gp_Pnt& p) {
  const auto at = vp->project(p);
  const double ratio = vp->devicePixelRatioF();
  return QPoint(qRound(at.x * ratio), qRound(at.y * ratio));
}

void move(QWidget* w, const QPoint& pos) {
  send(w, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
}

void click(QWidget* w, const QPoint& pos) {
  move(w, pos);
  send(w, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
}

void wheelAt(QWidget* w, const QPoint& pos, const QPoint& angle, const QPoint& pixel = QPoint(),
             Qt::ScrollPhase phase = Qt::NoScrollPhase) {
  QWheelEvent event(QPointF(pos), QPointF(w->mapToGlobal(pos)), pixel, angle, Qt::NoButton, Qt::NoModifier, phase,
                    false);
  QApplication::sendEvent(w, &event);
}

double gap(const doc::CameraState& a, const doc::CameraState& b) {
  double d = 0;
  for (int i = 0; i < 3; ++i) d = std::max({d, std::abs(a.eye[i] - b.eye[i]), std::abs(a.target[i] - b.target[i])});
  return std::max(d, std::abs(a.scale - b.scale));
}

void type(QWidget* w, const QString& text) {
  QTest::keyClicks(w, text);
  QTest::keyClick(w, Qt::Key_Return);
  QTest::qWait(50);
}

// Returns an empty string when the bounds match.
QString boxMismatch(const TopoDS_Shape& s, double x, double y, double z) {
  const Bnd_Box b = geom::exactBounds(s);
  if (b.IsVoid()) return QStringLiteral("empty shape");
  const double tol = 1e-6;
  const gp_Pnt mn = b.CornerMin();
  const gp_Pnt mx = b.CornerMax();
  if (std::abs(mn.X()) > tol || std::abs(mn.Y()) > tol || std::abs(mn.Z()) > tol ||
      std::abs(mx.X() - x) > tol || std::abs(mx.Y() - y) > tol || std::abs(mx.Z() - z) > tol) {
    return QStringLiteral("bounds (%1 %2 %3)-(%4 %5 %6), expected (0 0 0)-(%7 %8 %9)")
        .arg(mn.X()).arg(mn.Y()).arg(mn.Z()).arg(mx.X()).arg(mx.Y()).arg(mx.Z())
        .arg(x).arg(y).arg(z);
  }
  return {};
}

#define EXPECT_BOX(shape, x, y, z)                                     \
  do {                                                                 \
    const QString mismatch = boxMismatch((shape), (x), (y), (z));      \
    QVERIFY2(mismatch.isEmpty(), qPrintable(mismatch));                \
  } while (false)

}  // namespace

class GuiPhase1 : public QObject {
  Q_OBJECT
 private slots:
  void initTestCase() {
    // Keep app settings (e.g. AI access) out of the user's real configuration.
    QStandardPaths::setTestModeEnabled(true);
    // On Windows, settings without an organisation name are neither read
    // nor written (the app sets it in main): the tests' own name.
    QCoreApplication::setOrganizationName(
        qEnvironmentVariable("SBR_GUI_TEST_ORGANIZATION", QStringLiteral("SketchBRepTests")));
    QSettings().clear();
  }
  void drawPushPullSaveReopen();
  void lineToolClosesLoopIntoFace();
  void moveCopyAndArray();
  void copySelectedEdgeArrays();
  void copyOntoEdgeThenDivideKeepsSolid();
  void lineAcrossStripsInAGroupDividesEach();
  void typedLengthSplitsOrClosesSafely();
  void middleLeftPanAddsNoPoint();
  void rectangleOneSideSignsAndReentry();
  void cutCopyAndMoveCopyTakeOnlyPickedElements();
  void rotateByTypedAngle();
  void polarArrayFullCircleAndCtrlMidMove();
  void offsetToolInwards();
  void groupIsSelectedAsAWhole();
  void curveToolOpenAndClosed();
  void selectFacesEdgesAndWholeObject();
  void hoverDoesNotHighlightAndEdgeSelectionStays();
  void pushPullDoesNotSelectWholeObject();
  void eachToolHasItsCursor();
  void revolveToolAndTypedAngle();
  void pushPullDoubleClickRepeatsDistance();
  void orbitKeepsPointUnderCursorFixed();
  void drawOnWallAndPushInCutsOpening();
  void tapeMeasureReadsDistance();
  void tapeMeasurePullsGuideOffEdge();
  void protractorPlacesAngledGuide();
  void gridLinesSnapAtCrossings();
  void copyPasteFollowsCursor();
  void polygonToolSidesAndRadius();
  void exportImageWritesPng();
  void typedUnitsDoNotTriggerShortcuts();
  void scaleToolFactorAndLength();
  void scaleGripsStretchEachDirection();
  void scaleGripsOnComponentsAndGroups();
  void rectangleStandsUpLikeSketchUp();
  void topEdgesCopiedDownDivideTheSides();
  void boxSelectionTakesFacesAndEdges();
  void followMeReportedSetup();
  void ux01MixedSelectionKeepsPartsAndWholes();
  void ux07CtrlAddsCtrlShiftRemoves();
  void ux04BoxOverBlankSelectsNothing();
  void ux02ScalePartsRefused();
  void ux05ScaleInvalidPlaceDoesNotCommit();
  void ux09ScaleCommasKeepTheirAxes();
  void ux03MoveInsideGroupTakesItsChild();
  void ux06SameNegativeValueTwiceSameResult();
  void ux08RotateArrowsSetThePlane();
  void ux10RotateCopyPreviewShowsTheParts();
  void followMeTracedFromTheProfile();
  void move05FaceMovesSideways();
  void state03SaveWhileDrawingKeepsTheLastState();
  void look06HiddenIsNotSnappedOrPicked();
  void look06SectionAndXRayRules();
  void measureResizesTheModel();
  void rotatedRectangleTool();
  void arcCarriesOnTangent();
  void lockedObjectsSelectableNotEditable();
  void groupEditShowsDottedBox();
  void snapTipNamesTheAdoptedPoint();
  void aiReadsKeepDrawingInProgress();
  void siteNorthFromTwoPlanPoints();
  void sitePlanFromASelectedBoundary();
  void cornerSiteRoadAndDrainageOnTheScreen();  // docs/369
  void siteFenceFromSelectedLine();  // docs/lanes/fence.md
  void fenceToolDrawsOnTheSite();    // lane smallfix6
  void openingToolTellsTheFrameBeforePlacing();  // lane smallfix6
  void openingToolForetellsColumnsFromTheGrid();  // lane gridframe
  void permitWorkflowTracksSiteInputsAndStaleGround();
  void permitWorkflowShowsRoomAndOpeningInputs();
  void permitWorkflowShowsGridAndPlanChecks();
  void heightDistrictShowsControllingSurfaces();
  void combinedHeightShowsLowestSurface();
  void fireSpreadReviewShowsTheOpeningAndInvalidatesChangedBasis();
  void fireCompartmentReviewAssociatesTheDoorAndEquipment();
  void areaEvidenceShowsFloorAndBuildingSheets();
  void permitWordFormsTransferAndEmbedDrawings();
  void permitWordFormsConfirmProposals();  // lane forms2
  void otherLawsDialogRecordsInOneStep();  // lane otherlaw1
  void otherLawsDialogRecordsTheStructuralCalculation();  // lane otherlaw2
  void permitSubmissionReviewFindsModelAndFileCandidates();
  void permitWorkflowAppliesDaylightFactors();
  void permitWorkflowMarksStagesAndAsksAgain();
  void projectOutlineDialogGivesTheItems();
  void projectOutlineDialogHasThePlacesOfTheForms();  // lane formcheck1
  void regionRowOpensTheOutlineAtTheRegion();
  void energyInputsInTheirDialogs();
  void equipmentInItsDialog();
  void vicinityMapFromCachedTiles();
  void aiPicturesOfDrawingsAndWindows();
  void aiWorksTheWindowsAndFiles();
  void aiReadsPreserveToolStatus();
  void aiDrawsInTheView();
  void vicinityMapFetchedOnline();
  void insulationPlanIsDrawnOnItsSheet();
  void groundLevelSheetIsDrawn();
  void groundZonesFromTheDialog();
  void reviewDrawingSetOfAModel();
  void proposalShowsRotationAndHide();
  void benchViewportSync();
  void benchEnterManyCopies();
  void benchManyCopiesOperations();
  void benchMoreSlowPatterns();
  void benchPerOperationAtScale();
  void benchSuspiciousShapes();
  void benchPaintAndViews();
  void groupEditFadesTheRest();
  void groupsAndComponentsSelectWithOutlines();
  void emptyDoubleClickExitsOnlySelectionContext();
  void componentEditUpdatesPlacementsInSlices();
  void incrementalSyncFollowsGroupsAndUndo();
  void componentPlacementsShareOneDisplay();
  void circleToolTypedRadius();
  void groupEditModeAndLooseFaceDelete();
  void lineToolStaysOnWallPlane();
  void offsetToolOnSolidFace();
  void paintToolAndEyedropper();
  void moveSelectedFaceStretchesSolid();
  void eraserDeletesClickedObject();
  void aiBridgeOverLocalSocket();
  void chatGptConnectionDialogControlsBridge();
  void aiRequestsTakeTurnsWithTheWindow();
  void aiWaitsForLongOperation();
  void arcToolSemicircleAndBulgeEdit();
  void curvesDividePlanarFaces_data();
  void curvesDividePlanarFaces();
  void scenesSaveRestoreAndPersist();
  void dimensionAndTextTools();
  void lineAcrossWallSplitsFace();
  void lineAlongCylinderDividesItsSide();
  void memberToolDrawsAndRetypes();
  void memberToolColumnsAndCatalogSearch();
  void roleAddedToAnyShapeInProperties();
  void memberEntriesKeepTheirOwnSettings();
  void memberPanelShowsWhileDrawingMembers();
  void gridEditedAndMembersFollow();
  void fixedElevationPansAndDrawsOnItsPlane();
  void workPlaneAtAHeightOrAGridLine();
  void architectureToolbarDrawsAtChosenLevel();
  void wallBayCandidatesHighlightAndInvalidateWithoutEditing();
  void wallBaySupportsSelectMembersAndInvalidateAfterDeletion();
  void planOpeningChoosesFloorAndPreservesUndo();
  void planOpeningOnRotatedWalls_data();
  void planOpeningOnRotatedWalls();
  void planOpeningRejectsAmbiguousHiddenAndLockedWalls();
  void curvedShapesMoveAndCopy();
  void snapsKeepTheWorkPlaneDepth();
  void levelsInElevationsAndPlans();
  void gridMemberSectionsChosenAndChanged();
  void curvedPartPreviewIsWhatPushPullMakes();
  void followFromTheContextMenu();
  void arcAndLinesCloseIntoFace();
  void arcClosesMixedOutline_data();
  void arcClosesMixedOutline();
  void arcOutlineClosesAfterErasingCorner();
  void splineClosesMixedOutline_data();
  void splineClosesMixedOutline();
  void texturedMaterialSurvivesGeometryRebuild();
  void sectionPlaneCutsView();
  void sectionToolboxControlsAreIndependentAndCached();
  void toolsPaletteShowsAllAndFloats();
  void filletEdgeTypedAndRetyped();
  void shellOpensClickedFace();
  void sweep2RolesAndTouchingProfiles();
  void edgeSurfaceFourthCurveMakesIt();
  void contextMenuOffersSurfaceOps();
  void filletFlatFaceCorners();
  void filletTwoLinesLikeAutoCad();
  void measurementBoxUnitOutsideAndTypingReplaces();
  void circlePolygonArcStandUp();
  void verifyPull01PreselectedFace();
  void verifyShape01OrbitWhileDrawing();
  void verifyClip05PasteEscLeavesNothing();
  void verifyCam05ProjectionKeepsModel();
  void verifyGuide03ClearGuidesKeepsLines();
  void verifyLook04ReverseOpenFace();
  void verifyLine03GapStaysLines();
  void verifyPull03UpToAnotherPoint();
  void verifyClip06PasteKeepsMaterialAndTag();
  void verifyGroup02InsideLeavesOutsideAlone();
  void drawingDialogPlanSectionElevationAndExport();
  void recentFilesReopen();
  void aiSaveCopyIsOnByDefault();
  void helpWindowAndCrashLog();
  void realisticDisplay();
  void timberFramePreviewApplyLevelsAndUndo();
  void foundationPreviewApplyRejectAndStaleRevision();
  void foundationDialogCreatesAndRegeneratesPlan();
  void foundationMatDialogMakesSlabAndPassage();
  void timberInteriorSillsFromDialog();
  void drawingWordDraggedOnPreview();
  void gridBubbleDraggedOnPreview();
  void structureInputsFromTheScreen();
  void drawingSetPaperChoice();
  void jointProductsFromTheScreen();
  void deviceEditedInItsProperties();
  void devicesPutWithTheirTool();
  void structureDiagnosticsOverlayIsReadOnlyAndClearsOnEdit();
  void planLevelCutsAboveAndSillToolDrawsOnSillTop();
  void toolsMenuIsGroupedAndProposalBarIsReadable();
  void openingFittingFromPanelShowsInPlanCut();
  void wallTypeFromToolbarAndColumnsShowInPlanCut();
  void planCutLeavesOutSeamsBetweenWallsOfOneBuildUp();
  void drawnWallsChangeTypeFromToolbarAndPanel();
  void openingToolPlacesWithAFitting();
  void foundationSupportsSelectActualPartsAndInvalidate();
  void foundationPadsFromMissingFloorPostsAndRegeneration();
  void foundationPadsWithDifferentTopsReloadWithoutChangingTheModel();
  void timberFloorPostChoicePersistsInRegeneration();
  void timberOpeningConflictsRemainVisibleInPreview();
  void timberStairwellRegenerationMatchesDialogAndExports();
  void frameChecksUpdateAndDiscardStaleResults();
  void timberQuantitiesAndFramingExport();
  void planOfALevelLeavesOutTheStoreysBelow();
  void partSectionShowsAWallInItsOwnWords();
  void moveToolSlidesAnOpeningWithinItsWall();
  void movedWallKeepsItsCornersAndSaysSo();
  void roomToolPlacesARoomWhoseAreaFollowsTheWalls();
  void roofToolDrawsARoofWhoseSizesAreChangedInThePanel();
  void lowerRoofIsCutByTheUpperStoreyFromThePanel();
  void roofsRunningIntoEachOtherAreJoinedFromThePanel();
  void roofFlashingIsPutOnSizedAndTakenOffFromThePanel();
  void ifcExportWritesTheBuildingAndSaysWhatItLeftOut();
  void stairToolDrawsAStairWithWindersAndOpensTheFloor();
  void oneStoreyShownIn3d();
  void schedulesAreReadFromTheModelAndTheirMarksShowOnThePlan();
  void wallAndSlabFollowTheirLevelsFromThePanel();
  void wallQuantityInputsComparisonSaveAndStaleModel();
  void semiBearingWallOnTheWallQuantityScreen();
  void leanToLoadOnTheWallQuantityScreen();
  void steelFloorPostProductsFromTheScreen();
  void panelDragPreviewKeepsTheModelViewStill();
  void panelMotionSettlesAfterNativeDock();
  void paletteResizeKeepsBackdropAcrossViewport();
  void sectionToolAndTagsPanel();
  void pushPullCylinderSide();
  void lineAcrossRectangleSplitsProfile();
  void gate2InputConsistency();
  void boxSelectionWindowAndCrossing();
  void aiProposalApplyAndReject();
  void componentEditInPlace();
  void componentPlacementOwnSizeMirrorAndAxes();
  void moveToolReshapesCornersAndEdges();
  void moveToolLiftsRidgeIntoGable();
  void lineAgainstVolumeMakesFace();
  void eraserShiftHidesEdgeLine();
  void openingToolOverEverything();
  void lineToolCrossingLinesMakeFace();
  void eraserWorksOnLines();
  void rightClickMenuFollowsTheSelection();
  void skyAndGroundFollowTheHorizon();
  void selectionDotsKeepTheMaterialColour();
  void selectionOutlineOnOnePlacementOnly();
  void paintedFaceFollowsItsMaterial();
  void picksNeverUseADisplayBehindTheModel();
  void movedObjectsPickWhereTheyAre();
  void openingKeepsTheWindowResponsive();
  void shownAgainPicksAndSnaps();
  void autosaveWritesInTheBackground();
  void builtinMaterialsCarryTheirPictures();
  void presetPictureKeepsTheMaterial();
  void labelsFollowTheirNotes();
  void eraserDragErasesCrossedLines();
  void eraserDragFollowsWhatTheLineBecame();
  void wheelZoomIsConsistentAndReversible();
  void wheelZoomEmptySpaceAndLimits();
  void wheelZoomThroughWallKeepsOrientationAndInputConsistency();
  void wheelZoomKeepsDrawing();
  void materialEditorColourTextureOpacityDuplicate();
  void brandingResourcesLoad();
  void paintNeedsAMaterialAndPresetsAddOnClick();
  void followMeAroundTopFace();
  void followMeAlongSelectedEdges();
  void wallToolAndArchitectureMenus();
  void doorSwingToolPicksInPlan();
  void fittingPlacedWithItsWayInPlan();
  void fittingPlacedWithItsWayOnWallFace_data();
  void fittingPlacedWithItsWayOnWallFace();
  void slabToolAndOpeningTool();
  void typedRevisionOnlyRightAfter();
  void escStepsBackAndConstraintsShow();
  void autosaveRecoveryAndBackups();
  void deleteFaceLeavesOpenShape();
  void deleteLooseFaceKeepsItsOutline();
  void deleteMixedSelection();
  void pushPullOnOpenShape();
  void imageUnderlayCalibrateLockTrace();
};

namespace {

// Window with a fixed top-down orthographic camera around the origin.
struct Fixture {
  MainWindow window;
  Viewport* vp = nullptr;
  bool setUp(double cx = 3000, double cy = 3000) {
    window.resize(1280, 860);
    window.show();
    if (!QTest::qWaitForWindowExposed(&window)) return false;
    vp = &window.viewport();
    // Preserve the former modeling area's size on each Qt/font platform.
    // These geometry tests depend on pixel rounding at a fixed camera scale;
    // keep the real expanded palette visible during the actual operations.
    if (auto* palette = window.findChild<QDockWidget*>(QStringLiteral("toolsPalette"))) {
      // The architecture toolbar (a second top row) came later: measure the
      // former area without it, then grow the window by its row instead of
      // shrinking the modeling area (coarser pixels miss edge picks).
      auto* architecture = window.findChild<QToolBar*>(QStringLiteral("architectureToolbar"));
      // Lane handfix: the architecture bar's second row (水回り・塀・杭・部材) is not used here; hidden, the window
      // keeps the size these pixel-rounded tests were made with (taller, it is clamped by a 175 % screen).
      if (auto* second = window.findChild<QToolBar*>(QStringLiteral("architectureToolbar2"))) second->hide();
      const bool architectureShown = architecture && architecture->isVisible();
      if (architectureShown) architecture->hide();
      QToolBar reference;
      reference.setMovable(false);
      reference.setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
      reference.setIconSize(QSize(28, 28));
      for (auto* button : palette->findChildren<QToolButton*>())
        reference.addAction(button->defaultAction());
      palette->hide();
      window.addToolBar(Qt::LeftToolBarArea, &reference);
      reference.show();
      QTest::qWait(30);
      const QSize referenceSize = vp->size();
      window.removeToolBar(&reference);
      reference.hide();
      palette->show();
      if (architectureShown) architecture->show();
      QTest::qWait(30);
      window.resize(window.width() + referenceSize.width() - vp->width(),
                    window.height() + referenceSize.height() - vp->height());
      QTest::qWait(30);
    }
    doc::CameraState cam;
    cam.eye = {cx - 6000, cy - 8000, 9000};
    cam.target = {cx, cy, 0};
    cam.up = {0, 0, 1};
    cam.perspective = false;
    cam.scale = 16000;
    vp->restoreCamera(cam);
    QTest::qWait(50);
    return true;
  }
  doc::ObjectId box(double x, double y, double w, double d, double h) {
    geom::SketchPlane plane = geom::SketchPlane::ground();
    plane.origin = gp_Pnt(x, y, 0);
    auto id = window.modeler().createRectangle(plane, w, d);
    window.modeler().extrude(*id, h);
    QTest::qWait(20);
    return *id;
  }
};

}  // namespace

void GuiPhase1::siteNorthFromTwoPlanPoints() {
  Fixture f;
  QVERIFY(f.setUp(1500, 1000));
  auto& modeler = f.window.modeler();
  const gp_Pnt tail(500, 500, 0), tip(2500, 500, 0);
  QVERIFY(modeler.createPolyline({tail, tip}));
  f.vp->syncNow();

  auto* action = f.window.findChild<QAction*>(QStringLiteral("siteNorthByPointsAction"));
  QVERIFY(action);
  sbr::test::whenWindow(0, &f.window, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* field = dialog->findChild<QLineEdit*>();
    if (!field) return dialog->reject();
    field->setText(QStringLiteral("架空の測量図"));
    dialog->accept();
  });
  action->trigger();
  const auto steps = modeler.history().undoCount();
  click(f.vp, f.vp->toWidget(tail));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QVERIFY(!modeler.document().settings().siteNorth);
  QCOMPARE(modeler.history().undoCount(), steps);
  click(f.vp, f.vp->toWidget(tail));
  click(f.vp, f.vp->toWidget(tip));
  const auto& north = modeler.document().settings().siteNorth;
  QVERIFY(north);
  QVERIFY(std::abs(north->angle - 90.0) < 0.1);
  QCOMPARE(QString::fromStdString(north->source), QStringLiteral("架空の測量図"));
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  QVERIFY(modeler.undo());
  QVERIFY(!modeler.document().settings().siteNorth);
}

void GuiPhase1::sitePlanFromASelectedBoundary() {
  Fixture f;
  QVERIFY(f.setUp(5000, 6000));
  auto& modeler = f.window.modeler();
  const auto boundary = modeler.createRectangle(geom::SketchPlane::ground(), 10000, 12000);
  QVERIFY(boundary);
  const auto house = f.box(1800, 2350, 5600, 7100, 3500);
  QVERIFY(modeler.setSiteNorth({32, "Survey", "2026-11-19"}));
  f.window.setSelection({*boundary});

  auto* assign = f.window.findChild<QAction*>(QStringLiteral("setSiteBoundaryAction"));
  QVERIFY(assign);
  sbr::test::whenWindow(0, &f.window, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* field = dialog->findChild<QLineEdit*>();
    if (!field) return dialog->reject();
    field->setText(QStringLiteral("架空の測量図"));
    dialog->accept();
  });
  assign->trigger();
  QVERIFY(modeler.document().settings().siteBoundary);
  QCOMPARE(modeler.document().settings().siteBoundary->outline, *boundary);

  f.window.activateTool(MainWindow::ToolId::Select);
  f.vp->syncNow();
  f.vp->setStandardView(Viewport::StandardView::Top);
  click(f.vp, f.vp->toWidget(gp_Pnt(5000, 0, 0)));
  auto* road = f.window.findChild<QAction*>(QStringLiteral("siteRoadAction"));
  QVERIFY(road);
  sbr::test::whenWindow(0, &f.window, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("siteRoadSource"));
    if (!source) return dialog->reject();
    source->setText(QStringLiteral("架空の道路台帳"));
    dialog->findChild<QComboBox*>(QStringLiteral("siteRoadKind"))->setEditText(QStringLiteral("検討用道路"));  // lane persona1b: a combo with 法42条
    dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteRoadWidth"))->setValue(5.2);
    dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteRoadFrontage"))->setValue(9.4);
    dialog->findChild<QLineEdit*>(QStringLiteral("siteRoadSurfaceZ"))->setText(QStringLiteral("-400"));  // lane auditfix1
    dialog->accept();
  });
  road->trigger();
  QVERIFY2(modeler.document().settings().siteBoundary->road, qPrintable(f.window.lastError()));
  QCOMPARE(modeler.document().settings().siteBoundary->road->widthMm, 5200.0);
  QCOMPARE(modeler.document().settings().siteBoundary->road->surfaceZ.value_or(0.0), -400.0);

  const auto contact = modeler.createPolyline({gp_Pnt(2010, 2590, 0), gp_Pnt(3800, 2590, 0),
      gp_Pnt(5320, 2590, 0), gp_Pnt(5320, 6900, 0), gp_Pnt(2010, 6900, 0), gp_Pnt(2010, 2590, 0)});
  QVERIFY(contact);
  auto* ground = f.window.findChild<QAction*>(QStringLiteral("siteGroundAction"));
  QVERIFY(ground);
  f.window.setSelection({house, *contact});
  bool linked = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* datum = dialog->findChild<QLineEdit*>(QStringLiteral("siteGroundDatum"));
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("siteGroundSource"));
    auto* building = dialog->findChild<QComboBox*>(QStringLiteral("siteGroundBuilding"));
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("siteGroundSamples"));
    auto* p3 = dialog->findChild<QToolButton*>(QStringLiteral("siteGroundPoint3"));
    auto* p4 = dialog->findChild<QToolButton*>(QStringLiteral("siteGroundPoint4"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!datum || !source || !building || !table || !p3 || !p4 || !buttons || table->rowCount() != 5)
      return dialog->reject();
    if (building->currentData().toString() != QString::fromStdString(house)) return dialog->reject();
    datum->setText(QStringLiteral("BM"));
    source->setText(QStringLiteral("架空の高さ測量"));
    // docs/293: the datum's model height.
    auto* datumZ = dialog->findChild<QLineEdit*>(QStringLiteral("siteGroundDatumZ"));
    if (!datumZ) return dialog->reject();
    datumZ->setText(QStringLiteral("-300"));
    buttons->button(QDialogButtonBox::Ok)->click();
    if (!dialog->isVisible()) return;
    const QStringList heights{QStringLiteral("-120"), QStringLiteral("0"), QStringLiteral("160"),
        QStringLiteral("320"), QStringLiteral("-30")};
    for (int i = 0; i < heights.size(); ++i) table->item(i, 2)->setText(heights[i]);
    QTest::mouseClick(p3, Qt::LeftButton);
    QLineEdit* editor = nullptr;
    for (auto* candidate : table->findChildren<QLineEdit*>()) {
      if (candidate->isVisible()) {
        editor = candidate;
        break;
      }
    }
    if (!editor || table->currentRow() != 2 || table->currentColumn() != 2 ||
        !p3->isChecked()) return dialog->reject();
    editor->selectAll();
    QTest::keyClicks(editor, "165");
    QTest::mouseClick(p4, Qt::LeftButton);
    if (table->item(2, 2)->text() != QStringLiteral("165") || !p4->isChecked() || p3->isChecked())
      return dialog->reject();
    table->setCurrentCell(2, 2);
    linked = p3->isChecked() && !p4->isChecked();
    const auto capture = qEnvironmentVariable("SBR_SITE_GROUND_INPUT_CAPTURE");
    if (!capture.isEmpty()) {
      QApplication::processEvents();
      linked = linked && dialog->grab().save(capture);
    }
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  ground->trigger();
  QVERIFY2(linked, "Selecting a point edits its height; table selection highlights the matching point");
  const auto& savedGround = modeler.document().settings().siteBoundary->ground;
  QVERIFY(savedGround);
  QVERIFY(savedGround->placement);
  QCOMPARE(savedGround->placement->building, house);
  QCOMPARE(savedGround->samples.at(0)[2], -120.0);
  QCOMPARE(savedGround->samples.at(1)[2], 0.0);
  QCOMPARE(savedGround->samples.at(2)[2], 165.0);
  QCOMPARE(savedGround->datumZ, std::optional<double>(-300.0));

  auto* preview = f.window.findChild<QAction*>(QStringLiteral("showSitePlanAction"));
  QVERIFY(preview);
  QTemporaryDir work;
  QVERIFY(work.isValid());
  const QString path = qEnvironmentVariable("SBR_SITE_PLAN_CAPTURE", work.filePath("site-plan.pdf"));
  bool published = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* modal = QApplication::activeModalWidget();
    auto* dialog = qobject_cast<DrawingDialog*>(modal);
    if (!dialog) {
      if (auto* other = qobject_cast<QDialog*>(modal)) other->reject();
      return;
    }
    dialog->refreshNow();
    if (dialog->sheet() && dialog->sheet()->title.find("配置図") != std::string::npos) {
      const auto& items = dialog->sheet()->items;
      const bool hasGround = std::any_of(items.begin(), items.end(), [](const auto& item) {
        return item.text == "接地外周の高さ（参考）";
      });
      published = hasGround && dialog->exportTo(path).ok();
    }
    dialog->accept();
  });
  preview->trigger();
  QVERIFY(published);
  QVERIFY(QFileInfo(path).size() > 0);

  gp_Trsf move;
  move.SetTranslation(gp_Vec(200, 0, 0));
  QVERIFY(modeler.transform({house}, move));
  QVERIFY(!modeler.document().checkSiteGroundPlacement(*savedGround));
  bool prompted = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* confirm = dialog->findChild<QCheckBox*>(QStringLiteral("siteGroundConfirmPlacement"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!confirm || !confirm->isVisible() || confirm->isChecked() || !buttons) return dialog->reject();
    const auto capture = qEnvironmentVariable("SBR_SITE_GROUND_REVIEW_CAPTURE");
    const bool captured = capture.isEmpty() || dialog->grab().save(capture);
    buttons->button(QDialogButtonBox::Ok)->click();
    if (!dialog->isVisible()) return;
    prompted = captured;
    confirm->setChecked(true);
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  ground->trigger();
  QVERIFY(prompted);
  QVERIFY(modeler.document().checkSiteGroundPlacement(*modeler.document().settings().siteBoundary->ground));
}

// docs/369: a corner site's second road from the road dialog (the first stays), and the site plan's drainage from the
// drainage dialog (a pipe from a drawn line, "no retaining wall").
void GuiPhase1::cornerSiteRoadAndDrainageOnTheScreen() {
  Fixture f;
  QVERIFY(f.setUp(5000, 6000));
  auto& modeler = f.window.modeler();
  const auto boundary = modeler.createRectangle(geom::SketchPlane::ground(), 10000, 12000);
  QVERIFY(boundary);
  QVERIFY(modeler.setSiteBoundary(doc::SiteBoundary{*boundary, "架空の測量図"}));
  doc::SiteRoad south;
  south.kind = "法42条1項1号道路";
  south.source = "架空の道路台帳";
  south.widthMm = 6000;
  QVERIFY(modeler.setSiteRoad({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0)}, south));

  f.window.activateTool(MainWindow::ToolId::Select);
  f.vp->syncNow();
  f.vp->setStandardView(Viewport::StandardView::Top);
  click(f.vp, f.vp->toWidget(gp_Pnt(10000, 6000, 0)));
  auto* road = f.window.findChild<QAction*>(QStringLiteral("siteRoadAction"));
  QVERIFY(road);
  bool offered = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* another = dialog->findChild<QCheckBox*>(QStringLiteral("siteRoadAnother"));
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("siteRoadSource"));
    if (!another || !source) return dialog->reject();
    offered = another->isEnabled() && another->isChecked();
    source->setText(QStringLiteral("架空の道路台帳（東）"));
    dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteRoadWidth"))->setValue(4.5);
    dialog->accept();
  });
  road->trigger();
  QVERIFY(offered);
  const auto& site = modeler.document().settings().siteBoundary;
  QVERIFY2(site->road, qPrintable(f.window.lastError()));
  QCOMPARE(site->road->widthMm, 6000.0);
  QCOMPARE(site->otherRoads.size(), std::size_t(1));
  QCOMPARE(site->otherRoads.front().widthMm, 4500.0);

  const auto pipe = modeler.createPolyline({gp_Pnt(2000, 11000, 0), gp_Pnt(9000, 11000, 0), gp_Pnt(9000, 1000, 0)});
  QVERIFY(pipe);
  f.window.setSelection({*pipe});
  auto* drainage = f.window.findChild<QAction*>(QStringLiteral("siteDrainageAction"));
  QVERIFY(drainage);
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* fromLines = dialog->findChild<QPushButton*>(QStringLiteral("siteDrainageRoutesFromLines"));
    auto* noWall = dialog->findChild<QCheckBox*>(QStringLiteral("siteDrainageNoWall"));
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("siteDrainageSource"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!fromLines || !noWall || !source || !buttons) return dialog->reject();
    fromLines->click();
    noWall->setChecked(true);
    source->setText(QStringLiteral("架空の下水道台帳"));
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  drainage->trigger();
  const auto given = doc::siteDrainageOf(modeler.document());
  QCOMPARE(given.routes.size(), std::size_t(1));
  QCOMPARE(given.routes.front().points.size(), std::size_t(3));
  QVERIFY(given.noRetainingWall);
  QCOMPARE(QString::fromStdString(given.source), QStringLiteral("架空の下水道台帳"));
  QVERIFY(modeler.undo());
  QVERIFY(doc::siteDrainageOf(modeler.document()).empty());
}

// docs/lanes/fence.md: a fence from a drawn line: select it, 申請 > 敷地・配置図 > 塀を描く, choose the structure and heights; the
// comparison shows on the screen as the values are typed and the fence is kept (one undo step).
void GuiPhase1::siteFenceFromSelectedLine() {
  Fixture f;
  QVERIFY(f.setUp(5000, 6000));
  auto& modeler = f.window.modeler();
  const auto boundary = modeler.createRectangle(geom::SketchPlane::ground(), 10000, 12000);
  QVERIFY(boundary);
  QVERIFY(modeler.setSiteBoundary(doc::SiteBoundary{*boundary, "架空の測量図"}));
  const auto line = modeler.createPolyline({gp_Pnt(0, 12000, 0), gp_Pnt(10000, 12000, 0)});
  QVERIFY(line);
  f.window.setSelection({*line});
  auto* action = f.window.findChild<QAction*>(QStringLiteral("siteFenceAction"));
  QVERIFY(action);
  QString shown, listed;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* list = dialog->findChild<QTableWidget*>(QStringLiteral("siteFenceList"));
    auto* structure = dialog->findChild<QComboBox*>(QStringLiteral("siteFenceStructure"));
    auto* height = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteFenceWallHeight"));
    auto* thickness = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteFenceThickness"));
    auto* noButtress = dialog->findChild<QCheckBox*>(QStringLiteral("siteFenceNoButtress"));
    auto* diameter = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteFenceBarDiameter"));
    auto* spacing = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("siteFenceBarSpacing"));
    auto* edgeBars = dialog->findChild<QCheckBox*>(QStringLiteral("siteFenceEdgeBars"));
    auto* anchor = dialog->findChild<QComboBox*>(QStringLiteral("siteFenceBarAnchor"));
    auto* check = dialog->findChild<QLabel*>(QStringLiteral("siteFenceCheck"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!list || !structure || !height || !thickness || !noButtress || !diameter || !spacing || !edgeBars || !anchor ||
        !check || !buttons || list->rowCount() != 1)
      return dialog->reject();
    // the selected line is already a new fence (補強CB造), chosen in the list
    structure->setCurrentIndex(structure->findData(QStringLiteral("reinforced_cb")));
    height->setValue(1200);
    thickness->setValue(150);
    noButtress->setChecked(true);
    diameter->setValue(10);
    spacing->setValue(800);
    edgeBars->setChecked(true);
    anchor->setCurrentIndex(anchor->findData(QStringLiteral("hook")));
    shown = check->text();
    listed = list->item(0, 3)->text();
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  action->trigger();
  QVERIFY2(shown.contains(QStringLiteral("令の値内")), qPrintable(shown));
  QCOMPARE(listed, QStringLiteral("令の値内"));
  const auto given = doc::siteFencesOf(modeler.document());
  QCOMPARE(given.fences.size(), std::size_t(1));
  QCOMPARE(given.fences.front().wallHeightMm, 1200.0);
  QCOMPARE(given.fences.front().points.size(), std::size_t(2));
  QVERIFY(given.fences.front().noButtress);
  QVERIFY(modeler.undo());
  QVERIFY(doc::siteFencesOf(modeler.document()).empty());
}

// Lane smallfix6 (docs/lanes/fence.md §7 の 1): the 塀 tool - clicks on the site, Enter, and the 塀 window opens with the
// line drawn as a new fence; OK puts it in (one undo step), and no line is left in the model.
void GuiPhase1::fenceToolDrawsOnTheSite() {
  Fixture f;
  QVERIFY(f.setUp(3000, 8000));
  auto& modeler = f.window.modeler();
  auto* tool = f.window.findChild<QAction*>(QStringLiteral("architectureFenceAction"));
  QVERIFY(tool);
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("siteFenceToolAction")));
  tool->trigger();
  int rows = -1;
  QString message;
  QTimer poll;
  poll.setInterval(20);
  QObject::connect(&poll, &QTimer::timeout, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog || qobject_cast<QProgressDialog*>(dialog)) return;  // the wait before a window is not the window
    poll.stop();
    auto* list = dialog->findChild<QTableWidget*>(QStringLiteral("siteFenceList"));
    auto* said = dialog->findChild<QLabel*>(QStringLiteral("siteFenceMessage"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!list || !said || !buttons) return dialog->reject();
    rows = list->rowCount();
    message = said->text();
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  poll.start();
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 8000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(6000, 8000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(6000, 11000, 0)));
  QTest::keyClick(f.vp, Qt::Key_Return);
  QTRY_VERIFY_WITH_TIMEOUT(rows >= 0, 3000);
  poll.stop();
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(rows, 1);
  QVERIFY2(message.contains(QStringLiteral("描いた線")), qPrintable(message));
  const auto given = doc::siteFencesOf(modeler.document());
  QCOMPARE(given.fences.size(), std::size_t(1));
  QCOMPARE(given.fences.front().points.size(), std::size_t(3));
  QVERIFY(std::abs(given.fences.front().points[1][0] - 6000) < 60 && std::abs(given.fences.front().points[1][1] - 8000) < 60);
  QCOMPARE(modeler.document().objects().size(), std::size_t(0));  // no line left: the fence is the site's
  QVERIFY(modeler.undo());
  QVERIFY(doc::siteFencesOf(modeler.document()).empty());
}

void GuiPhase1::permitWorkflowTracksSiteInputsAndStaleGround() {
  Fixture f;
  QVERIFY(f.setUp(5000, 6000));
  f.window.resize(1360, 760);
  auto& modeler = f.window.modeler();
  auto* open = f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
  QVERIFY(open);
  open->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock && dock->isVisible());
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* next = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowNext"));
  auto* details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
  auto* gate = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowGate"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  auto* preview = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowPreview"));
  QVERIFY(phases && checks && next && details && gate && edit && preview);
  QCOMPARE(phases->count(), 12);
  // Lane uilayout1: by their names (what is asked for is listed first).
  const auto rowOf = [&](const QString& name) -> QTreeWidgetItem* {
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == name) return checks->topLevelItem(i);
    return nullptr;
  };
  const auto state = [&](const QString& name) {
    const auto* check = rowOf(name);
    return check ? check->text(1) : QString{};
  };
  QCOMPARE(state(QStringLiteral("敷地境界")), QStringLiteral("未入力"));
  QVERIFY(next->text().contains(QStringLiteral("敷地境界")));
  QVERIFY(!preview->isEnabled());
  QVERIFY(gate->text().contains(QStringLiteral("保留")));

  const auto site = modeler.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0), gp_Pnt(10000, 12000, 0),
      gp_Pnt(0, 12000, 0), gp_Pnt(0, 0, 0)});
  QVERIFY(site);
  QVERIFY(modeler.setSiteBoundary(doc::SiteBoundary{*site, "架空の測量図"}));
  QVERIFY(modeler.setSiteNorth({25, "架空の測量図", "2026-11-19"}));
  doc::SiteRoad road;
  road.source = "架空の道路資料";
  QVERIFY(modeler.setSiteRoad({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0)}, road));
  QTRY_COMPARE(state(QStringLiteral("道路・接道")), QStringLiteral("入力不足"));
  road.kind = "検討用道路";
  road.widthMm = 5200;
  road.frontageMm = 9400;
  road.surfaceZ = -100;  // lane auditfix1: without the height of its surface the road is 入力不足 and the first to look at
  QVERIFY(modeler.setSiteRoad({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0)}, road));
  const auto house = f.box(1800, 2350, 5200, 6800, 3500);
  const auto outline = modeler.createPolyline({gp_Pnt(2000, 2500, 0), gp_Pnt(6800, 2500, 0), gp_Pnt(6800, 9000, 0),
      gp_Pnt(2000, 9000, 0), gp_Pnt(2000, 2500, 0)});
  QVERIFY(outline);
  const doc::SiteGround ground{*outline, "BM", "架空の高さ測量",
      {{2000, 2500, -120}, {6800, 2500, 0}, {6800, 9000, 160}, {2000, 9000, 320}}};
  QVERIFY(modeler.setSiteGround(ground, house));
  QTRY_COMPARE(state(QStringLiteral("接地外周・高さ")), QStringLiteral("参考値あり"));
  QVERIFY(preview->isEnabled());
  bool openedPreview = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    openedPreview = qobject_cast<DrawingDialog*>(dialog) != nullptr;
    dialog->reject();
  });
  preview->click();
  QVERIFY(openedPreview);

  gp_Trsf move;
  move.SetTranslation(gp_Vec(200, 0, 0));
  QVERIFY(modeler.transform({house}, move));
  QTRY_COMPARE(state(QStringLiteral("接地外周・高さ")), QStringLiteral("要再照合"));
  QVERIFY(next->text().contains(QStringLiteral("接地外周・高さ")));
  checks->setCurrentItem(rowOf(QStringLiteral("接地外周・高さ")));
  QVERIFY(details->text().contains(QStringLiteral("保留")));
  const auto capture = qEnvironmentVariable("SBR_PERMIT_WORKFLOW_CAPTURE");
  if (!capture.isEmpty()) QVERIFY(dock->grab().save(capture));
  bool openedReview = false;
  f.window.setSelection({house});
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* confirm = dialog->findChild<QCheckBox*>(QStringLiteral("siteGroundConfirmPlacement"));
    openedReview = confirm && confirm->isVisible() && !confirm->isChecked();
    dialog->reject();
  });
  edit->click();
  QVERIFY(openedReview);
  QVERIFY(modeler.undo());
  QTRY_COMPARE(state(QStringLiteral("接地外周・高さ")), QStringLiteral("参考値あり"));
  phases->setCurrentRow(11);
  QVERIFY(!checks->findItems(QStringLiteral("保留"), Qt::MatchExactly, 1).isEmpty());  // docs/202: the permit output on hold
  // docs/371 (U2): it opens the first stage with rows left.
  QVERIFY(!edit->isHidden());
  QVERIFY(edit->text().startsWith(QStringLiteral("工程 ")));
  QVERIFY(!preview->isVisible());
  phases->setCurrentRow(0);
  QCOMPARE(state(QStringLiteral("接地外周・高さ")), QStringLiteral("参考値あり"));
  dock->hide();
  QVERIFY(modeler.redo());
  open->trigger();
  QTRY_COMPARE(state(QStringLiteral("接地外周・高さ")), QStringLiteral("要再照合"));
}

void GuiPhase1::permitWorkflowShowsRoomAndOpeningInputs() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  using Json = nlohmann::json;
  api::CommandApi api(modeler);
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  const auto walls = call("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                           {"thickness", 200}, {"height", 3000}});
  QVERIFY(walls["ok"].get<bool>());
  const auto south = walls["result"]["ids"][0].get<std::string>();
  const auto window = call("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1},
                                              {"width", 1600}, {"height", 1200}, {"sill", 900}});
  QVERIFY(window["ok"].get<bool>());
  const auto room = modeler.createRoom(gp_Pnt(4000, 3000, 0), "居間");
  QVERIFY(room);

  auto* open = f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
  QVERIFY(open);
  open->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  QVERIFY(phases && checks && details && edit);
  // Lane uilayout1: by their names (what is asked for is listed first); the room's row begins with its name.
  const auto rowOf = [&](const QString& name) {
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == name) return checks->topLevelItem(i);
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0).startsWith(name)) return checks->topLevelItem(i);
    static QTreeWidgetItem none;
    return &none;
  };
  phases->setCurrentRow(3);
  QCOMPARE(checks->topLevelItemCount(), 11);  // docs/205: and the daylight factors worked out; docs/368: the Order's 3 rows; docs/367: the interior materials
  QStringList items;
  for (int k = 0; k < checks->topLevelItemCount(); ++k) items << checks->topLevelItem(k)->text(0);
  QVERIFY2(items.join(QLatin1Char('|')).contains(QStringLiteral("通路")), qPrintable(items.join(QLatin1Char('|'))));  // lane refcompare1
  // docs/367 (U2): the interior materials' row opens the structure inputs on its tab.
  QCOMPARE(rowOf(QStringLiteral("内装材のホルムアルデヒドの区分"))->text(0), QStringLiteral("内装材のホルムアルデヒドの区分"));
  QCOMPARE(rowOf(QStringLiteral("内装材のホルムアルデヒドの区分"))->text(1), QStringLiteral("未入力"));
  QCOMPARE(rowOf(QStringLiteral("居室の天井の高さ"))->text(0), QStringLiteral("居室の天井の高さ"));  // docs/368
  checks->setCurrentItem(rowOf(QStringLiteral("内装材のホルムアルデヒドの区分")));
  // Lane blankwalk5: no room says what it is finished with yet, and the class is of those materials: the button picks the rooms first.
  QCOMPARE(edit->text(), QStringLiteral("仕上げの無い室を選ぶ（1 室）"));
  edit->click();
  QTRY_COMPARE(f.window.selection(), std::vector<doc::ObjectId>{*room});
  QVERIFY(call("set_room_finish", {{"id", *room}, {"floor", "フローリング"}})["ok"].get<bool>());
  QTRY_VERIFY((checks->setCurrentItem(rowOf(QStringLiteral("内装材のホルムアルデヒドの区分"))), edit->text() == QStringLiteral("内装材の区分を入力")));
  int openedTab = -1;
  sbr::test::whenWindow(100, &f.window, [&openedTab] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    if (auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("structureInputsTabs"))) openedTab = tabs->currentIndex();
    dialog->reject();
  });
  edit->click();
  QTRY_COMPARE(openedTab, 1);
  checks->setCurrentItem(rowOf(QStringLiteral("居間")));
  QCOMPARE(rowOf(QStringLiteral("居間"))->text(1), QStringLiteral("入力不足"));
  QVERIFY(details->text().contains(QStringLiteral("開口候補 1件")));
  QVERIFY(details->text().contains(QStringLiteral("1600 × 1200 mm")));
  edit->click();
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*room});
  f.window.showPermitWorkflow();  // lane blankwalk1: the room's row brings its attributes in front; back to the stages
  doc::RoomFinish finish;
  finish.use = "居間";
  finish.ceilingHeight = 2400;
  QVERIFY(modeler.setRoomFinish(*room, finish));
  QTRY_COMPARE(rowOf(QStringLiteral("居間"))->text(1), QStringLiteral("室データあり"));
  QCOMPARE(rowOf(QStringLiteral("採光"))->text(1), QStringLiteral("未評価"));
  QCOMPARE(rowOf(QStringLiteral("自然換気"))->text(1), QStringLiteral("未評価"));
  QCOMPARE(rowOf(QStringLiteral("採光補正係数（モデルから）"))->text(1), QStringLiteral("未評価"));
  // docs/371 (U2): the summary rows select what needs the input: the wall of the opening with no
  // factor given; for the mechanical ventilation the room.
  QCOMPARE(rowOf(QStringLiteral("採光"))->text(0), QStringLiteral("採光"));
  checks->setCurrentItem(rowOf(QStringLiteral("採光")));
  QVERIFY(!edit->isHidden());
  edit->click();
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{south});
  checks->setCurrentItem(rowOf(QStringLiteral("自然換気")));
  edit->click();
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{south});
  QCOMPARE(rowOf(QStringLiteral("機械換気"))->text(0), QStringLiteral("機械換気"));
  checks->setCurrentItem(rowOf(QStringLiteral("機械換気")));
  QVERIFY(!edit->isHidden());
  edit->click();
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*room});
  f.window.showPermitWorkflow();  // as above: this row brings the room's attributes in front too; what is out of sight is read when shown
  QVERIFY(modeler.setOpeningSize(south, {1}, 1700, 1200));
  // Lane uilayout1: the row pressed stays the one selected; the room's own tells the size.
  QTRY_VERIFY(checks->currentItem() && checks->currentItem()->text(0) == QStringLiteral("機械換気"));
  QTest::qWait(700);
  checks->setCurrentItem(rowOf(QStringLiteral("居間")));
  QTRY_VERIFY(details->text().contains(QStringLiteral("1700 × 1200 mm")));
  QVERIFY(details->text().contains(QStringLiteral("2.400 m")));
  // docs/203: a dwelling room with a factor and an area given for its window: the room's lines and
  // the summary rows follow.
  QVERIFY(call("set_room_daylight", {{"id", *room}, {"kind", "dwelling"}})["ok"].get<bool>());
  QVERIFY(call("set_opening_daylight", {{"host", south}, {"factor", 1.0}, {"ventilation_m2", 0.1}})["ok"].get<bool>());
  QTRY_VERIFY(details->text().contains(QStringLiteral("採光：参考値を外れる")));
  QVERIFY(details->text().contains(QStringLiteral("換気：参考値を外れる")));
  QCOMPARE(rowOf(QStringLiteral("採光"))->text(1), QStringLiteral("要確認"));
  // docs/371: every opening has its factor now: the row selects the room.
  checks->setCurrentItem(rowOf(QStringLiteral("採光")));
  edit->click();
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*room});
  // docs/371 (U2): stage 11's line of a stage with rows left shows that stage; stage 12's 人の確認
  // shows the first stage without the mark.
  phases->setCurrentRow(10);
  int left = -1;
  for (int i = 0; i < checks->topLevelItemCount() && left < 0; ++i)
    if (checks->topLevelItem(i)->text(1).startsWith(QStringLiteral("残り "))) left = i;
  QVERIFY(left >= 0);
  const int leftStage = checks->topLevelItem(left)->text(0).section(QLatin1Char(' '), 0, 0).toInt();
  QVERIFY(leftStage >= 1 && leftStage <= 10);
  checks->setCurrentItem(checks->topLevelItem(left));
  QCOMPARE(edit->text(), QStringLiteral("工程 %1 を開く").arg(leftStage));
  edit->click();
  QCOMPARE(phases->currentRow(), leftStage - 1);
  phases->setCurrentRow(11);
  int mark = -1;
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0) == QStringLiteral("人の確認")) mark = i;
  QVERIFY(mark >= 0);
  checks->setCurrentItem(checks->topLevelItem(mark));
  edit->click();
  QCOMPARE(phases->currentRow(), 0);
  phases->setCurrentRow(3);
  const auto capture = qEnvironmentVariable("SBR_ROOM_OPENING_INPUT_CAPTURE");
  if (!capture.isEmpty()) QVERIFY(dock->grab().save(capture));
}

// docs/205: stage 4 shows the daylight factors worked out from the site and the building; its
// button gives them to the openings in one undo step.
void GuiPhase1::permitWorkflowAppliesDaylightFactors() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  using Json = nlohmann::json;
  api::CommandApi api(modeler);
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  const auto walls = call("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}, {0, 0}}},
                                           {"thickness", 120}, {"height", 5000}});
  QVERIFY(walls["ok"].get<bool>());
  const auto south = walls["result"]["ids"][0].get<std::string>();
  QVERIFY(call("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1600},
                                  {"height", 1100}, {"sill", 900}})["ok"].get<bool>());
  const auto outline = call("create_polygon", {{"points", {{-5000, -1000, 0}, {13000, -1000, 0}, {13000, 10000, 0}, {-5000, 10000, 0}}}});
  QVERIFY(call("set_site_boundary", {{"outline", outline["result"]["id"]}, {"source", "架空"}})["ok"].get<bool>());
  QVERIFY(call("set_site_zone", {{"zone", "residential"}, {"source", "架空"}})["ok"].get<bool>());

  f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  QVERIFY(phases && checks && details && edit);
  // docs/206: the zone shows in stage 1, with its source; its button opens the menu's input.
  phases->setCurrentRow(0);
  QTreeWidgetItem* zone = nullptr;
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0) == QStringLiteral("用途地域の区分")) zone = checks->topLevelItem(i);
  QVERIFY(zone);
  QCOMPARE(zone->text(1), QStringLiteral("入力済み"));
  checks->setCurrentItem(zone);
  QVERIFY(details->text().contains(QStringLiteral("住居系")));
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("siteZoneAction")));
  phases->setCurrentRow(3);
  QTreeWidgetItem* row = nullptr;
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0) == QStringLiteral("採光補正係数（モデルから）")) row = checks->topLevelItem(i);
  QVERIFY(row);
  QCOMPARE(row->text(1), QStringLiteral("計算値あり"));
  checks->setCurrentItem(row);
  QVERIFY2(details->text().contains(QStringLiteral("D/H = 941/3550")), qPrintable(details->text()));
  QVERIFY(edit->isVisible());
  const auto steps = modeler.history().undoCount();
  edit->click();
  QTRY_COMPARE(modeler.history().undoCount(), steps + 1);
  const auto rows = doc::openingSchedule(modeler.document()).rows;
  QCOMPARE(rows.size(), std::size_t(1));
  QVERIFY(std::abs(rows[0].daylightFactor - (941.0 / 3550.0 * 6 - 1.4)) < 1e-9);
  QVERIFY(rows[0].daylightBasis.find("令 20 条") != std::string::npos);
}

// docs/296: the drawing set of a model given by SBR_REVIEW_SBR, every sheet as a PNG into SBR_REVIEW_OUT
// (to look at the drawings without making a portable ZIP). Skipped when they are not given.
// SBR_REVIEW_COMBINE set: with combineViews (docs/306).
void GuiPhase1::reviewDrawingSetOfAModel() {
  const auto model = qEnvironmentVariable("SBR_REVIEW_SBR"), out = qEnvironmentVariable("SBR_REVIEW_OUT");
  if (model.isEmpty() || out.isEmpty()) QSKIP("SBR_REVIEW_SBR / SBR_REVIEW_OUT not given");
  doc::Modeler modeler;
  QVERIFY(modeler.load(model.toStdString()));
  doc::DrawingSetSpec spec;
  spec.combineViews = qEnvironmentVariableIsSet("SBR_REVIEW_COMBINE");  // docs/306
  // docs/317: SBR_REVIEW_SLANT "datumZ,slope,roadWidth,setback,application" (mm): a road slant to look at.
  if (const auto slant = qEnvironmentVariable("SBR_REVIEW_SLANT").split(QLatin1Char(',')); slant.size() == 5)
    spec.roadSlant = draw::ViewSpec::RoadSlant{slant[0].toDouble(), slant[1].toDouble(), slant[2].toDouble(),
                                               slant[3].toDouble(), slant[4].toDouble()};
  const auto set = doc::drawingSet(modeler.document(), spec);
  QVERIFY2(set.ok(), set ? "" : set.error().c_str());
  QVERIFY(QDir().mkpath(out));
  for (std::size_t i = 0; i < set->sheets.size(); ++i) {
    QImage image(2400, 1697, QImage::Format_RGB32);
    image.fill(Qt::white);
    {
      QPainter painter(&image);
      painter.setRenderHint(QPainter::Antialiasing);
      app::renderSheet(painter, set->sheets[i], QRectF(0, 0, image.width(), image.height()));
    }
    QVERIFY(image.save(QDir(out).filePath(QStringLiteral("%1.png").arg(i + 1, 2, 10, QLatin1Char('0')))));
  }
}

// docs/288: the ground level sheet (地盤面算出表) after the site plan. SBR_GROUND_PNG: where to save it.
// A4-1 (docs/lanes/ground-zones.md): the parts of a building on a slope over 3 m, entered in the dialog of the
// contact perimeter: refused while they leave a gap, then each part's ground level in the 地盤面算出表.
void GuiPhase1::groundZonesFromTheDialog() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  const auto site = modeler.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(14000, 0, 0), gp_Pnt(14000, 10000, 0),
      gp_Pnt(0, 10000, 0), gp_Pnt(0, 0, 0)});
  QVERIFY(site);
  QVERIFY(modeler.setSiteBoundary(doc::SiteBoundary{*site, "架空の測量図"}));
  const auto contact = modeler.createPolyline({gp_Pnt(1000, 1000, 0), gp_Pnt(11000, 1000, 0), gp_Pnt(11000, 7000, 0),
      gp_Pnt(1000, 7000, 0), gp_Pnt(1000, 1000, 0)});
  QVERIFY(contact);
  QVERIFY(modeler.setSiteGround(doc::SiteGround{*contact, "KBM（架空）", "架空の測量図",
      {{1000, 1000, 0}, {11000, 1000, 0}, {11000, 7000, 5000}, {1000, 7000, 5000}}}));
  QCOMPARE(doc::groundLevelStudy(modeler.document()).state, std::string("区分が必要"));
  f.window.setSelection({});
  auto* action = f.window.findChild<QAction*>(QStringLiteral("siteGroundAction"));
  QVERIFY(action);
  QString refused;
  bool found = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* zones = dialog->findChild<QPlainTextEdit*>(QStringLiteral("siteGroundZones"));
    auto* message = dialog->findChild<QLabel*>(QStringLiteral("siteGroundMessage"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!zones || !message || !buttons) return dialog->reject();
    found = true;
    // A gap between P2+3000 and P3: refused, the dialog stays open with the reason.
    zones->setPlainText(QStringLiteral("南: P4+3000 > P2+3000\n北: P3 > P4+3000"));
    buttons->button(QDialogButtonBox::Ok)->click();
    if (!dialog->isVisible()) return;
    refused = message->text();
    zones->setPlainText(QStringLiteral("南: P4+3000 > P2+3000\n北: (11000, 4000) > (1000, 4000)"));
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  action->trigger();
  QVERIFY(found);
  QVERIFY2(refused.contains(QStringLiteral("区分")), qPrintable(refused));
  const auto study = doc::groundLevelStudy(modeler.document());
  QCOMPARE(study.state, std::string("区分ごとに算出"));
  QCOMPARE(study.zones.size(), std::size_t(2));
  QCOMPARE(study.zones[0].name, std::string("南"));
  QVERIFY(std::abs(study.zones[0].levelMm() - 468.75) < 1e-6);
  QVERIFY(std::abs(study.zones[1].levelMm() - 4531.25) < 1e-6);
  // Opened again: the saved parts read back in the same words.
  QString shown;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    if (auto* zones = dialog->findChild<QPlainTextEdit*>(QStringLiteral("siteGroundZones"))) shown = zones->toPlainText();
    dialog->reject();
  });
  action->trigger();
  QCOMPARE(shown, QStringLiteral("南: P4+3000 > P2+3000\n北: P2+3000 > P4+3000"));
  QVERIFY(modeler.undo());
  QCOMPARE(doc::groundLevelStudy(modeler.document()).state, std::string("区分が必要"));
}

void GuiPhase1::groundLevelSheetIsDrawn() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  const auto site = modeler.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0), gp_Pnt(10000, 12000, 0),
      gp_Pnt(0, 12000, 0), gp_Pnt(0, 0, 0)});
  QVERIFY(site);
  QVERIFY(modeler.setSiteBoundary(doc::SiteBoundary{*site, "架空の測量図"}));
  const auto contact = modeler.createPolyline({gp_Pnt(2000, 2000, 0), gp_Pnt(8000, 2000, 0), gp_Pnt(8000, 9000, 0),
      gp_Pnt(2000, 9000, 0), gp_Pnt(2000, 2000, 0)});
  QVERIFY(contact);
  QVERIFY(modeler.setSiteGround(doc::SiteGround{*contact, "KBM（架空）", "架空の測量図",
      {{2000, 2000, 0}, {8000, 2000, 300}, {8000, 9000, 600}, {2000, 9000, 200}}}));
  api::CommandApi api(modeler);
  for (double base : {0.0, 3000.0}) {
    const auto wall = nlohmann::json::parse(api.execute(nlohmann::json{
        {"command", "create_wall"}, {"args", {{"points", {{2000,2000},{8000,2000},{8000,9000},{2000,9000},{2000,2000}}},
                                             {"base", base}, {"height", 2800}, {"thickness", 160}}}}.dump()));
    QVERIFY(wall["ok"].get<bool>());
  }
  const auto set = doc::drawingSet(modeler.document(), {});
  QVERIFY(set.ok());
  const auto at = std::find(set->names.begin(), set->names.end(), std::string("地盤面算出表"));
  QVERIFY(at != set->names.end());
  const auto& sheet = set->sheets[static_cast<std::size_t>(at - set->names.begin())];
  QImage image(2400, 1697, QImage::Format_RGB32);
  image.fill(Qt::white);
  {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    app::renderSheet(painter, sheet, QRectF(0, 0, image.width(), image.height()));
  }
  int dark = 0;
  for (int y = 0; y < image.height(); y += 2)
    for (int x = 0; x < image.width(); x += 2)
      if (qGray(image.pixel(x, y)) < 128) ++dark;
  QVERIFY(dark > 500);
  const QByteArray where = qgetenv("SBR_GROUND_PNG");
  if (!where.isEmpty()) QVERIFY(image.save(QString::fromLocal8Bit(where)));
  // docs/289: the site area sheet. SBR_SITE_AREA_PNG: where to save it.
  const auto siteArea = std::find(set->names.begin(), set->names.end(), std::string("敷地面積求積図"));
  QVERIFY(siteArea != set->names.end());
  QImage area(2400, 1697, QImage::Format_RGB32);
  area.fill(Qt::white);
  {
    QPainter painter(&area);
    painter.setRenderHint(QPainter::Antialiasing);
    app::renderSheet(painter, set->sheets[static_cast<std::size_t>(siteArea - set->names.begin())],
                     QRectF(0, 0, area.width(), area.height()));
  }
  const QByteArray areaPath = qgetenv("SBR_SITE_AREA_PNG");
  if (!areaPath.isEmpty()) QVERIFY(area.save(QString::fromLocal8Bit(areaPath)));
}

// docs/216: the drawing set carries an insulation plan when walls have insulation; drawn on paper it
// shows the zigzags. SBR_SHEET_PNG: where to save the picture (to look at it).
void GuiPhase1::insulationPlanIsDrawnOnItsSheet() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  using Json = nlohmann::json;
  api::CommandApi api(modeler);
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  QVERIFY(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const auto walls = call("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                           {"thickness", 150}, {"height", 3000}});
  QVERIFY(walls["ok"].get<bool>());
  QVERIFY(call("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 120}, {"height", 3000}})["ok"].get<bool>());
  QVERIFY(call("place_openings", {{"host", walls["result"]["ids"][0]}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600},
                                  {"height", 1100}, {"sill", 900}})["ok"].get<bool>());
  QVERIFY(call("set_insulation", {{"ids", walls["result"]["ids"]}, {"material", "グラスウール 16K"}, {"thickness_mm", 100},
                                  {"conductivity", 0.038}, {"placement", "fill"}, {"source", "架空のカタログ"}})["ok"].get<bool>());
  const auto set = doc::drawingSet(modeler.document(), {});
  QVERIFY(set.ok());
  const auto at = std::find(set->names.begin(), set->names.end(), std::string("断熱範囲図（1FL）"));
  QVERIFY(at != set->names.end());
  const auto& sheet = set->sheets[static_cast<std::size_t>(at - set->names.begin())];
  QImage image(1680, 1188, QImage::Format_RGB32);
  image.fill(Qt::white);
  {
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    app::renderSheet(painter, sheet, QRectF(0, 0, image.width(), image.height()));
  }
  int dark = 0;
  for (int y = 0; y < image.height(); y += 2)
    for (int x = 0; x < image.width(); x += 2)
      if (qGray(image.pixel(x, y)) < 128) ++dark;
  QVERIFY(dark > 500);
  const QByteArray where = qgetenv("SBR_SHEET_PNG");
  if (!where.isEmpty()) QVERIFY(image.save(QString::fromLocal8Bit(where)));
  // docs/217: with a floor over the walls and a gable roof, both given insulation, the section
  // across the ridge carries its insulation sheet. SBR_SECTION_PNG: where to save its picture.
  const auto slab = call("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 3200}, {"thickness", 200}});
  QVERIFY(slab["ok"].get<bool>());
  const auto roof = call("create_roof", {{"outline", {{-450, -450}, {8450, -450}, {8450, 6450}, {-450, 6450}}}, {"kind", "gable"}, {"height", 6000}});
  QVERIFY(roof["ok"].get<bool>());
  QVERIFY(call("set_insulation", {{"ids", {slab["result"]["id"]}}, {"material", "押出法ポリスチレンフォーム"}, {"thickness_mm", 50},
                                  {"source", "架空のカタログ"}})["ok"].get<bool>());
  QVERIFY(call("set_insulation", {{"ids", {roof["result"]["id"]}}, {"material", "フェノールフォーム"}, {"thickness_mm", 60},
                                  {"placement", "outside"}, {"source", "架空のカタログ"}})["ok"].get<bool>());
  const auto withSections = doc::drawingSet(modeler.document(), {});
  QVERIFY(withSections.ok());
  const auto section = std::find(withSections->names.begin(), withSections->names.end(), std::string("断熱範囲図（B-B 断面）"));
  QVERIFY(section != withSections->names.end());
  QImage sectionImage(1680, 1188, QImage::Format_RGB32);
  sectionImage.fill(Qt::white);
  {
    QPainter painter(&sectionImage);
    painter.setRenderHint(QPainter::Antialiasing);
    app::renderSheet(painter, withSections->sheets[static_cast<std::size_t>(section - withSections->names.begin())],
                     QRectF(0, 0, sectionImage.width(), sectionImage.height()));
  }
  const QByteArray sectionWhere = qgetenv("SBR_SECTION_PNG");
  if (!sectionWhere.isEmpty()) QVERIFY(sectionImage.save(QString::fromLocal8Bit(sectionWhere)));
  // docs/221: 2FL's insulation plan: its floor and the roof over it as dashed ranges with labels.
  // SBR_UPPER_PNG: where to save its picture.
  const auto upper = std::find(withSections->names.begin(), withSections->names.end(), std::string("断熱範囲図（2FL）"));
  QVERIFY(upper != withSections->names.end());
  QImage upperImage(1680, 1188, QImage::Format_RGB32);
  upperImage.fill(Qt::white);
  {
    QPainter painter(&upperImage);
    painter.setRenderHint(QPainter::Antialiasing);
    app::renderSheet(painter, withSections->sheets[static_cast<std::size_t>(upper - withSections->names.begin())],
                     QRectF(0, 0, upperImage.width(), upperImage.height()));
  }
  const QByteArray upperWhere = qgetenv("SBR_UPPER_PNG");
  if (!upperWhere.isEmpty()) QVERIFY(upperImage.save(QString::fromLocal8Bit(upperWhere)));
  // docs/218: walls of a build-up: the marks in the core (充填), drawn at 1:20 to see the layers.
  // SBR_LAYERED_PNG: where to save its picture.
  QVERIFY(call("set_wall_type", {{"ids", walls["result"]["ids"]}, {"type", "exterior_siding"}})["ok"].get<bool>());
  QVERIFY(call("set_insulation", {{"ids", walls["result"]["ids"]}, {"material", "グラスウール 16K"}, {"thickness_mm", 100},
                                  {"placement", "fill"}, {"source", "架空のカタログ"}})["ok"].get<bool>());
  for (const auto& run : doc::Modeler::insulationRuns(modeler.document(), 1100.0)) QCOMPARE(run.place, std::string("core"));
  draw::ViewSpec layered = draw::planView(1100.0);
  layered.insulation = true;
  layered.fill = false;
  layered.paperScale = 20.0;  // docs/219
  const auto layeredView = draw::makeView(modeler.document(), layered);
  QVERIFY(layeredView.ok());
  draw::SheetSpec layeredSheet;
  layeredSheet.scale = 20.0;
  layeredSheet.paper = "A1";
  const auto layeredLaid = draw::layoutSheet(*layeredView, layeredSheet);
  QVERIFY(layeredLaid.ok());
  QImage layeredImage(3360, 2376, QImage::Format_RGB32);
  layeredImage.fill(Qt::white);
  {
    QPainter painter(&layeredImage);
    painter.setRenderHint(QPainter::Antialiasing);
    app::renderSheet(painter, *layeredLaid, QRectF(0, 0, layeredImage.width(), layeredImage.height()));
  }
  const QByteArray layeredWhere = qgetenv("SBR_LAYERED_PNG");
  if (!layeredWhere.isEmpty()) QVERIFY(layeredImage.save(QString::fromLocal8Bit(layeredWhere)));
  // docs/223-225: the 1FL insulation sheet with the insulation, opening and equipment tables.
  // SBR_TABLES_PNG: where to save its picture.
  QVERIFY(call("set_opening_performance", {{"host", walls["result"]["ids"][0]}, {"u_value", 2.33}, {"glass", "Low-E 複層"},
                                           {"source", "架空のカタログ"}})["ok"].get<bool>());
  QVERIFY(call("set_equipment", {{"items", {{{"kind", "heating_cooling"}, {"name", "ルームエアコン"}, {"model", "AC-28xxx"},
                                             {"value", "エネルギー消費効率区分（い）"}, {"count", 2}},
                                            {{"kind", "hot_water"}, {"name", "電気ヒートポンプ給湯機"}, {"value", "JIS効率 3.8"}}}}})["ok"].get<bool>());
  const auto withTables = doc::drawingSet(modeler.document(), {});
  QVERIFY(withTables.ok());
  const auto first = std::find(withTables->names.begin(), withTables->names.end(), std::string("断熱範囲図（1FL）"));
  QVERIFY(first != withTables->names.end());
  QImage tablesImage(2376, 1680, QImage::Format_RGB32);
  tablesImage.fill(Qt::white);
  {
    QPainter painter(&tablesImage);
    painter.setRenderHint(QPainter::Antialiasing);
    app::renderSheet(painter, withTables->sheets[static_cast<std::size_t>(first - withTables->names.begin())],
                     QRectF(0, 0, tablesImage.width(), tablesImage.height()));
  }
  const QByteArray tablesWhere = qgetenv("SBR_TABLES_PNG");
  if (!tablesWhere.isEmpty()) QVERIFY(tablesImage.save(QString::fromLocal8Bit(tablesWhere)));
  // docs/240: SBR_SET_DIR: every sheet of the set saved there as <n>.png, for looking them over.
  const QByteArray setDir = qgetenv("SBR_SET_DIR");
  if (!setDir.isEmpty())
    for (std::size_t i = 0; i < withTables->sheets.size(); ++i) {
      QImage image(2376, 1680, QImage::Format_RGB32);
      image.fill(Qt::white);
      {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        app::renderSheet(painter, withTables->sheets[i], QRectF(0, 0, image.width(), image.height()));
      }
      QVERIFY(image.save(QString::fromLocal8Bit(setDir) + QString("/%1.png").arg(i + 1, 2, 10, QChar('0'))));
      for (const auto& note : withTables->sheets[i].notes)
        qInfo("%02d %s: %s", int(i + 1), withTables->names[i].c_str(), note.c_str());
    }
}

// docs/215: the energy route, the insulation of selected walls and an opening's performance given
// in their dialogs; stage 9's route row opens its dialog.
// docs/226: the equipment dialog: starts with the four kinds to fill in, rows without a name left
// out, OK replaces the list in one undo step; it opens again with what was given.
// docs/233: the vicinity map's position from its dialog; its picture from tiles in the cache (no
// network: SBR_TILES_OFFLINE); a missing tile left grey; the sheet drawn with the picture.
// SBR_VICINITY_PNG: where to save the sheet's picture.
void GuiPhase1::vicinityMapFromCachedTiles() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  QTemporaryDir cache;
  QVERIFY(cache.isValid());
  qputenv("SBR_TILE_CACHE", cache.path().toLocal8Bit());
  qputenv("SBR_TILES_OFFLINE", "1");
  sbr::test::whenWindow(0, &f.window, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* lat = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("vicinityLat"));
    auto* lon = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("vicinityLon"));
    auto* layer = dialog->findChild<QComboBox*>(QStringLiteral("vicinityLayer"));
    if (!lat || !lon || !layer) return dialog->reject();
    lat->setValue(35.0);
    lon->setValue(135.0);
    layer->setCurrentIndex(layer->findData(QStringLiteral("pale")));
    if (auto* marks = dialog->findChild<QPlainTextEdit*>(QStringLiteral("vicinityMarks")))  // docs/235
      marks->setPlainText(QStringLiteral("架空駅, 35.001, 135.0\n"));
    dialog->accept();
  });
  const auto steps = modeler.history().undoCount();
  f.window.findChild<QAction*>(QStringLiteral("vicinityMapAction"))->trigger();
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  const auto map = doc::vicinityMapOf(modeler.document());
  QVERIFY(map);
  QCOMPARE(QString::fromStdString(map->layer), QStringLiteral("pale"));
  QVERIFY(std::abs(map->lat - 35.0) < 1e-9);
  QCOMPARE(map->marks.size(), std::size_t(1));  // docs/235
  QCOMPARE(QString::fromStdString(map->marks[0].name), QStringLiteral("架空駅"));
  // Tiles in the cache: each a plain colour, the middle one red.
  const auto tiles = doc::vicinityTiles(*map);
  for (std::size_t k = 0; k < tiles.tiles.size(); ++k) {
    const auto& t = tiles.tiles[k];
    const QString dir = QStringLiteral("%1/pale/%2/%3").arg(cache.path()).arg(t.z).arg(t.x);
    QVERIFY(QDir().mkpath(dir));
    QImage tile(256, 256, QImage::Format_RGB32);
    tile.fill(k == 4 ? QColor(230, 30, 30) : QColor(30, 30, 200));
    QVERIFY(tile.save(QStringLiteral("%1/%2.png").arg(dir).arg(t.y)));
  }
  QString message;
  auto picture = app::fetchVicinityPicture(*map, &message);
  QVERIFY(picture);
  QCOMPARE(picture->width, 768);
  QCOMPARE(picture->missingTiles, 0);
  QVERIFY2(message.contains(QStringLiteral("キャッシュ 9")), qPrintable(message));
  const auto pixel = [&](int x, int y) {
    const auto* p = picture->rgba->data() + (static_cast<std::size_t>(y) * picture->width + x) * 4;
    return QColor(p[0], p[1], p[2]);
  };
  QCOMPARE(pixel(384, 384).red(), 230);   // the middle tile
  QCOMPARE(pixel(10, 10).blue(), 200);    // the north-west one
  // One tile gone: grey there, counted.
  const auto& gone = tiles.tiles[0];
  QVERIFY(QFile::remove(QStringLiteral("%1/pale/%2/%3/%4.png").arg(cache.path()).arg(gone.z).arg(gone.x).arg(gone.y)));
  picture = app::fetchVicinityPicture(*map, &message);
  QVERIFY(picture);
  QCOMPARE(picture->missingTiles, 1);
  QCOMPARE(pixel(10, 10).red(), 220);
  // The sheet with the picture.
  doc::DrawingSetSpec spec;
  spec.vicinity = picture;
  const auto set = doc::drawingSet(modeler.document(), spec);
  QVERIFY(set.ok());
  const auto at = std::find(set->names.begin(), set->names.end(), std::string("付近見取図"));
  QVERIFY(at != set->names.end());
  QImage image(1680, 1188, QImage::Format_RGB32);
  image.fill(Qt::white);
  {
    QPainter painter(&image);
    app::renderSheet(painter, set->sheets[static_cast<std::size_t>(at - set->names.begin())], QRectF(0, 0, image.width(), image.height()));
  }
  int red = 0;
  for (int y = 0; y < image.height(); y += 3)
    for (int x = 0; x < image.width(); x += 3) {
      const QColor c = image.pixelColor(x, y);
      if (c.red() > 200 && c.green() < 80 && c.blue() < 80) ++red;
    }
  QVERIFY2(red > 500, qPrintable(QString::number(red)));
  const QByteArray where = qgetenv("SBR_VICINITY_PNG");
  if (!where.isEmpty()) QVERIFY(image.save(QString::fromLocal8Bit(where)));
  qunsetenv("SBR_TILE_CACHE");
  qunsetenv("SBR_TILES_OFFLINE");
}

// docs/233: the real tiles over HTTPS (only with SBR_TILES_ONLINE set: CI has no network). A sample
// position (Tokyo Station), a fresh cache: all 9 fetched, then all 9 from the cache.
void GuiPhase1::vicinityMapFetchedOnline() {
  if (qgetenv("SBR_TILES_ONLINE").isEmpty()) QSKIP("set SBR_TILES_ONLINE to fetch 国土地理院's tiles");
  QTemporaryDir cache;
  QVERIFY(cache.isValid());
  qputenv("SBR_TILE_CACHE", cache.path().toLocal8Bit());
  qunsetenv("SBR_TILES_OFFLINE");
  const doc::VicinityMap map{35.681236, 139.767125, 16, "pale"};
  QString message;
  const auto picture = app::fetchVicinityPicture(map, &message, true);
  QVERIFY2(picture, qPrintable(message));
  QCOMPARE(picture->missingTiles, 0);
  QVERIFY2(message.contains(QStringLiteral("取得 9")), qPrintable(message));
  const auto again = app::fetchVicinityPicture(map, &message, true);
  QVERIFY(again);
  QVERIFY2(message.contains(QStringLiteral("キャッシュ 9")), qPrintable(message));
  qunsetenv("SBR_TILE_CACHE");
}

// docs/241: the AI sees the drawing set (PDF and a PNG per sheet) and the app's windows as the user
// does, without changing anything.
void GuiPhase1::aiPicturesOfDrawingsAndWindows() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  const auto run = [&](const char* request) {
    return nlohmann::json::parse(f.window.aiBridge()->execute(request));
  };
  QVERIFY(run(R"({"command": "set_equipment", "args": {"items": [{"kind": "hot_water", "name": "電気ヒートポンプ給湯機"}]}})")["ok"].get<bool>());
  const auto steps = modeler.history().undoCount();
  const auto set = run(R"({"command": "render_drawing_set", "args": {"sheet": 1, "pdf": true}})");
  QVERIFY2(set["ok"].get<bool>(), set.dump().c_str());
  const auto& result = set["result"];
  QVERIFY(QFileInfo::exists(QString::fromStdString(result["pdf"].get<std::string>())));
  QVERIFY(result["sheets"].size() >= 2);
  for (const auto& sheet : result["sheets"]) QVERIFY(QFileInfo::exists(QString::fromStdString(sheet["png"].get<std::string>())));
  QCOMPARE(result["image_path"], result["sheets"][0]["png"]);
  bool equipmentSheet = false;
  for (const auto& sheet : result["sheets"]) equipmentSheet = equipmentSheet || sheet["name"] == "機器表";
  QVERIFY(equipmentSheet);
  // docs/250: one sheet only: its picture, no PDF, the others listed without pictures.
  const auto one = run(R"({"command": "render_drawing_set", "args": {"sheet": 2}})");
  QVERIFY2(one["ok"].get<bool>(), one.dump().c_str());
  QVERIFY(!one["result"].contains("pdf"));
  QVERIFY(!one["result"]["sheets"][0].contains("png"));
  QCOMPARE(one["result"]["image_path"], one["result"]["sheets"][1]["png"]);
  // docs/246: a sheet by its name, with its texts.
  const auto named = run(R"({"command": "render_drawing_set", "args": {"sheet": "機器表", "texts": true}})");
  QVERIFY2(named["ok"].get<bool>(), named.dump().c_str());
  QCOMPARE(named["result"]["sheet"]["name"].get<std::string>(), std::string("機器表"));
  bool written = false;
  for (const auto& text : named["result"]["sheet"]["texts"]) written = written || text == "電気ヒートポンプ給湯機";
  QVERIFY2(written, named.dump().c_str());
  QVERIFY(!run(R"({"command": "render_drawing_set", "args": {"sheet": "Z-99"}})")["ok"].get<bool>());
  // The equipment window pictured and closed: nothing changed.
  const auto window = run(R"({"command": "capture_window", "args": {"window": "equipment"}})");
  QVERIFY2(window["ok"].get<bool>(), window.dump().c_str());
  QCOMPARE(window["result"]["title"].get<std::string>(), std::string("設備の機器"));
  QVERIFY(QImage(QString::fromStdString(window["result"]["image_path"].get<std::string>())).width() > 100);
  QVERIFY(!QApplication::activeModalWidget());
  QCOMPARE(doc::Modeler::equipmentOf(modeler.document()).size(), std::size_t(1));
  const auto main = run(R"({"command": "capture_window", "args": {}})");
  QVERIFY2(main["ok"].get<bool>(), main.dump().c_str());
  // Nothing selected: the insulation window does not open; the status bar says why.
  const auto none = run(R"({"command": "capture_window", "args": {"window": "insulation"}})");
  QVERIFY(!none["ok"].get<bool>());
  QVERIFY2(none["error"].get<std::string>().find("no window opened") != std::string::npos, none.dump().c_str());
  QVERIFY(!run(R"({"command": "capture_window", "args": {"window": "nothing"}})")["ok"].get<bool>());
  QCOMPARE(modeler.history().undoCount(), steps);
}

// docs/242: the AI on this PC works the app's windows as a person would (a menu item, a table in
// the window, OK) and uses the file commands; the ChatGPT connection may do neither; turned off,
// the AI on this PC may not either.
void GuiPhase1::aiWorksTheWindowsAndFiles() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  AiBridge* bridge = f.window.aiBridge();
  bridge->setDebugMode(true);
  const auto run = [&](const nlohmann::json& request) { return nlohmann::json::parse(bridge->execute(request.dump())); };
  // The menu items are listed, by their menus' path.
  const auto menus = run({{"command", "ui_list"}, {"args", {{"window", "main"}, {"menus", true}, {"filter", "設備"}}}});
  QVERIFY2(menus["ok"].get<bool>(), menus.dump().c_str());
  bool listed = false;
  for (const auto& item : menus["result"]["menu_items"])
    listed = listed || item.value("object_name", std::string()) == "equipmentAction";
  QVERIFY2(listed, menus.dump().c_str());
  // The window opened from its menu item, its table filled, a picture, OK: as a person would.
  nlohmann::json opened, table, picture, pressed;
  QTimer::singleShot(600, &f.window, [&] {
    opened = run({{"command", "ui_windows"}});
    table = run({{"command", "ui_list"}, {"args", {{"filter", "equipmentTable"}}}});
    run({{"command", "ui_set"}, {"args", {{"widget", "equipmentTable"}, {"row", 0}, {"column", 1}, {"value", "ルームエアコン"}}}});
    run({{"command", "ui_set"}, {"args", {{"widget", "equipmentTable"}, {"row", 0}, {"column", 4}, {"value", 2}}}});
    picture = run({{"command", "ui_capture"}});
    pressed = run({{"command", "ui_click"}, {"args", {{"widget", "OK"}}}});
  });
  const auto steps = modeler.history().undoCount();
  const auto trigger = run({{"command", "ui_trigger"}, {"args", {{"action", "equipmentAction"}}}});
  QVERIFY2(trigger["ok"].get<bool>(), trigger.dump().c_str());
  QTRY_VERIFY_WITH_TIMEOUT(!pressed.is_null() && !QApplication::activeModalWidget(), 10000);
  bool modal = false;
  for (const auto& w : opened["result"]["windows"]) modal = modal || (w["modal"].get<bool>() && w["title"] == "設備の機器");
  QVERIFY2(modal, opened.dump().c_str());
  QVERIFY2(table["ok"].get<bool>() && table["result"]["widgets"][0]["row_count"] == 4, table.dump().c_str());
  QVERIFY2(picture["ok"].get<bool>(), picture.dump().c_str());
  QVERIFY2(pressed["ok"].get<bool>(), pressed.dump().c_str());
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  const auto items = doc::Modeler::equipmentOf(modeler.document());
  QCOMPARE(items.size(), std::size_t(1));
  QCOMPARE(QString::fromStdString(items[0].name), QStringLiteral("ルームエアコン"));
  QCOMPARE(items[0].count, 2);
  // A file command: a copy saved where the AI says.
  const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_ai_files_test.sbr"));
  QFile::remove(path);
  const auto saved = run({{"command", "save_copy"}, {"args", {{"path", path.toStdString()}}}});
  QVERIFY2(saved["ok"].get<bool>(), saved.dump().c_str());
  QVERIFY(QFileInfo::exists(path));
  const QString second = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_ai_files_test2.sbr"));
  QFile::remove(second);
  const auto exported = run({{"command", "save"}, {"args", {{"path", second.toStdString()}}}});
  QVERIFY2(exported["ok"].get<bool>(), exported.dump().c_str());
  // The ChatGPT connection: the model yes, files and windows no (not inside a batch either).
  const auto remote = [&](const nlohmann::json& request) { return nlohmann::json::parse(bridge->executeRemote(request.dump())); };
  QVERIFY(remote({{"command", "list_objects"}})["ok"].get<bool>());
  QVERIFY(!remote({{"command", "ui_windows"}})["ok"].get<bool>());
  QVERIFY(!remote({{"command", "save"}, {"args", {{"path", "x.sbr"}}}})["ok"].get<bool>());
  QVERIFY(!remote({{"command", "batch"}, {"args", {{"commands", {{{"command", "ui_windows"}}}}}}})["ok"].get<bool>());
  // Turned off: the AI on this PC may not either.
  bridge->setDebugMode(false);
  QVERIFY(!run({{"command", "ui_windows"}})["ok"].get<bool>());
  QVERIFY(!run({{"command", "save"}, {"args", {{"path", "x.sbr"}}}})["ok"].get<bool>());
  QFile::remove(path);
  QFile::remove(QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_ai_files_test2.sbr")));
}

void GuiPhase1::aiReadsPreserveToolStatus() {
  Fixture f;
  QVERIFY(f.setUp());
  AiBridge* bridge = f.window.aiBridge();
  const auto run = [&](const char* request) { return nlohmann::json::parse(bridge->execute(request)); };

  f.window.activateTool(MainWindow::ToolId::Line);
  const QString prompt = f.window.statusText();
  QVERIFY(!prompt.isEmpty());
  QVERIFY(run(R"({"command":"list_openings"})")["ok"].get<bool>());
  QCOMPARE(f.window.statusText(), prompt);
  const auto batch = run(R"({"command":"batch","args":{"commands":[{"command":"list_openings"},{"command":"query_objects"}]}})");
  QVERIFY2(batch["ok"].get<bool>(), batch.dump().c_str());
  QCOMPARE(f.window.statusText(), prompt);

  QVERIFY(!run(R"({"command":"get_object","args":{"id":"missing"}})")["ok"].get<bool>());
  // Lane persona1b (U-05): a failure in words; the command and the program's message are on the tooltip.
  QVERIFY(f.window.statusText().startsWith(QStringLiteral("AI の操作が 1 つ通りませんでした")));
  QVERIFY(run(R"({"command":"create_line","args":{"points":[[0,0,0],[1000,0,0]]}})")["ok"].get<bool>());
  QCOMPARE(f.window.statusText(), QStringLiteral("AI が操作しました（create_line）"));
}

// docs/252: the AI draws in the 3D view as a person does: a tool, clicks at model points, a length typed.
void GuiPhase1::aiDrawsInTheView() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  auto& modeler = f.window.modeler();
  AiBridge* bridge = f.window.aiBridge();
  bridge->setDebugMode(true);
  const auto run = [&](const nlohmann::json& request) { return nlohmann::json::parse(bridge->execute(request.dump())); };
  QVERIFY(run({{"command", "set_view"}, {"args", {{"view", "top"}}}})["ok"].get<bool>());
  QVERIFY(run({{"command", "ui_tool"}, {"args", {{"tool", "rectangle"}}}})["ok"].get<bool>());
  const auto before = modeler.document().objects().size();
  const auto clicked = run({{"command", "ui_view_click"}, {"args", {{"points", {{0, 0, 0}, {600, 400, 0}}}}}});
  QVERIFY2(clicked["ok"].get<bool>(), clicked.dump().c_str());
  QTRY_VERIFY_WITH_TIMEOUT(modeler.document().objects().size() == before + 1, 3000);
  const auto& face = modeler.document().objects().back();
  const Bnd_Box box = geom::exactBounds(face.shape);
  QVERIFY(std::abs(box.CornerMax().X() - box.CornerMin().X() - 600) < 20);
  QVERIFY(std::abs(box.CornerMax().Y() - box.CornerMin().Y() - 400) < 20);
  // docs/254: a box moved with the move tool, 500 typed along the red axis: exactly along it.
  const std::string boxId = run({{"command", "create_box"}, {"args", {{"origin", {1000, 1000, 0}}, {"width", 400}, {"depth", 400}, {"height", 400}}}})["result"]["id"];
  const Bnd_Box start = geom::exactBounds(modeler.document().worldShape(*modeler.document().find(boxId)));
  QVERIFY(run({{"command", "select"}, {"args", {{"ids", {boxId}}}}})["ok"].get<bool>());  // the whole box, as a person selects it first
  QVERIFY(run({{"command", "ui_tool"}, {"args", {{"tool", "move"}}}})["ok"].get<bool>());
  QVERIFY(run({{"command", "ui_view_click"}, {"args", {{"at", {1150, 1250, 400}}}}})["ok"].get<bool>());
  QVERIFY(run({{"command", "ui_view_hover"}, {"args", {{"at", {1550, 1258, 400}}}}})["ok"].get<bool>());
  QVERIFY(run({{"command", "ui_type"}, {"args", {{"text", "500"}}}})["ok"].get<bool>());
  {
    const Bnd_Box moved = geom::exactBounds(modeler.document().worldShape(*modeler.document().find(boxId)));
    const gp_Vec by(start.CornerMin(), moved.CornerMin());
    QVERIFY2(std::abs(by.X() - 500) < 1e-6 && std::abs(by.Y()) < 1e-6 && std::abs(by.Z()) < 1e-6,
             qPrintable(QStringLiteral("%1 %2 %3 [%4]").arg(by.X()).arg(by.Y()).arg(by.Z()).arg(f.window.statusText())));
  }
  // A line: one click, the direction shown by the mouse, the length typed.
  QVERIFY(run({{"command", "ui_tool"}, {"args", {{"tool", "line"}}}})["ok"].get<bool>());
  const auto lineStart = run({{"command", "ui_view_click"}, {"args", {{"at", {-500, -500, 0}}}}});
  QVERIFY2(lineStart["ok"].get<bool>(), lineStart.dump().c_str());
  QVERIFY(run({{"command", "ui_view_hover"}, {"args", {{"at", {-100, -500, 0}}}}})["ok"].get<bool>());
  const auto lineObjects = modeler.document().objects().size();
  QVERIFY(run({{"command", "ui_type"}, {"args", {{"text", "250"}}}})["ok"].get<bool>());
  // A line in the open is kept when the run ends (Esc), as a person ends it.
  QVERIFY(run({{"command", "ui_key"}, {"args", {{"window", "main"}, {"key", "Escape"}}}})["ok"].get<bool>());
  QTRY_VERIFY2_WITH_TIMEOUT(modeler.document().objects().size() == lineObjects + 1, qPrintable(f.window.statusText()), 3000);
  const Bnd_Box l = geom::exactBounds(modeler.document().objects().back().shape);
  QVERIFY2(std::abs(l.CornerMax().X() - l.CornerMin().X() - 250) < 1e-3,
           qPrintable(QString::number(l.CornerMax().X() - l.CornerMin().X())));
  // A point off the screen is refused, with what to do.
  const auto off = run({{"command", "ui_view_click"}, {"args", {{"at", {1e7, 1e7, 0}}}}});
  QVERIFY(!off["ok"].get<bool>());
  QVERIFY(off["error"].get<std::string>().find("set_view") != std::string::npos);
  // Not through the ChatGPT connection.
  QVERIFY(!nlohmann::json::parse(bridge->executeRemote(R"({"command": "ui_view_click", "args": {"at": [0, 0, 0]}})"))["ok"].get<bool>());
}

void GuiPhase1::equipmentInItsDialog() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  sbr::test::whenWindow(0, &f.window, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("equipmentTable"));
    if (!table || table->rowCount() != 4) return dialog->reject();
    table->item(0, 1)->setText(QStringLiteral("ルームエアコン"));
    table->item(0, 2)->setText(QStringLiteral("AC-28xxx"));
    table->item(0, 3)->setText(QStringLiteral("エネルギー消費効率区分（い）"));
    qobject_cast<QSpinBox*>(table->cellWidget(0, 4))->setValue(3);
    table->item(2, 1)->setText(QStringLiteral("電気ヒートポンプ給湯機"));  // 換気 (row 1) and 照明 (row 3) left empty
    dialog->findChild<QPushButton*>(QStringLiteral("equipmentAddRow"))->click();
    table->item(4, 1)->setText(QStringLiteral("太陽光パネル"));
    auto* kind = qobject_cast<QComboBox*>(table->cellWidget(4, 0));
    kind->setCurrentIndex(kind->findData(QStringLiteral("solar")));
    dialog->accept();
  });
  const auto steps = modeler.history().undoCount();
  f.window.findChild<QAction*>(QStringLiteral("equipmentAction"))->trigger();
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  const auto items = doc::Modeler::equipmentOf(modeler.document());
  QCOMPARE(items.size(), std::size_t(3));
  QCOMPARE(QString::fromStdString(items[0].kind), QStringLiteral("heating_cooling"));
  QCOMPARE(items[0].count, 3);
  QCOMPARE(QString::fromStdString(items[0].value), QStringLiteral("エネルギー消費効率区分（い）"));
  QCOMPARE(QString::fromStdString(items[1].kind), QStringLiteral("hot_water"));
  QCOMPARE(QString::fromStdString(items[2].kind), QStringLiteral("solar"));
  // Opened again: the three rows as given; one taken away.
  int rows = -1;
  sbr::test::whenWindow(0, &f.window, [&rows] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("equipmentTable"));
    if (!table) return dialog->reject();
    rows = table->rowCount();
    table->setCurrentCell(2, 1);
    dialog->findChild<QPushButton*>(QStringLiteral("equipmentRemoveRow"))->click();
    dialog->accept();
  });
  f.window.findChild<QAction*>(QStringLiteral("equipmentAction"))->trigger();
  QCOMPARE(rows, 3);
  QCOMPARE(doc::Modeler::equipmentOf(modeler.document()).size(), std::size_t(2));
}

void GuiPhase1::energyInputsInTheirDialogs() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  using Json = nlohmann::json;
  api::CommandApi api(modeler);
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  QVERIFY(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const auto walls = call("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                           {"thickness", 200}, {"height", 3000}});
  QVERIFY(walls["ok"].get<bool>());
  const auto south = walls["result"]["ids"][0].get<std::string>();
  const auto east = walls["result"]["ids"][1].get<std::string>();
  QVERIFY(call("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1600},
                                  {"height", 1100}, {"sill", 900}})["ok"].get<bool>());
  const auto outline = call("create_polygon", {{"points", {{-5000, -1000, 0}, {13000, -1000, 0}, {13000, 10000, 0}, {-5000, 10000, 0}}}});
  QVERIFY(call("set_site_boundary", {{"outline", outline["result"]["id"]}, {"source", "架空"}})["ok"].get<bool>());

  // The route and region.
  sbr::test::whenWindow(0, &f.window, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* route = dialog->findChild<QComboBox*>(QStringLiteral("energyRoute"));
    auto* region = dialog->findChild<QSpinBox*>(QStringLiteral("energyRegion"));
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("energySource"));
    if (!route || !region || !source) return dialog->reject();
    route->setCurrentIndex(route->findData(QStringLiteral("spec")));
    region->setValue(6);
    source->setText(QStringLiteral("架空の案内"));
    dialog->accept();
  });
  auto steps = modeler.history().undoCount();
  f.window.findChild<QAction*>(QStringLiteral("energyRouteAction"))->trigger();
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  const doc::Object* site = modeler.document().find(modeler.document().settings().siteBoundary->outline);
  QVERIFY(site);
  QCOMPARE(QString::fromStdString(site->attributes.at("energy_route")), QStringLiteral("spec"));
  QCOMPARE(QString::fromStdString(site->attributes.at("energy_region")), QStringLiteral("6"));

  // The insulation of two selected walls; the button in the properties shows it.
  f.window.setSelection({south});
  QApplication::processEvents();
  QVERIFY(f.window.findChild<QPushButton*>(QStringLiteral("insulationButton")));
  QCOMPARE(f.window.findChild<QLabel*>(QStringLiteral("insulationSummary"))->text(), QStringLiteral("未入力"));
  f.window.setSelection({south, east});
  QApplication::processEvents();
  sbr::test::whenWindow(0, &f.window, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* material = dialog->findChild<QLineEdit*>(QStringLiteral("insulationMaterial"));
    auto* thickness = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("insulationThickness"));
    auto* conductivity = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("insulationConductivity"));
    auto* placement = dialog->findChild<QComboBox*>(QStringLiteral("insulationPlacement"));
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("insulationSource"));
    if (!material || !thickness || !conductivity || !placement || !source) return dialog->reject();
    material->setText(QStringLiteral("グラスウール 16K"));
    thickness->setValue(100);
    conductivity->setValue(0.038);
    placement->setCurrentIndex(placement->findData(QStringLiteral("fill")));
    source->setText(QStringLiteral("架空のカタログ"));
    dialog->accept();
  });
  steps = modeler.history().undoCount();
  f.window.findChild<QAction*>(QStringLiteral("insulationAction"))->trigger();
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  for (const auto& id : {south, east})
    QVERIFY(modeler.document().find(id)->attributes.at("insulation").find("グラスウール 16K") != std::string::npos);
  f.window.setSelection({south});
  QApplication::processEvents();
  const QString summary = f.window.findChild<QLabel*>(QStringLiteral("insulationSummary"))->text();
  QVERIFY2(summary.contains(QStringLiteral("100 mm（充填）")), qPrintable(summary));

  // The window's performance from its row.
  auto* performance = f.window.findChild<QPushButton*>(QStringLiteral("openingPerformance1"));
  QVERIFY(performance);
  steps = modeler.history().undoCount();
  performance->click();  // the dialog opens on the next turn of the event loop: answered after it
  sbr::test::whenWindow(0, &f.window, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* u = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("openingUValue"));
    auto* glass = dialog->findChild<QLineEdit*>(QStringLiteral("openingGlass"));
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("openingPerformanceSource"));
    auto* eta = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("openingSolarGain"));  // docs/227
    auto* glassEta = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("openingGlassSolarGain"));  // docs/396
    auto* shading = dialog->findChild<QComboBox*>(QStringLiteral("openingShading"));
    if (!u || !glass || !source || !eta || !glassEta || !shading) return dialog->reject();
    u->setValue(2.33);
    eta->setValue(0.51);
    glassEta->setValue(0.62);
    shading->setCurrentIndex(shading->findData(QStringLiteral("shoji")));
    glass->setText(QStringLiteral("Low-E 複層"));
    source->setText(QStringLiteral("架空のカタログ"));
    dialog->accept();
  });
  QTRY_COMPARE(modeler.history().undoCount(), steps + 1);
  const auto rows = doc::openingSchedule(modeler.document()).rows;
  QCOMPARE(rows.size(), std::size_t(1));
  QVERIFY(std::abs(rows[0].uValue - 2.33) < 1e-9);
  QCOMPARE(QString::fromStdString(rows[0].glass), QStringLiteral("Low-E 複層"));
  QVERIFY(std::abs(rows[0].solarGain - 0.51) < 1e-9);  // docs/227
  QVERIFY(std::abs(rows[0].glassSolarGain - 0.62) < 1e-9);  // docs/396
  QCOMPARE(QString::fromStdString(rows[0].shading), QStringLiteral("shoji"));
  f.window.setSelection({});
  QApplication::processEvents();
  f.window.setSelection({south});
  QApplication::processEvents();
  QTRY_COMPARE(f.window.findChild<QPushButton*>(QStringLiteral("openingPerformance1"))->text(), QStringLiteral("U 2.33"));

  // docs/367 (U1): its 防火設備 from the row's button (it was the AI's only); a spec without a source is refused
  // (the dialog stays with the reason), then given with one.
  auto* fire = f.window.findChild<QPushButton*>(QStringLiteral("openingFire1"));
  QVERIFY(fire);
  QCOMPARE(fire->text(), QStringLiteral("防火..."));
  steps = modeler.history().undoCount();
  bool refused = false;
  fire->click();
  sbr::test::whenWindow(0, &f.window, [&refused] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* spec = dialog->findChild<QLineEdit*>(QStringLiteral("openingFireSpec"));
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("openingFireSource"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!spec || !source || !buttons) return dialog->reject();
    spec->setText(QStringLiteral("アルミサッシ＋網入りガラス"));
    buttons->button(QDialogButtonBox::Ok)->click();
    refused = dialog->isVisible();
    source->setText(QStringLiteral("架空のカタログ"));
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) dialog->reject();
  });
  QTRY_COMPARE(modeler.history().undoCount(), steps + 1);
  QVERIFY(refused);
  QCOMPARE(QString::fromStdString(doc::openingSchedule(modeler.document()).rows[0].fireSpec), QStringLiteral("アルミサッシ＋網入りガラス"));
  f.window.setSelection({});
  QApplication::processEvents();
  f.window.setSelection({south});
  QApplication::processEvents();
  QTRY_COMPARE(f.window.findChild<QPushButton*>(QStringLiteral("openingFire1"))->text(), QStringLiteral("防"));
  QVERIFY(modeler.undo());

  // Stage 9: the route row opens its dialog.
  f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  QVERIFY(phases && checks && edit);
  phases->setCurrentRow(8);
  QTreeWidgetItem* row = nullptr;
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0) == QStringLiteral("適用ルート・地域")) row = checks->topLevelItem(i);
  QVERIFY(row);
  QCOMPARE(row->text(1), QStringLiteral("入力済み"));
  checks->setCurrentItem(row);
  QVERIFY(edit->isVisible());
  bool opened = false;
  sbr::test::whenWindow(0, &f.window, [&opened] {
    if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
      opened = dialog->objectName() == QStringLiteral("energyRouteDialog");
      dialog->reject();
    }
  });
  edit->click();
  QTRY_VERIFY(opened);
}

// docs/214: the project outline items given in their dialog; stage 1 shows them and opens it.
// Lane formcheck1: the forms' items that had no place: the tabs of the other 設計者・工事監理者・意見を聴いた者 with a heading per person, the
// 概要書's 18・19 under its own heading in 計画; what is typed there goes into the outline in one undo step.
void GuiPhase1::projectOutlineDialogHasThePlacesOfTheForms() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto* action = f.window.findChild<QAction*>(QStringLiteral("projectOutlineAction"));
  QVERIFY(action);
  QString failed = QStringLiteral("no dialog");
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    const auto line = [&](const char* key) { return dialog->findChild<QLineEdit*>(QStringLiteral("projectOutline_") + QString::fromLatin1(key)); };
    const auto box = [&](const char* key) { return dialog->findChild<QComboBox*>(QStringLiteral("projectOutline_") + QString::fromLatin1(key)); };
    auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("projectOutlineTabs"));
    const auto tabOf = [&](const QWidget* w) {
      for (int i = 0; tabs && i < tabs->count(); ++i)
        if (tabs->widget(i)->isAncestorOf(w)) return tabs->tabText(i);
      return QString();
    };
    auto* other = line("form_designer2_name");
    auto* asked = line("form_consulted_name");
    auto* survey = box("form_periodic_survey");
    auto* mainStructure = box("form_building_main_structure");
    if (!tabs || !other || !asked || !survey || !mainStructure || !line("form_supervisor2_name") || !line("form_energy_plan_detail"))
      failed = QStringLiteral("a field is not there");
    else if (tabOf(other) != QStringLiteral("その他の設計者") || tabOf(line("form_supervisor2_name")) != QStringLiteral("その他の工事監理者") ||
             tabOf(asked) != QStringLiteral("意見を聴いた者") || !tabOf(line("form_designer_name")).startsWith(QStringLiteral("設計者")) ||
             !tabOf(survey).startsWith(QStringLiteral("後でよい物")) ||  // lane blankwalk5: 計画 in three by when
             tabOf(mainStructure) != QStringLiteral("建築物"))
      failed = QStringLiteral("a field in another tab");
    else if (!dialog->findChild<QLabel*>(QStringLiteral("projectOutlineHeading_form_periodic_survey")) ||
             !dialog->findChild<QLabel*>(QStringLiteral("projectOutlineHeading_form_designer3_name")))
      failed = QStringLiteral("no heading");
    else {
      failed.clear();
      other->setText(QStringLiteral("試験 設計次郎"));
      survey->setCurrentIndex(survey->findData(QStringLiteral("not_required")));
      if (const auto dir = qEnvironmentVariable("SBR_FORMCHECK_REVIEW_DIR"); !dir.isEmpty())
        for (int i = 0; i < tabs->count(); ++i) {
          tabs->setCurrentIndex(i);
          dialog->grab().save(QDir(dir).filePath(QStringLiteral("outline-tab-%1.png").arg(i)));
        }
    }
    failed.isEmpty() ? dialog->accept() : dialog->reject();
  });
  action->trigger();
  QVERIFY2(failed.isEmpty(), qPrintable(failed));
  const auto outline = doc::projectOutline(f.window.modeler().document());
  QCOMPARE(outline.size(), std::size_t{2});
  QCOMPARE(outline.at("form_designer2_name"), std::string("試験 設計次郎"));
  QCOMPARE(outline.at("form_periodic_survey"), std::string("not_required"));
  QVERIFY(f.window.modeler().undo());
  QVERIFY(doc::projectOutline(f.window.modeler().document()).empty());
}

void GuiPhase1::projectOutlineDialogGivesTheItems() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  auto* action = f.window.findChild<QAction*>(QStringLiteral("projectOutlineAction"));
  QVERIFY(action);
  bool seen = false;
  sbr::test::whenWindow(0, &f.window, [&seen] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    seen = dialog->objectName() == QStringLiteral("projectOutlineDialog");
    auto* client = dialog->findChild<QLineEdit*>(QStringLiteral("projectOutline_client"));
    auto* kind = dialog->findChild<QComboBox*>(QStringLiteral("projectOutline_work_kind"));
    if (!client || !kind) return dialog->reject();
    client->setText(QStringLiteral("架空 太郎"));
    kind->setCurrentIndex(kind->findData(QStringLiteral("extension")));
    dialog->accept();
  });
  const auto steps = modeler.history().undoCount();
  action->trigger();
  QVERIFY(seen);
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  const auto given = doc::projectOutline(modeler.document());
  QCOMPARE(given.size(), std::size_t(2));
  QCOMPARE(QString::fromStdString(given.at("client")), QStringLiteral("架空 太郎"));
  QCOMPARE(QString::fromStdString(given.at("work_kind")), QStringLiteral("extension"));
  f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  QVERIFY(phases && checks && details && edit);
  phases->setCurrentRow(0);
  QTreeWidgetItem* row = nullptr;
  for (int i = 0; i < checks->topLevelItemCount(); ++i)
    if (checks->topLevelItem(i)->text(0) == QStringLiteral("計画概要の項目")) row = checks->topLevelItem(i);
  QVERIFY(row);
  QCOMPARE(row->text(1), QStringLiteral("入力不足"));
  checks->setCurrentItem(row);
  QVERIFY2(details->text().contains(QStringLiteral("工事種別：増築")), qPrintable(details->text()));
  QVERIFY(edit->isVisible());
  bool opened = false;
  sbr::test::whenWindow(0, &f.window, [&opened] {
    if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
      opened = dialog->objectName() == QStringLiteral("projectOutlineDialog");
      dialog->reject();
    }
  });
  edit->click();
  QTRY_VERIFY(opened);
  QCOMPARE(modeler.history().undoCount(), steps + 1);  // cancelled: nothing changed
}

// docs/390 (A10-2): stage 1's 地域のデータ row says 未確認 with no region; its button opens the project outline at
// 地域のデータ (its tab, the cursor in it); choosing 横浜市 there makes the row 選択済み.
void GuiPhase1::regionRowOpensTheOutlineAtTheRegion() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  QVERIFY(phases && checks && edit);
  phases->setCurrentRow(0);
  const auto regionRow = [&]() -> QTreeWidgetItem* {
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == QStringLiteral("地域のデータ")) return checks->topLevelItem(i);
    return nullptr;
  };
  QVERIFY(regionRow());
  QCOMPARE(regionRow()->text(1), QStringLiteral("地域データ無し（未確認）"));
  // docs/391: the submission review says so too, and has no region's links.
  const auto submissionTitle = [&] {
    QString title;
    sbr::test::whenWindow(0, &f.window, [&title] {
      if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
        title = dialog->windowTitle();
        if (auto* links = dialog->findChild<QLabel*>(QStringLiteral("permitSubmissionLinks")))
          title += QStringLiteral("|") + links->text();
        dialog->reject();
      }
    });
    f.window.findChild<QAction*>(QStringLiteral("permitSubmissionAction"))->trigger();
    return title;
  };
  QCOMPARE(submissionTitle(), QStringLiteral("提出図書を照合（地域データ無し）|"));
  checks->setCurrentItem(regionRow());
  QCOMPARE(edit->text(), QStringLiteral("地域を選ぶ"));
  bool focused = false, autoFirst = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    sbr::test::whenWindow(50, &f.window, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* box = dialog->findChild<QComboBox*>(QStringLiteral("projectOutline_region"));
      if (!box) return dialog->reject();
      // The window system activates the dialog when it gets to it (a loaded machine: later than 50 ms): waited for.
      focused = QTest::qWaitFor([&] { return box->hasFocus() || QApplication::focusWidget() == box; }, 5000);
      autoFirst = box->itemText(0) == QStringLiteral("地名地番から自動");
      box->setCurrentIndex(box->findData(QStringLiteral("jp-14100")));
      dialog->accept();
    });
  });
  const auto steps = modeler.history().undoCount();
  edit->click();
  QTRY_COMPARE(modeler.history().undoCount(), steps + 1);
  QVERIFY(focused);
  QVERIFY(autoFirst);
  QCOMPARE(QString::fromStdString(doc::projectOutline(modeler.document()).at("region")), QStringLiteral("jp-14100"));
  QTRY_VERIFY(regionRow() && regionRow()->text(1) == QStringLiteral("選択済み"));
  const QString chosen = submissionTitle();
  QVERIFY2(chosen.startsWith(QStringLiteral("提出図書を照合（横浜市の確認申請）|")), qPrintable(chosen));
  QVERIFY2(chosen.contains(QStringLiteral("横浜市の受付書式")) && chosen.contains(QStringLiteral("手数料表")), qPrintable(chosen));
}

// docs/212: a person marks a stage as looked at; when the model changes its rows, the list and the
// panel say 要再確認 with the rows that changed; the mark is renewed or taken away with the button.
void GuiPhase1::permitWorkflowMarksStagesAndAsksAgain() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  using Json = nlohmann::json;
  api::CommandApi api(modeler);
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  QVERIFY(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  QVERIFY(call("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                               {"thickness", 200}, {"height", 3000}})["ok"].get<bool>());
  f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"))->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* label = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowConfirmation"));
  auto* confirm = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowConfirm"));
  QVERIFY(phases && label && confirm);
  phases->setCurrentRow(1);  // 2 通り芯
  QVERIFY2(label->text().contains(QStringLiteral("未確認")), qPrintable(label->text()));
  QCOMPARE(confirm->text(), QStringLiteral("この工程を確認した"));
  const auto steps = modeler.history().undoCount();
  confirm->click();
  QTRY_VERIFY(phases->item(1)->text().endsWith(QStringLiteral("　✓")));
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  QVERIFY2(label->text().contains(QStringLiteral("確認済み")), qPrintable(label->text()));
  QCOMPARE(confirm->text(), QStringLiteral("確認の印を外す"));
  QVERIFY(!phases->item(0)->text().contains(QStringLiteral("　")));  // only the stage marked
  // The model changes the stage's rows.
  QVERIFY(call("create_grid", {{"x_spacings", {8000}}, {"y_spacings", {6000}}})["ok"].get<bool>());
  QTRY_VERIFY2(phases->item(1)->text().endsWith(QStringLiteral("　要再確認")), qPrintable(phases->item(1)->text()));
  QTRY_VERIFY2(label->text().contains(QStringLiteral("変わった行：")), qPrintable(label->text()));
  QVERIFY2(label->text().contains(QStringLiteral("通り芯")), qPrintable(label->text()));
  QCOMPARE(confirm->text(), QStringLiteral("見直したので確認し直す"));
  confirm->click();
  QTRY_VERIFY(phases->item(1)->text().endsWith(QStringLiteral("　✓")));
  confirm->click();  // take it away
  QTRY_COMPARE(phases->item(1)->text(), QStringLiteral("2  通り芯"));
  QCOMPARE(doc::permitConfirmation(modeler.document(), 2).state, std::string("未確認"));
}

// docs/194: stages 2 (通り芯) and 3 (平面) list what the model has and what is missing; a row's
// button selects the objects it is about, and the rows follow the model.
void GuiPhase1::permitSubmissionReviewFindsModelAndFileCandidates() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& modeler = f.window.modeler();
  // docs/390: the fee is the site's region's: a Yokohama 地名地番.
  QVERIFY(modeler.setProjectOutline({{"work_kind", "new"}, {"address", "横浜市架空区1-2-3"}}));
  QVERIFY(modeler.setLevels({{"", "1FL", 0}}));
  api::CommandApi api(modeler);
  const auto wall = nlohmann::json::parse(api.execute(R"({"command":"create_wall","args":{"points":[
    [0,0],[6000,0],[6000,4000],[0,4000],[0,0]],"height":2800,"thickness":160}})"));
  QVERIFY(wall["ok"].get<bool>());
  QTemporaryDir folder;
  QVERIFY(folder.isValid());
  for (const auto& name : {QStringLiteral("確認申請書.docx"), QStringLiteral("図面一式.pdf")}) {
    QFile file(folder.filePath(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
  }
  auto* action = f.window.findChild<QAction*>(QStringLiteral("permitSubmissionAction"));
  QVERIFY(action);
  const bool previous = QApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
  QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
  const auto restore = qScopeGuard([&] { QApplication::setAttribute(Qt::AA_DontUseNativeDialogs, previous); });
  bool checked = false;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("permitSubmissionTable"));
    auto* scan = dialog->findChild<QPushButton*>(QStringLiteral("permitSubmissionFolder"));
    auto* model = dialog->findChild<QPushButton*>(QStringLiteral("permitSubmissionModel"));
    auto* feeScope = dialog->findChild<QCheckBox*>(QStringLiteral("permitSubmissionFeeScope"));
    if (!table || !scan || !model || !feeScope) return dialog->reject();
    sbr::test::whenWindow(0, [&] {
      auto* picker = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
      if (!picker) return;
      picker->selectFile(folder.path());
      QMetaObject::invokeMethod(picker, "accept", Qt::DirectConnection);
    });
    scan->click();
    model->click();
    const auto status = [&](const QString& label, int column) {
      for (int i = 0; i < table->rowCount(); ++i)
        if (table->item(i, 0)->text() == label) return table->item(i, column)->text();
      return QString{};
    };
    const bool unconfirmed = status(QStringLiteral("確認申請手数料算定表"), 1) == QStringLiteral("単一棟の申請範囲を確認");
    feeScope->setChecked(true);
    const bool feeCandidate = status(QStringLiteral("確認申請手数料算定表"), 1) == QStringLiteral("申請部分 24.00 ㎡・手数料 15,000円（候補）");
    // docs/394 (A5-4): the inspections after it (no 特定工程: no interim, completion without it 24,000) and a change of
    // plan's fee from its areas (100 ㎡ changed: 50 ㎡ -> 28,000).
    auto* feeDetail = dialog->findChild<QLabel*>(QStringLiteral("permitSubmissionFeeDetail"));
    auto* changeArea = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("permitSubmissionChangeArea"));
    auto* changeFee = dialog->findChild<QLabel*>(QStringLiteral("permitSubmissionChangeFee"));
    bool feeLines = feeDetail && feeDetail->text().contains(QStringLiteral("完了検査：30㎡以下　24,000円")) &&
                    feeDetail->text().contains(QStringLiteral("中間検査：対象外"));
    if (changeArea) changeArea->setValue(100);
    feeLines = feeLines && changeFee && changeFee->text().contains(QStringLiteral("28,000円"));
    if (!feeLines && feeDetail && changeFee) qWarning() << feeDetail->text() << changeFee->text();
    checked = unconfirmed && feeCandidate && feeLines && status(QStringLiteral("確認申請書"), 2) == QStringLiteral("1件の候補") &&
              status(QStringLiteral("建築計画概要書"), 2) == QStringLiteral("候補ファイルなし") &&
              status(QStringLiteral("各階平面図"), 1) == QStringLiteral("1枚の候補") &&
              status(QStringLiteral("配置図"), 1) == QStringLiteral("該当図面なし");
    // docs/286: the intake sheets' kinds of documents against the drawing set.
    auto* intake = dialog->findChild<QTableWidget*>(QStringLiteral("permitIntakeTable"));
    auto* tabs = dialog->findChild<QTabWidget*>(QStringLiteral("permitSubmissionTabs"));
    bool planFound = false, groundMissing = false;
    for (int i = 0; intake && i < intake->rowCount(); ++i) {
      const auto kind = intake->item(i, 1)->text(), state = intake->item(i, 3)->text();
      planFound |= intake->item(i, 0)->text().startsWith(QStringLiteral("様式1-2")) && kind == QStringLiteral("各階平面図") &&
                   state == QStringLiteral("図面あり");
      groundMissing |= kind == QStringLiteral("地盤面算出表") && state == QStringLiteral("図面一式にない");
    }
    if (!checked || !planFound || !groundMissing) {
      qWarning() << "submission review:" << unconfirmed << feeCandidate << feeLines << planFound << groundMissing;
      for (int i = 0; i < table->rowCount(); ++i) qWarning() << table->item(i, 0)->text() << table->item(i, 1)->text() << table->item(i, 2)->text();
      for (int i = 0; intake && i < intake->rowCount(); ++i) qWarning() << intake->item(i, 0)->text() << intake->item(i, 1)->text() << intake->item(i, 3)->text();
    }
    checked = checked && tabs && planFound && groundMissing;
    const auto reviewDir = qEnvironmentVariable("SBR_PERMIT_WORD_REVIEW_DIR");
    if (checked && !reviewDir.isEmpty()) {
      dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("submission-preview.png")));
      tabs->setCurrentIndex(1);
      dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("submission-intake-preview.png")));
    }
    dialog->reject();
  });
  action->trigger();
  QVERIFY(checked);
}

void GuiPhase1::permitWordFormsTransferAndEmbedDrawings() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& modeler = f.window.modeler();
  QVERIFY(modeler.setProjectOutline({{"client", "試験 <建築主> & Co."}, {"address", "横浜市中区仮町1番"},
      {"main_use", "一戸建ての住宅"}, {"use_code", "08010"}, {"work_kind", "new"},
      {"city_planning", "urbanization"}, {"fire_zone", "article22"}, {"structural_review", "not_required"},
      {"energy_plan", "submitted"}, {"start_date", "2027-04-01"},
      {"designer", "一級建築士 旧メモ"}, {"finish_date", "要調整"}, {"project_name", "架空住宅新築工事"},
      {"form_client_kana", "シケン ケンチクヌシ"}, {"form_client_postcode", "231-0005"},
      {"form_client_address", "横浜市中区架空通2番"}, {"form_client_phone", "045-000-0102"},
      {"form_designer_name", "試験 設計子"}, {"form_designer_grade", "first"},
      {"form_designer_authority", "国土交通大臣"}, {"form_designer_number", "123456"},
      {"form_designer_office", "試験設計事務所"}, {"form_designer_office_grade", "first"},
      {"form_designer_office_prefecture", "神奈川県"}, {"form_designer_office_number", "12345"},
      {"form_contractor_name", "試験工務店"}, {"form_building_above", "2"}, {"form_building_below", "0"},
      {"form_building_other", "0"}, {"form_building_height", "8.120"}, {"form_building_eaves", "6.580"},
      {"form_building_ratio_site", "120"}, {"form_building_ratio_coverage", "41.5"}, {"form_building_ratio_floor", "80"},
      {"form_building_ratio_source", "確認済みの架空面積表"}}));
  const auto site = modeler.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0), gp_Pnt(10000, 12000, 0),
      gp_Pnt(0, 12000, 0), gp_Pnt(0, 0, 0)});
  QVERIFY(site);
  QVERIFY(modeler.setSiteBoundary(doc::SiteBoundary{*site, "架空の測量図"}));
  QVERIFY(modeler.setSiteNorth({0, "架空の測量図", "2026-11-25"}));
  doc::SiteRoad road;
  road.kind = "検討用道路";
  road.widthMm = 5200;
  road.frontageMm = 9400;
  road.source = "架空の道路台帳";
  QVERIFY(modeler.setSiteRoad({gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0)}, road));
  QVERIFY(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  api::CommandApi api(modeler);
  for (double base : {0.0, 3000.0}) {
    const auto wall = nlohmann::json::parse(api.execute(nlohmann::json{
        {"command", "create_wall"}, {"args", {{"points", {{2000,2000},{8000,2000},{8000,9000},{2000,9000},{2000,2000}}},
                                             {"base", base}, {"height", 2800}, {"thickness", 160}}}}.dump()));
    QVERIFY(wall["ok"].get<bool>());
  }
  QVERIFY(modeler.setSiteHeightConditions("mid_high_1", "", "架空の都市計画図"));
  QVERIFY(modeler.setVicinityMap(35.444, 139.638, 16, "pale"));
  QTemporaryDir cache;
  QVERIFY(cache.isValid());
  const auto oldCache = qgetenv("SBR_TILE_CACHE"), oldOffline = qgetenv("SBR_TILES_OFFLINE");
  qputenv("SBR_TILE_CACHE", cache.path().toUtf8());
  qputenv("SBR_TILES_OFFLINE", "1");
  const auto restore = qScopeGuard([&] {
    if (oldCache.isNull()) qunsetenv("SBR_TILE_CACHE"); else qputenv("SBR_TILE_CACHE", oldCache);
    if (oldOffline.isNull()) qunsetenv("SBR_TILES_OFFLINE"); else qputenv("SBR_TILES_OFFLINE", oldOffline);
  });
  const auto map = doc::vicinityMapOf(modeler.document());
  QVERIFY(map);
  const auto tiles = doc::vicinityTiles(*map);
  for (const auto& tile : tiles.tiles) {
    const auto dir = QStringLiteral("%1/pale/%2/%3").arg(cache.path()).arg(tile.z).arg(tile.x);
    QVERIFY(QDir().mkpath(dir));
    QImage image(256, 256, QImage::Format_RGB32);
    image.fill(QColor(223, 237, 229));
    QVERIFY(image.save(QStringLiteral("%1/%2.png").arg(dir).arg(tile.y)));
  }

  const auto unpack = [](const QByteArray& bytes) {
    QMap<QByteArray, QByteArray> entries;
    QDataStream in(bytes);
    in.setByteOrder(QDataStream::LittleEndian);
    quint32 signature = 0;
    while ((in >> signature).status() == QDataStream::Ok && signature == 0x04034b50) {
      quint16 nameSize = 0, extraSize = 0;
      quint32 size = 0, uncompressedSize = 0;
      in.skipRawData(14);
      in >> size >> uncompressedSize >> nameSize >> extraSize;
      if (size != uncompressedSize || size > static_cast<quint32>(bytes.size())) return decltype(entries){};
      QByteArray name(nameSize, Qt::Uninitialized), content(size, Qt::Uninitialized);
      if (in.readRawData(name.data(), nameSize) != nameSize) return decltype(entries){};
      in.skipRawData(extraSize);
      if (in.readRawData(content.data(), size) != static_cast<int>(size)) return decltype(entries){};
      entries.insert(name, content);
    }
    return entries;
  };
  const auto application = app::buildPermitForm(modeler.document(), {});
  const auto summary = app::buildPermitForm(modeler.document(), {true, true, true, true});
  const auto detailed = app::buildPermitForm(modeler.document(), {false, true});
  QVERIFY(!application.hasSitePlan && !application.hasVicinityMap);
  QVERIFY(summary.hasSitePlan && summary.hasVicinityMap);
  const auto a = unpack(application.docx), b = unpack(summary.docx);
  const auto documentXml = QByteArray("word/document.xml");
  QVERIFY(a.contains(documentXml) && b.contains(documentXml));
  const auto text = [](const QByteArray& xml) {
    QString result;
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
      if (reader.readNext() == QXmlStreamReader::Characters) result += reader.text();
    }
    return reader.hasError() ? QString{} : result;
  };
  const auto cover = text(a.value(documentXml)), publicPage = text(b.value(documentXml));
  for (const auto& content : {cover, publicPage}) {
    QVERIFY(content.contains(QStringLiteral("試験 <建築主> & Co.")));
    QVERIFY(content.contains(QStringLiteral("横浜市中区仮町1番")));
    QVERIFY(content.contains(QStringLiteral("法第22条区域")));
    QVERIFY(content.contains(QStringLiteral("☑都市計画区域内（☑市街化区域")));
    QVERIFY(content.contains(QStringLiteral("☑指定なし")));
    QVERIFY(content.contains(QStringLiteral("☑新築")));
    QVERIFY(content.contains(QStringLiteral("5.200 m")));
    QVERIFY(content.contains(QStringLiteral("2027年4月1日")));
    QVERIFY(!content.contains(QStringLiteral("要調整")));
    QVERIFY(!content.contains(QStringLiteral("旧メモ")));
    QVERIFY(content.contains(QStringLiteral("試験設計事務所")));
    QVERIFY(content.contains(QStringLiteral("試験 設計子")));
    QVERIFY(content.contains(QStringLiteral("横浜市中区架空通2番")));
    QVERIFY(content.contains(QStringLiteral("神奈川県")));
    QVERIFY(content.contains(QStringLiteral("123456")));
    QVERIFY(!content.contains(QStringLiteral("@@SBR_")));
  }
  QVERIFY(cover.contains(QStringLiteral("☑申請不要")));
  QVERIFY(cover.contains(QStringLiteral("045-000-0102")));
  QVERIFY(!publicPage.contains(QStringLiteral("045-000-0102")));
  QVERIFY(!cover.contains(QStringLiteral("8.120 m")));
  QVERIFY(publicPage.contains(QStringLiteral("8.120 m")));
  const auto building = text(unpack(detailed.docx).value(documentXml));
  QVERIFY(building.count(QStringLiteral("8.120 m")) == 2);
  QVERIFY(building.contains(QStringLiteral("6.580 m")));
  QVERIFY(building.contains(QStringLiteral("34.59 %")));  // lane persona5: 41.5 ÷ 120, 小数第3位を切り上げ (the papers' rule)
  QVERIFY(building.contains(QStringLiteral("66.67 %")));
  QVERIFY(publicPage.contains(QStringLiteral("66.67 %")));
  QVERIFY(!cover.contains(QStringLiteral("66.67 %")));
  const auto secondFloor = building.indexOf(QStringLiteral("( 2  階)"));
  const auto firstFloor = building.indexOf(QStringLiteral("( 1  階)"));
  QVERIFY(secondFloor >= 0 && firstFloor > secondFloor);
  QVERIFY(building.contains(QStringLiteral("84.00 ㎡")));
  QVERIFY(building.count(QStringLiteral("一戸建ての住宅")) == 4);  // + the fifth face of each storey (docs/294)
  QVERIFY(building.contains(QStringLiteral("架空住宅新築工事")));
  QVERIFY(cover.contains(QStringLiteral("☑提出済")));
  QVERIFY(!cover.contains(QStringLiteral("120.00 ㎡")));
  QVERIFY(publicPage.contains(QStringLiteral("120.00 ㎡")));
  QVERIFY(publicPage.contains(QStringLiteral("第一種中高層住居専用地域")));
  QVERIFY(publicPage.contains(QStringLiteral("42.00 ㎡")));
  for (const auto& id : {QByteArray("rIdSbrMap"), QByteArray("rIdSbrSite")}) {
    QVERIFY(b.value(documentXml).contains("r:embed=\"" + id + '"'));
    QVERIFY(b.value("word/_rels/document.xml.rels").contains("Id=\"" + id + '"'));
    QVERIFY(!QImage::fromData(b.value("word/media/" + id + ".png"), "PNG").isNull());
  }
  const auto& firstTile = tiles.tiles.front();
  QVERIFY(QFile::remove(QStringLiteral("%1/pale/%2/%3/%4.png").arg(cache.path()).arg(firstTile.z).arg(firstTile.x).arg(firstTile.y)));
  const auto incomplete = app::buildPermitForm(modeler.document(), {true, false, false, true});
  QVERIFY(!incomplete.hasVicinityMap);
  QVERIFY(!incomplete.docx.contains("rIdSbrMap"));
  QVERIFY(modeler.setProjectOutline({{"form_building_ratio_site", "118"}, {"form_building_above", "3"}}));
  const auto mismatch = text(unpack(app::buildPermitForm(modeler.document(), {false, true}).docx).value(documentXml));
  QVERIFY(!mismatch.contains(QStringLiteral("66.67 %")));
  QVERIFY(!mismatch.contains(QStringLiteral("( 2  階)")));
  QVERIFY(modeler.undo());

  // Lane formcheck1: the items that had no mark in the Word forms: the person's words are in them, a 案 is not (□).
  {
    const auto plain = text(unpack(app::buildPermitForm(modeler.document(), {false, true}).docx).value(documentXml));
    QVERIFY(plain.contains(QStringLiteral("□有  □無")));  // 第56条第7項: 案 only
    QVERIFY(plain.contains(QStringLiteral("□建築基準法第21条又は第27条の規定の適用を受けない")));
    QVERIFY(plain.contains(QStringLiteral("【ﾜ.住宅の部分】        ( 84.00 ㎡")));
    QVERIFY(modeler.setProjectOutline({{"form_designer2_name", "試験 設計次郎"}, {"form_consulted_name", "試験 設備士"},
        {"form_contractor_license_authority", "神奈川県知事"}, {"form_contractor_license_number", "654321"},
        {"form_energy_plan_detail", "架空の行政庁"}, {"structure", "木造一部鉄骨造"}, {"form_slant_exception", "no"},
        {"specific_process", "屋根工事"}, {"form_specific_process_date", "2027-07-15"}, {"form_building_main_structure", "other"},
        {"form_building_article21_27", "not_applicable"}, {"form_building_article61", "not_applicable"}, {"form_building_article6_4", "no"},
        {"form_building_special_ceiling", "no"}, {"form_periodic_survey", "not_required"}, {"form_periodic_fire_equipment", "no"},
        {"designated_coverage", "60"}, {"form_application_to", "架空の審査機関"}, {"form_application_date", "2027-02-01"}}));
    const auto fullForm = app::buildPermitForm(modeler.document(), {false, true}).docx, recordForm = app::buildPermitForm(modeler.document(), {true, true}).docx;
    if (const auto dir = qEnvironmentVariable("SBR_FORMCHECK_REVIEW_DIR"); !dir.isEmpty())
      for (const auto& [name, bytes] : {std::pair{QStringLiteral("application-full.docx"), fullForm}, {QStringLiteral("summary-full.docx"), recordForm}}) {
        QFile output(QDir(dir).filePath(name));
        QVERIFY(output.open(QIODevice::WriteOnly));
        QCOMPARE(output.write(bytes), bytes.size());
      }
    const auto full = text(unpack(fullForm).value(documentXml)), record = text(unpack(recordForm).value(documentXml));
    for (const auto& content : {full, record})
      for (const auto* words : {"試験 設計次郎", "試験 設備士", "神奈川県知事", "第 654321", "一部 鉄骨", "60 %", "第 1", "2027年7月15日", "屋根工事"})
        QVERIFY2(content.contains(QString::fromUtf8(words)), words);
    for (const auto* words : {"架空の審査機関", "2027年2月1日", "☑提出済（ 架空の行政庁", "☑その他", "☑建築基準法第21条又は第27条の規定の適用を受けない",
                              "☑建築基準法第61条の規定の適用を受けない"})
      QVERIFY2(full.contains(QString::fromUtf8(words)), words);
    QVERIFY(full.count(QStringLiteral("□有　☑無")) == 2);  // 特定天井, on the fifth face of each storey
    QVERIFY(record.contains(QStringLiteral("□要　　☑否")));
    QVERIFY(record.contains(QStringLiteral("□有　　☑無")));
    QVERIFY(!full.contains(QStringLiteral("@@SBR_")) && !record.contains(QStringLiteral("@@SBR_")));
    QVERIFY(modeler.undo());
  }

  // docs/294: the fifth face once per storey, lowest first, in the application form with areas transferred.
  {
    const auto fifth = text(unpack(detailed.docx).value(documentXml));
    QCOMPARE(fifth.count(QStringLiteral("（第五面）")), 2);
    QCOMPARE(text(a.value(documentXml)).count(QStringLiteral("（第五面）")), 1);
    const auto first = fifth.indexOf(QStringLiteral("（第五面）"));
    const auto second = fifth.indexOf(QStringLiteral("（第五面）"), first + 1);
    const auto sixth = fifth.indexOf(QStringLiteral("（第六面）"));
    QVERIFY(first >= 0 && second > first && sixth > second);
    const auto lower = fifth.sliced(first, second - first), upper = fifth.sliced(second, sixth - second);
    QVERIFY2(lower.contains(QStringLiteral("【2.階】　1階")), qPrintable(lower.left(300)));
    QVERIFY(upper.contains(QStringLiteral("【2.階】　2階")));
    QVERIFY(lower.contains(QStringLiteral("【5.階の高さ】　3.000 m")));
    QVERIFY(lower.contains(QStringLiteral("一戸建ての住宅")));
    QVERIFY(lower.contains(QStringLiteral("08010")));
    QVERIFY(!fifth.contains(QStringLiteral("@@SBR_")));
  }
  // docs/324: a shop on half of the first storey: 7.用途別床面積 gets the main use's rest and the shop.
  {
    const auto steps = modeler.history().undoCount();
    const auto run = [&](const nlohmann::json& c) -> nlohmann::json { return nlohmann::json::parse(api.execute(c.dump())); };
    const auto partition = run({{"command", "create_wall"}, {"args", {{"points", {{5000, 2000}, {5000, 9000}}}, {"base", 0.0}, {"height", 2800}, {"thickness", 120}}}});
    QVERIFY2(partition.value("ok", false), partition.dump().c_str());
    const auto room = run({{"command", "create_room"}, {"args", {{"at", {3500, 5500}}, {"name", "店舗"}}}});
    QVERIFY2(room.value("ok", false), room.dump().c_str());
    const std::string shop = room["result"]["id"].get<std::string>();
    const auto use = run({{"command", "set_room_finish"}, {"args", {{"id", shop}, {"use_code", "08440"}, {"use_name", "物品販売業を営む店舗"}}}});
    QVERIFY2(use.value("ok", false), use.dump().c_str());
    QVERIFY(!nlohmann::json::parse(api.execute(nlohmann::json{{"command", "set_room_finish"},
        {"args", {{"id", shop}, {"use_code", "8440"}}}}.dump())).value("ok", false));  // five digits
    const auto mixed = text(unpack(app::buildPermitForm(modeler.document(), {false, true}).docx).value(documentXml));
    const auto first = mixed.indexOf(QStringLiteral("（第五面）"));
    const auto second = mixed.indexOf(QStringLiteral("（第五面）"), first + 1);
    const auto lower = mixed.sliced(first, second - first);
    QVERIFY2(lower.contains(QStringLiteral("物品販売業を営む店舗")), qPrintable(lower.right(600)));
    QVERIFY(lower.contains(QStringLiteral("08440")));
    QVERIFY(lower.contains(QStringLiteral("08010")));      // the rest: the main use
    QVERIFY(lower.contains(QStringLiteral("21.00")));      // 3 m x 7 m each
    QVERIFY(!mixed.contains(QStringLiteral("@@SBR_")));
    while (modeler.history().undoCount() > steps) QVERIFY(modeler.undo());
  }

  // docs/287: 建築協定等手続状況届出書, first face from the same model.
  QStringList unfilled;
  const auto agreementDocx = app::buildAgreementForm(modeler.document(), &unfilled);
  const auto agreementEntries = unpack(agreementDocx);
  QVERIFY(agreementEntries.contains(documentXml));
  const auto agreementText = text(agreementEntries.value(documentXml));
  QVERIFY(!agreementText.isEmpty());
  QVERIFY2(!agreementText.contains(QStringLiteral("@@SBR_")), qPrintable(agreementText.left(400)));
  QVERIFY(agreementText.contains(QRegularExpression(QStringLiteral("横浜市 中 *区"))));
  QVERIFY(agreementText.contains(QStringLiteral("仮町1番")));
  QVERIFY(agreementText.contains(QRegularExpression(QStringLiteral("☑第 一 *種中高層住居専用地域"))));
  QVERIFY(agreementText.contains(QRegularExpression(QStringLiteral("□第 +種低層住居専用地域"))));
  QVERIFY(agreementText.contains(QStringLiteral("120.00 平方メートル")));
  QVERIFY(agreementText.contains(QStringLiteral("84.00 平方メートル")));
  QVERIFY(agreementText.contains(QStringLiteral("8.120 メートル")));
  QVERIFY(agreementText.contains(QRegularExpression(QStringLiteral("地上 2 *階、地下 0 *階"))));
  QVERIFY(agreementText.contains(QStringLiteral("一戸建ての住宅")));
  QVERIFY(agreementText.contains(QStringLiteral("☑新築")));
  QVERIFY(agreementText.contains(QStringLiteral("☑横浜市")));
  QVERIFY(agreementText.contains(QStringLiteral("□市街化調整区域")));
  // Lane smallfix7: the form from 令和7年4月1日 (0025_20250327.docx): no 建築物省エネ法第19条 row on the second face.
  QVERIFY(!agreementText.contains(QStringLiteral("エネルギー消費性能の向上等に関する法律第19条")));
  QVERIFY(agreementText.contains(QStringLiteral("都市計画法第58条の２に基づく地区計画区域内における行為の届出")));
  QVERIFY2(unfilled.isEmpty(), qPrintable(unfilled.join(',')));

  auto* action = f.window.findChild<QAction*>(QStringLiteral("permitWordForms"));
  QVERIFY(action);
  const QString reviewDir = qEnvironmentVariable("SBR_PERMIT_WORD_REVIEW_DIR");
  if (!reviewDir.isEmpty()) {
    for (const auto& [name, bytes] : {std::pair{QStringLiteral("application.docx"), detailed.docx},
                                    {QStringLiteral("summary.docx"), summary.docx},
                                    {QStringLiteral("agreement.docx"), agreementDocx}}) {
      QFile output(QDir(reviewDir).filePath(name));
      QVERIFY(output.open(QIODevice::WriteOnly));
      QCOMPARE(output.write(bytes), bytes.size());
    }
  }
  bool previewed = false;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* type = dialog->findChild<QComboBox*>(QStringLiteral("permitWordFormType"));
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("permitWordTransfer"));
    auto* edit = dialog->findChild<QPushButton*>(QStringLiteral("permitWordEditOutline"));
    if (type && table && edit && type->count() == 2) {
      sbr::test::whenWindow(0, [] {
        auto* outline = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!outline) return;
        auto* tabs = outline->findChild<QTabWidget*>(QStringLiteral("projectOutlineTabs"));
        auto* designer = outline->findChild<QLineEdit*>(QStringLiteral("projectOutline_form_designer_name"));
        if (!tabs || tabs->count() != 12 || !designer) return outline->reject();
        tabs->setCurrentIndex(5);
        designer->setText(QStringLiteral("検証後の設計者"));
        outline->accept();
      });
      edit->click();
      const bool edited = !table->findItems(QStringLiteral("検証後の設計者"), Qt::MatchExactly).isEmpty();
      const bool applicationRows = !table->findItems(QStringLiteral("構造計算適合性判定"), Qt::MatchExactly).isEmpty();
      type->setCurrentIndex(1);
      previewed = edited && applicationRows && table->findItems(QStringLiteral("構造計算適合性判定"), Qt::MatchExactly).isEmpty() &&
                  !table->findItems(QStringLiteral("付近見取図"), Qt::MatchExactly).isEmpty();
      if (!reviewDir.isEmpty()) dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("word-transfer-preview.png")));
    }
    dialog->reject();
  });
  action->trigger();
  QVERIFY(previewed);
}

// Lane forms2 (docs/lanes/forms2.md): the 申請書の書式 lists the 案 (the model's 最高の高さ, the 法第61条 of the fire inputs, the
// 設計図書 of the drawing list) as 案（未確認）; 選んだ案を確定 writes the row chosen only, 案をすべて確定 the rest, each one undo step,
// and the rows are then 転記.
// Lane otherlaw1: 申請 › その他の申請・届出と照合の範囲: one place for the checklist and the scope's questions; OK writes
// what was chosen in one undo step (the same record the AI's other_laws writes); OK with nothing changed writes nothing.
void GuiPhase1::otherLawsDialogRecordsInOneStep() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  auto* action = f.window.findChild<QAction*>(QStringLiteral("otherLawsAction"));
  QVERIFY(action);
  auto* permit = f.window.findChild<QMenu*>(QStringLiteral("permitMenu"));
  QVERIFY(permit && permit->actions().contains(action));
  QString verdictText;
  bool seen = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    seen = dialog->objectName() == QStringLiteral("otherLawsDialog");
    auto* water = dialog->findChild<QComboBox*>(QStringLiteral("otherLawsStatus_water"));
    auto* method = dialog->findChild<QComboBox*>(QStringLiteral("otherLawsScope_method"));
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("otherLawsTable"));
    auto* verdict = dialog->findChild<QLabel*>(QStringLiteral("otherLawsVerdict"));
    if (!water || !method || !table || !verdict) return dialog->reject();
    verdictText = verdict->text();
    water->setCurrentIndex(water->findData(QStringLiteral("applied")));
    for (int r = 0; r < table->rowCount(); ++r)
      if (table->item(r, 0)->data(Qt::UserRole).toString() == QStringLiteral("water")) table->item(r, 3)->setText(QStringLiteral("第12号"));
    method->setCurrentIndex(method->findData(QStringLiteral("timber_frame")));
    dialog->accept();
  });
  const auto steps = modeler.history().undoCount();
  action->trigger();
  QVERIFY(seen);
  QVERIFY2(verdictText.contains(QStringLiteral("未回答")), qPrintable(verdictText));
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  const doc::OtherLawsState state = doc::otherLaws(modeler.document());
  const auto water = std::find_if(state.rows.begin(), state.rows.end(), [](const auto& r) { return r.item.key == "water"; });
  QVERIFY(water != state.rows.end());
  QCOMPARE(QString::fromStdString(water->status), QStringLiteral("applied"));
  QCOMPARE(QString::fromStdString(water->doc), QStringLiteral("第12号"));
  QCOMPARE(state.unansweredStandard.size(), std::size_t(5));
  const auto method = std::find_if(state.scope.begin(), state.scope.end(), [](const auto& s) { return s.key == "method"; });
  QCOMPARE(QString::fromStdString(method->value), QStringLiteral("timber_frame"));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("その他の申請・届出")), qPrintable(f.window.statusText()));
  // Opened again and OK with nothing changed: no undo step.
  sbr::test::whenWindow(0, &f.window, [] {
    if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) dialog->accept();
  });
  action->trigger();
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  QVERIFY(modeler.undo());
  QVERIFY(doc::otherLaws(modeler.document()).rows.front().status.empty());
}

// Lane otherlaw2: the same window shows the size by 法第20条 and takes the record of an attached structural calculation
// (名前・番号, 作成者, 日付): OK writes it in one undo step, the route becomes 構造計算書; only a title (no 作成者) is refused.
void GuiPhase1::otherLawsDialogRecordsTheStructuralCalculation() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  auto* action = f.window.findChild<QAction*>(QStringLiteral("otherLawsAction"));
  QVERIFY(action);
  const auto steps = modeler.history().undoCount();
  bool seen = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* t = dialog->findChild<QLineEdit*>(QStringLiteral("otherLawsCalcTitle"));
    seen = t && dialog->findChild<QLabel*>(QStringLiteral("otherLawsScale"));
    if (t) t->setText(QStringLiteral("構造計算書 第1号"));  // no 作成者: refused
    dialog->accept();
  });
  action->trigger();
  QVERIFY(seen);
  QCOMPARE(modeler.history().undoCount(), steps);
  QCOMPARE(doc::structureRoute(modeler.document()).route, doc::StructureRoute::WallQuantity);
  seen = false;
  sbr::test::whenWindow(0, &f.window, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* t = dialog->findChild<QLineEdit*>(QStringLiteral("otherLawsCalcTitle"));
    auto* b = dialog->findChild<QLineEdit*>(QStringLiteral("otherLawsCalcBy"));
    seen = t && b;
    if (!seen) return dialog->reject();
    t->setText(QStringLiteral("構造計算書 第1号"));
    b->setText(QStringLiteral("架空 構造設計者（構造設計一級建築士 第0000号）"));
    dialog->accept();
  });
  action->trigger();
  QVERIFY(seen);
  QCOMPARE(modeler.history().undoCount(), steps + 1);
  const doc::StructureRouteState route = doc::structureRoute(modeler.document());
  QCOMPARE(route.route, doc::StructureRoute::CalculationAttached);
  QCOMPARE(QString::fromStdString(route.calculation.by), QStringLiteral("架空 構造設計者（構造設計一級建築士 第0000号）"));
  QVERIFY(modeler.undo());
  QCOMPARE(doc::structureRoute(modeler.document()).route, doc::StructureRoute::WallQuantity);
}

void GuiPhase1::permitWordFormsConfirmProposals() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& modeler = f.window.modeler();
  using Json = nlohmann::json;
  QVERIFY(modeler.setProjectOutline({{"work_kind", "new"}, {"fire_zone", "article22"}, {"form_designer_name", "試験 設計子"}}));
  QVERIFY(modeler.setLevels({{"", "1FL", 0}}));
  api::CommandApi api(modeler);
  const auto wall = Json::parse(api.execute(Json{{"command", "create_wall"},
      {"args", {{"points", {{0, 0}, {6000, 0}}}, {"thickness", 160}, {"height", 2900}}}}.dump()));
  QVERIFY(wall["ok"].get<bool>());
  auto* action = f.window.findChild<QAction*>(QStringLiteral("permitWordForms"));
  QVERIFY(action);
  QString failed = QStringLiteral("no dialog");
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("permitWordTransfer"));
    auto* one = dialog->findChild<QPushButton*>(QStringLiteral("permitWordConfirmProposal"));
    auto* all = dialog->findChild<QPushButton*>(QStringLiteral("permitWordConfirmAllProposals"));
    const auto proposals = [&] { return table->findItems(QStringLiteral("案（未確認）"), Qt::MatchExactly).size(); };
    if (!table || !one || !all) failed = QStringLiteral("no table or buttons");
    else if (proposals() < 3) failed = QStringLiteral("案 rows: %1").arg(proposals());
    else if (!all->isEnabled() || one->isEnabled()) failed = QStringLiteral("buttons before a row is chosen");
    else {
      const auto article61 = table->findItems(QStringLiteral("法第61条の規定の適用"), Qt::MatchExactly);
      if (article61.isEmpty()) failed = QStringLiteral("no 法第61条 row");
      else {
        table->selectRow(article61.front()->row());
        const bool chosen = one->isEnabled();
        one->click();
        const auto outline = doc::projectOutline(modeler.document());
        const bool onlyIt = outline.count("form_building_article61") && outline.at("form_building_article61") == "not_applicable" &&
                            !outline.count("form_building_height");
        all->click();
        const auto after = doc::projectOutline(modeler.document());
        if (!chosen || !onlyIt) failed = QStringLiteral("選んだ案を確定");
        else if (!after.count("form_building_height") || after.at("form_building_height") != "2.900" ||
                 !after.count("form_designer_documents"))
          failed = QStringLiteral("案をすべて確定");
        else if (proposals() != 0 || all->isEnabled()) failed = QStringLiteral("rows after confirming: %1").arg(proposals());
        else failed.clear();
      }
    }
    dialog->reject();
  });
  action->trigger();
  QVERIFY2(failed.isEmpty(), qPrintable(failed));
  QVERIFY(modeler.undo());  // 案をすべて確定: one step
  const auto undone = doc::projectOutline(modeler.document());
  QVERIFY(!undone.count("form_building_height"));
  QVERIFY(undone.count("form_building_article61"));
}

void GuiPhase1::areaEvidenceShowsFloorAndBuildingSheets() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& modeler = f.window.modeler();
  api::CommandApi api(modeler);
  using Json = nlohmann::json;
  const auto call = [&](const char* command, Json arguments) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(arguments)}}.dump()));
  };
  QVERIFY(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const Json exterior = {{0,0},{8000,0},{8000,6000},{0,6000},{0,0}};
  for (double base : {0.0, 3000.0}) {
    QVERIFY(call("create_wall", {{"points", exterior}, {"base", base},
        {"height", 2900}, {"thickness", 160}})["ok"].get<bool>());
  }
  QVERIFY(call("create_slab", {{"outline", {{0,0},{6000,0},{6000,6000},{0,6000}}},
                                {"top", 3000}, {"thickness", 180}})["ok"].get<bool>());
  auto* action = f.window.findChild<QAction*>(QStringLiteral("areaEvidenceAction"));
  QVERIFY(action);
  bool shown = false;
  const auto directory = qEnvironmentVariable("SBR_AREA_REVIEW_DIR");
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* pages = dialog->findChild<QComboBox*>(QStringLiteral("areaEvidencePages"));
    auto* preview = dialog->findChild<QLabel*>(QStringLiteral("areaEvidencePreview"));
    if (pages && preview && pages->count() == 3 && pages->itemText(1) == QStringLiteral("2FL 床面積求積図")
        && pages->itemText(2) == QStringLiteral("建築面積求積図")) {
      pages->setCurrentIndex(1);
      shown = !preview->pixmap().isNull();
      if (shown && !directory.isEmpty()) dialog->grab().save(QDir(directory).filePath(QStringLiteral("area-evidence-preview.png")));
    }
    dialog->reject();
  });
  action->trigger();
  QVERIFY(shown);
}

void GuiPhase1::fireCompartmentReviewAssociatesTheDoorAndEquipment() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& modeler = f.window.modeler();
  api::CommandApi api(modeler);
  using Json = nlohmann::json;
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  QVERIFY(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const auto wall = call("create_wall", {{"points", {{1000,1600},{6500,1600}}}, {"height", 2900},
                                         {"thickness", 180}} );
  QVERIFY(wall["ok"].get<bool>());
  const auto host = wall["result"]["ids"][0].get<std::string>();
  QVERIFY(call("place_openings", {{"host", host}, {"face_normal", {0,-1,0}}, {"count", 1}, {"width", 900},
                                   {"height", 2050}, {"sill", 0}})["ok"].get<bool>());
  QVERIFY(call("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"},
                                                                      {"swing", "in"}}}})["ok"].get<bool>());
  f.vp->syncNow();
  f.window.setSelection({host});
  auto* action = f.window.findChild<QAction*>(QStringLiteral("fireCompartmentReviewAction"));
  QVERIFY(action);
  action->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("fireCompartmentDock"));
  QVERIFY(dock);
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("editFireCompartment"));
  auto* table = dock->findChild<QTableWidget*>(QStringLiteral("fireCompartmentRows"));
  auto* equipment = dock->findChild<QPushButton*>(QStringLiteral("editFireCompartmentEquipment"));
  auto* display = dock->findChild<QCheckBox*>(QStringLiteral("showFireCompartmentOverlay"));
  QVERIFY(edit && table && equipment && display);
  const QString directory = qEnvironmentVariable("SBR_COMPARTMENT_REVIEW_DIR");
  bool saved = false;
  sbr::test::whenWindow(0, [&] {
    auto* form = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!form) return;
    auto* mark = form->findChild<QLineEdit*>(QStringLiteral("fireCompartmentMark"));
    auto* source = form->findChild<QLineEdit*>(QStringLiteral("fireCompartmentSource"));
    auto* required = form->findChild<QComboBox*>(QStringLiteral("fireCompartmentRequired"));
    auto* buttons = form->findChild<QDialogButtonBox*>();
    if (mark && source && required && buttons) {
      mark->setText(QStringLiteral("区画A"));
      source->setText(QStringLiteral("区画設計図・令第112条"));
      required->setCurrentIndex(required->findData(QStringLiteral("specific")));
      if (!directory.isEmpty()) form->grab().save(QDir(directory).filePath(QStringLiteral("fire-compartment-registration.png")));
      buttons->button(QDialogButtonBox::Save)->click();
      saved = form->result() == QDialog::Accepted;
    }
    if (!saved) form->reject();
  });
  edit->click();
  QVERIFY(saved);
  QTRY_COMPARE(table->rowCount(), 2);
  QCOMPARE(table->item(1, 3)->text(), QStringLiteral("設備の仕様・根拠を入力"));
  table->setCurrentCell(1, 2);
  QVERIFY(equipment->isEnabled());
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{host});
  QCOMPARE(f.vp->fireCompartmentShapeCount(), std::size_t(3));
  saved = false;
  sbr::test::whenWindow(0, [&] {
    auto* form = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!form) return;
    auto* kind = form->findChild<QComboBox*>(QStringLiteral("fireCompartmentEquipmentKind"));
    auto* reference = form->findChild<QLineEdit*>(QStringLiteral("fireCompartmentEquipmentReference"));
    auto* buttons = form->findChild<QDialogButtonBox*>();
    if (kind && reference && buttons) {
      kind->setCurrentIndex(kind->findData(QStringLiteral("specific")));
      reference->setText(QStringLiteral("検証用仕様 A-10"));
      buttons->button(QDialogButtonBox::Save)->click();
      saved = form->result() == QDialog::Accepted;
    }
    if (!saved) form->reject();
  });
  equipment->click();
  QVERIFY(saved);
  QTRY_COMPARE(table->item(1, 3)->text(), QStringLiteral("仕様記録あり"));
  QCOMPARE(table->currentRow(), 1);
  if (!directory.isEmpty()) {
    QCoreApplication::processEvents();
    QVERIFY(dock->grab().save(QDir(directory).filePath(QStringLiteral("fire-compartment-panel.png"))));
    f.vp->fitAll();
    QVERIFY(f.vp->dumpImage(QDir(directory).filePath(QStringLiteral("fire-compartment-3d.png"))));
  }
  display->setChecked(false);
  QCOMPARE(f.vp->fireCompartmentShapeCount(), std::size_t(0));
  QVERIFY(modeler.undo());
  QTRY_COMPARE(table->item(1, 3)->text(), QStringLiteral("設備の仕様・根拠を入力"));
}

void GuiPhase1::fireSpreadReviewShowsTheOpeningAndInvalidatesChangedBasis() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& modeler = f.window.modeler();
  api::CommandApi api(modeler);
  using Json = nlohmann::json;
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  QVERIFY(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  QVERIFY(modeler.setProjectOutline({{"fire_zone", "quasi_fire"}}));
  const auto site = call("create_polygon", {{"points", {{0,0,0},{12000,0,0},{12000,10000,0},{0,10000,0}}}});
  QVERIFY(site["ok"].get<bool>());
  QVERIFY(call("set_site_boundary", {{"outline", site["result"]["id"]}, {"source", "test survey"}})["ok"].get<bool>());
  const auto road = [&](double width) {
    return call("set_site_road", {{"start", {0,0,0}}, {"end", {12000,0,0}},
        {"width_m", width}, {"source", "test road"}})["ok"].get<bool>();
  };
  QVERIFY(road(3));
  const auto wall = call("create_wall", {{"points", {{2000,1000},{8000,1000}}}, {"height", 2700},
                                          {"type", "exterior_siding"}, {"outside", "right"}});
  QVERIFY2(wall["ok"].get<bool>(), wall.dump().c_str());
  const auto host = wall["result"]["ids"][0].get<std::string>();
  QVERIFY(call("place_openings", {{"host", host}, {"face_normal", {0,-1,0}}, {"count", 1}, {"width", 1000},
                                   {"height", 1200}, {"sill", 800}})["ok"].get<bool>());
  QVERIFY(call("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "window"}}}})["ok"].get<bool>());
  f.vp->syncNow();
  auto* action = f.window.findChild<QAction*>(QStringLiteral("fireSpreadReviewAction"));
  QVERIFY(action);
  action->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("fireSpreadDock"));
  QVERIFY(dock);
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("editFireSpreadConditions"));
  auto* table = dock->findChild<QTableWidget*>(QStringLiteral("fireSpreadOpenings"));
  auto* display = dock->findChild<QCheckBox*>(QStringLiteral("showFireSpreadOverlay"));
  QVERIFY(edit && table && display);
  bool saved = false;
  const auto reviewDir = qEnvironmentVariable("SBR_FIRE_REVIEW_DIR");
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("fireSpreadSource"));
    auto* parallel = dialog->findChild<QCheckBox*>(QStringLiteral("fireSpreadParallelRoad"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (source && parallel && parallel->isEnabled() && buttons) {
      source->setText(QStringLiteral("確定測量図・道路台帳"));
      parallel->setChecked(true);
      if (!reviewDir.isEmpty()) dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("fire-spread-conditions.png")));
      buttons->button(QDialogButtonBox::Save)->click();
      saved = dialog->result() == QDialog::Accepted;
    }
    if (!saved) dialog->reject();
  });
  edit->click();
  QVERIFY(saved);
  QTRY_COMPARE(table->rowCount(), 1);
  QCOMPARE(table->item(0, 0)->text(), QStringLiteral("AW1"));
  QCOMPARE(table->item(0, 3)->text(), QStringLiteral("防火設備が未入力"));  // lane drawcheck §12 (G-05): none given yet
  QTRY_VERIFY(f.vp->fireSpreadShapeCount() >= 4);
  table->setCurrentCell(0, 0);
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{host});
  auto* detail = dock->findChild<QLabel*>(QStringLiteral("fireSpreadDetail"));
  QVERIFY(detail && detail->text().contains(QStringLiteral("道路中心線")));
  if (!reviewDir.isEmpty()) {
    QCoreApplication::processEvents();
    QVERIFY(dock->grab().save(QDir(reviewDir).filePath(QStringLiteral("fire-spread-panel.png"))));
    f.vp->fitAll();
    QVERIFY(f.vp->dumpImage(QDir(reviewDir).filePath(QStringLiteral("fire-spread-model.png"))));
  }
  display->setChecked(false);
  QCOMPARE(f.vp->fireSpreadShapeCount(), std::size_t(0));
  display->setChecked(true);
  QTRY_VERIFY(f.vp->fireSpreadShapeCount() >= 4);
  QVERIFY(road(4));
  QTRY_COMPARE(table->item(0, 3)->text(), QStringLiteral("要確認"));
  QCOMPARE(f.vp->fireSpreadShapeCount(), std::size_t(0));
}

void GuiPhase1::combinedHeightShowsLowestSurface() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& modeler = f.window.modeler();
  api::CommandApi api(modeler);
  using Json = nlohmann::json;
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  const auto site = call("create_polygon", {{"points", {{0,0,0},{20000,0,0},{20000,30000,0},{0,30000,0}}}});
  QVERIFY(site["ok"].get<bool>());
  QVERIFY(call("set_site_boundary", {{"outline", site["result"]["id"]}, {"source", "test site"}})["ok"].get<bool>());
  QVERIFY(call("set_site_road", {{"start", {0,0,0}}, {"end", {20000,0,0}}, {"width_m", 6},
                                {"source", "test road"}})["ok"].get<bool>());
  QVERIFY(call("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "yokohama_6"},
                                             {"source", "test map"}})["ok"].get<bool>());
  QVERIFY(modeler.setSiteNorth({0, "test survey", "2026-11-25"}));
  QVERIFY(modeler.setLevels({{"", "GL", 0}, {"", "1FL", 1}}));
  const auto roof = call("create_box", {{"origin", {14000,25000,0}}, {"width",500}, {"depth",1000},
                                        {"height",9920}, {"name", "北側の検算部材"}});
  const auto eave = call("create_box", {{"origin", {14000,2000,0}}, {"width",500}, {"depth",1000},
                                        {"height",8120}, {"name", "道路側の検算部材"}});
  QVERIFY(roof["ok"].get<bool>());
  QVERIFY(eave["ok"].get<bool>());
  const auto roofId = roof["result"]["id"].get<std::string>(), eaveId = eave["result"]["id"].get<std::string>();
  f.window.setSelection({roofId, eaveId});
  f.vp->syncNow();

  auto* open = f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
  QVERIFY(open);
  open->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  QVERIFY(phases && checks && edit);
  phases->setCurrentRow(9);
  const auto items = checks->findItems(QStringLiteral("高さ制限の合成"), Qt::MatchExactly);
  QCOMPARE(items.size(), 1);
  checks->setCurrentItem(items.front());

  const QString reviewDir = qEnvironmentVariable("SBR_COMBINED_HEIGHT_REVIEW_DIR");
  const auto sequence = modeler.document().sequence();
  QTemporaryDir csvDir;
  QVERIFY(csvDir.isValid());
  const QString csvPath = csvDir.filePath(QStringLiteral("combined-height.csv"));
  const QString standalone = csvDir.filePath(QStringLiteral("height-evidence.pdf"));
  const QString included = csvDir.filePath(QStringLiteral("drawing-set-with-height-evidence.pdf"));
  bool accepted = false, verifiedRows = false, evidenceShown = false;
  QString failure;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* show = dialog->findChild<QPushButton*>(QStringLiteral("showCombinedHeight"));
    auto* edges = dialog->findChild<QListWidget*>(QStringLiteral("neighborHeightEdges"));
    auto* diagram = dialog->findChild<QLabel*>(QStringLiteral("heightBoundaryDiagram"));
    auto* rise = dialog->findChild<QComboBox*>(QStringLiteral("combinedNorthRise"));
    auto* compare = dialog->findChild<QPushButton*>(QStringLiteral("compareCombinedHeight"));
    bool ready = compare && compare->isEnabled() && show && edges && edges->count() == 4 && diagram && rise;
    for (const auto* name : {"combinedRoadRule", "combinedNeighborRule", "combinedNorthRule", "combinedDistrictRule"}) {
      auto* box = dialog->findChild<QGroupBox*>(QString::fromLatin1(name));
      if (box) box->setChecked(true);
      else ready = false;
    }
    const std::array<std::pair<const char*, const char*>, 5> inputs{{
        {"combinedRoadZ", "6000"}, {"combinedRoadSlope", "1"}, {"combinedRoadDistance", "14"},
        {"combinedNeighborRise", "12"}, {"combinedNeighborSlope", "1"}}};
    for (const auto& [name, value] : inputs) {
      auto* field = dialog->findChild<QLineEdit*>(QString::fromLatin1(name));
      if (field) field->setText(QString::fromLatin1(value));
      else ready = false;
    }
    if (ready) {
      rise->setCurrentIndex(1);
      QTest::mouseClick(diagram, Qt::LeftButton, Qt::NoModifier, QPoint(140, 27));
      edges->item(3)->setCheckState(Qt::Checked);
      if (!reviewDir.isEmpty()) dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("combined-height-settings.png")));
      if (edges->item(2)->checkState() == Qt::Checked) {
        sbr::test::whenWindow(0, dialog, [&, dialog] {
          auto* result = qobject_cast<QDialog*>(QApplication::activeModalWidget());
          if (!result || result == dialog) return;
          auto* table = result->findChild<QTableWidget*>(QStringLiteral("combinedHeightParts"));
          auto* locate = result->findChild<QPushButton*>(QStringLiteral("showCombinedHeightPart"));
          auto* save = result->findChild<QPushButton*>(QStringLiteral("saveCombinedHeightCsv"));
          auto* evidence = result->findChild<QPushButton*>(QStringLiteral("showCombinedHeightEvidence"));
          auto* roadDisplay = result->findChild<QLineEdit*>(QStringLiteral("heightEvidenceRoadSurface"));
          if (table && locate && save && evidence && roadDisplay && roadDisplay->isEnabled() && table->rowCount() == 2 &&
              table->item(0, 2)->text() == QStringLiteral("+120.00") &&
              table->item(0, 3)->text() == QStringLiteral("道路斜線") &&
              table->item(1, 2)->text() == QStringLiteral("-80.00") &&
              table->item(1, 3)->text() == QStringLiteral("北側斜線")) {
            verifiedRows = true;
            const bool nativeDisabled = QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
            QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
            QTimer::singleShot(0, result, [&, result] {
              auto* destination = result->findChild<QFileDialog*>(QStringLiteral("combinedHeightCsvDestination"));
              if (!destination) return;
              destination->selectFile(csvPath);
              QMetaObject::invokeMethod(destination, "accept", Qt::QueuedConnection);
            });
            save->click();
            QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nativeDisabled);
            if (!reviewDir.isEmpty()) result->grab().save(QDir(reviewDir).filePath(QStringLiteral("combined-height-parts.png")));
            table->selectRow(1);
            sbr::test::whenWindow(0, result, [&, result] {
              auto* pages = qobject_cast<QDialog*>(QApplication::activeModalWidget());
              if (!pages || pages == result) return;
              auto* tabs = pages->findChild<QTabWidget*>(QStringLiteral("combinedHeightEvidenceTabs"));
              auto* pdf = pages->findChild<QPushButton*>(QStringLiteral("saveHeightEvidencePdf"));
              auto* attach = pages->findChild<QPushButton*>(QStringLiteral("attachHeightEvidence"));
              evidenceShown = tabs && tabs->count() == 4 && pdf && attach;
              if (evidenceShown) {
                QTimer::singleShot(0, pages, [&, pages] {
                  auto* destination = pages->findChild<QFileDialog*>(QStringLiteral("heightEvidencePdfDestination"));
                  if (!destination) return;
                  destination->selectFile(standalone);
                  QMetaObject::invokeMethod(destination, "accept", Qt::QueuedConnection);
                });
                QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
                pdf->click();
                QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, nativeDisabled);
                attach->click();
              }
              pages->reject();
            });
            roadDisplay->setText(QStringLiteral("-300"));
            evidence->click();
            locate->click();
          } else {
            result->reject();
          }
        });
        compare->click();
      }
    }
    accepted = dialog->result() == QDialog::Accepted;
    if (!accepted) {
      for (auto* label : dialog->findChildren<QLabel*>()) failure += QStringLiteral(" | ") + label->text();
      dialog->reject();
    }
  });
  edit->click();
  QVERIFY2(accepted, qPrintable(failure));
  QVERIFY(verifiedRows);
  QVERIFY(evidenceShown);
  QVERIFY(QFileInfo(standalone).size() > 1000);
  const int integratedPages = f.window.saveDrawingSet(included);
  QVERIFY(integratedPages > 4);
  QVERIFY(QFileInfo(included).size() > QFileInfo(standalone).size());
  if (!reviewDir.isEmpty()) {
    const QDir dir(reviewDir);
    QVERIFY(QFile::copy(standalone, dir.filePath(QStringLiteral("height-evidence.pdf"))));
    QVERIFY(QFile::copy(included, dir.filePath(QStringLiteral("drawing-set-with-height-evidence.pdf"))));
  }
  QFile csv(csvPath);
  QVERIFY(csv.open(QIODevice::ReadOnly));
  const auto csvText = QString::fromUtf8(csv.readAll());
  QVERIFY(csvText.contains(QStringLiteral("120.000000,道路斜線")));
  QVERIFY(csvText.contains(QStringLiteral("適用距離 14000.000000 mm")));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{roofId});
  // docs/318: closing the dialog keeps the study with the model (one settings step, nothing else changed).
  QCOMPARE(modeler.document().sequence(), sequence + 1);
  QVERIFY(doc::savedHeightStudy(modeler.document()));
  for (std::size_t i = 0; i < 4; ++i) QVERIFY(f.vp->combinedHeightLayerVisible(i));
  QVERIFY(!f.vp->combinedHeightLayerVisible(4));
  auto* legend = f.window.findChild<QToolBar*>(QStringLiteral("combinedHeightLegend"));
  QVERIFY(legend && legend->isVisible());
  const auto visibleKeys = [&] {
    const auto labels = legend->findChildren<QLabel*>();
    return std::count_if(labels.begin(), labels.end(), [](const auto* label) { return label->isVisible(); });
  };
  QTRY_COMPARE(visibleKeys(), 4);
  if (!reviewDir.isEmpty()) {
    const QDir dir(reviewDir);
    QVERIFY(legend->grab().save(dir.filePath(QStringLiteral("combined-height-legend.png"))));
    QVERIFY(f.vp->dumpImage(dir.filePath(QStringLiteral("combined-height-3d.png"))));
  }
  legend->actions().back()->trigger();
  QVERIFY(!legend->isVisible());
  QVERIFY(!f.vp->combinedHeightVisible());

  QVERIFY(call("create_box", {{"origin", {1000,1000,0}}, {"width",500}, {"depth",500}, {"height",500}})["ok"].get<bool>());
  f.vp->syncNow();
  QCOMPARE(f.window.saveDrawingSet(csvDir.filePath(QStringLiteral("drawing-set-after-edit.pdf"))), integratedPages - 4);
  const auto afterEdit = checks->findItems(QStringLiteral("高さ制限の合成"), Qt::MatchExactly);
  QCOMPARE(afterEdit.size(), 1);
  checks->setCurrentItem(afterEdit.front());
  bool restored = false;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* roadBox = dialog->findChild<QGroupBox*>(QStringLiteral("combinedRoadRule"));
    auto* distance = dialog->findChild<QLineEdit*>(QStringLiteral("combinedRoadDistance"));
    auto* edges = dialog->findChild<QListWidget*>(QStringLiteral("neighborHeightEdges"));
    restored = roadBox && roadBox->isChecked() && distance && distance->text() == QStringLiteral("14") &&
        edges && edges->count() == 4 && edges->item(2)->checkState() == Qt::Checked;
    dialog->reject();
  });
  edit->click();
  QVERIFY(restored);
}

void GuiPhase1::heightDistrictShowsControllingSurfaces() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& modeler = f.window.modeler();
  api::CommandApi api(modeler);
  using Json = nlohmann::json;
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  const auto site = call("create_polygon", {{"points", {{0,0,0},{20000,0,0},{20000,30000,0},
                                                        {12000,30000,0},{12000,18000,0},{0,18000,0}}}});
  QVERIFY(site["ok"].get<bool>());
  QVERIFY(call("set_site_boundary", {{"outline", site["result"]["id"]}, {"source", "架空の測量図"}})["ok"].get<bool>());
  QVERIFY(call("set_site_height_conditions", {{"zone", "mid_high_1"}, {"district", "yokohama_2"},
                                              {"source", "架空の計画図"}})["ok"].get<bool>());
  QVERIFY(modeler.setSiteNorth({0, "架空の測量図", "2026-11-25"}));
  QVERIFY(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}}));
  const auto north = call("create_box", {{"origin", {13500,23500,0}}, {"width",5000}, {"depth",2500},
                                       {"height",8000}, {"name", "北側の試算部材"}});
  const auto south = call("create_box", {{"origin", {13500,4200,0}}, {"width",4000}, {"depth",4200},
                                       {"height",12500}, {"name", "南側の試算部材"}});
  QVERIFY(north["ok"].get<bool>());
  QVERIFY(south["ok"].get<bool>());
  const auto northId = north["result"]["id"].get<std::string>();
  const auto southId = south["result"]["id"].get<std::string>();
  f.window.setSelection({northId, southId});
  f.vp->syncNow();
  auto* open = f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
  QVERIFY(open);
  open->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  QVERIFY(phases && checks && edit);
  phases->setCurrentRow(9);
  const auto districtRows = checks->findItems(QStringLiteral("横浜市の最高限高度地区"), Qt::MatchExactly);
  QCOMPARE(districtRows.size(), 1);
  checks->setCurrentItem(districtRows.front());
  QCOMPARE(edit->text(), QStringLiteral("高度地区の制限面を表示"));

  const QString reviewDir = qEnvironmentVariable("SBR_HEIGHT_DISTRICT_REVIEW_DIR");
  bool accepted = false;
  QString failure;
  const auto sequence = modeler.document().sequence();
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* edges = dialog->findChild<QListWidget*>(QStringLiteral("neighborHeightEdges"));
    auto* ground = dialog->findChild<QLineEdit*>(QStringLiteral("neighborHeightGround"));
    auto* compare = dialog->findChild<QPushButton*>(QStringLiteral("compareHeightDistrictParts"));
    auto* show = dialog->findChild<QPushButton*>(QStringLiteral("showNeighborHeight"));
    auto* results = dialog->findChild<QTableWidget*>(QStringLiteral("neighborHeightParts"));
    auto* diagram = dialog->findChild<QLabel*>(QStringLiteral("heightBoundaryDiagram"));
    if (dialog->objectName() == QStringLiteral("heightDistrictDialog") && edges && edges->count() == 6 &&
        ground && ground->text() == QStringLiteral("-500") && compare && show && results && diagram) {
      QTest::mouseClick(diagram, Qt::LeftButton, Qt::NoModifier, QPoint(170, 27));
      if (edges->item(2)->checkState() == Qt::Checked) compare->click();
      int northRow = -1;
      bool southCap = false;
      for (int row = 0; row < results->rowCount(); ++row) {
        const auto id = results->item(row, 0)->data(Qt::UserRole).toString().toStdString();
        const auto surface = results->item(row, 3)->text();
        if (id == northId && surface == QStringLiteral("北側斜線") && results->item(row, 2)->text() == QStringLiteral("+1100.00"))
          northRow = row;
        if (id == southId && surface == QStringLiteral("最高高さ")) southCap = true;
      }
      if (northRow >= 0 && southCap) {
        results->selectRow(northRow);
        if (!reviewDir.isEmpty()) dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("height-district-comparison.png")));
        show->click();
      }
    }
    accepted = dialog->result() == QDialog::Accepted;
    if (!accepted) {
      for (auto* label : dialog->findChildren<QLabel*>()) failure += QStringLiteral(" | ") + label->text();
      dialog->reject();
    }
  });
  edit->click();
  QVERIFY2(accepted, qPrintable(failure));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{northId});
  QCOMPARE(modeler.document().sequence(), sequence);
  QVERIFY(f.vp->heightDistrictVisible());
  QVERIFY(!f.vp->heightDistrictCapShape().IsNull());
  QVERIFY(!f.vp->roadHeightPlaneShape().IsNull());
  QVERIFY(!f.vp->neighborHeightBoundaryShape().IsNull());
  auto* legend = f.window.findChild<QToolBar*>(QStringLiteral("heightDistrictLegend"));
  QVERIFY(legend && legend->isVisible());
  if (!reviewDir.isEmpty()) {
    const QDir dir(reviewDir);
    QVERIFY(legend->grab().save(dir.filePath(QStringLiteral("height-district-legend.png"))));
    QVERIFY(f.vp->dumpImage(dir.filePath(QStringLiteral("height-district-3d.png"))));
  }
  legend->actions().back()->trigger();
  QVERIFY(!legend->isVisible());
  QVERIFY(!f.vp->heightDistrictVisible());
  QVERIFY(f.vp->heightDistrictCapShape().IsNull());
  QVERIFY(f.vp->roadHeightPlaneShape().IsNull());
  QVERIFY(f.vp->neighborHeightBoundaryShape().IsNull());
}

void GuiPhase1::permitWorkflowShowsGridAndPlanChecks() {
  Fixture f;
  QVERIFY(f.setUp(4000, 3000));
  auto& modeler = f.window.modeler();
  using Json = nlohmann::json;
  api::CommandApi api(modeler);
  const auto call = [&](const char* command, Json args) {
    return Json::parse(api.execute(Json{{"command", command}, {"args", std::move(args)}}.dump()));
  };
  QVERIFY(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const auto walls = call("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                           {"thickness", 200}, {"height", 3000}});
  QVERIFY(walls["ok"].get<bool>());
  QVERIFY(call("create_grid", {{"x_spacings", {8000}}, {"y_spacings", {6000}}})["ok"].get<bool>());

  auto* open = f.window.findChild<QAction*>(QStringLiteral("permitWorkflowAction"));
  QVERIFY(open);
  open->trigger();
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("permitWorkflowDock"));
  QVERIFY(dock);
  auto* phases = dock->findChild<QListWidget*>(QStringLiteral("permitWorkflowPhases"));
  auto* checks = dock->findChild<QTreeWidget*>(QStringLiteral("permitWorkflowChecks"));
  auto* details = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowDetails"));
  auto* edit = dock->findChild<QPushButton*>(QStringLiteral("permitWorkflowEdit"));
  auto* next = dock->findChild<QLabel*>(QStringLiteral("permitWorkflowNext"));
  QVERIFY(phases && checks && details && edit && next);
  const auto rowOf = [&](const QString& item) {
    for (int i = 0; i < checks->topLevelItemCount(); ++i)
      if (checks->topLevelItem(i)->text(0) == item) return checks->topLevelItem(i);
    return static_cast<QTreeWidgetItem*>(nullptr);
  };

  phases->setCurrentRow(1);
  QVERIFY(rowOf(QStringLiteral("階（レベル）")));
  QCOMPARE(rowOf(QStringLiteral("通り芯"))->text(1), QStringLiteral("入力済み"));
  auto* pin = rowOf(QStringLiteral("壁と通り芯"));
  QVERIFY(pin);
  QCOMPARE(pin->text(1), QStringLiteral("要確認"));
  QVERIFY(next->text().contains(QStringLiteral("壁と通り芯")));
  checks->setCurrentItem(pin);
  QVERIFY(details->text().contains(QStringLiteral("通り芯に付いていない壁 4 枚")));
  QVERIFY(edit->isVisible());
  edit->click();
  QCOMPARE(f.window.selection().size(), std::size_t(4));  // Lane uxwalk1: and put on the grid by the same button
  QTRY_COMPARE(rowOf(QStringLiteral("壁と通り芯"))->text(1), QStringLiteral("入力済み"));

  phases->setCurrentRow(2);
  auto* storey = rowOf(QStringLiteral("1FL の平面"));
  QVERIFY(storey);
  QCOMPARE(storey->text(1), QStringLiteral("要確認"));
  checks->setCurrentItem(storey);
  QVERIFY(details->text().contains(QStringLiteral("室を置いていない範囲 1")));
  QVERIFY(modeler.createRoom(gp_Pnt(4000, 3000, 0), "居間"));
  QTRY_COMPARE(rowOf(QStringLiteral("1FL の平面"))->text(1), QStringLiteral("入力済み"));
  QVERIFY(rowOf(QStringLiteral("面積の根拠")));

  // docs/197: stage 5 (階段): none yet, then the stair against the sizes, selectable.
  phases->setCurrentRow(4);
  QCOMPARE(rowOf(QStringLiteral("階段"))->text(1), QStringLiteral("未入力"));
  const auto stair=call("create_stair",{{"path",{{1000,1000},{1000,4500}}},{"rise",3000},{"width",800},{"handrail","both"}});
  QVERIFY(stair["ok"].get<bool>());
  QTRY_VERIFY(rowOf(QStringLiteral("照らした値")));
  QTreeWidgetItem* stairRow = nullptr;  // lane uilayout1: below what is still asked for
  for (int i = 0; i < checks->topLevelItemCount() && !stairRow; ++i)
    if (checks->topLevelItem(i)->text(1) == QStringLiteral("参考値内")) stairRow = checks->topLevelItem(i);
  QVERIFY(stairRow);
  checks->setCurrentItem(stairRow);
  QVERIFY(details->text().contains(QStringLiteral("蹴上げ")));
  edit->click();
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{stair["result"]["id"].get<std::string>()});

  // docs/198: stage 6 (屋根・庇・バルコニー): no roof yet; the building area read from the model.
  phases->setCurrentRow(5);
  QCOMPARE(rowOf(QStringLiteral("屋根"))->text(1), QStringLiteral("未入力"));
  QVERIFY(rowOf(QStringLiteral("建築面積")));
  QVERIFY(call("create_roof",{{"outline",{{0,0},{8000,0},{8000,6000},{0,6000}}},{"height",3000}})["ok"].get<bool>());
  QTRY_VERIFY(!rowOf(QStringLiteral("屋根")));
  QVERIFY(next->text().contains(QStringLiteral("屋根")));

  // docs/199: stage 7 (耐力壁): no wall calculation yet; the basis and what is not assessed.
  phases->setCurrentRow(6);
  QCOMPARE(rowOf(QStringLiteral("壁量の入力"))->text(1), QStringLiteral("未入力"));
  QVERIFY(rowOf(QStringLiteral("照らした値")));
  QVERIFY(rowOf(QStringLiteral("まだ確かめていない事")));
  // docs/358: 柱頭・柱脚 by the N value method in a row of its own: no wall calculation yet, so not evaluated, saying why.
  QCOMPARE(rowOf(QStringLiteral("柱頭・柱脚の接合（N値計算）"))->text(1), QStringLiteral("要確認"));
  checks->setCurrentItem(rowOf(QStringLiteral("柱頭・柱脚の接合（N値計算）")));
  QVERIFY(details->text().contains(QStringLiteral("壁量の計算の入力がありません")));

  // docs/200: stage 8 (基礎): no foundation yet; what is not assessed.
  phases->setCurrentRow(7);
  QCOMPARE(rowOf(QStringLiteral("基礎"))->text(1), QStringLiteral("未入力"));
  checks->setCurrentItem(rowOf(QStringLiteral("まだ確かめていない事")));
  QVERIFY(details->text().contains(QStringLiteral("地盤")));

  // docs/201: stages 9 (省エネ・設備) and 10 (立面・断面).
  phases->setCurrentRow(8);
  QCOMPARE(rowOf(QStringLiteral("適用ルート・地域"))->text(1), QStringLiteral("未入力"));
  QVERIFY(rowOf(QStringLiteral("設備")));
  phases->setCurrentRow(9);
  QCOMPARE(rowOf(QStringLiteral("地盤（GL）"))->text(1), QStringLiteral("未入力"));
  QVERIFY(rowOf(QStringLiteral("いちばん高い所（参考）")));
  QVERIFY(rowOf(QStringLiteral("断面の切る位置")));
  auto* height = rowOf(QStringLiteral("高さ制限の条件"));
  QVERIFY(height);
  QCOMPARE(height->text(1), QStringLiteral("敷地境界待ち"));
  const auto outline = call("create_polygon", {{"points", {{-2000,-2000,0},{10000,-2000,0},{10000,8000,0},{-2000,8000,0}}}});
  QVERIFY(outline["ok"].get<bool>());
  QVERIFY(call("set_site_boundary", {{"outline", outline["result"]["id"]}, {"source", "架空の測量図"}})["ok"].get<bool>());
  QTRY_COMPARE(rowOf(QStringLiteral("高さ制限の条件"))->text(1), QStringLiteral("入力不足"));
  checks->setCurrentItem(rowOf(QStringLiteral("高さ制限の条件")));
  QCOMPARE(edit->text(), QStringLiteral("高さ制限の条件を編集"));
  const QString reviewDir = qEnvironmentVariable("SBR_HEIGHT_REVIEW_DIR");
  bool saved = false;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* zone = dialog->findChild<QComboBox*>(QStringLiteral("siteHeightZone"));
    auto* district = dialog->findChild<QComboBox*>(QStringLiteral("siteHeightDistrict"));
    auto* source = dialog->findChild<QLineEdit*>(QStringLiteral("siteHeightSource"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (dialog->objectName() != QStringLiteral("siteHeightConditionsDialog") || !zone || !district || !source || !buttons) {
      dialog->reject();
      return;
    }
    zone->setCurrentIndex(zone->findData(QStringLiteral("mid_high_1")));
    district->setCurrentIndex(district->findData(QStringLiteral("yokohama_2")));
    source->setText(QStringLiteral("架空の都市計画図"));
    if (!reviewDir.isEmpty()) dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("height-conditions-dialog.png")));
    buttons->button(QDialogButtonBox::Save)->click();
    saved = dialog->result() == QDialog::Accepted;
    if (!saved) dialog->reject();
  });
  edit->click();
  QVERIFY(saved);
  QTRY_COMPARE(rowOf(QStringLiteral("高さ制限の条件"))->text(1), QStringLiteral("入力済み"));
  checks->setCurrentItem(rowOf(QStringLiteral("高さ制限の条件")));
  QVERIFY(details->text().contains(QStringLiteral("横浜市 第2種高度地区")));
  auto* districtReference = rowOf(QStringLiteral("横浜市の最高限高度地区"));
  QVERIFY(districtReference);
  QCOMPARE(districtReference->text(1), QStringLiteral("基準値"));
  checks->setCurrentItem(districtReference);
  QVERIFY(details->text().contains(QStringLiteral("最高高さ　12 m")));
  QVERIFY(details->text().contains(QStringLiteral("勾配 0.6")));
  QCOMPARE(rowOf(QStringLiteral("まだ確かめていない事"))->text(1), QStringLiteral("未評価"));
  if (!reviewDir.isEmpty()) QVERIFY(dock->grab().save(QDir(reviewDir).filePath(QStringLiteral("height-conditions-stage.png"))));

  QVERIFY(call("set_site_road", {{"start", {-2000,-2000,0}}, {"end", {10000,-2000,0}}, {"source", "架空の道路"}})["ok"].get<bool>());
  const auto part = call("create_box", {{"origin", {0,-1800,0}}, {"width",500}, {"depth",500}, {"height",3750}, {"name", "道路寄りの試算部材"}});
  const auto farther = call("create_box", {{"origin", {0,1000,0}}, {"width",500}, {"depth",500}, {"height",6000}, {"name", "敷地奥の試算部材"}});
  const auto outside = call("create_box", {{"origin", {500,2500,0}}, {"width",500}, {"depth",500}, {"height",6000}, {"name", "適用端より奥の部材"}});
  QVERIFY(part["ok"].get<bool>());
  QVERIFY(farther["ok"].get<bool>());
  QVERIFY(outside["ok"].get<bool>());
  const auto partId = part["result"]["id"].get<std::string>();
  const auto fartherId = farther["result"]["id"].get<std::string>();
  f.window.setSelection({fartherId, partId, outside["result"]["id"].get<std::string>()});
  auto* roadPlane = rowOf(QStringLiteral("道路側の斜線試算"));
  QVERIFY(roadPlane);
  checks->setCurrentItem(roadPlane);
  bool compared = false;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* edgeHeight = dialog->findChild<QLineEdit*>(QStringLiteral("roadPlaneEdgeHeight"));
    auto* datumButton = dialog->findChild<QPushButton*>(QStringLiteral("roadHeightDatumButton"));
    auto* slope = dialog->findChild<QLineEdit*>(QStringLiteral("roadPlaneSlope"));
    auto* width = dialog->findChild<QLineEdit*>(QStringLiteral("roadPlaneWidth"));
    auto* distance = dialog->findChild<QLineEdit*>(QStringLiteral("roadPlaneApplicationDistance"));
    auto* lookup = dialog->findChild<QPushButton*>(QStringLiteral("roadHeightTableButton"));
    auto* setback = dialog->findChild<QLineEdit*>(QStringLiteral("roadPlaneBuildingSetback"));
    auto* measure = dialog->findChild<QPushButton*>(QStringLiteral("measureRoadSetbackButton"));
    auto* status = dialog->findChild<QLabel*>(QStringLiteral("roadPlaneStatus"));
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("roadPlaneResults"));
    if (edgeHeight && datumButton && slope && width && distance && lookup && setback && measure && status && table) {
      bool reviewedTable = false;
      sbr::test::whenWindow(0, dialog, [&] {
        auto* reference = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!reference || reference == dialog) return;
        auto* limit = reference->findChild<QLineEdit*>(QStringLiteral("roadHeightFloorAreaLimit"));
        auto* values = reference->findChild<QLabel*>(QStringLiteral("roadHeightTableResult"));
        if (limit && values) {
          for (auto* button : reference->findChildren<QPushButton*>()) {
            if (button->text() != QStringLiteral("勾配と適用距離に入力")) continue;
            const bool disabledForEmpty = !button->isEnabled();
            limit->setText(QStringLiteral("200"));
            reviewedTable = disabledForEmpty && button->isEnabled() &&
                            values->text().contains(QStringLiteral("第1項")) &&
                            values->text().contains(QStringLiteral("適用距離 20 m"));
            if (!reviewDir.isEmpty())
              reference->grab().save(QDir(reviewDir).filePath(QStringLiteral("road-height-table.png")));
            if (reviewedTable) {
              button->click();
              return;
            }
          }
        }
        reference->reject();
      });
      lookup->click();
      reviewedTable = reviewedTable && slope->text() == QStringLiteral("1.25") &&
                      distance->text() == QStringLiteral("20");
      edgeHeight->setText(QStringLiteral("3000"));
      width->setText(QStringLiteral("12"));
      QPushButton* calculate = nullptr;
      QPushButton* locate = nullptr;
      for (auto* button : dialog->findChildren<QPushButton*>()) {
        if (button->text() == QStringLiteral("試算")) calculate = button;
        if (button->text() == QStringLiteral("3Dで見る")) locate = button;
      }
      if (!calculate || !locate) {
        dialog->reject();
        return;
      }
      calculate->click();
      const bool wideRoadBlocked = table->rowCount() == 0 && !locate->isEnabled() &&
                                   status->text().contains(QStringLiteral("道路幅員12 m以上"));
      width->setText(QStringLiteral("6"));
      bool reviewedDatum = false;
      sbr::test::whenWindow(0, dialog, [&] {
        auto* datum = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!datum || datum == dialog) return;
        auto* road = datum->findChild<QLineEdit*>(QStringLiteral("roadHeightRoadCenterZ"));
        auto* ground = datum->findChild<QLineEdit*>(QStringLiteral("roadHeightSiteGroundZ"));
        auto* values = datum->findChild<QLabel*>(QStringLiteral("roadHeightDatumResult"));
        if (road && ground && values) {
          for (auto* button : datum->findChildren<QPushButton*>()) {
            if (button->text() != QStringLiteral("この高さを使う")) continue;
            road->setText(QStringLiteral("-5000"));
            const bool disabledUntilGroundEntered = !button->isEnabled();
            ground->setText(QStringLiteral("-3000"));
            reviewedDatum = disabledUntilGroundEntered && button->isEnabled() &&
                            values->text().contains(QStringLiteral("+500 mm")) &&
                            values->text().contains(QStringLiteral("Z 3000 mm"));
            if (!reviewDir.isEmpty())
              datum->grab().save(QDir(reviewDir).filePath(QStringLiteral("road-height-datum.png")));
            if (reviewedDatum) {
              button->click();
              return;
            }
          }
        }
        datum->reject();
      });
      datumButton->click();
      reviewedDatum = reviewedDatum && edgeHeight->text() == QStringLiteral("3000");
      width->setText(QStringLiteral("5.9"));
      calculate->click();
      const bool staleDatumBlocked = table->rowCount() == 0 && !locate->isEnabled() &&
                                     status->text().contains(QStringLiteral("道路幅員または勾配が変わりました"));
      width->setText(QStringLiteral("6"));
      calculate->click();
      const bool referenceApplied = table->rowCount() == 3 && locate->isEnabled() &&
                                    status->text().contains(QStringLiteral("起点から 20 m まで")) &&
                                    status->text().contains(QStringLiteral("限度 200%"));
      distance->setText(QStringLiteral("9.25"));
      calculate->click();
      compared = reviewedTable && wideRoadBlocked && reviewedDatum && staleDatumBlocked && referenceApplied &&
                 table->rowCount() == 3 && table->item(0, 1)->text() == QStringLiteral("超過 500.0 mm") &&
                 table->item(1, 1)->text() == QStringLiteral("余裕 750.0 mm") &&
                 table->item(2, 1)->text() == QStringLiteral("適用範囲外");
      const auto reviewSetback = [&](bool accept) {
        bool reviewed = false;
        sbr::test::whenWindow(0, dialog, [&] {
          auto* candidate = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
          if (!candidate) return;
          reviewed = candidate->objectName() == QStringLiteral("roadSetbackCandidateDialog") &&
                     candidate->text().contains(QStringLiteral("0.2 m")) &&
                     candidate->text().contains(QStringLiteral("道路寄りの試算部材"));
          for (auto* button : candidate->buttons()) {
            if (candidate->buttonRole(button) != (accept ? QMessageBox::AcceptRole : QMessageBox::RejectRole))
              continue;
            if (accept && !reviewDir.isEmpty())
              candidate->grab().save(QDir(reviewDir).filePath(QStringLiteral("road-building-setback-candidate.png")));
            button->click();
            return;
          }
          candidate->reject();
        });
        measure->click();
        return reviewed;
      };
      const bool declined = reviewSetback(false) && setback->text().isEmpty() &&
                            locate->isEnabled() && table->rowCount() == 3;
      const bool adopted = reviewSetback(true) && setback->text() == QStringLiteral("0.2") &&
                           !locate->isEnabled() && table->rowCount() == 0;
      compared = compared && declined && adopted;
      calculate->click();
      compared = compared && table->rowCount() == 3 && table->item(0, 1)->text() == QStringLiteral("超過 250.0 mm") &&
                 table->item(1, 1)->text() == QStringLiteral("余裕 1000.0 mm") &&
                 table->item(2, 1)->text() == QStringLiteral("適用範囲外") &&
                 status->text().contains(QStringLiteral("斜線は 0.25 m 上がります")) &&
                 status->text().contains(QStringLiteral("敷地側の道路境界から 3.05 m"));
      if (!reviewDir.isEmpty()) dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("road-height-plane.png")));
      if (compared && locate->isEnabled()) {
        table->selectRow(1);
        locate->click();
      }
    }
    if (dialog->result() != QDialog::Accepted) dialog->reject();
  });
  edit->click();
  QVERIFY(compared);
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{fartherId});
  const TopoDS_Shape plane = f.vp->roadHeightPlaneShape();
  QVERIFY(!plane.IsNull());
  const auto planeBounds = geom::exactBounds(plane);
  QVERIFY(std::abs(planeBounds.CornerMax().Y() - 1050) < 0.001);
  QVERIFY(std::abs(planeBounds.CornerMin().Z() - 3250) < 0.001);
  if (!reviewDir.isEmpty()) QVERIFY(f.vp->dumpImage(QDir(reviewDir).filePath(QStringLiteral("road-height-plane-3d.png"))));
  auto* hidePlane = f.window.findChild<QAction*>(QStringLiteral("hideRoadHeightPlaneAction"));
  QVERIFY(hidePlane && hidePlane->isEnabled());
  hidePlane->trigger();
  QVERIFY(f.vp->roadHeightPlaneShape().IsNull());
  f.vp->setRoadHeightPlane(plane);
  QVERIFY(modeler.move({fartherId}, gp_Vec(0,500,0)));
  f.vp->syncNow();
  QVERIFY(f.vp->roadHeightPlaneShape().IsNull());

  const auto concave = call("create_polygon", {{"points", {{-3000,-3400,-1000},{11000,-3400,-1000},{11000,4100,-1000},
                                                            {6100,4100,-1000},{6100,8300,-1000},{-3000,8300,-1000}}}});
  QVERIFY(concave["ok"].get<bool>());
  QVERIFY(call("set_site_boundary", {{"outline", concave["result"]["id"]}, {"source", "架空の敷地"}})["ok"].get<bool>());
  const auto registeredRoad = call("set_site_road", {{"start", {-3000,-3400,-1000}}, {"end", {11000,-3400,-1000}}, {"source", "架空の道路"}});
  QVERIFY2(registeredRoad["ok"].get<bool>(), registeredRoad.dump().c_str());
  f.vp->syncNow();
  auto* neighborRow = rowOf(QStringLiteral("隣地斜線"));
  QVERIFY(neighborRow);
  checks->setCurrentItem(neighborRow);
  f.window.setSelection({partId, fartherId});
  bool neighborAccepted = false;
  QString neighborFailure;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* edges = dialog->findChild<QListWidget*>(QStringLiteral("neighborHeightEdges"));
    auto* ground = dialog->findChild<QLineEdit*>(QStringLiteral("neighborHeightGround"));
    auto* base = dialog->findChild<QLineEdit*>(QStringLiteral("neighborHeightBase"));
    auto* slope = dialog->findChild<QLineEdit*>(QStringLiteral("neighborHeightSlope"));
    auto* show = dialog->findChild<QPushButton*>(QStringLiteral("showNeighborHeight"));
    auto* compare = dialog->findChild<QPushButton*>(QStringLiteral("compareNeighborHeightParts"));
    auto* results = dialog->findChild<QTableWidget*>(QStringLiteral("neighborHeightParts"));
    neighborFailure = QStringLiteral("dialog=%1, edge count=%2").arg(dialog->objectName()).arg(edges ? edges->count() : -1);
    if (edges && edges->count() == 6 && ground && base && slope && show && compare && results) {
      int excludedRoads = 0;
      for (int i = 0; i < edges->count(); ++i) {
        auto* item = edges->item(i);
        if (!(item->flags() & Qt::ItemIsEnabled)) ++excludedRoads;
        else if (i == 2 || i == 3) item->setCheckState(Qt::Checked);
      }
      ground->setText(QStringLiteral("0"));
      base->setText(QStringLiteral("3"));
      slope->setText(QStringLiteral("0.6"));
      if (!reviewDir.isEmpty()) dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("neighbor-height-edges.png")));
      neighborFailure += QStringLiteral(", excluded roads=%1").arg(excludedRoads);
      if (excludedRoads == 1) {
        compare->click();
        for (int row = 0; row < results->rowCount(); ++row) {
          if (results->item(row, 0)->data(Qt::UserRole).toString().toStdString() != fartherId) continue;
          results->selectRow(row);
          if (!reviewDir.isEmpty())
            dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("neighbor-height-parts.png")));
          if (results->isVisible() && results->item(row, 1) && results->item(row, 2) && results->rowCount() == 2)
            show->click();
          break;
        }
      }
      neighborAccepted = dialog->result() == QDialog::Accepted;
      if (!neighborAccepted)
        for (auto* label : dialog->findChildren<QLabel*>()) neighborFailure += QStringLiteral(" | ") + label->text();
    }
    if (!neighborAccepted) dialog->reject();
  });
  edit->click();
  QVERIFY2(neighborAccepted, qPrintable(neighborFailure));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{fartherId});
  QVERIFY(!f.vp->roadHeightPlaneShape().IsNull());
  QVERIFY(!f.vp->neighborHeightBoundaryShape().IsNull());
  if (!reviewDir.isEmpty()) QVERIFY(f.vp->dumpImage(QDir(reviewDir).filePath(QStringLiteral("neighbor-height-3d.png"))));
  QVERIFY(hidePlane->isEnabled());
  hidePlane->trigger();
  QVERIFY(f.vp->roadHeightPlaneShape().IsNull());
  QVERIFY(f.vp->neighborHeightBoundaryShape().IsNull());

  const auto eastRoad = call("set_site_road", {{"start", {11000,-3400,-1000}}, {"end", {11000,4100,-1000}},
                                               {"source", "架空の道路"}, {"width_m", 3}});
  QVERIFY2(eastRoad["ok"].get<bool>(), eastRoad.dump().c_str());
  QVERIFY(modeler.setSiteNorth({90, "架空の測量図", "2026-11-25"}));
  f.vp->syncNow();
  phases->setCurrentRow(8);
  phases->setCurrentRow(9);
  auto* northRow = rowOf(QStringLiteral("北側斜線"));
  QVERIFY(northRow);
  checks->setCurrentItem(northRow);
  QCOMPARE(edit->text(), QStringLiteral("北側斜線を表示"));
  f.window.setSelection({partId, fartherId});
  bool northAccepted = false;
  QString northFailure;
  sbr::test::whenWindow(0, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* edges = dialog->findChild<QListWidget*>(QStringLiteral("neighborHeightEdges"));
    auto* ground = dialog->findChild<QLineEdit*>(QStringLiteral("neighborHeightGround"));
    auto* base = dialog->findChild<QLineEdit*>(QStringLiteral("neighborHeightBase"));
    auto* slope = dialog->findChild<QLineEdit*>(QStringLiteral("neighborHeightSlope"));
    auto* show = dialog->findChild<QPushButton*>(QStringLiteral("showNeighborHeight"));
    auto* compare = dialog->findChild<QPushButton*>(QStringLiteral("compareNorthHeightParts"));
    auto* results = dialog->findChild<QTableWidget*>(QStringLiteral("neighborHeightParts"));
    northFailure = QStringLiteral("dialog=%1, edges=%2").arg(dialog->objectName()).arg(edges ? edges->count() : -1);
    if (dialog->objectName() == QStringLiteral("northHeightDialog") && edges && edges->count() == 6 &&
        ground && base && slope && slope->isReadOnly() && slope->text() == QStringLiteral("1.25") && show && compare && results) {
      edges->item(3)->setCheckState(Qt::Checked);
      ground->setText(QStringLiteral("-3000"));
      base->setText(QStringLiteral("5"));
      compare->click();
      if (results->isVisible() && results->rowCount() == 2) {
        for (int row = 0; row < results->rowCount(); ++row) {
          if (results->item(row, 0)->data(Qt::UserRole).toString().toStdString() != partId) continue;
          results->selectRow(row);
          if (!reviewDir.isEmpty())
            dialog->grab().save(QDir(reviewDir).filePath(QStringLiteral("north-height-parts.png")));
          show->click();
          break;
        }
      }
      northAccepted = dialog->result() == QDialog::Accepted;
    }
    if (!northAccepted) {
      for (auto* label : dialog->findChildren<QLabel*>()) northFailure += QStringLiteral(" | ") + label->text();
      dialog->reject();
    }
  });
  edit->click();
  QVERIFY2(northAccepted, qPrintable(northFailure));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{partId});
  QVERIFY(!f.vp->roadHeightPlaneShape().IsNull());
  const auto northLine = f.vp->neighborHeightBoundaryShape();
  QVERIFY(!northLine.IsNull());
  QVERIFY(std::abs(geom::exactBounds(northLine).CornerMax().X() - 14000) < 0.01);
  if (!reviewDir.isEmpty()) QVERIFY(f.vp->dumpImage(QDir(reviewDir).filePath(QStringLiteral("north-height-3d.png"))));
  hidePlane->trigger();
  QVERIFY(f.vp->neighborHeightBoundaryShape().IsNull());

  // docs/202: stages 11 (一式の突合せ) and 12 (申請用出力, on hold).
  phases->setCurrentRow(10);
  QVERIFY(rowOf(QStringLiteral("2 通り芯")));
  QVERIFY(rowOf(QStringLiteral("建具の符号")));
  phases->setCurrentRow(11);
  QCOMPARE(rowOf(QStringLiteral("申請用出力"))->text(1), QStringLiteral("保留"));
  QCOMPARE(rowOf(QStringLiteral("検討用の出力"))->text(1), QStringLiteral("出せます"));
}

// Request "線の移動コピー・等間隔配列・等分割": a selected line copied with
// Move + Ctrl and a typed distance, then "*5", "*3", "/3", "/5" typed right
// after; one edge of a solid copied without changing the solid; the left
// edge of a face copied to its right edge and "/3" divides the face.
void GuiPhase1::copySelectedEdgeArrays() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId line = *m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(0, 1000, 0)});
  f.vp->syncNow();
  auto xs = [&] {
    std::multiset<long> out;
    for (const doc::Object& o : m.document().objects()) {
      if (o.kind() != doc::ObjectKind::Curve) continue;
      Bnd_Box b = geom::exactBounds(m.document().worldShape(o));
      out.insert(std::lround(b.CornerMin().X()));
    }
    return out;
  };
  auto copyBy = [&](const gp_Pnt& on, double distance, const gp_Pnt& towards) {
    f.window.activateTool(MainWindow::ToolId::Select);
    click(f.vp, f.vp->toWidget(on));
    QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
    f.window.activateTool(MainWindow::ToolId::Move);
    click(f.vp, f.vp->toWidget(on));
    QTest::keyClick(f.vp, Qt::Key_Control);
    move(f.vp, f.vp->toWidget(towards));
    type(f.vp, QString::number(distance));
  };
  // A01, A03: 600 then *5 (6 lines), then *3 replaces it (4 lines).
  const std::size_t steps = m.history().undoCount();
  copyBy(gp_Pnt(0, 500, 0), 600, gp_Pnt(1200, 700, 0));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  type(f.vp, QStringLiteral("*5"));
  QCOMPARE(xs(), (std::multiset<long>{0, 600, 1200, 1800, 2400, 3000}));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("元を含め 6")), qPrintable(f.window.statusText()));
  type(f.vp, QStringLiteral("3*"));
  QCOMPARE(xs(), (std::multiset<long>{0, 600, 1200, 1800}));
  // /3 divides the first 600; /5 too, not what *3 made.
  type(f.vp, QStringLiteral("/3"));
  QCOMPARE(xs(), (std::multiset<long>{0, 200, 400, 600}));
  type(f.vp, QStringLiteral("x5"));
  QCOMPARE(xs(), (std::multiset<long>{0, 600, 1200, 1800, 2400, 3000}));
  // A12: nonsense keeps what is there.
  type(f.vp, QStringLiteral("/0"));
  QVERIFY(!f.window.lastError().isEmpty());
  QCOMPARE(xs(), (std::multiset<long>{0, 600, 1200, 1800, 2400, 3000}));
  f.window.clearLastError();
  QCOMPARE(m.history().undoCount(), steps + 1);  // one step all along
  QVERIFY(m.undo());
  QCOMPARE(xs(), (std::multiset<long>{0}));

  // A02 / A04: 3000 then /3, then /5: the same 3000 in five.
  copyBy(gp_Pnt(0, 500, 0), 3000, gp_Pnt(1200, 700, 0));
  type(f.vp, QStringLiteral("/3"));
  QCOMPARE(xs(), (std::multiset<long>{0, 1000, 2000, 3000}));
  type(f.vp, QStringLiteral("5/"));
  QCOMPARE(xs(), (std::multiset<long>{0, 600, 1200, 1800, 2400, 3000}));
  QVERIFY(m.undo());
  QVERIFY(m.document().find(line));

  // A07: one edge of a solid: copied as a line, the solid unchanged.
  const doc::ObjectId box = f.box(5000, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  const double volume = geom::volume(m.document().worldShape(box));
  copyBy(gp_Pnt(5500, 0, 1000), 2000, gp_Pnt(5500, -1500, 1000));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(geom::volume(m.document().worldShape(box)) - volume) < 1e-6);
  QCOMPARE(m.document().objects().size(), std::size_t(3));  // line, box, the copied edge
}

// Report: a line copied with Move + Ctrl to the far edge of a box side,
// then "/3": the box went back to a flat face and picking stopped. The copy
// on the far edge records nothing (the edge is there), so typing "/3" must
// not take back the step before it (the box's push/pull).
void GuiPhase1::copyOntoEdgeThenDivideKeepsSolid() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 3000, 1000, 1000);
  f.vp->syncNow();
  const std::size_t steps = m.history().undoCount();
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 500)));  // the front's left edge
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  f.window.activateTool(MainWindow::ToolId::Move);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 500)));
  QTest::keyClick(f.vp, Qt::Key_Control);
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 500)));
  type(f.vp, QStringLiteral("3000"));  // onto the right edge: nothing new
  QCOMPARE(m.history().undoCount(), steps);
  type(f.vp, QStringLiteral("/3"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const TopoDS_Shape solid = m.document().worldShape(*m.document().find(box));
  QVERIFY(std::abs(geom::volume(solid) - 3e9) < 1.0);
  int faces = 0;
  for (TopExp_Explorer e(solid, TopAbs_FACE); e.More(); e.Next()) ++faces;
  QCOMPARE(faces, 8);  // the front in three
  QCOMPARE(m.history().undoCount(), steps + 1);
  // Everything is picked again: the front's parts, the top, the side.
  f.window.activateTool(MainWindow::ToolId::Select);
  for (const gp_Pnt& p : {gp_Pnt(500, 0, 500), gp_Pnt(1500, 0, 500), gp_Pnt(1500, 500, 1000), gp_Pnt(3000, 500, 500)}) {
    click(f.vp, f.vp->toWidget(gp_Pnt(6000, -3000, 0)));
    click(f.vp, f.vp->toWidget(p));
    QVERIFY2(f.window.elementSelection().size() == 1,
             qPrintable(QStringLiteral("nothing picked at %1 %2 %3").arg(p.X()).arg(p.Y()).arg(p.Z())));
  }
  // The middle part pushed out on its own.
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 500)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, -300, 500)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(box))) - 3.5e9) < 1.0);
  QVERIFY(m.undo());
  QVERIFY(m.undo());
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(box))) - 3e9) < 1.0);
}

// W0 / LINE-05, SC03: a line started on an edge and given its length by
// typing reaches the opposite edge and divides the face (the chain ends
// there); typing the closing side closes the loop. Nothing reads the
// finished chain afterwards, no stray rubber band, one undo step each.
void GuiPhase1::typedLengthSplitsOrClosesSafely() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 3000, 1000, 1000);
  f.vp->syncNow();
  auto faceCount = [&](const doc::ObjectId& id) {
    int n = 0;
    for (TopExp_Explorer e(m.document().worldShape(*m.document().find(id)), TopAbs_FACE); e.More(); e.Next()) ++n;
    return n;
  };
  f.window.activateTool(MainWindow::ToolId::Line);
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 1000)));  // the top's front edge
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 600, 1000)));  // across the top
  type(f.vp, QStringLiteral("1000"));                    // to the back edge
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(faceCount(box), 7);  // the top in two
  QCOMPARE(m.history().undoCount(), steps + 1);
  // The chain ended: moving and typing again start nothing by themselves.
  move(f.vp, f.vp->toWidget(gp_Pnt(2500, 600, 1000)));
  type(f.vp, QStringLiteral("500"));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QVERIFY(!f.window.lastError().isEmpty());  // says to click a start first
  f.window.clearLastError();

  // A loose face divided the same way (its own object per part).
  const auto face = m.createRectangle(geom::SketchPlane::ground(), 2000, 1000);
  QVERIFY(face.ok());
  f.vp->syncNow();
  QTest::keyClick(f.vp, Qt::Key_Escape);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, 400, 0)));
  type(f.vp, QStringLiteral("1000"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  int faces = 0;
  for (const doc::Object& o : m.document().objects()) faces += o.kind() == doc::ObjectKind::Face;
  QCOMPARE(faces, 2);

  // Typed sides closing a loop: a face, and the chain is done.
  QTest::keyClick(f.vp, Qt::Key_Escape);
  const std::size_t before = m.document().objects().size();
  click(f.vp, f.vp->toWidget(gp_Pnt(5000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(5400, 0, 0)));
  type(f.vp, QStringLiteral("1000"));
  move(f.vp, f.vp->toWidget(gp_Pnt(6000, 400, 0)));
  type(f.vp, QStringLiteral("1000"));
  move(f.vp, f.vp->toWidget(gp_Pnt(5600, 1000, 0)));
  type(f.vp, QStringLiteral("1000"));
  move(f.vp, f.vp->toWidget(gp_Pnt(5000, 600, 0)));
  type(f.vp, QStringLiteral("1000"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), before + 1);
  QCOMPARE(m.document().objects().back().kind(), doc::ObjectKind::Face);
  QVERIFY(std::abs(geom::area(m.document().worldShape(m.document().objects().back())) - 1e6) < 1.0);
}

// W1 / CLIP-01/02, SEL-01, SC18: a face or an edge picked on a box is what
// Ctrl+C / Ctrl+X / Move+Ctrl take, never the whole box; grouping only part
// of an object is refused rather than grouping all of it.
void GuiPhase1::cutCopyAndMoveCopyTakeOnlyPickedElements() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  auto kinds = [&](doc::ObjectKind k) {
    int n = 0;
    for (const doc::Object& o : m.document().objects()) n += o.kind() == k;
    return n;
  };
  auto faces = [&](const doc::ObjectId& id) {
    int n = 0;
    for (TopExp_Explorer e(m.document().worldShape(*m.document().find(id)), TopAbs_FACE); e.More(); e.Next()) ++n;
    return n;
  };
  f.window.activateTool(MainWindow::ToolId::Select);
  const std::size_t steps = m.history().undoCount();

  // Ctrl+X on the top face: that face goes (the box opens), the rest stays.
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QVERIFY(f.window.cutSelection());
  QVERIFY(m.document().find(box));
  QCOMPARE(faces(box), 5);
  QCOMPARE(m.history().undoCount(), steps + 1);
  // Pasted where it was: it closes the box again (one solid, no loose face).
  QVERIFY(f.window.pasteInPlace());
  QCOMPARE(kinds(doc::ObjectKind::Face), 0);
  QCOMPARE(kinds(doc::ObjectKind::Solid), 1);
  QCOMPARE(kinds(doc::ObjectKind::Shell), 0);
  QVERIFY(m.undo());
  QVERIFY(m.undo());
  QCOMPARE(faces(box), 6);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(box))) - 1e9) < 1.0);

  // Ctrl+C on one edge, pasted elsewhere: a line; the box as it was.
  f.vp->syncNow();
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, -3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 1000)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QVERIFY(f.window.copySelection());
  f.window.activateTool(MainWindow::ToolId::Paste);
  click(f.vp, f.vp->toWidget(gp_Pnt(2500, -2000, 0)));
  QCOMPARE(kinds(doc::ObjectKind::Curve), 1);
  QCOMPARE(kinds(doc::ObjectKind::Solid), 1);
  QCOMPARE(faces(box), 6);

  // Move + Ctrl on the top face: a copy of that face, the box unchanged.
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, -3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  f.window.activateTool(MainWindow::ToolId::Move);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  QTest::keyClick(f.vp, Qt::Key_Control);
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 2000, 1000)));
  type(f.vp, QStringLiteral("2000"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(kinds(doc::ObjectKind::Face), 1);
  QCOMPARE(kinds(doc::ObjectKind::Solid), 1);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(box))) - 1e9) < 1.0);

  // Grouping just a face of the box: refused, nothing changes.
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, -3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 500)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  const std::size_t objects = m.document().objects().size();
  f.window.clearLastError();
  for (QAction* a : f.window.findChildren<QAction*>()) {
    if (a->text() == QStringLiteral("グループ化")) {
      a->trigger();
      break;
    }
  }
  QVERIFY(!f.window.lastError().isEmpty());
  QCOMPARE(m.document().objects().size(), objects);
}

// W2 / NUM-02..05, SC02: a rectangle typed 2000,1000, then "3000," (width
// only), ",1500" (depth only) keeps its first corner and the other side;
// a negative value turns that side over; units, the keypad and an IME's
// full-width digits read the same; garbage changes nothing; all of it one
// undo step.
void GuiPhase1::rectangleOneSideSignsAndReentry() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  const std::size_t steps = m.history().undoCount();
  auto bounds = [&] {
    return geom::exactBounds(m.document().worldShape(m.document().objects().back()));
  };
  auto same = [](double a, double b) { return std::abs(a - b) < 1e-6; };
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 800, 0)));
  type(f.vp, QStringLiteral("2000,1000"));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  Bnd_Box b = bounds();
  QVERIFY(same(b.CornerMax().X(), 2000) && same(b.CornerMax().Y(), 1000));
  type(f.vp, QStringLiteral("3000,"));
  b = bounds();
  QVERIFY2(same(b.CornerMin().X(), 0) && same(b.CornerMax().X(), 3000) && same(b.CornerMax().Y(), 1000),
           qPrintable(QStringLiteral("%1 %2").arg(b.CornerMax().X()).arg(b.CornerMax().Y())));
  type(f.vp, QStringLiteral(",1500"));
  b = bounds();
  QVERIFY(same(b.CornerMax().X(), 3000) && same(b.CornerMax().Y(), 1500) && same(b.CornerMin().Y(), 0));
  // Units.
  type(f.vp, QStringLiteral("300cm,1.5m"));
  b = bounds();
  QVERIFY(same(b.CornerMax().X(), 3000) && same(b.CornerMax().Y(), 1500));
  // Garbage and zero: nothing changes. Garbage goes into the box itself:
  // letters typed in the view are tool shortcuts (on Windows "a" switched
  // to the arc tool before the value was entered).
  f.window.measurementBox()->setText(QStringLiteral("3000,abc"));
  QTest::keyClick(f.window.measurementBox(), Qt::Key_Return);
  QTest::qWait(50);
  QVERIFY(!f.window.lastError().isEmpty());
  f.window.clearLastError();
  type(f.vp, QStringLiteral("0,"));
  QVERIFY(!f.window.lastError().isEmpty());
  f.window.clearLastError();
  b = bounds();
  QVERIFY(same(b.CornerMax().X(), 3000) && same(b.CornerMax().Y(), 1500));
  // A negative width: the other side of the first corner.
  type(f.vp, QStringLiteral("-3000,"));
  b = bounds();
  QVERIFY2(same(b.CornerMin().X(), -3000) && same(b.CornerMax().X(), 0),
           qPrintable(QStringLiteral("%1 %2").arg(b.CornerMin().X()).arg(b.CornerMax().X())));
  QCOMPARE(m.history().undoCount(), steps + 1);  // one step all along
  QCOMPARE(m.document().objects().size(), std::size_t(1));

  // The keypad, while drawing: one side typed, the other from the cursor.
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 5000, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1200, 5600, 0)));
  for (const char c : std::string("2500,")) {
    QTest::keyClick(f.vp, c, c == ',' ? Qt::NoModifier : Qt::KeypadModifier);
  }
  QTest::keyClick(f.vp, Qt::Key_Enter, Qt::KeypadModifier);
  QTest::qWait(50);
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  b = bounds();
  QVERIFY2(same(b.CornerMax().X() - b.CornerMin().X(), 2500) && b.CornerMax().Y() > 5000 + 100,
           qPrintable(QStringLiteral("%1 %2").arg(b.CornerMax().X()).arg(b.CornerMax().Y())));
  // An IME's full-width entry in the box.
  f.window.measurementBox()->setText(QStringLiteral("３０００，１０００"));
  QTest::keyClick(f.window.measurementBox(), Qt::Key_Return);
  QTest::qWait(50);
  b = bounds();
  QVERIFY2(same(b.CornerMax().X() - b.CornerMin().X(), 3000) && same(b.CornerMax().Y() - b.CornerMin().Y(), 1000),
           qPrintable(QStringLiteral("%1 %2 %3").arg(b.CornerMax().X()).arg(b.CornerMax().Y()).arg(f.window.lastError())));
  // Undo: the second rectangle (with its revisions) in one step.
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(1));

  // Move: a negative distance goes the other way, typed while moving or
  // right after; zero changes nothing.
  const doc::ObjectId moved = m.document().objects().front().id;
  f.window.setSelection({moved});
  f.window.activateTool(MainWindow::ToolId::Move);
  f.window.setSelection({moved});
  const double x0 = geom::exactBounds(m.document().worldShape(*m.document().find(moved))).CornerMin().X();
  click(f.vp, f.vp->toWidget(gp_Pnt(-3000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(-2000, 0, 0)));
  type(f.vp, QStringLiteral("-500"));
  double x1 = geom::exactBounds(m.document().worldShape(*m.document().find(moved))).CornerMin().X();
  QVERIFY2(std::abs((x1 - x0) + 500) < 1.0, qPrintable(QString::number(x1 - x0)));
  type(f.vp, QStringLiteral("-800"));  // re-entered: still the other way
  x1 = geom::exactBounds(m.document().worldShape(*m.document().find(moved))).CornerMin().X();
  QVERIFY2(std::abs((x1 - x0) + 800) < 1.0, qPrintable(QString::number(x1 - x0)));
  f.window.clearLastError();
  type(f.vp, QStringLiteral("0"));
  QVERIFY(!f.window.lastError().isEmpty());
  x1 = geom::exactBounds(m.document().worldShape(*m.document().find(moved))).CornerMin().X();
  QVERIFY(std::abs((x1 - x0) + 800) < 1.0);
}

// W3 / CAM-01, SC17: while the middle button orbits, pressing the left
// one pans; neither press nor release reaches the line tool (no stray
// point), and the start point, direction and typed length carry on.
void GuiPhase1::middleLeftPanAddsNoPoint() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(800, 0, 0)));
  doc::CameraState before, after;
  f.vp->storeCamera(before);
  const QPoint a = f.vp->toWidget(gp_Pnt(800, 0, 0));
  const QPoint b = a + QPoint(120, 60);
  send(f.vp, QEvent::MouseButtonPress, a, Qt::MiddleButton, Qt::MiddleButton);
  send(f.vp, QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::MiddleButton | Qt::LeftButton);
  send(f.vp, QEvent::MouseMove, b, Qt::NoButton, Qt::MiddleButton | Qt::LeftButton);
  send(f.vp, QEvent::MouseButtonDblClick, b, Qt::LeftButton, Qt::MiddleButton | Qt::LeftButton);
  send(f.vp, QEvent::MouseButtonRelease, b, Qt::LeftButton, Qt::MiddleButton);
  send(f.vp, QEvent::MouseButtonRelease, b, Qt::MiddleButton, Qt::NoButton);
  QTest::qWait(30);
  f.vp->storeCamera(after);
  QVERIFY(gap(before, after) > 1.0);  // the view moved
  QCOMPARE(m.document().objects().size(), std::size_t(0));
  // The line goes on from its start: point the way again and type.
  move(f.vp, f.vp->toWidget(gp_Pnt(800, 0, 0)));
  type(f.vp, QStringLiteral("1500"));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(30);
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const TopoDS_Shape line = m.document().worldShape(m.document().objects().front());
  int edges = 0;
  for (TopExp_Explorer e(line, TopAbs_EDGE); e.More(); e.Next()) ++edges;
  QCOMPARE(edges, 1);
  const Bnd_Box box = geom::exactBounds(line);
  QVERIFY2(std::abs(box.CornerMax().X() - box.CornerMin().X() - 1500) < 1e-6 && std::abs(box.CornerMin().X()) < 1e-6,
           qPrintable(QStringLiteral("%1 %2").arg(box.CornerMin().X()).arg(box.CornerMax().X())));
}

// W4 / XFORM-02, ARRAY-03, MOVE-04: a 30 degree rotated copy then "*12"
// goes round once: 11 copies, the twelfth would lie on the original and is
// not made; "/3" divides the angle given (as Move divides its distance);
// one undo step. Ctrl switched on and off while reshaping: the shape is
// only changed by what is finally clicked.
void GuiPhase1::polarArrayFullCircleAndCtrlMidMove() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId id = f.box(1000, -100, 400, 200, 200);
  f.window.setSelection({id});
  f.window.activateTool(MainWindow::ToolId::Rotate);
  f.window.setSelection({id});
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));     // centre
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 0)));  // reference along +X
  QTest::keyClick(f.vp, Qt::Key_Control);           // copy
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 900, 0)));
  type(f.vp, QStringLiteral("30"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  type(f.vp, QStringLiteral("*12"));
  QCOMPARE(m.document().objects().size(), std::size_t(12));  // 11 copies + the original
  // No copy on top of the original.
  int onOriginal = 0;
  const Bnd_Box original = geom::exactBounds(m.document().worldShape(*m.document().find(id)));
  for (const doc::Object& o : m.document().objects()) {
    if (o.id == id) continue;
    const Bnd_Box b = geom::exactBounds(m.document().worldShape(o));
    onOriginal += b.CornerMin().Distance(original.CornerMin()) < 1e-3 && b.CornerMax().Distance(original.CornerMax()) < 1e-3;
  }
  QCOMPARE(onOriginal, 0);
  type(f.vp, QStringLiteral("/3"));  // 30 degrees in three: copies at 10, 20, 30
  QCOMPARE(m.document().objects().size(), std::size_t(4));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(1));

  // MOVE-04: grab the top edge, start lifting it, Ctrl on (copy), Ctrl off
  // again, type: the edge is lifted (reshape), no copy, one step.
  const doc::ObjectId block = f.box(-4000, -4000, 2000, 2000, 1000);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(-3000, -4000, 1000)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  f.window.activateTool(MainWindow::ToolId::Move);
  const std::size_t before = m.history().undoCount();
  const std::size_t objects = m.document().objects().size();
  click(f.vp, f.vp->toWidget(gp_Pnt(-3000, -4000, 1000)));
  QTest::keyClick(f.vp, Qt::Key_Up);  // blue axis
  move(f.vp, f.vp->toWidget(gp_Pnt(-3000, -4000, 3000)));
  QTest::keyClick(f.vp, Qt::Key_Control);
  move(f.vp, f.vp->toWidget(gp_Pnt(-3000, -4000, 3500)));
  QCOMPARE(m.document().objects().size(), objects);  // nothing committed yet
  QCOMPARE(m.history().undoCount(), before);
  QTest::keyClick(f.vp, Qt::Key_Control);
  move(f.vp, f.vp->toWidget(gp_Pnt(-3000, -4000, 3000)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), objects);
  QCOMPARE(m.history().undoCount(), before + 1);
  const double v = geom::volume(m.document().worldShape(*m.document().find(block)));
  QVERIFY2(std::abs(v - 2000.0 * 2000 * 1250) < 1.0, qPrintable(QString::number(v)));
}

// Report: the corner grip (and a typed factor) did nothing on a component
// placement (uniform scale refused placements), and a group showed no grips
// (it has no shape of its own). The placement grows alone (its own scale;
// the other placement and the definition stay); the group grows with what
// is in it, by the corner or along one direction.
// Rectangles are not only drawn on the ground: towards a corner above the
// start they stand up (the axis plane through both), and the arrow keys
// hold them to the plane across red / green / blue.
void GuiPhase1::rectangleStandsUpLikeSketchUp() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  auto newest = [&]() -> Bnd_Box {
    Bnd_Box b;
    const auto& objects = m.document().objects();
    if (!objects.empty()) b.Add(geom::exactBounds(m.document().worldShape(objects.back())));
    return b;
  };
  const std::size_t before = m.document().objects().size();
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  // From the ground in front of the box up to its top corner: upright,
  // across green (y = 0), 2000 wide and 1000 high.
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 1000)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 1000)));
  QCOMPARE(m.document().objects().size(), before + 1);
  Bnd_Box up = newest();
  QVERIFY(std::abs(up.CornerMax().Y() - up.CornerMin().Y()) < 1e-6);
  QVERIFY(std::abs(up.CornerMax().Z() - 1000) < 1e-6 && std::abs(up.CornerMin().Z()) < 1e-6);
  QVERIFY(std::abs(up.CornerMax().X() - up.CornerMin().X() - 2000) < 50);  // corner clicked in free space

  // Without a point above: on the ground as before.
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, -2000, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(4000, -3000, 0)));
  type(f.vp, QStringLiteral("1000,500"));
  Bnd_Box ground = newest();
  QVERIFY(std::abs(ground.CornerMax().Z()) < 1e-6 && std::abs(ground.CornerMin().Z()) < 1e-6);

  // → holds it across red: a wall facing X, sized by typing.
  QTest::keyClick(f.vp, Qt::Key_Right);
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, -4000, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(3000, -5000, 0)));
  type(f.vp, QStringLiteral("1500,800"));
  Bnd_Box wall = newest();
  QVERIFY(std::abs(wall.CornerMax().X() - wall.CornerMin().X()) < 1e-6);
  QVERIFY(std::abs(wall.CornerMax().Y() - wall.CornerMin().Y() - 1500) < 1e-6);
  QVERIFY(std::abs(wall.CornerMax().Z() - wall.CornerMin().Z() - 800) < 1e-6);
  // The lock was for that rectangle; ↑ after → and ↓ let go too.
  QTest::keyClick(f.vp, Qt::Key_Up);
  QTest::keyClick(f.vp, Qt::Key_Down);
  click(f.vp, f.vp->toWidget(gp_Pnt(5000, -2000, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(6000, -3000, 0)));
  type(f.vp, QStringLiteral("700,700"));
  Bnd_Box flat = newest();
  QVERIFY(std::abs(flat.CornerMax().Z() - flat.CornerMin().Z()) < 1e-6);
  QCOMPARE(m.document().objects().size(), before + 4);
}

// Report: the 4 edges round a cube's top, copied down to the bottom with
// the Move tool and /4, drew lines but left each side one face.
void GuiPhase1::topEdgesCopiedDownDivideTheSides() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  const double volume = geom::volume(m.document().worldShape(box));
  auto faces = [&] {
    int n = 0;
    for (TopExp_Explorer e(m.document().worldShape(box), TopAbs_FACE); e.More(); e.Next()) ++n;
    return n;
  };
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 1000)));
  for (const gp_Pnt& p : {gp_Pnt(1000, 500, 1000), gp_Pnt(500, 1000, 1000), gp_Pnt(0, 500, 1000)}) {
    const QPoint at = f.vp->toWidget(p);
    move(f.vp, at);
    send(f.vp, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier);
    send(f.vp, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier);
    QTest::qWait(20);
  }
  QCOMPARE(f.window.elementSelection().size(), std::size_t(4));
  for (const ElementRef& e : f.window.elementSelection()) QCOMPARE(e.type, TopAbs_EDGE);
  f.window.activateTool(MainWindow::ToolId::Move);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 1000)));
  QTest::keyClick(f.vp, Qt::Key_Control);
  move(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));  // onto the bottom
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(faces(), 6);  // on the bottom edges: nothing new
  type(f.vp, QStringLiteral("/4"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(faces(), 4 * 4 + 2);  // each side in 4 strips
  type(f.vp, QStringLiteral("/3"));
  QCOMPARE(faces(), 4 * 3 + 2);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(box)) - volume) < 1e-3);
  for (const doc::Object& o : m.document().objects()) QCOMPARE(o.id, box);  // no lines, no loose faces
  // A strip is picked on its own (not the whole side).
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 500)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QCOMPARE(f.window.elementSelection().front().type, TopAbs_FACE);
  const Bnd_Box picked = geom::exactBounds(f.vp->elementShape(f.window.elementSelection().front()));
  QVERIFY(std::abs(picked.CornerMax().Z() - picked.CornerMin().Z() - 1000.0 / 3) < 1e-6);
}

// Report: a selection box round one face of a box and its 4 edges, or
// round lines only, took the whole box / nothing. Raw geometry is taken
// face by face and edge by edge; a group as one.
void GuiPhase1::boxSelectionTakesFacesAndEdges() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId line = *m.createPolyline({gp_Pnt(2500, -1500, 0), gp_Pnt(3500, -1500, 0), gp_Pnt(3500, -2500, 0)});
  const doc::ObjectId inner = f.box(5000, 0, 500, 500, 500);
  const doc::ObjectId group = *m.group({inner});
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  auto drag = [&](const QPoint& from, const QPoint& to) {
    send(f.vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 4; ++i) send(f.vp, QEvent::MouseMove, from + (to - from) * i / 4, Qt::NoButton, Qt::LeftButton);
    send(f.vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    QTest::qWait(20);
  };
  auto around = [&](std::initializer_list<gp_Pnt> points, int margin) {
    QRect r;
    for (const gp_Pnt& p : points) r = r.united(QRect(f.vp->toWidget(p), QSize(1, 1)));
    return r.adjusted(-margin, -margin, margin, margin);
  };
  auto counts = [&] {
    int faces = 0, edges = 0;
    for (const ElementRef& e : f.window.elementSelection()) (e.type == TopAbs_FACE ? faces : edges)++;
    return std::pair<int, int>(faces, edges);
  };
  // Window round the front face (y = 0) and its 4 edges: just those.
  const QRect front = around({gp_Pnt(0, 0, 0), gp_Pnt(1000, 0, 0), gp_Pnt(1000, 0, 1000), gp_Pnt(0, 0, 1000)}, 3);
  drag(front.topLeft(), front.bottomRight());
  // The face and its 4 edges; anything else taken lies inside the box too
  // (here the box's bottom edge behind, seen through: a window takes what
  // it holds, hidden or not).
  QCOMPARE(counts().first, 1);
  int frontEdges = 0;
  for (const ElementRef& e : f.window.elementSelection()) {
    const TopoDS_Shape shape = f.vp->elementShape(e);
    for (TopExp_Explorer v(shape, TopAbs_VERTEX); v.More(); v.Next()) {
      QVERIFY(front.contains(f.vp->toWidget(BRep_Tool::Pnt(TopoDS::Vertex(v.Current())))));
    }
    const Bnd_Box b = geom::exactBounds(shape);
    if (e.type == TopAbs_EDGE && std::abs(b.CornerMin().Y()) < 1e-6 && std::abs(b.CornerMax().Y()) < 1e-6) ++frontEdges;
  }
  QCOMPARE(frontEdges, 4);
  const auto targets = f.window.selectionTargets();
  QCOMPARE(targets.size(), std::size_t(1));
  QCOMPARE(targets.front().id, box);
  QVERIFY(!targets.front().whole);  // not read as the whole box
  QCOMPARE(targets.front().faces.size(), std::size_t(1));
  // Lines only: their edges, nothing else.
  const QRect lines = around({gp_Pnt(2500, -1500, 0), gp_Pnt(3500, -1500, 0), gp_Pnt(3500, -2500, 0)}, 5);
  drag(lines.topLeft(), lines.bottomRight());
  QCOMPARE(counts(), std::make_pair(0, 2));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{line});
  // Crossing (right to left) inside the top face (no edge under it, the
  // back face behind): that face only; in X-ray the back face too.
  const QPoint mid = f.vp->toWidget(gp_Pnt(300, 300, 1000));
  drag(mid + QPoint(3, 3), mid - QPoint(3, 3));
  QCOMPARE(counts(), std::make_pair(1, 0));
  const Bnd_Box picked = geom::exactBounds(f.vp->elementShape(f.window.elementSelection().front()));
  QVERIFY(std::abs(picked.CornerMin().Z() - 1000) < 1e-6);
  f.vp->setXRay(true);
  drag(mid + QPoint(3, 3), mid - QPoint(3, 3));
  QCOMPARE(counts(), std::make_pair(2, 0));
  f.vp->setXRay(false);
  // A window round the whole box: every face and edge (the box whole).
  const QRect all = around({gp_Pnt(0, 0, 0), gp_Pnt(1000, 0, 0), gp_Pnt(1000, 1000, 0), gp_Pnt(0, 1000, 0),
                            gp_Pnt(0, 0, 1000), gp_Pnt(1000, 0, 1000), gp_Pnt(1000, 1000, 1000), gp_Pnt(0, 1000, 1000)},
                           5);
  drag(all.topLeft(), all.bottomRight());
  QCOMPARE(counts(), std::make_pair(6, 12));
  QVERIFY(f.window.selectionTargets().front().whole);
  // The group: one unit, never its faces.
  const QRect g = around({gp_Pnt(5000, 0, 0), gp_Pnt(5500, 500, 500), gp_Pnt(5500, 0, 0), gp_Pnt(5000, 500, 500),
                          gp_Pnt(5000, 0, 500), gp_Pnt(5500, 500, 0)},
                         5);
  drag(g.topLeft(), g.bottomRight());
  QVERIFY(f.window.elementSelection().empty());
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{group});
  // Shift adds: the group and then the front face with its edges, mixed.
  const QPoint from = front.topLeft(), to = front.bottomRight();
  send(f.vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier);
  for (int i = 1; i <= 4; ++i) {
    send(f.vp, QEvent::MouseMove, from + (to - from) * i / 4, Qt::NoButton, Qt::LeftButton, Qt::ShiftModifier);
  }
  send(f.vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier);
  QTest::qWait(20);
  QCOMPARE(counts().first, 1);  // the front face (and its edges, as above)
  const auto mixed = f.window.selectionTargets();
  QCOMPARE(mixed.size(), std::size_t(2));
  const bool groupWhole = std::any_of(mixed.begin(), mixed.end(), [&](const doc::DeleteTarget& t) { return t.id == group && t.whole; });
  const bool boxPart = std::any_of(mixed.begin(), mixed.end(), [&](const doc::DeleteTarget& t) { return t.id == box && !t.whole; });
  QVERIFY(groupWhole && boxPart);
}

// Report: a rectangle standing at the start of a 3-segment line on the
// ground, the line's edges picked, Follow Me, the rectangle clicked: the
// rectangle runs along the whole line, joined at the corners. (It failed:
// the tool passed the profile's id by reference into the document, which
// the sweep changes - the profile id read afterwards was garbage.)
void GuiPhase1::followMeReportedSetup() {
  const std::vector<gp_Pnt> points{gp_Pnt(1000, 0, 0), gp_Pnt(1000, 3000, 0), gp_Pnt(4000, 4500, 0),
                                   gp_Pnt(6000, 3500, 0)};
  double length = 0;
  for (std::size_t i = 1; i < points.size(); ++i) length += points[i - 1].Distance(points[i]);
  for (bool separate : {false, true}) {
    Fixture f;
    QVERIFY(f.setUp(3000, 2000));
    doc::Modeler& m = f.window.modeler();
    // The profile: 2000 x 1500 upright on y = 0; the path from the middle
    // of its bottom edge, away from it, turning twice.
    auto profile = m.createPolygon({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 0, 1500), gp_Pnt(0, 0, 1500)});
    QVERIFY(profile.ok());
    if (separate) {
      for (std::size_t i = 1; i < points.size(); ++i) QVERIFY(m.createPolyline({points[i - 1], points[i]}).ok());
    } else {
      QVERIFY(m.createPolyline(points).ok());
    }
    f.vp->syncNow();
    const std::size_t objects = m.document().objects().size();
    // Pick the three segments (Shift adds), from the last to the first.
    auto pickPath = [&] {
      f.window.activateTool(MainWindow::ToolId::Select);
      for (std::size_t i = points.size() - 1; i >= 1; --i) {
        const gp_Pnt mid((points[i - 1].XYZ() + points[i].XYZ()) * 0.5);
        const QPoint at = f.vp->toWidget(mid);
        const Qt::KeyboardModifiers mods = i == points.size() - 1 ? Qt::NoModifier : Qt::ShiftModifier;
        move(f.vp, at);
        send(f.vp, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, mods);
        send(f.vp, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton, mods);
        QTest::qWait(20);
      }
    };
    pickPath();
    QCOMPARE(f.window.elementSelection().size(), std::size_t(3));  // edges, not the line as a whole
    for (const ElementRef& e : f.window.elementSelection()) QCOMPARE(e.type, TopAbs_EDGE);
    // Kept through the tool change; Esc before the click changes nothing.
    f.window.activateTool(MainWindow::ToolId::FollowMe);
    QVERIFY2(f.window.statusText().contains(QStringLiteral("3 本")), qPrintable(f.window.statusText()));
    QTest::keyClick(f.vp, Qt::Key_Escape);
    QCOMPARE(m.document().objects().size(), objects);
    pickPath();
    f.window.activateTool(MainWindow::ToolId::FollowMe);
    const std::size_t steps = m.history().undoCount();
    click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 1000)));  // the profile
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY(!m.document().find(*profile));  // consumed
    std::optional<doc::ObjectId> swept;
    for (const doc::Object& o : m.document().objects()) {
      if (o.kind() == doc::ObjectKind::Solid) swept = o.id;
    }
    QVERIFY(swept.has_value());
    const TopoDS_Shape shape = m.document().worldShape(*m.document().find(*swept));
    QVERIFY(geom::validateShape(shape, true).valid);
    QVERIFY(std::abs(geom::volume(shape) - 2000.0 * 1500 * length) < 1.0);  // turned at each corner
    // The same as the AI's call on the same model.
    doc::Modeler other;
    const doc::ObjectId p2 = *other.createPolygon({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 0, 1500), gp_Pnt(0, 0, 1500)});
    const doc::ObjectId l2 = *other.createPolyline(points);
    api::CommandApi api(other);
    nlohmann::json args{{"profile", p2}, {"path_edges", nlohmann::json::array({nlohmann::json{{"id", l2}}})}};
    const auto r = nlohmann::json::parse(api.execute(nlohmann::json{{"command", "follow_me"}, {"args", args}}.dump()));
    QVERIFY(r["ok"].get<bool>());
    const TopoDS_Shape viaApi = other.document().worldShape(*other.document().find(r["result"]["id"].get<std::string>()));
    QVERIFY(std::abs(geom::volume(viaApi) - geom::volume(shape)) < 1e-3);
    // One undo: profile and path as they were; redo; saved and reloaded.
    QVERIFY(m.undo());
    QVERIFY(m.document().find(*profile));
    QCOMPARE(m.document().objects().size(), objects);
    QVERIFY(m.redo());
    const QString file = QDir(QDir::tempPath()).filePath(QStringLiteral("follow_me_gui.sbr"));
    QVERIFY(m.save(file.toStdString()).ok());
    doc::Modeler back;
    QVERIFY(back.load(file.toStdString()).ok());
    QVERIFY(std::abs(geom::volume(back.document().worldShape(*back.document().find(*swept))) - geom::volume(shape)) < 1e-3);
  }
  // A path with a gap: the reason and where, shown; nothing changed.
  Fixture f;
  QVERIFY(f.setUp(3000, 2000));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId profile =
      *m.createPolygon({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 0, 1500), gp_Pnt(0, 0, 1500)});
  const doc::ObjectId a = *m.createPolyline({gp_Pnt(1000, 0, 0), gp_Pnt(1000, 3000, 0)});
  const doc::ObjectId b = *m.createPolyline({gp_Pnt(1500, 3000, 0), gp_Pnt(4000, 4500, 0)});
  f.vp->syncNow();
  std::vector<ElementRef> path;
  for (const doc::ObjectId& id : {a, b}) {
    for (const ElementRef& e : f.vp->allElements(id)) path.push_back(e);
  }
  f.window.setElementSelection(path);
  f.window.activateTool(MainWindow::ToolId::FollowMe);
  const std::size_t objects = m.document().objects().size();
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 1000)));
  QVERIFY(f.window.lastError().contains(QStringLiteral("(1000.0, 3000.0, 0.0)")));
  QCOMPARE(m.document().objects().size(), objects);
  QVERIFY(m.document().find(profile));
}

namespace {

// What the selection means, per object: whole, or how many faces / edges.
std::map<doc::ObjectId, std::tuple<bool, int, int>> meaning(MainWindow& w) {
  std::map<doc::ObjectId, std::tuple<bool, int, int>> out;
  for (const doc::DeleteTarget& t : w.selectionTargets()) {
    out[t.id] = {t.whole, int(t.faces.size()), int(t.edges.size())};
  }
  return out;
}

void clickWith(QWidget* w, const QPoint& at, Qt::KeyboardModifiers mods) {
  move(w, at);
  send(w, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, mods);
  send(w, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton, mods);
  QTest::qWait(20);
}

}  // namespace

// UX-01: a face of a loose box and a group, added to each other with Shift
// in either order: the face stays a face (not the whole box), the group a
// whole, and Delete takes just those.
void GuiPhase1::ux01MixedSelectionKeepsPartsAndWholes() {
  for (bool faceFirst : {true, false}) {
    Fixture f;
    QVERIFY(f.setUp(2000, 500));
    doc::Modeler& m = f.window.modeler();
    const doc::ObjectId a = f.box(0, 0, 1000, 1000, 1000);
    const doc::ObjectId inner = f.box(3000, 0, 1000, 1000, 1000);
    const doc::ObjectId group = *m.group({inner});
    f.vp->syncNow();
    f.window.activateTool(MainWindow::ToolId::Select);
    const QPoint top = f.vp->toWidget(gp_Pnt(500, 500, 1000));
    const QPoint g = f.vp->toWidget(gp_Pnt(3500, 500, 1000));
    clickWith(f.vp, faceFirst ? top : g, Qt::NoModifier);
    clickWith(f.vp, faceFirst ? g : top, Qt::ShiftModifier);
    const auto now = meaning(f.window);
    QCOMPARE(now.size(), std::size_t(2));
    QVERIFY(now.count(a) && now.count(group));
    QCOMPARE(now.at(a), std::make_tuple(false, 1, 0));  // the top face only
    QVERIFY(std::get<0>(now.at(group)));                 // the group as a whole
    // Delete: the top face goes (the box opens), the group goes.
    f.window.activateWindow();
    QTest::qWait(50);
    QTest::keyClick(f.vp, Qt::Key_Delete);
    QTest::qWait(30);
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
    QVERIFY(m.document().find(a));
    QCOMPARE(m.document().find(a)->kind(), doc::ObjectKind::Shell);
    QVERIFY(!m.document().find(group));
  }
}

// UX-07 (Windows SketchUp): Ctrl adds only, Shift toggles, Ctrl+Shift
// removes only - by click and by box.
void GuiPhase1::ux07CtrlAddsCtrlShiftRemoves() {
  Fixture f;
  QVERIFY(f.setUp(2000, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId inner = f.box(3000, 0, 1000, 1000, 1000);
  const doc::ObjectId group = *m.group({inner});
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  const QPoint top = f.vp->toWidget(gp_Pnt(500, 500, 1000));
  const QPoint front = f.vp->toWidget(gp_Pnt(500, 0, 500));
  const QPoint g = f.vp->toWidget(gp_Pnt(3500, 500, 1000));
  const Qt::KeyboardModifiers ctrl = Qt::ControlModifier, both = Qt::ControlModifier | Qt::ShiftModifier;
  clickWith(f.vp, top, Qt::NoModifier);
  clickWith(f.vp, g, ctrl);  // added
  QCOMPARE(meaning(f.window).size(), std::size_t(2));
  clickWith(f.vp, g, ctrl);  // Ctrl again: still selected (adds only)
  QCOMPARE(meaning(f.window).size(), std::size_t(2));
  clickWith(f.vp, top, ctrl);  // the face again: still there
  QCOMPARE(std::get<1>(meaning(f.window).at(a)), 1);
  clickWith(f.vp, front, both);  // not selected: Ctrl+Shift does not add it
  QCOMPARE(std::get<1>(meaning(f.window).at(a)), 1);
  clickWith(f.vp, g, both);  // selected: removed
  QCOMPARE(meaning(f.window).size(), std::size_t(1));
  QVERIFY(!meaning(f.window).count(group));
  clickWith(f.vp, top, both);
  QVERIFY(meaning(f.window).empty());
  // By box: Ctrl adds the group, Ctrl+Shift takes it away again.
  clickWith(f.vp, top, Qt::NoModifier);
  QRect r;
  for (int i = 0; i < 8; ++i) {
    r = r.united(QRect(f.vp->toWidget(gp_Pnt(i & 1 ? 4000 : 3000, i & 2 ? 1000 : 0, i & 4 ? 1000 : 0)), QSize(1, 1)));
  }
  r.adjust(-10, -10, 10, 10);
  auto boxWith = [&](Qt::KeyboardModifiers mods) {
    send(f.vp, QEvent::MouseButtonPress, r.topLeft(), Qt::LeftButton, Qt::LeftButton, mods);
    for (int i = 1; i <= 4; ++i) send(f.vp, QEvent::MouseMove, r.topLeft() + (r.bottomRight() - r.topLeft()) * i / 4, Qt::NoButton, Qt::LeftButton, mods);
    send(f.vp, QEvent::MouseButtonRelease, r.bottomRight(), Qt::LeftButton, Qt::NoButton, mods);
    QTest::qWait(20);
  };
  boxWith(ctrl);
  QCOMPARE(meaning(f.window).size(), std::size_t(2));
  QCOMPARE(std::get<1>(meaning(f.window).at(a)), 1);
  boxWith(ctrl);  // again: still both
  QCOMPARE(meaning(f.window).size(), std::size_t(2));
  boxWith(both);
  QCOMPARE(meaning(f.window).size(), std::size_t(1));
  QVERIFY(meaning(f.window).count(a));
}

// UX-04: a crossing box over the blank part of an L-shaped face's or a
// long diagonal line's bounding rectangle touches neither: nothing is
// selected (the old check used the projected bounding box); one touching
// the line takes the line's edge only.
void GuiPhase1::ux04BoxOverBlankSelectsNothing() {
  Fixture f;
  QVERIFY(f.setUp(3000, 3000));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId line = *m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(6000, 6000, 0)});
  QVERIFY(m.createPolygon({gp_Pnt(-4000, 0, 0), gp_Pnt(-1000, 0, 0), gp_Pnt(-1000, 1000, 0), gp_Pnt(-3000, 1000, 0),
                           gp_Pnt(-3000, 4000, 0), gp_Pnt(-4000, 4000, 0)})
              .ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  auto crossing = [&](const gp_Pnt& at) {
    const QPoint c = f.vp->toWidget(at);
    const QPoint from = c + QPoint(8, 8), to = c - QPoint(8, 8);
    send(f.vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 4; ++i) send(f.vp, QEvent::MouseMove, from + (to - from) * i / 4, Qt::NoButton, Qt::LeftButton);
    send(f.vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    QTest::qWait(20);
  };
  crossing(gp_Pnt(4500, 1500, 0));  // inside the line's box, far from it
  QVERIFY(f.window.selection().empty());
  crossing(gp_Pnt(-1500, 3000, 0));  // inside the L's box, in its notch
  QVERIFY(f.window.selection().empty());
  crossing(gp_Pnt(3000, 3000, 0));  // on the line
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{line});
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
}

namespace {

// The Scale tool with grips on `ids` (selected whole).
ScaleTool* scaleOn(MainWindow& w, const std::vector<doc::ObjectId>& ids) {
  w.activateTool(MainWindow::ToolId::Select);
  w.setSelection(ids);
  w.activateTool(MainWindow::ToolId::Scale);
  return dynamic_cast<ScaleTool*>(w.activeTool());
}

}  // namespace

// UX-02: the top face only (or one edge) selected: Scale does not stretch
// the whole box - refused with the reason, by grips and by base point.
void GuiPhase1::ux02ScalePartsRefused() {
  for (bool edge : {false, true}) {
    Fixture f;
    QVERIFY(f.setUp(500, 500));
    doc::Modeler& m = f.window.modeler();
    const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
    f.vp->syncNow();
    f.window.activateTool(MainWindow::ToolId::Select);
    click(f.vp, f.vp->toWidget(edge ? gp_Pnt(500, 0, 1000) : gp_Pnt(500, 500, 1000)));
    QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
    const std::size_t steps = m.history().undoCount();
    f.window.activateTool(MainWindow::ToolId::Scale);
    auto* tool = dynamic_cast<ScaleTool*>(f.window.activeTool());
    QVERIFY(tool);
    QVERIFY(!f.window.lastError().isEmpty() || f.window.statusText().contains(QStringLiteral("面・辺だけ")));
    if (tool->hasGrips()) {
      const gp_Pnt g = *tool->gripPoint(1, 1, 1);
      click(f.vp, f.vp->toWidget(g));
      move(f.vp, f.vp->toWidget(g.Translated(gp_Vec(200, 200, 200))));
      type(f.vp, QStringLiteral("2"));
    }
    // Base point, reference, typed factor.
    click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
    click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
    type(f.vp, QStringLiteral("2"));
    QVERIFY(std::abs(geom::volume(m.document().worldShape(box)) - 1e9) < 1e-3);
    QCOMPARE(m.history().undoCount(), steps);
    QVERIFY(!f.window.lastError().isEmpty());
  }
}

// UX-05: a grip moved to 1.5, then past the fixed side (not allowed), then
// clicked there: nothing is applied (not the earlier 1.5); a valid place
// afterwards still works. A typed size that cannot be applied (locked)
// changes nothing and keeps the drag.
void GuiPhase1::ux05ScaleInvalidPlaceDoesNotCommit() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  auto* tool = scaleOn(f.window, {box});
  QVERIFY(tool && tool->hasGrips());
  const std::size_t steps = m.history().undoCount();
  const gp_Pnt g = *tool->gripPoint(1, 0, 0);
  click(f.vp, f.vp->toWidget(g));
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 500, 500)));
  move(f.vp, f.vp->toWidget(gp_Pnt(-600, 500, 500)));  // past the fixed side
  click(f.vp, f.vp->toWidget(gp_Pnt(-600, 500, 500)));
  EXPECT_BOX(m.document().worldShape(box), 1000, 1000, 1000);
  QCOMPARE(m.history().undoCount(), steps);
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 500, 500)));  // a valid place: applied
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(box));
  QVERIFY2(std::abs(b.CornerMax().X() - 2000) < 20, qPrintable(QString::number(b.CornerMax().X())));
  QCOMPARE(m.history().undoCount(), steps + 1);

  // Locked: the typed factor is refused, nothing changes.
  QVERIFY(m.undo());
  QVERIFY(m.setLocked({box}, true).ok());
  tool = scaleOn(f.window, {box});
  if (tool && tool->hasGrips()) {
    const std::size_t before = m.history().undoCount();
    const gp_Pnt h = *tool->gripPoint(1, 0, 0);
    click(f.vp, f.vp->toWidget(h));
    type(f.vp, QStringLiteral("2"));
    EXPECT_BOX(m.document().worldShape(box), 1000, 1000, 1000);
    QCOMPARE(m.history().undoCount(), before);
    QVERIFY(!f.window.lastError().isEmpty());
  }
}

// UX-09: typed per direction with commas, an empty slot keeps its
// direction (never moves the value to another one); a wrong count is
// refused and changes nothing.
void GuiPhase1::ux09ScaleCommasKeepTheirAxes() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  auto* tool = scaleOn(f.window, {box});
  QVERIFY(tool && tool->hasGrips());
  auto grab = [&](int sx, int sy, int sz, Qt::KeyboardModifiers mods = Qt::NoModifier) {
    const gp_Pnt g = *tool->gripPoint(sx, sy, sz);
    const QPoint at = f.vp->toWidget(g);
    move(f.vp, at);
    send(f.vp, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, mods);
    send(f.vp, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton, mods);
    QTest::qWait(20);
    move(f.vp, f.vp->toWidget(g.Translated(gp_Vec(sx, sy, sz) * 100)));
  };
  grab(1, 1, 0);  // the edge grip: X and Y
  type(f.vp, QStringLiteral(",2"));
  EXPECT_BOX(m.document().worldShape(box), 1000, 2000, 1000);
  QVERIFY(m.undo());
  tool->cancel();
  grab(1, 1, 0);
  type(f.vp, QStringLiteral("2,"));
  EXPECT_BOX(m.document().worldShape(box), 2000, 1000, 1000);
  QVERIFY(m.undo());
  tool->cancel();
  // A corner with Shift: each direction on its own; the middle one kept.
  grab(1, 1, 1, Qt::ShiftModifier);
  type(f.vp, QStringLiteral("2,,3"));
  EXPECT_BOX(m.document().worldShape(box), 2000, 1000, 3000);
  QVERIFY(m.undo());
  tool->cancel();
  // Too many values for the edge grip: refused, nothing changes.
  const std::size_t steps = m.history().undoCount();
  f.window.clearLastError();
  grab(1, 1, 0);
  type(f.vp, QStringLiteral("2,3,4"));
  EXPECT_BOX(m.document().worldShape(box), 1000, 1000, 1000);
  QCOMPARE(m.history().undoCount(), steps);
  QVERIFY(!f.window.lastError().isEmpty());
}

// UX-03: editing group G (A and B in it, C outside), nothing selected:
// Move on A moves A only (not G, not B); nested G / H / A editing H moves
// A only; a click on C outside the edited group moves nothing. Alt (grab
// corners) the same.
void GuiPhase1::ux03MoveInsideGroupTakesItsChild() {
  Fixture f;
  QVERIFY(f.setUp(2000, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId b = f.box(1500, 0, 1000, 1000, 1000);
  const doc::ObjectId c = f.box(4000, 0, 1000, 1000, 1000);
  const doc::ObjectId g = *m.group({a, b});
  f.vp->syncNow();
  auto origin = [&](const doc::ObjectId& id) {
    return geom::exactBounds(m.document().worldShape(*m.document().find(id))).CornerMin();
  };
  auto moveFrom = [&](const gp_Pnt& p, Qt::KeyboardModifiers mods = Qt::NoModifier) {
    f.window.setSelection({});
    f.window.activateTool(MainWindow::ToolId::Move);
    const QPoint at = f.vp->toWidget(p);
    move(f.vp, at);
    send(f.vp, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, mods);
    send(f.vp, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton, mods);
    QTest::qWait(20);
    move(f.vp, f.vp->toWidget(p.Translated(gp_Vec(0, -800, 0))));
    type(f.vp, QStringLiteral("500"));
    QTest::keyClick(f.vp, Qt::Key_Escape);
  };
  f.window.enterGroup(g);
  const gp_Trsf gBefore = m.document().find(g)->transform;
  moveFrom(gp_Pnt(500, 0, 500));  // A's front
  QVERIFY(origin(a).Distance(gp_Pnt(0, -500, 0)) < 1e-6);
  QVERIFY(origin(b).Distance(gp_Pnt(1500, 0, 0)) < 1e-6);
  QVERIFY(m.document().find(g)->transform.TranslationPart().IsEqual(gBefore.TranslationPart(), 1e-9));
  // C outside the edited group: not moved, said why.
  f.window.clearLastError();
  moveFrom(gp_Pnt(4500, 0, 500));
  QVERIFY(origin(c).Distance(gp_Pnt(4000, 0, 0)) < 1e-6);
  QVERIFY(!f.window.lastError().isEmpty());
  // Alt on C's corner (reshape) from inside G: refused too.
  f.window.clearLastError();
  moveFrom(gp_Pnt(4000, 0, 1000), Qt::AltModifier);
  QVERIFY(origin(c).Distance(gp_Pnt(4000, 0, 0)) < 1e-6);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(c)) - 1e9) < 1e-3);
  f.window.exitGroup();

  // Nested G / H / A, editing H: A alone moves.
  const doc::ObjectId h = *m.group({a});
  QCOMPARE(m.document().find(h)->parent, g);
  f.window.enterGroup(g);
  f.window.enterGroup(h);
  const gp_Pnt aBefore = origin(a), bBefore = origin(b);
  moveFrom(gp_Pnt(500, -500, 500));  // A's front (moved above)
  QVERIFY(origin(a).Distance(aBefore.Translated(gp_Vec(0, -500, 0))) < 1e-6);
  QVERIFY(origin(b).Distance(bBefore) < 1e-6);
  QVERIFY(m.document().find(h)->transform.TranslationPart().Modulus() < 1e-9);
}

// UX-06: the same negative value typed again right after gives the same
// result (it counts from the way the cursor showed, not from the last
// typed sign): rectangle sides and rotation angles; all one undo step.
void GuiPhase1::ux06SameNegativeValueTwiceSameResult() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 1000, 0)));  // drawn towards +X, +Y
  auto xs = [&] {
    const Bnd_Box b = geom::exactBounds(m.document().worldShape(m.document().objects().back()));
    return std::make_pair(std::lround(b.CornerMin().X()), std::lround(b.CornerMax().X()));
  };
  type(f.vp, QStringLiteral("-3000,"));
  QCOMPARE(xs(), std::make_pair(-3000L, 0L));
  type(f.vp, QStringLiteral("-3000,"));  // again: the same
  QCOMPARE(xs(), std::make_pair(-3000L, 0L));
  type(f.vp, QStringLiteral("3000,"));
  QCOMPARE(xs(), std::make_pair(0L, 3000L));
  type(f.vp, QStringLiteral("-3000,"));
  QCOMPARE(xs(), std::make_pair(-3000L, 0L));
  QCOMPARE(m.history().undoCount(), steps + 1);

  // Rotation: a box rotated 90 about its corner, then -30 typed twice.
  const doc::ObjectId box = f.box(5000, 0, 1000, 200, 200);
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({box});
  f.window.activateTool(MainWindow::ToolId::Rotate);
  click(f.vp, f.vp->toWidget(gp_Pnt(5000, 0, 0)));     // centre
  click(f.vp, f.vp->toWidget(gp_Pnt(6000, 0, 0)));     // reference: +X
  move(f.vp, f.vp->toWidget(gp_Pnt(5000, 1000, 0)));   // towards +Y (counter-clockwise)
  type(f.vp, QStringLiteral("90"));
  auto farCorner = [&] {
    const Bnd_Box b = geom::exactBounds(m.document().worldShape(box));
    return std::make_pair(std::lround(b.CornerMax().X()), std::lround(b.CornerMax().Y()));
  };
  const auto ninety = farCorner();
  type(f.vp, QStringLiteral("-30"));
  const auto once = farCorner();
  type(f.vp, QStringLiteral("-30"));
  QCOMPARE(farCorner(), once);  // the same -30, not +30
  type(f.vp, QStringLiteral("90"));
  QCOMPARE(farCorner(), ninety);
  QVERIFY(once != ninety);
}

// UX-08: in Rotate, → / ← / ↑ hold the rotation plane across red / green /
// blue (SketchUp), also with the centre on a face; 90 typed: an uneven box
// 1000 x 200 x 100 turns about that axis.
void GuiPhase1::ux08RotateArrowsSetThePlane() {
  struct Case {
    Qt::Key key;
    gp_Pnt reference;  // a point away from the centre in that plane
    long dx, dy, dz;   // the extents afterwards
  };
  const Case cases[] = {
      {Qt::Key_Right, gp_Pnt(0, -1500, 0), 1000, 100, 200},
      {Qt::Key_Left, gp_Pnt(-1500, 0, 0), 100, 200, 1000},
      {Qt::Key_Up, gp_Pnt(-1500, 0, 0), 200, 1000, 100},
  };
  for (const Case& c : cases) {
    Fixture f;
    QVERIFY(f.setUp(0, 0));
    doc::Modeler& m = f.window.modeler();
    const doc::ObjectId box = f.box(0, 0, 1000, 200, 100);
    f.vp->syncNow();
    f.window.activateTool(MainWindow::ToolId::Select);
    f.window.setSelection({box});
    f.window.activateTool(MainWindow::ToolId::Rotate);
    QTest::keyClick(f.vp, c.key);
    click(f.vp, f.vp->toWidget(gp_Pnt(500, 100, 100)));  // the centre, on the top face
    click(f.vp, f.vp->toWidget(c.reference));
    type(f.vp, QStringLiteral("90"));
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
    const Bnd_Box b = geom::exactBounds(m.document().worldShape(box));
    const long dx = std::lround(b.CornerMax().X() - b.CornerMin().X());
    const long dy = std::lround(b.CornerMax().Y() - b.CornerMin().Y());
    const long dz = std::lround(b.CornerMax().Z() - b.CornerMin().Z());
    QVERIFY2(dx == c.dx && dy == c.dy && dz == c.dz,
             qPrintable(QStringLiteral("key %1: %2 x %3 x %4").arg(int(c.key)).arg(dx).arg(dy).arg(dz)));
  }
}

// UX-10: Rotate + Ctrl on the top face only (or one edge, or both): the
// preview shows just those, as the copy makes them; the box stays as it
// was. Without Ctrl nothing is previewed (parts are not turned alone).
void GuiPhase1::ux10RotateCopyPreviewShowsTheParts() {
  struct Case {
    std::vector<gp_Pnt> picks;
    int faces, edgesAlone;
  };
  const Case cases[] = {
      {{gp_Pnt(500, 500, 1000)}, 1, 0},
      {{gp_Pnt(500, 0, 1000)}, 0, 1},
      {{gp_Pnt(500, 500, 1000), gp_Pnt(0, 500, 0)}, 1, 1},
  };
  for (const Case& c : cases) {
    Fixture f;
    QVERIFY(f.setUp(500, 500));
    doc::Modeler& m = f.window.modeler();
    const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
    f.vp->syncNow();
    f.window.activateTool(MainWindow::ToolId::Select);
    for (std::size_t i = 0; i < c.picks.size(); ++i) clickWith(f.vp, f.vp->toWidget(c.picks[i]), i ? Qt::ShiftModifier : Qt::NoModifier);
    QCOMPARE(f.window.elementSelection().size(), c.picks.size());
    f.window.activateTool(MainWindow::ToolId::Rotate);
    QTest::keyClick(f.vp, Qt::Key_Up);                     // about blue
    click(f.vp, f.vp->toWidget(gp_Pnt(2000, 2000, 0)));    // centre beside the box
    click(f.vp, f.vp->toWidget(gp_Pnt(3000, 2000, 0)));    // reference +X
    move(f.vp, f.vp->toWidget(gp_Pnt(2000, 3000, 0)));     // 90
    QVERIFY(f.vp->previewShape().IsNull());                // no Ctrl: nothing shown
    QTest::keyClick(f.vp, Qt::Key_Control);
    move(f.vp, f.vp->toWidget(gp_Pnt(2001, 3000, 0)));
    const TopoDS_Shape preview = f.vp->previewShape();
    QVERIFY(!preview.IsNull());
    int faces = 0;
    for (TopExp_Explorer e(preview, TopAbs_FACE); e.More(); e.Next()) ++faces;
    int loose = 0;
    for (TopExp_Explorer e(preview, TopAbs_EDGE, TopAbs_FACE); e.More(); e.Next()) ++loose;
    QCOMPARE(faces, c.faces);
    QCOMPARE(loose, c.edgesAlone);
    const Bnd_Box shown = geom::exactBounds(preview);
    click(f.vp, f.vp->toWidget(gp_Pnt(2001, 3000, 0)));
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
    QVERIFY(std::abs(geom::volume(m.document().worldShape(box)) - 1e9) < 1e-3);  // the box as it was
    // What was made lies where the preview showed it.
    Bnd_Box made;
    for (const doc::Object& o : m.document().objects()) {
      if (o.id != box) made.Add(geom::exactBounds(m.document().worldShape(o)));
    }
    QVERIFY(!made.IsVoid());
    QVERIFY(made.CornerMin().Distance(shown.CornerMin()) < 1.0 && made.CornerMax().Distance(shown.CornerMax()) < 1.0);
  }
}

// Follow Me B: the profile clicked first, the path traced with the cursor
// along the lines drawn one segment at a time: it grows and shrinks with
// the cursor (highlighted, previewed), Esc stops with nothing changed, a
// click at the end makes what the preview showed - the same as when the
// edges are selected first.
void GuiPhase1::followMeTracedFromTheProfile() {
  const std::vector<gp_Pnt> points{gp_Pnt(1000, 0, 0), gp_Pnt(1000, 3000, 0), gp_Pnt(4000, 4500, 0),
                                   gp_Pnt(6000, 3500, 0)};
  double length = 0;
  for (std::size_t i = 1; i < points.size(); ++i) length += points[i - 1].Distance(points[i]);
  Fixture f;
  QVERIFY(f.setUp(3000, 2000));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId profile =
      *m.createPolygon({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 0, 1500), gp_Pnt(0, 0, 1500)});
  for (std::size_t i = 1; i < points.size(); ++i) QVERIFY(m.createPolyline({points[i - 1], points[i]}).ok());
  f.vp->syncNow();
  const std::size_t objects = m.document().objects().size();
  auto mid = [&](std::size_t i) { return f.vp->toWidget(gp_Pnt((points[i - 1].XYZ() + points[i].XYZ()) * 0.5)); };
  f.window.activateTool(MainWindow::ToolId::FollowMe);
  auto* tool = dynamic_cast<FollowMeTool*>(f.window.activeTool());
  QVERIFY(tool);
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 1000)));  // the profile
  for (std::size_t i = 1; i < points.size(); ++i) {
    move(f.vp, mid(i));
    QCOMPARE(tool->tracedEdges(), i);
    QVERIFY(!f.vp->previewShape().IsNull());
  }
  move(f.vp, mid(1));  // back: shorter again
  QCOMPARE(tool->tracedEdges(), std::size_t(1));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QCOMPARE(m.document().objects().size(), objects);
  QCOMPARE(m.history().undoCount(), steps);
  QVERIFY(f.vp->previewShape().IsNull());
  // Again, to the end, and click there.
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 1000)));
  for (std::size_t i = 1; i < points.size(); ++i) move(f.vp, mid(i));
  const double previewed = geom::volume(f.vp->previewShape());
  click(f.vp, mid(points.size() - 1));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(!m.document().find(profile));
  std::optional<doc::ObjectId> swept;
  for (const doc::Object& o : m.document().objects()) {
    if (o.kind() == doc::ObjectKind::Solid) swept = o.id;
  }
  QVERIFY(swept.has_value());
  const double made = geom::volume(m.document().worldShape(*swept));
  QVERIFY(std::abs(made - 2000.0 * 1500 * length) < 1.0);
  QVERIFY(std::abs(made - previewed) < 1e-3);
  QVERIFY(m.undo());
  QVERIFY(m.document().find(profile));
}

// MOVE-05: a selected face moves sideways too: ↓ lets go of the normal
// lock (the top slides over: a slanted box, same volume), → holds X (the
// front slides along X); along the normal it still stretches the box. One
// undo step each; the box stays a valid solid.
void GuiPhase1::move05FaceMovesSideways() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  auto moveFace = [&](const gp_Pnt& on, Qt::Key key, const gp_Pnt& towards, const QString& typed) {
    f.window.activateTool(MainWindow::ToolId::Select);
    click(f.vp, f.vp->toWidget(on));
    QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
    f.window.activateTool(MainWindow::ToolId::Move);
    click(f.vp, f.vp->toWidget(on));
    if (key != Qt::Key_unknown) QTest::keyClick(f.vp, key);
    move(f.vp, f.vp->toWidget(towards));
    type(f.vp, typed);
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
    f.vp->syncNow();
  };
  const std::size_t steps = m.history().undoCount();
  // The top, slid 300 along +X.
  moveFace(gp_Pnt(500, 500, 1000), Qt::Key_Down, gp_Pnt(800, 500, 1000), QStringLiteral("300"));
  TopoDS_Shape s = m.document().worldShape(box);
  QVERIFY(geom::validateShape(s, true).valid);
  QVERIFY(std::abs(geom::volume(s) - 1e9) < 1e-3);
  Bnd_Box b = geom::exactBounds(s);
  // Free (↓): along the cursor's way, as shown on screen (within a pixel).
  QVERIFY2(std::abs(b.CornerMax().X() - 1300) < 1.0 && std::abs(b.CornerMax().Z() - 1000) < 1e-6,
           qPrintable(QStringLiteral("%1 %2").arg(b.CornerMax().X()).arg(b.CornerMax().Z())));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(m.undo());
  f.vp->syncNow();
  // The front (y = 0), held to X with →, 200.
  moveFace(gp_Pnt(500, 0, 500), Qt::Key_Right, gp_Pnt(800, 0, 500), QStringLiteral("200"));
  s = m.document().worldShape(box);
  QVERIFY(geom::validateShape(s, true).valid);
  QVERIFY(std::abs(geom::volume(s) - 1e9) < 1e-3);
  b = geom::exactBounds(s);
  QVERIFY(std::abs(b.CornerMax().X() - 1200) < 1e-6 && std::abs(b.CornerMin().Y()) < 1e-6);
  QVERIFY(m.undo());
  f.vp->syncNow();
  // Along the normal (the default lock): still a stretch.
  moveFace(gp_Pnt(500, 500, 1000), Qt::Key_unknown, gp_Pnt(500, 500, 1400), QStringLiteral("500"));
  QVERIFY(std::abs(geom::volume(m.document().worldShape(box)) - 1.5e9) < 1e-3);
}

// STATE-03: saved (and autosaved) with only a line's start point placed:
// the file holds what was there before, nothing half drawn; the drawing
// goes on afterwards.
void GuiPhase1::state03SaveWhileDrawingKeepsTheLastState() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 1000, 1000, 1000);
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));  // the start only
  const QString file = QDir(QDir::tempPath()).filePath(QStringLiteral("state03.sbr"));
  QVERIFY(f.window.saveFile(file));
  QVERIFY(f.window.autosaveNow());
  doc::Modeler back;
  QVERIFY(back.load(file.toStdString()).ok());
  QCOMPARE(back.document().objects().size(), std::size_t(1));  // the box, no line
  // Still drawing: the second point makes the line.
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 0, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QCOMPARE(m.document().objects().size(), std::size_t(2));
}

// LOOK-06: what is not shown is not snapped to or picked: an object hidden,
// or on a tag turned off.
void GuiPhase1::look06HiddenIsNotSnappedOrPicked() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId b = f.box(3000, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Line);
  auto tipAt = [&](const gp_Pnt& p) {
    move(f.vp, f.vp->toWidget(p));
    return f.vp->snapTip();
  };
  QCOMPARE(tipAt(gp_Pnt(1000, 0, 1000)), QStringLiteral("端点"));
  QVERIFY(m.setVisible(a, false).ok());
  f.vp->syncNow();
  QVERIFY(tipAt(gp_Pnt(1000, 0, 1000)) != QStringLiteral("端点"));
  // A tag turned off.
  QVERIFY(m.setLayer(b, "Hidden tag").ok());
  m.setTagVisible("Hidden tag", false);
  f.vp->syncNow();
  QVERIFY(tipAt(gp_Pnt(4000, 0, 1000)) != QStringLiteral("端点"));
  // Not picked either.
  QTest::keyClick(f.vp, Qt::Key_Escape);
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 500)));
  click(f.vp, f.vp->toWidget(gp_Pnt(3500, 0, 500)));
  QVERIFY(f.window.selection().empty());
}

// LOOK-06: what is drawn is what snaps and picks. A corner hidden behind
// the box is not snapped, in X-ray it is; with a section cut, what is cut
// away is neither snapped nor picked, what is left still is.
void GuiPhase1::look06SectionAndXRayRules() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Line);
  auto tipAt = [&](const gp_Pnt& p) {
    move(f.vp, f.vp->toWidget(gp_Pnt(-3000, -3000, 0)));  // away first: no sticky point
    move(f.vp, f.vp->toWidget(p));
    return f.vp->snapTip();
  };
  const gp_Pnt hiddenCorner(1000, 1000, 0);
  QVERIFY(tipAt(hiddenCorner) != QStringLiteral("端点"));
  f.vp->setXRay(true);
  {
    const QString tip = tipAt(hiddenCorner);
    const gp_Pnt at = f.vp->snapTipPoint();
    QVERIFY2(tip == QStringLiteral("端点") && at.Distance(hiddenCorner) < 1.0,
             qPrintable(tip + QStringLiteral(" %1 %2 %3").arg(at.X()).arg(at.Y()).arg(at.Z())));
  }
  f.vp->setXRay(false);
  QVERIFY(tipAt(hiddenCorner) != QStringLiteral("端点"));

  // Everything above 500 cut away.
  doc::SectionPlane plane;
  plane.origin = {0, 0, 500};
  plane.normal = {0, 0, 1};
  m.setSection(plane);
  f.vp->syncNow();
  QVERIFY(tipAt(gp_Pnt(1000, 0, 1000)) != QStringLiteral("端点"));
  QCOMPARE(tipAt(gp_Pnt(1000, 0, 0)), QStringLiteral("端点"));
  // In X-ray too, the cut-away part stays out.
  f.vp->setXRay(true);
  QVERIFY(tipAt(gp_Pnt(1000, 0, 1000)) != QStringLiteral("端点"));
  f.vp->setXRay(false);

  // Picking: a click on the cut-away top edge does not take it (nor the
  // top face), only what is seen through there, cut faces included.
  QTest::keyClick(f.vp, Qt::Key_Escape);
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 1000)));
  for (const auto& e : f.window.elementSelection()) {
    const Bnd_Box b = geom::exactBounds(f.vp->elementShape(e));
    QVERIFY2(b.CornerMin().Z() < 500, qPrintable(QString::number(b.CornerMin().Z())));
  }
  // What is left is picked as before.
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 250)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  m.setSection(std::nullopt);
}

// W8 (guide calibration): a length typed right after measuring resizes the
// model (after a question; No leaves it), one undo step; inside a group,
// only that group's contents.
void GuiPhase1::measureResizesTheModel() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId b = f.box(3000, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  auto sizeOf = [&](const doc::ObjectId& id) {
    const Bnd_Box box = geom::exactBounds(m.document().worldShape(*m.document().find(id)));
    return box.CornerMax().X() - box.CornerMin().X();
  };
  auto answer = [&](QMessageBox::StandardButton button, bool* asked) {
    sbr::test::whenWindow(200, [=] {
      auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
      if (!box) return;
      *asked = true;
      box->button(button)->click();
    });
  };
  f.window.activateTool(MainWindow::ToolId::Measure);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  bool asked = false;
  answer(QMessageBox::No, &asked);
  type(f.vp, QStringLiteral("2000"));
  QVERIFY(asked);
  QVERIFY(std::abs(sizeOf(a) - 1000) < 1e-6);
  asked = false;
  answer(QMessageBox::Yes, &asked);
  type(f.vp, QStringLiteral("2000"));
  QVERIFY(asked);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(sizeOf(a) - 2000) < 1e-6);
  QVERIFY(std::abs(sizeOf(b) - 2000) < 1e-6);
  // About the origin: b moved out too.
  QVERIFY(std::abs(geom::exactBounds(m.document().worldShape(*m.document().find(b))).CornerMin().X() - 6000) < 1e-6);
  QVERIFY(m.undo());
  QVERIFY(std::abs(sizeOf(a) - 1000) < 1e-6 && std::abs(sizeOf(b) - 1000) < 1e-6);

  // Inside a group: only its contents, about the group's origin.
  QTest::keyClick(f.vp, Qt::Key_Escape);
  const auto group = m.group({b}, "G");
  QVERIFY(group);
  f.window.enterGroup(*group);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Measure);
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 0, 0)));
  asked = false;
  answer(QMessageBox::Yes, &asked);
  type(f.vp, QStringLiteral("500"));
  QVERIFY(asked);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(sizeOf(a) - 1000) < 1e-6);
  QVERIFY(std::abs(sizeOf(b) - 500) < 1e-6);
  f.window.exitGroup();
}

// W8: the rotated rectangle - first side in any direction (length typed),
// the other side across it (length typed, or snapped to a point of the
// model to tilt it); a rectangle profile (width / height editable).
void GuiPhase1::rotatedRectangleTool() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::RotatedRectangle);
  auto newest = [&]() -> const doc::Object& { return m.document().objects().back(); };
  // On the ground, turned 45 degrees: 2000 x 500.
  // (Cursor places far from the blue axis on screen: near it, the side
  // would rightly follow blue.)
  click(f.vp, f.vp->toWidget(gp_Pnt(5000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(8000, 3000, 0)));
  type(f.vp, QStringLiteral("2000"));
  move(f.vp, f.vp->toWidget(gp_Pnt(3500, 4500, 0)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const auto* r = std::get_if<doc::RectangleProfile>(&newest().recipe.base);
  QVERIFY(r);
  QVERIFY(std::abs(std::abs(r->width) - 2000) < 1e-6 && std::abs(std::abs(r->height) - 500) < 1e-6);
  const TopoDS_Face face = TopoDS::Face(m.document().worldShape(newest()));
  QVERIFY(std::abs(geom::area(face) - 1e6) < 1.0);
  QVERIFY(geom::planarFaceNormal(face)->IsParallel(gp::DZ(), 1e-9));
  const Bnd_Box b = geom::exactBounds(face);
  QVERIFY2(b.CornerMax().X() - b.CornerMin().X() > 1500, "turned, not along X");  // ~1414 + 354 across

  // Tilted: corner, first side and the other side snapped to a box's corners.
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  const std::size_t before = m.document().objects().size();
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  // Esc takes the corner back; then again.
  QTest::keyClick(f.vp, Qt::Key_Escape);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 1000, 1000)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), before + 1);
  const TopoDS_Face tilted = TopoDS::Face(m.document().worldShape(newest()));
  QVERIFY2(std::abs(geom::area(tilted) - 1000.0 * 1000 * std::sqrt(2.0)) < 1.0, qPrintable(QString::number(geom::area(tilted))));
  const gp_Dir n = *geom::planarFaceNormal(tilted);
  QVERIFY(std::abs(n.X()) < 1e-9 && std::abs(std::abs(n.Y()) - std::sqrt(0.5)) < 1e-9);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(box)) - 1e9) < 1e-3);
}

// W8: an arc started at the end of a line snaps to the bulge that carries
// on from the line smoothly ([接線]); the arc's way at the start is the
// line's way exactly.
void GuiPhase1::arcCarriesOnTangent() {
  Fixture f;
  QVERIFY(f.setUp(2000, 500));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0)}).ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Arc);
  QTest::keyClick(f.vp, Qt::Key_Control);  // the arc as a line, not a face
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));  // the line's end
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 1000, 0)));
  // The tangent bulge: half chord x tan(22.5 deg) to the right of the chord.
  move(f.vp, f.vp->toWidget(gp_Pnt(2720, 310, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("接線")), qPrintable(f.window.statusText()));
  click(f.vp, f.vp->toWidget(gp_Pnt(2720, 310, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const doc::Object& arc = m.document().objects().back();
  TopExp_Explorer e(m.document().worldShape(arc), TopAbs_EDGE);
  QVERIFY(e.More());
  BRepAdaptor_Curve c(TopoDS::Edge(e.Current()));
  gp_Pnt p;
  gp_Vec d;
  c.D1(c.FirstParameter(), p, d);
  if (p.Distance(gp_Pnt(2000, 0, 0)) > 1e-6) {
    c.D1(c.LastParameter(), p, d);
    d.Reverse();
  }
  QVERIFY(p.Distance(gp_Pnt(2000, 0, 0)) < 1e-6);
  QVERIFY2(gp_Dir(d).IsParallel(gp::DX(), 1e-6) && d.X() > 0,
           qPrintable(QStringLiteral("%1 %2 %3").arg(d.X()).arg(d.Y()).arg(d.Z())));
}

void GuiPhase1::scaleGripsOnComponentsAndGroups() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  auto component = m.makeComponent({box});
  QVERIFY(component.ok());
  gp_Trsf away;
  away.SetTranslation(gp_Vec(3000, 0, 0));
  auto other = m.copy({*component}, away, 1);
  QVERIFY(other.ok());
  f.vp->syncNow();
  auto size = [&](const doc::ObjectId& id) {
    Bnd_Box b;
    for (const doc::ObjectId& leaf : m.document().subtree(id)) {
      const doc::Object* o = m.document().find(leaf);
      if (o && !o->isContainer() && !o->shape.IsNull()) b.Add(geom::exactBounds(m.document().worldShape(*o)));
    }
    return b.CornerMax().X() - b.CornerMin().X();
  };
  auto grab = [&](ScaleTool* tool, int sx, int sy, int sz, const QString& typed) {
    const gp_Pnt g = *tool->gripPoint(sx, sy, sz);
    click(f.vp, f.vp->toWidget(g));
    move(f.vp, f.vp->toWidget(g.Translated(gp_Vec(sx, sy, sz) * 300)));
    type(f.vp, typed);
  };
  // The component: corner grip, typed factor.
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({*component});
  f.window.activateTool(MainWindow::ToolId::Scale);
  auto* tool = dynamic_cast<ScaleTool*>(f.window.activeTool());
  QVERIFY(tool && tool->hasGrips());
  grab(tool, 1, 1, 1, QStringLiteral("2"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY2(std::abs(size(*component) - 2000) < 1e-6, qPrintable(QString::number(size(*component))));
  QVERIFY(std::abs(size(other->front()) - 1000) < 1e-6);
  QVERIFY(m.undo());
  QVERIFY(std::abs(size(*component) - 1000) < 1e-6);

  // A group: grips around what is in it; one direction, then the corner.
  const doc::ObjectId a = f.box(0, 3000, 1000, 1000, 1000);
  const doc::ObjectId b = f.box(1500, 3000, 500, 1000, 1000);
  auto group = m.group({a, b});
  QVERIFY(group.ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({*group});
  f.window.activateTool(MainWindow::ToolId::Scale);
  tool = dynamic_cast<ScaleTool*>(f.window.activeTool());
  QVERIFY(tool && tool->hasGrips());
  QVERIFY(std::abs(size(*group) - 2000) < 1e-6);
  grab(tool, 1, 0, 0, QStringLiteral("4000mm"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY2(std::abs(size(*group) - 4000) < 1e-6, qPrintable(QString::number(size(*group))));
  grab(tool, 1, 1, 1, QStringLiteral("0.5"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY2(std::abs(size(*group) - 2000) < 1e-6, qPrintable(QString::number(size(*group))));
}

// Report (screenshot): inside a group, a wall front in vertical strips; a
// horizontal line drawn across all of them (from outside to outside) lay on
// top without dividing: selecting picked the whole strip. Each strip is now
// divided; a part is picked alone and pushed on its own.
void GuiPhase1::lineAcrossStripsInAGroupDividesEach() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 3000, 1000, 3000);
  QVERIFY(m.splitWithLine({gp_Pnt(1000, 0, 0), gp_Pnt(1000, 0, 3000)}).ok());
  QVERIFY(m.splitWithLine({gp_Pnt(2000, 0, 0), gp_Pnt(2000, 0, 3000)}).ok());
  auto group = m.group({box});
  QVERIFY(group.ok());
  f.vp->syncNow();
  f.window.enterGroup(*group);
  auto faces = [&] {
    int n = 0;
    for (TopExp_Explorer e(m.document().worldShape(*m.document().find(box)), TopAbs_FACE); e.More(); e.Next()) ++n;
    return n;
  };
  QCOMPARE(faces(), 8);
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 1200)));  // on the left edge
  QTest::keyClick(f.vp, Qt::Key_Right);              // along X
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 1200)));
  type(f.vp, QStringLiteral("3600"));                // past the right edge
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(faces(), 11);
  // A lower part of the middle strip is picked alone.
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 500)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  const TopoDS_Shape picked = f.vp->elementShape(f.window.elementSelection().front());
  // The part below the line (its start was snapped on the edge near 1200),
  // not the whole 3000 high strip.
  const double area = geom::area(picked);
  QVERIFY2(area > 1000.0 * 1100 && area < 1000.0 * 1300, qPrintable(QString::number(area)));
}

void GuiPhase1::moveCopyAndArray() {
  Fixture f;
  QVERIFY(f.setUp());
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId column = f.box(0, 0, 300, 300, 3000);
  f.window.setSelection({column});
  f.window.activateTool(MainWindow::ToolId::Move);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));        // base point: column corner
  QTest::keyClick(f.vp, Qt::Key_Control);                 // copy mode
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 0)));      // direction along X
  type(f.vp, QStringLiteral("3000"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  type(f.vp, QStringLiteral("x4"));                       // array of four at 3000 spacing
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(5));
  Bnd_Box all;
  for (const doc::Object& o : m.document().objects()) all.Add(geom::exactBounds(m.document().worldShape(o)));
  QVERIFY(std::abs(all.CornerMax().X() - 12300) < 1e-6);
  QCOMPARE(m.history().undoName(), std::string("Array"));
  // "/4" divides the first distance the user gave (3000), not the array's
  // 12000 (ARR-02, provisional until compared with SketchUp).
  type(f.vp, QStringLiteral("/4"));
  all.SetVoid();
  for (const doc::Object& o : m.document().objects()) all.Add(geom::exactBounds(m.document().worldShape(o)));
  QVERIFY(std::abs(all.CornerMax().X() - 3300) < 1e-6);
  QCOMPARE(m.document().objects().size(), std::size_t(5));

  const QString shot = qEnvironmentVariable("SBR_PHASE2_SHOT");
  if (!shot.isEmpty()) {
    // Add a wall with a door opening and an offset slab for the screenshot.
    const doc::ObjectId wall = f.box(-1000, 2000, 14000, 200, 3000);
    const doc::ObjectId door = f.box(2000, 1900, 900, 400, 2100);
    auto cut = m.boolean(doc::BooleanKind::Subtract, {wall, door});
    QVERIFY(cut.ok());
    geom::SketchPlane plane = geom::SketchPlane::ground();
    plane.origin = gp_Pnt(-1000, -1000, 0);
    auto slab = m.createRectangle(plane, 14000, 3200);
    auto inner = m.offset(*slab, -400);
    QVERIFY(inner.ok());
    f.window.setSelection({*cut});
    f.window.activateTool(MainWindow::ToolId::Select);
    f.vp->fitAll();
    QTest::qWait(150);
    QVERIFY(f.window.screen()->grabWindow(0).copy(f.window.frameGeometry()).save(shot));
  }
}

void GuiPhase1::rotateByTypedAngle() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId id = f.box(0, 0, 2000, 500, 500);
  f.window.setSelection({id});
  f.window.activateTool(MainWindow::ToolId::Rotate);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));        // centre
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));     // reference along +X
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 1500, 0)));   // counter-clockwise side
  type(f.vp, QStringLiteral("90"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(id));
  QVERIFY(std::abs(b.CornerMin().X() + 500) < 1e-6);
  QVERIFY(std::abs(b.CornerMax().Y() - 2000) < 1e-6);
}

void GuiPhase1::offsetToolInwards() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  doc::Modeler& m = f.window.modeler();
  auto rect = m.createRectangle(geom::SketchPlane::ground(), 2000, 2000);
  QTest::qWait(20);
  f.window.activateTool(MainWindow::ToolId::Offset);
  QTest::qWait(20);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 1000, 0)));  // inside the face
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, 300, 0)));
  type(f.vp, QStringLiteral("100"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  const doc::Object& offset = m.document().objects().back();
  QVERIFY(offset.id != *rect);
  QVERIFY(std::abs(geom::area(offset.shape) - 1800.0 * 1800.0) < 1e-3);
  // Request T2 / OFF-01: the original is now the frame around it, and a
  // typed value right after moves the frame's hole along.
  QVERIFY(std::abs(geom::area(m.document().find(*rect)->shape) - (2000.0 * 2000.0 - 1800.0 * 1800.0)) < 1e-3);
  type(f.vp, QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  QVERIFY(std::abs(geom::area(m.document().find(*rect)->shape) - (2000.0 * 2000.0 - 1400.0 * 1400.0)) < 1e-3);
}

void GuiPhase1::groupIsSelectedAsAWhole() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 500, 500, 500);
  const doc::ObjectId b = f.box(1500, 0, 500, 500, 500);
  auto g = m.group({a, b});
  QVERIFY(g.ok());
  QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(1750, 250, 500)));  // top of b
  QCOMPARE(f.window.selection().size(), std::size_t(1));
  QCOMPARE(f.window.selection().front(), *g);
}


void GuiPhase1::drawPushPullSaveReopen() {
  MainWindow window;
  window.resize(1280, 860);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  QTest::qWait(100);
  Viewport& vp = window.viewport();
  QVERIFY(vp.isInitialized());
  vp.setStandardView(Viewport::StandardView::Iso);
  {
    // Frame a ~5 m area so that the test geometry is comfortably visible.
    doc::CameraState cam;
    cam.eye = {9000, -9000, 9000};
    cam.target = {2000, 3000, 0};
    cam.up = {0, 0, 1};
    cam.perspective = true;
    vp.restoreCamera(cam);
  }
  doc::Modeler& m = window.modeler();

  // 1. Rectangle: click the origin (snaps exactly), indicate direction, type size.
  window.activateTool(MainWindow::ToolId::Rectangle);
  click(&vp, vp.toWidget(gp_Pnt(0, 0, 0)));
  move(&vp, vp.toWidget(gp_Pnt(3000, 3000, 0)));
  type(&vp, QStringLiteral("4000,6000"));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId id = m.document().objects().front().id;
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Face);
  QVERIFY(std::abs(geom::area(m.document().find(id)->shape) - 24e6) < 1e-6);

  // 2. Push/pull the face up by 3000 mm.
  window.activateTool(MainWindow::ToolId::PushPull);
  QTest::qWait(50);
  const QPoint center = vp.toWidget(gp_Pnt(2000, 3000, 0));
  click(&vp, center);
  move(&vp, vp.toWidget(gp_Pnt(2000, 3000, 1500)));
  type(&vp, QStringLiteral("3000"));
  QVERIFY2(window.lastError().isEmpty(), qPrintable(window.lastError()));
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Solid);
  EXPECT_BOX(m.document().find(id)->shape, 4000, 6000, 3000);
  QVERIFY(geom::validateShape(m.document().find(id)->shape, true).valid);

  // 3. Typing again right after the push edits the same operation (VCB
  // re-edit); it stays one undo step with the push itself.
  const std::size_t steps = m.history().undoCount();
  type(&vp, QStringLiteral("3500"));
  EXPECT_BOX(m.document().find(id)->shape, 4000, 6000, 3500);
  QCOMPARE(m.history().undoCount(), steps);
  QVERIFY(m.undo());
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Face);
  QVERIFY(m.redo());
  EXPECT_BOX(m.document().find(id)->shape, 4000, 6000, 3500);

  QTest::qWait(100);
  const QString shot = qEnvironmentVariable("SBR_SCREENSHOT");
  if (!shot.isEmpty()) QVERIFY(vp.dumpImage(shot));
  const QString windowShot = qEnvironmentVariable("SBR_WINDOW_SHOT");
  if (!windowShot.isEmpty()) {
    window.activateTool(MainWindow::ToolId::Select);
    window.setSelection({id});
    QTest::qWait(100);
    QVERIFY(window.screen()->grabWindow(0).copy(window.frameGeometry()).save(windowShot));
  }

  // 4. Save, reopen, and re-edit the extrusion parametrically (3500 -> 4500).
  const QString path = QDir::temp().filePath(QStringLiteral("sbr_gui_test.sbr"));
  QVERIFY(window.saveFile(path));
  QVERIFY(!window.isWindowModified());

  MainWindow reopened;
  reopened.resize(1280, 860);
  reopened.show();
  QVERIFY(QTest::qWaitForWindowExposed(&reopened));
  QVERIFY(reopened.openFile(path));
  doc::Modeler& m2 = reopened.modeler();
  QCOMPARE(m2.document().objects().size(), std::size_t(1));
  QCOMPARE(m2.document().objects().front().id, id);
  EXPECT_BOX(m2.document().objects().front().shape, 4000, 6000, 3500);
  QVERIFY(m2.setParameter(id, "op0.distance", 4500).ok());
  EXPECT_BOX(m2.document().find(id)->shape, 4000, 6000, 4500);
  QTest::qWait(50);
  const QString shot2 = qEnvironmentVariable("SBR_SCREENSHOT2");
  if (!shot2.isEmpty()) QVERIFY(reopened.viewport().dumpImage(shot2));
}

void GuiPhase1::lineToolClosesLoopIntoFace() {
  MainWindow window;
  window.resize(1280, 860);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  Viewport& vp = window.viewport();
  doc::CameraState cam;
  cam.eye = {500, 500, 20000};
  cam.target = {500, 500, 0};
  cam.up = {0, 1, 0};
  cam.perspective = false;
  vp.restoreCamera(cam);
  vp.fitObjects({});  // empty selection -> default framing around the origin
  doc::Modeler& m = window.modeler();

  window.activateTool(MainWindow::ToolId::Line);
  click(&vp, vp.toWidget(gp_Pnt(0, 0, 0)));
  const gp_Pnt corners[] = {gp_Pnt(1000, 0, 0), gp_Pnt(1000, 2000, 0), gp_Pnt(0, 2000, 0)};
  const QString lengths[] = {QStringLiteral("1000"), QStringLiteral("2m"), QStringLiteral("1000")};
  gp_Pnt last(0, 0, 0);
  for (int i = 0; i < 3; ++i) {
    // Indicate the direction roughly, the typed length gives the exact point.
    const gp_Vec dir(last, corners[i]);
    move(&vp, vp.toWidget(last.Translated(dir * 0.4)));
    type(&vp, lengths[i]);
    QVERIFY2(window.lastError().isEmpty(), qPrintable(window.lastError()));
    last = corners[i];
  }
  click(&vp, vp.toWidget(gp_Pnt(0, 0, 0)));  // close the loop on the start point
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::Object& face = m.document().objects().front();
  QCOMPARE(face.kind(), doc::ObjectKind::Face);
  QVERIFY(std::abs(geom::area(face.shape) - 2e6) < 1e-6);
}

void GuiPhase1::curveToolOpenAndClosed() {
  Fixture f;
  QVERIFY(f.setUp(2000, 1000));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Curve);
  // Open curve through three points, finished with Enter.
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 1500, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 0, 0)));
  QTest::keyClick(f.vp, Qt::Key_Return);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QCOMPARE(m.document().objects().front().kind(), doc::ObjectKind::Curve);
  const Bnd_Box open = geom::exactBounds(m.document().objects().front().shape);
  // The start snaps to the origin exactly; free clicks on the work plane are
  // quantised to pixels (about 18 mm per pixel at this zoom).
  QVERIFY(std::abs(open.CornerMin().X()) < 1e-6);
  QVERIFY(std::abs(open.CornerMax().X() - 4000) < 30.0);

  // Closed curve: click back on the first point.
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 3800, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 3000, 0)));
  QTest::qWait(30);
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  const TopoDS_Shape closed = m.document().objects().back().shape;
  QVERIFY(BRep_Tool::IsClosed(closed));
}

namespace {
void doubleClick(QWidget* w, const QPoint& pos) {
  // Qt order: press, release, double-click, release.
  click(w, pos);
  send(w, QEvent::MouseButtonDblClick, pos, Qt::LeftButton, Qt::LeftButton);
  send(w, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
}
}  // namespace

void GuiPhase1::selectFacesEdgesAndWholeObject() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.window.activateTool(MainWindow::ToolId::Select);
  const QPoint top = f.vp->toWidget(gp_Pnt(500, 500, 1000));

  click(f.vp, top);  // single click: only the face
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QCOMPARE(f.window.elementSelection().front().type, TopAbs_FACE);
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{box});  // owner for the panel

  doubleClick(f.vp, top);  // face + its 4 edges
  QCOMPARE(f.window.elementSelection().size(), std::size_t(5));
  if (const QString shot = qEnvironmentVariable("SBR_SELECT_SHOT"); !shot.isEmpty()) {
    QTest::qWait(100);
    QVERIFY(f.window.screen()->grabWindow(0).copy(f.window.frameGeometry()).save(shot));
  }

  auto deleteAction = [&] {
    for (QAction* a : f.window.findChildren<QAction*>()) {
      if (a->text() == QStringLiteral("削除")) return a;
    }
    return static_cast<QAction*>(nullptr);
  }();
  QVERIFY(deleteAction);
  // The face with its edges (SketchUp): the top and the sides it held go;
  // the bottom stays (open shape) and the 4 vertical edges stay as lines.
  deleteAction->trigger();
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Face);  // the bottom is left
  QCOMPARE(m.document().objects().size(), std::size_t(1 + 4));
  QVERIFY(m.undo());
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Solid);
  f.vp->syncNow();
  QTest::qWait(500);  // a fresh click series

  click(f.vp, top);
  doubleClick(f.vp, top);
  click(f.vp, top);  // third click right after the double-click: whole object
  QCOMPARE(f.window.elementSelection().size(), std::size_t(6 + 12));
  deleteAction->trigger();
  QTest::qWait(30);
  QVERIFY(!m.document().find(box));
  QVERIFY(m.undo());

  QTest::qWait(500);  // let the triple-click window expire
  click(f.vp, f.vp->toWidget(gp_Pnt(5000, 5000, 0)));  // empty space clears
  QVERIFY(f.window.elementSelection().empty());
  QVERIFY(f.window.selection().empty());
}

// Pointing at a face or an edge shows nothing (no yellow pre-highlight);
// a selected edge stays shown as selected when the cursor moves on.
void GuiPhase1::hoverDoesNotHighlightAndEdgeSelectionStays() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  const QPoint empty = f.vp->toWidget(gp_Pnt(4000, 4000, 0));
  const QPoint top = f.vp->toWidget(gp_Pnt(500, 500, 1000));
  const gp_Pnt edgeMid(500, 0, 1000);
  const QPoint edge = f.vp->toWidget(edgeMid);
  auto shot = [&] {
    move(f.vp, empty);  // nothing under the cursor first
    f.vp->renderNow();
    const QString path = QDir::temp().filePath(QStringLiteral("sbr_hover.png"));
    f.vp->dumpImage(path);
    return QImage(path);
  };
  auto pixelsDiffer = [](const QImage& a, const QImage& b) {
    int n = 0;
    for (int y = 0; y < std::min(a.height(), b.height()); y += 2) {
      for (int x = 0; x < std::min(a.width(), b.width()); x += 2) n += a.pixel(x, y) != b.pixel(x, y);
    }
    return n;
  };
  const QImage plain = shot();
  // Hovering the top face, then an edge: the picture stays the same.
  for (const QPoint& at : {top, edge}) {
    move(f.vp, at);
    f.vp->renderNow();
    const QString path = QDir::temp().filePath(QStringLiteral("sbr_hover_at.png"));
    f.vp->dumpImage(path);
    QVERIFY2(pixelsDiffer(plain, QImage(path)) < 20, qPrintable(QString::number(pixelsDiffer(plain, QImage(path)))));
  }
  // Click the edge: selected; moving away keeps it selected and shown.
  click(f.vp, edge);
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QCOMPARE(f.window.elementSelection().front().type, TopAbs_EDGE);
  const QImage selected = shot();
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QVERIFY2(pixelsDiffer(plain, selected) > 20, "the selected edge is not shown");
  move(f.vp, top);
  QTest::qWait(30);
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  const QImage still = shot();
  QVERIFY2(pixelsDiffer(selected, still) < 20, qPrintable(QString::number(pixelsDiffer(selected, still))));

  // The shape changes (here pushed up): the selected edge no longer exists
  // as it was, so it is let go and nothing stays drawn where it was.
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = m.document().objects().front().id;
  TopoDS_Face topFace;
  for (TopExp_Explorer e(m.document().worldShape(box), TopAbs_FACE); e.More(); e.Next()) {
    const auto n = geom::planarFaceNormal(TopoDS::Face(e.Current()));
    if (n && n->Z() > 0.99) topFace = TopoDS::Face(e.Current());
  }
  QVERIFY(m.pushPull(box, topFace, 500).ok());
  QTest::qWait(50);
  QVERIFY(f.window.elementSelection().empty());
  const QImage after = shot();
  f.vp->setHighlightedElements({});
  const QImage clean = shot();
  QVERIFY2(pixelsDiffer(after, clean) < 5, qPrintable(QString::number(pixelsDiffer(after, clean))));
}

void GuiPhase1::pushPullDoesNotSelectWholeObject() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.window.activateTool(MainWindow::ToolId::PushPull);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1500)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(geom::exactBounds(m.document().worldShape(box)).CornerMax().Z() - 1500) < 1e-6);
  QVERIFY(f.window.selection().empty());
  QVERIFY(f.window.elementSelection().empty());
}

void GuiPhase1::eachToolHasItsCursor() {
  Fixture f;
  QVERIFY(f.setUp());
  f.window.activateTool(MainWindow::ToolId::Select);
  QCOMPARE(f.vp->cursor().shape(), Qt::ArrowCursor);
  for (auto id : {MainWindow::ToolId::Line, MainWindow::ToolId::Rectangle, MainWindow::ToolId::PushPull,
                  MainWindow::ToolId::Move, MainWindow::ToolId::Rotate, MainWindow::ToolId::Offset,
                  MainWindow::ToolId::Curve, MainWindow::ToolId::Circle,
                  MainWindow::ToolId::Measure, MainWindow::ToolId::Revolve, MainWindow::ToolId::Arc,
                  MainWindow::ToolId::Paint, MainWindow::ToolId::Eraser, MainWindow::ToolId::Protractor,
                  MainWindow::ToolId::Polygon, MainWindow::ToolId::Scale, MainWindow::ToolId::Wall,
                  MainWindow::ToolId::Slab, MainWindow::ToolId::Opening, MainWindow::ToolId::RotatedRectangle}) {
    f.window.activateTool(id);
    QCOMPARE(f.vp->cursor().shape(), Qt::BitmapCursor);
    QVERIFY(!f.vp->cursor().pixmap().isNull());
  }
  // Orbiting shows a grabbing hand and restores the tool cursor afterwards.
  const QPoint c = f.vp->rect().center();
  send(f.vp, QEvent::MouseButtonPress, c, Qt::MiddleButton, Qt::MiddleButton);
  QCOMPARE(f.vp->cursor().shape(), Qt::ClosedHandCursor);
  send(f.vp, QEvent::MouseButtonRelease, c, Qt::MiddleButton, Qt::NoButton);
  QCOMPARE(f.vp->cursor().shape(), Qt::BitmapCursor);
}

void GuiPhase1::revolveToolAndTypedAngle() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  // Vertical profile x 0..500, z 0..2000 in the XZ plane.
  auto profile = m.createRectangle(geom::SketchPlane::fromNormal(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0)), 500, 2000);
  QVERIFY(profile.ok());
  QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::Revolve);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(250, 0, 1000)));   // the profile
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));        // axis start (origin snap)
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 2000)));     // axis end (blue axis inference)
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const double full = M_PI * 500 * 500 * 2000;
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*profile)) - full) < full * 1e-6);
  type(f.vp, QStringLiteral("90"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*profile)) - full / 4) < full * 1e-6);
}

void GuiPhase1::pushPullDoubleClickRepeatsDistance() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId b = f.box(2000, 0, 1000, 1000, 1000);
  f.window.activateTool(MainWindow::ToolId::PushPull);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1400)));
  type(f.vp, QStringLiteral("400"));
  doubleClick(f.vp, f.vp->toWidget(gp_Pnt(2500, 500, 1000)));
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(geom::exactBounds(m.document().worldShape(a)).CornerMax().Z() - 1400) < 1e-6);
  QVERIFY(std::abs(geom::exactBounds(m.document().worldShape(b)).CornerMax().Z() - 1400) < 1e-6);
}

void GuiPhase1::orbitKeepsPointUnderCursorFixed() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  f.box(0, 0, 1000, 1000, 1000);
  const gp_Pnt corner(1000, 0, 1000);
  const QPoint start = f.vp->toWidget(corner);  // snaps to this vertex
  send(f.vp, QEvent::MouseButtonPress, start, Qt::MiddleButton, Qt::MiddleButton);
  for (int i = 1; i <= 10; ++i) {
    send(f.vp, QEvent::MouseMove, start + QPoint(8 * i, 3 * i), Qt::NoButton, Qt::MiddleButton);
  }
  send(f.vp, QEvent::MouseButtonRelease, start + QPoint(80, 30), Qt::MiddleButton, Qt::NoButton);
  const QPoint after = f.vp->toWidget(corner);
  QVERIFY2((after - start).manhattanLength() <= 2,
           qPrintable(QStringLiteral("pivot moved from %1,%2 to %3,%4")
                          .arg(start.x()).arg(start.y()).arg(after.x()).arg(after.y())));
  // Toolbar shows icons.
  for (QAction* a : f.window.findChildren<QAction*>()) {
    if (a->text() == QStringLiteral("プッシュ/プル")) QVERIFY(!a->icon().isNull());
  }
}

void GuiPhase1::drawOnWallAndPushInCutsOpening() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId wall = f.box(0, 0, 4000, 200, 3000);
  const double full = 4000.0 * 200 * 3000;

  // Rectangle tool: first corner on the wall's front (-Y) face.
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 300)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1600, 0, 1500)));
  type(f.vp, QStringLiteral("900,2100"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  // Push/pull the outline into the wall: it becomes an opening.
  f.window.activateTool(MainWindow::ToolId::PushPull);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(1450, 0, 1350)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1450, 150, 1350)));
  type(f.vp, QStringLiteral("200"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId cut = m.document().objects().front().id;
  QVERIFY(std::abs(geom::volume(m.document().worldShape(cut)) - (full - 900.0 * 2100 * 200)) < 1.0);
  QVERIFY(!m.document().find(wall));

  // Typing again re-edits the depth (niche of 100 mm).
  type(f.vp, QStringLiteral("100"));
  QVERIFY(std::abs(geom::volume(m.document().worldShape(cut)) - (full - 900.0 * 2100 * 100)) < 1.0);

  if (const QString shot = qEnvironmentVariable("SBR_OPENING_SHOT"); !shot.isEmpty()) {
    type(f.vp, QStringLiteral("200"));
    f.window.activateTool(MainWindow::ToolId::Select);
    f.vp->fitAll();
    QTest::qWait(100);
    QVERIFY(f.window.screen()->grabWindow(0).copy(f.window.frameGeometry()).save(shot));
  }
}

void GuiPhase1::tapeMeasureReadsDistance() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 1000, 2000, 3000);
  const std::size_t undo = m.history().undoCount();
  f.window.activateTool(MainWindow::ToolId::Measure);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 3000)));     // top corner
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));     // visible bottom corner
  auto* tool = dynamic_cast<MeasureTool*>(f.window.activeTool());
  QVERIFY(tool && tool->lastDistance());
  QVERIFY(std::abs(*tool->lastDistance() - std::sqrt(1e6 + 9e6)) < 1e-6);
  QCOMPARE(m.history().undoCount(), undo);  // the model is untouched
}

void GuiPhase1::tapeMeasurePullsGuideOffEdge() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 6000, 2000, 3000);
  f.window.activateTool(MainWindow::ToolId::Measure);
  // Start on the middle of the top front edge (along X), click on the top
  // face: a guide parallel to the edge at the clicked offset.
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 3000)));  // mid-edge, away from the midpoint
  move(f.vp, f.vp->toWidget(gp_Pnt(1100, 700, 3000)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1100, 700, 3000)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  std::vector<doc::GuideLine> guides;
  for (const doc::Object& o : m.document().objects()) {
    if (o.kind() == doc::ObjectKind::Guide) guides.push_back(std::get<doc::GuideLine>(o.recipe.base));
  }
  QCOMPARE(guides.size(), std::size_t(1));
  QVERIFY(guides[0].direction.IsParallel(gp::DX(), 1e-9));
  QVERIFY2(std::abs(guides[0].point.Y() - 700) < 100.0, qPrintable(QString::number(guides[0].point.Y())));
  QVERIFY(std::abs(guides[0].point.Z() - 3000) < 1e-6);

  // Typed offset: start on the same edge, show the side, type the distance.
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 3000)));  // mid-edge, away from the midpoint
  move(f.vp, f.vp->toWidget(gp_Pnt(2500, 600, 3000)));
  type(f.vp, QStringLiteral("1200"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const doc::Object& last = m.document().objects().back();
  QCOMPARE(last.kind(), doc::ObjectKind::Guide);
  const gp_Pnt& p = std::get<doc::GuideLine>(last.recipe.base).point;
  QVERIFY2(std::abs(p.Y() - 1200) < 1e-6 && std::abs(p.Z() - 3000) < 1e-6, qPrintable(QString("%1 %2").arg(p.Y()).arg(p.Z())));

  QVERIFY(m.clearGuides().ok());
  QCOMPARE(m.document().objects().size(), std::size_t(1));
}

void GuiPhase1::protractorPlacesAngledGuide() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Protractor);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));     // centre: origin
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));  // base: red axis
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 900, 0))); // counter-clockwise side
  type(f.vp, QStringLiteral("30"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::Object& g = m.document().objects().front();
  QCOMPARE(g.kind(), doc::ObjectKind::Guide);
  const auto& line = std::get<doc::GuideLine>(g.recipe.base);
  QVERIFY(line.point.Distance(gp::Origin()) < 1e-6);
  QVERIFY(line.direction.IsParallel(gp_Dir(std::cos(M_PI / 6), std::sin(M_PI / 6), 0), 1e-9));

  // The line tool snaps onto the guide, also far from where it was placed.
  QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::Line);
  const gp_Pnt onGuide = gp::Origin().Translated(gp_Vec(line.direction) * 3000);
  const gp_Lin guideLine(line.point, line.direction);
  click(f.vp, f.vp->toWidget(onGuide) + QPoint(1, 1));
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, -1000, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  bool touches = false;
  for (const doc::Object& o : m.document().objects()) {
    if (o.kind() != doc::ObjectKind::Curve) continue;
    for (TopExp_Explorer v(m.document().worldShape(o), TopAbs_VERTEX); v.More(); v.Next()) {
      touches |= guideLine.Distance(BRep_Tool::Pnt(TopoDS::Vertex(v.Current()))) < 1e-6;
    }
  }
  QVERIFY(touches);
}

void GuiPhase1::gridLinesSnapAtCrossings() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  QVERIFY2(f.window.createGrid(QStringLiteral("3600*2"), QStringLiteral("3.6m")), qPrintable(f.window.lastError()));
  QTest::qWait(30);
  // A rectangle from crossing X2/Y1 to crossing X3/Y2, clicked a little off.
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  click(f.vp, f.vp->toWidget(gp_Pnt(3600, 0, 0)) + QPoint(2, -2));
  click(f.vp, f.vp->toWidget(gp_Pnt(7200, 3600, 0)) + QPoint(-2, 2));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const doc::Object& room = m.document().objects().back();
  QCOMPARE(room.kind(), doc::ObjectKind::Face);
  QVERIFY(std::abs(geom::area(m.document().worldShape(room)) - 3600.0 * 3600.0) < 1e-3);
  QVERIFY(!f.window.createGrid(QStringLiteral("3600*a"), QString()));
  QVERIFY(!f.window.lastError().isEmpty());
}

void GuiPhase1::copyPasteFollowsCursor() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.window.paste();  // nothing copied yet
  QVERIFY(!f.window.lastError().isEmpty());
  f.window.setSelection({box});
  QVERIFY(f.window.copySelection());
  f.window.paste();
  QVERIFY(dynamic_cast<PasteTool*>(f.window.activeTool()));
  move(f.vp, f.vp->toWidget(gp_Pnt(2500, 0, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);  // changed my mind
  QVERIFY(dynamic_cast<SelectTool*>(f.window.activeTool()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));

  f.window.paste();
  // Onto the box's top corner (endpoint snap): stacked exactly.
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 1000)) + QPoint(2, 1));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 1000)) + QPoint(2, 1));
  QTest::qWait(30);
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  const doc::ObjectId copy = m.document().objects().back().id;
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{copy});
  QVERIFY(dynamic_cast<SelectTool*>(f.window.activeTool()));
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(copy));
  double x0, y0, z0, x1, y1, z1;
  b.Get(x0, y0, z0, x1, y1, z1);
  QVERIFY2(std::abs(x0 - 1000) < 1e-6 && std::abs(y0) < 1e-6 && std::abs(z0 - 1000) < 1e-6, qPrintable(QString("%1 %2 %3").arg(x0).arg(y0).arg(z0)));

  // Cut + paste in place: same spot, one undo brings the cut back.
  QVERIFY(f.window.cutSelection());
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QVERIFY(f.window.pasteInPlace());
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(1));
}

void GuiPhase1::polygonToolSidesAndRadius() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Polygon);
  type(f.vp, QStringLiteral("8s"));
  auto* tool = dynamic_cast<PolygonTool*>(f.window.activeTool());
  QVERIFY(tool && tool->sides() == 8);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(300, 300, 0)));
  type(f.vp, QStringLiteral("1000"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId id = m.document().objects().front().id;
  QVERIFY(std::abs(geom::area(m.document().worldShape(id)) - 2.0 * std::sqrt(2.0) * 1e6) < 1e-3);
  type(f.vp, QStringLiteral("4s"));  // re-edit the last polygon
  QVERIFY(std::abs(geom::area(m.document().worldShape(id)) - 2.0e6) < 1e-3);
  type(f.vp, QStringLiteral("2s"));
  QVERIFY(!f.window.lastError().isEmpty());
}

void GuiPhase1::exportImageWritesPng() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  f.box(0, 0, 1000, 1000, 1000);
  const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr-export-test.png"));
  QFile::remove(path);
  QVERIFY2(f.window.exportImage(path), qPrintable(f.window.lastError()));
  QImage image(path);
  QVERIFY(!image.isNull());
  QVERIFY(image.width() > 100 && image.height() > 100);
}

void GuiPhase1::typedUnitsDoNotTriggerShortcuts() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateWindow();  // shortcuts only fire in the active window
  QTest::qWait(50);
  QVERIFY(f.window.isActiveWindow());
  f.window.activateTool(MainWindow::ToolId::Circle);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(300, 300, 0)));
  type(f.vp, QStringLiteral("0.5m"));  // "m" must not pick the move tool
  QVERIFY(dynamic_cast<CircleTool*>(f.window.activeTool()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QVERIFY(std::abs(geom::area(m.document().objects().front().shape) - M_PI * 500 * 500) < 1.0);
  // A lone letter still switches tools.
  QTest::keyClick(f.vp, Qt::Key_M);
  QTest::qWait(30);
  QVERIFY(dynamic_cast<MoveTool*>(f.window.activeTool()));
}

void GuiPhase1::scaleToolFactorAndLength() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.window.activateTool(MainWindow::ToolId::Scale);
  // Nothing selected yet, and nothing where it is clicked (lane modeltools1: a click on a thing takes that thing, as Move's).
  click(f.vp, f.vp->toWidget(gp_Pnt(1800, 0, 0)));
  QVERIFY(!f.window.lastError().isEmpty());
  QVERIFY(f.window.selection().empty());
  f.window.setSelection({box});
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));     // fixed point: origin
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));  // reference: bottom corner
  move(f.vp, f.vp->toWidget(gp_Pnt(1800, 0, 0)));
  type(f.vp, QStringLiteral("2"));
  QCOMPARE(boxMismatch(m.document().worldShape(box), 2000, 2000, 2000), QString());
  type(f.vp, QStringLiteral("3m"));  // re-edit: reference length becomes 3 m
  QCOMPARE(boxMismatch(m.document().worldShape(box), 3000, 3000, 3000), QString());
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(dynamic_cast<ScaleTool*>(f.window.activeTool()));
}

// SketchUp's scale grips: the +X face grip makes the 1000 cube 2000 wide
// only, the top grip 3000 high only (the opposite side stays); a corner
// keeps the proportions; Ctrl scales about the centre. One undo each.
void GuiPhase1::scaleGripsStretchEachDirection() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.window.setSelection({box});
  f.window.activateTool(MainWindow::ToolId::Scale);
  f.window.setSelection({box});
  auto* tool = dynamic_cast<ScaleTool*>(f.window.activeTool());
  QVERIFY(tool);
  if (!tool->hasGrips()) {  // the selection came after activation
    f.window.activateTool(MainWindow::ToolId::Scale);
    tool = dynamic_cast<ScaleTool*>(f.window.activeTool());
  }
  QVERIFY(tool && tool->hasGrips());
  QCOMPARE(f.vp->gripCount(), std::size_t(26));  // small cubes
  const std::size_t steps = m.history().undoCount();
  auto drag = [&](int sx, int sy, int sz, const QString& typed) {
    const gp_Pnt g = *tool->gripPoint(sx, sy, sz);
    click(f.vp, f.vp->toWidget(g));
    move(f.vp, f.vp->toWidget(g.Translated(gp_Vec(sx, sy, sz) * 200)));
    type(f.vp, typed);
  };
  drag(1, 0, 0, QStringLiteral("2000mm"));
  EXPECT_BOX(m.document().worldShape(box), 2000, 1000, 1000);
  drag(0, 0, 1, QStringLiteral("3000mm"));
  EXPECT_BOX(m.document().worldShape(box), 2000, 1000, 3000);
  QCOMPARE(m.history().undoCount(), steps + 2);
  // Typed again right after: the last stretch is changed, not stacked.
  type(f.vp, QStringLiteral("2"));
  EXPECT_BOX(m.document().worldShape(box), 2000, 1000, 2000);
  QCOMPARE(m.history().undoCount(), steps + 2);
  // A corner: everything by the same factor, the opposite corner fixed.
  drag(1, 1, 1, QStringLiteral("0.5"));
  EXPECT_BOX(m.document().worldShape(box), 1000, 500, 1000);
  // Ctrl: about the centre (both sides move).
  const gp_Pnt g = *tool->gripPoint(1, 0, 0);
  QTest::keyPress(f.vp, Qt::Key_Control);
  send(f.vp, QEvent::MouseButtonPress, f.vp->toWidget(g), Qt::LeftButton, Qt::LeftButton,
       Qt::ControlModifier);
  QTest::keyRelease(f.vp, Qt::Key_Control);
  type(f.vp, QStringLiteral("3"));
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(box));
  QVERIFY2(std::abs(b.CornerMin().X() + 1000) < 1e-6 && std::abs(b.CornerMax().X() - 2000) < 1e-6,
           qPrintable(QStringLiteral("%1 %2").arg(b.CornerMin().X()).arg(b.CornerMax().X())));
  QVERIFY(m.undo());
  EXPECT_BOX(m.document().worldShape(box), 1000, 500, 1000);
  // By the mouse alone: the +Y face grip dragged 500 further, then clicked.
  tool->cancel();
  const gp_Pnt y = *tool->gripPoint(0, 1, 0);
  click(f.vp, f.vp->toWidget(y));
  click(f.vp, f.vp->toWidget(y.Translated(gp_Vec(0, 500, 0))));
  const Bnd_Box d = geom::exactBounds(m.document().worldShape(box));
  QVERIFY2(std::abs(d.CornerMax().Y() - 1000) < 15 && std::abs(d.CornerMin().Y()) < 1e-6 &&
               std::abs(d.CornerMax().X() - 1000) < 1e-6,
           qPrintable(QStringLiteral("%1 %2").arg(d.CornerMin().Y()).arg(d.CornerMax().Y())));
  QCOMPARE(f.vp->gripCount(), std::size_t(26));
  // Another tool: no grips or box left behind.
  f.window.activateTool(MainWindow::ToolId::Select);
  QCOMPARE(f.vp->gripCount(), std::size_t(0));
  f.window.activateTool(MainWindow::ToolId::Line);
  QCOMPARE(f.vp->gripCount(), std::size_t(0));
}

// ScreenTip: the label beside the cursor names the snap the tool takes
// (端点, 中点, エッジ上, 面上, 作業平面上), and the point it names is the
// one committed; it covers neither the cursor nor the point, stays in the
// view, and goes away on Esc, a tool change, leaving the view and in the
// select tool.
void GuiPhase1::snapTipNamesTheAdoptedPoint() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::CameraState cam;
  cam.eye = {500 - 6000, 500 - 8000, 9000};
  cam.target = {500, 500, 0};
  cam.up = {0, 0, 1};
  cam.perspective = false;
  cam.scale = 5000;
  f.vp->restoreCamera(cam);
  QTest::qWait(30);
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Line);
  auto tipAt = [&](const gp_Pnt& p) {
    const QPoint at = f.vp->toWidget(p);
    move(f.vp, at);
    const QRect r = f.vp->snapTipRect();
    const QPoint marker = f.vp->toWidget(f.vp->snapTipPoint());
    if (!f.vp->snapTip().isEmpty()) {
      if (r.contains(at) || r.contains(marker)) return QStringLiteral("covers the cursor or the point");
      if (!f.vp->rect().contains(r)) return QStringLiteral("outside the view");
    }
    return f.vp->snapTip();
  };
  QCOMPARE(tipAt(gp_Pnt(1000, 0, 1000)), QStringLiteral("端点"));
  QVERIFY(f.vp->snapTipPoint().Distance(gp_Pnt(1000, 0, 1000)) < 1e-6);
  QCOMPARE(tipAt(gp_Pnt(500, 0, 1000)), QStringLiteral("中点"));
  QCOMPARE(tipAt(gp_Pnt(250, 0, 1000)), QStringLiteral("エッジ上"));
  QCOMPARE(tipAt(gp_Pnt(400, 600, 1000)), QStringLiteral("面上"));
  QCOMPARE(tipAt(gp_Pnt(2500, -1000, 0)), QStringLiteral("作業平面上"));

  // What the label named is where the line goes.
  QCOMPARE(tipAt(gp_Pnt(500, 0, 1000)), QStringLiteral("中点"));
  const gp_Pnt start = f.vp->snapTipPoint();
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 1000)));
  QCOMPARE(tipAt(gp_Pnt(2500, -1000, 0)), QStringLiteral("作業平面上"));
  const gp_Pnt end = f.vp->snapTipPoint();
  click(f.vp, f.vp->toWidget(gp_Pnt(2500, -1000, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);  // the line is made; the tip goes
  QVERIFY(f.vp->snapTip().isEmpty());
  // The line runs from exactly the one point to the other. It may be in
  // pieces: it may have joined the box it starts on, and on the box's
  // front face plane (which face an edge pixel picks depends on the
  // display) it divides that face on its way.
  const gp_Vec along(start, end);
  auto onLine = [&](const gp_Pnt& p) {
    const gp_Vec v(start, p);
    return v.Crossed(along).Magnitude() < 1e-6 * along.Magnitude() && v.Dot(along) > -1e-6 &&
           v.Dot(along) < along.SquareMagnitude() + 1e-6;
  };
  bool startFound = false, endFound = false;
  for (const doc::Object& o : m.document().objects()) {
    for (TopExp_Explorer e(m.document().worldShape(o), TopAbs_EDGE); e.More(); e.Next()) {
      const TopoDS_Edge edge = TopoDS::Edge(e.Current());
      const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(edge)), b = BRep_Tool::Pnt(TopExp::LastVertex(edge));
      if (a.Distance(b) < 1e-6 || !onLine(a) || !onLine(b)) continue;
      if (a.Distance(start) < 1e-6 || b.Distance(start) < 1e-6) startFound = true;
      if (a.Distance(end) < 1e-6 || b.Distance(end) < 1e-6) endFound = true;
    }
  }
  if (!startFound || !endFound) {
    // Which edges there are instead (to tell what became of the line).
    qWarning("start (%g,%g,%g) end (%g,%g,%g)", start.X(), start.Y(), start.Z(), end.X(), end.Y(), end.Z());
    for (const doc::Object& o : m.document().objects()) {
      for (TopExp_Explorer e(m.document().worldShape(o), TopAbs_EDGE); e.More(); e.Next()) {
        const TopoDS_Edge edge = TopoDS::Edge(e.Current());
        const gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(edge)), b = BRep_Tool::Pnt(TopExp::LastVertex(edge));
        qWarning("%s: (%g,%g,%g)-(%g,%g,%g)", o.name.c_str(), a.X(), a.Y(), a.Z(), b.X(), b.Y(), b.Z());
      }
    }
  }
  QVERIFY(startFound && endFound);

  // Gone when leaving the view, on a tool change, in select.
  QCOMPARE(tipAt(gp_Pnt(1000, 0, 1000)), QStringLiteral("端点"));
  QEvent leave(QEvent::Leave);
  QApplication::sendEvent(f.vp, &leave);
  QVERIFY(f.vp->snapTip().isEmpty());
  QCOMPARE(tipAt(gp_Pnt(1000, 0, 1000)), QStringLiteral("端点"));
  f.window.activateTool(MainWindow::ToolId::Select);
  QVERIFY(f.vp->snapTip().isEmpty());
  QCOMPARE(tipAt(gp_Pnt(1000, 0, 1000)), QString());
  // Other snapping tools show it the same way.
  // (The line drawn starts at the front edge's midpoint: an end point
  // there now; the left edge's midpoint is untouched.)
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  QCOMPARE(tipAt(gp_Pnt(500, 0, 1000)), QStringLiteral("端点"));
  QCOMPARE(tipAt(gp_Pnt(0, 500, 1000)), QStringLiteral("中点"));
  f.window.activateTool(MainWindow::ToolId::Move);
  QCOMPARE(tipAt(gp_Pnt(1000, 0, 1000)), QStringLiteral("端点"));
}

// SketchUp's lock: a locked object is still clicked and selected (whole,
// shown red), but not edited: delete and push/pull are refused with the
// reason, double-click does not open it; right-click locks and unlocks.
void GuiPhase1::lockedObjectsSelectableNotEditable() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  auto action = [](QMenu* menu, const QString& text) -> QAction* {
    for (QAction* a : menu->actions()) {
      if (a->text() == text) return a;
    }
    return nullptr;
  };
  f.window.activateTool(MainWindow::ToolId::Select);
  const QPoint side = f.vp->toWidget(gp_Pnt(500, 0, 500));
  QMenu* menu = f.window.buildContextMenu(side);
  QAction* lock = action(menu, QStringLiteral("ロック"));
  QVERIFY(lock);
  lock->trigger();
  delete menu;
  QVERIFY(m.document().find(box)->locked);
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{box});  // stays selected, shown red

  // Clicked: the whole object, not a face.
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 3000, 0)));
  QVERIFY(f.window.selection().empty());
  click(f.vp, side);
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{box});
  QVERIFY(f.window.elementSelection().empty());
  // Double-click does not open it or pick its faces, nor move the view;
  // neither does a double-click on empty space.
  doc::CameraState before, after;
  f.vp->storeCamera(before);
  QTest::mouseDClick(f.vp, Qt::LeftButton, Qt::NoModifier, side);
  QTest::qWait(30);
  QVERIFY(f.window.elementSelection().empty());
  QTest::mouseDClick(f.vp, Qt::LeftButton, Qt::NoModifier, f.vp->toWidget(gp_Pnt(5000, -5000, 0)));
  QTest::qWait(30);
  f.vp->storeCamera(after);
  QVERIFY(gap(before, after) < 1e-9);
  click(f.vp, side);

  // Not edited: delete is refused with the reason, nothing changes.
  const std::size_t steps = m.history().undoCount();
  f.window.clearLastError();
  menu = f.window.buildContextMenu(side);
  QVERIFY(!action(menu, QStringLiteral("削除")));  // only unlocking is offered
  QAction* unlock = action(menu, QStringLiteral("ロック解除"));
  QVERIFY(unlock);
  delete menu;
  QAction* erase = nullptr;
  for (QAction* a : f.window.findChildren<QAction*>()) {
    if (a->text() == QStringLiteral("削除")) erase = a;
  }
  QVERIFY(erase);
  erase->trigger();
  QTest::qWait(30);
  QVERIFY(m.document().find(box));
  QVERIFY(f.window.lastError().contains(QStringLiteral("ロック")));
  QCOMPARE(m.history().undoCount(), steps);

  // Unlocked from the right-click menu: editable again.
  menu = f.window.buildContextMenu(side);
  action(menu, QStringLiteral("ロック解除"))->trigger();
  delete menu;
  QVERIFY(!m.document().find(box)->locked);
  click(f.vp, side);
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));  // a face again
}

// Inside a group (double-click): a dotted box around it shows where one is
// working (SketchUp); it follows the group's contents and goes on leaving.
void GuiPhase1::groupEditShowsDottedBox() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  auto group = m.group({box}, "G");
  QVERIFY(group.ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  QVERIFY(!f.vp->hasEditBox());
  doubleClick(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  QTest::qWait(30);
  QCOMPARE(m.activeGroup(), *group);
  QVERIFY(f.vp->hasEditBox());
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(30);
  QVERIFY(m.activeGroup().empty());
  QVERIFY(!f.vp->hasEditBox());
}

// Review C / R04: AI requests that only read must not reset a half-drawn
// shape; model writes still interrupt it (cleanly, before running).
void GuiPhase1::aiReadsKeepDrawingInProgress() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(3000, 3000, 500, 500, 500);
  AiBridge* bridge = f.window.aiBridge();
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));  // first corner placed
  const std::size_t steps = m.history().undoCount();
  const std::string reads[] = {
      R"({"command": "list_objects"})",
      R"({"command": "get_object", "args": {"id": ")" + box + R"("}})",
      R"({"command": "describe"})",
      R"({"command": "get_selection"})",
      R"({"command": "list_scenes"})",
      R"({"command": "proposal_status"})",
      R"({"command": "preview", "args": {"commands": [{"command": "delete", "args": {"ids": [")" + box + R"("]}}]}})",
  };
  for (const std::string& r : reads) {
    const auto reply = nlohmann::json::parse(bridge->execute(r));
    QVERIFY2(reply.value("ok", false), r.c_str());
  }
  QCOMPARE(m.history().undoCount(), steps);
  // The rectangle started before the reads is finished with typed sizes.
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 1000, 0)));
  type(f.vp, QStringLiteral("2000,1000"));
  QCOMPARE(m.history().undoCount(), steps + 1);
  const doc::Object& rect = m.document().objects().back();
  QCOMPARE(rect.kind(), doc::ObjectKind::Face);
  const double area = geom::area(m.document().worldShape(rect));
  QVERIFY2(std::abs(area - 2000.0 * 1000.0) < 1.0, qPrintable(QString::number(area)));

  // A write interrupts the drawing first: the next click starts anew.
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 2000, 0)));
  const auto reply = nlohmann::json::parse(bridge->execute(
      R"({"command": "create_box", "args": {"origin": [6000, 0, 0], "width": 100, "depth": 100, "height": 100}})"));
  QVERIFY(reply.value("ok", false));
  const std::size_t afterWrite = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 3000, 0)));  // only a first corner now
  QCOMPARE(m.history().undoCount(), afterWrite);
}

// Review B / R03: a proposal is summarised from the change set its trial
// run recorded, so a rotation about the origin or a hide is not lost, and
// applying it commits the same change set.
void GuiPhase1::proposalShowsRotationAndHide() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId other = f.box(3000, 0, 500, 500, 500);
  AiBridge* bridge = f.window.aiBridge();
  const std::string request =
      R"({"command": "propose", "args": {"commands": [
           {"command": "rotate", "args": {"ids": [")" + box + R"("], "axis_origin": [0, 0, 0], "angle": 90}},
           {"command": "hide", "args": {"ids": [")" + other + R"("]}}]}})";
  const auto reply = nlohmann::json::parse(bridge->execute(request));
  QVERIFY2(reply.value("ok", false), reply.dump().c_str());
  const auto& result = reply["result"];
  QCOMPARE(result["changed"].get<int>(), 2);
  QVERIFY(f.window.hasPendingProposal());
  QVERIFY(f.vp->hasProposalGhost());
  QCOMPARE(m.document().find(box)->visible, true);  // nothing applied yet

  f.window.applyProposal();
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(!m.document().find(other)->visible);
  QVERIFY(m.history().lastCommand());
  const doc::ChangeSummary committed = doc::summarize(*m.history().lastCommand());
  QCOMPARE(committed.modified.size(), std::size_t(2));
  QVERIFY(committed.modified[0].aspects & doc::kPlacement);
  QVERIFY(committed.modified[1].aspects & doc::kVisibility);
}

// Entering a group fades everything else (and leaving brings it back)
// by changing only the display aspects, not by rebuilding the display.
void GuiPhase1::groupEditFadesTheRest() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId outside = f.box(0, 0, 1000, 1000, 1000);
  QVERIFY(m.setColor(outside, doc::Color{0.8, 0.1, 0.1}).ok());
  auto group = m.group({f.box(3000, 0, 1000, 1000, 1000)}, "G");
  QVERIFY(group.ok());
  f.vp->syncNow();
  auto pixel = [&] {
    f.vp->redraw();
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_fade.png"));
    if (!f.vp->dumpImage(path)) return QColor();
    const QImage shot(path);
    const QPoint at = f.vp->toWidget(gp_Pnt(500, 0, 500));
    const double ratio = static_cast<double>(shot.width()) / f.vp->width();
    return shot.pixelColor(static_cast<int>(at.x() * ratio), static_cast<int>(at.y() * ratio));
  };
  const QColor before = pixel();
  QVERIFY2(before.red() > 2 * before.green(), qPrintable(before.name()));  // red face
  f.window.enterGroup(*group);
  f.vp->syncNow();
  const QColor faded = pixel();
  QVERIFY2(faded.green() > before.green() + 40, qPrintable(before.name() + QStringLiteral(" -> ") + faded.name()));
  f.window.exitGroup();
  f.vp->syncNow();
  const QColor after = pixel();
  QVERIFY2(std::abs(after.green() - before.green()) < 8, qPrintable(before.name() + QStringLiteral(" / ") + after.name()));
}

// Leaving a component edit with many placements: the window answers again
// after one slice of the display update; the rest follows in slices until
// every placement shows the edited definition (and picks on it).
void GuiPhase1::componentEditUpdatesPlacementsInSlices() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  auto instance = m.makeComponent({f.box(0, 0, 400, 400, 400)}, "Block");
  QVERIFY(instance.ok());
  gp_Trsf dx, dy;
  dx.SetTranslation(gp_Vec(600, 0, 0));
  dy.SetTranslation(gp_Vec(0, 600, 0));
  auto row = m.copy({*instance}, dx, 24);
  QVERIFY(row.ok());
  std::vector<doc::ObjectId> firstRow{*instance};
  firstRow.insert(firstRow.end(), row->begin(), row->end());
  QVERIFY(m.copy(firstRow, dy, 23).ok());  // 600 placements
  f.vp->syncNow();
  f.window.enterGroup(*instance);
  const doc::ObjectId inside = m.document().children(m.activeGroup()).front();
  QVERIFY(m.move({inside}, gp_Vec(0, 0, 1000)).ok());
  f.window.exitGroup();
  QTRY_VERIFY_WITH_TIMEOUT(!f.vp->syncPending(), 20000);
  // The far corner placement shows (and picks) the block raised by 1000.
  const QPoint top = f.vp->toWidget(gp_Pnt(24 * 600 + 200, 23 * 600 + 200, 1400));
  const auto hit = f.vp->faceAt(top);
  QVERIFY(hit && std::abs(hit->first.Z() - 1400) < 1.0);
}

// Entering one of many copied component placements / groups, editing in
// it and leaving it again (seconds with thousands of copies). Skipped
// unless SBR_BENCH_N is set; prints timings.
void GuiPhase1::benchEnterManyCopies() {
  const int n = qEnvironmentVariableIntValue("SBR_BENCH_N");
  if (n <= 0) QSKIP("set SBR_BENCH_N to run the benchmark");
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  auto timed = [](const std::function<void()>& fn) {
    QElapsedTimer t;
    t.start();
    fn();
    return t.nsecsElapsed() / 1e6;
  };
  const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
  auto array = [&](const doc::ObjectId& first) {
    gp_Trsf dx, dz;
    dx.SetTranslation(gp_Vec(1800, 0, 0));
    dz.SetTranslation(gp_Vec(0, 0, 2000));
    auto row = m.copy({first}, dx, columns - 1);
    std::vector<doc::ObjectId> firstRow{first};
    firstRow.insert(firstRow.end(), row->begin(), row->end());
    return m.copy(firstRow, dz, (n + columns - 1) / columns - 1).ok();
  };
  auto instance = m.makeComponent({f.box(0, 0, 1200, 150, 1500)}, "Window");
  QVERIFY(instance.ok());
  QVERIFY(array(*instance));
  auto group = m.group({f.box(0, 5000, 1200, 150, 1500)}, "Box");
  QVERIFY(group.ok());
  QVERIFY(array(*group));
  const doc::ObjectId placement = *instance;
  const doc::ObjectId groupId = *group;
  const double initial = timed([&] { f.vp->syncNow(); });
  const double enterComponent = timed([&] { f.window.enterGroup(placement); f.vp->syncNow(); });
  const doc::ObjectId inside = m.document().children(m.activeGroup()).front();
  const double editInside = timed([&] { m.move({inside}, gp_Vec(0, 0, 10)); f.vp->syncNow(); });
  const doc::ObjectId editing = m.activeGroup();
  const double exitComponentCore = timed([&] { QVERIFY(m.endComponentEdit(editing).ok()); });
  // The window answers again after one slice; the rest follows in slices.
  const double exitComponentView = timed([&] { f.vp->setEditContext({}); });
  const bool pending = f.vp->syncPending();
  const double exitComponentRest = timed([&] { f.vp->syncNow(); });
  qInfo("bench detail exit_component_first_slice_ms=%.1f pending=%d rest_ms=%.1f", exitComponentView, pending,
        exitComponentRest);
  f.window.exitGroup();
  const double exitComponent = exitComponentCore + timed([&] { f.vp->syncNow(); });
  qInfo("bench detail exit_component_core_ms=%.1f", exitComponentCore);
  const double enterGroup = timed([&] { f.window.enterGroup(groupId); f.vp->syncNow(); });
  const double exitGroup = timed([&] { f.window.exitGroup(); f.vp->syncNow(); });
  qInfo("bench enter n=%d objects=%zu initial_sync_ms=%.1f enter_component_ms=%.1f edit_inside_ms=%.1f "
        "exit_component_ms=%.1f enter_group_ms=%.1f exit_group_ms=%.1f",
        n, m.document().objects().size(), initial, enterComponent, editInside, exitComponent, enterGroup, exitGroup);
}

// Everyday operations on a model of many copies (placements of a wall
// panel with window openings, and grouped boxes), each until the display
// is up to date. Skipped unless SBR_BENCH_N is set; prints timings.
void GuiPhase1::benchManyCopiesOperations() {
  const int n = qEnvironmentVariableIntValue("SBR_BENCH_N");
  if (n <= 0) QSKIP("set SBR_BENCH_N to run the benchmark");
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  api::CommandApi api(m);
  auto call = [&](const std::string& command, const nlohmann::json& args) {
    const auto r = nlohmann::json::parse(api.execute(nlohmann::json{{"command", command}, {"args", args}}.dump()));
    return r.value("ok", false) ? r["result"] : nlohmann::json();
  };
  // A panel 3000 x 200 x 2500 with 3 windows.
  const std::string panel = call("create_box", {{"origin", {0, 0, 0}}, {"width", 3000}, {"depth", 200}, {"height", 2500}})["id"];
  const std::string cut = call("place_openings", {{"host", panel}, {"count", 3}, {"width", 600}, {"height", 900},
                                                  {"sill", 800}, {"face_normal", {0, -1, 0}}})["id"];
  auto instance = m.makeComponent({cut.empty() ? panel : cut}, "Panel");
  QVERIFY(instance.ok());
  const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
  auto array = [&](const doc::ObjectId& first, const gp_Vec& step) {
    gp_Trsf dx, dz;
    dx.SetTranslation(step);
    dz.SetTranslation(gp_Vec(0, 0, 3000));
    auto row = m.copy({first}, dx, columns - 1);
    std::vector<doc::ObjectId> firstRow{first};
    firstRow.insert(firstRow.end(), row->begin(), row->end());
    QVERIFY(m.copy(firstRow, dz, (n + columns - 1) / columns - 1).ok());
  };
  array(*instance, gp_Vec(3200, 0, 0));
  auto group = m.group({f.box(0, 3000, 1000, 1000, 1000)}, "Box");
  QVERIFY(group.ok());
  array(*group, gp_Vec(1200, 0, 0));
  auto trigger = [&](const QKeySequence& keys) {
    for (QAction* a : f.window.findChildren<QAction*>()) {
      if (a->shortcut() == keys) {
        a->trigger();
        return;
      }
    }
    QFAIL("no action for the shortcut");
  };
  auto timed = [&](const std::function<void()>& fn) {
    QElapsedTimer t;
    t.start();
    fn();
    const double core = t.nsecsElapsed() / 1e6;
    f.vp->syncNow();
    qInfo("bench step core_ms=%.1f total_ms=%.1f", core, t.nsecsElapsed() / 1e6);
    return t.nsecsElapsed() / 1e6;
  };
  std::vector<std::pair<std::string, double>> times;
  times.emplace_back("initial_sync", timed([] {}));
  times.emplace_back("redraw", timed([&] { f.vp->redraw(); }));
  times.emplace_back("select_all", timed([&] { trigger(QKeySequence::SelectAll); }));
  const std::vector<doc::ObjectId> all = f.window.selection();
  times.emplace_back("move_all", timed([&] { QVERIFY(m.move(all, gp_Vec(0, 0, 100)).ok()); }));
  times.emplace_back("undo_move", timed([&] { QVERIFY(m.undo()); }));
  times.emplace_back("deselect", timed([&] { f.window.setSelection({}); }));
  const std::vector<doc::ObjectId> half(all.begin(), all.begin() + all.size() / 2);
  times.emplace_back("select_half", timed([&] { f.window.setSelection(half); }));
  gp_Trsf away;
  away.SetTranslation(gp_Vec(0, 100000, 0));
  times.emplace_back("copy_half", timed([&] { QVERIFY(m.copy(half, away).ok()); }));
  times.emplace_back("undo_copy", timed([&] { QVERIFY(m.undo()); }));
  times.emplace_back("delete_half", timed([&] { trigger(QKeySequence::Delete); }));
  times.emplace_back("undo_delete", timed([&] { QVERIFY(m.undo()); }));
  const std::string path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_bench_ops.sbr")).toStdString();
  times.emplace_back("save", timed([&] { QVERIFY(m.save(path).ok()); }));
  {
    doc::Modeler other;
    times.emplace_back("load_core", timed([&] { QVERIFY(other.load(path, nullptr, false).ok()); }));
  }
  times.emplace_back("open", timed([&] { QVERIFY(f.window.openFile(QString::fromStdString(path))); }));
  times.emplace_back("clear", timed([&] { m.newDocument(); }));
  times.emplace_back("open_empty", timed([&] { QVERIFY(f.window.openFile(QString::fromStdString(path))); }));
  QString line = QStringLiteral("bench ops n=%1 objects=%2").arg(n).arg(m.document().objects().size());
  for (const auto& [name, ms] : times) line += QStringLiteral(" %1_ms=%2").arg(QString::fromStdString(name)).arg(ms, 0, 'f', 1);
  qInfo("%s", qPrintable(line));
}

// More patterns that may slow down with a large model: pointing (snaps
// per mouse move), drawing lines among many lines, box selection, tags,
// X-ray, hide / unhide, grouping, making components, editing inside a big
// group and a solid with many faces. Skipped unless SBR_BENCH_N is set.
void GuiPhase1::benchMoreSlowPatterns() {
  const int n = qEnvironmentVariableIntValue("SBR_BENCH_N");
  if (n <= 0) QSKIP("set SBR_BENCH_N to run the benchmark");
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  api::CommandApi api(m);
  auto call = [&](const std::string& command, const nlohmann::json& args) {
    const auto r = nlohmann::json::parse(api.execute(nlohmann::json{{"command", command}, {"args", args}}.dump()));
    return r.value("ok", false) ? r["result"] : nlohmann::json();
  };
  const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
  auto array = [&](const doc::ObjectId& first, const gp_Vec& step, const gp_Vec& rowStep) {
    gp_Trsf dx, dz;
    dx.SetTranslation(step);
    dz.SetTranslation(rowStep);
    auto row = m.copy({first}, dx, columns - 1);
    std::vector<doc::ObjectId> all{first};
    all.insert(all.end(), row->begin(), row->end());
    auto rest = m.copy(all, dz, (n + columns - 1) / columns - 1);
    if (rest.ok()) all.insert(all.end(), rest->begin(), rest->end());
    return all;
  };
  // Panels with windows (component placements) far off, loose boxes, many
  // loose lines on the ground, and one long wall with 60 openings.
  const std::string panel = call("create_box", {{"origin", {0, 50000, 0}}, {"width", 3000}, {"depth", 200}, {"height", 2500}})["id"];
  const std::string cut = call("place_openings", {{"host", panel}, {"count", 3}, {"width", 600}, {"height", 900},
                                                  {"sill", 800}, {"face_normal", {0, -1, 0}}})["id"];
  auto instance = m.makeComponent({cut.empty() ? panel : cut}, "Panel");
  QVERIFY(instance.ok());
  const std::vector<doc::ObjectId> panels = array(*instance, gp_Vec(3200, 0, 0), gp_Vec(0, 0, 3000));
  const std::vector<doc::ObjectId> boxes = array(f.box(0, 20000, 1000, 1000, 1000), gp_Vec(1200, 0, 0), gp_Vec(0, 1200, 0));
  auto line = m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(20000, 0, 0)});
  QVERIFY(line.ok());
  gp_Trsf dy;
  dy.SetTranslation(gp_Vec(0, 10, 0));
  QVERIFY(m.copy({*line}, dy, 999).ok());  // 1000 parallel lines, 10 apart
  const std::string wall = call("create_box", {{"origin", {0, -5000, 0}}, {"width", 60000}, {"depth", 200}, {"height", 3000}})["id"];
  const std::string holed = call("place_openings", {{"host", wall}, {"count", 60}, {"width", 150}, {"height", 600},
                                                    {"sill", 900}, {"face_normal", {0, -1, 0}}})["id"];
  QVERIFY(!holed.empty());
  qInfo("bench setup done");
  QElapsedTimer setup;
  setup.start();
  f.vp->syncNow();
  std::vector<std::pair<std::string, double>> times;
  times.emplace_back("initial_sync", setup.nsecsElapsed() / 1e6);
  auto timed = [&](const char* name, const std::function<void()>& fn) {
    QElapsedTimer t;
    t.start();
    qInfo("bench step %s", name);
    fn();
    f.vp->syncNow();
    QCoreApplication::processEvents();
    times.emplace_back(name, t.nsecsElapsed() / 1e6);
  };

  // Pointing: the line tool snapping as the mouse moves over everything.
  f.window.activateTool(MainWindow::ToolId::Line);
  timed("hover_100_moves", [&] {
    for (int k = 0; k < 100; ++k) move(f.vp, QPoint(50 + 11 * k % f.vp->width(), 80 + 7 * k % f.vp->height()));
  });
  // A line among the 1000 lines (crossing all of them), then one off them.
  const std::size_t before = m.document().objects().size();
  timed("line_across_1000_lines", [&] {
    QVERIFY(m.createPolyline({gp_Pnt(10000, -100, 0), gp_Pnt(10000, 10100, 0)}).ok());
  });
  qInfo("bench detail objects_after_crossing=%zu (was %zu)", m.document().objects().size(), before);
  timed("line_elsewhere", [&] { QVERIFY(m.createPolyline({gp_Pnt(-5000, -9000, 0), gp_Pnt(-4000, -9000, 0)}).ok()); });
  QTest::keyClick(f.vp, Qt::Key_Escape);
  // Box selection of everything on screen (window), then crossing.
  f.window.activateTool(MainWindow::ToolId::Select);
  auto drag = [&](const QPoint& from, const QPoint& to) {
    send(f.vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 4; ++i) send(f.vp, QEvent::MouseMove, from + (to - from) * i / 4, Qt::NoButton, Qt::LeftButton);
    send(f.vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
  };
  f.vp->fitAll();
  QCoreApplication::processEvents();
  timed("window_select_all", [&] { drag(QPoint(2, 2), QPoint(f.vp->width() - 2, f.vp->height() - 2)); });
  qInfo("bench detail window_selected=%zu", f.window.selection().size());
  timed("crossing_select_middle", [&] {
    drag(QPoint(f.vp->width() * 2 / 3, f.vp->height() * 2 / 3), QPoint(f.vp->width() / 3, f.vp->height() / 3));
  });
  timed("deselect", [&] { f.window.setSelection({}); });
  // Tags, X-ray, hide / unhide.
  for (const doc::ObjectId& id : panels) m.setLayer(id, "Panels");
  timed("tag_hide", [&] { m.setTagVisible("Panels", false); });
  timed("tag_show", [&] { m.setTagVisible("Panels", true); });
  timed("xray_on", [&] { f.vp->setXRay(true); });
  timed("xray_off", [&] { f.vp->setXRay(false); });
  timed("hide_boxes", [&] { QVERIFY(m.hide(boxes).ok()); });
  timed("unhide_all", [&] { QVERIFY(m.unhideAll().ok()); });
  // Grouping and components.
  doc::ObjectId group;
  timed("group_boxes", [&] {
    auto g = m.group(boxes, "Boxes");
    QVERIFY(g.ok());
    group = *g;
  });
  timed("enter_big_group", [&] { f.window.enterGroup(group); });
  timed("line_in_big_group", [&] { QVERIFY(m.createPolyline({gp_Pnt(0, 19000, 0), gp_Pnt(1000, 19000, 0)}).ok()); });
  timed("exit_big_group", [&] { f.window.exitGroup(); });
  timed("ungroup_boxes", [&] { QVERIFY(m.ungroup(group).ok()); });
  const std::vector<doc::ObjectId> some(boxes.begin(), boxes.begin() + std::min<std::size_t>(boxes.size(), 300));
  doc::ObjectId component;
  timed("component_of_300", [&] {
    auto c = m.makeComponent(some, "Lot");
    QVERIFY(c.ok());
    component = *c;
  });
  timed("explode_300", [&] { QVERIFY(m.explode(component).ok()); });
  // A solid with many faces: pick a face, push / pull it.
  const doc::Object* w = m.document().find(holed);
  QVERIFY(w);
  qInfo("bench detail wall_faces=%d", [&] {
    TopTools_IndexedMapOfShape faces;
    TopExp::MapShapes(w->shape, TopAbs_FACE, faces);
    return faces.Extent();
  }());
  f.window.activateTool(MainWindow::ToolId::PushPull);
  const QPoint onWall = f.vp->toWidget(gp_Pnt(100, -5000, 300));
  timed("hover_holed_wall", [&] { for (int k = 0; k < 20; ++k) move(f.vp, onWall + QPoint(k % 3, 0)); });
  timed("pushpull_holed_wall", [&] {
    const doc::Object* now = m.document().find(holed);
    TopoDS_Face top;
    for (TopExp_Explorer e(m.document().worldShape(*now), TopAbs_FACE); e.More(); e.Next()) {
      const Bnd_Box b = geom::exactBounds(e.Current());
      if (b.CornerMin().Z() > 2999) top = TopoDS::Face(e.Current());
    }
    QVERIFY(!top.IsNull());
    QVERIFY(m.pushPull(holed, top, 500).ok());
  });
  timed("undo_pushpull", [&] { QVERIFY(m.undo()); });
  QString text = QStringLiteral("bench more n=%1 objects=%2").arg(n).arg(m.document().objects().size());
  for (const auto& [name, ms] : times) text += QStringLiteral(" %1_ms=%2").arg(QString::fromStdString(name)).arg(ms, 0, 'f', 1);
  qInfo("%s", qPrintable(text));
}

// What one ordinary operation costs as the model grows (N separate
// rectangles drawn one by one, then pushed up): creating one more, a line,
// deleting one, undo, renaming, a click, saving, copy / paste, orbiting,
// and a line across a grid of lines. Skipped unless SBR_BENCH_N is set.
void GuiPhase1::benchPerOperationAtScale() {
  const int n = qEnvironmentVariableIntValue("SBR_BENCH_N");
  if (n <= 0) QSKIP("set SBR_BENCH_N to run the benchmark");
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
  QElapsedTimer t;
  std::vector<std::pair<std::string, double>> times;
  auto timed = [&](const char* name, const std::function<void()>& fn) {
    t.start();
    fn();
    f.vp->syncNow();
    QCoreApplication::processEvents();
    times.emplace_back(name, t.nsecsElapsed() / 1e6);
  };
  // Drawn one by one (each named "Rectangle k"), the last 50 timed.
  double lastFifty = 0;
  for (int k = 0; k < n; ++k) {
    geom::SketchPlane plane = geom::SketchPlane::ground();
    plane.origin = gp_Pnt((k % columns) * 1500.0, (k / columns) * 1500.0, 0);
    if (k >= n - 50) t.start();
    auto r = m.createRectangle(plane, 1000, 1000);
    QVERIFY(r.ok());
    if (k >= n - 50) lastFifty += t.nsecsElapsed() / 1e6;
  }
  times.emplace_back("create_rectangle_core_avg_of_last_50", lastFifty / 50);
  timed("initial_sync", [] {});
  timed("create_one_more", [&] {
    geom::SketchPlane plane = geom::SketchPlane::ground();
    plane.origin = gp_Pnt(-5000, -5000, 0);
    QVERIFY(m.createRectangle(plane, 1000, 1000).ok());
  });
  timed("line_one", [&] { QVERIFY(m.createPolyline({gp_Pnt(-5000, -8000, 0), gp_Pnt(-3000, -8000, 0)}).ok()); });
  const doc::ObjectId some = m.document().objects()[static_cast<std::size_t>(n / 2)].id;
  timed("select_one", [&] { f.window.setSelection({some}); });
  timed("rename_one", [&] { QVERIFY(m.rename(some, "Renamed").ok()); });
  timed("push_pull_one", [&] { QVERIFY(m.extrude(some, 500).ok()); });
  timed("delete_one", [&] { QVERIFY(m.remove({some}).ok()); });
  timed("undo", [&] { QVERIFY(m.undo()); });
  timed("redo", [&] { QVERIFY(m.redo()); });
  f.window.activateTool(MainWindow::ToolId::Select);
  timed("click_one", [&] { click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 0))); });
  const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_bench_scale.sbr"));
  timed("save", [&] { QVERIFY(m.save(path.toStdString()).ok()); });
  std::vector<doc::ObjectId> half;
  for (const doc::Object& o : m.document().objects()) {
    if (half.size() < static_cast<std::size_t>(n / 2)) half.push_back(o.id);
  }
  doc::Modeler::Clipboard clip;
  timed("copy_half_to_clipboard", [&] {
    auto c = m.copyToClipboard(half);
    QVERIFY(c.ok());
    clip = *c;
  });
  gp_Trsf away;
  away.SetTranslation(gp_Vec(0, 200000, 0));
  timed("paste_half", [&] { QVERIFY(m.paste(clip, away).ok()); });
  timed("undo_paste", [&] { QVERIFY(m.undo()); });
  f.vp->fitAll();
  timed("orbit_10_steps", [&] {
    const QPoint c(f.vp->width() / 2, f.vp->height() / 2);
    send(f.vp, QEvent::MouseButtonPress, c, Qt::MiddleButton, Qt::MiddleButton);
    for (int k = 1; k <= 10; ++k) {
      send(f.vp, QEvent::MouseMove, c + QPoint(8 * k, 3 * k), Qt::NoButton, Qt::MiddleButton);
      f.vp->repaint();
    }
    send(f.vp, QEvent::MouseButtonRelease, c + QPoint(80, 30), Qt::MiddleButton, Qt::NoButton);
  });
  // A grid of 40 x 40 lines (1600 lines), then one more across all of them.
  // (Lines crossing lines divide them, as in SketchUp: the cross lines are
  // drawn one by one.)
  timed("grid_of_lines", [&] {
    auto x = m.createPolyline({gp_Pnt(0, -60000, 0), gp_Pnt(0, -40000, 0)});
    QVERIFY(x.ok());
    gp_Trsf dx;
    dx.SetTranslation(gp_Vec(1000, 0, 0));
    QVERIFY(m.copy({*x}, dx, 39).ok());
    for (int k = 0; k < 40; ++k) {
      QVERIFY(m.createPolyline({gp_Pnt(-1000, -60000 + 500.0 * k, 0), gp_Pnt(40000, -60000 + 500.0 * k, 0)}).ok());
    }
  });
  timed("line_across_grid", [&] {
    QVERIFY(m.createPolyline({gp_Pnt(-500, -59000, 0), gp_Pnt(39500, -41000, 0)}).ok());
  });
  QString text = QStringLiteral("bench scale n=%1 objects=%2").arg(n).arg(m.document().objects().size());
  for (const auto& [name, ms] : times) text += QStringLiteral(" %1_ms=%2").arg(QString::fromStdString(name)).arg(ms, 0, 'f', 1);
  qInfo("%s", qPrintable(text));
}

// Shapes and settings that may be slow in numbers: pictures on many
// objects, many cylinders, deeply nested groups, and the memory the undo
// history takes for repeated edits of a large selection. Skipped unless
// SBR_BENCH_N is set; prints timings.
void GuiPhase1::benchSuspiciousShapes() {
  const int n = qEnvironmentVariableIntValue("SBR_BENCH_N");
  if (n <= 0) QSKIP("set SBR_BENCH_N to run the benchmark");
  auto rssMb = [] {
    QFile status(QStringLiteral("/proc/self/status"));
    if (!status.open(QIODevice::ReadOnly)) return -1.0;
    for (const QByteArray& line : status.readAll().split('\n')) {
      if (line.startsWith("VmRSS:")) return line.mid(6).trimmed().split(' ').front().toDouble() / 1024.0;
    }
    return -1.0;
  };
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  std::vector<std::pair<std::string, double>> times;
  QElapsedTimer t;
  auto timed = [&](const char* name, const std::function<void()>& fn) {
    t.start();
    fn();
    f.vp->syncNow();
    QCoreApplication::processEvents();
    times.emplace_back(name, t.nsecsElapsed() / 1e6);
  };
  const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
  auto grid = [&](const doc::ObjectId& first, double y0) {
    gp_Trsf dx, dy;
    dx.SetTranslation(gp_Vec(1500, 0, 0));
    dy.SetTranslation(gp_Vec(0, 1500, 0));
    auto row = m.copy({first}, dx, columns - 1);
    std::vector<doc::ObjectId> all{first};
    all.insert(all.end(), row->begin(), row->end());
    auto rest = m.copy(all, dy, (n + columns - 1) / columns - 1);
    if (rest.ok()) all.insert(all.end(), rest->begin(), rest->end());
    (void)y0;
    return all;
  };
  // Boxes painted with a picture material.
  const auto brick = f.window.addPresetMaterial(5);
  QVERIFY(brick);
  const doc::ObjectId first = f.box(0, 0, 1000, 1000, 1000);
  QVERIFY(m.assignMaterial({first}, *brick).ok());
  std::vector<doc::ObjectId> boxes;
  timed("textured_boxes_make_and_show", [&] { boxes = grid(first, 0); });
  timed("textured_select_all", [&] { f.window.setSelection(boxes); });
  timed("textured_move_all", [&] { QVERIFY(m.move(boxes, gp_Vec(0, 0, 100)).ok()); });
  timed("textured_deselect", [&] { f.window.setSelection({}); });
  timed("textured_hide_show", [&] {
    QVERIFY(m.hide(boxes).ok());
    f.vp->syncNow();
    QVERIFY(m.unhideAll().ok());
  });
  // Cylinders (curved faces): made, shown, pointed at.
  geom::SketchPlane plane = geom::SketchPlane::ground();
  plane.origin = gp_Pnt(0, -100000, 0);
  auto circle = m.createCircle(plane, 400);
  QVERIFY(circle.ok());
  QVERIFY(m.extrude(*circle, 2000).ok());
  std::vector<doc::ObjectId> cylinders;
  timed("cylinders_make_and_show", [&] { cylinders = grid(*circle, -100000); });
  f.vp->fitAll();
  f.window.activateTool(MainWindow::ToolId::Line);
  timed("hover_100_over_all", [&] {
    for (int k = 0; k < 100; ++k) move(f.vp, QPoint(40 + (13 * k) % (f.vp->width() - 80), 40 + (7 * k) % (f.vp->height() - 80)));
  });
  QTest::keyClick(f.vp, Qt::Key_Escape);
  f.window.activateTool(MainWindow::ToolId::Select);
  // Groups 30 deep with a box inside each level.
  doc::ObjectId deepest = f.box(0, 200000, 1000, 1000, 1000);
  doc::ObjectId top = deepest;
  for (int level = 0; level < 30; ++level) {
    const doc::ObjectId extra = f.box(1500.0 * (level + 1), 200000, 1000, 1000, 1000);
    auto g = m.group({top, extra}, "L" + std::to_string(level));
    QVERIFY(g.ok());
    top = *g;
  }
  timed("nested_move_top", [&] { QVERIFY(m.move({top}, gp_Vec(0, 100, 0)).ok()); });
  timed("nested_select_top", [&] { f.window.setSelection({top}); });
  {
    // Where one ordinary step's time goes: the step, the display update,
    // the panels (deferred), painting.
    QElapsedTimer part;
    part.start();
    f.window.setSelection({deepest});
    const double step = part.nsecsElapsed() / 1e6;
    part.restart();
    f.vp->syncNow();
    const double sync = part.nsecsElapsed() / 1e6;
    part.restart();
    QCoreApplication::processEvents();
    const double events = part.nsecsElapsed() / 1e6;
    part.restart();
    f.vp->redraw();
    const double redraw = part.nsecsElapsed() / 1e6;
    qInfo("bench split select_step_ms=%.1f sync_ms=%.1f events_ms=%.1f redraw_ms=%.1f", step, sync, events, redraw);
  }
  timed("nested_line_in_deepest", [&] {
    QVERIFY(m.setActiveGroup(m.document().find(deepest)->parent).ok());
    QVERIFY(m.createPolyline({gp_Pnt(0, 199000, 0), gp_Pnt(500, 199000, 0)}).ok());
    QVERIFY(m.setActiveGroup({}).ok());
  });
  // Memory of the history: the boxes moved 30 times.
  const double before = rssMb();
  timed("move_all_30_times", [&] {
    for (int k = 0; k < 30; ++k) QVERIFY(m.move(boxes, gp_Vec(10, 0, 0)).ok());
  });
  const double after = rssMb();
  times.emplace_back("history_growth_mb_per_move", (after - before) / 30.0);
  timed("undo_30", [&] {
    for (int k = 0; k < 30; ++k) QVERIFY(m.undo());
  });
  QString text = QStringLiteral("bench suspicious n=%1 objects=%2 rss_mb=%3").arg(n).arg(m.document().objects().size()).arg(rssMb());
  for (const auto& [name, ms] : times) text += QStringLiteral(" %1=%2").arg(QString::fromStdString(name)).arg(ms, 0, 'f', 1);
  qInfo("%s", qPrintable(text));
}

// Painted faces, live material edits, section planes and scenes on many
// objects. Skipped unless SBR_BENCH_N is set; prints timings.
void GuiPhase1::benchPaintAndViews() {
  const int n = qEnvironmentVariableIntValue("SBR_BENCH_N");
  if (n <= 0) QSKIP("set SBR_BENCH_N to run the benchmark");
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  std::vector<std::pair<std::string, double>> times;
  QElapsedTimer t;
  auto timed = [&](const char* name, const std::function<void()>& fn) {
    t.start();
    fn();
    f.vp->syncNow();
    QCoreApplication::processEvents();
    f.vp->redraw();
    times.emplace_back(name, t.nsecsElapsed() / 1e6);
  };
  const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
  auto red = m.createMaterial("Red", doc::Color{0.8, 0.1, 0.1});
  QVERIFY(red.ok());
  const auto brick = f.window.addPresetMaterial(5);
  QVERIFY(brick);
  const doc::ObjectId first = f.box(0, 0, 1000, 1000, 1000);
  {
    // Two faces of the box painted: the top red, one side brick.
    std::vector<TopoDS_Face> top, side;
    for (TopExp_Explorer e(m.document().find(first)->shape, TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face face = TopoDS::Face(e.Current());
      Bnd_Box b;
      BRepBndLib::Add(face, b);
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      if (z1 - z0 < 1 && z0 > 500) top.push_back(face);
      if (x1 - x0 < 1 && x0 < 500 && side.empty()) side.push_back(face);
    }
    QCOMPARE(top.size(), size_t(1));
    QVERIFY(m.paintFaces(first, top, *red).ok());
    QVERIFY(m.paintFaces(first, side, *brick).ok());
  }
  std::vector<doc::ObjectId> boxes{first};
  timed("painted_copy_and_show", [&] {
    gp_Trsf dx, dy;
    dx.SetTranslation(gp_Vec(1500, 0, 0));
    dy.SetTranslation(gp_Vec(0, 1500, 0));
    auto row = m.copy({first}, dx, columns - 1);
    boxes.insert(boxes.end(), row->begin(), row->end());
    auto rest = m.copy(boxes, dy, (n + columns - 1) / columns - 1);
    if (rest.ok()) boxes.insert(boxes.end(), rest->begin(), rest->end());
  });
  f.vp->fitAll();
  timed("painted_select_all", [&] { f.window.setSelection(boxes); });
  timed("painted_move_all", [&] { QVERIFY(m.move(boxes, gp_Vec(0, 0, 100)).ok()); });
  timed("painted_deselect", [&] { f.window.setSelection({}); });
  // A colour slider dragged: ten live steps of the red material.
  timed("red_colour_drag_10", [&] {
    doc::Material changed = *m.document().findMaterial(*red);
    for (int k = 0; k < 10; ++k) {
      changed.color.g = 0.05 * k;
      QVERIFY(m.editMaterial(changed, k > 0).ok());
      f.vp->syncNow();
      QCoreApplication::processEvents();
    }
  });
  timed("brick_tint_drag_10", [&] {
    doc::Material changed = *m.document().findMaterial(*brick);
    for (int k = 0; k < 10; ++k) {
      changed.color.b = 0.05 * k;
      QVERIFY(m.editMaterial(changed, k > 0).ok());
      f.vp->syncNow();
      QCoreApplication::processEvents();
    }
  });
  timed("red_opacity_drag_10", [&] {
    doc::Material changed = *m.document().findMaterial(*red);
    for (int k = 0; k < 10; ++k) {
      changed.opacity = 1.0 - 0.05 * k;
      QVERIFY(m.editMaterial(changed, k > 0).ok());
      f.vp->syncNow();
      QCoreApplication::processEvents();
    }
  });
  timed("undo_material_drags", [&] {
    for (int k = 0; k < 3; ++k) QVERIFY(m.undo());
  });
  // Section plane: on, moved ten times, off.
  timed("section_on", [&] {
    doc::SectionPlane plane;
    plane.origin = {0, 0, 500};
    m.setSection(plane);
  });
  timed("section_move_10", [&] {
    for (int k = 0; k < 10; ++k) {
      doc::SectionPlane plane;
      plane.origin = {0, 0, 300.0 + 40 * k};
      m.setSection(plane);
      f.vp->syncNow();
      f.vp->redraw();
    }
  });
  timed("section_off", [&] { m.setSectionVisible(false); });
  timed("xray_on_off", [&] {
    f.vp->setXRay(true);
    f.vp->redraw();
    f.vp->setXRay(false);
  });
  // Scenes: two saved views and switching between them.
  f.window.addScene(QStringLiteral("A"));
  f.vp->fitAll();
  f.window.addScene(QStringLiteral("B"));
  timed("scene_switch_10", [&] {
    for (int k = 0; k < 10; ++k) {
      QVERIFY(f.window.goToScene(k % 2));
      QCoreApplication::processEvents();
    }
  });
  {
    // One drag step and one section step: the step, the display update, painting.
    QElapsedTimer part;
    doc::Material changed = *m.document().findMaterial(*red);
    changed.color.g = 0.9;
    part.start();
    QVERIFY(m.editMaterial(changed).ok());
    const double step = part.nsecsElapsed() / 1e6;
    part.restart();
    f.vp->syncNow();
    const double sync = part.nsecsElapsed() / 1e6;
    part.restart();
    QCoreApplication::processEvents();
    const double events = part.nsecsElapsed() / 1e6;
    part.restart();
    f.vp->redraw();
    const double redraw = part.nsecsElapsed() / 1e6;
    part.restart();
    f.vp->redraw();
    const double redrawAgain = part.nsecsElapsed() / 1e6;
    qInfo("bench split material step_ms=%.1f sync_ms=%.1f events_ms=%.1f redraw_ms=%.1f redraw_again_ms=%.1f", step, sync,
          events, redraw, redrawAgain);
    doc::SectionPlane plane;
    plane.origin = {0, 0, 600};
    part.restart();
    m.setSection(plane);
    const double sstep = part.nsecsElapsed() / 1e6;
    part.restart();
    f.vp->syncNow();
    const double ssync = part.nsecsElapsed() / 1e6;
    part.restart();
    f.vp->redraw();
    const double sredraw = part.nsecsElapsed() / 1e6;
    part.restart();
    f.vp->redraw();
    const double sredrawAgain = part.nsecsElapsed() / 1e6;
    qInfo("bench split section step_ms=%.1f sync_ms=%.1f redraw_ms=%.1f redraw_again_ms=%.1f", sstep, ssync, sredraw,
          sredrawAgain);
    m.setSectionVisible(false);
  }
  QString text = QStringLiteral("bench paint n=%1 objects=%2").arg(n).arg(m.document().objects().size());
  for (const auto& [name, ms] : times) text += QStringLiteral(" %1=%2").arg(QString::fromStdString(name)).arg(ms, 0, 'f', 1);
  qInfo("%s", qPrintable(text));
}

// Performance plan step 0: viewport cost of a model with many placements.
// Skipped unless SBR_BENCH_N is set (e.g. SBR_BENCH_N=1000); prints timings.
void GuiPhase1::benchViewportSync() {
  const int n = qEnvironmentVariableIntValue("SBR_BENCH_N");
  if (n <= 0) QSKIP("set SBR_BENCH_N to run the viewport benchmark");
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId window = f.box(0, 0, 1200, 150, 1500);
  auto instance = m.makeComponent({window}, "Window");
  QVERIFY(instance.ok());
  const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<double>(n))));
  gp_Trsf dx, dy;
  dx.SetTranslation(gp_Vec(1800, 0, 0));
  dy.SetTranslation(gp_Vec(0, 3000, 0));
  auto row = m.copy({*instance}, dx, columns - 1);
  QVERIFY(row.ok());
  std::vector<doc::ObjectId> firstRow{*instance};
  firstRow.insert(firstRow.end(), row->begin(), row->end());
  QVERIFY(m.copy(firstRow, dy, (n + columns - 1) / columns - 1).ok());
  auto timed = [](const std::function<void()>& fn) {
    QElapsedTimer t;
    t.start();
    fn();
    return t.nsecsElapsed() / 1e6;
  };
  const double initial = timed([&] { f.vp->syncNow(); });
  const doc::ObjectId last = m.document().objects().back().id;
  const double moveCommit = timed([&] { m.move({last}, gp_Vec(10, 0, 0)); });
  const double moveSync = timed([&] { f.vp->syncNow(); });
  const double afterMove = moveCommit + moveSync;
  const double selectViewport = timed([&] { f.vp->setSelection({last}); });
  const double afterSelect = timed([&] { f.window.setSelection({}); });
  const double repaint = timed([&] { f.vp->repaint(); });
  qInfo("bench detail move_commit_ms=%.1f move_sync_ms=%.1f select_viewport_ms=%.1f repaint_ms=%.1f", moveCommit,
        moveSync, selectViewport, repaint);
  const double redraw = timed([&] {
    f.vp->fitAll();
    QCoreApplication::processEvents();
  });
  qInfo("bench viewport n=%d objects=%zu initial_sync_ms=%.1f move_one_sync_ms=%.1f select_ms=%.1f fit_redraw_ms=%.1f",
        n, m.document().objects().size(), initial, afterMove, afterSelect, redraw);
}

// Performance step 2: the viewport only updates changed objects; moving a
// group must still move what its children show and snap to, and undo,
// hiding a tag and deleting must come back exactly.
void GuiPhase1::incrementalSyncFollowsGroupsAndUndo() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId b = f.box(2000, 0, 1000, 1000, 1000);
  auto g = m.group({a, b});
  QVERIFY(g.ok());
  f.vp->syncNow();
  auto snapsTo = [&](const gp_Pnt& p) {
    const snap::SnapResult r = f.vp->snap(f.vp->toWidget(p), std::nullopt, std::nullopt, std::nullopt);
    return r.kind == snap::SnapKind::Endpoint && r.point.Distance(p) < 1e-6;
  };
  QVERIFY(snapsTo(gp_Pnt(3000, 0, 1000)));
  QVERIFY(m.move({*g}, gp_Vec(0, 0, 500)).ok());  // only the group changes
  f.vp->syncNow();
  QVERIFY(snapsTo(gp_Pnt(3000, 0, 1500)));
  QVERIFY(!snapsTo(gp_Pnt(3000, 0, 1000)));
  QVERIFY(m.undo());
  f.vp->syncNow();
  QVERIFY(snapsTo(gp_Pnt(3000, 0, 1000)));
  // Tag visibility is a full resync; deleting removes from the snap index.
  m.setTagVisible("Default", false);
  f.vp->syncNow();
  QVERIFY(!snapsTo(gp_Pnt(3000, 0, 1000)));
  m.setTagVisible("Default", true);
  QVERIFY(m.remove({b}).ok());
  f.vp->syncNow();
  QVERIFY(!snapsTo(gp_Pnt(3000, 0, 1000)));
  QVERIFY(snapsTo(gp_Pnt(1000, 0, 1000)));
}

// Performance step 2: placements of one component share a display copy;
// editing the definition replaces it for all of them.
void GuiPhase1::componentPlacementsShareOneDisplay() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  auto instance = m.makeComponent({box}, "Window");
  QVERIFY(instance.ok());
  gp_Trsf dx;
  dx.SetTranslation(gp_Vec(2000, 0, 0));
  QVERIFY(m.copy({*instance}, dx, 3).ok());
  f.vp->syncNow();
  QCOMPARE(f.vp->sharedDisplayCount(), std::size_t(1));
  auto snapsTo = [&](const gp_Pnt& p) {
    const snap::SnapResult r = f.vp->snap(f.vp->toWidget(p), std::nullopt, std::nullopt, std::nullopt);
    return r.kind == snap::SnapKind::Endpoint && r.point.Distance(p) < 1e-6;
  };
  QVERIFY(snapsTo(gp_Pnt(7000, 0, 1000)));  // corner of the last placement

  const auto& placed = std::get<doc::ComponentInstance>(m.document().find(*instance)->recipe.base);
  const std::string child = m.document().findDefinition(placed.definitionId)->objects.front().id;
  QVERIFY(m.setDefinitionParameter(placed.definitionId, child, "op0.distance", 2000).ok());
  f.vp->syncNow();
  QCOMPARE(f.vp->sharedDisplayCount(), std::size_t(1));  // the old copy is released
  QVERIFY(snapsTo(gp_Pnt(7000, 0, 2000)));
  QVERIFY(m.remove({*instance}).ok());
  f.vp->syncNow();
  QCOMPARE(f.vp->sharedDisplayCount(), std::size_t(1));  // three placements left
}

void GuiPhase1::circleToolTypedRadius() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Circle);
  QCOMPARE(f.vp->cursor().shape(), Qt::BitmapCursor);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));  // centre at the origin
  move(f.vp, f.vp->toWidget(gp_Pnt(300, 300, 0)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId id = m.document().objects().front().id;
  QVERIFY(std::abs(geom::area(m.document().worldShape(id)) - M_PI * 500 * 500) < 1.0);
  type(f.vp, QStringLiteral("0.6m"));  // re-edit the radius right away
  QVERIFY(std::abs(geom::area(m.document().worldShape(id)) - M_PI * 600 * 600) < 1.0);
}

void GuiPhase1::groupEditModeAndLooseFaceDelete() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 500, 500, 500);
  const doc::ObjectId b = f.box(1500, 0, 500, 500, 500);
  auto g = m.group({a, b});
  QVERIFY(g.ok());
  QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::Select);
  const QPoint topB = f.vp->toWidget(gp_Pnt(1750, 250, 500));

  doubleClick(f.vp, topB);  // enter the group
  QCOMPARE(f.window.editingGroup(), *g);
  QTest::qWait(500);
  click(f.vp, topB);  // inside: the face of b, not the group
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{b});

  // Geometry drawn now goes into the group.
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(3300, 300, 0)));
  type(f.vp, QStringLiteral("400,400"));
  const doc::ObjectId rect = m.document().objects().back().id;
  QCOMPARE(m.document().find(rect)->parent, *g);

  // A loose profile can be deleted from its face selection.
  f.window.activateTool(MainWindow::ToolId::Select);
  QTest::qWait(500);
  click(f.vp, f.vp->toWidget(gp_Pnt(3200, 200, 0)));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{rect});
  // Found first, triggered after: deleting rebuilds the material menu, so the rest of the list holds deleted actions (reading
  // them corrupted the heap: every run on Windows, now and then on the Linux CI).
  QAction* erase = nullptr;
  for (QAction* action : f.window.findChildren<QAction*>())
    if (!erase && action->text() == QStringLiteral("削除")) erase = action;
  QVERIFY(erase);
  erase->trigger();
  QTest::qWait(30);
  QVERIFY(!m.document().find(rect));

  // Esc leaves the group; the group is selected again.
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QVERIFY(f.window.editingGroup().empty());
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*g});
}

void GuiPhase1::lineToolStaysOnWallPlane() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 4000, 200, 3000);
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 1000)));  // on the wall's front face
  click(f.vp, f.vp->toWidget(gp_Pnt(1800, 0, 1000)));
  // Off the wall (above its top): must stay on the wall's plane y = 0.
  click(f.vp, f.vp->toWidget(gp_Pnt(1800, 0, 3600)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(30);
  const doc::Object& line = m.document().objects().back();
  QCOMPARE(line.kind(), doc::ObjectKind::Curve);
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(line));
  QVERIFY2(std::abs(b.CornerMin().Y()) < 1e-6 && std::abs(b.CornerMax().Y()) < 1e-6,
           qPrintable(QStringLiteral("y %1..%2").arg(b.CornerMin().Y()).arg(b.CornerMax().Y())));
  QVERIFY(b.CornerMax().Z() > 3000);
}

void GuiPhase1::offsetToolOnSolidFace() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 1000, 1000, 1000);
  f.window.activateTool(MainWindow::ToolId::Offset);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));  // centre of the top face
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 300, 1000)));
  type(f.vp, QStringLiteral("100"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  // Request T2 / OFF-02: drawn onto the face, which becomes frame + inner
  // face of the same solid.
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId block = m.document().objects().front().id;
  auto topFaces = [&] {
    std::vector<double> areas;
    for (TopExp_Explorer e(m.document().worldShape(block), TopAbs_FACE); e.More(); e.Next()) {
      const auto n = geom::planarFaceNormal(TopoDS::Face(e.Current()));
      if (n && n->Z() > 0.99) areas.push_back(geom::area(e.Current()));
    }
    std::sort(areas.begin(), areas.end());
    return areas;
  };
  QCOMPARE(topFaces().size(), std::size_t(2));
  QVERIFY(std::abs(topFaces()[1] - 800.0 * 800.0) < 1e-3 || std::abs(topFaces()[0] - 800.0 * 800.0) < 1e-3);
  // Typed right after: the distance changes in the same step.
  const std::size_t steps = m.history().undoCount();
  type(f.vp, QStringLiteral("200"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps);
  QVERIFY(std::abs(topFaces()[0] - 600.0 * 600.0) < 1e-3 || std::abs(topFaces()[1] - 600.0 * 600.0) < 1e-3);
  // The frame alone pushed up with the push/pull tool: a rim, centre open.
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::PushPull);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(100, 500, 1000)));
  move(f.vp, f.vp->toWidget(gp_Pnt(100, 500, 1300)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const double rim = 1e6 - 600.0 * 600.0;
  QVERIFY2(std::abs(geom::volume(m.document().worldShape(block)) - (1e9 + rim * 500)) < 1.0,
           qPrintable(QString::number(geom::volume(m.document().worldShape(block)))));
}

// Materials with the paint tool (docs/11_materials.md): pick from the panel,
// click a face / Ctrl+click the object / Alt+click to pick up, "inherit"
// takes a face's own material away; groups paint as a whole; undo, saving
// and component placements keep their shared display.
void GuiPhase1::paintToolAndEyedropper() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 500, 500, 500);
  const doc::ObjectId b = f.box(1500, 0, 500, 500, 500);
  auto faceOf = [&](const doc::ObjectId& id, const gp_Dir& n, const gp_Pnt& p) {
    for (TopExp_Explorer e(m.document().worldShape(id), TopAbs_FACE); e.More(); e.Next()) {
      const TopoDS_Face face = TopoDS::Face(e.Current());
      const auto ref = geom::FaceRef::fromFace(face);
      if (ref && ref->normal.Angle(n) < 1e-6 && gp_Pln(p, n).Distance(ref->centroid) < 1e-6) return face;
    }
    return TopoDS_Face();
  };
  auto shows = [&](const doc::ObjectId& id, const gp_Dir& n, const gp_Pnt& p) {
    f.vp->syncNow();
    const auto c = f.vp->shownFaceColor(id, faceOf(id, n, p));
    return c ? QColor::fromRgbF((*c)[0], (*c)[1], (*c)[2]).name() : QStringLiteral("none");
  };
  auto hex = [](const doc::Color& c) { return QColor::fromRgbF(c.r, c.g, c.b).name(); };
  const QString grey = hex(doc::Color{});

  // A ready-made material: one click adds it and switches to painting.
  const auto wood = f.window.addPresetMaterial(0);
  QVERIFY(wood);
  QVERIFY(dynamic_cast<PaintTool*>(f.window.activeTool()));
  QTest::qWait(30);
  const QString woodHex = hex(m.document().findMaterial(*wood)->color);
  const QPoint topA = f.vp->toWidget(gp_Pnt(250, 250, 500));
  click(f.vp, topA);  // the top face only
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(shows(a, gp::DZ(), gp_Pnt(0, 0, 500)), woodHex);
  QCOMPARE(shows(a, -gp::DY(), gp_Pnt(0, 0, 0)), grey);
  // Ctrl+click: the whole object; the face painted on its own stays.
  const auto plaster = f.window.addPresetMaterial(2);
  const QPoint frontA = f.vp->toWidget(gp_Pnt(250, 0, 250));
  move(f.vp, frontA);
  send(f.vp, QEvent::MouseButtonPress, frontA, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
  send(f.vp, QEvent::MouseButtonRelease, frontA, Qt::LeftButton, Qt::NoButton, Qt::ControlModifier);
  QCOMPARE(m.document().find(a)->material, *plaster);
  QCOMPARE(shows(a, -gp::DY(), gp_Pnt(0, 0, 0)), hex(m.document().findMaterial(*plaster)->color));
  QCOMPARE(shows(a, gp::DZ(), gp_Pnt(0, 0, 500)), woodHex);
  // Alt+click picks up what a face shows; the panel follows.
  move(f.vp, topA);
  send(f.vp, QEvent::MouseButtonPress, topA, Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
  send(f.vp, QEvent::MouseButtonRelease, topA, Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
  QCOMPARE(f.window.paintTool().material(), *wood);
  QCOMPARE(f.window.materialsPanel()->list()->currentItem()->data(Qt::UserRole).toString().toStdString(), *wood);
  click(f.vp, f.vp->toWidget(gp_Pnt(1750, 250, 500)));  // b's top
  QCOMPARE(shows(b, gp::DZ(), gp_Pnt(1500, 0, 500)), woodHex);
  // "Inherit" takes a's top back to the object's plaster.
  f.window.chooseMaterial({});
  click(f.vp, topA);
  QCOMPARE(shows(a, gp::DZ(), gp_Pnt(0, 0, 500)), hex(m.document().findMaterial(*plaster)->color));
  QVERIFY(m.undo());
  QCOMPARE(shows(a, gp::DZ(), gp_Pnt(0, 0, 500)), woodHex);

  // A group at the top level is painted as a whole: what has no material
  // of its own shows the group's.
  auto g = m.group({a, b});
  QVERIFY(g);
  const auto tile = f.window.addPresetMaterial(6);
  click(f.vp, f.vp->toWidget(gp_Pnt(1750, 0, 250)));  // b's front, inside the group
  QCOMPARE(m.document().find(*g)->material, *tile);
  QCOMPARE(shows(b, -gp::DY(), gp_Pnt(1500, 0, 0)), hex(m.document().findMaterial(*tile)->color));
  QCOMPARE(shows(a, -gp::DY(), gp_Pnt(0, 0, 0)), hex(m.document().findMaterial(*plaster)->color));
  QCOMPARE(shows(b, gp::DZ(), gp_Pnt(1500, 0, 500)), woodHex);

  // Saved and opened again: the same look.
  const QString path = QDir::temp().filePath(QStringLiteral("sbr_gui_materials.sbr"));
  QVERIFY(f.window.saveFile(path));
  QVERIFY(f.window.openFile(path));
  QCOMPARE(shows(a, gp::DZ(), gp_Pnt(0, 0, 500)), woodHex);
  QCOMPARE(shows(b, -gp::DY(), gp_Pnt(1500, 0, 0)), hex(m.document().findMaterial(*tile)->color));
  int library = 0;  // inherit + the document's materials (ready-made ones follow, not counted)
  for (int i = 0; i < f.window.materialsPanel()->list()->count(); ++i) {
    const QListWidgetItem* item = f.window.materialsPanel()->list()->item(i);
    library += (item->flags() & Qt::ItemIsSelectable) && !item->data(Qt::UserRole + 1).isValid();
  }
  QCOMPARE(library, 4);  // inherit + 3

  // Painting one component placement keeps the shared display.
  const doc::ObjectId c = f.box(4000, 0, 500, 500, 500);
  auto instance = m.makeComponent({c}, "Unit");
  QVERIFY(instance);
  gp_Trsf dx;
  dx.SetTranslation(gp_Vec(1000, 0, 0));
  QVERIFY(m.copy({*instance}, dx, 3).ok());
  f.vp->syncNow();
  const std::size_t shared = f.vp->sharedDisplayCount();
  f.window.chooseMaterial(*wood);
  click(f.vp, f.vp->toWidget(gp_Pnt(4250, 250, 500)));
  QCOMPARE(m.document().find(*instance)->material, *wood);
  f.vp->syncNow();
  QCOMPARE(f.vp->sharedDisplayCount(), shared);
}

void GuiPhase1::moveSelectedFaceStretchesSolid() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId id = f.box(0, 0, 1000, 1000, 1000);
  f.window.activateTool(MainWindow::ToolId::Select);
  const QPoint top = f.vp->toWidget(gp_Pnt(500, 500, 1000));
  click(f.vp, top);
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  f.window.activateTool(MainWindow::ToolId::Move);
  click(f.vp, top);
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1300)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(id));
  QVERIFY(std::abs(b.CornerMax().Z() - 1500) < 1e-6);
  QVERIFY(std::abs(b.CornerMax().X() - 1000) < 1e-6);  // only stretched upwards
}

void GuiPhase1::eraserDeletesClickedObject() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(0, 0, 500, 500, 500);
  const doc::ObjectId b = f.box(1500, 0, 500, 500, 500);
  f.window.activateTool(MainWindow::ToolId::Eraser);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(1750, 250, 500)));
  QVERIFY(!m.document().find(b));
  QVERIFY(m.document().find(a));
  QVERIFY(m.undo());
  QVERIFY(m.document().find(b));

  // On a line that divides a face, the eraser takes just the line away:
  // the face is one again and the object stays.
  const doc::ObjectId wall = f.box(0, 1500, 3000, 200, 2000);
  QVERIFY(m.splitWithLine({gp_Pnt(0, 1500, 800), gp_Pnt(3000, 1500, 800)}).ok());
  auto faces = [&] {
    int n = 0;
    for (TopExp_Explorer e(m.document().worldShape(wall), TopAbs_FACE); e.More(); e.Next()) ++n;
    return n;
  };
  QCOMPARE(faces(), 7);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 1500, 800)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(m.document().find(wall));
  QCOMPARE(faces(), 6);
  // A corner edge (SketchUp): the two faces meeting there go, the shape stays open.
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 1500, 2000)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(faces(), 4);
  QCOMPARE(m.document().find(wall)->kind(), doc::ObjectKind::Shell);
}

// Review 2026-10-23 P0-04: while a long operation hands events out (its
// progress dialog), AI requests wait in the socket and autosave waits, so
// nothing writes the model in the middle of it.
void GuiPhase1::aiWaitsForLongOperation() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.setAiAccess(true);
  QLocalSocket socket;
  socket.connectToServer(f.window.aiBridge()->serverName());
  QTRY_VERIFY(socket.state() == QLocalSocket::ConnectedState);
  const std::size_t before = m.listObjects().size();
  {
    const GuiProgress::Pumping operation;  // as inside a long Boolean
    socket.write(R"({"command": "create_box", "args": {"origin": [0, 0, 0], "width": 100, "depth": 100, "height": 100}})"
                 "\n");
    socket.flush();
    QTest::qWait(400);
    QVERIFY(!socket.canReadLine());  // waiting, not run
    QCOMPARE(m.listObjects().size(), before);
    // A direct write is refused rather than run inside the operation.
    const auto direct = QJsonDocument::fromJson(QByteArray::fromStdString(f.window.aiBridge()->execute(
        R"({"command": "create_box", "args": {"origin": [0, 0, 0], "width": 100, "depth": 100, "height": 100}})")));
    QVERIFY(!direct.object().value("ok").toBool());
    QVERIFY(direct.object().value("error").toString().contains("busy"));
    // Reads still answer.
    const auto read = QJsonDocument::fromJson(
        QByteArray::fromStdString(f.window.aiBridge()->execute(R"({"command": "list_objects"})")));
    QVERIFY(read.object().value("ok").toBool());
    QCOMPARE(m.listObjects().size(), before);
  }
  // Over: the waiting request runs.
  QTRY_VERIFY_WITH_TIMEOUT(socket.canReadLine(), 3000);
  QVERIFY(QJsonDocument::fromJson(socket.readLine()).object().value("ok").toBool());
  QCOMPARE(m.listObjects().size(), before + 1);
  f.window.setAiAccess(false);
}

// PERF-11: many requests sent at once are answered in order, one per turn
// of the event loop (the window keeps handling its own events between
// them); a request without end of line is refused past its limit.
void GuiPhase1::aiRequestsTakeTurnsWithTheWindow() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.setAiAccess(true);
  QLocalSocket socket;
  socket.connectToServer(f.window.aiBridge()->serverName());
  QTRY_VERIFY(socket.state() == QLocalSocket::ConnectedState);
  const std::size_t before = m.listObjects().size();
  QByteArray many;
  for (int k = 0; k < 20; ++k) {
    many += QByteArray(R"({"command": "create_box", "args": {"origin": [)") + QByteArray::number(k * 200) +
            R"(, 0, 0], "width": 100, "depth": 100, "height": 100}})" "\n";
  }
  int ticks = 0;
  QTimer ticker;
  connect(&ticker, &QTimer::timeout, [&] { ++ticks; });
  ticker.start(0);
  socket.write(many);
  socket.flush();
  QTRY_COMPARE_WITH_TIMEOUT(m.listObjects().size(), before + 20, 10000);
  ticker.stop();
  QVERIFY2(ticks >= 10, qPrintable(QString::number(ticks)));  // the loop ran between requests
  QList<QByteArray> answers;
  QTRY_VERIFY_WITH_TIMEOUT((
                               [&] {
                                 while (socket.canReadLine()) answers << socket.readLine();
                               }(),
                               answers.size() == 20),
                           3000);
  for (const QByteArray& a : answers) QVERIFY(QJsonDocument::fromJson(a).object().value("ok").toBool());
  f.window.setAiAccess(false);
}

void GuiPhase1::aiBridgeOverLocalSocket() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  AiBridge* bridge = f.window.aiBridge();
  QVERIFY(!bridge->isEnabled());  // off by default

  QLocalSocket refused;
  refused.connectToServer(bridge->serverName());
  QVERIFY(!refused.waitForConnected(200));

  f.window.setAiAccess(true);
  QVERIFY(bridge->isEnabled());
  QLocalSocket socket;
  socket.connectToServer(bridge->serverName());
  QTRY_VERIFY(socket.state() == QLocalSocket::ConnectedState);

  auto request = [&](const QByteArray& line) {
    socket.write(line + '\n');
    socket.flush();
    QByteArray reply;
    QTest::qWaitFor([&] { return socket.canReadLine(); }, 5000);
    if (socket.canReadLine()) reply = socket.readLine();
    return QJsonDocument::fromJson(reply).object();
  };

  QJsonObject r = request(R"({"command": "create_box", "args": {"origin": [0, 0, 0], "width": 1000, "depth": 1000, "height": 2000}})");
  QVERIFY2(r.value("ok").toBool(), qPrintable(QJsonDocument(r).toJson()));
  const doc::ObjectId id = r.value("result").toObject().value("id").toString().toStdString();
  QVERIFY(m.document().find(id));
  QCOMPARE(QString::fromStdString(m.history().undoName()), QStringLiteral("Box"));

  // App-only commands: select, then read the selection back.
  r = request(QByteArray(R"({"command": "select", "args": {"ids": [")") + id.c_str() + R"("]}})");
  QVERIFY(r.value("ok").toBool());
  QCOMPARE(f.window.selection().size(), std::size_t(1));
  r = request(R"({"command": "get_selection"})");
  QCOMPARE(r.value("result").toObject().value("ids").toArray().first().toString().toStdString(), id);
  r = request(R"({"command": "capture_view"})");
  QVERIFY(r.value("ok").toBool());
  QVERIFY(QFileInfo(r.value("result").toObject().value("image_path").toString()).size() > 0);

  // docs/242: the file commands are the AI's on this PC by default (the owner's principle); turned
  // off in the AI menu, they are not. The user's Ctrl+Z undoes AI edits.
  const QString copy = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_bridge_save_test.sbr"));
  QFile::remove(copy);
  r = request(QByteArray(R"({"command": "save_copy", "args": {"path": ")") + QDir::fromNativeSeparators(copy).toUtf8() + R"("}})");
  QVERIFY2(r.value("ok").toBool(), qPrintable(QJsonDocument(r).toJson()));
  QVERIFY(QFileInfo::exists(copy));
  QFile::remove(copy);
  auto* debug = f.window.findChild<QAction*>(QStringLiteral("aiDebugAction"));
  QVERIFY(debug && debug->isChecked());
  debug->setChecked(false);
  r = request(R"({"command": "save", "args": {"path": "x.sbr"}})");
  QVERIFY(!r.value("ok").toBool());
  debug->setChecked(true);
  QVERIFY(m.undo());
  QVERIFY(!m.document().find(id));

  f.window.setAiAccess(false);
  QVERIFY(!bridge->isEnabled());
  QTRY_VERIFY(socket.state() != QLocalSocket::ConnectedState);
}

void GuiPhase1::arcToolSemicircleAndBulgeEdit() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Arc);
  QCOMPARE(f.vp->cursor().shape(), Qt::BitmapCursor);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));        // start at the origin
  move(f.vp, f.vp->toWidget(gp_Pnt(1200, 0, 0)));      // direction along X
  type(f.vp, QStringLiteral("2000"));                   // chord length
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, 990, 0)));    // near a semicircle: snaps to it
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 990, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId id = m.document().objects().front().id;
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Face);  // segment face by default
  QVERIFY(std::abs(geom::area(m.document().worldShape(id)) - M_PI * 1000 * 1000 / 2) < 1.0);

  type(f.vp, QStringLiteral("500"));  // re-edit the bulge right away
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(id));
  QVERIFY(std::abs(b.CornerMax().Y() - 500) < 1e-6);

  // Ctrl: arc only (a curve), drawn on the other side with a typed bulge.
  QTest::keyClick(f.vp, Qt::Key_Control);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, -2000, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, -2000, 0)));
  type(f.vp, QStringLiteral("2000"));
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, -2300, 0)));
  type(f.vp, QStringLiteral("300"));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  const doc::ObjectId arc = m.document().objects().back().id;
  QCOMPARE(m.document().find(arc)->kind(), doc::ObjectKind::Curve);
  const Bnd_Box ab = geom::exactBounds(m.document().worldShape(arc));
  // The start click is free (no snap), so check the exact typed sizes.
  QVERIFY(std::abs(ab.CornerMax().X() - ab.CornerMin().X() - 2000) < 1e-6);
  QVERIFY(std::abs(ab.CornerMax().Y() - ab.CornerMin().Y() - 300) < 1e-6);
  const auto* recipe = std::get_if<doc::ArcCurve>(&m.document().find(arc)->recipe.base);
  QVERIFY(recipe && recipe->bulge < 0);  // on the -Y side, where the mouse was
}

void GuiPhase1::scenesSaveRestoreAndPersist() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  f.box(0, 0, 1000, 1000, 1000);
  doc::CameraState a;
  f.vp->storeCamera(a);
  f.window.addScene(QStringLiteral("外観"));
  QCOMPARE(f.window.sceneBar()->count(), 1);
  QVERIFY(f.window.isWindowModified());

  f.window.viewport().setStandardView(Viewport::StandardView::Top);
  doc::CameraState top;
  f.vp->storeCamera(top);
  QVERIFY(std::abs(top.eye[2] - a.eye[2]) > 1.0 || std::abs(top.eye[0] - a.eye[0]) > 1.0);
  QVERIFY(f.window.goToScene(0));
  doc::CameraState back;
  f.vp->storeCamera(back);
  for (int i = 0; i < 3; ++i) QVERIFY(std::abs(back.eye[i] - a.eye[i]) < 1e-3);

  // Scenes are saved with the file; AI clients can use them too.
  const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_scenes_test.sbr"));
  QVERIFY(f.window.saveFile(path));
  MainWindow other;
  other.show();
  QVERIFY(QTest::qWaitForWindowExposed(&other));
  QVERIFY(other.openFile(path));
  QCOMPARE(other.sceneBar()->count(), 1);
  QCOMPARE(other.sceneBar()->tabText(0), QStringLiteral("外観"));
  const auto r = QJsonDocument::fromJson(QByteArray::fromStdString(
                     other.aiBridge()->execute(R"({"command": "go_to_scene", "args": {"name": "外観"}})")))
                     .object();
  QVERIFY2(r.value("ok").toBool(), qPrintable(QJsonDocument(r).toJson()));
  QFile::remove(path);
}

void GuiPhase1::dimensionAndTextTools() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 2000, 1000, 1000);

  // Dimension: two corners, then the offset typed after showing the side.
  f.window.activateTool(MainWindow::ToolId::Dimension);
  QCOMPARE(f.vp->cursor().shape(), Qt::BitmapCursor);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, -400, 0)));
  type(f.vp, QStringLiteral("600"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const doc::Object* dim = nullptr;
  for (const doc::Object& o : m.document().objects()) {
    if (o.kind() == doc::ObjectKind::Annotation) dim = &o;
  }
  QVERIFY(dim);
  const doc::ObjectId dimId = dim->id;
  const auto* recipe = std::get_if<doc::LinearDimension>(&dim->recipe.base);
  QVERIFY(recipe);
  QVERIFY(std::abs(recipe->offset.Y() + 600) < 1e-6);
  QTest::qWait(30);
  QCOMPARE(f.vp->annotationText(dimId), QStringLiteral("2,000"));

  // Typing right after replaces the text.
  f.window.measurementBox()->setText(QStringLiteral("2,000 (芯々)"));
  emit f.window.measurementBox()->returnPressed();
  QTest::qWait(30);
  QCOMPARE(f.vp->annotationText(dimId), QStringLiteral("2,000 (芯々)"));

  // Text on the top face: its area is the default, then replaced (IME text box).
  f.window.activateTool(MainWindow::ToolId::Text);
  const QPoint top = f.vp->toWidget(gp_Pnt(1000, 500, 1000));
  click(f.vp, top);
  click(f.vp, top);  // same spot: no leader
  QCOMPARE(f.window.measurementBox()->text(), QStringLiteral("2.00 m²"));
  QCOMPARE(f.window.focusWidget(), static_cast<QWidget*>(f.window.measurementBox()));
  const doc::ObjectId note = m.document().objects().back().id;
  QVERIFY(std::get_if<doc::TextNote>(&m.document().find(note)->recipe.base));
  f.window.measurementBox()->setText(QStringLiteral("会議室 2.00 m²"));
  emit f.window.measurementBox()->returnPressed();
  QTest::qWait(30);
  QCOMPARE(f.vp->annotationText(note), QStringLiteral("会議室 2.00 m²"));
  // Placing and retyping the note is one undo step.
  QVERIFY(m.undo());
  QTest::qWait(30);
  QVERIFY(!m.document().find(note));
}

void GuiPhase1::lineAcrossWallSplitsFace() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId wall = f.box(0, 0, 4000, 200, 3000);
  f.window.activateTool(MainWindow::ToolId::Line);
  // From the left edge to the right edge of the front face, at mid height.
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 1500)));
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 0, 1500)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));  // no separate line object
  int faces = 0;
  for (TopExp_Explorer e(m.document().worldShape(*m.document().find(wall)), TopAbs_FACE); e.More(); e.Next()) ++faces;
  QCOMPARE(faces, 7);
  QCOMPARE(QString::fromStdString(m.history().undoName()), QStringLiteral("Split Face"));

  // Push/pull the upper half of the front face outwards.
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 2500)));
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, -300, 2500)));
  type(f.vp, QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const double v = geom::volume(m.document().worldShape(*m.document().find(wall)));
  QVERIFY2(std::abs(v - (4000.0 * 200 * 3000 + 4000.0 * 1500 * 300)) < 1.0, qPrintable(QString::number(v)));
}

void GuiPhase1::lineAlongCylinderDividesItsSide() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  auto disc = m.createCircle(geom::SketchPlane::ground(), 1500);
  QVERIFY(disc);
  QVERIFY(m.extrude(*disc, 3000));
  const doc::ObjectId cylinder = *disc;
  f.vp->syncNow();
  const double volume = geom::volume(m.document().worldShape(*m.document().find(cylinder)));
  auto sides = [&] {
    int n = 0;
    for (TopExp_Explorer e(m.document().worldShape(*m.document().find(cylinder)), TopAbs_FACE); e.More(); e.Next())
      n += geom::isCylinderOrCone(TopoDS::Face(e.Current()));
    return n;
  };
  QCOMPARE(sides(), 1);
  // Up the side facing the camera, from the bottom edge to the top edge.
  const double a = 4.0;
  const gp_Pnt bottom(1500 * std::cos(a), 1500 * std::sin(a), 0), top(1500 * std::cos(a), 1500 * std::sin(a), 3000);
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(bottom));
  click(f.vp, f.vp->toWidget(top));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(sides(), 2);  // the seam and the line
  QCOMPARE(m.document().objects().size(), std::size_t(1));  // no separate line object
  // Drawing and dividing are one undo step.
  QVERIFY(m.undo());
  QCOMPARE(sides(), 1);
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QVERIFY(m.redo());
  QCOMPARE(sides(), 2);
  // The eraser on that line joins the side again.
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Eraser);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500 * std::cos(a), 1500 * std::sin(a), 1700)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(sides(), 1);
  const double after = geom::volume(m.document().worldShape(*m.document().find(cylinder)));
  QVERIFY2(std::abs(after - volume) < 1e-6 * volume, qPrintable(QString::number(after)));
}

void GuiPhase1::memberToolDrawsAndRetypes() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();
  MemberTool::Settings settings;
  settings.section = geom::findSection("H-200x100x5.5x8")->section;
  settings.anchor = {0, 1};  // on its top edge
  settings.role = "beam";
  settings.materialClass = "steel";
  f.window.memberTool().setSettings(settings);
  f.window.activateTool(MainWindow::ToolId::Member);
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 0, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId id = m.document().objects().front().id;
  auto info = m.memberInfo(id);
  QVERIFY(info.ok());
  QCOMPARE(QString::fromStdString(info->catalog), QStringLiteral("H-200x100x5.5x8"));
  QCOMPARE(QString::fromStdString(info->role), QStringLiteral("beam"));
  Bnd_Box box;
  BRepBndLib::AddOptimal(m.document().worldShape(*m.document().find(id)), box, Standard_False, Standard_False);
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  QVERIFY2(std::abs(z1) < 1.0 && std::abs(z0 + 200) < 1.0, qPrintable(QString("%1 %2").arg(z0).arg(z1)));
  // Typed right after: its length, in the same undo step.
  type(f.vp, QStringLiteral("3000"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  info = m.memberInfo(id);
  QVERIFY(info.ok());
  QVERIFY(std::abs(info->fields.front().value - 3000) < 1e-6);
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(m.undo());
  QVERIFY(m.document().objects().empty());
}

void GuiPhase1::memberToolColumnsAndCatalogSearch() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();
  // The settings dialog: a steel family, a size found by typing.
  QTimer::singleShot(100, [&] {
    auto* dialog = f.window.findChild<QDialog*>(QStringLiteral("memberSettingsDialog"));
    if (!dialog) return;
    auto* family = dialog->findChild<QComboBox*>(QStringLiteral("memberFamily"));
    family->setCurrentIndex(family->findData(QStringLiteral("BOX")));
    dialog->findChild<QLineEdit*>(QStringLiteral("memberSearch"))->setText(QStringLiteral("BCP-350x350x12"));
    auto* role = dialog->findChild<QComboBox*>(QStringLiteral("memberRole"));
    role->setCurrentIndex(role->findData(QStringLiteral("column")));
    dialog->findChild<QLineEdit*>(QStringLiteral("memberColumnHeight"))->setText(QStringLiteral("3500"));
    dialog->accept();
  });
  f.window.showMemberSettingsDialog();
  const MemberTool::Settings& s = f.window.memberTool().settings();
  QCOMPARE(QString::fromStdString(s.section.catalog), QStringLiteral("BOX/BCP/SHS/350x350x12"));
  QCOMPARE(QString::fromStdString(s.materialClass), QStringLiteral("steel"));
  QCOMPARE(s.anchor.up, 0);  // a column: on its centre
  // The foot, then Enter: straight up, 3500.
  f.window.activateTool(MainWindow::ToolId::Member);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  type(f.vp, QString());
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId id = m.document().objects().front().id;
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(*m.document().find(id)));
  QVERIFY2(std::abs(b.CornerMin().Z()) < 1e-6 && std::abs(b.CornerMax().Z() - 3500) < 1e-6,
           qPrintable(QString::number(b.CornerMax().Z())));
  QVERIFY(std::abs(b.CornerMax().X() - b.CornerMin().X() - 350) < 1e-3);
  QCOMPARE(QString::fromStdString(m.document().find(id)->attributes.at("kind")), QStringLiteral("column"));
  // A typed height after the next foot.
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 0, 0)));
  type(f.vp, QStringLiteral("2800"));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  const Bnd_Box c = geom::exactBounds(m.document().worldShape(m.document().objects().back()));
  QVERIFY(std::abs(c.CornerMax().Z() - 2800) < 1e-6);
}

void GuiPhase1::roleAddedToAnyShapeInProperties() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId id = f.box(0, 0, 300, 300, 3000);
  const double volume = geom::volume(m.document().worldShape(*m.document().find(id)));
  f.window.setSelection({id});
  QTest::qWait(50);
  auto* role = f.window.findChild<QComboBox*>(QStringLiteral("roleBox"));
  QVERIFY(role);
  role->setCurrentIndex(role->findData(QStringLiteral("column")));
  emit role->activated(role->currentIndex());
  QTest::qWait(50);
  QCOMPARE(QString::fromStdString(m.document().find(id)->attributes.at("kind")), QStringLiteral("column"));
  auto* material = f.window.findChild<QComboBox*>(QStringLiteral("materialClassBox"));
  QVERIFY(material);
  material->setCurrentIndex(material->findData(QStringLiteral("rc")));
  emit material->activated(material->currentIndex());
  QTest::qWait(50);
  QCOMPARE(QString::fromStdString(m.document().find(id)->attributes.at("material_class")), QStringLiteral("rc"));
  // Meaning only: the shape is as it was, still edited as before.
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(id))) - volume) < 1e-6);
  // Back to none: the attribute goes.
  role = f.window.findChild<QComboBox*>(QStringLiteral("roleBox"));
  role->setCurrentIndex(0);
  emit role->activated(0);
  QTest::qWait(50);
  QVERIFY(!m.document().find(id)->attributes.count("kind"));
}

void GuiPhase1::memberEntriesKeepTheirOwnSettings() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  auto* steel = f.window.findChild<QAction*>(QStringLiteral("memberEntry_steel"));
  auto* column = f.window.findChild<QAction*>(QStringLiteral("memberEntry_column"));
  auto* beam = f.window.findChild<QAction*>(QStringLiteral("memberEntry_beam"));
  QVERIFY(steel && column && beam);
  steel->trigger();
  QCOMPARE(QString::fromStdString(f.window.memberTool().settings().section.catalog), QStringLiteral("H-400x200x8x13"));
  beam->trigger();
  QCOMPARE(f.window.memberTool().settings().anchor.up, 1);
  QCOMPARE(QString::fromStdString(f.window.memberTool().settings().role), QStringLiteral("beam"));
  column->trigger();
  QCOMPARE(QString::fromStdString(f.window.memberTool().settings().role), QStringLiteral("column"));
  // A column's own section stays the column's.
  MemberTool::Settings s = f.window.memberTool().settings();
  s.section = geom::Section{};
  s.section.kind = geom::Section::Kind::Circle;
  s.section.width = s.section.depth = 600;
  f.window.memberTool().setSettings(s);
  beam->trigger();
  QVERIFY(f.window.memberTool().settings().section.kind != geom::Section::Kind::Circle);
  column->trigger();
  QVERIFY(f.window.memberTool().settings().section.kind == geom::Section::Kind::Circle);
}

void GuiPhase1::memberPanelShowsWhileDrawingMembers() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  f.window.activateTool(MainWindow::ToolId::Member);
  QDockWidget* panel = f.window.memberPanel();
  QVERIFY(panel && panel->isVisible() && panel->isFloating());
  auto* summary = panel->findChild<QLabel*>(QStringLiteral("memberPanelSummary"));
  QVERIFY(summary && summary->text().contains(QStringLiteral("105")));
  QVERIFY(panel->findChild<QToolButton*>(QStringLiteral("memberPanelEntry_plain"))->isChecked());
  // An entry from the panel switches the settings, and the panel says so.
  auto* steel = panel->findChild<QToolButton*>(QStringLiteral("memberPanelEntry_steel"));
  steel->click();
  QCOMPARE(QString::fromStdString(f.window.memberTool().settings().section.catalog), QStringLiteral("H-400x200x8x13"));
  QVERIFY(steel->isChecked());
  QVERIFY2(summary->text().contains(QStringLiteral("400")), qPrintable(summary->text()));
  QVERIFY(summary->text().contains(QStringLiteral("鋼")));
  panel->findChild<QToolButton*>(QStringLiteral("memberPanelEntry_column"))->click();
  QVERIFY(summary->text().contains(QStringLiteral("Enter")));
  // The menu entries keep the panel in step.
  f.window.findChild<QAction*>(QStringLiteral("memberEntry_beam"))->trigger();
  QVERIFY(panel->findChild<QToolButton*>(QStringLiteral("memberPanelEntry_beam"))->isChecked());
  QVERIFY(summary->text().contains(QStringLiteral("上端")));
  if (const QString shot = qEnvironmentVariable("SBR_MEMBER_PANEL_SHOT"); !shot.isEmpty()) {
    QTest::qWait(200);
    QVERIFY(f.window.screen()->grabWindow(0).copy(f.window.frameGeometry().united(panel->frameGeometry())).save(shot));
  }
  // Gone with any other tool.
  f.window.activateTool(MainWindow::ToolId::Select);
  QVERIFY(!panel->isVisible());
}

void GuiPhase1::gridEditedAndMembersFollow() {
  Fixture f;
  QVERIFY(f.setUp(3000, 3000));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(f.window.createGrid(QStringLiteral("3600*2"), QStringLiteral("6000")));
  const auto grid = f.window.selectedGrid();
  QVERIFY(grid);
  f.vp->syncNow();
  // Right-clicked on a line: the grid's own entries.
  QMenu* menu = f.window.buildContextMenu(f.vp->toWidget(gp_Pnt(3600, 3000, 0)));
  QVERIFY(menu->findChild<QAction*>(QStringLiteral("editGridAction")));
  QVERIFY(menu->findChild<QAction*>(QStringLiteral("gridMembersAction")));
  delete menu;
  // Columns and beams on it (the member tool's column / beam settings).
  QTimer::singleShot(100, [&] {
    auto* dialog = f.window.findChild<QDialog*>(QStringLiteral("gridMembersDialog"));
    if (!dialog) return;
    dialog->findChild<QLineEdit*>(QStringLiteral("gridHeight"))->setText(QStringLiteral("3000"));
    dialog->accept();
  });
  f.window.showGridMembersDialog(*grid);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  std::vector<doc::ObjectId> columns;
  for (const doc::Object& o : m.document().objects()) {
    const auto it = o.attributes.find("kind");
    if (o.gridPin && it != o.attributes.end() && it->second == "column") columns.push_back(o.id);
  }
  QCOMPARE(columns.size(), std::size_t(6));
  // X2 moved: spacing 3600 -> 4000 in the table, and a line added.
  QTimer::singleShot(100, [&] {
    auto* dialog = f.window.findChild<QDialog*>(QStringLiteral("gridEditDialog"));
    if (!dialog) return;
    auto* xs = dialog->findChild<QTableWidget*>(QStringLiteral("gridXTable"));
    xs->item(1, 1)->setText(QStringLiteral("4000"));
    dialog->findChild<QPushButton*>(QStringLiteral("gridXTableAdd"))->click();
    dialog->accept();
  });
  f.window.showGridEditDialog(*grid);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const doc::GridSpec& spec = *m.gridSpec(*grid);
  QCOMPARE(spec.x.size(), std::size_t(4));
  QCOMPARE(QString::fromStdString(spec.x[3].name), QStringLiteral("X4"));
  QVERIFY(std::abs(spec.x[1].offset - 4000) < 1e-9);
  QVERIFY(std::abs(spec.x[3].offset - 11200) < 1e-9);
  // The columns on X2 went with it.
  int onX2 = 0;
  for (const doc::ObjectId& id : columns) {
    const doc::Object* o = m.document().find(id);
    if (o->gridPin->startX != spec.x[1].id) continue;
    const auto& member = std::get<doc::LinearMember>(o->recipe.base);
    QVERIFY(std::abs(member.start.Transformed(m.document().worldTransform(*o)).X() - 4000) < 1e-6);
    ++onX2;
  }
  QCOMPARE(onX2, 2);
  if (const QString shot = qEnvironmentVariable("SBR_GRID_SHOT"); !shot.isEmpty()) {
    f.window.setSelection({});
    f.vp->fitAll();
    QTest::qWait(200);
    QVERIFY(f.window.screen()->grabWindow(0).copy(f.window.frameGeometry()).save(shot));
  }
}

void GuiPhase1::fixedElevationPansAndDrawsOnItsPlane() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  const bool perspective = f.vp->isPerspective();  // the fixture's own camera
  // View > plan / elevation mode > front.
  auto* front = f.window.findChild<QAction*>(QStringLiteral("lockView2"));
  QVERIFY(front);
  front->trigger();
  QVERIFY(f.vp->lockedView() == Viewport::StandardView::Front);
  QVERIFY(!f.vp->isPerspective());
  QVERIFY(f.window.findChild<QToolButton*>(QStringLiteral("viewButton2"))->isChecked());
  // The middle button pans; the view never turns.
  doc::CameraState before, after;
  f.vp->storeCamera(before);
  const QPoint a = f.vp->rect().center();
  const QPoint b = a + QPoint(120, 60);
  // In small steps, as a real mouse sends them: they add up.
  const QPoint marker = f.vp->toWidget(gp_Pnt(0, 0, 0));
  send(f.vp, QEvent::MouseButtonPress, a, Qt::MiddleButton, Qt::MiddleButton);
  for (int i = 1; i <= 10; ++i) send(f.vp, QEvent::MouseMove, a + (b - a) * i / 10, Qt::NoButton, Qt::MiddleButton);
  send(f.vp, QEvent::MouseButtonRelease, b, Qt::MiddleButton, Qt::NoButton);
  QTest::qWait(30);
  f.vp->storeCamera(after);
  const QPoint moved = f.vp->toWidget(gp_Pnt(0, 0, 0)) - marker;
  QVERIFY2(std::abs(moved.x() - 120) <= 3 && std::abs(moved.y() - 60) <= 3,
           qPrintable(QStringLiteral("%1, %2").arg(moved.x()).arg(moved.y())));
  auto direction = [](const doc::CameraState& c) {
    return gp_Dir(c.target[0] - c.eye[0], c.target[1] - c.eye[1], c.target[2] - c.eye[2]);
  };
  QVERIFY(direction(before).IsEqual(direction(after), 1e-9));
  QVERIFY(gap(before, after) > 1.0);
  // A rectangle in empty space stands on the front's plane (y = 0).
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 1500)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const Bnd_Box box = geom::exactBounds(m.document().worldShape(m.document().objects().front()));
  QVERIFY2(box.CornerMax().Y() - box.CornerMin().Y() < 1e-6, "flat in y");
  QVERIFY2(std::abs(box.CornerMax().Z() - box.CornerMin().Z() - 1500) < 20, qPrintable(QString::number(box.CornerMax().Z())));
  QVERIFY(std::abs(box.CornerMax().X() - box.CornerMin().X() - 2000) < 20);
  if (const QString shot = qEnvironmentVariable("SBR_ELEVATION_SHOT"); !shot.isEmpty()) {
    f.window.activateTool(MainWindow::ToolId::Select);
    QTest::qWait(200);
    QVERIFY(f.window.screen()->grabWindow(0).copy(f.window.frameGeometry()).save(shot));
  }
  // Back to 3D: the projection as before, the mode gone.
  f.window.findChild<QAction*>(QStringLiteral("unlockViewAction"))->trigger();
  QVERIFY(!f.vp->lockedView());
  QCOMPARE(f.vp->isPerspective(), perspective);
  QVERIFY(f.window.findChild<QToolButton*>(QStringLiteral("viewButton0"))->isChecked());
  // The four elevations in turn: the next one, round to the front again;
  // a button of the status bar fixes one at once.
  auto* next = f.window.findChild<QAction*>(QStringLiteral("nextElevationAction"));
  next->trigger();
  QVERIFY(f.vp->lockedView() == Viewport::StandardView::Front);
  next->trigger();
  QVERIFY(f.vp->lockedView() == Viewport::StandardView::Right);
  QVERIFY(f.vp->constructionPlane().Axis().Direction().IsParallel(gp::DX(), 1e-12));
  next->trigger();
  next->trigger();
  QVERIFY(f.vp->lockedView() == Viewport::StandardView::Left);
  next->trigger();
  QVERIFY(f.vp->lockedView() == Viewport::StandardView::Front);
  f.window.findChild<QAction*>(QStringLiteral("previousElevationAction"))->trigger();
  QVERIFY(f.vp->lockedView() == Viewport::StandardView::Left);
  f.window.findChild<QToolButton*>(QStringLiteral("viewButton4"))->click();  // back
  QVERIFY(f.vp->lockedView() == Viewport::StandardView::Back);
  QVERIFY(f.window.findChild<QToolButton*>(QStringLiteral("viewButton4"))->isChecked());
  f.window.findChild<QToolButton*>(QStringLiteral("viewButton0"))->click();
  QVERIFY(!f.vp->lockedView());
  QVERIFY(f.vp->constructionPlane().Axis().Direction().IsParallel(gp::DZ(), 1e-12));
}

// Lane smallfix6 (docs/434 の気づいた事): hovering the opening tool over a wall where the frame's brace runs, the status
// says so (before any click) and the brace shows in red; over a clear bay nothing is said, and the bay's middle snaps.
void GuiPhase1::openingToolTellsTheFrameBeforePlacing() {
  Fixture f;
  QVERIFY(f.setUp(2700, 0));
  auto& m = f.window.modeler();
  api::CommandApi api(m);
  const auto wall = m.createWalls({{0, 0, 0}, {7280, 0, 0}}, 120, 2800);
  QVERIFY(wall);
  const auto member = [&](nlohmann::json a, nlohmann::json b, double w, double d, const char* kind) {
    const auto r = nlohmann::json::parse(api.execute(nlohmann::json{{"command", "create_member"},
        {"args", {{"start", a}, {"end", b}, {"section", {{"kind", "rectangle"}, {"width", w}, {"depth", d}}}}}}.dump()));
    const std::string id = r["result"]["id"];
    api.execute(nlohmann::json{{"command", "set_attribute"}, {"args", {{"ids", {id}}, {"key", "kind"}, {"value", kind}}}}.dump());
    return id;
  };
  for (int i = 0; i < 5; ++i) member({1820.0 * i, 0, 0}, {1820.0 * i, 0, 2700}, 105, 105, "column");
  member({1872.5, 0, 0}, {3587.5, 0, 2700}, 45, 90, "brace");
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setWorkOffset(1000);
  f.window.openingTool().setSettings({1600, 1200, 900});
  f.window.activateTool(MainWindow::ToolId::Opening);
  f.vp->syncNow();
  QTest::qWait(50);
  const auto revision = m.history().revision();
  move(f.vp, f.vp->toWidget(gp_Pnt(2700, -30, 1000)));
  QCOMPARE(m.history().revision(), revision);  // told, nothing placed
  QVERIFY2(f.window.statusText().contains(QStringLiteral("筋かい 1 本")), qPrintable(f.window.statusText()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("動かすと")), qPrintable(f.window.statusText()));
  QVERIFY2(!f.window.statusText().contains(QStringLiteral("brace/")), qPrintable(f.window.statusText()));  // lane handfix: no keys
  QVERIFY(f.vp->roleShapeCount() >= 1);
  // In the clear bay 3640-5460 (the columns' faces 3692.5-5407.5): its middle 4550 snaps, nothing said.
  move(f.vp, f.vp->toWidget(gp_Pnt(4560, -30, 1000)));
  QVERIFY2(!f.window.statusText().contains(QStringLiteral("この開口に掛かります")), qPrintable(f.window.statusText()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("端から 3750")), qPrintable(f.window.statusText()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("柱・筋かいの無い区画の中央")), qPrintable(f.window.statusText()));
}

// Lane gridframe (smallfix6 の問いへの答え): before a frame is made, the opening tool over a grid line on a wall that stands
// on a grid line says a column will stand there, and snaps into the bay between the lines.
void GuiPhase1::openingToolForetellsColumnsFromTheGrid() {
  Fixture f;
  QVERIFY(f.setUp(2700, 0));
  auto& m = f.window.modeler();
  QVERIFY(m.createGridLines(gp_Pnt(0, 0, 0), {1820, 1820, 1820, 1820}, {3640}));
  const auto wall = m.createWalls({{0, 0, 0}, {7280, 0, 0}}, 120, 2800);
  QVERIFY(wall);
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setWorkOffset(1000);
  f.window.openingTool().setSettings({1600, 1200, 900});
  f.window.activateTool(MainWindow::ToolId::Opening);
  f.vp->syncNow();
  QTest::qWait(50);
  const auto revision = m.history().revision();
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, -30, 1000)));  // over X2 (1820)
  QCOMPARE(m.history().revision(), revision);  // told, nothing placed
  QVERIFY2(f.window.statusText().contains(QStringLiteral("通り芯 X2 がこの開口の中を通ります")), qPrintable(f.window.statusText()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("柱が立ちます")), qPrintable(f.window.statusText()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("動かすと")), qPrintable(f.window.statusText()));
  // In the bay X3 - X4 (3640-5460): its middle 4550 snaps, nothing said.
  move(f.vp, f.vp->toWidget(gp_Pnt(4560, -30, 1000)));
  QVERIFY2(!f.window.statusText().contains(QStringLiteral("この開口の中を通ります")), qPrintable(f.window.statusText()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("柱が立つ通り芯の間の中央")), qPrintable(f.window.statusText()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("端から 3750")), qPrintable(f.window.statusText()));
}

void GuiPhase1::planOpeningChoosesFloorAndPreservesUndo() {
  Fixture f;
  QVERIFY(f.setUp(2000, 1000));
  auto& m = f.window.modeler();
  const auto lower = m.createWalls({{0, 0, 0}, {5000, 0, 0}}, 200, 3000);
  const auto upper = m.createWalls({{0, 0, 3000}, {5000, 0, 3000}}, 200, 3000);
  QVERIFY(lower && upper);
  // A floor/roof over the walls must not steal the plan placement.
  QVERIFY(m.createSlab({{0, -1000, 6000}, {5000, -1000, 6000}, {5000, 1000, 6000}, {0, 1000, 6000}}, 0, 150));
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setWorkOffset(0);
  f.window.openingTool().setSettings({800, 1000, 800});
  f.window.activateTool(MainWindow::ToolId::Opening);
  f.vp->syncNow();
  QTest::qWait(50);
  const auto point = f.vp->toWidget(gp_Pnt(2500, 0, 0));
  const auto revision = m.history().revision();
  move(f.vp, point);
  QCOMPARE(m.history().revision(), revision);
  QVERIFY(!f.vp->previewShape().IsNull());
  QVERIFY2(f.window.statusText().contains(QStringLiteral("クリックで開口")), qPrintable(f.window.statusText()));
  if (const auto shot = qEnvironmentVariable("SBR_PLAN_OPENING_SHOT"); !shot.isEmpty())
    QVERIFY(f.vp->dumpImage(shot));
  click(f.vp, point);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(m.document().find(lower->front()));  // the wall stays the same object (docs/90 B-01)
  QCOMPARE(m.openings(lower->front())->size(), std::size_t(1));
  QVERIFY(m.document().find(upper->front()));
  const auto count = m.history().undoCount();
  type(f.vp, QStringLiteral("1000,1200,700"));
  QCOMPARE(m.history().undoCount(), count);
  doc::ObjectId cut;
  for (const auto& o : m.document().objects()) {
    auto openings = m.openings(o.id);
    if (openings && !openings->empty()) cut = o.id;
  }
  QVERIFY(!cut.empty());
  const auto openings = m.openings(cut);
  QCOMPARE(openings->front().width, 1000.0);
  QCOMPARE(openings->front().height, 1200.0);
  QCOMPARE(openings->front().bottom, 700.0);
  QVERIFY(std::abs(openings->front().center.X() - 2500) < 1e-6);
  // An overlap gives feedback and never adds a history step.
  move(f.vp, point);
  QVERIFY(f.window.statusText().contains(QStringLiteral("重なります")));
  click(f.vp, point);
  QCOMPARE(m.history().undoCount(), count);
  QVERIFY(m.undo());
  QVERIFY(m.document().find(lower->front()));
  f.vp->setWorkOffset(3000);
  click(f.vp, f.vp->toWidget(gp_Pnt(2500, 0, 3000)));
  QVERIFY(m.document().find(lower->front()));
  QCOMPARE(m.openings(upper->front())->size(), std::size_t(1));  // cut into the upper wall, which stays the same object
  QVERIFY(m.undo());
  QVERIFY(m.openings(upper->front())->empty());
}

void GuiPhase1::planOpeningOnRotatedWalls_data() {
  QTest::addColumn<int>("justification");
  QTest::addColumn<int>("side");
  for (int j : {-1, 0, 1}) for (int side : {-1, 1})
    QTest::newRow(qPrintable(QStringLiteral("line%1-side%2").arg(j).arg(side))) << j << side;
}

void GuiPhase1::planOpeningOnRotatedWalls() {
  QFETCH(int, justification);
  QFETCH(int, side);
  Fixture f;
  QVERIFY(f.setUp(2000, 1500));
  auto& m = f.window.modeler();
  auto walls = m.createWalls({{0, 0, 0}, {5000, 0, 0}}, 120, 2400, justification);
  QVERIFY(walls);
  auto group = m.group({walls->front()});
  QVERIFY(group);
  gp_Trsf placement;
  placement.SetRotation(gp_Ax1(gp::Origin(), gp::DZ()), .37);
  placement.SetTranslationPart(gp_Vec(1000, 200, 600));
  QVERIFY(m.transform({*group}, placement, "Move group"));
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setWorkOffset(600);
  f.window.openingTool().setSettings({800, 1000, 700});
  f.window.activateTool(MainWindow::ToolId::Opening);
  f.vp->syncNow();
  QTest::qWait(50);
  const double middle = justification < 0 ? 60 : justification > 0 ? -60 : 0;
  const auto point = f.vp->toWidget(gp_Pnt(2500, middle + side * 40, 0).Transformed(placement));
  const auto steps = m.history().undoCount();
  click(f.vp, point);  // A closed group is not edited through its contents.
  QCOMPARE(m.history().undoCount(), steps);
  f.window.enterGroup(*group);
  click(f.vp, point);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  doc::ObjectId cut;
  for (const auto& o : m.document().objects()) if (o.parent == *group) cut = o.id;
  auto openings = m.openings(cut);
  QVERIFY(openings && openings->size() == 1);
  const auto center = openings->front().center.Transformed(placement.Inverted());
  QVERIFY2(std::abs(center.X() - 2500) < 1e-6, qPrintable(QString::number(center.X())));
  QVERIFY(std::abs(openings->front().bottom - 1300) < 1e-6);
  QCOMPARE(openings->front().width, 800.0);
  QVERIFY(m.undo());
  QVERIFY(m.document().find(walls->front()));
}

void GuiPhase1::planOpeningRejectsAmbiguousHiddenAndLockedWalls() {
  Fixture f;
  QVERIFY(f.setUp(2000, 1000));
  auto& m = f.window.modeler();
  const auto a = m.createWalls({{0, 0, 0}, {5000, 0, 0}}, 200, 3000);
  const auto b = m.createWalls({{0, 0, 0}, {5000, 0, 0}}, 200, 3000);
  QVERIFY(a && b);
  f.vp->lockView(Viewport::StandardView::Top);
  f.window.activateTool(MainWindow::ToolId::Opening);
  f.vp->syncNow();
  QTest::qWait(50);
  const auto point = f.vp->toWidget(gp_Pnt(2500, 0, 0));
  const auto count = m.history().undoCount();
  click(f.vp, point);
  QCOMPARE(m.history().undoCount(), count);
  QVERIFY(f.window.statusText().contains(QStringLiteral("壁が重なって")));
  QVERIFY(m.setLayer(a->front(), "hidden"));
  QVERIFY(m.setLayer(b->front(), "hidden"));
  m.setTagVisible("hidden", false);
  const auto hiddenCount = m.history().undoCount();
  click(f.vp, point);
  QCOMPARE(m.history().undoCount(), hiddenCount);
  m.setTagVisible("hidden", true);
  QVERIFY(m.setLocked({a->front(), b->front()}, true));
  const auto lockedCount = m.history().undoCount();
  click(f.vp, point);
  QCOMPARE(m.history().undoCount(), lockedCount);
}

void GuiPhase1::wallBayCandidatesHighlightAndInvalidateWithoutEditing() {
  Fixture f;
  QVERIFY(f.setUp(2000, 1000));
  auto& m = f.window.modeler();
  auto walls = m.createWalls({{0, 0, 0}, {6000, 0, 0}}, 120, 3000);
  QVERIFY(walls);
  auto cut = m.placeOpeningAt(walls->front(), gp::DY(), {3000, 60, 1500}, 1000, 1000, 700);
  QVERIFY(cut);
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setWorkOffset(0);
  const auto sequence = m.document().sequence();
  const auto steps = m.history().undoCount();
  auto* action = f.window.findChild<QAction*>(QStringLiteral("wallBaysAction"));
  QVERIFY(action);
  action->trigger();
  auto* dialog = f.window.findChild<WallBaysDialog*>();
  QVERIFY(dialog && !dialog->isModal());
  auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("wallBaysTable"));
  QCOMPARE(table->rowCount(), 2);
  table->selectRow(0);
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*cut});
  QVERIFY(!f.vp->inspectionMarkerShape().IsNull());
  auto box = geom::exactBounds(f.vp->inspectionMarkerShape());
  QVERIFY(std::abs(box.CornerMin().X()) < 1e-6);
  QVERIFY(std::abs(box.CornerMax().X() - 2500) < 1e-6);
  table->selectRow(1);
  box = geom::exactBounds(f.vp->inspectionMarkerShape());
  QVERIFY(std::abs(box.CornerMin().X() - 3500) < 1e-6);
  if (const auto shot = qEnvironmentVariable("SBR_WALL_BAYS_SHOT"); !shot.isEmpty()) {
    f.vp->syncNow();
    QVERIFY(f.vp->dumpImage(shot));
  }
  QCOMPARE(m.document().sequence(), sequence);
  QCOMPARE(m.history().undoCount(), steps);
  QCOMPARE(m.document().settings().wallCalculation, std::string("{}"));
  // A drawing tool's preview is independent of this inspection marker.
  f.window.activateTool(MainWindow::ToolId::Wall);
  QVERIFY(!f.vp->inspectionMarkerShape().IsNull());
  QVERIFY(m.setOpeningSize(*cut, {}, 2000, {}, false));
  QTRY_COMPARE(table->rowCount(), 0);
  QVERIFY(f.vp->inspectionMarkerShape().IsNull());
  auto* refresh = dialog->findChild<QPushButton*>(QStringLiteral("wallBaysRefresh"));
  QVERIFY(refresh);
  refresh->click();
  QCOMPARE(table->rowCount(), 2);
  table->selectRow(0);
  box = geom::exactBounds(f.vp->inspectionMarkerShape());
  QVERIFY(std::abs(box.CornerMax().X() - 2000) < 1e-6);
  dialog->close();
  QVERIFY(f.vp->inspectionMarkerShape().IsNull());
}

void GuiPhase1::wallBaySupportsSelectMembersAndInvalidateAfterDeletion() {
  Fixture f;
  QVERIFY(f.setUp(1500, 1200));
  auto& m = f.window.modeler();
  QVERIFY(m.createWalls({{0, 0, 0}, {3000, 0, 0}}, 120, 3000));
  std::vector<doc::ObjectId> posts;
  for (double x : {0., 1000., 2000., 3000.}) {
    doc::Modeler::MemberSpec spec;
    spec.start = {x, 0, 0}; spec.end = {x, 0, 2880};
    spec.section.width = spec.section.depth = 105;
    spec.role = "column"; spec.materialClass = "timber";
    auto id = m.createMember(spec); QVERIFY(id); posts.push_back(*id);
  }
  doc::ObjectId top;
  for (double z : {0., 3000.}) {
    doc::Modeler::MemberSpec spec;
    spec.start = {0, 0, z}; spec.end = {3000, 0, z};
    spec.section.width = spec.section.depth = 120; spec.up = gp::DZ(); spec.anchor.up = 1;
    spec.role = z == 0 ? "sill" : "beam"; spec.materialClass = "timber";
    auto id = m.createMember(spec); QVERIFY(id); if (z > 0) top = *id;
  }
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setWorkOffset(0);
  const auto sequence = m.document().sequence(), count = m.history().undoCount();
  f.window.findChild<QAction*>(QStringLiteral("wallBaysAction"))->trigger();
  auto* dialog = f.window.findChild<WallBaysDialog*>();
  QVERIFY(dialog);
  auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("wallBaysTable"));
  QCOMPARE(table->rowCount(), 3);
  table->selectRow(0);
  QVERIFY(table->item(0, 9)->text().contains(QStringLiteral("四辺接触")));
  auto* start = dialog->findChild<QPushButton*>(QStringLiteral("wallBaySupport_start_post"));
  auto* upper = dialog->findChild<QPushButton*>(QStringLiteral("wallBaySupport_top"));
  QVERIFY(start->isEnabled() && upper->isEnabled());
  start->click();
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{posts[0]});
  QVERIFY(std::abs(geom::exactBounds(f.vp->inspectionMarkerShape()).CornerMax().Z() - 2880) < 1e-6);
  upper->click();
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{top});
  QCOMPARE(m.document().sequence(), sequence);
  QCOMPARE(m.history().undoCount(), count);
  if (const auto shot = qEnvironmentVariable("SBR_BAY_SUPPORT_DIALOG_SHOT"); !shot.isEmpty())
    QVERIFY(dialog->grab().save(shot));
  QVERIFY(m.remove({top}));
  QTRY_COMPARE(table->rowCount(), 0);
  QVERIFY(!upper->isEnabled());
  QVERIFY(f.vp->inspectionMarkerShape().IsNull());
  dialog->findChild<QPushButton*>(QStringLiteral("wallBaysRefresh"))->click();
  QCOMPARE(table->rowCount(), 3);
  table->selectRow(0);
  QVERIFY(!upper->isEnabled());
  QCOMPARE(table->item(0, 8)->text(), QStringLiteral("未検出"));
  QCOMPARE(m.document().settings().wallCalculation, std::string("{}"));
  dialog->close();
  QVERIFY(f.vp->inspectionMarkerShape().IsNull());
}

void GuiPhase1::architectureToolbarDrawsAtChosenLevel() {
  Fixture f;
  QVERIFY(f.setUp(2000, 1500));
  auto& m = f.window.modeler();
  QVERIFY(m.setLevels({{"", "2FL", 3200.0}}));
  const auto id = m.levels().front().id;
  auto* bar = f.window.findChild<QToolBar*>(QStringLiteral("architectureToolbar"));
  auto* level = f.window.findChild<QToolButton*>(QStringLiteral("architecturePlanLevel"));
  QVERIFY(bar && bar->isVisible() && level);
  auto* menu = level->menu();
  QVERIFY(QMetaObject::invokeMethod(menu, "aboutToShow"));
  auto* choice = menu->findChild<QAction*>(QStringLiteral("architectureLevel_") + QString::fromStdString(id));
  QVERIFY(choice);
  // A stale menu action resolves the latest level value rather than
  // silently using the height that was current when the menu opened.
  auto levels = m.levels();
  levels.front().elevation = 3500;
  QVERIFY(m.setLevels(levels));
  const auto revision = m.history().revision();
  choice->trigger();
  QCOMPARE(m.history().revision(), revision);
  QVERIFY(f.vp->lockedView() == Viewport::StandardView::Top);
  QCOMPARE(f.vp->workOffset(), 3500.0);
  QVERIFY(f.vp->projectSnaps());
  auto* wall = bar->findChild<QToolButton*>(QStringLiteral("architectureWall"));
  QVERIFY(wall && wall->menu());
  wall->defaultAction()->trigger();
  QVERIFY(wall->isChecked());
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 3500)));
  click(f.vp, f.vp->toWidget(gp_Pnt(2500, 500, 3500)));
  QTest::keyClick(f.vp, Qt::Key_Return);
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const auto& object = m.document().objects().front();
  QCOMPARE(object.attributes.at("kind"), std::string("wall"));
  const auto box = geom::exactBounds(m.document().worldShape(object));
  QVERIFY(std::abs(box.CornerMin().Z() - 3500) < 1e-6);
  QVERIFY(m.undo());
  QVERIFY(m.document().objects().empty());
  // The menu offers the existing timber actions, including the exact
  // same preview/apply entry; it does not create a second command path.
  auto* timber = f.window.findChild<QMenu*>(QStringLiteral("architectureTimberMenu"));  // on the second row (lane handfix)
  QVERIFY(timber);
  QVERIFY(timber->actions().contains(f.window.findChild<QAction*>(QStringLiteral("timberFrameAction"))));
  f.window.findChild<QAction*>(QStringLiteral("architecture3D"))->trigger();
  QVERIFY(!f.vp->lockedView());
  QVERIFY(level->text().contains(QStringLiteral("平面で描く")));
  // A deleted level is also resolved at activation time.
  QVERIFY(m.setLevels({}));
  choice->trigger();
  QVERIFY(!f.vp->lockedView());
  QVERIFY(QMetaObject::invokeMethod(menu, "aboutToShow"));
  for (auto* action : menu->actions())
    QVERIFY(!action->objectName().startsWith(QStringLiteral("architectureLevel_")));
  if (const auto shot = qEnvironmentVariable("SBR_ARCHITECTURE_SHOT"); !shot.isEmpty()) {
    f.window.activateTool(MainWindow::ToolId::Select);
    QTest::qWait(100);
    QVERIFY(f.window.grab().save(shot));
  }
}

void GuiPhase1::workPlaneAtAHeightOrAGridLine() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(f.window.createGrid(QStringLiteral("3600"), QStringLiteral("6000")));
  const std::size_t before = m.document().objects().size();
  auto rectangle = [&](const gp_Pnt& a, const gp_Pnt& b) -> Bnd_Box {
    f.window.activateTool(MainWindow::ToolId::Rectangle);
    click(f.vp, f.vp->toWidget(a));
    click(f.vp, f.vp->toWidget(b));
    if (m.document().objects().size() == before) return {};
    return geom::exactBounds(m.document().worldShape(m.document().objects().back()));
  };
  // The front, on the grid line Y2 (6000 deep), offered from the grid.
  f.vp->lockView(Viewport::StandardView::Front);
  auto* button = f.window.findChild<QToolButton*>(QStringLiteral("workPlaneButton"));
  QVERIFY(button->isVisible());
  const auto choices = f.window.workPlaneChoices();
  QCOMPARE(choices.size(), std::size_t(2));  // Y1, Y2: the x lines run across the front
  QCOMPARE(choices[1].name, QStringLiteral("Y2"));
  QVERIFY(std::abs(choices[1].offset - 6000) < 1e-9);
  f.vp->setWorkOffset(choices[1].offset, choices[1].name);
  QVERIFY2(button->text().contains(QStringLiteral("Y2")), qPrintable(button->text()));
  f.vp->fitAll();
  // (Away from the ground line: there Y1 and Y2 lie on top of each other
  // and a click snaps to the line, wherever it is.)
  Bnd_Box box = rectangle(gp_Pnt(700, 6000, 500), gp_Pnt(2300, 6000, 1700));
  QVERIFY(!box.IsVoid());
  QVERIFY2(std::abs(box.CornerMin().Y() - 6000) < 1e-6 && std::abs(box.CornerMax().Y() - 6000) < 1e-6,
           qPrintable(QString::number(box.CornerMin().Y())));
  if (const QString shot = qEnvironmentVariable("SBR_WORKPLANE_SHOT"); !shot.isEmpty()) {
    f.window.activateTool(MainWindow::ToolId::Select);
    QTest::qWait(200);
    QVERIFY(f.window.screen()->grabWindow(0).copy(f.window.frameGeometry()).save(shot));
  }
  // The plan at 3000: its own height, the front keeps its depth.
  f.vp->lockView(Viewport::StandardView::Top);
  QVERIFY(std::abs(f.vp->workOffset()) < 1e-9);
  f.vp->setWorkOffset(3000);
  f.vp->fitAll();
  box = rectangle(gp_Pnt(500, 500, 3000), gp_Pnt(1500, 2500, 3000));
  QVERIFY(!box.IsVoid());
  QVERIFY2(std::abs(box.CornerMin().Z() - 3000) < 1e-6, qPrintable(QString::number(box.CornerMin().Z())));
  f.vp->lockView(Viewport::StandardView::Back);  // the same plane as the front
  QVERIFY(std::abs(f.vp->workOffset() - 6000) < 1e-9);
  QVERIFY(f.window.workPlaneChoices().size() == 2);
  // 3D draws on the ground again.
  f.vp->unlockView();
  QVERIFY(!button->isVisible());
  QVERIFY(std::abs(f.vp->constructionPlane().Location().Z()) < 1e-9);
}

// Levels (docs/45): edited in a table, shown in elevations with the grid
// lines facing them, offered to plans; columns placed between levels
// follow them; a horizontal guide becomes a level.
void GuiPhase1::levelsInElevationsAndPlans() {
  Fixture f;
  QVERIFY(f.setUp(3000, 3000));
  doc::Modeler& m = f.window.modeler();
  // The table starts with GL, 1FL, 2FL when there are none.
  QTimer::singleShot(100, [&] {
    if (auto* dialog = f.window.findChild<QDialog*>(QStringLiteral("levelsEditDialog"))) dialog->accept();
  });
  f.window.showLevelsEditDialog();
  QCOMPARE(m.levels().size(), std::size_t(3));
  QCOMPARE(QString::fromStdString(m.levels()[1].name), QStringLiteral("1FL"));
  QVERIFY(f.window.createGrid(QStringLiteral("6000"), QStringLiteral("6000")));
  const auto grid = f.window.selectedGrid();
  QVERIFY(grid);
  // Columns between 1FL and 2FL (the dialog's own choice).
  QTimer::singleShot(100, [&] {
    auto* dialog = f.window.findChild<QDialog*>(QStringLiteral("gridMembersDialog"));
    if (!dialog) return;
    QCOMPARE(dialog->findChild<QComboBox*>(QStringLiteral("gridBaseLevel"))->currentText().left(3), QStringLiteral("1FL"));
    dialog->findChild<QCheckBox*>(QStringLiteral("gridXBeams"))->setChecked(false);
    dialog->findChild<QCheckBox*>(QStringLiteral("gridYBeams"))->setChecked(false);
    dialog->accept();
  });
  f.window.showGridMembersDialog(*grid);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  std::vector<doc::ObjectId> columns;
  for (const doc::Object& o : m.document().objects()) {
    if (o.gridPin) columns.push_back(o.id);
  }
  QCOMPARE(columns.size(), std::size_t(4));
  auto top = [&](const doc::ObjectId& id) {
    const doc::Object* o = m.document().find(id);
    return std::get<doc::LinearMember>(o->recipe.base).end.Transformed(m.document().worldTransform(*o)).Z();
  };
  QVERIFY(std::abs(top(columns.front()) - 3450) < 1e-6);
  // 2FL raised in the table: the columns go up with it.
  QTimer::singleShot(100, [&] {
    auto* dialog = f.window.findChild<QDialog*>(QStringLiteral("levelsEditDialog"));
    if (!dialog) return;
    dialog->findChild<QTableWidget*>(QStringLiteral("levelsTable"))->item(0, 1)->setText(QStringLiteral("3.6m"));
    dialog->accept();
  });
  f.window.showLevelsEditDialog();
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY2(std::abs(top(columns.front()) - 3600) < 1e-6, qPrintable(QString::number(top(columns.front()))));
  // The front: levels across, X1 and X2 upright; the grid's ground parts hidden.
  doc::ObjectId label;
  for (const doc::Object& o : m.document().objects()) {
    const auto it = o.attributes.find("grid_part");
    if (it != o.attributes.end() && it->second == "label") label = o.id;
  }
  f.vp->syncNow();
  QVERIFY(!f.vp->annotationText(label).isEmpty());
  QCOMPARE(f.vp->elevationDatumCount(), 0);
  f.vp->lockView(Viewport::StandardView::Front);
  const QStringList names = f.vp->elevationDatumNames();
  QVERIFY2(names.contains(QStringLiteral("2FL")) && names.contains(QStringLiteral("GL")) &&
               names.contains(QStringLiteral("X1")) && names.contains(QStringLiteral("X2")) &&
               !names.contains(QStringLiteral("Y1")),
           qPrintable(names.join(',')));
  QVERIFY(f.vp->annotationText(label).isEmpty());
  // A line drawn in the front snaps to 2FL.
  f.vp->fitAll();
  if (const QString shot = qEnvironmentVariable("SBR_LEVELS_SHOT"); !shot.isEmpty()) {
    f.window.setSelection({});
    QTest::qWait(200);
    QVERIFY(f.window.screen()->grabWindow(0).copy(f.window.frameGeometry()).save(shot));
  }
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(-500, 0, 3600)));
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 3600)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  const doc::Object& drawn = m.document().objects().back();
  QCOMPARE(drawn.kind(), doc::ObjectKind::Curve);
  const Bnd_Box line = geom::exactBounds(m.document().worldShape(drawn));
  QVERIFY2(std::abs(line.CornerMin().Z() - 3600) < 1e-6 && std::abs(line.CornerMax().Z() - 3600) < 1e-6,
           qPrintable(QString::number(line.CornerMin().Z())));
  // The plan offers the levels as work planes.
  f.vp->lockView(Viewport::StandardView::Top);
  const auto choices = f.window.workPlaneChoices();
  QCOMPARE(choices.size(), std::size_t(3));
  QCOMPARE(choices[2].name, QStringLiteral("2FL"));
  QVERIFY(std::abs(choices[2].offset - 3600) < 1e-9);
  // Back to 3D: the grid's names again, no datums.
  f.vp->unlockView();
  QCOMPARE(f.vp->elevationDatumCount(), 0);
  QVERIFY(!f.vp->annotationText(label).isEmpty());
  // A horizontal guide made a level, in one undo step.
  const doc::ObjectId guide = *m.createGuide(gp_Pnt(0, 0, 6300), gp::DX());
  const std::size_t steps = m.history().undoCount();
  QVERIFY(f.window.guideToLevel(guide, QStringLiteral("RFL")));
  QCOMPARE(m.levels().back().name, std::string("RFL"));
  QVERIFY(std::abs(m.levels().back().elevation - 6300) < 1e-9);
  QVERIFY(!m.document().find(guide));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(m.undo());
  QVERIFY(m.document().find(guide));
  QCOMPARE(m.levels().size(), std::size_t(3));
}

// Report: the columns and beams placed on a grid were always 105 x 105 (the
// member panel's column / beam settings, with no way to them there) and
// could not be changed afterwards.
void GuiPhase1::gridMemberSectionsChosenAndChanged() {
  Fixture f;
  QVERIFY(f.setUp(3000, 3000));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(f.window.createGrid(QStringLiteral("6000"), QStringLiteral("6000")));
  const auto grid = f.window.selectedGrid();
  QVERIFY(grid);
  // In the placement dialog: the columns a steel box section, the beams 300 x 600.
  auto chooseInSettings = [&](const std::function<void(QDialog*)>& fill) {
    QTimer::singleShot(100, [&, fill] {
      if (auto* d = f.window.findChild<QDialog*>(QStringLiteral("memberSettingsDialog"))) {
        fill(d);
        d->accept();
      }
    });
  };
  QTimer::singleShot(100, [&] {
    auto* dialog = f.window.findChild<QDialog*>(QStringLiteral("gridMembersDialog"));
    if (!dialog) return;
    chooseInSettings([](QDialog* d) {
      auto* family = d->findChild<QComboBox*>(QStringLiteral("memberFamily"));
      family->setCurrentIndex(family->findData(QStringLiteral("BOX")));
      d->findChild<QLineEdit*>(QStringLiteral("memberSearch"))->setText(QStringLiteral("BCP-350x350x12"));
    });
    dialog->findChild<QPushButton*>(QStringLiteral("gridColumnSectionButton"))->click();
    chooseInSettings([](QDialog* d) {
      auto* family = d->findChild<QComboBox*>(QStringLiteral("memberFamily"));
      family->setCurrentIndex(family->findData(QStringLiteral("rectangle")));
      d->findChild<QLineEdit*>(QStringLiteral("memberWidth"))->setText(QStringLiteral("300"));
      d->findChild<QLineEdit*>(QStringLiteral("memberDepth"))->setText(QStringLiteral("600"));
    });
    dialog->findChild<QPushButton*>(QStringLiteral("gridBeamSectionButton"))->click();
    QVERIFY(dialog->findChild<QCheckBox*>(QStringLiteral("gridColumns"))->text().contains(QStringLiteral("350")));
    QVERIFY(dialog->findChild<QLabel*>(QStringLiteral("gridBeamSection"))->text().contains(QStringLiteral("600")));
    dialog->accept();
  });
  f.window.showGridMembersDialog(*grid);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  std::vector<doc::ObjectId> columns, beams;
  for (const doc::Object& o : m.document().objects()) {
    if (!o.gridPin) continue;
    (o.attributes.at("kind") == "column" ? columns : beams).push_back(o.id);
  }
  QCOMPARE(columns.size(), std::size_t(4));
  QCOMPARE(beams.size(), std::size_t(4));
  auto section = [&](const doc::ObjectId& id) { return std::get<doc::LinearMember>(m.document().find(id)->recipe.base).section; };
  QCOMPARE(QString::fromStdString(section(columns.front()).catalog), QStringLiteral("BOX/BCP/SHS/350x350x12"));
  QVERIFY(std::abs(section(beams.front()).depth - 600) < 1e-9);
  // The panel's column entry keeps the box for next time.
  QCOMPARE(QString::fromStdString(f.window.memberTool().settingsFor("column").section.catalog),
           QStringLiteral("BOX/BCP/SHS/350x350x12"));
  // Two beams selected, changed together to 250 x 500: one undo step.
  const std::size_t steps = m.history().undoCount();
  f.window.setSelection({beams[0], beams[1]});
  chooseInSettings([](QDialog* d) {
    d->findChild<QLineEdit*>(QStringLiteral("memberWidth"))->setText(QStringLiteral("250"));
    d->findChild<QLineEdit*>(QStringLiteral("memberDepth"))->setText(QStringLiteral("500"));
  });
  QMenu* menu = f.window.buildContextMenu(QPoint(1, 1));
  QAction* change = menu->findChild<QAction*>(QStringLiteral("memberSectionAction"));
  QVERIFY(change);
  change->trigger();
  delete menu;
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(section(beams[0]).depth - 500) < 1e-9 && std::abs(section(beams[1]).width - 250) < 1e-9);
  QVERIFY(std::abs(section(beams[2]).depth - 600) < 1e-9);  // not selected: as it was
  QCOMPARE(m.history().undoCount(), steps + 1);
  // Still pinned: the grid moved, they go along.
  QVERIFY(m.document().find(beams[0])->gridPin);
}

// Report: on the Y3 elevation (or a plan at a height), snapping to a line
// or a corner in front of it drew at that thing's depth, not the plane's.
void GuiPhase1::snapsKeepTheWorkPlaneDepth() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);  // in front, y 0..1000
  f.vp->lockView(Viewport::StandardView::Front);
  f.vp->setWorkOffset(6000, QStringLiteral("Y3"));
  f.vp->fitAll();
  f.vp->syncNow();
  auto rectangle = [&](const gp_Pnt& a, const gp_Pnt& b) -> Bnd_Box {
    const std::size_t before = m.document().objects().size();
    f.window.activateTool(MainWindow::ToolId::Rectangle);
    click(f.vp, f.vp->toWidget(a));
    click(f.vp, f.vp->toWidget(b));
    if (m.document().objects().size() == before) return {};
    return geom::exactBounds(m.document().worldShape(m.document().objects().back()));
  };
  // From the box's top corner (snapped) to a point beside it.
  Bnd_Box made = rectangle(gp_Pnt(1000, 0, 1000), gp_Pnt(2500, 0, 2200));
  QVERIFY(!made.IsVoid());
  QVERIFY2(std::abs(made.CornerMin().Y() - 6000) < 1e-6 && std::abs(made.CornerMax().Y() - 6000) < 1e-6,
           qPrintable(QStringLiteral("%1..%2").arg(made.CornerMin().Y()).arg(made.CornerMax().Y())));
  QVERIFY(std::abs(made.CornerMin().Z() - 1000) < 1e-6);  // it did take the corner's height
  // Turned off: the snapped thing's own depth (the box's front, y = 0).
  f.vp->setProjectSnaps(false);
  made = rectangle(gp_Pnt(200, 0, 200), gp_Pnt(800, 0, 800));
  QVERIFY(!made.IsVoid());
  QVERIFY2(std::abs(made.CornerMax().Y()) < 1e-6, qPrintable(QString::number(made.CornerMax().Y())));
  f.vp->setProjectSnaps(true);
  // The plan at 3000 over the box: its corner gives x and y, not z.
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setWorkOffset(3000);
  f.vp->fitAll();
  made = rectangle(gp_Pnt(1000, 1000, 1000), gp_Pnt(2200, 2400, 1000));
  QVERIFY(!made.IsVoid());
  QVERIFY2(std::abs(made.CornerMin().Z() - 3000) < 1e-6, qPrintable(QString::number(made.CornerMin().Z())));
  QVERIFY(std::abs(made.CornerMin().X() - 1000) < 1e-6);
  (void)box;
}

// Report: a cylinder or a circle face could not be moved, nor copied with
// Ctrl, after being clicked (a face of it selected) like any other shape.
void GuiPhase1::curvedShapesMoveAndCopy() {
  Fixture f;
  QVERIFY(f.setUp(1500, 1500));
  doc::Modeler& m = f.window.modeler();
  geom::SketchPlane plane = geom::SketchPlane::ground();
  plane.origin = gp_Pnt(0, 0, 0);
  const doc::ObjectId disc = *m.createCircle(plane, 400);
  plane.origin = gp_Pnt(2000, 0, 0);
  const doc::ObjectId drum = *m.createCircle(plane, 400);
  QVERIFY(m.extrude(drum, 800));
  f.vp->syncNow();
  auto centre = [&](const doc::ObjectId& id) {
    const Bnd_Box b = geom::exactBounds(m.document().worldShape(*m.document().find(id)));
    return gp_Pnt((b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2,
                  b.CornerMin().Z());
  };
  struct Case {
    doc::ObjectId id;
    gp_Pnt grab;
  };
  for (const Case& c : {Case{disc, gp_Pnt(0, 0, 0)}, Case{drum, gp_Pnt(2000, -400, 400)}, Case{drum, gp_Pnt(2000, 0, 800)}}) {
    const gp_Pnt before = centre(c.id);
    // Clicked as usual (a face of it selected), then moved 1000 along y.
    f.window.activateTool(MainWindow::ToolId::Select);
    click(f.vp, f.vp->toWidget(gp_Pnt(6000, -3000, 0)));
    click(f.vp, f.vp->toWidget(c.grab));
    f.window.activateTool(MainWindow::ToolId::Move);
    click(f.vp, f.vp->toWidget(c.grab));
    move(f.vp, f.vp->toWidget(c.grab.Translated(gp_Vec(0, 600, 0))));
    QTest::keyClick(f.vp, Qt::Key_Left);  // along green (y)
    move(f.vp, f.vp->toWidget(c.grab.Translated(gp_Vec(0, 600, 0))));
    type(f.vp, QStringLiteral("1000"));
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
    const gp_Pnt after = centre(c.id);
    QVERIFY2(std::abs(after.Y() - before.Y() - 1000) < 1e-6 && std::abs(after.X() - before.X()) < 1e-6,
             qPrintable(QStringLiteral("%1 %2 -> %3 %4").arg(before.X()).arg(before.Y()).arg(after.X()).arg(after.Y())));
    QVERIFY(m.undo());
  }
  // Ctrl: a copy, the original stays.
  const std::size_t count = m.document().objects().size();
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(6000, -3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, -400, 400)));
  f.window.activateTool(MainWindow::ToolId::Move);
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, -400, 400)));
  QTest::keyClick(f.vp, Qt::Key_Control);
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 200, 400)));
  QTest::keyClick(f.vp, Qt::Key_Left);
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 200, 400)));
  type(f.vp, QStringLiteral("1500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), count + 1);
  QVERIFY(std::abs(centre(drum).Y()) < 1e-6);
  QVERIFY(std::abs(centre(m.document().objects().back().id).Y() - 1500) < 1e-6);
}

// Report: pulling one part of a divided cylinder side previewed the whole
// cylinder made bigger, though only that part moves out when committed.
void GuiPhase1::curvedPartPreviewIsWhatPushPullMakes() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  auto disc = m.createCircle(geom::SketchPlane::ground(), 1500);
  QVERIFY(disc && m.extrude(*disc, 3000));
  f.vp->syncNow();
  // A line up the side: the side in two parts (with the seam).
  const double a = 4.0;
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500 * std::cos(a), 1500 * std::sin(a), 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1500 * std::cos(a), 1500 * std::sin(a), 3000)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  f.vp->syncNow();
  const double t = 5.0;  // on the part from the line round to the seam
  const gp_Pnt on(1500 * std::cos(t), 1500 * std::sin(t), 1500);
  const gp_Pnt out(1900 * std::cos(t), 1900 * std::sin(t), 1500);
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(on));
  move(f.vp, f.vp->toWidget(out));
  // While moving: the face alone (instant); at rest: the whole solid.
  QCOMPARE(f.vp->previewShape().ShapeType(), TopAbs_FACE);
  QTest::qWait(400);
  // Waited for, not timed: beside other tests the rest takes longer than 400 ms (docs/lanes/guisplit1.md).
  QTRY_VERIFY(!f.vp->previewShape().IsNull() && f.vp->previewShape().ShapeType() != TopAbs_FACE);
  const TopoDS_Shape preview = f.vp->previewShape();
  const double shown = geom::volume(preview);
  // Committed there: the same shape as shown (before, the preview was the
  // whole side pulled out: far more volume).
  click(f.vp, f.vp->toWidget(out));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const double made = geom::volume(m.document().worldShape(m.document().objects().front()));
  QVERIFY2(made > M_PI * 1500 * 1500 * 3000 * 1.01, qPrintable(QString::number(made)));  // it did grow
  QVERIFY2(std::abs(made - shown) < 1e-3 * made, qPrintable(QStringLiteral("%1 vs %2").arg(made).arg(shown)));
}

void GuiPhase1::followFromTheContextMenu() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId beam = f.box(0, 0, 2000, 200, 300);
  const doc::ObjectId bracket = f.box(500, 300, 100, 100, 100);
  f.vp->syncNow();
  // The host picked first, then what follows it.
  f.window.setSelection({beam, bracket});
  QMenu* menu = f.window.buildContextMenu(f.vp->toWidget(gp_Pnt(1000, 0, 300)));
  auto* follow = menu->findChild<QAction*>(QStringLiteral("followFirstAction"));
  QVERIFY(follow);
  follow->trigger();
  delete menu;
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.followState(bracket), doc::Modeler::FollowState::Active);
  QVERIFY(m.move({beam}, gp_Vec(0, 0, 400)));
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(*m.document().find(bracket)));
  QVERIFY(std::abs(b.CornerMin().Z() - 400) < 1e-6);
  // The properties say so.
  f.window.setSelection({bracket});
  QTest::qWait(50);
  auto* label = f.window.findChild<QLabel*>(QStringLiteral("followLabel"));
  QVERIFY(label);
  QVERIFY(label->text().contains(QString::fromStdString(m.document().find(beam)->name)));
  // And stopped from the menu again (right-clicked off the model: the
  // selection stays).
  menu = f.window.buildContextMenu(QPoint(5, 5));
  auto* stop = menu->findChild<QAction*>(QStringLiteral("stopFollowingAction"));
  QVERIFY(stop);
  stop->trigger();
  delete menu;
  QCOMPARE(m.followState(bracket), doc::Modeler::FollowState::None);
}

void GuiPhase1::arcAndLinesCloseIntoFace() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  doc::Modeler& m = f.window.modeler();
  // An open semicircle (Ctrl = arc only) bulging to -Y...
  f.window.activateTool(MainWindow::ToolId::Arc);
  QTest::keyClick(f.vp, Qt::Key_Control);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1200, 0, 0)));
  type(f.vp, QStringLiteral("2000"));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, -990, 0)));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QCOMPARE(m.document().objects().front().kind(), doc::ObjectKind::Curve);

  // ...closed by three lines back to the arc's start: becomes one face.
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 1200, 0)));
  type(f.vp, QStringLiteral("2000"));
  move(f.vp, f.vp->toWidget(gp_Pnt(800, 2000, 0)));
  type(f.vp, QStringLiteral("2000"));
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::Object& face = m.document().objects().front();
  QCOMPARE(face.kind(), doc::ObjectKind::Face);
  const double a = geom::area(m.document().worldShape(face));
  QVERIFY2(std::abs(a - (2000.0 * 2000 + M_PI * 1000 * 1000 / 2)) < 1.0, qPrintable(QString::number(a)));
  // F-08: the closing line and the face are one undo step.
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QCOMPARE(m.document().objects().front().kind(), doc::ObjectKind::Curve);
}

void GuiPhase1::sectionPlaneCutsView() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 2000, 2000, 2000);
  QTest::qWait(30);
  const QPoint top = f.vp->toWidget(gp_Pnt(1000, 1000, 2000));
  auto hit = f.vp->faceAt(top);
  QVERIFY(hit && std::abs(hit->first.Z() - 2000) < 1.0);

  // Cut away everything above 1 m: picking now reaches inside the box.
  doc::SectionPlane plane;
  plane.origin = {0, 0, 1000};
  plane.normal = {0, 0, 1};
  m.setSection(plane);
  QTest::qWait(50);
  f.vp->syncNow();
  QVERIFY(!f.vp->sectionMarkerShape().IsNull());
  m.setSectionPlanesVisible(false);
  f.vp->syncNow();
  QVERIFY(f.vp->sectionMarkerShape().IsNull());
  QVERIFY(m.sectionVisible());
  m.setSectionPlanesVisible(true);
  f.vp->syncNow();
  QVERIFY(!f.vp->sectionMarkerShape().IsNull());
  f.vp->redraw();
  if (qEnvironmentVariableIsSet("SBR_SCREENSHOT_DIR")) {
    f.vp->dumpImage(QDir(qEnvironmentVariable("SBR_SCREENSHOT_DIR")).filePath(QStringLiteral("section.png")));
  }
  hit = f.vp->faceAt(top);
  QVERIFY2(!hit || hit->first.Z() < 1000.0 + 1.0, hit ? qPrintable(QString::number(hit->first.Z())) : "");

  m.setSection(std::nullopt);
  QTest::qWait(50);
  hit = f.vp->faceAt(top);
  QVERIFY(hit && std::abs(hit->first.Z() - 2000) < 1.0);
}

void GuiPhase1::sectionToolAndTagsPanel() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 2000, 2000, 2000);
  QVERIFY(m.createDimension(gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Vec(0, -500, 0)).ok());
  QTest::qWait(30);

  // Section tool: click the top face, cut 800 below it.
  f.window.activateTool(MainWindow::ToolId::Section);
  QCOMPARE(f.vp->cursor().shape(), Qt::BitmapCursor);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 1000, 2000)));
  QCOMPARE(f.vp->previewShape().ShapeType(), TopAbs_FACE);
  type(f.vp, QStringLiteral("800"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().settings().sections.size(), std::size_t(1));
  const auto& plane = m.document().settings().sections.front();
  QVERIFY(std::abs(plane.origin[2] - 1200) < 1e-6);
  QVERIFY(std::abs(plane.normal[2] - 1) < 1e-9);
  QVERIFY(m.sectionVisible());
  QVERIFY(f.window.isWindowModified());

  // Tags panel lists Default and Annotations; unticking hides the dimension.
  QTest::qWait(30);
  QListWidget* tags = f.window.tagList();
  QCOMPARE(tags->count(), 2);
  QListWidgetItem* annotations = nullptr;
  for (int i = 0; i < tags->count(); ++i) {
    if (tags->item(i)->data(Qt::UserRole).toString() == QStringLiteral("Annotations")) annotations = tags->item(i);
  }
  QVERIFY(annotations);
  annotations->setCheckState(Qt::Unchecked);
  QTest::qWait(30);
  QVERIFY(m.document().settings().hiddenTags.count("Annotations"));
  QVERIFY(m.document().isVisible(box));

  // Saved and reopened with the section and hidden tag.
  const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_section_test.sbr"));
  QVERIFY(f.window.saveFile(path));
  doc::Modeler loaded;
  QVERIFY(loaded.load(path.toStdString()).ok());
  QCOMPARE(loaded.document().settings().sections.size(), std::size_t(1));
  QVERIFY(loaded.document().settings().hiddenTags.count("Annotations"));
  QFile::remove(path);
}

void GuiPhase1::pushPullCylinderSide() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  auto c = m.createCircle(geom::SketchPlane::ground(), 500);
  QVERIFY(m.extrude(*c, 1000).ok());
  QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, -500, 500)));  // the side, facing the camera
  move(f.vp, f.vp->toWidget(gp_Pnt(0, -560, 500)));
  type(f.vp, QStringLiteral("100"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const auto* circle = std::get_if<doc::CircleProfile>(&m.document().find(*c)->recipe.base);
  QVERIFY(circle);
  QVERIFY2(std::abs(circle->radius - 600) < 1e-6, qPrintable(QString::number(circle->radius)));
}

void GuiPhase1::lineAcrossRectangleSplitsProfile() {
  Fixture f;
  QVERIFY(f.setUp(1000, 500));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(m.createRectangle(geom::SketchPlane::ground(), 2000, 1000).ok());
  QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::Line);
  // From the midpoint of the front edge to the midpoint of the back edge.
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 1000, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  for (const doc::Object& o : m.document().objects()) {
    QCOMPARE(o.kind(), doc::ObjectKind::Face);
    QVERIFY(std::abs(geom::area(m.document().worldShape(o)) - 1000.0 * 1000) < 1.0);
  }
  // The right half can be pushed up on its own.
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 500, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(1500, 500, 300)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  int solids = 0;
  for (const doc::Object& o : m.document().objects()) solids += o.kind() == doc::ObjectKind::Solid;
  QCOMPARE(solids, 1);
}

namespace {
void orbitBy(Viewport* vp, const QPoint& from, const QPoint& delta) {
  send(vp, QEvent::MouseButtonPress, from, Qt::MiddleButton, Qt::MiddleButton);
  for (int i = 1; i <= 5; ++i) send(vp, QEvent::MouseMove, from + delta * i / 5, Qt::NoButton, Qt::MiddleButton);
  send(vp, QEvent::MouseButtonRelease, from + delta, Qt::MiddleButton, Qt::NoButton);
  QTest::qWait(20);
}
}  // namespace

// Spec 07 Gate 2: AC-05, AC-11, AC-14, AC-15, AC-16 and failure wording (§10).
void GuiPhase1::gate2InputConsistency() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  doc::Modeler& m = f.window.modeler();

  // AC-15: orbit in the middle of drawing a rectangle; the first corner and
  // the typed size still apply.
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  orbitBy(f.vp, f.vp->rect().center(), QPoint(60, 20));
  move(f.vp, f.vp->toWidget(gp_Pnt(800, 600, 0)));
  type(f.vp, QStringLiteral("2000,1000"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const Bnd_Box rb = geom::exactBounds(m.document().worldShape(m.document().objects().front()));
  QVERIFY(std::abs(rb.CornerMin().X()) < 1e-6 && std::abs(rb.CornerMax().X() - 2000) < 1e-6);
  QVERIFY(std::abs(rb.CornerMax().Y() - 1000) < 1e-6);
  QVERIFY(m.undo());

  // AC-11: an X lock survives orbiting; the typed length goes along X.
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  QTest::keyClick(f.vp, Qt::Key_Right);
  orbitBy(f.vp, f.vp->rect().center(), QPoint(-50, 30));
  move(f.vp, f.vp->toWidget(gp_Pnt(700, 400, 0)));
  type(f.vp, QStringLiteral("1500"));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const Bnd_Box lb = geom::exactBounds(m.document().worldShape(m.document().objects().front()));
  QVERIFY2(std::abs(lb.CornerMax().X() - 1500) < 1e-6 && std::abs(lb.CornerMax().Y()) < 1e-6,
           qPrintable(QStringLiteral("%1 %2").arg(lb.CornerMax().X()).arg(lb.CornerMax().Y())));

  // AC-05: while drawing lines, the open ends of the loose line are marked.
  QTest::qWait(30);
  QCOMPARE(f.vp->openEndCount(), 2);
  f.window.activateTool(MainWindow::ToolId::Select);
  QTest::qWait(30);
  QCOMPARE(f.vp->openEndCount(), 0);
  QVERIFY(m.undo());

  // AC-14: Esc goes back one stage (arc bulge -> end point), then cancels;
  // nothing is recorded in the history.
  const std::size_t steps = m.history().undoCount();
  f.window.activateTool(MainWindow::ToolId::Arc);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 300, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);  // back to choosing the end point
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));
  type(f.vp, QStringLiteral("400"));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const Bnd_Box ab = geom::exactBounds(m.document().worldShape(m.document().objects().front()));
  // The end point was picked again (free click on the ground: pixel accuracy).
  QVERIFY2(std::abs(ab.CornerMax().X() - 2000) < 20.0, qPrintable(QString::number(ab.CornerMax().X())));
  QVERIFY(m.undo());
  QCOMPARE(m.history().undoCount(), steps);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QCOMPARE(m.history().undoCount(), steps);
  QVERIFY(m.document().objects().empty());

  // AC-16: GUI rectangle + push/pull 3000 equals the API's create_box.
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(800, 600, 0)));
  type(f.vp, QStringLiteral("1200,900"));
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(gp_Pnt(600, 450, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(600, 450, 500)));
  type(f.vp, QStringLiteral("3000"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const TopoDS_Shape gui = m.document().worldShape(m.document().objects().front());
  doc::Modeler other;
  api::CommandApi api(other);
  const auto r = QJsonDocument::fromJson(QByteArray::fromStdString(api.execute(
      R"({"command": "create_box", "args": {"origin": [0,0,0], "width": 1200, "depth": 900, "height": 3000}})")));
  QVERIFY(r.object().value("ok").toBool());
  const TopoDS_Shape apiShape = other.document().worldShape(other.document().objects().front());
  QVERIFY(std::abs(geom::volume(gui) - geom::volume(apiShape)) < 1e-6);
  QVERIFY(geom::exactBounds(gui).CornerMax().Distance(geom::exactBounds(apiShape).CornerMax()) < 1e-6);
  QCOMPARE(QString::fromStdString(doc::describe(m.document().objects().front().recipe)),
           QString::fromStdString(doc::describe(other.document().objects().front().recipe)));

  // §10: failures say why, that the model is unchanged, in Japanese.
  f.window.reportError(QStringLiteral("Distance must be non-zero"));
  QVERIFY(f.window.lastError().contains(QStringLiteral("距離が 0")));
  QVERIFY(f.window.lastError().contains(QStringLiteral("モデルは変更されていません")));
}

void GuiPhase1::boxSelectionWindowAndCrossing() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  const doc::ObjectId a = f.box(0, 0, 500, 500, 500);
  const doc::ObjectId b = f.box(1500, 0, 500, 500, 500);
  f.window.activateTool(MainWindow::ToolId::Select);
  QTest::qWait(30);
  auto drag = [&](const QPoint& from, const QPoint& to) {
    send(f.vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 4; ++i) send(f.vp, QEvent::MouseMove, from + (to - from) * i / 4, Qt::NoButton, Qt::LeftButton);
    send(f.vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    QTest::qWait(20);
  };
  // Footprints on screen.
  QRect ra, rb;
  for (int i = 0; i < 8; ++i) {
    ra = ra.united(QRect(f.vp->toWidget(gp_Pnt(i & 1 ? 500 : 0, i & 2 ? 500 : 0, i & 4 ? 500 : 0)), QSize(1, 1)));
    rb = rb.united(QRect(f.vp->toWidget(gp_Pnt(i & 1 ? 2000 : 1500, i & 2 ? 500 : 0, i & 4 ? 500 : 0)), QSize(1, 1)));
  }
  const int top = std::min(ra.top(), rb.top()) - 20;
  const int bottom = std::max(ra.bottom(), rb.bottom()) + 20;
  // Left to right around A only: window selection, A fully inside.
  drag(QPoint(ra.left() - 20, top), QPoint(ra.right() + 5, bottom));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{a});
  // Left to right covering half of B: B is not fully inside -> not B as a
  // whole; only its faces / edges that are (its left side).
  drag(QPoint(rb.left() - 5, top), QPoint(rb.center().x(), bottom));
  QVERIFY(!f.window.elementSelection().empty());
  QCOMPARE(f.window.selectionTargets().size(), std::size_t(1));
  QVERIFY(!f.window.selectionTargets().front().whole);
  // Right to left over half of B: crossing selects B.
  drag(QPoint(rb.center().x(), bottom), QPoint(rb.left() - 5, top));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{b});
  // A plain click on empty space clears the selection.
  click(f.vp, QPoint(5, 5));
  QVERIFY(f.window.selection().empty());
}

// Spec 07 §9.2 / AC-20 in the app: the AI proposes, the user decides.
void GuiPhase1::aiProposalApplyAndReject() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  doc::Modeler& m = f.window.modeler();
  AiBridge* bridge = f.window.aiBridge();
  const std::string proposal =
      R"({"command": "propose", "args": {"description": "柱 2 本", "commands": [
         {"command": "create_box", "args": {"origin": [0, 0, 0], "width": 400, "depth": 400, "height": 3000}},
         {"command": "create_box", "args": {"origin": [3000, 0, 0], "width": 400, "depth": 400, "height": 3000}}]}})";
  auto call = [&](const std::string& r) { return QJsonDocument::fromJson(QByteArray::fromStdString(bridge->execute(r))).object(); };

  QJsonObject r = call(proposal);
  QVERIFY2(r.value("ok").toBool(), qPrintable(QJsonDocument(r).toJson()));
  QVERIFY(f.window.hasPendingProposal());
  QVERIFY(f.vp->hasProposalGhost());
  QVERIFY(m.document().objects().empty());  // nothing changed yet
  QCOMPARE(r.value("result").toObject().value("added").toInt(), 2);
  f.window.findChild<QPushButton*>(QStringLiteral("proposalReject"))->click();
  QVERIFY(!f.vp->hasProposalGhost());
  QVERIFY(m.document().objects().empty());
  QCOMPARE(call(R"({"command": "proposal_status"})").value("result").toObject().value("state").toString(),
           QStringLiteral("rejected"));

  call(proposal);
  f.window.findChild<QPushButton*>(QStringLiteral("proposalApply"))->click();
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  QCOMPARE(call(R"({"command": "proposal_status"})").value("result").toObject().value("state").toString(),
           QStringLiteral("applied"));
  QVERIFY(m.undo());  // one undo step
  QVERIFY(m.document().objects().empty());

  // The user edits while a proposal waits: it is withdrawn.
  call(proposal);
  QVERIFY(f.window.hasPendingProposal());
  QVERIFY(m.createRectangle(geom::SketchPlane::ground(), 100, 100).ok());
  QTest::qWait(30);
  QVERIFY(!f.window.hasPendingProposal());
  QVERIFY(!f.vp->hasProposalGhost());

  // A proposal that deletes something says so (and shows it in red).
  QVERIFY(f.window.hasPendingProposal() == false);
  const std::string victim = m.document().objects().front().id;
  r = call(std::string(R"({"command": "propose", "args": {"commands": [{"command": "delete", "args": {"ids": [")") + victim + R"("]}}]}})");
  QVERIFY2(r.value("ok").toBool(), qPrintable(QJsonDocument(r).toJson()));
  QCOMPARE(r.value("result").toObject().value("removed").toInt(), 1);
  f.window.findChild<QPushButton*>(QStringLiteral("proposalReject"))->click();
  QVERIFY(m.document().find(victim));

  // A proposal that cannot be applied is refused up front.
  r = call(R"({"command": "propose", "args": {"commands": [{"command": "extrude", "args": {"id": "nope", "distance": 1}}]}})");
  QVERIFY(!r.value("ok").toBool());
  QVERIFY(!f.window.hasPendingProposal());
}

// AC-22: double-click a component, push/pull inside, Esc: every copy follows.
void GuiPhase1::componentEditInPlace() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  auto component = m.makeComponent({box}, "Block");
  QVERIFY(component.ok());
  gp_Trsf step;
  step.SetTranslation(gp_Vec(2500, 0, 0));
  QVERIFY(m.copy({*component}, step, 1).ok());
  QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::Select);
  doubleClick(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  QTest::qWait(30);
  const doc::ObjectId group = m.activeGroup();
  QVERIFY(!group.empty());
  QVERIFY(m.componentEditGroup(group).has_value());
  QVERIFY(f.vp->hasEditBox());  // dotted box: working inside

  // Push the top face up by 500 inside the component.
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1300)));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));

  // Esc twice: back to the select tool's context, then leave the component.
  f.window.activateTool(MainWindow::ToolId::Select);
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(30);
  QVERIFY(m.activeGroup().empty());
  QVERIFY(!f.vp->hasEditBox());
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*component});
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  for (const doc::Object& o : m.document().objects()) {
    QVERIFY(std::abs(geom::exactBounds(m.document().worldShape(o)).CornerMax().Z() - 1500) < 1e-6);
  }
  // Leaving, the push/pull and entering are one undo step each.
  QVERIFY(m.undo());
  QVERIFY(m.undo());
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  for (const doc::Object& o : m.document().objects()) {
    QVERIFY(std::abs(geom::exactBounds(m.document().worldShape(o)).CornerMax().Z() - 1000) < 1e-6);
  }
}

void GuiPhase1::followMeAroundTopFace() {
  Fixture f;
  QVERIFY(f.setUp(1000, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 2000, 1000, 500);
  // A 100 x 100 cornice profile standing on the box's corner.
  auto profile = m.createRectangle(geom::SketchPlane::fromNormal(gp_Pnt(0, 0, 500), gp::DX()), 100, 100);
  QVERIFY(profile.ok());
  QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::FollowMe);
  QCOMPARE(f.vp->cursor().shape(), Qt::BitmapCursor);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 50, 550)));       // the profile
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 500, 500)));    // around the top face
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(!m.document().find(*profile));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  const doc::Object& ring = m.document().objects().back();
  QVERIFY(ring.id != box);
  QVERIFY(geom::validateShape(m.document().worldShape(ring), true).valid);
  QVERIFY(m.undo());
  QVERIFY(m.document().find(*profile));
}

// Request T3 / FM-01: edges of two separate lines selected first, then the
// Follow Me tool, then one click on the profile: swept along both.
void GuiPhase1::followMeAlongSelectedEdges() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  doc::Modeler& m = f.window.modeler();
  auto a = m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0)});
  auto b = m.createPolyline({gp_Pnt(2000, 0, 0), gp_Pnt(2000, 2000, 0)});
  auto profile = m.createRectangle(geom::SketchPlane::fromNormal(gp_Pnt(0, -100, 0), gp::DX()), 200, 200);
  QVERIFY(a.ok() && b.ok() && profile.ok());
  f.vp->syncNow();
  std::vector<ElementRef> path;
  for (const doc::ObjectId& id : {*b, *a}) {
    for (const ElementRef& e : f.vp->allElements(id)) {
      if (e.type == TopAbs_EDGE) path.push_back(e);
    }
  }
  f.window.setElementSelection(path);
  f.window.activateTool(MainWindow::ToolId::FollowMe);
  QVERIFY2(f.window.statusText().contains(QStringLiteral("2 本")), qPrintable(f.window.statusText()));
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 100)));  // the profile
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(!m.document().find(*profile));
  QCOMPARE(m.history().undoCount(), steps + 1);
  const doc::Object& swept = m.document().objects().back();
  QCOMPARE(swept.kind(), doc::ObjectKind::Solid);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(swept)) - 200.0 * 200 * 4000) < 0.02 * 200.0 * 200 * 4000);
}

void GuiPhase1::wallToolAndArchitectureMenus() {
  Fixture f;
  QVERIFY(f.setUp(2000, 1500));
  doc::Modeler& m = f.window.modeler();
  f.window.wallTool().setSettings({200.0, 3000.0, 0});
  f.window.activateTool(MainWindow::ToolId::Wall);
  // Start, show the direction, type the length.
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(2500, 0, 0)));
  type(f.vp, QStringLiteral("4000"));
  // A wrong point, taken back with Esc.
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 2000, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(20);
  QCOMPARE(m.document().objects().size(), std::size_t(0));
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 3000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));  // back at the start: closes the run
  std::vector<doc::ObjectId> walls;
  double volume = 0;
  for (const doc::Object& o : m.document().objects()) {
    const auto k = o.attributes.find("kind");
    if (k != o.attributes.end() && k->second == "wall") {
      walls.push_back(o.id);
      volume += geom::volume(m.document().worldShape(o));
    }
  }
  QCOMPARE(walls.size(), std::size_t(4));
  // Ring 4200 x 3200 outside, 3800 x 2800 inside, 3 m high (clicked
  // points are within a pixel).
  QVERIFY2(std::abs(volume - 2.8e6 * 3000) < 0.005 * 2.8e6 * 3000, qPrintable(QString::number(volume)));
  // docs/177: the wall tool mitres the corners from the start (in the same undo step).
  QVERIFY(f.window.wallTool().settings().mitre);
  for (const doc::ObjectId& id : walls)
    QVERIFY2(m.document().find(id)->attributes.count("corner_mitre_made"), id.c_str());
  QVERIFY(!m.mitreNewWalls());  // only while the tool makes them
  // docs/180: the mark in the wall's properties; unticked, that wall's corners are square again.
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({walls.front()});
  QTest::qWait(30);
  {
    auto* mark = f.window.findChild<QCheckBox*>(QStringLiteral("wallMitre"));
    QVERIFY(mark && mark->isChecked());
    const std::size_t before = m.history().undoCount();
    mark->click();
    QTest::qWait(30);
    QCOMPARE(m.history().undoCount(), before + 1);
    QVERIFY(!m.document().find(walls.front())->attributes.count("corner_mitre"));
    QVERIFY(!m.document().find(walls.front())->attributes.count("corner_mitre_made"));
    QVERIFY2(f.window.statusText().contains(QStringLiteral("外しました")), qPrintable(f.window.statusText()));
    QVERIFY(m.undo());
    QVERIFY(m.document().find(walls.front())->attributes.count("corner_mitre_made"));
  }

  // Two windows into the first wall (along X; its largest vertical face).
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({walls.front()});
  QVERIFY(f.window.placeOpeningsOnSelection(2, 900, 1200, 900));
  const doc::ObjectId host = f.window.selection().front();
  auto openings = m.openings(host);
  QVERIFY(openings && openings->size() == 2);
  QTest::qWait(30);
  QVERIFY(f.window.findChild<QWidget*>(QStringLiteral("opening2")));  // editable in the panel
  QVERIFY2(f.window.resizeOpening(host, 1, 1000, 1300), qPrintable(f.window.lastError()));
  openings = m.openings(host);
  QVERIFY(std::abs(openings->at(0).width - 1000) < 1e-6 && std::abs(openings->at(0).height - 1300) < 1e-6);
  QVERIFY(std::abs(openings->at(1).width - 900) < 1e-6);

  // Levels for everything (nothing selected), bad text refused.
  f.window.setSelection({});
  QVERIFY(!f.window.assignLevelsFromText(QStringLiteral("1F")));
  QVERIFY(f.window.assignLevelsFromText(QStringLiteral("1F=0, 2F=3m")));
  QCOMPARE(QString::fromStdString(m.document().find(host)->attributes.at("level")), QStringLiteral("1F"));

  // Align a slab below the walls' base to it.
  auto slab = m.createSlab({gp_Pnt(0, 0, 0), gp_Pnt(4000, 0, 0), gp_Pnt(4000, 3000, 0), gp_Pnt(0, 3000, 0)}, -500, 200);
  QVERIFY(slab);
  f.window.setSelection({host, *slab});
  QVERIFY(f.window.alignSelection(2, -1));
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(*m.document().find(*slab)));
  double x0, y0, z0, x1, y1, z1;
  b.Get(x0, y0, z0, x1, y1, z1);
  QVERIFY2(std::abs(z0) < 1e-6, qPrintable(QString::number(z0)));
  // Undo takes the align back as one step.
  m.undo();
  geom::exactBounds(m.document().worldShape(*m.document().find(*slab))).Get(x0, y0, z0, x1, y1, z1);
  QVERIFY(std::abs(z0 + 700) < 1e-6);
  // docs/159: the menu mitres the corners of all walls (nothing picked), and takes the mitres off again.
  {
    const auto room = m.createWalls({gp_Pnt(20000, 0, 0), gp_Pnt(26000, 0, 0), gp_Pnt(26000, 4000, 0), gp_Pnt(20000, 4000, 0), gp_Pnt(20000, 0, 0)}, 200, 3000);
    QVERIFY(room && room->size() == 4);
    const double square = geom::volume(m.document().find(room->front())->shape);
    f.window.setSelection({});
    auto* on = f.window.findChild<QAction*>(QStringLiteral("mitreWallCornersAction"));
    auto* off = f.window.findChild<QAction*>(QStringLiteral("squareWallCornersAction"));
    QVERIFY(on && off);
    const std::size_t steps = m.history().undoCount();
    const QString errorBefore = f.window.lastError();  // (an error shown on purpose earlier in this test)
    on->trigger();
    QCOMPARE(f.window.lastError(), errorBefore);
    QCOMPARE(m.history().undoCount(), steps + 1);
    QVERIFY2(f.window.statusText().contains(QStringLiteral("留め")), qPrintable(f.window.statusText()));
    const double mitred = geom::volume(m.document().find(room->front())->shape);
    QVERIFY2(std::abs(mitred - (6200.0 + 5800.0) / 2 * 200 * 3000) < 1.0, qPrintable(QString::number(mitred)));
    off->trigger();
    QVERIFY(std::abs(geom::volume(m.document().find(room->front())->shape) - square) < 1.0);
    QCOMPARE(m.history().undoCount(), steps + 2);
  }
}

// docs/188: the way a door opens chosen in plan by pointing beside it (the owner's SketchUp
// extension's way): the symbol drawn as it would be, a click keeps it.
// docs/189: a fitting chosen beside the opening button, a click on a wall in plan puts the opening
// and the door in, the mouse shows the way it opens, a second click keeps it: one undo step.
void GuiPhase1::fittingPlacedWithItsWayInPlan() {
  Fixture f;
  QVERIFY(f.setUp(2000, 1000));
  auto& m = f.window.modeler();
  const auto wall = m.createWalls({{0, 0, 0}, {5000, 0, 0}}, 200, 3000);
  QVERIFY(wall);
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setWorkOffset(0);
  auto* list = f.window.findChild<QComboBox*>(QStringLiteral("architectureOpeningFitting"));
  QVERIFY(list);
  const int door = list->findText(QStringLiteral("片開きドア 800×2000"));
  QVERIFY(door > 0);
  list->setCurrentIndex(door);
  emit list->activated(door);
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("architectureDoorSwingAction")));
  QCOMPARE(f.window.openingTool().settings().width, 800.0);
  f.vp->syncNow();
  QTest::qWait(50);
  const auto steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(2500, 0, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.openings(wall->front())->size(), std::size_t(1));
  QVERIFY(f.window.openingTool().choosingWay());
  // The mouse beside it (+y side, +x half): the way drawn; a click keeps it, in the same step.
  move(f.vp, f.vp->toWidget(gp_Pnt(2700, 700, 1000)));
  QVERIFY(!f.vp->previewShape().IsNull());
  QVERIFY2(f.window.statusText().contains(QStringLiteral("クリック")), qPrintable(f.window.statusText()));
  click(f.vp, f.vp->toWidget(gp_Pnt(2700, 700, 1000)));
  QVERIFY(!f.window.openingTool().choosingWay());
  QCOMPARE(m.history().undoCount(), steps + 1);
  const auto list2 = m.openings(wall->front());
  QVERIFY(list2 && list2->size() == 1);
  QCOMPARE(list2->front().width, 800.0);
  const nlohmann::json fit = nlohmann::json::parse(m.document().find(wall->front())->attributes.at("opening_fittings")).begin().value();
  QCOMPARE(fit.value("type", std::string()), std::string("swing_single"));
  const std::string side = fit.value("swing", std::string());
  // The next door the other side: opens the other way.
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  QVERIFY(f.window.openingTool().choosingWay());
  click(f.vp, f.vp->toWidget(gp_Pnt(1100, -700, 1000)));
  QCOMPARE(m.history().undoCount(), steps + 2);
  bool other = false;
  const nlohmann::json all = nlohmann::json::parse(m.document().find(wall->front())->attributes.at("opening_fittings"));
  for (const auto& [id, value] : all.items())
    other = other || value.value("swing", std::string()) != side;
  QVERIFY(other);
  // One undo: that door and its opening gone together.
  QVERIFY(m.undo());
  QCOMPARE(m.openings(wall->front())->size(), std::size_t(1));

  // Registered types appear in the same picker and use the current opening size.
  const QString typeName = QStringLiteral("試験用片開き");
  QVERIFY(m.defineFittingType(typeName.toStdString(), R"({"type":"swing_single","frame":45})"));
  const int registered = list->findData(typeName);
  QVERIFY(registered > door);
  list->setCurrentIndex(registered);
  emit list->activated(registered);
  QVERIFY(m.defineFittingType(typeName.toStdString(), R"({"type":"swing_single","frame":48})"));
  const auto registeredSteps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  QVERIFY(f.window.openingTool().choosingWay());
  click(f.vp, f.vp->toWidget(gp_Pnt(1100, -700, 1000)));
  const auto openings = m.openings(wall->front());
  QVERIFY(openings && openings->size() == 2);
  const auto& added = openings->back();
  QCOMPARE(added.width, 800.0);
  const auto readFitting = [&] {
    return nlohmann::json::parse(m.document().find(wall->front())->attributes.at("opening_fittings")).at(added.id);
  };
  QCOMPARE(readFitting().value("type_name", std::string()), typeName.toStdString());
  QCOMPARE(readFitting().value("frame", 0.0), 48.0);
  QCOMPARE(m.history().undoCount(), registeredSteps + 1);
  QVERIFY(m.defineFittingType(typeName.toStdString(), R"({"type":"swing_single","frame":50})"));
  QCOMPARE(readFitting().value("frame", 0.0), 50.0);
  QVERIFY(m.removeFittingType(typeName.toStdString()));
  QCOMPARE(list->findData(typeName), -1);
  QCOMPARE(list->currentIndex(), 0);
  QVERIFY(m.undo());
  QVERIFY(list->findData(typeName) > door);

  // Reselecting a type with opening dimensions loads all three placement values.
  QVERIFY(m.defineFittingType(typeName.toStdString(), R"({"type":"swing_single","frame":50})",
                             {}, 0, doc::Modeler::FittingOpeningSize{650, 1500, 250}));
  const int sized = list->findData(typeName);
  list->setCurrentIndex(sized);
  emit list->activated(sized);
  QCOMPARE(f.window.openingTool().settings().width, 650.0);
  QCOMPARE(f.window.openingTool().settings().height, 1500.0);
  QCOMPARE(f.window.openingTool().settings().sill, 250.0);
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 0, 0)));
  QVERIFY(f.window.openingTool().choosingWay());
  click(f.vp, f.vp->toWidget(gp_Pnt(4200, 700, 1000)));
  const auto placed = m.openings(wall->front());
  QVERIFY(placed && placed->size() == 3);
  QCOMPARE(placed->back().width, 650.0);
  QCOMPARE(placed->back().height, 1500.0);
  QCOMPARE(placed->back().sill, 250.0);
}

void GuiPhase1::fittingPlacedWithItsWayOnWallFace_data() {
  QTest::addColumn<bool>("elevation");
  QTest::newRow("iso") << false;
  QTest::newRow("front-elevation") << true;
}

void GuiPhase1::fittingPlacedWithItsWayOnWallFace() {
  QFETCH(bool, elevation);
  Fixture f;
  QVERIFY(f.setUp(2500, 1000));
  auto& modeler = f.window.modeler();
  const auto walls = modeler.createWalls({{0, 0, 0}, {5000, 0, 0}}, 200, 3000);
  QVERIFY(walls && walls->size() == 1);
  const auto wall = walls->front();

  if (elevation) f.vp->lockView(Viewport::StandardView::Front);
  else f.vp->setStandardView(Viewport::StandardView::Iso);
  f.vp->syncNow();
  f.vp->fitAll();
  QTest::qWait(30);

  OpeningTool::Settings settings{800, 2000, 0};
  settings.fitting = R"({"type":"swing_single","frame":45})";
  QVERIFY(modeler.defineFittingType("SD-1", settings.fitting));
  settings.fitting = R"({"type":"swing_single","frame":45,"type_name":"SD-1"})";
  f.window.openingTool().setSettings(settings);
  f.window.activateTool(MainWindow::ToolId::Opening);

  std::string shownId;
  auto choose = [&](const gp_Pnt& pt, const QString& label) {
    bool sawMenu = false, selected = false;
    QTimer::singleShot(0, &f.window, [&] {
      auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
      if (!menu || menu->objectName() != QStringLiteral("openingWayMenu")) return;
      sawMenu = true;
      const auto openings = modeler.openings(wall);
      if (openings && !openings->empty()) shownId = openings->back().id;
      for (QAction* action : menu->actions()) {
        if (!label.isEmpty() && action->text() == label) {
          menu->setActiveAction(action);
          QTest::keyClick(menu, Qt::Key_Return);
          selected = true;
          return;
        }
      }
      QTest::keyClick(menu, Qt::Key_Escape);
    });
    click(f.vp, f.vp->toWidget(pt));
    return sawMenu && (label.isEmpty() || selected);
  };

  const auto undoSteps = modeler.history().undoCount();
  QVERIFY2(choose(gp_Pnt(2500, 0, 1350), QStringLiteral("右吊元・外開き")), qPrintable(f.window.lastError()));
  QVERIFY(!f.window.openingTool().choosingWay());
  QCOMPARE(modeler.history().undoCount(), undoSteps + 1);
  const auto placed = modeler.openings(wall);
  QVERIFY(placed && placed->size() == 1);
  QCOMPARE(placed->front().id, shownId);
  auto fitting = [&](const std::string& id) {
    return nlohmann::json::parse(modeler.document().find(wall)->attributes.at("opening_fittings")).at(id);
  };
  QCOMPARE(fitting(shownId).at("hinge").get<std::string>(), std::string("right"));
  QCOMPARE(fitting(shownId).at("swing").get<std::string>(), std::string("out"));
  QCOMPARE(fitting(shownId).at("type_name").get<std::string>(), std::string("SD-1"));
  QCOMPARE(fitting(shownId).at("frame").get<double>(), 45.0);
  const auto firstId = shownId;
  QVERIFY(modeler.undo());
  QVERIFY(modeler.openings(wall)->empty());
  QVERIFY(modeler.redo());
  QCOMPARE(fitting(firstId).at("swing").get<std::string>(), std::string("out"));

  // Escape accepts the current way and leaves that second opening as one undo step.
  f.vp->syncNow();
  QVERIFY2(choose(gp_Pnt(3900, 0, 1350), {}), qPrintable(f.window.lastError()));
  QVERIFY(!f.window.openingTool().choosingWay());
  QCOMPARE(modeler.history().undoCount(), undoSteps + 2);
  QCOMPARE(modeler.openings(wall)->size(), std::size_t(2));
  QVERIFY(shownId != firstId);
  QCOMPARE(fitting(shownId).at("swing").get<std::string>(), std::string("out"));
  QVERIFY(modeler.undo());
  QCOMPARE(modeler.openings(wall)->size(), std::size_t(1));
}

void GuiPhase1::doorSwingToolPicksInPlan() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();
  const auto wall = m.createWalls({gp_Pnt(0, 0, 0), gp_Pnt(4000, 0, 0)}, 200, 2700);
  QVERIFY(wall && wall->size() == 1);
  const doc::ObjectId host = wall->front();
  f.window.setSelection({host});
  QVERIFY(f.window.placeOpeningsOnSelection(1, 900, 2000, 0));
  QVERIFY(m.setOpeningFittings(host, {1}, R"({"type":"swing_single"})"));
  f.window.activateTool(MainWindow::ToolId::DoorSwing);
  auto* action = f.window.findChild<QAction*>(QStringLiteral("architectureDoorSwingAction"));
  QVERIFY(action && action->isChecked());
  // Beside the door on the +y side, over the +x half (at the plan height the tool looks at).
  move(f.vp, f.vp->toWidget(gp_Pnt(2250, 600, 1000)));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("片開き")), qPrintable(f.window.statusText()));
  QVERIFY(!f.vp->previewShape().IsNull());
  // docs/299: while the preview shows the door another way, the door as it is is not drawn too
  // (in plan view, where the symbols are drawn).
  QVERIFY(!f.vp->hiddenOpeningSymbol().empty());
  const auto edgeCount = [&] {
    int n = 0;
    for (TopExp_Explorer e(f.vp->openingSymbolShape(), TopAbs_EDGE); e.More(); e.Next()) ++n;
    return n;
  };
  f.vp->setPlanCut(1000.0);
  move(f.vp, f.vp->toWidget(gp_Pnt(2250, 600, 1000)));
  QVERIFY(!f.vp->hiddenOpeningSymbol().empty());
  QCOMPARE(edgeCount(), 0);  // the only door, left out while previewed
  QVERIFY(!f.vp->previewShape().IsNull());
  if (const auto shot = qEnvironmentVariable("SBR_DOOR_SWING_PNG"); !shot.isEmpty()) QVERIFY(f.vp->dumpImage(shot));
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(2250, 600, 1000)));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(f.vp->hiddenOpeningSymbol().empty());  // decided: drawn again (the new way)
  QVERIFY(edgeCount() > 0);
  const nlohmann::json fittings = nlohmann::json::parse(m.document().find(host)->attributes.at("opening_fittings"));
  const nlohmann::json fit = fittings.begin().value();
  const std::string side = fit.value("swing", "");
  // The other side: the other way.
  click(f.vp, f.vp->toWidget(gp_Pnt(2250, -600, 1000)));
  const nlohmann::json again = nlohmann::json::parse(m.document().find(host)->attributes.at("opening_fittings")).begin().value();
  QVERIFY(again.value("swing", "") != side);
  QVERIFY2(f.window.statusText().contains(QStringLiteral("Ctrl+Z")), qPrintable(f.window.statusText()));
}

void GuiPhase1::slabToolAndOpeningTool() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();

  // Slab: corners on the ground, Enter closes; top at the clicked level.
  f.window.slabTool().setThickness(150);
  f.window.activateTool(MainWindow::ToolId::Slab);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, -3000, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, -3000, 0)));
  type(f.vp, QStringLiteral("4000"));
  move(f.vp, f.vp->toWidget(gp_Pnt(4000, -1500, 0)));
  type(f.vp, QStringLiteral("2000"));
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, -1000, 0)));
  type(f.vp, QStringLiteral("4000"));
  QCOMPARE(m.document().objects().size(), std::size_t(0));  // still drawing
  QTest::keyClick(f.vp, Qt::Key_Return);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::Object& slab = m.document().objects().front();
  const doc::ObjectId slabId = slab.id;
  QCOMPARE(QString::fromStdString(slab.attributes.at("kind")), QStringLiteral("slab"));
  QVERIFY2(std::abs(geom::volume(slab.shape) - 4000.0 * 2000 * 150) < 1.0,
           qPrintable(QString::number(geom::volume(slab.shape))));
  double x0, y0, z0, x1, y1, z1;
  geom::exactBounds(slab.shape).Get(x0, y0, z0, x1, y1, z1);
  QVERIFY(std::abs(z1) < 1e-6 && std::abs(z0 + 150) < 1e-6);

  // docs/150: a registered floor type picked in the slab settings; the next slab drawn is of it.
  {
    doc::Modeler::ElementTypeChange f9;
    f9.thickness = 180.0;
    QVERIFY(m.defineElementType("F9", "floor", f9));
    QString shown;
    sbr::test::whenWindow(0, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* chooser = dialog->findChild<QComboBox*>(QStringLiteral("toolTypeName"));
      auto* thick = dialog->findChild<QLineEdit*>(QStringLiteral("slabToolThickness"));
      if (!chooser || !thick) return dialog->reject();
      chooser->setCurrentIndex(chooser->findData(QStringLiteral("F9")));
      shown = thick->text();
      dialog->accept();
    });
    auto* settingsMenu = f.window.findChild<QMenu*>(QStringLiteral("toolSettingsMenu"));
    QVERIFY(settingsMenu);
    QAction* slabSettings = nullptr;
    for (QAction* a : settingsMenu->actions())
      if (a->text().startsWith(QStringLiteral("床の設定"))) slabSettings = a;
    QVERIFY(slabSettings);
    slabSettings->trigger();
    QVERIFY2(shown.startsWith(QStringLiteral("180")), qPrintable(shown));
    QCOMPARE(f.window.slabTool().typeName(), std::string("F9"));
    f.window.activateTool(MainWindow::ToolId::Slab);
    const std::size_t steps = m.history().undoCount();
    click(f.vp, f.vp->toWidget(gp_Pnt(0, -8000, 0)));
    move(f.vp, f.vp->toWidget(gp_Pnt(2000, -8000, 0)));
    type(f.vp, QStringLiteral("2000"));
    move(f.vp, f.vp->toWidget(gp_Pnt(2000, -6000, 0)));
    type(f.vp, QStringLiteral("2000"));
    move(f.vp, f.vp->toWidget(gp_Pnt(0, -6000, 0)));
    type(f.vp, QStringLiteral("2000"));
    QTest::keyClick(f.vp, Qt::Key_Return);
    QTest::qWait(30);
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
    QCOMPARE(m.history().undoCount(), steps + 1);
    const doc::Object& typed = m.document().objects().back();
    QCOMPARE(QString::fromStdString(typed.attributes.at("type_name")), QStringLiteral("F9"));
    QVERIFY2(std::abs(geom::volume(typed.shape) - 2000.0 * 2000 * 180) < 1.0, qPrintable(QString::number(geom::volume(typed.shape))));
    QVERIFY(m.undo());
    f.window.slabTool().setTypeName("");
    f.window.activateTool(MainWindow::ToolId::Select);
    // docs/153: the window of registered types: F9 listed; a new floor type F5 with two layers
    // registered (its thickness their sum); then taken off again.
    QString firstName, sumText;
    std::size_t afterApply = 0, afterRemove = 0;
    std::optional<doc::Modeler::ElementTypeDefinition> f5;
    sbr::test::whenWindow(0, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("elementTypesDialog")) return;
      firstName = dialog->findChild<QLineEdit*>(QStringLiteral("typeEditName"))->text();
      dialog->findChild<QPushButton*>(QStringLiteral("typeNew"))->click();
      dialog->findChild<QLineEdit*>(QStringLiteral("typeEditName"))->setText(QStringLiteral("F5"));
      auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("typeEditLayers"));
      auto* add = dialog->findChild<QPushButton*>(QStringLiteral("typeLayerAdd"));
      add->click();
      table->item(0, 0)->setText(QStringLiteral("フローリング"));
      table->item(0, 1)->setText(QStringLiteral("15"));
      add->click();
      table->item(1, 0)->setText(QStringLiteral("合板"));
      table->item(1, 1)->setText(QStringLiteral("24"));
      sumText = dialog->findChild<QLabel*>(QStringLiteral("typeLayerSum"))->text();
      if (const QString dir = qEnvironmentVariable("SBR_SHOT_DIR"); !dir.isEmpty()) dialog->grab().save(dir + QStringLiteral("/element-types.png"));
      dialog->findChild<QPushButton*>(QStringLiteral("typeApply"))->click();
      afterApply = m.elementTypes().size();
      for (const auto& t : m.elementTypes())
        if (t.name == "F5") f5 = t;
      dialog->findChild<QPushButton*>(QStringLiteral("typeRemove"))->click();  // F5 is the one selected
      afterRemove = m.elementTypes().size();
      dialog->findChild<QPushButton*>(QStringLiteral("typeClose"))->click();
    });
    QAction* typesAction = f.window.findChild<QAction*>(QStringLiteral("elementTypesAction"));
    QVERIFY(typesAction);
    typesAction->trigger();
    QCOMPARE(firstName, QStringLiteral("F9"));
    QVERIFY2(sumText.contains(QStringLiteral("39")), qPrintable(sumText));
    QCOMPARE(afterApply, std::size_t(2));
    QVERIFY(f5 && f5->part == "floor" && f5->values.thickness && std::abs(*f5->values.thickness - 39) < 1e-9);
    QCOMPARE(f5->layers.size(), std::size_t(2));
    QCOMPARE(f5->layers[0].name, std::string("フローリング"));
    QCOMPARE(afterRemove, std::size_t(1));
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  }

  // Opening tool: hover the wall's front face, click: a door where clicked.
  const doc::ObjectId wall = f.box(0, 0, 4000, 200, 3000);
  f.window.activateTool(MainWindow::ToolId::Opening);
  QTest::qWait(30);
  move(f.vp, f.vp->toWidget(gp_Pnt(1100, 0, 1500)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1100, 0, 1500)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(m.document().find(wall));  // the wall stays the same object (docs/90 B-01)
  doc::ObjectId host;
  for (const doc::Object& o : m.document().objects()) {
    if (o.id != slabId) host = o.id;
  }
  auto openings = m.openings(host);
  QVERIFY(openings && openings->size() == 1);
  QVERIFY2(std::abs(openings->front().center.X() - 1100) < 20, qPrintable(QString::number(openings->front().center.X())));
  QVERIFY(std::abs(openings->front().width - 900) < 1e-6 && std::abs(openings->front().bottom) < 1e-6);
  // Typing right after redoes that opening at the new size (one undo step).
  const std::size_t steps = m.history().undoCount();
  type(f.vp, QStringLiteral("800,1000,800"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps);
  for (const doc::Object& o : m.document().objects()) {
    if (o.id != slabId) host = o.id;
  }
  openings = m.openings(host);
  QVERIFY(openings && openings->size() == 1);
  QVERIFY(std::abs(openings->front().width - 800) < 1e-6 && std::abs(openings->front().height - 1000) < 1e-6);
  QVERIFY(std::abs(openings->front().bottom - 800) < 1e-6);
  // Near the face's middle it snaps there exactly.
  click(f.vp, f.vp->toWidget(gp_Pnt(2003, 0, 1500)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  for (const doc::Object& o : m.document().objects()) {
    if (o.id != slabId) host = o.id;
  }
  openings = m.openings(host);
  QVERIFY(openings && openings->size() == 2);
  QVERIFY2(std::abs(openings->back().center.X() - 2000) < 1e-6, qPrintable(QString::number(openings->back().center.X())));
  // Next to the second opening (it snaps there), in line with the first
  // one (above it), and refused where it would run into one.
  click(f.vp, f.vp->toWidget(gp_Pnt(2810, 0, 1500)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  for (const doc::Object& o : m.document().objects()) {
    if (o.id != slabId) host = o.id;
  }
  openings = m.openings(host);
  QVERIFY(openings && openings->size() == 3);
  QVERIFY2(std::abs(openings->back().center.X() - 2800) < 1e-6, qPrintable(QString::number(openings->back().center.X())));
  f.window.openingTool().setSettings({600, 500, 2200});
  move(f.vp, f.vp->toWidget(gp_Pnt(openings->front().center.X() + 8, 0, 2400)));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("中心が揃う")), qPrintable(f.window.statusText()));
  f.window.openingTool().setSettings({900, 2100, 0});
  move(f.vp, f.vp->toWidget(gp_Pnt(2050, 0, 400)));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("重なります")), qPrintable(f.window.statusText()));
  const std::size_t before = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(2050, 0, 400)));
  QVERIFY(!f.window.lastError().isEmpty());
  QCOMPARE(m.history().undoCount(), before);
  // Clicking the ground (not a wall face) does nothing.
  const std::size_t count = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(6000, 3000, 0)));
  QCOMPARE(m.history().undoCount(), count);
}

// Common contract for "type right after to change it" (review §7): it
// survives camera moves and AI reads, ends with any other model change or
// a tool switch, and the edit with all its revisions is one undo step.
void GuiPhase1::typedRevisionOnlyRightAfter() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  auto radiusOf = [&](const doc::ObjectId& id) {
    return std::sqrt(geom::area(m.document().find(id)->shape) / M_PI);
  };
  f.window.activateTool(MainWindow::ToolId::Circle);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(300, 0, 0)));
  type(f.vp, QStringLiteral("400"));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId circle = m.document().objects().front().id;
  const std::size_t steps = m.history().undoCount();
  type(f.vp, QStringLiteral("500"));
  QVERIFY(std::abs(radiusOf(circle) - 500) < 1e-6);
  // Orbiting and an AI reading the model keep it revisable.
  doc::CameraState cam;
  f.vp->storeCamera(cam);
  cam.eye = {3000, -9000, 6000};
  f.vp->restoreCamera(cam);
  QTest::qWait(30);
  sbr::api::CommandApi reader(m);
  reader.execute(R"({"command": "list_objects"})");
  type(f.vp, QStringLiteral("600"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(radiusOf(circle) - 600) < 1e-6);
  QCOMPARE(m.history().undoCount(), steps);  // still the circle's one step
  // Another change in between (here: an AI edit) ends it.
  geom::SketchPlane away = geom::SketchPlane::ground();
  away.origin = gp_Pnt(-5000, -5000, 0);
  auto other = m.createRectangle(away, 100, 100);
  QVERIFY(other);
  type(f.vp, QStringLiteral("700"));
  QVERIFY(!f.window.lastError().isEmpty());
  QVERIFY(std::abs(radiusOf(circle) - 600) < 1e-6);
  // So does switching tools.
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(3300, 0, 0)));
  type(f.vp, QStringLiteral("200"));
  const doc::ObjectId second = m.document().objects().back().id;
  f.window.activateTool(MainWindow::ToolId::Line);
  f.window.activateTool(MainWindow::ToolId::Circle);
  type(f.vp, QStringLiteral("900"));
  QVERIFY(std::abs(radiusOf(second) - 200) < 1e-6);
  // Undo: the second circle, the rectangle, then the first circle with
  // all its retypes at once.
  QVERIFY(m.undo());
  QVERIFY(m.undo());
  QVERIFY(m.document().find(circle));
  QVERIFY(m.undo());
  QVERIFY(!m.document().find(circle));
}

// Interaction contract (review §7): Esc goes back exactly one stage in
// every multi-step tool, the camera does not lose the input, and the
// status bar shows what is fixed (target / working plane / direction).
void GuiPhase1::escStepsBackAndConstraintsShow() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  auto esc = [&] {
    QTest::keyClick(f.vp, Qt::Key_Escape);
    QTest::qWait(20);
  };

  // Rectangle: working plane after the first corner, arrow-key lock shown.
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  QVERIFY(f.window.constraintText().isEmpty());
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 300, 0)));
  QVERIFY2(f.window.constraintText().contains(QStringLiteral("作業面: 地面")), qPrintable(f.window.constraintText()));
  esc();
  QVERIFY(f.window.constraintText().isEmpty());

  // Curve: Esc takes back one clicked point at a time; orbiting meanwhile
  // keeps the input. (Lines end with Esc, like SketchUp.)
  f.window.activateTool(MainWindow::ToolId::Curve);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  doc::CameraState cam;
  f.vp->storeCamera(cam);
  cam.eye = {4000, -7000, 5000};
  f.vp->restoreCamera(cam);
  QTest::qWait(30);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 1000, 0)));
  esc();
  QCOMPARE(f.window.statusText(), QStringLiteral("最後の点を取り消しました"));
  QTest::keyClick(f.vp, Qt::Key_Return);  // finish with the two points left
  QTest::qWait(30);
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QCOMPARE(std::get<doc::InterpolatedCurve>(m.document().objects().front().recipe.base).points.size(), std::size_t(2));

  // Line: arrow-key lock shown and released; Esc ends the chain, keeping it.
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 2000, 0)));
  QVERIFY(f.window.constraintText().contains(QStringLiteral("作業面")));
  QTest::keyClick(f.vp, Qt::Key_Right);  // lock to X
  QTest::qWait(20);
  QVERIFY2(f.window.constraintText().contains(QStringLiteral("X 軸")), qPrintable(f.window.constraintText()));
  QTest::keyClick(f.vp, Qt::Key_Down);
  QTest::qWait(20);
  QVERIFY(!f.window.constraintText().contains(QStringLiteral("方向")));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 2000, 0)));
  esc();
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  QVERIFY(f.window.constraintText().isEmpty());

  // Rotate: centre -> reference -> rotating, and back the same way.
  const doc::ObjectId box = f.box(2000, 2000, 1000, 1000, 1000);
  f.window.setSelection({box});
  f.window.activateTool(MainWindow::ToolId::Rotate);
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 2000, 0)));
  QVERIFY2(f.window.constraintText().contains(QStringLiteral("対象:")), qPrintable(f.window.constraintText()));
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 2000, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 3000, 0)));
  esc();  // back to choosing the reference
  QVERIFY(f.window.constraintText().contains(QStringLiteral("作業面")));
  esc();  // back to choosing the centre
  QVERIFY(f.window.constraintText().isEmpty());
  QCOMPARE(m.history().undoName(), std::string("Extrude"));  // nothing rotated
}

// Unsaved work survives a crash (docs/12_recovery.md): autosave to a
// recovery file of the session, offered back only once that session is
// gone, opened as unsaved changes to the original file; saving keeps
// previous versions as .bak1 ...
void GuiPhase1::autosaveRecoveryAndBackups() {
  QTemporaryDir recovery;
  qputenv("SBR_RECOVERY_DIR", recovery.path().toUtf8());
  QTemporaryDir work;
  const QString path = QDir(work.path()).filePath(QStringLiteral("house.sbr"));
  doc::ObjectId first;
  {
    Fixture f;
    QVERIFY(f.setUp());
    first = f.box(0, 0, 1000, 1000, 1000);
    QVERIFY(f.window.saveFile(path));
    QVERIFY(f.window.autosaveNow());
    QVERIFY(!QFileInfo::exists(f.window.recoveryFile()));  // saved: nothing to recover
    f.box(2000, 0, 500, 500, 500);  // unsaved change
    QVERIFY(f.window.autosaveNow());
    QVERIFY(QFileInfo::exists(f.window.recoveryFile()));
    // While this session runs, its file is not offered to others.
    QVERIFY(MainWindow::findRecoverable().empty());
    f.window.abandonSessionForTest();  // as if it crashed now
  }
  const auto found = MainWindow::findRecoverable();
  QCOMPARE(found.size(), std::size_t(1));
  QCOMPARE(found.front().originalPath, path);
  {
    Fixture f;
    QVERIFY(f.setUp());
    QVERIFY(f.window.recover(found.front()));
    QCOMPARE(f.window.modeler().document().objects().size(), std::size_t(2));
    QVERIFY(f.window.isWindowModified());           // still to be saved
    QVERIFY(MainWindow::findRecoverable().empty());  // taken over by this session
    // Saving writes the original file and keeps the previous version.
    QVERIFY(f.window.saveFile(path));
    QVERIFY(QFileInfo::exists(doc::backupPath(path.toStdString(), 1).c_str()));
    doc::Document previous;
    QVERIFY(doc::loadDocument(previous, doc::backupPath(path.toStdString(), 1)).ok());
    QCOMPARE(previous.objects().size(), std::size_t(1));
    QVERIFY(!QFileInfo::exists(f.window.recoveryFile()));
    // Generations: newest first, at most the set number.
    f.window.setBackupGenerations(2);
    f.box(4000, 0, 500, 500, 500);
    QVERIFY(f.window.saveFile(path));
    f.box(6000, 0, 500, 500, 500);
    QVERIFY(f.window.saveFile(path));
    doc::Document b1, b2;
    QVERIFY(doc::loadDocument(b1, doc::backupPath(path.toStdString(), 1)).ok());
    QVERIFY(doc::loadDocument(b2, doc::backupPath(path.toStdString(), 2)).ok());
    QCOMPARE(b1.objects().size(), std::size_t(3));
    QCOMPARE(b2.objects().size(), std::size_t(2));
    QVERIFY(!QFileInfo::exists(doc::backupPath(path.toStdString(), 3).c_str()));
  }
  // A normal end leaves nothing behind.
  QVERIFY(QDir(recovery.path()).entryList({QStringLiteral("*.sbr")}, QDir::Files).isEmpty());
  qunsetenv("SBR_RECOVERY_DIR");
}

// Select a face, Delete: only that face goes and the shape stays open
// (shown with its back side); filling the hole closes it again.
// Request T1 / DEL-01: a drawn rectangle, its face clicked once and
// deleted: the 4 lines stay (one undo step).
void GuiPhase1::deleteLooseFaceKeepsItsOutline() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  auto face = m.createRectangle(geom::SketchPlane::ground(), 1000, 1000);
  QVERIFY(face.ok());
  f.vp->syncNow();
  f.window.activateWindow();
  QTest::qWait(50);
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 0)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QCOMPARE(f.window.elementSelection().front().type, TopAbs_FACE);
  const std::size_t steps = m.history().undoCount();
  QTest::keyClick(f.vp, Qt::Key_Delete);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(!m.document().find(*face));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QCOMPARE(m.document().objects().front().kind(), doc::ObjectKind::Curve);
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(f.window.statusText().contains(QStringLiteral("線として残")));
  QVERIFY(m.undo());
  QCOMPARE(m.document().find(*face)->kind(), doc::ObjectKind::Face);
}

// Delete of a mixed selection in the window: five faces of a cube (not the
// top) and two of three loose lines; the top and the third line stay. A
// lone line clicked and deleted goes alone. One undo step each.
void GuiPhase1::deleteMixedSelection() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId cube = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId l1 = *m.createPolyline({gp_Pnt(3000, 0, 0), gp_Pnt(4000, 0, 0)});
  const doc::ObjectId l2 = *m.createPolyline({gp_Pnt(3000, 500, 0), gp_Pnt(4000, 500, 0)});
  const doc::ObjectId l3 = *m.createPolyline({gp_Pnt(3000, 1000, 0), gp_Pnt(4000, 1000, 0)});
  f.vp->syncNow();
  std::vector<ElementRef> selection;
  for (const ElementRef& e : f.vp->allElements(cube)) {
    if (e.type != TopAbs_FACE) continue;
    const auto n = geom::planarFaceNormal(TopoDS::Face(f.vp->elementShape(e)));
    if (n && n->Z() < 0.99) selection.push_back(e);
  }
  QCOMPARE(selection.size(), std::size_t(5));
  for (const doc::ObjectId& id : {l1, l2}) {
    for (const ElementRef& e : f.vp->allElements(id)) selection.push_back(e);
  }
  f.window.activateWindow();
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setElementSelection(selection);
  QCOMPARE(f.window.elementSelection().size(), std::size_t(7));
  QAction* deleteAction = nullptr;
  for (QAction* a : f.window.findChildren<QAction*>()) {
    if (a->text() == QStringLiteral("削除")) deleteAction = a;
  }
  QVERIFY(deleteAction);
  const std::size_t steps = m.history().undoCount();
  deleteAction->trigger();
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(m.document().find(cube));
  int faces = 0;
  for (TopExp_Explorer e(m.document().worldShape(*m.document().find(cube)), TopAbs_FACE); e.More(); e.Next()) ++faces;
  QCOMPARE(faces, 1);
  QVERIFY(!m.document().find(l1) && !m.document().find(l2));
  QVERIFY(m.document().find(l3));
  QCOMPARE(m.history().undoCount(), steps + 1);

  // A lone line clicked and deleted.
  f.vp->syncNow();
  click(f.vp, f.vp->toWidget(gp_Pnt(3500, 1000, 0)));
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QTest::keyClick(f.vp, Qt::Key_Delete);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(!m.document().find(l3));
  QVERIFY(m.document().find(cube));
}

// Push/pull with the tool on a face of an open box (its top deleted): a new
// volume is made from that face; the box stays open with its other faces.
void GuiPhase1::pushPullOnOpenShape() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  TopoDS_Face top;
  for (TopExp_Explorer e(m.document().worldShape(box), TopAbs_FACE); e.More(); e.Next()) {
    const auto n = geom::planarFaceNormal(TopoDS::Face(e.Current()));
    if (n && n->Z() > 0.99) top = TopoDS::Face(e.Current());
  }
  QVERIFY(m.deleteFaces(box, {top}).ok());
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Shell);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::PushPull);
  QTest::qWait(30);
  // As on a SketchUp surface: the front moves out 400, the box grows.
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 500)));  // the front face (y = 0)
  move(f.vp, f.vp->toWidget(gp_Pnt(500, -600, 500)));
  type(f.vp, QStringLiteral("400"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Shell);
  QVERIFY(std::abs(geom::exactBounds(m.document().worldShape(box)).CornerMin().Y() + 400) < 1e-6);
  QVERIFY(m.undo());
  f.vp->syncNow();
  // Ctrl keeps the starting face: a 400 thick volume of its own.
  QTest::keyClick(f.vp, Qt::Key_Control);
  QVERIFY(f.window.statusText().contains(QStringLiteral("開始面を残す")));
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 500)));
  move(f.vp, f.vp->toWidget(gp_Pnt(500, -600, 500)));
  type(f.vp, QStringLiteral("400"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Shell);
  const doc::Object& volume = m.document().objects().back();
  QCOMPARE(volume.kind(), doc::ObjectKind::Solid);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(volume)) - 1000.0 * 1000 * 400) < 1.0);
}

void GuiPhase1::deleteFaceLeavesOpenShape() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId id = f.box(0, 0, 1000, 1000, 1000);
  f.window.activateWindow();
  QTest::qWait(50);
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));  // the top face
  QCOMPARE(f.window.elementSelection().size(), std::size_t(1));
  QTest::keyClick(f.vp, Qt::Key_Delete);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Shell);
  QVERIFY(f.window.statusText().contains(QStringLiteral("穴をふさぐ")));
  if (const QString shot = qEnvironmentVariable("SBR_SHELL_SHOT"); !shot.isEmpty()) {
    f.window.setSelection({});
    f.vp->syncNow();
    QTest::qWait(100);
    QVERIFY(f.vp->dumpImage(shot));
  }
  // Fill again (the Edit menu action): a solid.
  f.window.setSelection({id});
  QVERIFY(m.fillHoles({id}).ok());
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Solid);
  QVERIFY(m.undo());
  QVERIFY(m.undo());
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Solid);
}

// A plan picture to draw over (docs/13): import, two-point calibration with
// the scale tool, lock, then trace on it; saved inside the file.
void GuiPhase1::imageUnderlayCalibrateLockTrace() {
  QTemporaryDir dir;
  QImage picture(200, 100, QImage::Format_RGB32);
  picture.fill(Qt::blue);
  for (int y = 0; y < 100; ++y) {
    for (int x = 0; x < 100; ++x) picture.setPixel(x, y, qRgb(220, 30, 30));  // left half red
  }
  for (int y = 0; y < 15; ++y) {
    for (int x = 0; x < 200; ++x) picture.setPixel(x, y, qRgb(255, 255, 255));  // white strip at the top
  }
  const QString png = QDir(dir.path()).filePath(QStringLiteral("plan.png"));
  QVERIFY(picture.save(png));

  Fixture f;
  QVERIFY(f.setUp(5000, 2500));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(f.window.importUnderlay(png));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const doc::ObjectId image = m.document().objects().front().id;
  QCOMPARE(m.document().find(image)->kind(), doc::ObjectKind::Image);
  QVERIFY(dynamic_cast<ScaleTool*>(f.window.activeTool()));  // straight into calibration
  // Restore the test camera (import fits the view).
  doc::CameraState cam;
  cam.eye = {5000 - 6000, 2500 - 8000, 9000};
  cam.target = {5000, 2500, 0};
  cam.perspective = false;
  cam.scale = 16000;
  f.vp->restoreCamera(cam);
  QTest::qWait(50);
  if (const QString shot = qEnvironmentVariable("SBR_UNDERLAY_SHOT"); !shot.isEmpty()) {
    f.window.setSelection({});
    f.vp->syncNow();
    QTest::qWait(100);
    QVERIFY(f.vp->dumpImage(shot));
    f.window.setSelection({image});
  }
  // Two marks 5 m apart on the 10 m wide picture are really 2.5 m apart.
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 1000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(6000, 1000, 0)));
  type(f.vp, QStringLiteral("2500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const auto& u = std::get<doc::ImageUnderlay>(m.document().find(image)->recipe.base);
  QVERIFY2(std::abs(u.width - 5000) < 50, qPrintable(QString::number(u.width)));
  QVERIFY(std::abs(u.height - 2500) < 25);
  QVERIFY(std::abs(u.plane.origin.X() - 500) < 20);

  // Locked: clicked, it is selected whole (shown red) but not edited; the
  // line tool still traces on it.
  f.window.activateWindow();
  QTest::qWait(30);
  QTest::keyClick(f.vp, Qt::Key_L, Qt::ControlModifier);
  QTest::qWait(30);
  QVERIFY(m.document().find(image)->locked);
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 1000, 0)));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{image});
  QVERIFY(f.window.elementSelection().empty());
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 500, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 500, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(30);
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  QVERIFY(std::abs(geom::exactBounds(m.document().worldShape(m.document().objects().back())).CornerMax().Z()) < 1e-6);

  // In the file, and back.
  const QString path = QDir(dir.path()).filePath(QStringLiteral("traced.sbr"));
  QVERIFY(f.window.saveFile(path));
  QVERIFY(f.window.openFile(path));
  const doc::Object* back = m.document().find(image);
  QVERIFY(back && back->locked);
  QVERIFY(m.document().findImage(std::get<doc::ImageUnderlay>(back->recipe.base).image));
}

// Components step 4: one placement's own size from the panel ("この配置だけ"),
// mirror from the menu command, and the axes tool (origin + red axis by
// clicks). Placements with the same settings keep sharing one display.
void GuiPhase1::componentPlacementOwnSizeMirrorAndAxes() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 200, 2000);
  auto first = m.makeComponent({box}, "Panel");
  QVERIFY(first.ok());
  gp_Trsf dx;
  dx.SetTranslation(gp_Vec(3000, 0, 0));
  auto copies = m.copy({*first}, dx, 2);
  QVERIFY(copies.ok());
  const doc::ObjectId second = (*copies)[0], third = (*copies)[1];

  // The panel: switch to "this placement only" and widen.
  f.window.setSelection({second});
  auto* panel = f.window.findChild<PropertiesPanel*>();
  QVERIFY(panel);
  QComboBox* scope = nullptr;
  for (QComboBox* c : panel->findChildren<QComboBox*>()) {
    if (c->count() == 2 && c->itemText(1).contains(QStringLiteral("この配置だけ"))) scope = c;
  }
  QVERIFY(scope);
  QVERIFY(scope->itemText(0).contains(QStringLiteral("3 個")));  // the affected count
  scope->setCurrentIndex(1);
  QTest::qWait(20);
  QDoubleSpinBox* width = nullptr;
  for (QFormLayout* form : panel->findChildren<QFormLayout*>()) {
    for (QDoubleSpinBox* spin : panel->findChildren<QDoubleSpinBox*>()) {
      auto* label = qobject_cast<QLabel*>(form->labelForField(spin));
      if (label && label->text().endsWith(QStringLiteral("幅"))) width = spin;
    }
  }
  QVERIFY(width);
  width->setValue(1500);
  emit width->editingFinished();
  QTest::qWait(20);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(geom::exactBounds(m.document().worldShape(second)).CornerMax().X(), 4500.0);
  QCOMPARE(geom::exactBounds(m.document().worldShape(third)).CornerMax().X(), 7000.0);

  // The same own width on the third: the two share one display again.
  const auto& ref = std::get<doc::ComponentInstance>(m.document().find(second)->recipe.base);
  QVERIFY(m.setPlacementParameter(third, ref.overrides.front().object, "width", 1500).ok());
  f.vp->syncNow();
  QCOMPARE(f.vp->sharedDisplayCount(), std::size_t(2));  // plain + widened

  // Mirror from the command, in place.
  f.window.placementAction({second}, QStringLiteral("mirror0"));
  QVERIFY(std::get<doc::ComponentInstance>(m.document().find(second)->recipe.base).mirrored);
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(second));
  QCOMPARE(b.CornerMin().X(), 3000.0);
  QCOMPARE(b.CornerMax().X(), 4500.0);

  // Axes tool: origin on the first panel's far corner, red axis toward +y.
  f.window.placementAction({*first}, QStringLiteral("axes"));
  QCOMPARE(f.window.activeTool()->name(), QStringLiteral("コンポーネントの軸"));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 2500, 0)));  // away from the geometry
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const gp_Trsf& t = m.document().find(*first)->transform;
  QVERIFY(std::abs(t.TranslationPart().X() - 1000) < 1e-6);
  QVERIFY(gp_Dir(1, 0, 0).Transformed(t).IsEqual(gp::DY(), 1e-6));
  QCOMPARE(geom::exactBounds(m.document().worldShape(*first)).CornerMax().X(), 1000.0);
  QCOMPARE(geom::exactBounds(m.document().worldShape(second)).CornerMax().X(), 4500.0);

  // Make unique from the menu command: the others keep the shared component.
  f.window.placementAction({third}, QStringLiteral("unique"));
  const auto& own = std::get<doc::ComponentInstance>(m.document().find(third)->recipe.base);
  QVERIFY(own.definitionId != ref.definitionId);
  QCOMPARE(m.instanceCount(ref.definitionId), 2);
}

// Step 5: the Move tool reshapes with faces kept flat. Alt+click grabs an
// edge (or corner / face) under the cursor; selected edges move too; a move
// that would bend a face is refused with a reason and changes nothing.
void GuiPhase1::moveToolReshapesCornersAndEdges() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  auto volume = [&] { return geom::volume(m.document().worldShape(box)); };

  f.window.activateTool(MainWindow::ToolId::Move);
  // Alt+click the middle of the front top edge, then type the distance up.
  const QPoint grab = f.vp->toWidget(gp_Pnt(500, 0, 1000));
  move(f.vp, grab);
  send(f.vp, QEvent::MouseButtonPress, grab, Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
  send(f.vp, QEvent::MouseButtonRelease, grab, Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
  QTest::qWait(20);
  QTest::keyClick(f.vp, Qt::Key_Up);  // lock the blue axis
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 3500)));  // clear of other snap points
  QVERIFY2(f.window.constraintText().contains(QStringLiteral("辺")), qPrintable(f.window.constraintText()));
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY2(std::abs(volume() - 1.25e9) < 1.0, qPrintable(QString::number(volume())));
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Solid);

  // Alt+click a corner of the back top edge: moving it alone up would bend
  // the top, so the top is folded (Autofold, request T5) and the preview
  // says so; still a valid solid, one undo step.
  const std::size_t steps = m.history().undoCount();
  const QPoint corner = f.vp->toWidget(gp_Pnt(1000, 1000, 1000));
  move(f.vp, corner);
  send(f.vp, QEvent::MouseButtonPress, corner, Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
  send(f.vp, QEvent::MouseButtonRelease, corner, Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
  QTest::qWait(20);
  QTest::keyClick(f.vp, Qt::Key_Up);
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, 1000, 3500)));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("分けます")), qPrintable(f.window.statusText()));
  type(f.vp, QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Solid);
  QVERIFY(geom::validateShape(m.document().worldShape(box), true).valid);
  QVERIFY(volume() > 1.25e9);
  QVERIFY(m.undo());
  QVERIFY(std::abs(volume() - 1.25e9) < 1.0);
}

// Request T5, first acceptance task in the GUI: a 6000 x 4000 x 3000 box,
// its top split down the middle, the ridge Alt+grabbed and lifted 1500 with
// the blue axis locked: a gable house, one undo step.
// A line drawn with the line tool on the side of an L-shaped volume, from
// the top of the tall part to the corner of the step, closes the notch:
// a face is made there.
void GuiPhase1::lineAgainstVolumeMakesFace() {
  Fixture f;
  QVERIFY(f.setUp(1000, 0));
  doc::Modeler& m = f.window.modeler();
  auto profile = m.createPolygon({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 0, 1000), gp_Pnt(1000, 0, 1000),
                                  gp_Pnt(1000, 0, 2000), gp_Pnt(0, 0, 2000)});
  QVERIFY(profile.ok());
  QVERIFY(m.extrude(*profile, 1000).ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 2000)));
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 1000)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  int faces = 0, lines = 0;
  for (const doc::Object& o : m.document().objects()) {
    if (o.kind() == doc::ObjectKind::Face) {
      ++faces;
      QVERIFY(std::abs(geom::area(m.document().worldShape(o)) - 0.5e6) < 1.0);
    }
    lines += o.kind() == doc::ObjectKind::Curve;
  }
  QCOMPARE(faces, 1);
  QCOMPARE(lines, 0);
}

void GuiPhase1::moveToolLiftsRidgeIntoGable() {
  Fixture f;
  QVERIFY(f.setUp(3000, 2000));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 6000, 4000, 3000);
  QVERIFY(m.splitWithLine({gp_Pnt(0, 2000, 3000), gp_Pnt(6000, 2000, 3000)}).ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Move);
  const std::size_t steps = m.history().undoCount();
  const QPoint grab = f.vp->toWidget(gp_Pnt(3000, 2000, 3000));
  move(f.vp, grab);
  send(f.vp, QEvent::MouseButtonPress, grab, Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
  send(f.vp, QEvent::MouseButtonRelease, grab, Qt::LeftButton, Qt::NoButton, Qt::AltModifier);
  QTest::qWait(20);
  QTest::keyClick(f.vp, Qt::Key_Up);
  move(f.vp, f.vp->toWidget(gp_Pnt(3000, 2000, 8000)));
  type(f.vp, QStringLiteral("1500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps + 1);
  const double v = geom::volume(m.document().worldShape(box));
  QVERIFY2(std::abs(v - (6000.0 * 4000 * 3000 + 0.5 * 4000 * 1500 * 6000)) < 10.0, qPrintable(QString::number(v)));
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Solid);
}

// Step 5: Shift+click with the eraser hides an edge's line (faces stay as
// they are); the viewport draws the object without it.
void GuiPhase1::eraserShiftHidesEdgeLine() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  QCOMPARE(f.vp->hiddenEdgeCount(box), std::size_t(0));
  f.window.activateTool(MainWindow::ToolId::Eraser);
  const QPoint edge = f.vp->toWidget(gp_Pnt(0, 0, 500));  // front left vertical edge
  move(f.vp, edge);
  send(f.vp, QEvent::MouseButtonPress, edge, Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier);
  send(f.vp, QEvent::MouseButtonRelease, edge, Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier);
  QTest::qWait(20);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(m.document().find(box));  // not erased
  QCOMPARE(m.document().find(box)->hiddenEdges.size(), std::size_t(1));
  f.vp->syncNow();
  QCOMPARE(f.vp->hiddenEdgeCount(box), std::size_t(1));
  if (const QString dir = qEnvironmentVariable("SBR_SHOT_DIR"); !dir.isEmpty()) {
    QVERIFY(m.moveVertices(box, {gp_Pnt(0, 0, 1000), gp_Pnt(1000, 0, 1000)}, gp_Vec(0, 0, 600)).ok());
    f.vp->syncNow();
    f.vp->fitAll();
    f.vp->dumpImage(dir + QStringLiteral("/hidden_edge.png"));
    QVERIFY(m.undo());
  }
  QVERIFY(m.undo());
  f.vp->syncNow();
  QCOMPARE(f.vp->hiddenEdgeCount(box), std::size_t(0));
}

// The opening tool must not crash wherever it is pointed or clicked: walls,
// thin vertical faces, boxes, groups, components, sloped and hidden-edge
// solids, guides and dimensions.
void GuiPhase1::openingToolOverEverything() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(m.createSlab({gp_Pnt(0, 0, 0), gp_Pnt(4000, 0, 0), gp_Pnt(4000, 3000, 0), gp_Pnt(0, 3000, 0)}, 0, 200).ok());
  QVERIFY(m.createWalls({gp_Pnt(0, 0, 0), gp_Pnt(4000, 0, 0), gp_Pnt(4000, 3000, 0)}, 200, 2500).ok());
  auto face = m.createRectangle(geom::SketchPlane::fromNormal(gp_Pnt(-2000, -1000, 0), gp::DY()), 1500, 2000);
  QVERIFY(face.ok());
  const doc::ObjectId box = f.box(-3000, 1000, 1000, 1000, 1000);
  QVERIFY(m.moveVertices(box, {gp_Pnt(-3000, 1000, 1000), gp_Pnt(-2000, 1000, 1000)}, gp_Vec(0, 0, 500)).ok());
  const doc::ObjectId grouped = f.box(1000, -3000, 1000, 1000, 1000);
  QVERIFY(m.group({grouped}).ok());
  const doc::ObjectId part = f.box(-1000, -3000, 1000, 300, 2000);
  QVERIFY(m.makeComponent({part}).ok());
  QVERIFY(m.createGuide(gp_Pnt(0, -500, 0), gp::DX()).ok());
  f.vp->fitAll();
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Opening);
  const QSize size = f.vp->size();
  QStringList failures;
  auto check = [&](const QPoint& p) {
    const QString e = f.window.lastError();
    if (e.contains(QStringLiteral("形の計算でエラー")) && !failures.contains(e)) {
      failures << QStringLiteral("(%1,%2) ").arg(p.x()).arg(p.y()) + e;
    }
  };
  for (int y = 10; y < size.height(); y += 25) {
    for (int x = 10; x < size.width(); x += 25) {
      move(f.vp, QPoint(x, y));
      check(QPoint(x, y));
    }
  }
  for (int y = 20; y < size.height(); y += 60) {
    for (int x = 20; x < size.width(); x += 60) {
      click(f.vp, QPoint(x, y));
      check(QPoint(x, y));
    }
  }
  QVERIFY2(failures.isEmpty(), qPrintable(failures.join(QStringLiteral("\n"))));
}

// SketchUp: draw a # with four lines; the fourth closes the middle square
// into a face the moment it crosses the others (no end-to-end snapping).
void GuiPhase1::lineToolCrossingLinesMakeFace() {
  Fixture f;
  QVERIFY(f.setUp(2000, 2000));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Line);
  auto line = [&](const gp_Pnt& a, const gp_Pnt& b, bool end) {
    click(f.vp, f.vp->toWidget(a));
    click(f.vp, f.vp->toWidget(b));
    if (end) QTest::keyClick(f.vp, Qt::Key_Escape);  // ends the chain, keeps the line
    QTest::qWait(20);
  };
  line(gp_Pnt(500, 1000, 0), gp_Pnt(3500, 1000, 0), true);
  line(gp_Pnt(500, 3000, 0), gp_Pnt(3500, 3000, 0), true);
  line(gp_Pnt(1000, 500, 0), gp_Pnt(1000, 3500, 0), true);
  QCOMPARE(m.document().objects().size(), std::size_t(3));
  line(gp_Pnt(3000, 500, 0), gp_Pnt(3000, 3500, 0), false);  // ends by itself: an area closed
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  int faces = 0, curves = 0;
  double area = 0;
  for (const doc::Object& o : m.document().objects()) {
    if (o.kind() == doc::ObjectKind::Face) {
      ++faces;
      area = geom::area(m.document().worldShape(o));
    }
    curves += o.kind() == doc::ObjectKind::Curve;
  }
  QCOMPARE(faces, 1);
  // Clicks land on pixel-rounded ground points: each side within a pixel (its two lines, half a pixel each). A percent was
  // less than that (20 mm, a pixel 22 mm), and held only for one size of the view.
  const auto left = f.vp->toWidget(gp_Pnt(500, 1000, 0)), right = f.vp->toWidget(gp_Pnt(3500, 1000, 0));
  const double pixel = 3000.0 / std::hypot(right.x() - left.x(), right.y() - left.y());
  qInfo("view %dx%d, a pixel %.2f mm, area %.0f", f.vp->width(), f.vp->height(), pixel, area);
  QVERIFY2(std::abs(area - 2000.0 * 2000) < 2 * 2000.0 * pixel + pixel * pixel, qPrintable(QString::number(area)));
  QCOMPARE(curves, 8);
  QVERIFY(f.window.statusText().contains(QStringLiteral("面")));
  // One undo takes back the fourth line and its face together.
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(3));
}

// The eraser works on lines like SketchUp: the corner part of an L between
// the corner and an arc's end, then a box's corner edge (its two faces go,
// highlighted first).
void GuiPhase1::eraserWorksOnLines() {
  Fixture f;
  QVERIFY(f.setUp(3000, 3000));
  doc::Modeler& m = f.window.modeler();
  auto l = m.createPolyline({gp_Pnt(500, 7500, 0), gp_Pnt(500, 500, 0), gp_Pnt(7500, 500, 0)});
  QVERIFY(l.ok());
  QVERIFY(m.createArc(gp_Pnt(500, 2300, 0), gp_Pnt(2300, 500, 0), gp::DZ(), -(1800 - 1800 / std::sqrt(2.0))).ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Eraser);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 900, 0)));  // vertical leg, between the corner and the arc
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  click(f.vp, f.vp->toWidget(gp_Pnt(900, 500, 0)));  // horizontal leg, the same
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  double length = 0;
  int curves = 0;
  for (const doc::Object& o : m.document().objects()) {
    if (o.kind() != doc::ObjectKind::Curve) continue;
    ++curves;
    GProp_GProps props;
    BRepGProp::LinearProperties(m.document().worldShape(o), props);
    length += props.Mass();
  }
  QCOMPARE(curves, 3);
  QVERIFY2(std::abs(length - (5200 + 5200 + M_PI / 2 * 1800)) < 1e-3, qPrintable(QString::number(length)));

  // A box's front top edge: hovering says what goes, clicking opens the box.
  const doc::ObjectId box = f.box(9000, 0, 2000, 2000, 2000);
  f.vp->syncNow();
  const QPoint edge = f.vp->toWidget(gp_Pnt(10000, 0, 2000));
  move(f.vp, edge);
  QVERIFY2(f.window.statusText().contains(QStringLiteral("開いたまま")), qPrintable(f.window.statusText()));
  click(f.vp, edge);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().find(box)->kind(), doc::ObjectKind::Shell);
}

// Right-click: what is under the cursor gets selected (a group or component
// as a whole) and the menu offers what applies to it.
void GuiPhase1::rightClickMenuFollowsTheSelection() {
  Fixture f;
  QVERIFY(f.setUp(1500, 1500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId inGroup = f.box(2000, 0, 1000, 1000, 1000);
  auto group = m.group({inGroup});
  QVERIFY(group.ok());
  const doc::ObjectId part = f.box(0, 2000, 1000, 1000, 1000);
  auto instance = m.makeComponent({part}, "Unit");
  QVERIFY(instance.ok());
  f.vp->syncNow();
  auto texts = [](QMenu* menu) {
    QStringList out;
    for (QAction* a : menu->actions()) out << a->text();
    return out;
  };
  f.window.activateTool(MainWindow::ToolId::Select);
  QMenu* menu = f.window.buildContextMenu(f.vp->toWidget(gp_Pnt(500, 0, 500)));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{box});
  QVERIFY(texts(menu).contains(QStringLiteral("グループ化")));
  QVERIFY(texts(menu).contains(QStringLiteral("コンポーネントを作成")));
  QVERIFY(texts(menu).contains(QStringLiteral("マテリアル")));
  delete menu;

  menu = f.window.buildContextMenu(f.vp->toWidget(gp_Pnt(2500, 0, 500)));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*group});
  QVERIFY(texts(menu).contains(QStringLiteral("グループを編集（中に入る）")));
  delete menu;

  menu = f.window.buildContextMenu(f.vp->toWidget(gp_Pnt(500, 2000, 500)));
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*instance});
  bool edit = false;
  for (const QString& t : texts(menu)) edit = edit || t.startsWith(QStringLiteral("コンポーネントを編集"));
  QVERIFY(edit);
  QVERIFY(texts(menu).contains(QStringLiteral("この配置")));
  // A material from the menu goes onto the selection.
  auto red = m.createMaterial("赤", {1, 0, 0});
  QVERIFY(red.ok());
  delete menu;
  menu = f.window.buildContextMenu(f.vp->toWidget(gp_Pnt(500, 0, 500)));
  QMenu* materials = nullptr;
  for (QAction* a : menu->actions()) {
    if (a->text() == QStringLiteral("マテリアル")) materials = a->menu();
  }
  QVERIFY(materials);
  // Found first, triggered after: a change of material rebuilds menus (see groupEditModeAndLooseFaceDelete).
  QAction* paint = nullptr;
  for (QAction* a : materials->actions())
    if (!paint && a->text() == QStringLiteral("赤")) paint = a;
  QVERIFY(paint);
  paint->trigger();
  QCOMPARE(m.document().find(box)->material, *red);
  delete menu;
}

// The paint tool starts with no material: clicking asks for one instead of
// silently painting "none"; a ready-made one in the panel is added and
// picked with one click, then clicking a face paints it.
void GuiPhase1::paintNeedsAMaterialAndPresetsAddOnClick() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Paint);
  const QPoint face = f.vp->toWidget(gp_Pnt(500, 0, 500));
  click(f.vp, face);
  QVERIFY(f.window.lastError().contains(QStringLiteral("マテリアル")));
  QVERIFY(m.document().materials().empty());

  auto* panel = f.window.findChild<MaterialsPanel*>();
  QVERIFY(panel);
  int preset = -1;
  for (int i = 0; i < panel->list()->count(); ++i) {
    if (panel->list()->item(i)->text() == QStringLiteral("レンガ")) preset = i;
  }
  QVERIFY(preset > 0);
  panel->list()->setCurrentRow(preset);
  QTest::qWait(20);
  QCOMPARE(m.document().materials().size(), std::size_t(1));
  QCOMPARE(QString::fromStdString(m.document().materials().front().name), QStringLiteral("レンガ"));
  click(f.vp, face);
  QCOMPARE(m.document().find(box)->faceMaterials.size(), std::size_t(1));
  QCOMPARE(m.document().find(box)->faceMaterials.front().material, m.document().materials().front().id);
}

// Sky above the horizon, ground below (SketchUp): in perspective the
// horizon is where horizontal planes vanish; looking down from above in a
// parallel view it is all ground. SBR_SHOT_DIR saves the pictures.
void GuiPhase1::skyAndGroundFollowTheHorizon() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  f.box(0, 0, 1000, 1000, 1500);
  doc::CameraState cam;
  cam.eye = {-6000, -8000, 1700};
  cam.target = {1000, 1000, 600};
  cam.up = {0, 0, 1};
  cam.perspective = true;
  f.vp->restoreCamera(cam);
  f.vp->syncNow();
  const QString dir = qEnvironmentVariable("SBR_SHOT_DIR");
  const QString path = (dir.isEmpty() ? QDir::tempPath() : dir) + QStringLiteral("/sky_ground.png");
  QVERIFY(f.vp->dumpImage(path));
  const QImage shot(path);
  QVERIFY(!shot.isNull());
  // Top: sky (bluish grey, lighter than the ground); bottom: ground.
  const QColor top = shot.pixelColor(shot.width() - 5, 5);
  const QColor bottom = shot.pixelColor(shot.width() - 5, shot.height() - 5);
  QVERIFY2(top.blue() > top.red(), qPrintable(top.name()));
  QVERIFY2(bottom.red() >= bottom.blue(), qPrintable(bottom.name()));
  QVERIFY2(top != bottom, qPrintable(top.name() + bottom.name()));
}

// Selected faces keep their own colour under blue dots (SketchUp), so a
// material stays recognisable while selected.
void GuiPhase1::selectionDotsKeepTheMaterialColour() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(-1000, -1000, 2000, 2000, 2000);
  auto red = m.createMaterial("Red", {0.9, 0.1, 0.1});
  QVERIFY(red.ok());
  QVERIFY(m.assignMaterial({box}, *red).ok());
  f.window.setSelection({box});
  f.vp->syncNow();
  const QString dir = qEnvironmentVariable("SBR_SHOT_DIR");
  const QString path = (dir.isEmpty() ? QDir::tempPath() : dir) + QStringLiteral("/selection_dots.png");
  QVERIFY(f.vp->dumpImage(path));
  const QImage shot(path);
  // Around the middle of the front face: mostly the red material, some blue dots.
  const QPoint c = inPicture(f.vp, gp_Pnt(0, -1000, 1000));
  int reddish = 0, blue = 0;
  for (int dy = -8; dy < 8; ++dy) {
    for (int dx = -8; dx < 8; ++dx) {
      const QColor px = shot.pixelColor(c.x() + dx, c.y() + dy);
      if (px.red() > 2 * px.blue() && px.red() > 100) ++reddish;
      if (px.blue() > px.red() + 60) ++blue;
    }
  }
  QVERIFY2(reddish > 128, qPrintable(QString("red %1 blue %2").arg(reddish).arg(blue)));
  QVERIFY2(blue >= 4, qPrintable(QString("red %1 blue %2").arg(reddish).arg(blue)));
}

// Component placements share geometry, but only the chosen placement has
// blue edges. Their face interiors stay free of raw-geometry stippling.
void GuiPhase1::selectionOutlineOnOnePlacementOnly() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  auto instance = m.makeComponent({f.box(-1000, -1000, 2000, 2000, 2000)}, "Block");
  QVERIFY(instance.ok());
  gp_Trsf shift;
  shift.SetTranslation(gp_Vec(4000, 0, 0));
  auto copy = m.copy({*instance}, shift);
  QVERIFY(copy.ok() && copy->size() == 1);
  auto blueAt = [&](const gp_Pnt& p) {
    f.vp->syncNow();
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_dots_one.png"));
    if (!f.vp->dumpImage(path)) return -1;
    const QImage shot(path);
    const QPoint c = inPicture(f.vp, p);
    int blue = 0;
    for (int dy = -8; dy < 8; ++dy) {
      for (int dx = -8; dx < 8; ++dx) {
        const QColor px = shot.pixelColor(c.x() + dx, c.y() + dy);
        if (px.blue() > px.red() + 60) ++blue;
      }
    }
    return blue;
  };
  const gp_Pnt original(0, -1000, 1000), copied(4000, -1000, 1000);
  f.window.setSelection({copy->front()});
  const gp_Pnt originalEdge(0, -1000, 2000), copiedEdge(4000, -1000, 2000);
  QCOMPARE(blueAt(copied), 0);
  QCOMPARE(blueAt(original), 0);
  QVERIFY2(blueAt(copiedEdge) >= 4, qPrintable(QString::number(blueAt(copiedEdge))));
  QCOMPARE(blueAt(originalEdge), 0);
  f.window.setSelection({});
  QCOMPARE(blueAt(copiedEdge), 0);
  f.window.setSelection({*instance});
  QVERIFY(blueAt(originalEdge) >= 4);
  QCOMPARE(blueAt(copiedEdge), 0);
  QCOMPARE(blueAt(original), 0);
  QCOMPARE(blueAt(copied), 0);
}

// A painted face shows its material's colour as it is edited (the face's
// aspect changes in place), when it is undone, and when another face is
// painted too.
void GuiPhase1::paintedFaceFollowsItsMaterial() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(-1000, -1000, 2000, 2000, 2000);
  auto red = m.createMaterial("Red", doc::Color{0.9, 0.05, 0.05});
  QVERIFY(red.ok());
  auto faceAt = [&](double y) {
    for (TopExp_Explorer e(m.document().find(box)->shape, TopAbs_FACE); e.More(); e.Next()) {
      Bnd_Box b;
      BRepBndLib::Add(e.Current(), b);
      double x0, y0, z0, x1, y1, z1;
      b.Get(x0, y0, z0, x1, y1, z1);
      if (y1 - y0 < 1 && std::abs(y0 - y) < 1) return TopoDS::Face(e.Current());
    }
    return TopoDS_Face();
  };
  QVERIFY(m.paintFaces(box, {faceAt(-1000)}, *red).ok());
  auto colourAt = [&](const gp_Pnt& p) {
    f.vp->syncNow();
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_painted.png"));
    if (!f.vp->dumpImage(path)) return QColor();
    return QImage(path).pixelColor(inPicture(f.vp, p));
  };
  const gp_Pnt front(0, -1000, 1000);
  QColor c = colourAt(front);
  QVERIFY2(c.red() > c.blue() + 80, qPrintable(c.name()));
  doc::Material changed = *m.document().findMaterial(*red);
  for (int k = 1; k <= 5; ++k) {
    changed.color = doc::Color{0.9 - 0.17 * k, 0.05, 0.05 + 0.17 * k};
    QVERIFY(m.editMaterial(changed, k > 1).ok());
    f.vp->syncNow();
  }
  c = colourAt(front);
  QVERIFY2(c.blue() > c.red() + 80, qPrintable(c.name()));
  // Half see-through, still blue.
  changed.opacity = 0.5;
  QVERIFY(m.editMaterial(changed).ok());
  c = colourAt(front);
  QVERIFY2(c.blue() > c.red() + 30, qPrintable(c.name()));
  QVERIFY(m.undo());
  QVERIFY(m.undo());
  c = colourAt(front);
  QVERIFY2(c.red() > c.blue() + 80, qPrintable(c.name()));
  // The back face painted as well: the front keeps its red.
  QVERIFY(m.paintFaces(box, {faceAt(1000)}, *red).ok());
  changed = *m.document().findMaterial(*red);
  changed.color = doc::Color{0.05, 0.8, 0.05};
  QVERIFY(m.editMaterial(changed).ok());
  c = colourAt(front);
  QVERIFY2(c.green() > c.red() + 80 && c.green() > c.blue() + 80, qPrintable(c.name()));
}

// PERF-14: a pick made before the display has caught up with the model
// (sync timer not run, or a slice of a large update still pending) uses the
// object's current shape: nothing where it was, its faces where it is, with
// face numbers of its current shape.
void GuiPhase1::picksNeverUseADisplayBehindTheModel() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(-1000, -1000, 2000, 2000, 2000);
  f.vp->syncNow();
  const gp_Pnt now(4000, -1000, 1000), before(0, -1000, 1000);
  QVERIFY(m.move({box}, gp_Vec(4000, 0, 0)).ok());
  // No syncNow / processEvents: the display is still where the box was.
  QVERIFY(!f.vp->elementAt(f.vp->toWidget(before)));
  QVERIFY(m.move({box}, gp_Vec(-4000, 0, 0)).ok());
  QVERIFY(m.move({box}, gp_Vec(4000, 0, 0)).ok());
  auto element = f.vp->elementAt(f.vp->toWidget(now));
  QVERIFY(element && element->objectId == box && element->type == TopAbs_FACE);
  // The number names the front face of the box as it is now.
  TopTools_IndexedMapOfShape faces;
  TopExp::MapShapes(m.document().worldShape(*m.document().find(box)), TopAbs_FACE, faces);
  QVERIFY(element->index >= 1 && element->index <= faces.Extent());
  const Bnd_Box b = geom::exactBounds(faces(element->index));
  QVERIFY2(std::abs(b.CornerMin().Y() + 1000) < 1e-6 && std::abs(b.CornerMax().Y() + 1000) < 1e-6 &&
               std::abs(b.CornerMin().X() - 3000) < 1e-6,
           "picked face is not the front face where the box is now");
  // A reshaped box (pushed further out), picked at once: its new front.
  f.vp->syncNow();
  QVERIFY(m.move({box}, gp_Vec(0, 3000, 0)).ok());
  element = f.vp->elementAt(f.vp->toWidget(gp_Pnt(4000, 2000, 1000)));
  QVERIFY(element && element->objectId == box);
}

// A moved object keeps its display (only placed anew): picks, snaps,
// the face highlight and the dots all follow it to where it is now, and
// back again with undo.
void GuiPhase1::movedObjectsPickWhereTheyAre() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(-1000, -1000, 2000, 2000, 2000);
  f.vp->syncNow();
  const std::size_t displays = f.vp->sharedDisplayCount();
  QVERIFY(m.move({box}, gp_Vec(4000, 0, 0)).ok());
  f.vp->syncNow();
  QCOMPARE(f.vp->sharedDisplayCount(), displays);
  // Picked and snapped at the new place, not at the old one.
  const gp_Pnt now(4000, -1000, 1000), before(0, -1000, 1000);
  auto element = f.vp->elementAt(f.vp->toWidget(now));
  QVERIFY(element && element->objectId == box && element->type == TopAbs_FACE);
  const Bnd_Box picked = geom::exactBounds(f.vp->elementShape(*element));
  QVERIFY(std::abs(picked.CornerMin().X() - 3000) < 1e-6 && std::abs(picked.CornerMin().Y() + 1000) < 1e-6);
  QVERIFY(!f.vp->elementAt(f.vp->toWidget(before)));
  const auto hit = f.vp->faceAt(f.vp->toWidget(now));
  QVERIFY(hit && std::abs(hit->first.Y() + 1000) < 1.0);
  // The picked face and the whole object are highlighted where they are.
  auto blueAt = [&](const gp_Pnt& p) {
    f.vp->syncNow();
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_moved.png"));
    if (!f.vp->dumpImage(path)) return -1;
    const QImage shot(path);
    const QPoint c = inPicture(f.vp, p);
    int blue = 0;
    for (int dy = -8; dy < 8; ++dy) {
      for (int dx = -8; dx < 8; ++dx) {
        const QColor px = shot.pixelColor(c.x() + dx, c.y() + dy);
        if (px.blue() > px.red() + 60) ++blue;
      }
    }
    return blue;
  };
  f.window.setElementSelection({*element});
  QVERIFY(blueAt(now) >= 4);
  QCOMPARE(blueAt(before), 0);
  f.window.setSelection({box});
  QVERIFY(blueAt(now) >= 4);
  QCOMPARE(blueAt(before), 0);
  // Moved again while selected, then back with undo.
  QVERIFY(m.move({box}, gp_Vec(0, 0, 0.5)).ok());
  QVERIFY(m.undo());
  QVERIFY(m.undo());
  f.vp->syncNow();
  QVERIFY(blueAt(before) >= 4);
  QCOMPARE(blueAt(now), 0);
  element = f.vp->elementAt(f.vp->toWidget(before));
  QVERIFY(element && element->objectId == box);
}

// Opening a file checks the recipes on a thread of its own: a wall with
// 40 openings takes a while to regenerate, and the window keeps answering
// meanwhile (no gap between timer ticks longer than a fraction of that).
void GuiPhase1::openingKeepsTheWindowResponsive() {
  const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_open_responsive.sbr"));
  {
    doc::Modeler m;
    api::CommandApi api(m);
    const auto r = nlohmann::json::parse(api.execute(
        R"({"command":"create_box","args":{"origin":[0,0,0],"width":20000,"depth":200,"height":3000}})"));
    const std::string wall = r["result"]["id"];
    for (int k = 0; k < 4; ++k) {
      const auto box = nlohmann::json::parse(api.execute(nlohmann::json{
          {"command", "create_box"},
          {"args", {{"origin", {0, 1000.0 * (k + 1), 0}}, {"width", 20000}, {"depth", 200}, {"height", 3000}}}}.dump()));
      api.execute(nlohmann::json{{"command", "place_openings"},
                                 {"args", {{"host", box["result"]["id"]}, {"count", 40}, {"width", 150}, {"height", 600},
                                           {"sill", 900}, {"face_normal", {0, -1, 0}}}}}.dump());
    }
    api.execute(nlohmann::json{{"command", "place_openings"},
                               {"args", {{"host", wall}, {"count", 40}, {"width", 150}, {"height", 600}, {"sill", 900},
                                         {"face_normal", {0, -1, 0}}}}}.dump());
    QVERIFY(m.save(path.toStdString()).ok());
  }
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  QVERIFY(f.window.openFile(path));
  QVERIFY(f.window.verifyingRecipes());
  QElapsedTimer clock;
  clock.start();
  qint64 last = 0, longest = 0;
  QTimer tick;
  tick.setInterval(10);
  QObject::connect(&tick, &QTimer::timeout, [&] {
    longest = std::max(longest, clock.elapsed() - last);
    last = clock.elapsed();
  });
  tick.start();
  QTRY_VERIFY_WITH_TIMEOUT(!f.window.verifyingRecipes(), 60000);
  tick.stop();
  qInfo("verification took %lld ms, longest pause %lld ms", clock.elapsed(), longest);
  QVERIFY2(longest < 200, qPrintable(QString::number(longest)));
  QVERIFY2(f.window.recipeWarnings().isEmpty(), qPrintable(f.window.recipeWarnings().join(QStringLiteral("; "))));
}

// Hidden objects keep their display off screen: shown again they are
// picked and snapped as before, and one moved while hidden comes back
// where it is now.
void GuiPhase1::shownAgainPicksAndSnaps() {
  Fixture f;
  QVERIFY(f.setUp(1500, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = f.box(-1000, -1000, 2000, 2000, 2000);
  const doc::ObjectId b = f.box(3000, -1000, 2000, 2000, 2000);
  QVERIFY(m.setLayer(a, "T").ok());
  QVERIFY(m.setLayer(b, "T").ok());
  f.vp->syncNow();
  m.setTagVisible("T", false);
  f.vp->syncNow();
  QVERIFY(!f.vp->elementAt(f.vp->toWidget(gp_Pnt(0, -1000, 1000))));
  QVERIFY(m.move({b}, gp_Vec(2000, 0, 0)).ok());  // moved while hidden
  m.setTagVisible("T", true);
  f.vp->syncNow();
  auto element = f.vp->elementAt(f.vp->toWidget(gp_Pnt(0, -1000, 1000)));
  QVERIFY(element && element->objectId == a);
  element = f.vp->elementAt(f.vp->toWidget(gp_Pnt(6000, -1000, 1000)));
  QVERIFY(element && element->objectId == b);
  QVERIFY(!f.vp->elementAt(f.vp->toWidget(gp_Pnt(3500, -1000, 1000))));
  f.window.activateTool(MainWindow::ToolId::Line);
  move(f.vp, f.vp->toWidget(gp_Pnt(1000, -1000, 2000)));
  QCOMPARE(f.vp->snapTip(), QStringLiteral("端点"));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  // Push / pull picks faces of what was hidden.
  f.window.activateTool(MainWindow::ToolId::PushPull);
  const auto face = f.vp->pickFace(f.vp->toWidget(gp_Pnt(0, -1000, 1000)));
  QVERIFY(face && face->objectId == a);
}

// The autosave timer writes a copy of the model on a thread of its own
// (the window keeps answering); saving meanwhile drops it (no recovery
// file left over from a session saved).
void GuiPhase1::autosaveWritesInTheBackground() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  for (int k = 0; k < 300; ++k) {
    geom::SketchPlane plane = geom::SketchPlane::ground();
    plane.origin = gp_Pnt((k % 20) * 1500.0, (k / 20) * 1500.0, 0);
    QVERIFY(m.createRectangle(plane, 1000, 1000).ok());
  }
  const QString recovery = f.window.recoveryFile();
  QVERIFY(!recovery.isEmpty());
  QFile::remove(recovery);
  f.window.autosaveInBackground();
  QVERIFY(f.window.autosaving());
  QTRY_VERIFY_WITH_TIMEOUT(!f.window.autosaving(), 30000);
  QVERIFY(QFileInfo::exists(recovery));
  QVERIFY(!QFileInfo::exists(recovery + QStringLiteral(".part")));
  doc::Modeler back;
  QVERIFY(back.load(recovery.toStdString()).ok());
  QCOMPARE(back.document().objects().size(), m.document().objects().size());
  // Saved while an autosave is under way: the recovery file stays away.
  QVERIFY(m.createPolyline({gp_Pnt(-1000, -1000, 0), gp_Pnt(-2000, -1000, 0)}).ok());
  f.window.autosaveInBackground();
  QVERIFY(f.window.saveFile(QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_autosave_bg.sbr"))));
  QTRY_VERIFY_WITH_TIMEOUT(!f.window.autosaving(), 30000);
  QVERIFY(!QFileInfo::exists(recovery));
  QVERIFY(!QFileInfo::exists(recovery + QStringLiteral(".part")));
}

// The twelve ready-made materials (assets/materials/builtin): same names
// and order as ever; added with their picture embedded in the document at
// its real size (glass: no picture, see-through), one undo step, and the
// same after saving and opening again.
void GuiPhase1::builtinMaterialsCarryTheirPictures() {
  const std::vector<std::string> names = {"木（明るい）", "木（濃い）", "漆喰（白）", "コンクリート",
                                          "モルタル", "レンガ", "タイル（グレー）", "畳",
                                          "ガラス", "金属（ステンレス）", "黒（鉄）", "芝"};
  const auto& presets = MaterialsPanel::presets();
  QCOMPARE(presets.size(), names.size());
  for (std::size_t i = 0; i < names.size(); ++i) QCOMPARE(std::string(presets[i].name), names[i]);
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const std::size_t steps = m.history().undoCount();
  std::vector<std::string> ids;
  for (int i = 0; i < static_cast<int>(names.size()); ++i) {
    QVERIFY(!MaterialsPanel::presetIcon(i).isNull());
    const auto id = f.window.addPresetMaterial(i);
    QVERIFY(id);
    ids.push_back(*id);
    const doc::Material* mat = m.document().findMaterial(*id);
    const auto& p = presets[static_cast<std::size_t>(i)];
    QCOMPARE(mat->name, std::string(p.name));
    QVERIFY(mat->color == p.color);  // the plain colour stays (fallback)
    QCOMPARE(mat->opacity, p.opacity);
    QCOMPARE(mat->roughness, p.roughness);
    if (!p.usePicture) {
      QVERIFY(!mat->texture);
      continue;
    }
    QVERIFY2(mat->texture, p.name);
    QCOMPARE(mat->texture->width, p.width);
    QCOMPARE(mat->texture->height, p.height);
    QVERIFY(!mat->texture->colorize);
    const doc::Document::Image* image = m.document().findImage(mat->texture->image);
    QVERIFY(image && !image->bytes.empty());
    QVERIFY(!QImage::fromData(QByteArray::fromStdString(image->bytes)).isNull());
  }
  QCOMPARE(m.history().undoCount(), steps + names.size());  // one step each
  const doc::Material* glass = m.document().findMaterial(ids[8]);
  QCOMPARE(glass->opacity, 0.22);
  const doc::Material* brick = m.document().findMaterial(ids[5]);
  QCOMPARE(brick->texture->width, 840.0);
  QCOMPARE(brick->texture->height, 650.0);
  // One undo takes a material back whole; redo brings it with its picture.
  QVERIFY(m.undo());
  QVERIFY(!m.document().findMaterial(ids.back()));
  QVERIFY(m.redo());
  QVERIFY(m.document().findMaterial(ids.back()) && m.document().findMaterial(ids.back())->texture);
  // Painted, saved and opened elsewhere: the same picture and size.
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  QVERIFY(m.assignMaterial({box}, ids[5]).ok());
  const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("sbr_builtin_materials.sbr"));
  QVERIFY(m.save(path.toStdString()).ok());
  doc::Modeler back;
  QVERIFY(back.load(path.toStdString()).ok());
  const doc::Material* again = back.document().findMaterial(ids[5]);
  QVERIFY(again && again->texture && again->texture->image == brick->texture->image);
  QVERIFY(back.document().findImage(again->texture->image));
  QCOMPARE(back.document().find(box)->material, ids[5]);
  if (const QString dir = qEnvironmentVariable("SBR_SHOT_DIR"); !dir.isEmpty()) {
    for (int i = 0; i < 12; ++i) {
      const doc::ObjectId b = f.box(1200.0 * (i % 4), 1200.0 * (i / 4) + 3000, 1000, 1000, 1000);
      m.assignMaterial({b}, ids[static_cast<std::size_t>(i)]);
    }
    f.vp->fitAll();
    f.vp->syncNow();
    f.vp->dumpImage(dir + QStringLiteral("/builtin_materials.png"));
  }
  // The ready-made ones added are no longer offered below the list.
  f.window.materialsPanel()->refresh(m.document(), std::nullopt);
  for (int row = 0; row < f.window.materialsPanel()->list()->count(); ++row) {
    QVERIFY(!f.window.materialsPanel()->list()->item(row)->data(Qt::UserRole + 1).isValid());
  }
}

// An existing material named like a preset takes its picture only when
// asked: same id, colour and the faces and objects it is on; a picture of
// its own is kept unless replacing it is confirmed.
void GuiPhase1::presetPictureKeepsTheMaterial() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  auto brick = m.createMaterial("レンガ", doc::Color{0.7, 0.3, 0.2});
  QVERIFY(brick.ok());
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  QVERIFY(m.assignMaterial({box}, *brick).ok());
  QVERIFY(!m.document().findMaterial(*brick)->texture);  // nothing changed by itself
  const auto index = MaterialsPanel::presetNamed("レンガ");
  QVERIFY(index);
  const std::size_t steps = m.history().undoCount();
  QVERIFY(f.window.applyPresetPicture(*brick, *index));
  const doc::Material* now = m.document().findMaterial(*brick);
  QVERIFY(now->texture && now->texture->width == 840.0 && now->texture->height == 650.0);
  QVERIFY(now->color == (doc::Color{0.7, 0.3, 0.2}));
  QCOMPARE(m.document().find(box)->material, *brick);
  QCOMPARE(m.history().undoCount(), steps + 1);
  // A picture of its own: kept when the question is answered No.
  doc::Material own = *now;
  own.texture->image = m.addTextureImage("not a real picture", "own.png");
  QVERIFY(m.editMaterial(own).ok());
  sbr::test::whenWindow(200, [] {
    if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) box->button(QMessageBox::No)->click();
  });
  QVERIFY(!f.window.applyPresetPicture(*brick, *index));
  QCOMPARE(m.document().findMaterial(*brick)->texture->image, own.texture->image);
  QVERIFY(f.window.applyPresetPicture(*brick, *index, true));  // replacing it asked for
  QVERIFY(m.document().findMaterial(*brick)->texture->image != own.texture->image);
}

// Each note's text is made as its object is synchronised (not all of them
// again on every update): hidden, shown, renamed, deleted and undone, the
// text follows; the others stay as they are.
void GuiPhase1::labelsFollowTheirNotes() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  std::vector<doc::ObjectId> notes;
  for (int k = 0; k < 20; ++k) {
    auto id = m.createText(gp_Pnt(k * 500.0, 0, 0), std::nullopt, "N" + std::to_string(k));
    QVERIFY(id.ok());
    notes.push_back(*id);
  }
  f.vp->syncNow();
  QCOMPARE(f.vp->annotationText(notes[3]), QStringLiteral("N3"));
  QVERIFY(m.setVisible(notes[3], false).ok());
  f.vp->syncNow();
  QVERIFY(f.vp->annotationText(notes[3]).isEmpty());
  QCOMPARE(f.vp->annotationText(notes[4]), QStringLiteral("N4"));
  QVERIFY(m.setVisible(notes[3], true).ok());
  f.vp->syncNow();
  QCOMPARE(f.vp->annotationText(notes[3]), QStringLiteral("N3"));
  QVERIFY(m.remove({notes[5]}).ok());
  f.vp->syncNow();
  QVERIFY(f.vp->annotationText(notes[5]).isEmpty());
  QVERIFY(m.undo());
  f.vp->syncNow();
  QCOMPARE(f.vp->annotationText(notes[5]), QStringLiteral("N5"));
  // Inside a group hidden by its tag: the text goes with it.
  auto group = m.group({notes[6], notes[7]}, "G");
  QVERIFY(group.ok());
  QVERIFY(m.setLayer(*group, "Hidden").ok());
  m.setTagVisible("Hidden", false);
  f.vp->syncNow();
  QVERIFY(f.vp->annotationText(notes[6]).isEmpty());
  m.setTagVisible("Hidden", true);
  f.vp->syncNow();
  QCOMPARE(f.vp->annotationText(notes[7]), QStringLiteral("N7"));
}

// SketchUp: hold the eraser down and sweep across lines; they are marked
// and go together on release (one undo step). A click still erases one.
void GuiPhase1::eraserDragErasesCrossedLines() {
  Fixture f;
  QVERIFY(f.setUp(1500, 1500));
  doc::Modeler& m = f.window.modeler();
  for (double y : {1000.0, 1500.0, 2000.0}) QVERIFY(m.createPolyline({gp_Pnt(500, y, 0), gp_Pnt(2500, y, 0)}).ok());
  QVERIFY(m.createPolyline({gp_Pnt(500, 3000, 0), gp_Pnt(2500, 3000, 0)}).ok());  // not crossed
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Eraser);
  const std::size_t steps = m.history().undoCount();
  const QPoint from = f.vp->toWidget(gp_Pnt(1500, 700, 0)), to = f.vp->toWidget(gp_Pnt(1500, 2300, 0));
  move(f.vp, from);
  send(f.vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
  for (int k = 1; k <= 10; ++k) {
    send(f.vp, QEvent::MouseMove, from + (to - from) * k / 10, Qt::NoButton, Qt::LeftButton);
  }
  QVERIFY2(f.window.statusText().contains(QStringLiteral("3 本")), qPrintable(f.window.statusText()));
  send(f.vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));  // only the line not crossed
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(4));
}

// Review 2026-10-23 P0-01: one stroke across two legs of the same polyline.
// Erasing the first leg rebuilds the object (new ids); the second is found
// in what the first erase made of it, and nothing outside it is touched: a
// separate line elsewhere through the second leg's point stays.
void GuiPhase1::eraserDragFollowsWhatTheLineBecame() {
  Fixture f;
  QVERIFY(f.setUp(1500, 1500));
  doc::Modeler& m = f.window.modeler();
  auto u = m.createPolyline({gp_Pnt(500, 1000, 0), gp_Pnt(2500, 1000, 0), gp_Pnt(2500, 2000, 0), gp_Pnt(500, 2000, 0)});
  QVERIFY(u.ok());
  // A separate line crossing the stroke's path far from it (not crossed).
  auto other = m.createPolyline({gp_Pnt(500, 3500, 0), gp_Pnt(2500, 3500, 0)});
  QVERIFY(other.ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Eraser);
  const std::size_t steps = m.history().undoCount();
  const QPoint from = f.vp->toWidget(gp_Pnt(1500, 700, 0)), to = f.vp->toWidget(gp_Pnt(1500, 2300, 0));
  move(f.vp, from);
  send(f.vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
  for (int k = 1; k <= 10; ++k) {
    send(f.vp, QEvent::MouseMove, from + (to - from) * k / 10, Qt::NoButton, Qt::LeftButton);
  }
  send(f.vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("2 本")), qPrintable(f.window.statusText()));
  QCOMPARE(m.history().undoCount(), steps + 1);
  // Left: the right leg of the U, and the other line untouched.
  QVERIFY(m.document().find(*other));
  double length = 0;
  for (const doc::Object& o : m.document().objects()) {
    if (o.id == *other) continue;
    GProp_GProps props;
    BRepGProp::LinearProperties(m.document().worldShape(o), props);
    length += props.Mass();
  }
  QVERIFY2(std::abs(length - 1000.0) < 1e-3, qPrintable(QString::number(length)));
}

// Wheel zoom (docs/17_wheel_zoom.md, request Z02 Z05 Z06 Z07 Z11): one
// notch divides the distance to the point under the cursor by the ratio;
// that point stays under the cursor; however the same total input is
// split, the camera ends up the same; the opposite input goes back; empty
// begin/end events do nothing; pixel-only input works and is never added
// to angle input.
void GuiPhase1::wheelZoomIsConsistentAndReversible() {
  Fixture f;
  QVERIFY(f.setUp(4000, 6000));
  f.box(0, 0, 8000, 12000, 3000);  // the request's building outline
  f.vp->syncNow();
  for (bool perspective : {true, false}) {
    doc::CameraState start;
    start.eye = {-4000, -8000, 12000};
    start.target = {4000, 6000, 3000};
    start.perspective = perspective;
    start.scale = 20000;
    f.vp->restoreCamera(start);
    f.vp->storeCamera(start);  // as the view really is
    const QPoint cursor = f.vp->toWidget(gp_Pnt(6500, 9000, 3000));  // off-centre, on the roof
    const double ratio = f.vp->wheelRatioPerNotch();

    // One notch.
    wheelAt(f.vp, cursor, QPoint(0, 120));
    doc::CameraState one;
    f.vp->storeCamera(one);
    const auto anchor = f.vp->lastWheelAnchor();
    QVERIFY(anchor);
    QCOMPARE(f.vp->lastWheelAnchorSource(), QStringLiteral("face"));
    QVERIFY2(std::abs(anchor->Z() - 3000) < 1.0, qPrintable(QString::number(anchor->Z())));
    const snap::ScreenPoint shown = f.vp->project(*anchor);
    QVERIFY2(std::hypot(shown.x - cursor.x(), shown.y - cursor.y()) <= 2.0,
             qPrintable(QStringLiteral("%1,%2 vs %3,%4").arg(shown.x).arg(shown.y).arg(cursor.x()).arg(cursor.y())));
    if (perspective) {
      const gp_Pnt eye0(start.eye[0], start.eye[1], start.eye[2]), eye1(one.eye[0], one.eye[1], one.eye[2]);
      QVERIFY(std::abs(eye0.Distance(*anchor) / eye1.Distance(*anchor) - ratio) < 1e-9);
    } else {
      QVERIFY(std::abs(start.scale / one.scale - ratio) < 1e-9);
    }

    // The same 120 split in other ways, and the pixel-only / mixed forms.
    const double tolerance = 1e-6 * 20000;
    const std::vector<std::vector<std::pair<QPoint, QPoint>>> splits = {
        std::vector<std::pair<QPoint, QPoint>>(2, {QPoint(0, 60), QPoint()}),
        std::vector<std::pair<QPoint, QPoint>>(4, {QPoint(0, 30), QPoint()}),
        std::vector<std::pair<QPoint, QPoint>>(120, {QPoint(0, 1), QPoint()}),
        std::vector<std::pair<QPoint, QPoint>>{{QPoint(0, 0), QPoint()}, {QPoint(0, 120), QPoint(0, 999)},
                                               {QPoint(0, 0), QPoint()}},
        std::vector<std::pair<QPoint, QPoint>>{{QPoint(), QPoint(0, 50)}}};
    for (const auto& split : splits) {
      f.vp->restoreCamera(start);
      for (const auto& [angle, pixel] : split) wheelAt(f.vp, cursor, angle, pixel);
      doc::CameraState after;
      f.vp->storeCamera(after);
      QVERIFY2(gap(after, one) < tolerance, qPrintable(QStringLiteral("split of %1: %2").arg(split.size()).arg(gap(after, one))));
    }
    // An empty begin / end does nothing.
    f.vp->restoreCamera(start);
    wheelAt(f.vp, cursor, QPoint(), QPoint(), Qt::ScrollBegin);
    wheelAt(f.vp, cursor, QPoint(), QPoint(), Qt::ScrollEnd);
    doc::CameraState still;
    f.vp->storeCamera(still);
    QVERIFY(gap(still, start) < tolerance);

    // Five in, five out: back where it started.
    for (int k = 0; k < 5; ++k) wheelAt(f.vp, cursor, QPoint(0, 120));
    for (int k = 0; k < 5; ++k) wheelAt(f.vp, cursor, QPoint(0, -120));
    doc::CameraState back;
    f.vp->storeCamera(back);
    QVERIFY2(gap(back, start) < tolerance, qPrintable(QString::number(gap(back, start))));
  }
}

// Request Z04 Z10: pointing at the sky zooms at the depth last used (no
// jump to the origin), keeps moving through empty space, and zooming into
// a face can be crossed: no flip, no NaN.
void GuiPhase1::wheelZoomEmptySpaceAndLimits() {
  Fixture f;
  QVERIFY(f.setUp(4000, 6000));
  f.box(0, 0, 8000, 12000, 3000);
  f.vp->syncNow();
  doc::CameraState start;
  start.eye = {4000, -20000, 2000};
  start.target = {4000, 6000, 1500};
  start.perspective = true;
  start.scale = 20000;
  f.vp->restoreCamera(start);
  f.vp->storeCamera(start);  // SetScale may adjust a perspective eye; compare the actual pose.
  const QPoint wall = f.vp->toWidget(gp_Pnt(4000, 0, 1500));
  wheelAt(f.vp, wall, QPoint(0, 120));
  QCOMPARE(f.vp->lastWheelAnchorSource(), QStringLiteral("face"));
  const gp_Pnt onWall = *f.vp->lastWheelAnchor();

  // To the sky: the depth of the wall, still under the cursor.
  const QPoint sky(f.vp->width() / 2, 10);
  wheelAt(f.vp, sky, QPoint(0, 120));
  QCOMPARE(f.vp->lastWheelAnchorSource(), QStringLiteral("depth"));
  const auto inSky = f.vp->lastWheelAnchor();
  const snap::ScreenPoint shown = f.vp->project(*inSky);
  QVERIFY(std::hypot(shown.x - sky.x(), shown.y - sky.y()) <= 2.0);
  QVERIFY2(std::abs(inSky->Y() - onWall.Y()) < 0.25 * std::abs(onWall.Y() - start.eye[1]),
           qPrintable(QString::number(inSky->Y())));
  // Empty space never stalls.
  for (int k = 0; k < 40; ++k) {
    doc::CameraState before, after;
    f.vp->storeCamera(before);
    wheelAt(f.vp, sky, QPoint(0, 120));
    f.vp->storeCamera(after);
    QVERIFY(gap(before, after) > 1.0);
  }

  // Into the wall: the camera keeps advancing through it, all finite.
  f.vp->restoreCamera(start);
  for (int k = 0; k < 60; ++k) wheelAt(f.vp, wall, QPoint(0, 120));
  doc::CameraState close;
  f.vp->storeCamera(close);
  for (double v : close.eye) QVERIFY(std::isfinite(v));
  QVERIFY2(close.eye[1] > 0, qPrintable(QString::number(close.eye[1])));
  // And out again, without reversing the viewing direction.
  for (int k = 0; k < 60; ++k) wheelAt(f.vp, wall, QPoint(0, -120));
  doc::CameraState away;
  f.vp->storeCamera(away);
  QVERIFY2(away.eye[1] < start.eye[1] + 1.0, qPrintable(QString::number(away.eye[1])));
}

// Request Z09: the wheel does not end a line in progress; the next click
// still finishes it from the first point.
void GuiPhase1::wheelZoomKeepsDrawing() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  for (int k = 0; k < 3; ++k) wheelAt(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 0)), QPoint(0, 120));
  // The direction from the new view, the length typed (pixel positions
  // after the zoom are not exact enough to click the end itself).
  move(f.vp, f.vp->toWidget(gp_Pnt(700, 0, 0)));
  type(f.vp, QStringLiteral("1000"));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const Bnd_Box box = geom::exactBounds(m.document().worldShape(m.document().objects().front()));
  double x0, y0, z0, x1, y1, z1;
  box.Get(x0, y0, z0, x1, y1, z1);
  QVERIFY2(std::abs(x0) < 1.0 && std::abs(x1 - 1000) < 1.0, qPrintable(QStringLiteral("%1 %2").arg(x0).arg(x1)));
}

// The material editor (SketchUp's 編集 tab): the colour is adjusted after
// painting (name and id stay, a drag is one undo step), a picture tiles the
// faces at its real size, opacity shows, and a copy edits separately.
void GuiPhase1::materialEditorColourTextureOpacityDuplicate() {
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(-1000, -1000, 2000, 2000, 2000);
  auto brick = m.createMaterial("レンガ", {0.63, 0.32, 0.22});
  QVERIFY(brick.ok());
  QVERIFY(m.assignMaterial({box}, *brick).ok());
  f.window.chooseMaterial(*brick);
  auto* panel = f.window.findChild<MaterialsPanel*>();
  QVERIFY(panel);
  panel->openEditor();
  MaterialEditor* editor = panel->editor();
  QCOMPARE(editor->materialId(), *brick);

  // Colour dragged in the picker: name and id stay, one undo step.
  const std::size_t steps = m.history().undoCount();
  auto* picker = editor->findChild<QColorDialog*>(QStringLiteral("materialColor"));
  QVERIFY(picker);
  for (int r : {120, 140, 160}) picker->setCurrentColor(QColor(r, 60, 40));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QCOMPARE(m.document().findMaterial(*brick)->name, std::string("レンガ"));
  QVERIFY(std::abs(m.document().findMaterial(*brick)->color.r - 160 / 255.0) < 1e-3);

  // A picture: a 2 x 2 checker of red and white, 500 mm per tile.
  QImage checker(2, 2, QImage::Format_RGB32);
  checker.setPixel(0, 0, qRgb(220, 30, 30));
  checker.setPixel(1, 1, qRgb(220, 30, 30));
  checker.setPixel(1, 0, qRgb(255, 255, 255));
  checker.setPixel(0, 1, qRgb(255, 255, 255));
  const QString png = QDir::temp().filePath(QStringLiteral("sbr_checker.png"));
  QVERIFY(checker.save(png));
  QVERIFY(f.window.setMaterialTexture(*brick, png));
  const doc::Material* withPicture = m.document().findMaterial(*brick);
  QVERIFY(withPicture->texture);
  QCOMPARE(withPicture->texture->width, 1000.0);
  QCOMPARE(withPicture->texture->height, 1000.0);  // square picture: square tile
  f.vp->syncNow();
  QVERIFY(f.vp->showsTexture(box));
  if (const QString dir = qEnvironmentVariable("SBR_SHOT_DIR"); !dir.isEmpty()) {
    f.vp->dumpImage(dir + QStringLiteral("/texture.png"));
  }

  // Opacity from the slider.
  auto sliders = editor->findChildren<QSlider*>();
  QVERIFY(!sliders.isEmpty());
  sliders.front()->setValue(40);  // the first slider is opacity
  QVERIFY(std::abs(m.document().findMaterial(*brick)->opacity - 0.4) < 1e-9);

  // Duplicate: a separate copy to change.
  const std::size_t count = m.document().materials().size();
  QVERIFY(QMetaObject::invokeMethod(editor, "duplicateRequested", Q_ARG(std::string, *brick)));
  QCOMPARE(m.document().materials().size(), count + 1);
  QVERIFY(editor->materialId() != *brick);
  QCOMPARE(m.document().findMaterial(editor->materialId())->name, std::string("レンガ 2"));
}

// The logo set (assets/branding) is built in: window icon and About box.
void GuiPhase1::brandingResourcesLoad() {
  const QPixmap icon(QStringLiteral(":/branding/app-icon-256.png"));
  QCOMPARE(icon.size(), QSize(256, 256));
  const QPixmap big(QStringLiteral(":/branding/app-icon-1024.png"));
  QCOMPARE(big.size(), QSize(1024, 1024));
  const QPixmap wordmark(QStringLiteral(":/branding/wordmark.png"));
  QVERIFY(!wordmark.isNull());
  QVERIFY(wordmark.hasAlphaChannel());
  QVERIFY(QFile::exists(QStringLiteral(SBR_SOURCE_DIR "/assets/branding/05-windows/sketchbrep-compact.ico")));
  // The regular dialog paints its whole client area and uses theme-aware
  // text rather than a dark-on-transparent raster wordmark.
  Fixture f;
  QVERIFY(f.setUp(0, 0));
  const QPalette original = QApplication::palette();
  for (bool dark : {false, true}) {
    QPalette palette = original;
    palette.setColor(QPalette::Window, dark ? QColor("#202124") : QColor("#f3f4f6"));
    palette.setColor(QPalette::WindowText, dark ? QColor("#eef0f3") : QColor("#22262e"));
    palette.setColor(QPalette::Button, palette.color(QPalette::Window));
    palette.setColor(QPalette::ButtonText, palette.color(QPalette::WindowText));
    palette.setColor(QPalette::Base, palette.color(QPalette::Window));
    palette.setColor(QPalette::Text, palette.color(QPalette::WindowText));
    QApplication::setPalette(palette);
    bool shown = false, background = false, readable = false;
    sbr::test::whenWindow(300, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog || dialog->objectName() != QStringLiteral("aboutDialog")) return;
      auto* name = dialog->findChild<QLabel*>(QStringLiteral("aboutWordmark"));
      auto* symbol = dialog->findChild<QLabel*>(QStringLiteral("aboutSymbol"));
      shown = name && symbol && name->text().contains(QStringLiteral("Sketch")) && dialog->autoFillBackground();
      readable = name && name->text().contains(palette.color(QPalette::WindowText).name());
      const auto image = dialog->grab().toImage();
      background = image.pixelColor(10, image.height() - 2).rgb() == palette.color(QPalette::Window).rgb();
      if (const QString dir = qEnvironmentVariable("SBR_SHOT_DIR"); !dir.isEmpty())
        dialog->grab().save(dir + (dark ? QStringLiteral("/about-dark.png") : QStringLiteral("/about-light.png")));
      dialog->accept();
    });
    f.window.showAbout();
    QApplication::setPalette(original);
    QVERIFY(shown);
    QVERIFY(readable);
    QVERIFY(background);
  }
}

// docs/204: the AI bridge of the windows made here gets a name of its own, before anything starts:
// with the person's app open with AI access on, a request sent by a test must not reach it.
namespace {
const bool kOwnBridgeName = [] {
  qputenv("SBR_AI_BRIDGE_NAME",
          QByteArray("sketchbrep-ai-test-") + QByteArray::number(static_cast<qint64>(QDateTime::currentMSecsSinceEpoch())));
  return true;
}();
}  // namespace

// --group K/N or alone (GuiGroups.h); alone: its limit is a time (200 ms).
SBR_GROUPED_TEST_MAIN(GuiPhase1, "openingKeepsTheWindowResponsive")
#include "test_gui.moc"


// A spline drawn last must close the same outline as a line drawn last.
void GuiPhase1::splineClosesMixedOutline_data() {
  QTest::addColumn<bool>("curveLast");
  QTest::newRow("spline-last") << true;
  QTest::newRow("line-last") << false;
}

void GuiPhase1::splineClosesMixedOutline() {
  QFETCH(bool, curveLast);
  Fixture f;
  QVERIFY(f.setUp(1500, 1000));
  auto& m = f.window.modeler();
  const std::vector<gp_Pnt> line = {gp_Pnt(0, 0, 0), gp_Pnt(0, 3000, 0), gp_Pnt(4000, 3000, 0)};
  const std::vector<gp_Pnt> curve = {gp_Pnt(4000, 3000, 0), gp_Pnt(3000, 500, 0), gp_Pnt(0, 0, 0)};
  QVERIFY(curveLast ? m.createPolyline(line).ok() : m.createCurve(curve, false).ok());
  f.vp->syncNow();
  const auto before = m.history().undoCount();
  f.window.activateTool(curveLast ? MainWindow::ToolId::Curve : MainWindow::ToolId::Line);
  for (const gp_Pnt& p : curveLast ? curve : line) click(f.vp, f.vp->toWidget(p));
  if (curveLast) QTest::keyClick(f.vp, Qt::Key_Return);
  f.vp->syncNow();
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const auto id = m.document().objects().front().id;
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Face);
  const double area = geom::area(m.document().worldShape(id));
  QVERIFY(area > 1e6);
  bool spline = false;
  for (TopExp_Explorer e(m.document().worldShape(id), TopAbs_EDGE); e.More(); e.Next())
    spline |= BRepAdaptor_Curve(TopoDS::Edge(e.Current())).GetType() == GeomAbs_BSplineCurve;
  QVERIFY(spline);
  QCOMPARE(m.history().undoCount(), before + 1);
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QCOMPARE(m.document().objects().front().kind(), doc::ObjectKind::Curve);
  QVERIFY(m.redo());
  QTemporaryDir dir;
  QVERIFY(m.save(dir.filePath("mixed.sbr").toStdString()));
  doc::Modeler loaded;
  QVERIFY(loaded.load(dir.filePath("mixed.sbr").toStdString()));
  QVERIFY(std::abs(geom::area(loaded.document().worldShape(id)) - area) < 1e-3);
  QVERIFY(m.extrude(id, 1000));
  QVERIFY(std::abs(geom::volume(m.document().worldShape(id)) - area * 1000) < 1);
}


void GuiPhase1::texturedMaterialSurvivesGeometryRebuild() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  auto& m = f.window.modeler();
  const auto box = f.box(0, 0, 2000, 2000, 2000);
  f.vp->syncNow();
  auto brick = f.window.addPresetMaterial(5);
  QVERIFY(brick);
  QVERIFY(m.assignMaterial({box}, *brick));
  f.vp->syncNow();
  QVERIFY(f.vp->showsTexture(box));
  const auto image = m.document().findMaterial(*brick)->texture->image;
  QVERIFY(m.setParameter(box, "width", 3000));
  f.vp->syncNow();
  QCOMPARE(m.document().find(box)->material, *brick);
  QCOMPARE(m.document().findMaterial(*brick)->texture->image, image);
  QVERIFY(m.document().findImage(image));
  QVERIFY(f.vp->showsTexture(box));
  QVERIFY(m.undo());
  f.vp->syncNow();
  QVERIFY(f.vp->showsTexture(box));
  QVERIFY(m.redo());
  f.vp->syncNow();
  QVERIFY(f.vp->showsTexture(box));
  // Rendering must still leave the canonical B-rep free of mesh data.
  for (TopExp_Explorer e(m.document().worldShape(box), TopAbs_FACE); e.More(); e.Next()) {
    TopLoc_Location location;
    QVERIFY(BRep_Tool::Triangulation(TopoDS::Face(e.Current()), location).IsNull());
  }
}


void GuiPhase1::arcClosesMixedOutline_data() {
  QTest::addColumn<bool>("arcLast");
  QTest::addColumn<bool>("lineMode");
  QTest::newRow("arc-last-line-mode") << true << true;
  QTest::newRow("arc-last-default-mode") << true << false;
  QTest::newRow("line-last") << false << true;
}

void GuiPhase1::arcClosesMixedOutline() {
  QFETCH(bool, arcLast);
  QFETCH(bool, lineMode);
  Fixture f;
  QVERIFY(f.setUp(3000, 1000));
  auto& m = f.window.modeler();
  const std::vector<gp_Pnt> line = {gp_Pnt(2000, 0, 0), gp_Pnt(0, 0, 0), gp_Pnt(0, 4000, 0),
                                   gp_Pnt(6000, 0, 0), gp_Pnt(4000, 0, 0)};
  if (arcLast) QVERIFY(m.createPolyline(line));
  else QVERIFY(m.createArc(gp_Pnt(4000, 0, 0), gp_Pnt(2000, 0, 0), gp::DZ(), 400, false));
  f.vp->syncNow();
  const auto before = m.history().undoCount();
  if (arcLast) {
    f.window.activateTool(MainWindow::ToolId::Arc);
    if (lineMode) QTest::keyClick(f.vp, Qt::Key_Control);
    click(f.vp, f.vp->toWidget(gp_Pnt(4000, 0, 0)));
    click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));
    move(f.vp, f.vp->toWidget(gp_Pnt(3000, -400, 0)));
    type(f.vp, QStringLiteral("400"));
  } else {
    f.window.activateTool(MainWindow::ToolId::Line);
    for (const auto& p : line) click(f.vp, f.vp->toWidget(p));
  }
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  if (arcLast && !lineMode) {
    // The documented default is an arc+chord segment face, not a loose arc.
    // Do not mistake this mode for a failed attempt to fill the surrounding outline.
    QCOMPARE(m.document().objects().size(), std::size_t(2));
    const auto& segment = m.document().objects().back();
    QCOMPARE(segment.kind(), doc::ObjectKind::Face);
    const double segmentArea = geom::area(m.document().worldShape(segment));
    QVERIFY(segmentArea > 0 && segmentArea < 1e6);
    QCOMPARE(m.history().undoCount(), before + 1);
    QVERIFY(m.undo());
    QCOMPARE(m.document().objects().size(), std::size_t(1));
    return;
  }
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const auto id = m.document().objects().front().id;
  QCOMPARE(m.document().find(id)->kind(), doc::ObjectKind::Face);
  const double area = geom::area(m.document().worldShape(id));
  QVERIFY(area > 12e6);
  QCOMPARE(m.history().undoCount(), before + 1);
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  QCOMPARE(m.document().objects().front().kind(), doc::ObjectKind::Curve);
  QVERIFY(m.redo());
  QVERIFY(m.extrude(id, 1000));
  QVERIFY(std::abs(geom::volume(m.document().worldShape(id)) - area * 1000) < 1);
}


void GuiPhase1::arcOutlineClosesAfterErasingCorner() {
  Fixture f;
  QVERIFY(f.setUp(3000, 2000));
  auto& m = f.window.modeler();
  QVERIFY(m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0), gp_Pnt(6000, 4000, 0)}));
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Arc);
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(6000, 2000, 0)));
  move(f.vp, f.vp->toWidget(gp_Pnt(5500, 500, 0)));
  // (585.79 touches both lines from exactly 2 m off the corner: a pixel off, by the size of the view, it went over one)
  type(f.vp, QStringLiteral("560"));
  f.vp->syncNow();
  QCOMPARE(m.document().objects().size(), std::size_t(2));
  f.window.activateTool(MainWindow::ToolId::Eraser);
  for (const auto& point : {gp_Pnt(5000, 1000, 0), gp_Pnt(5000, 0, 0), gp_Pnt(6000, 1000, 0)}) {
    click(f.vp, f.vp->toWidget(point));
    f.vp->syncNow();
    QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  }
  const auto before = m.history().undoCount();
  const auto open = m.document().objects().size();  // the two lines and the arc
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(6000, 4000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  f.vp->syncNow();
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  doc::ObjectId id;
  int faces = 0;
  for (const auto& o : m.document().objects()) {
    if (o.kind() == doc::ObjectKind::Face) id = o.id, ++faces;
    else QCOMPARE(o.kind(), doc::ObjectKind::Curve);  // the unused interval stays
  }
  QCOMPARE(faces, 1);
  QCOMPARE(m.history().undoCount(), before + 1);
  QVERIFY(m.undo());
  QCOMPARE(m.document().objects().size(), open);
  QVERIFY(m.redo());
  QVERIFY(m.extrude(id, 1000));
}


void GuiPhase1::curvesDividePlanarFaces_data() {
  QTest::addColumn<int>("mode");QTest::addColumn<bool>("solid");QTest::addColumn<bool>("tilted");
  for(bool solid:{false,true})for(int mode=0;mode<3;++mode)
    QTest::newRow(qPrintable(QString("%1-%2").arg(solid?"solid":"profile").arg(mode)))<<mode<<solid<<false;
  for(int mode=0;mode<3;++mode)QTest::newRow(qPrintable(QString("tilted-%1").arg(mode)))<<mode<<false<<true;
}
void GuiPhase1::curvesDividePlanarFaces() {
  QFETCH(int,mode);QFETCH(bool,solid);QFETCH(bool,tilted);Fixture f;QVERIFY(f.setUp(1000,1000));auto& m=f.window.modeler();
  const auto plane=geom::SketchPlane::fromNormal(gp_Pnt(0,0,0),tilted?gp_Dir(0,1,1):gp::DZ());
  auto face=m.createRectangle(plane,2000,2000);QVERIFY(face);
  if(solid)QVERIFY(m.extrude(*face,1000));
  const double z=solid?1000:0;
  auto point=[&](double x,double y){return plane.toWorld(x,y).Translated(gp_Vec(plane.normal)*z);};
  const auto center=point(1000,1000),eye=center.Translated(gp_Vec(plane.normal)*10000);
  doc::CameraState cam;cam.eye={eye.X(),eye.Y(),eye.Z()};cam.target={center.X(),center.Y(),center.Z()};
  cam.up={plane.yDir().X(),plane.yDir().Y(),plane.yDir().Z()};cam.scale=4000;cam.perspective=false;
  f.vp->syncNow();f.vp->restoreCamera(cam);QTest::qWait(50);const auto steps=m.history().undoCount();
  f.window.activateTool(mode==2?MainWindow::ToolId::Curve:MainWindow::ToolId::Arc);
  if(mode==1)QTest::keyClick(f.vp,Qt::Key_Control);
  click(f.vp,f.vp->toWidget(point(0,1000)));
  if(mode==2) {
    click(f.vp,f.vp->toWidget(point(500,600)));
    click(f.vp,f.vp->toWidget(point(1500,1400)));
    click(f.vp,f.vp->toWidget(point(2000,1000)));QTest::keyClick(f.vp,Qt::Key_Return);
  } else {
    click(f.vp,f.vp->toWidget(point(2000,1000)));
    move(f.vp,f.vp->toWidget(point(1000,1400)));type(f.vp,QStringLiteral("400"));
  }
  QTest::qWait(30);QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  int faces=0,curves=0;double area=0;
  for(const auto& o:m.document().objects()) {
    curves+=o.kind()==doc::ObjectKind::Curve;
    for(TopExp_Explorer e(o.shape,TopAbs_FACE);e.More();e.Next())++faces;
    if(!solid)area+=geom::area(o.shape);
  }
  QCOMPARE(faces,solid?7:2);QCOMPARE(curves,0);
  if(!solid)QVERIFY(std::abs(area-4000000)<1e-3);
  else {
    // A split in the hidden bottom face would also give seven faces.
    int top=0;for(TopExp_Explorer e(m.document().find(*face)->shape,TopAbs_FACE);e.More();e.Next()) {
      const auto f=TopoDS::Face(e.Current());gp_Pln p;if(geom::isPlanarFace(f,&p)&&std::abs(p.Location().Z()-z)<1e-6&&p.Axis().Direction().IsParallel(gp::DZ(),1e-6))++top;
    }
    QCOMPARE(top,2);
  }
  QCOMPARE(m.history().undoCount(),steps+1);QVERIFY(m.undo());QCOMPARE(m.document().objects().size(),std::size_t(1));QVERIFY(m.redo());
}

void GuiPhase1::chatGptConnectionDialogControlsBridge() {
  Fixture f;QVERIFY(f.setUp());f.window.setAiAccess(false);
  QAction* connectAction=nullptr;for(auto* action:f.window.findChildren<QAction*>())if(action->text()==QString::fromUtf8("リモートMCP接続..."))connectAction=action;
  QVERIFY(connectAction);bool started=false,copied=false;
  QTimer timer;connect(&timer,&QTimer::timeout,[&]{for(auto* widget:QApplication::topLevelWidgets())
    if(auto* dialog=qobject_cast<QDialog*>(widget);dialog&&dialog->isVisible()&&dialog->windowTitle()==QString::fromUtf8("リモートMCP接続")) {
      auto* start=dialog->findChild<QPushButton*>("chatGptStart");auto* base=dialog->findChild<QLineEdit*>("chatGptPublicBase");auto* endpoint=dialog->findChild<QLineEdit*>("chatGptEndpoint");auto* copy=dialog->findChild<QPushButton*>("chatGptCopyEndpoint");
      if(start&&base&&endpoint&&copy){start->click();started=f.window.aiBridge()->chatGptServer()&&f.window.aiBridge()->chatGptServer()->isListening();
        base->setText("https://tunnel.example");
        for(int i=0;i<30&&!copied;++i){  // another program may hold the clipboard for a moment (Windows): pressed again
          if(i)QThread::msleep(100);
          copy->click();copied=QApplication::clipboard()->text()==endpoint->text()&&endpoint->text().startsWith("https://tunnel.example/mcp/");}}
      dialog->accept();
    }});
  timer.start(10);connectAction->trigger();timer.stop();QVERIFY(started);QVERIFY(copied);
  QVERIFY(f.window.aiBridge()->chatGptServer()->isListening());f.window.setAiAccess(false);QVERIFY(!f.window.aiBridge()->chatGptServer()->isListening());
}

void GuiPhase1::toolsPaletteShowsAllAndFloats() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  auto* palette = f.window.findChild<QDockWidget*>(QStringLiteral("toolsPalette"));
  QVERIFY(palette);
  QVERIFY(palette->features().testFlag(QDockWidget::DockWidgetFloatable));
  QVERIFY(palette->features().testFlag(QDockWidget::DockWidgetMovable));
  auto buttons = palette->findChildren<QToolButton*>();
  QCOMPARE(buttons.size(), 32);  // lane trimedit: トリム・延長, 辺に点; lane mirror: 鏡像, 配列; lane stretch: 伸縮
  auto* expanded = f.window.findChild<QAction*>(QStringLiteral("expandedToolsAction"));
  QVERIFY(expanded);
  expanded->setChecked(true);
  for (auto* b : buttons) {
    QVERIFY(!b->menu());
    QCOMPARE(b->toolButtonStyle(), Qt::ToolButtonTextUnderIcon);
  }
  palette->setFloating(true);
  QTest::qWait(30);
  QVERIFY(palette->isFloating());
  expanded->setChecked(false);
  auto* content = palette->findChild<ToolPalette*>();
  QVERIFY(content);
  const QSize cell = content->cellSize();
  palette->resize(90, 200);
  QCoreApplication::processEvents();
  for (auto* button : buttons) {
    content->ensureButtonVisible(button);
    QCoreApplication::processEvents();
    QVERIFY(content->viewport()->rect().contains(button->geometry()));
    QTest::mouseClick(button, Qt::LeftButton);
    QVERIFY(button->defaultAction()->isChecked());
    QCOMPARE(button->size(), cell);
  }
  palette->resize(900, 600);
  QCoreApplication::processEvents();
  for (auto* button : buttons) QCOMPARE(button->size(), cell);
  palette->setFloating(false);
  expanded->setChecked(false);
  for (auto* b : buttons) QCOMPARE(b->toolButtonStyle(), Qt::ToolButtonIconOnly);
  expanded->setChecked(true);
  if (qEnvironmentVariableIsSet("SBR_SCREENSHOT_DIR"))
    f.window.grab().save(QDir(qEnvironmentVariable("SBR_SCREENSHOT_DIR")).filePath(QStringLiteral("tools-palette.png")));
  expanded->setChecked(false);
  auto* reset = f.window.findChild<QAction*>(QStringLiteral("resetPalettesAction"));
  QVERIFY(reset);
  reset->trigger(); QCoreApplication::processEvents();
  QVERIFY(!palette->isFloating());
  QVERIFY(palette->isVisible());
  QCOMPARE(f.window.dockWidgetArea(palette), Qt::LeftDockWidgetArea);
}

void GuiPhase1::emptyDoubleClickExitsOnlySelectionContext() {
  for (bool component : {false, true}) {
    Fixture f;
    QVERIFY(f.setUp(1000, 1000));
    auto& m = f.window.modeler();
    const auto box = f.box(0, 0, 2000, 2000, 1000);
    auto container = component ? m.makeComponent({box}, "Unit") : m.group({box});
    QVERIFY(container);
    f.vp->syncNow();
    f.vp->setStandardView(Viewport::StandardView::Top);
    f.window.activateTool(MainWindow::ToolId::Select);
    const QPoint empty(12, f.vp->height() - 12);
    QVERIFY(!f.vp->pickElement(empty));
    doc::CameraState before, after;
    f.vp->storeCamera(before);
    const auto sequence = m.document().sequence();
    doubleClick(f.vp, empty); // outside an editing context: no action or camera jump
    QVERIFY(f.window.editingGroup().empty());
    QCOMPARE(m.document().sequence(), sequence);
    f.vp->storeCamera(after);
    QVERIFY(before.eye == after.eye && before.target == after.target);

    f.window.enterGroup(*container);
    const auto editing = f.window.editingGroup();
    QVERIFY(!editing.empty());
    // A drawing tool keeps ownership of double-click to finish its line.
    f.window.activateTool(MainWindow::ToolId::Line);
    click(f.vp, QPoint(f.vp->width() - 30, 20));
    doubleClick(f.vp, QPoint(f.vp->width() - 30, 65));
    QCOMPARE(f.window.editingGroup(), editing);
    const auto contents = m.document().children(editing).size();
    QVERIFY(contents >= 2); // original body plus the drawn line

    f.window.activateTool(MainWindow::ToolId::Select);
    click(f.vp, empty); // a single empty click only clears the selection
    QCOMPARE(f.window.editingGroup(), editing);
    send(f.vp, QEvent::MouseButtonDblClick, empty, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
    send(f.vp, QEvent::MouseButtonRelease, empty, Qt::LeftButton, Qt::NoButton, Qt::ControlModifier);
    QCOMPARE(f.window.editingGroup(), editing);
    doubleClick(f.vp, empty);
    QVERIFY(f.window.editingGroup().empty());
    QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*container});
    if (component) {
      f.window.enterGroup(*container);
      QCOMPARE(m.document().children(f.window.editingGroup()).size(), contents); // edits committed on exit
      f.window.exitGroup();
    }
  }
}

void GuiPhase1::panelMotionSettlesAfterNativeDock() {
  struct RestorePalette {
    QPalette palette = QApplication::palette();
    ~RestorePalette() { QApplication::setPalette(palette); }
  } restore;
  for (bool dark : {false, true}) {
    auto palette = restore.palette;
    palette.setColor(QPalette::Window, dark ? QColor("#25272b") : QColor("#f3f4f6"));
    palette.setColor(QPalette::WindowText, dark ? QColor("#e2e5ea") : QColor("#22262e"));
    palette.setColor(QPalette::Button, palette.color(QPalette::Window));
    palette.setColor(QPalette::ButtonText, palette.color(QPalette::WindowText));
    palette.setColor(QPalette::Base, palette.color(QPalette::Window));
    palette.setColor(QPalette::Text, palette.color(QPalette::WindowText));
    QApplication::setPalette(palette);
    Fixture f;
    QVERIFY(f.setUp());
    f.window.move(30, 30);
    f.box(0, 0, 2000, 1500, 1200);
    f.vp->syncNow();
    auto* dock = f.window.findChild<PanelDock*>(QStringLiteral("propertiesDock"));
    QVERIFY(dock);
    dock->setFloating(true); dock->show(); QTest::qWait(30);
    const QRect geometry = f.vp->geometry();
    const auto sequence = f.window.modeler().document().sequence();
    const QPoint target = f.window.mapToGlobal(QPoint(geometry.center().x(), geometry.top() + 12));
    auto* title = dock->titleBarWidget();
    const auto mouse = [&](QEvent::Type type, QPoint global) {
      QMouseEvent event(type, QPointF(title->mapFromGlobal(global)), QPointF(global),
                       type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                       type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(title, &event);
      QCoreApplication::processEvents();
    };
    const auto capture = [&](const QString& phase) {
      const auto folder = qEnvironmentVariable("SBR_MOTION_CAPTURE_DIR");
      if (folder.isEmpty()) return;
      QDir().mkpath(folder);
      const QPoint origin = f.window.mapToGlobal(QPoint());
      QGuiApplication::primaryScreen()->grabWindow(0, origin.x(), origin.y(), f.window.width(), f.window.height())
          .save(folder + (dark ? "/dark-" : "/light-") + phase + ".png");
    };
    mouse(QEvent::MouseButtonPress, title->mapToGlobal(QPoint(10, 12)));
    mouse(QEvent::MouseMove, target);
    auto* guide = f.window.findChild<QWidget*>(QStringLiteral("panelDockPreview"));
    QVERIFY(guide && guide->isVisible());
    auto* motion = guide->findChild<QVariantAnimation*>(QStringLiteral("dockPreviewMotion"));
    QVERIFY(motion);
    capture(QStringLiteral("enter-0"));
    QTest::qWait(50); capture(QStringLiteral("enter-50"));
    QTRY_COMPARE(motion->state(), QAbstractAnimation::Stopped);
    capture(QStringLiteral("hold"));
    if (qEnvironmentVariableIsSet("SBR_MOTION_CAPTURE_DIR")) QTest::qWait(300);
    // Retarget near the corner: real native tooltip surfaces must overlap
    // only for the short cross-fade, without rearranging the model view.
    mouse(QEvent::MouseMove, f.window.mapToGlobal(QPoint(f.window.width() - 12, geometry.top() + 32)));
    auto* next = f.window.findChild<QWidget*>(QStringLiteral("panelDockPreview"));
    QVERIFY(next && next != guide && next->isVisible() && guide->isVisible());
    auto* nextMotion = next->findChild<QVariantAnimation*>(QStringLiteral("dockPreviewMotion"));
    QVERIFY(nextMotion);
    QTest::qWait(50); capture(QStringLiteral("switch-50"));
    QTRY_COMPARE(nextMotion->state(), QAbstractAnimation::Stopped);
    QVERIFY(!guide->isVisible());
    mouse(QEvent::MouseMove, target);
    guide = f.window.findChild<QWidget*>(QStringLiteral("panelDockPreview"));
    motion = guide->findChild<QVariantAnimation*>(QStringLiteral("dockPreviewMotion"));
    QTRY_COMPARE(motion->state(), QAbstractAnimation::Stopped);
    capture(QStringLiteral("return-hold"));
    QCOMPARE(f.vp->geometry(), geometry);
    QCOMPARE(f.window.modeler().document().sequence(), sequence);
    QSignalSpy placement(dock, &QDockWidget::topLevelChanged);
    mouse(QEvent::MouseButtonRelease, target);
    QVERIFY(!dock->isFloating());
    QCOMPARE(placement.count(), 1);
    QVERIFY(guide->isVisible());
    QCOMPARE(motion->state(), QAbstractAnimation::Running);
    capture(QStringLiteral("settle-0"));
    QTest::qWait(75); capture(QStringLiteral("settle-75"));
    QTRY_VERIFY(!guide->isVisible());
    QCOMPARE(motion->state(), QAbstractAnimation::Stopped);
    capture(QStringLiteral("done"));
    if (qEnvironmentVariableIsSet("SBR_MOTION_CAPTURE_DIR")) QTest::qWait(300);
    QCOMPARE(f.window.modeler().document().sequence(), sequence);
  }
}

void GuiPhase1::panelDragPreviewKeepsTheModelViewStill() {
  Fixture f;
  QVERIFY(f.setUp());
  QVERIFY(!f.window.dockOptions().testFlag(QMainWindow::AnimatedDocks));
  for (const auto& name : {"propertiesDock", "materialsDock", "tagsDock", "toolsPalette", "sectionToolbox"}) {
    auto* dock = f.window.findChild<PanelDock*>(QString::fromLatin1(name));
    QVERIFY(dock && dock->titleBarWidget());
  }
  auto* dock = f.window.findChild<PanelDock*>(QStringLiteral("propertiesDock"));
  dock->setFloating(true); dock->show();
  QTest::qWait(30);
  struct ResizeCounter : QObject {
    int count = 0;
    bool eventFilter(QObject*, QEvent* e) override { if (e->type() == QEvent::Resize) ++count; return false; }
  } counter;
  f.vp->installEventFilter(&counter);
  const QRect geometry = f.vp->geometry();
  const auto sequence = f.window.modeler().document().sequence();
  QWidget* title = dock->titleBarWidget();
  const auto mouse = [&](QEvent::Type type, QPoint global, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    QMouseEvent event(type, QPointF(title->mapFromGlobal(global)), QPointF(global),
                     type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                     type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, modifiers);
    QApplication::sendEvent(title, &event);
    QCoreApplication::processEvents();
  };
  mouse(QEvent::MouseButtonPress, title->mapToGlobal(QPoint(10, 12)));
  QElapsedTimer time; time.start();
  for (int i = 0; i < 120; ++i) {
    const QPoint point(geometry.center().x() + i % 60, geometry.top() + 10 + i % 12);
    mouse(QEvent::MouseMove, f.window.mapToGlobal(point));
  }
  qInfo("panel drag: 120 moves in %lld ms, %d viewport resizes", time.elapsed(), counter.count);
  QCOMPARE(counter.count, 0);
  QCOMPARE(f.vp->geometry(), geometry);
  QCOMPARE(f.window.modeler().document().sequence(), sequence);
  auto* preview = f.window.findChild<QWidget*>(QStringLiteral("panelDockPreview"));
  QVERIFY(preview && preview->isVisible());
  mouse(QEvent::MouseButtonRelease, title->mapToGlobal(QPoint(10, 12)), Qt::ControlModifier);
  QVERIFY(dock->isFloating());
  QVERIFY(!preview->isVisible());
}

void GuiPhase1::groupsAndComponentsSelectWithOutlines() {
  for (bool component : {false, true}) {
    Fixture f;
    QVERIFY(f.setUp(1000, 1000));
    auto& m = f.window.modeler();
    const auto box = f.box(0, 0, 2000, 2000, 1000);
    f.vp->syncNow();
    f.vp->setStandardView(Viewport::StandardView::Top);
    QTemporaryDir output;
    QVERIFY(output.isValid());
    const auto shot = [&](const QString& name) {
      const auto path = output.filePath(name + QStringLiteral(".png"));
      return f.vp->dumpImage(path) ? QImage(path) : QImage();
    };
    const auto bluePixels = [](const QImage& image, QRect area) {
      int count = 0;
      area = area.intersected(image.rect());
      for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x) {
          const QColor c = image.pixelColor(x, y);
          count += c.blue() > c.red() + 40 && c.blue() > c.green() + 20;
        }
      return count;
    };
    const QPoint center = f.vp->toWidget(gp_Pnt(1000, 1000, 1000));
    const qreal dpr = f.vp->devicePixelRatioF();
    const QRect interior(QPoint(qRound(center.x()*dpr) - 16, qRound(center.y()*dpr) - 16), QSize(32, 32));
    // A raw solid selected whole still shows the existing face stippling.
    f.window.setSelection({box});
    const auto raw = shot(QStringLiteral("raw"));
    QVERIFY(!raw.isNull());
    QVERIFY(bluePixels(raw, interior) > 10);

    auto container = component ? m.makeComponent({box}, "Unit") : m.group({box}, "Inner");
    QVERIFY(container);
    if (!component) {
      container = m.group({*container}, "Outer"); // nested groups must behave the same
      QVERIFY(container);
    }
    f.window.setSelection({});
    f.vp->syncNow();
    f.window.activateTool(MainWindow::ToolId::Select);
    click(f.vp, center);
    QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{*container});
    QVERIFY(f.window.elementSelection().empty());
    const auto outlined = shot(QStringLiteral("container"));
    QVERIFY(!outlined.isNull());
    QCOMPARE(bluePixels(outlined, interior), 0);
    QVERIFY(bluePixels(outlined, outlined.rect()) > 100); // visible blue outline remains

    if (!component) {
      // Both states select this leaf, but only the direct selection has dots.
      f.window.setSelection({box});
      const auto direct = shot(QStringLiteral("direct"));
      QVERIFY(bluePixels(direct, interior) > 10);
      f.window.setSelection({*container});
      QCOMPARE(bluePixels(shot(QStringLiteral("outer-again")), interior), 0);
      f.window.enterGroup(*container);
      f.window.enterGroup(m.document().find(box)->parent);
    } else {
      f.window.enterGroup(*container);
    }
    // Entering the container enables ordinary face selection, as before.
    click(f.vp, center);
    QVERIFY(!f.window.elementSelection().empty());
    const auto face = shot(QStringLiteral("face"));
    QVERIFY(bluePixels(face, interior) > 10);
    f.window.exitGroup();
  }
}

void GuiPhase1::paletteResizeKeepsBackdropAcrossViewport() {
  Fixture f;
  QVERIFY(f.setUp());
  f.vp->setStandardView(Viewport::StandardView::Front);
  auto* palette = f.window.findChild<QDockWidget*>(QStringLiteral("toolsPalette"));
  QVERIFY(palette);
  QTemporaryDir output;
  QVERIFY(output.isValid());
  for (bool perspective : {false, true}) {
    f.vp->setPerspective(perspective);
    for (int width : {350, 90, 260, 90}) {
      f.window.resizeDocks({palette}, {width}, Qt::Horizontal);
      QTest::qWait(30);
      const QString path = output.filePath(QStringLiteral("resized.png"));
      QVERIFY(f.vp->dumpImage(path));
      const QImage image(path);
      QVERIFY(!image.isNull());
      // Empty sky and ground must cover the newly exposed right edge too.
      // Use a short vertical median to ignore a thin perspective axis line;
      // the white band itself spans the entire height of the view.
      const auto backdropColor = [&image](int x, int y) {
        std::vector<int> red, green, blue;
        for (int dy = -6; dy <= 6; dy += 2) {
          const QColor c = image.pixelColor(x, y + dy);
          red.push_back(c.red()); green.push_back(c.green()); blue.push_back(c.blue());
        }
        std::sort(red.begin(), red.end()); std::sort(green.begin(), green.end()); std::sort(blue.begin(), blue.end());
        return QColor(red[3], green[3], blue[3]);
      };
      for (int y : {image.height() / 4, 3 * image.height() / 4}) {
        const QColor left = backdropColor(40, y);
        const QColor right = backdropColor(image.width() - 40, y);
        const int difference = std::abs(left.red() - right.red())
            + std::abs(left.green() - right.green()) + std::abs(left.blue() - right.blue());
        QVERIFY2(difference < 10, qPrintable(QStringLiteral("palette width=%1 perspective=%2 left=%3 right=%4")
            .arg(width).arg(perspective).arg(left.name()).arg(right.name())));
      }
    }
  }
}

void GuiPhase1::sectionToolboxControlsAreIndependentAndCached() {
  Fixture f;
  QVERIFY(f.setUp(1000, 1000));
  auto& m = f.window.modeler();
  f.box(0, 0, 2000, 2000, 2000);
  f.window.activateTool(MainWindow::ToolId::Section);
  auto* dock = f.window.findChild<QDockWidget*>(QStringLiteral("sectionToolbox"));
  QVERIFY(dock && dock->isVisible());
  QCOMPARE(dock->findChildren<QToolButton*>().size(), 4);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 1000, 2000)));
  QVERIFY(!f.vp->previewShape().IsNull());
  auto* planes = f.window.findChild<QAction*>(QStringLiteral("sectionPlanesAction"));
  auto* cuts = f.window.findChild<QAction*>(QStringLiteral("sectionCutsAction"));
  auto* fill = f.window.findChild<QAction*>(QStringLiteral("sectionFillAction"));
  QVERIFY(planes && cuts && fill);
  planes->setChecked(false); // Must also remove an unfinished insertion preview.
  QVERIFY(f.vp->previewShape().IsNull());
  QVERIFY(dynamic_cast<SelectTool*>(f.window.activeTool()));
  f.window.activateTool(MainWindow::ToolId::Section);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 1000, 2000)));
  type(f.vp, QStringLiteral("800"));
  QVERIFY(dynamic_cast<SelectTool*>(f.window.activeTool()));
  QVERIFY(f.vp->previewShape().IsNull());
  f.vp->syncNow();
  QVERIFY(f.vp->sectionCutApplied());
  QVERIFY(f.vp->sectionFillApplied());
  QVERIFY(!f.vp->sectionMarkerShape().IsNull());
  const auto largeDxf = qEnvironmentVariable("SBR_SECTION_DXF");
  if (!largeDxf.isEmpty()) {
    geom::DxfImportOptions options;
    options.allowPartial = true;
    options.groupByLayer = true;
    const auto imported = m.importDxf(largeDxf.toUtf8().toStdString(), options);
    QVERIFY2(imported.ok(), imported.ok() ? "" : imported.error().c_str());
    f.vp->syncNow(); QCoreApplication::processEvents(); f.vp->syncNow();
    qInfo("section controls with DXF: %zu imported objects", imported->size());
  }
  const auto marker = f.vp->sectionMarkerShape().TShape();
  const auto builds = f.vp->sectionMarkerBuilds();
  const auto scans = f.vp->sectionBoundsScans();
  QElapsedTimer elapsed; elapsed.start();
  for (int i = 0; i < 40; ++i) {
    planes->setChecked(false); f.vp->syncNow();
    QVERIFY(f.vp->sectionMarkerShape().IsNull());
    QVERIFY(f.vp->sectionCutApplied());
    fill->setChecked(false); f.vp->syncNow();
    QVERIFY(!f.vp->sectionFillApplied());
    QVERIFY(f.vp->sectionCutApplied());
    cuts->setChecked(false); f.vp->syncNow();
    QVERIFY(!f.vp->sectionCutApplied());
    cuts->setChecked(true); fill->setChecked(true); planes->setChecked(true);
    f.vp->syncNow();
    QVERIFY(f.vp->sectionFillApplied());
    QCOMPARE(f.vp->sectionMarkerShape().TShape().get(), marker.get());
    QCoreApplication::processEvents();
  }
  QCOMPARE(f.vp->sectionMarkerBuilds(), builds);
  QCOMPARE(f.vp->sectionBoundsScans(), scans);
  qInfo("section switches: 240 changes in %lld ms; no marker rebuild or bounds rescan", elapsed.elapsed());
  cuts->setChecked(false);
  QCoreApplication::processEvents();
  QMenu* saved = nullptr;
  for (auto* menu : f.window.findChildren<QMenu*>())
    if (menu->title().startsWith(QStringLiteral("保存済み断面"))) saved = menu;
  QVERIFY(saved);
  QVERIFY(QMetaObject::invokeMethod(saved, "aboutToShow", Qt::DirectConnection));
  QVERIFY(!saved->actions().isEmpty() && saved->actions().front()->menu());
  auto* activate = saved->actions().front()->menu()->actions().front();
  QVERIFY(!activate->isChecked());
  const auto steps = m.history().undoCount();
  activate->trigger();
  QCOMPARE(m.history().undoCount(), steps + 1);
  f.vp->syncNow();
  QVERIFY(f.vp->sectionCutApplied());
  m.undo(); f.vp->syncNow();
  QVERIFY(!f.vp->sectionCutApplied());
  m.redo(); QCoreApplication::processEvents(); f.vp->syncNow();
  QVERIFY(f.vp->sectionCutApplied());
  if (!qEnvironmentVariable("SBR_SCREENSHOT_DIR").isEmpty())
    dock->grab().save(QDir(qEnvironmentVariable("SBR_SCREENSHOT_DIR")).filePath(QStringLiteral("section-toolbox.png")));
  // Closing the toolbox is independent of all three display states.
  dock->close(); f.vp->syncNow();
  QVERIFY(f.vp->sectionCutApplied());
  planes->setChecked(false); fill->setChecked(false); f.vp->syncNow();
  const auto root = qEnvironmentVariable("SBR_SCREENSHOT_DIR");
  if (!root.isEmpty()) f.vp->dumpImage(QDir(root).filePath(QStringLiteral("section-open-no-marker.png")));
  fill->setChecked(true); f.vp->syncNow();
  if (!root.isEmpty()) {
    f.vp->dumpImage(QDir(root).filePath(QStringLiteral("section-filled-no-marker.png")));
    cuts->setChecked(false); planes->setChecked(true); f.vp->syncNow();
    f.vp->dumpImage(QDir(root).filePath(QStringLiteral("section-no-cut-marker.png")));
  }
}

void GuiPhase1::wheelZoomThroughWallKeepsOrientationAndInputConsistency() {
  // Near a surface, fractional events and reverse input remain continuous,
  // including when the retained anchor goes behind the camera.
  const gp_Pnt anchor(37, 0, -29), eye(37, -20, -29), center(37, 980, -29);
  const gp_Dir approach(0, 1, 0);
  const double ratio = wheel::kDefaultRatioPerNotch;
  const auto one = wheel::zoomThroughSurface(eye, center, anchor, approach, std::pow(ratio, 24));
  QVERIFY(one.eye.Y() > 0);
  for (int chunks : {24, 48, 2400}) {
    auto e = eye, c = center;
    for (int i = 0; i < chunks; ++i) {
      const auto pose = wheel::zoomThroughSurface(e, c, anchor, approach, std::pow(ratio, 24.0 / chunks));
      QVERIFY(pose.eye.Y() > e.Y());
      e = pose.eye; c = pose.center;
    }
    QVERIFY(e.Distance(one.eye) < 1e-7);
    QVERIFY(c.Distance(one.center) < 1e-7);
  }
  const auto reversed = wheel::zoomThroughSurface(one.eye, one.center, anchor, approach, std::pow(ratio, -24));
  QVERIFY(reversed.eye.Distance(eye) < 1e-8);
  QVERIFY(reversed.center.Distance(center) < 1e-8);
  for (double d : {10.000001, 10.0, 9.999999, 0.0, -9.999999, -10.0, -10.000001}) {
    const gp_Pnt before(0, -d, 0);
    const auto pose = wheel::zoomThroughSurface(before, before.Translated(gp_Vec(0, 1000, 0)), gp::Origin(), approach, ratio);
    QVERIFY(pose.eye.Y() > before.Y());
    const double step = pose.eye.Distance(before);
    QVERIFY(step > 1.8 && step < 2.01); // no stop or jump in the close-up zone
  }

  const auto deep = wheel::zoomThroughSurface(eye, center, anchor, approach, std::pow(ratio, 120));
  const auto deeper = wheel::zoomThroughSurface(deep.eye, deep.center, anchor, approach, ratio);
  QVERIFY(deeper.eye.Distance(deep.eye) > 80 && deeper.eye.Distance(deep.eye) < 100);
  const auto deepBack = wheel::zoomThroughSurface(deep.eye, deep.center, anchor, approach, std::pow(ratio, -120));
  QVERIFY(deepBack.eye.Distance(eye) < 1e-7);

  // A room built with the actual wall API, including both sides of a
  // 200 mm exterior wall. No opening, hidden faces or section cut.
  Fixture f;
  QVERIFY(f.setUp(2000, 2000));
  auto& m = f.window.modeler();
  QVERIFY(m.createWalls({gp_Pnt(0, 0, 0), gp_Pnt(4000, 0, 0), gp_Pnt(4000, 4000, 0),
                         gp_Pnt(0, 4000, 0), gp_Pnt(0, 0, 0)}, 200, 3000).ok());
  f.box(1750, 2000, 500, 500, 1700); // visible interior reference, behind the exterior wall
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  doc::CameraState start;
  start.eye = {2000, -1000, 1500}; start.target = {2000, 3000, 1500};
  start.perspective = true; start.scale = 4000;
  f.vp->restoreCamera(start); f.vp->storeCamera(start);
  const QPoint cursor = f.vp->toWidget(gp_Pnt(2000, -100, 1500));
  const auto steps = m.history().undoCount();
  double farStep = 0, nearStep = 1e9;
  for (int i = 0; i < 60; ++i) {
    doc::CameraState before, after;
    f.vp->storeCamera(before);
    wheelAt(f.vp, cursor, QPoint(0, 120));
    f.vp->storeCamera(after);
    QVERIFY(after.eye[1] > before.eye[1]);
    for (double v : after.eye) QVERIFY(std::isfinite(v));
    if (i == 0) farStep = after.eye[1] - before.eye[1];
    if (std::abs(before.eye[1] + 100) < 10) nearStep = std::min(nearStep, after.eye[1] - before.eye[1]);
    for (int axis = 0; axis < 3; ++axis)
      QVERIFY(std::abs((after.target[axis] - after.eye[axis]) - (start.target[axis] - start.eye[axis])) < 1e-7);
  }
  doc::CameraState inside;
  f.vp->storeCamera(inside);
  QVERIFY2(inside.eye[1] > 100 && inside.eye[1] < 3900, qPrintable(QString::number(inside.eye[1])));
  QVERIFY(inside.perspective);
  const auto interiorHit = f.vp->faceAt(cursor);
  QVERIFY(interiorHit && interiorHit->first.Y() > 1800 && interiorHit->first.Y() < 2600);
  QVERIFY(nearStep > 0 && nearStep < farStep / 10);
  QCOMPARE(m.history().undoCount(), steps);
  for (int i = 0; i < 60; ++i) wheelAt(f.vp, cursor, QPoint(0, -120));
  doc::CameraState back; f.vp->storeCamera(back);
  QVERIFY(gap(back, start) < 1e-5);
  if (qEnvironmentVariableIsSet("SBR_SCREENSHOT_DIR")) {
    f.vp->restoreCamera(inside);
    f.vp->dumpImage(QDir(qEnvironmentVariable("SBR_SCREENSHOT_DIR")).filePath(QStringLiteral("wheel-inside-walls.png")));
  }
  // One event vs fractional notches must also agree across the wall.
  f.vp->restoreCamera(start);
  wheelAt(f.vp, cursor, QPoint(0, 60 * 120));
  doc::CameraState aggregated; f.vp->storeCamera(aggregated);
  QVERIFY(gap(aggregated, inside) < 1e-5);
  f.vp->restoreCamera(start);
  for (int i = 0; i < 120; ++i) wheelAt(f.vp, cursor, QPoint(0, 60));
  doc::CameraState fractional; f.vp->storeCamera(fractional);
  QVERIFY(gap(fractional, inside) < 1e-5);
  // A user may pause just before the wall. Reacquiring its anchor must
  // still give a small, forward step rather than getting stuck or jumping.
  f.vp->restoreCamera(start);
  bool paused = false;
  for (int i = 0; i < 60; ++i) {
    doc::CameraState before, after; f.vp->storeCamera(before);
    const double remaining = -100.0 - before.eye[1];
    const bool pauseHere = !paused && remaining > 0 && remaining < 10;
    if (pauseHere) { QTest::qWait(wheel::kGestureGapMs + 50); paused = true; }
    wheelAt(f.vp, cursor, QPoint(0, 120)); f.vp->storeCamera(after);
    QVERIFY(after.eye[1] > before.eye[1]);
    if (pauseHere) QVERIFY(after.eye[1] - before.eye[1] < 5);
  }
  QVERIFY(paused);
  f.vp->storeCamera(inside);
  QVERIFY(inside.eye[1] > 100 && inside.eye[1] < 3900);
}

// docs/47: a fillet on an edge clicked in the tool, the radius typed + Enter
// (one undo step); typed again right after, the same fillet changes (still
// one step); the radius stays editable as a parameter.
void GuiPhase1::filletEdgeTypedAndRetyped() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  const double before = geom::volume(m.document().worldShape(*m.document().find(box)));
  f.window.activateTool(MainWindow::ToolId::Fillet);
  auto* tool = dynamic_cast<SurfaceTool*>(f.window.activeTool());
  QVERIFY(tool);
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 0, 1000)));  // the front top edge
  QCOMPARE(tool->picked(), std::size_t(1));
  QVERIFY(f.vp->roleShapeCount() == 1);
  QVERIFY(tool->previewOk());
  f.window.measurementBox()->setText(QStringLiteral("100"));
  QTest::keyClick(f.window.measurementBox(), Qt::Key_Return);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps + 1);
  const double r100 = geom::volume(m.document().worldShape(*m.document().find(box)));
  QVERIFY(std::abs(before - r100 - (100.0 * 100 - M_PI * 100 * 100 / 4) * 1000) < 1.0);
  f.window.measurementBox()->setText(QStringLiteral("200"));
  QTest::keyClick(f.window.measurementBox(), Qt::Key_Return);
  QTest::qWait(30);
  QCOMPARE(m.history().undoCount(), steps + 1);
  const double r200 = geom::volume(m.document().worldShape(*m.document().find(box)));
  QVERIFY(std::abs(before - r200 - (200.0 * 200 - M_PI * 200 * 200 / 4) * 1000) < 1.0);
  QVERIFY(m.undo());
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(box))) - before) < 1e-3);
}

// docs/47: Shell with the top face clicked: hollow, open at the top; Esc
// first takes the pick back.
void GuiPhase1::shellOpensClickedFace() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Shell);
  auto* tool = dynamic_cast<SurfaceTool*>(f.window.activeTool());
  QVERIFY(tool);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));  // the top
  QCOMPARE(tool->picked(), std::size_t(1));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QCOMPARE(tool->picked(), std::size_t(0));
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  type(f.vp, QStringLiteral("100"));  // typed into the view, as the user does
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const double v = geom::volume(m.document().worldShape(*m.document().find(box)));
  QVERIFY2(std::abs(v - (1e9 - 800.0 * 800 * 900)) < 10.0, qPrintable(QString::number(v, 'f', 1)));
}

// docs/47: Sweep2 - rail 1, rail 2 clicked; the curve touching both is
// taken as the profile at once (blue); Enter makes it, the curves stay.
void GuiPhase1::sweep2RolesAndTouchingProfiles() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId rail1 = *m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(3000, 0, 0)});
  const doc::ObjectId rail2 = *m.createPolyline({gp_Pnt(0, 1000, 0), gp_Pnt(3000, 1000, 0)});
  const doc::ObjectId profile = *m.createCurve({gp_Pnt(0, 0, 0), gp_Pnt(0, 500, 400), gp_Pnt(0, 1000, 0)}, false);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Sweep2);
  auto* tool = dynamic_cast<SurfaceTool*>(f.window.activeTool());
  QVERIFY(tool);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 0)));
  QCOMPARE(tool->picked(), std::size_t(1));
  QVERIFY(f.window.statusText().contains(QStringLiteral("2 本目")));
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 1000, 0)));
  QCOMPARE(tool->picked(), std::size_t(3));  // the arch touching both, taken
  QVERIFY(tool->previewOk());
  QCOMPARE(f.vp->roleShapeCount(), std::size_t(3));
  const std::size_t steps = m.history().undoCount();
  QTest::keyClick(f.vp, Qt::Key_Return);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QCOMPARE(f.window.selection().size(), std::size_t(1));
  const doc::Object* made = m.document().find(f.window.selection().front());
  QVERIFY(made && std::holds_alternative<doc::Sweep2Feature>(made->recipe.base));
  QVERIFY(m.document().find(rail1) && m.document().find(rail2) && m.document().find(profile));
}

// docs/47: Edge surface - the 4th curve clicked makes it at once.
void GuiPhase1::edgeSurfaceFourthCurveMakesIt() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const gp_Pnt a(0, 0, 0), b(1000, 0, 200), c(1000, 1000, 0), d(0, 1000, 300);
  for (const auto& [p, q] : {std::pair{a, b}, std::pair{b, c}, std::pair{c, d}, std::pair{d, a}}) {
    QVERIFY(m.createPolyline({p, q}).ok());
  }
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::EdgeSurface);
  auto* tool = dynamic_cast<SurfaceTool*>(f.window.activeTool());
  QVERIFY(tool);
  const std::size_t objects = m.document().objects().size();
  for (const auto& [p, q] : {std::pair{a, b}, std::pair{b, c}, std::pair{c, d}}) {
    click(f.vp, f.vp->toWidget(gp_Pnt((p.XYZ() + q.XYZ()) / 2)));
  }
  QCOMPARE(tool->picked(), std::size_t(3));
  QCOMPARE(m.document().objects().size(), objects);
  click(f.vp, f.vp->toWidget(gp_Pnt((d.XYZ() + a.XYZ()) / 2)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), objects + 1);
  QCOMPARE(tool->picked(), std::size_t(0));
}

// docs/47: right-click offers the operations that fit what is selected.
void GuiPhase1::contextMenuOffersSurfaceOps() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  f.window.setSelection({box});
  QMenu* menu = f.window.buildContextMenu(f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  QVERIFY(menu->findChild<QAction*>(QStringLiteral("contextFilletAction")));
  QVERIFY(menu->findChild<QAction*>(QStringLiteral("contextShellAction")));
  QVERIFY(!menu->findChild<QAction*>(QStringLiteral("contextPatchAction")));
  delete menu;
  const doc::ObjectId l1 = *m.createPolyline({gp_Pnt(3000, 0, 0), gp_Pnt(4000, 0, 0)});
  const doc::ObjectId l2 = *m.createPolyline({gp_Pnt(3000, 1000, 0), gp_Pnt(4000, 1000, 300)});
  f.vp->syncNow();
  f.window.setSelection({l1, l2});
  menu = f.window.buildContextMenu(f.vp->toWidget(gp_Pnt(3500, 0, 0)));
  QAction* edge = menu->findChild<QAction*>(QStringLiteral("contextEdgeSurfaceAction"));
  QVERIFY(edge);
  QVERIFY(!menu->findChild<QAction*>(QStringLiteral("contextFilletAction")));
  edge->trigger();
  auto* tool = dynamic_cast<SurfaceTool*>(f.window.activeTool());
  QVERIFY(tool && tool->kind() == SurfaceTool::Kind::EdgeSurface);
  QCOMPARE(tool->picked(), std::size_t(2));  // selected first: taken in
  QVERIFY(tool->previewOk());
  delete menu;
}

// docs/47 (2D): the fillet tool on a flat face: a click on the face rounds
// all its corners with the radius typed.
void GuiPhase1::filletFlatFaceCorners() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId face = *m.createRectangle(geom::SketchPlane::ground(), 1000, 1000);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Fillet);
  auto* tool = dynamic_cast<SurfaceTool*>(f.window.activeTool());
  QVERIFY(tool);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 0)));
  QVERIFY(tool->previewOk());
  type(f.vp, QStringLiteral("100"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const double a = geom::area(m.document().worldShape(*m.document().find(face)));
  QVERIFY2(std::abs(a - (1e6 - (4 - M_PI) * 100 * 100)) < 1e-3, qPrintable(QString::number(a)));
}

// AutoCAD: R typed first, then two lines clicked: joined at once by the
// arc; the R retyped right after changes it (one undo step).
void GuiPhase1::filletTwoLinesLikeAutoCad() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId a = *m.createPolyline({gp_Pnt(300, 0, 0), gp_Pnt(1000, 0, 0)});
  const doc::ObjectId b = *m.createPolyline({gp_Pnt(0, 300, 0), gp_Pnt(0, 1000, 0)});
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Fillet);
  type(f.vp, QStringLiteral("100"));
  const std::size_t steps = m.history().undoCount();
  click(f.vp, f.vp->toWidget(gp_Pnt(700, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 700, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps + 1);
  auto start = [&](const doc::ObjectId& id) { return std::get<doc::PolylineCurve>(m.document().find(id)->recipe.base).points[0]; };
  QVERIFY(start(a).Distance(gp_Pnt(100, 0, 0)) < 1e-6);
  QVERIFY(start(b).Distance(gp_Pnt(0, 100, 0)) < 1e-6);
  type(f.vp, QStringLiteral("200"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(start(a).Distance(gp_Pnt(200, 0, 0)) < 1e-6);
  QVERIFY(m.undo());
  QVERIFY(start(a).Distance(gp_Pnt(300, 0, 0)) < 1e-6);
}

// The box holds the bare number, the unit beside it; the first key typed
// replaces the value shown, in the box or in the view.
void GuiPhase1::measurementBoxUnitOutsideAndTypingReplaces() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  f.window.activateTool(MainWindow::ToolId::Fillet);
  QLineEdit* box = f.window.measurementBox();
  auto* unit = f.window.findChild<QLabel*>(QStringLiteral("measurementUnit"));
  QVERIFY(unit);
  QVERIFY(!box->text().contains(QStringLiteral("mm")));
  QCOMPARE(unit->text(), QStringLiteral("mm"));
  const QString shown = box->text();
  QVERIFY(!shown.isEmpty());
  // Clicked into the box somewhere, then typed: the old value goes.
  box->setFocus();
  box->setCursorPosition(1);
  QTest::keyClicks(box, QStringLiteral("25"));
  QCOMPARE(box->text(), QStringLiteral("25"));
  QTest::keyClick(box, Qt::Key_Escape);
  // In the view: the same.
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.activateTool(MainWindow::ToolId::Fillet);
  QTest::keyClicks(f.vp, QStringLiteral("40"));
  QCOMPARE(box->text(), QStringLiteral("40"));
  // A length shown by a drawing tool: number only, mm beside it.
  f.window.setMeasurement(QStringLiteral("長さ"), QStringLiteral("1200.0"));
  QCOMPARE(box->text(), QStringLiteral("40"));  // still typing: kept
}

// Circles, polygons and arcs drawn upright like rectangles: held to a plane
// by the arrow keys, or stood up to a point of the model off the ground.
void GuiPhase1::circlePolygonArcStandUp() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  auto normalOf = [&](const doc::ObjectId& id) {
    TopExp_Explorer x(m.document().worldShape(*m.document().find(id)), TopAbs_FACE);
    BRepAdaptor_Surface s(TopoDS::Face(x.Current()));
    return s.Plane().Axis().Direction();
  };
  auto newest = [&]() { return m.document().objects().back().id; };
  // Circle, ← (across green): stands in the red-blue plane.
  f.window.activateTool(MainWindow::ToolId::Circle);
  QTest::keyClick(f.vp, Qt::Key_Left);
  click(f.vp, f.vp->toWidget(gp_Pnt(0, 0, 0)));
  type(f.vp, QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(normalOf(newest()).IsParallel(gp::DY(), 1e-9));
  QTest::keyClick(f.vp, Qt::Key_Down);  // let go
  // Polygon, →: across red.
  f.window.activateTool(MainWindow::ToolId::Polygon);
  QTest::keyClick(f.vp, Qt::Key_Right);
  click(f.vp, f.vp->toWidget(gp_Pnt(1500, 0, 0)));
  type(f.vp, QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(normalOf(newest()).IsParallel(gp::DX(), 1e-9));
  QTest::keyClick(f.vp, Qt::Key_Down);
  // Arc, ←: start, end along red, bulge typed.
  f.window.activateTool(MainWindow::ToolId::Arc);
  QTest::keyClick(f.vp, Qt::Key_Left);
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 0, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(4000, 0, 0)));
  type(f.vp, QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const Bnd_Box arc = geom::exactBounds(m.document().worldShape(*m.document().find(newest())));
  QVERIFY2(arc.CornerMax().Z() - arc.CornerMin().Z() > 290, "the arc stands up");
  QVERIFY(arc.CornerMax().Y() - arc.CornerMin().Y() < 1e-6);
  QTest::keyClick(f.vp, Qt::Key_Down);
  // Circle stood up to the top of an upright line: the plane facing the viewer.
  QVERIFY(m.createPolyline({gp_Pnt(500, 2000, 0), gp_Pnt(500, 2000, 1000)}).ok());
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Circle);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 2000, 0)));
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 2000, 1000)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const doc::ObjectId up = newest();
  QVERIFY(m.document().find(up)->kind() == doc::ObjectKind::Face);
  QVERIFY(std::abs(normalOf(up).Z()) < 1e-9);
  QVERIFY(std::abs(std::get<doc::CircleProfile>(m.document().find(up)->recipe.base).radius - 1000) < 1e-3);
}

// ---- docs/49: items "検証待ち" in docs/20 made automatic checks ---------------

namespace {
std::optional<ElementRef> faceAt(Viewport* vp, const doc::ObjectId& id, const gp_Pnt& centre) {
  for (const ElementRef& r : vp->allElements(id)) {
    if (r.type != TopAbs_FACE) continue;
    GProp_GProps p;
    BRepGProp::SurfaceProperties(vp->elementShape(r), p);
    if (p.CentreOfMass().Distance(centre) < 1e-3) return r;
  }
  return std::nullopt;
}
}  // namespace

// PULL-01: a face selected first, then P: the push / pull takes that face
// (typed distance + Enter), nothing to pick again.
void GuiPhase1::verifyPull01PreselectedFace() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  const auto top = faceAt(f.vp, box, gp_Pnt(500, 500, 1000));
  QVERIFY(top);
  f.window.setElementSelection({*top});
  f.window.activateTool(MainWindow::ToolId::PushPull);
  type(f.vp, QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(*m.document().find(box)));
  QVERIFY2(std::abs(b.CornerMax().Z() - 1500) < 1e-6, qPrintable(QString::number(b.CornerMax().Z())));
}

// SHAPE-01: the camera turned while a line is being drawn on a wall: the
// line stays on the wall's plane (does not drop to the ground).
void GuiPhase1::verifyShape01OrbitWhileDrawing() {
  Fixture f;
  QVERIFY(f.setUp(2000, 0));
  doc::Modeler& m = f.window.modeler();
  f.box(0, 0, 4000, 200, 3000);
  f.window.activateTool(MainWindow::ToolId::Line);
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 0, 1000)));  // on the wall's front face
  doc::CameraState cam;
  cam.eye = {2000 - 9000, -7000, 6000};
  cam.target = {2000, 0, 1000};
  cam.up = {0, 0, 1};
  cam.perspective = false;
  cam.scale = 16000;
  f.vp->restoreCamera(cam);  // orbited mid-line
  QTest::qWait(50);
  click(f.vp, f.vp->toWidget(gp_Pnt(2500, 0, 2000)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QTest::qWait(30);
  const doc::Object& line = m.document().objects().back();
  QCOMPARE(line.kind(), doc::ObjectKind::Curve);
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(line));
  QVERIFY2(std::abs(b.CornerMin().Y()) < 1e-6 && std::abs(b.CornerMax().Y()) < 1e-6,
           qPrintable(QStringLiteral("y %1..%2").arg(b.CornerMin().Y()).arg(b.CornerMax().Y())));
  QVERIFY(b.CornerMax().Z() > 1500);
}

// CLIP-05: pasting, then Esc or another tool: nothing is left behind and
// no undo step is made; pasting twice places two copies.
void GuiPhase1::verifyClip05PasteEscLeavesNothing() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 500, 500, 500);
  f.vp->syncNow();
  f.window.setSelection({box});
  QVERIFY(f.window.copySelection());
  const std::size_t objects = m.document().objects().size();
  const std::size_t steps = m.history().undoCount();
  f.window.paste();
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));
  QTest::keyClick(f.vp, Qt::Key_Escape);
  QCOMPARE(m.document().objects().size(), objects);
  QCOMPARE(m.history().undoCount(), steps);
  QVERIFY(f.vp->previewShape().IsNull());
  f.window.paste();
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 0)));
  f.window.activateTool(MainWindow::ToolId::Line);  // another tool
  QCOMPARE(m.document().objects().size(), objects);
  QCOMPARE(m.history().undoCount(), steps);
  for (const double x : {2000.0, 3000.0}) {
    f.window.paste();
    click(f.vp, f.vp->toWidget(gp_Pnt(x, 0, 0)));
  }
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(), objects + 2);
}

// CAM-05: parallel <-> perspective changes only the view: the model, its
// history and the unsaved flag stay as they were.
void GuiPhase1::verifyCam05ProjectionKeepsModel() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  const double volume = geom::volume(m.document().worldShape(*m.document().find(box)));
  const std::size_t steps = m.history().undoCount();
  const auto revision = m.history().revision();
  for (const bool perspective : {true, false, true}) {
    f.vp->setPerspective(perspective);
    QTest::qWait(20);
    QCOMPARE(f.vp->isPerspective(), perspective);
  }
  QCOMPARE(m.history().undoCount(), steps);
  QCOMPARE(m.history().revision(), revision);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(box))) - volume) < 1e-6);
}

// GUIDE-03: guides cleared at once; lines and the grid stay; one undo
// brings the guides back.
void GuiPhase1::verifyGuide03ClearGuidesKeepsLines() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId line = *m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(1000, 0, 0)});
  const doc::ObjectId g1 = *m.createGuide(gp_Pnt(0, 0, 0), gp::DX());
  const doc::ObjectId g2 = *m.createGuide(gp_Pnt(0, 500, 0), gp::DY());
  f.vp->syncNow();
  QVERIFY(m.clearGuides());
  QVERIFY(!m.document().find(g1) && !m.document().find(g2));
  QVERIFY(m.document().find(line));
  QVERIFY(m.undo());
  QVERIFY(m.document().find(g1) && m.document().find(g2) && m.document().find(line));
}

// LOOK-04: an open face shows which side is which and can be turned over;
// undo turns it back.
void GuiPhase1::verifyLook04ReverseOpenFace() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId face = *m.createRectangle(geom::SketchPlane::ground(), 1000, 1000);
  f.vp->syncNow();
  auto normalZ = [&] {
    TopExp_Explorer x(m.document().worldShape(*m.document().find(face)), TopAbs_FACE);
    const auto n = geom::planarFaceNormal(TopoDS::Face(x.Current()));
    return n ? n->Z() : 0.0;
  };
  const double before = normalZ();
  QVERIFY(std::abs(before) > 0.99);
  QVERIFY(m.reverseFaces({face}));
  QVERIFY(std::abs(normalZ() + before) < 1e-9);
  QVERIFY(m.undo());
  QVERIFY(std::abs(normalZ() - before) < 1e-9);
}

// LINE-03: an outline left open by a small gap (0.5 mm) is not closed into
// a face by itself; the lines are kept as they were drawn.
void GuiPhase1::verifyLine03GapStaysLines() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(1000, 0, 0), gp_Pnt(1000, 1000, 0), gp_Pnt(0, 1000, 0),
                            gp_Pnt(0, 0.5, 0)})
              .ok());
  f.vp->syncNow();
  for (const doc::Object& o : m.document().objects()) QVERIFY(o.kind() != doc::ObjectKind::Face);
  QCOMPARE(m.document().objects().size(), std::size_t(1));
  const auto& points = std::get<doc::PolylineCurve>(m.document().objects().front().recipe.base).points;
  QCOMPARE(points.size(), std::size_t(5));
  QVERIFY(points.back().Distance(gp_Pnt(0, 0.5, 0)) < 1e-9);
}

// PULL-03: dragging a face up to a corner of another solid: the height
// becomes exactly that corner's (not where the cursor happens to be).
void GuiPhase1::verifyPull03UpToAnotherPoint() {
  Fixture f;
  QVERIFY(f.setUp(1000, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId low = f.box(0, 0, 1000, 1000, 1000);
  f.box(2000, 0, 1000, 1000, 1700);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  move(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 1700)));  // the tall one's corner
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 0, 1700)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const Bnd_Box b = geom::exactBounds(m.document().worldShape(*m.document().find(low)));
  QVERIFY2(std::abs(b.CornerMax().Z() - 1700) < 1e-6, qPrintable(QString::number(b.CornerMax().Z())));
}

// CLIP-06: a copy pasted keeps its material and tag.
void GuiPhase1::verifyClip06PasteKeepsMaterialAndTag() {
  Fixture f;
  QVERIFY(f.setUp(1500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 500, 500, 500);
  const std::string red = *m.createMaterial("Red", doc::Color{0.9, 0.1, 0.1});
  QVERIFY(m.assignMaterial({box}, red));
  QVERIFY(m.setLayer(box, "Walls"));
  f.vp->syncNow();
  f.window.setSelection({box});
  QVERIFY(f.window.copySelection());
  f.window.paste();
  click(f.vp, f.vp->toWidget(gp_Pnt(2500, 0, 0)));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  const doc::Object& copy = m.document().objects().back();
  QVERIFY(copy.id != box);
  QCOMPARE(copy.material, red);
  QCOMPARE(copy.layer, std::string("Walls"));
}

// GROUP-02: editing inside a group, a face pulled where it touches a solid
// outside: only the one inside changes.
void GuiPhase1::verifyGroup02InsideLeavesOutsideAlone() {
  Fixture f;
  QVERIFY(f.setUp(1000, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId inside = f.box(0, 0, 1000, 1000, 1000);
  const doc::ObjectId outside = f.box(1000, 0, 1000, 1000, 1000);  // touching it
  const doc::ObjectId group = *m.group({inside});
  f.vp->syncNow();
  const double before = geom::volume(m.document().worldShape(*m.document().find(outside)));
  f.window.enterGroup(group);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::PushPull);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  move(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1300)));
  type(f.vp, QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(), qPrintable(f.window.lastError()));
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(inside))) - 1.3e9) < 1.0);
  QVERIFY(std::abs(geom::volume(m.document().worldShape(*m.document().find(outside))) - before) < 1e-6);
  QCOMPARE(m.document().find(outside)->parent, std::string());
}

// docs/50: File > 2D drawings: plan / section / elevation previewed, the
// scale and paper follow, frame on and off, written as PDF, DXF and JWW.
void GuiPhase1::drawingDialogPlanSectionElevationAndExport() {
  Fixture f;
  QVERIFY(f.setUp(3000, 2000));
  doc::Modeler& m = f.window.modeler();
  QVERIFY(m.createGridLines(gp_Pnt(0, 0, 0), {6000}, {4000}));
  f.box(-100, -100, 200, 200, 3000);
  f.box(5900, 3900, 200, 200, 3000);
  QVERIFY(m.setLevels({{"", "1FL", 0.0}, {"", "2FL", 3000.0}}));
  f.vp->syncNow();
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("exportDrawingAction")));
  DrawingDialog dialog(m.document(), &f.window);
  dialog.show();
  QVERIFY(QTest::qWaitForWindowExposed(&dialog));
  dialog.refreshNow();
  QVERIFY2(dialog.sheet().has_value(), qPrintable(dialog.lastError()));
  QCOMPARE(dialog.sheet()->paper, std::string("A4"));
  auto* preview = dialog.findChild<QLabel*>(QStringLiteral("drawingPreview"));
  QVERIFY(preview && !preview->pixmap().isNull());
  auto* name = dialog.findChild<QLineEdit*>(QStringLiteral("drawingName"));
  QVERIFY(name->text().contains(QStringLiteral("平面図")));
  // 1:20: the same view laid out again on more paper.
  auto* scale = dialog.findChild<QComboBox*>(QStringLiteral("drawingScale"));
  scale->setCurrentIndex(scale->findData(20));
  dialog.refreshNow();
  QCOMPARE(dialog.sheet()->scale, 20.0);
  QVERIFY(dialog.sheet()->paper != std::string("A4"));
  scale->setCurrentIndex(scale->findData(100));
  // A section along a grid axis: levels and the axes standing up.
  auto* kind = dialog.findChild<QComboBox*>(QStringLiteral("drawingKind"));
  kind->setCurrentIndex(1);
  auto* position = dialog.findChild<QComboBox*>(QStringLiteral("drawingPosition"));
  const int y1 = position->findText(QStringLiteral("Y1通り"));
  QVERIFY(y1 >= 0);
  position->setCurrentIndex(y1);
  dialog.refreshNow();
  QVERIFY2(dialog.sheet().has_value(), qPrintable(dialog.lastError()));
  QVERIFY(name->text().contains(QStringLiteral("断面図")));
  // docs/355: a level's line may stop short of words it passes (in pieces): the levels counted by their heights.
  std::set<long long> levelHeights;
  for (const draw::Item& i : dialog.sheet()->items)
    if (i.pen == draw::Pen::Level && i.kind == draw::Item::Kind::Line) levelHeights.insert(std::llround(i.points.front().Y()));
  QCOMPARE(static_cast<int>(levelHeights.size()), 2);
  // An elevation, without the frame.
  kind->setCurrentIndex(2);
  dialog.findChild<QCheckBox*>(QStringLiteral("drawingFrame"))->setChecked(false);
  dialog.refreshNow();
  QVERIFY2(dialog.sheet().has_value(), qPrintable(dialog.lastError()));
  for (const draw::Item& i : dialog.sheet()->items) QVERIFY(i.pen != draw::Pen::Frame);
  // Written in each format.
  QTemporaryDir dir;
  for (const QString ext : {QStringLiteral("pdf"), QStringLiteral("dxf"), QStringLiteral("jww")}) {
    const QString path = dir.filePath(QStringLiteral("drawing.") + ext);
    const Status s = dialog.exportTo(path);
    QVERIFY2(s, s.message().c_str());
    QVERIFY(QFileInfo(path).size() > 100);
  }
  QFile pdf(dir.filePath(QStringLiteral("drawing.pdf")));
  QVERIFY(pdf.open(QIODevice::ReadOnly));
  QVERIFY(pdf.read(5) == "%PDF-");
  // Printing: the printer takes the sheet's paper and prints at real size;
  // on a smaller paper it is shrunk and says so.
  QVERIFY(dialog.findChild<QPushButton*>(QStringLiteral("drawingPrintButton")));
  {
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    setUpPrinter(*dialog.sheet(), printer);
    QCOMPARE(printer.pageLayout().orientation(), QPageLayout::Landscape);
    const QSizeF mm = printer.pageLayout().fullRect(QPageLayout::Millimeter).size();
    QVERIFY(std::abs(mm.width() - dialog.sheet()->paperWidth) < 1.0);
    QVERIFY(std::abs(mm.height() - dialog.sheet()->paperHeight) < 1.0);
    printer.setOutputFileName(dir.filePath(QStringLiteral("printed.pdf")));
    bool scaled = true;
    const Status s = dialog.printTo(printer, &scaled);
    QVERIFY2(s, s.message().c_str());
    QVERIFY(!scaled);
    QVERIFY(QFileInfo(dir.filePath(QStringLiteral("printed.pdf"))).size() > 100);
  }
  {
    QPrinter printer(QPrinter::HighResolution);
    setUpPrinter(*dialog.sheet(), printer);
    printer.setPageSize(QPageSize(QPageSize::A6));
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(dir.filePath(QStringLiteral("small.pdf")));
    bool scaled = false;
    QVERIFY(dialog.printTo(printer, &scaled));
    QVERIFY(scaled);
  }
  // In the background: a change starts the view on another thread, the
  // dialog stays usable, the result comes in by itself. The model changed
  // meanwhile (as the AI may) does not reach the drawing being made.
  const int jobsBefore = dialog.jobsStarted();
  kind->setCurrentIndex(0);
  f.box(9000, 0, 500, 500, 3000);
  // Started on the other thread (it may already be done when looked at).
  QTRY_VERIFY_WITH_TIMEOUT(dialog.jobsStarted() > jobsBefore, 3000);
  QVERIFY(dialog.isEnabled());
  QTRY_VERIFY_WITH_TIMEOUT(!dialog.computing(), 30000);
  QVERIFY2(dialog.sheet().has_value(), qPrintable(dialog.lastError()));
  QVERIFY(name->text().contains(QStringLiteral("平面図")));
  const auto cutObjects = [&] {
    int n = 0;
    for (const draw::Item& i : dialog.sheet()->items) n += i.pen == draw::Pen::Cut;
    return n;
  };
  const int cutsBefore = cutObjects();
  // A new dialog sees the new box.
  DrawingDialog fresh(m.document(), &f.window);
  fresh.findChild<QComboBox*>(QStringLiteral("drawingScale"))->setCurrentIndex(scale->currentIndex());
  fresh.refreshNow();
  QVERIFY2(fresh.sheet().has_value(), qPrintable(fresh.lastError()));
  int freshCuts = 0;
  for (const draw::Item& i : fresh.sheet()->items) freshCuts += i.pen == draw::Pen::Cut;
  QVERIFY2(freshCuts > cutsBefore, qPrintable(QStringLiteral("%1 %2").arg(freshCuts).arg(cutsBefore)));
  // docs/130: a wall with a window; the door and window schedule beside the plan on its sheet.
  {
    const auto walls = m.createWalls({gp_Pnt(0, 6000, 0), gp_Pnt(4000, 6000, 0)}, 120, 2400, 0);
    QVERIFY(walls);
    QVERIFY(m.placeOpenings(walls->front(), gp_Dir(0, -1, 0), 1, 900, 1200, 900));
    DrawingDialog withTables(m.document(), &f.window);
    auto* openings = withTables.findChild<QCheckBox*>(QStringLiteral("drawingTableOpenings"));
    auto* finishes = withTables.findChild<QCheckBox*>(QStringLiteral("drawingTableFinishes"));
    QVERIFY(openings && finishes);
    withTables.refreshNow();
    QVERIFY2(withTables.sheet().has_value(), qPrintable(withTables.lastError()));
    auto titles = [&](const QString& which) {
      int n = 0;
      for (const draw::Item& i : withTables.sheet()->items) n += i.kind == draw::Item::Kind::Text && QString::fromStdString(i.text) == which;
      return n;
    };
    QCOMPARE(titles(QStringLiteral("建具表")), 0);
    openings->setChecked(true);
    finishes->setChecked(true);  // nothing in it here: not put on the sheet
    withTables.refreshNow();
    QVERIFY2(withTables.sheet().has_value(), qPrintable(withTables.lastError()));
    QCOMPARE(titles(QStringLiteral("建具表")), 1);
    QCOMPARE(titles(QStringLiteral("仕上げ表")), 0);
  }
}

// docs/261 (checklist 9-3): with nothing saved yet, AI 連携 > AI に別名保存を許可 starts ON and
// the bridge allows save_copy; turning it off is remembered.
void GuiPhase1::aiSaveCopyIsOnByDefault() {
  QSettings().remove("ai/allowSaveCopy");
  {
    Fixture f;
    QVERIFY(f.setUp(500, 500));
    auto* action = f.window.findChild<QAction*>(QStringLiteral("aiSaveCopyAction"));
    QVERIFY(action);
    QVERIFY(action->isCheckable());
    QVERIFY(action->isChecked());
    action->setChecked(false);
  }
  QCOMPARE(QSettings().value("ai/allowSaveCopy", true).toBool(), false);
  {
    Fixture f;
    QVERIFY(f.setUp(500, 500));
    QVERIFY(!f.window.findChild<QAction*>(QStringLiteral("aiSaveCopyAction"))->isChecked());
  }
  QSettings().remove("ai/allowSaveCopy");
}

// File > recent files: saved and opened files, newest first; one click
// opens it again; missing files are not offered.
void GuiPhase1::recentFilesReopen() {
  QSettings().remove("file/recent");
  QTemporaryDir dir;
  const QString a = dir.filePath(QStringLiteral("a.sbr")), b = dir.filePath(QStringLiteral("b.sbr"));
  {
    Fixture f;
    QVERIFY(f.setUp(500, 500));
    f.box(0, 0, 1000, 1000, 1000);
    QVERIFY(f.window.saveFile(a));
    f.box(2000, 0, 500, 500, 500);
    QVERIFY(f.window.saveFile(b));
    QCOMPARE(f.window.recentFiles(), (QStringList{QFileInfo(b).absoluteFilePath(), QFileInfo(a).absoluteFilePath()}));
  }
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  auto* menu = f.window.findChild<QMenu*>(QStringLiteral("recentFilesMenu"));
  QVERIFY(menu);
  emit menu->aboutToShow();
  QAction* second = nullptr;
  for (QAction* x : menu->actions()) {
    if (x->text().contains(QStringLiteral("a.sbr"))) second = x;
  }
  QVERIFY(second);
  second->trigger();
  QTest::qWait(50);
  QCOMPARE(f.window.modeler().document().objects().size(), std::size_t(1));
  QCOMPARE(f.window.recentFiles().front(), QFileInfo(a).absoluteFilePath());
  QFile::remove(b);
  QCOMPARE(f.window.recentFiles().size(), 1);
  QSettings().remove("file/recent");
}

// docs/51: the help window's topics and search, the record of recent actions
// and the report a crash writes, and the bug report dialog.
void GuiPhase1::helpWindowAndCrashLog() {
  QTemporaryDir logs;
  installCrashLog(logs.path());
  QCOMPARE(crashLogDirectory(), logs.path());
  Fixture f;
  QVERIFY(f.setUp(500, 500));

  // Help: every topic is embedded, a topic can be opened, search narrows.
  f.window.showHelp(QStringLiteral("keys"));
  HelpWindow* help = f.window.helpWindow();
  QVERIFY(help);
  QVERIFY(help->isVisible());
  QCOMPARE(help->topicIds().size(), 12);
  QCOMPARE(help->currentTopic(), QStringLiteral("keys"));
  auto* text = help->findChild<QTextBrowser*>(QStringLiteral("helpText"));
  QVERIFY(text);
  QVERIFY(text->toPlainText().contains(QStringLiteral("プッシュ/プル")));
  help->search(QStringLiteral("JWW"));
  QVERIFY(help->visibleTopicCount() >= 1);
  QVERIFY(help->visibleTopicCount() < 12);
  help->search(QStringLiteral("zzzz-not-in-help"));
  QCOMPARE(help->visibleTopicCount(), 0);
  help->search(QString());
  QCOMPARE(help->visibleTopicCount(), 12);
  QVERIFY(help->showTopic(QStringLiteral("construction_timber")));
  // Lane persona1b (F-04): the help's guide names the sections (105×105), not their ids (TIMBER-105x105).
  QVERIFY(text->toPlainText().contains(QStringLiteral("105×105")));
  QVERIFY(!text->toPlainText().contains(QStringLiteral("TIMBER-105x105")));
  QVERIFY(text->toPlainText().contains(QStringLiteral("目安")));
  QVERIFY(text->toPlainText().contains(QStringLiteral("2900")));
  const std::string patch = R"({"source":{"name":"GUI test","version":"1","date":"2026-11-04","url":"https://example.org"},"normative":"user","presets":{"entries":{"module":{"value":987}}}})";
  QVERIFY(f.window.modeler().setConstructionOverrides("timber", patch));
  QTRY_VERIFY(text->toPlainText().contains(QStringLiteral("987")));
  f.window.modeler().history().undo();
  QTRY_VERIFY(!text->toPlainText().contains(QStringLiteral("987")));
  QVERIFY(help->showTopic(QStringLiteral("trouble")));
  QVERIFY(text->toPlainText().contains(QStringLiteral("不具合")));
  help->close();

  // Recent actions: tools and edits.
  f.window.activateTool(MainWindow::ToolId::Rectangle);
  f.box(0, 0, 1000, 1000, 1000);
  QTest::qWait(50);
  const QString actions = recentActivity().join(QLatin1Char('\n'));
  QVERIFY2(actions.contains(QStringLiteral("tool: ")), qPrintable(actions));
  QVERIFY2(actions.contains(QStringLiteral("edit: ")), qPrintable(actions));

  // The report a crash would write.
  const QString report = writeCrashReportForTest("test failure");
  QFile file(report);
  QVERIFY(file.open(QIODevice::ReadOnly));
  const QString written = QString::fromUtf8(file.readAll());
  QVERIFY(written.contains(QStringLiteral("SketchBRep")));
  QVERIFY(written.contains(QStringLiteral("Failure: test failure")));
  QVERIFY(written.contains(QStringLiteral("Last actions")));
  QVERIFY(written.contains(QStringLiteral("edit: ")));
  file.close();

  // Reports from earlier sessions are told once; this session's is not.
  QSettings().remove("crash/seen");
  QVERIFY(takeNewCrashReports().isEmpty());
  QSettings().remove("crash/seen");
  QFile old(QDir(logs.path()).filePath(QStringLiteral("crash-20000101-000000.txt")));
  QVERIFY(old.open(QIODevice::WriteOnly));
  old.write("SketchBRep crash report\n");
  old.close();
  QCOMPARE(takeNewCrashReports().size(), 1);
  QVERIFY(takeNewCrashReports().isEmpty());

  // The bug report dialog shows the version and the recent actions.
  BugReportDialog dialog(&f.window);
  auto* info = dialog.findChild<QPlainTextEdit*>(QStringLiteral("bugReportInfo"));
  QVERIFY(info);
  QVERIFY(info->toPlainText().contains(QStringLiteral("SketchBRep")));
  QVERIFY(info->toPlainText().contains(QStringLiteral("tool: ")));
  auto* copy = dialog.findChild<QPushButton*>(QStringLiteral("copyBugReport"));
  QVERIFY(copy);
  for (int i = 0; i < 30; ++i) {  // another program may hold the clipboard for a moment (Windows): pressed again
    copy->click();
    if (QApplication::clipboard()->text() == info->toPlainText()) break;
    QTest::qWait(100);
  }
  QCOMPARE(QApplication::clipboard()->text(), info->toPlainText());

  // After a crash, the next start says where the report is.
  bool told = false;
  sbr::test::whenWindow(200, [&told] {
    auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
    if (!box) return;
    told = box->informativeText().contains(QStringLiteral("crash-"));
    box->button(QMessageBox::Close)->click();
  });
  f.window.reportPreviousCrash({old.fileName()});
  QVERIFY(told);
  QSettings().remove("crash/seen");
}

void GuiPhase1::timberStairwellRegenerationMatchesDialogAndExports() {
  using nlohmann::json;
  try {
    Fixture f;
    QVERIFY(f.setUp(7280, 5460));
    auto& m = f.window.modeler();
    const auto made = m.generateFrame(
        R"({"inputs":{"x_bays":8,"y_bays":6,"roof_angle":30,"second_floor":{"x":[0,6],"y":[0,4]},"columns":[[2,2]],"floor_openings":[{"storey":2,"x":[2,4],"y":[1,3]}],"braces":[{"storey":1,"from":[0,0],"to":[1,0]}]}})");
    QVERIFY2(made, made.error().c_str());
    const auto frame = json::parse(*made).at("frame").get<std::string>();
    f.window.setSelection({frame});
    auto* action = f.window.findChild<QAction*>(QStringLiteral("timberFrameAction"));
    QVERIFY(action);
    bool seen = false;
    sbr::test::whenWindow(100, [&] {
      auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      auto* range = dialog->findChild<QCheckBox*>(QStringLiteral("timberSecondFloorRange"));
      auto* slope = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("timberRoofPitch"));
      auto* holes = dialog->findChild<QTableWidget*>(QStringLiteral("timberFloorOpenings"));
      auto* preview = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
      if (!range || !slope || !holes || !preview || holes->rowCount() != 1) {
        dialog->reject();
        return;
      }
      seen = true;
      range->setChecked(false);
      slope->setValue(5);
      qobject_cast<QSpinBox*>(holes->cellWidget(0, 2))->setValue(5);
      const auto capture = qEnvironmentVariable("SBR_WORKFLOW_FORM_CAPTURE");
      if (!capture.isEmpty()) {
        if (auto* scroll = dialog->findChild<QScrollArea*>()) scroll->ensureWidgetVisible(holes);
        dialog->grab().save(capture);
      }
      preview->click();
    });
    action->trigger();
    QVERIFY(seen);
    QVERIFY2(f.window.hasPendingProposal(), qPrintable(f.window.lastError()));
    f.window.applyProposal();
    QVERIFY2(!f.window.hasPendingProposal(), qPrintable(f.window.lastError()));
    const auto& group = std::get<doc::GroupNode>(m.document().find(frame)->recipe.base);
    const auto inputs = json::parse(group.constructionFrame).at("inputs");
    QVERIFY(!inputs.contains("second_floor"));
    QVERIFY(!inputs.contains("roof_angle"));
    QCOMPARE(inputs.at("roof_pitch").get<double>(), 5.0);
    QCOMPARE(inputs.at("floor_openings")[0].at("x")[1].get<int>(), 5);
    QCOMPARE(inputs.at("braces").size(), std::size_t(1));
    QCOMPARE(inputs.at("columns").size(), std::size_t(1));
    int sheets = 0;  // lane ownerans1: the joistless floors' sheets (the 1st floor's joists carry the stacked 12 mm board too)
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "floor_sheathing" && o.attributes.count("frame_key") &&
          o.attributes.at("frame_key").size() > 4 && o.attributes.at("frame_key").compare(o.attributes.at("frame_key").size() - 4, 4, "/ply") == 0)
        ++sheets;
    QCOMPARE(sheets, 42);
    const auto spec = draw::framingView(m.document(), "second_floor");
    QVERIFY(spec);
    const auto view = draw::makeView(m.document(), *spec);
    QVERIFY(view);
    draw::SheetSpec page;
    page.scale = 30;
    const auto sheet = draw::layoutSheet(*view, page);
    QVERIFY(sheet);
    QTemporaryDir dir;
    const auto pdf = qEnvironmentVariable("SBR_WORKFLOW_PDF_CAPTURE", dir.filePath("stairwell.pdf"));
    QVERIFY(writePdf(*sheet, pdf));
    QVERIFY(QFileInfo(pdf).size() > 1000);
    const auto imagePath = qEnvironmentVariable("SBR_WORKFLOW_PLAN_CAPTURE");
    if (!imagePath.isEmpty()) {
      QImage image(1500, 1050, QImage::Format_RGB32);
      image.fill(Qt::white);
      QPainter painter(&image);
      renderSheet(painter, *sheet, QRectF(0, 0, 1500, 1050));
      painter.end();
      QVERIFY(image.save(imagePath));
    }
    // docs/290: a frame elevation from the drawing set. SBR_FRAME_ELEVATION_PNG: where to save it.
    const auto elevationPath = qEnvironmentVariable("SBR_FRAME_ELEVATION_PNG");
    if (!elevationPath.isEmpty()) {
      const auto set = doc::drawingSet(m.document(), {});
      QVERIFY(set.ok());
      std::size_t at = set->names.size();
      for (std::size_t i = 0; i < set->names.size(); ++i)
        if (set->names[i].find("通り軸組図") != std::string::npos) { at = i; break; }
      QVERIFY(at < set->names.size());
      QImage image(2400, 1697, QImage::Format_RGB32);
      image.fill(Qt::white);
      QPainter painter(&image);
      renderSheet(painter, set->sheets[at], QRectF(0, 0, image.width(), image.height()));
      painter.end();
      QVERIFY(image.save(elevationPath));
    }
    QVERIFY(m.undo());
    const auto old =
        json::parse(std::get<doc::GroupNode>(m.document().find(frame)->recipe.base).constructionFrame)
            .at("inputs");
    QVERIFY(old.contains("second_floor"));
    QCOMPARE(old.at("roof_angle").get<double>(), 30.0);
  } catch (const std::exception& e) {
    QFAIL(e.what());
  }
}

void GuiPhase1::timberOpeningConflictsRemainVisibleInPreview() {
  using json = nlohmann::json;
  Fixture f;
  QVERIFY(f.setUp(4550, 3640));
  auto& model = f.window.modeler();
  const auto walls = model.createWalls({{0, 0, 600}, {2730, 0, 600}}, 120, 2400);
  QVERIFY(walls);
  const auto cut = model.placeOpenings(walls->front(), gp::DY(), 1, 1800, 1000, 700);
  QVERIFY(cut);
  const auto before = serializeDocument(model.document());
  const json inputs = {{"x_bays", 3}, {"y_bays", 2}, {"storeys", 1}, {"opening_hosts", {*cut}},
                       {"braces", json::array({{{"storey", 1}, {"from", {1, 0}}, {"to", {2, 0}}}})}};
  QVERIFY(f.window.previewTimberFrame(inputs.dump()));
  auto* label = f.window.findChild<QLabel*>(QStringLiteral("proposalSummary"));
  QVERIFY(label);
  QVERIFY(label->text().contains(QStringLiteral("警告")));
  QVERIFY(label->toolTip().contains(QStringLiteral("開口と柱・筋かいの設計芯が競合")));
  QCOMPARE(serializeDocument(model.document()), before);
  f.window.rejectProposal();
  QCOMPARE(serializeDocument(model.document()), before);
}

void GuiPhase1::timberFloorPostChoicePersistsInRegeneration() {
  using nlohmann::json;Fixture f;QVERIFY(f.setUp(4500,3500));auto& m=f.window.modeler();bool seen=false;
  auto* action=f.window.findChild<QAction*>(QStringLiteral("timberFrameAction"));QVERIFY(action);
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* posts=dialog->findChild<QComboBox*>(QStringLiteral("timberFloorPostSection"));
    if(!posts) {dialog->reject();return;}
    posts->setCurrentIndex(posts->findData(QStringLiteral("TIMBER-90x90")));
    dialog->findChild<QSpinBox*>(QStringLiteral("timberXBays"))->setValue(4);
    dialog->findChild<QSpinBox*>(QStringLiteral("timberYBays"))->setValue(4);seen=true;
    dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"))->click();
  });
  action->trigger();QVERIFY(seen);QVERIFY(f.window.hasPendingProposal());f.window.applyProposal();std::string frame;int real=0;
  for(const auto& o:m.document().objects()) {
    if(const auto* group=std::get_if<doc::GroupNode>(&o.recipe.base);group && !group->constructionFrame.empty()) frame=o.id;
    if(o.attributes.count("kind") && o.attributes.at("kind")=="floor_post") {QVERIFY(!o.attributes.count("display_only"));++real;}
  }
  QVERIFY(real>0);QVERIFY(!frame.empty());f.window.setSelection({frame});seen=false;const auto before=serializeDocument(m.document());
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* posts=dialog->findChild<QComboBox*>(QStringLiteral("timberFloorPostSection"));
    seen=posts && posts->currentData().toString()==QStringLiteral("TIMBER-90x90");dialog->reject();
  });
  action->trigger();QVERIFY(seen);QCOMPARE(serializeDocument(m.document()),before);
}

void GuiPhase1::foundationPadsFromMissingFloorPostsAndRegeneration() {
  using nlohmann::json;Fixture f;QVERIFY(f.setUp(5000,3000));auto& m=f.window.modeler();std::vector<doc::ObjectId> posts;
  for(double x:{1000.,2000.,3000.,4000.}) {
    doc::Modeler::MemberSpec spec;spec.start={x,1000,400};spec.end={x,1000,1000};spec.section.width=spec.section.depth=90;
    spec.role="floor_post";spec.materialClass="timber";auto id=m.createMember(spec);QVERIFY(id);posts.push_back(*id);
  }
  QVERIFY(m.setAttribute({posts[2]},"display_only","true"));
  QVERIFY(m.generateFoundation(json{{"inputs",{{"type","pads"},{"sources",{posts[3]}}}}}.dump()));
  f.window.findChild<QAction*>(QStringLiteral("foundationSupportsAction"))->trigger();
  auto* supports=f.window.findChild<FoundationSupportsDialog*>();QVERIFY(supports);
  auto* plan=supports->findChild<QPushButton*>(QStringLiteral("foundationSupportsPlanPads"));QVERIFY(plan && plan->isEnabled());
  const auto before=serializeDocument(m.document());const auto steps=m.history().undoCount();bool seen=false;
  auto configure=[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* width=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationFootWidth"));
    auto* depth=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationPadDepth"));
    auto* height=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationFootHeight"));
    auto* preview=dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"));
    if(!width || !depth || !height || !preview) {dialog->reject();return;}
    seen=true;width->setValue(400);depth->setValue(350);height->setValue(200);
    const auto capture=qEnvironmentVariable("SBR_FOUNDATION_PADS_CAPTURE");if(!capture.isEmpty()) dialog->grab().save(capture);
    preview->click();
  };
  QTimer::singleShot(100,configure);plan->click();QVERIFY(seen);QVERIFY2(f.window.hasPendingProposal(),qPrintable(f.window.lastError()));
  QCOMPARE(f.window.selection(),(std::vector<doc::ObjectId>{posts[0],posts[1]}));QCOMPARE(serializeDocument(m.document()),before);
  f.window.rejectProposal();QCOMPARE(serializeDocument(m.document()),before);
  seen=false;QTimer::singleShot(100,configure);plan->click();QVERIFY(seen);QVERIFY(f.window.hasPendingProposal());f.window.applyProposal();
  QCOMPARE(m.history().undoCount(),steps+1);std::string root;
  for(const auto& o:m.document().objects()) if(o.attributes.count("foundation_plan")) {
    const auto manifest=json::parse(o.attributes.at("foundation_plan"));if(manifest["inputs"].value("width",0.)==400) {root=o.id;QCOMPARE(manifest["parts"].size(),2u);}
  }
  QVERIFY(!root.empty());auto* table=supports->findChild<QTableWidget*>(QStringLiteral("foundationSupportsTable"));
  QTRY_COMPARE(table->rowCount(),0);supports->findChild<QPushButton*>(QStringLiteral("foundationSupportsRefresh"))->click();QCOMPARE(table->rowCount(),4);
  QVERIFY(!plan->isEnabled()); // unsupported marker and already supported posts are never selected for pads
  supports->close();f.window.setSelection({root});seen=false;
  const auto original=serializeDocument(m.document());
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* width=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationFootWidth"));
    auto* depth=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationPadDepth"));
    auto* height=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationFootHeight"));
    if(!width || !depth || !height) {dialog->reject();return;}
    seen=width->value()==400 && depth->value()==350 && height->value()==200;
    height->setValue(250);dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"))->click();
  });
  f.window.findChild<QAction*>(QStringLiteral("foundationPadsAction"))->trigger();QVERIFY(seen);QVERIFY(f.window.hasPendingProposal());
  f.window.rejectProposal();QCOMPARE(serializeDocument(m.document()),original);
  QVERIFY(f.window.previewFoundation(json{{"type","pads"},{"height",250}}.dump(),root));f.window.applyProposal();
  QCOMPARE(json::parse(m.document().find(root)->attributes.at("foundation_plan"))["inputs"]["height"].get<double>(),250.);
  QVERIFY(m.undo());QCOMPARE(json::parse(m.document().find(root)->attributes.at("foundation_plan"))["inputs"]["height"].get<double>(),200.);
}

void GuiPhase1::foundationPadsWithDifferentTopsReloadWithoutChangingTheModel() {
  using nlohmann::json;Fixture f;QVERIFY(f.setUp(4000,3000));auto& m=f.window.modeler();std::vector<doc::ObjectId> ids;
  for(double x:{1000.,2000.}) {
    doc::Modeler::MemberSpec spec;spec.start={x,1000,x/10+300};spec.end={x,1000,1000};spec.section.width=spec.section.depth=90;
    spec.role="floor_post";spec.materialClass="timber";const auto id=m.createMember(spec);QVERIFY(id);ids.push_back(*id);
  }
  const auto result=m.generateFoundation(json{{"inputs",{{"type","pads"},{"sources",ids}}}}.dump());QVERIFY(result);
  const std::string root=json::parse(*result)["foundation"];f.window.setSelection({root});const auto before=serializeDocument(m.document());bool seen=false;
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* automatic=dialog->findChild<QCheckBox*>(QStringLiteral("foundationAutomaticTop"));
    auto* top=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationTop"));
    auto* report=dialog->findChild<QTextBrowser*>(QStringLiteral("foundationReport"));
    seen=automatic && automatic->isChecked() && top && !top->isVisible() && report && report->toPlainText().contains(QStringLiteral("各部材"));
    dialog->reject();
  });
  f.window.findChild<QAction*>(QStringLiteral("foundationPadsAction"))->trigger();QVERIFY(seen);QCOMPARE(serializeDocument(m.document()),before);
  QVERIFY(m.remove(ids));ids.clear();
  for(double x:{1000.,2000.}) {
    doc::Modeler::MemberSpec spec;spec.start={x,1000,x/10+300};spec.end={x,1000,1000};spec.section.width=spec.section.depth=90;
    spec.role="floor_post";spec.materialClass="timber";const auto id=m.createMember(spec);QVERIFY(id);ids.push_back(*id);
  }
  f.window.setSelection(ids);seen=false;
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* plans=dialog->findChild<QComboBox*>(QStringLiteral("foundationPlan"));
    auto* source=dialog->findChild<QComboBox*>(QStringLiteral("foundationSourceFrame"));
    if(!plans || !source) {dialog->reject();return;}
    plans->setCurrentIndex(plans->findData(QString::fromStdString(root)));source->setCurrentIndex(0);seen=true;
    dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"))->click();
  });
  f.window.findChild<QAction*>(QStringLiteral("foundationPadsAction"))->trigger();QVERIFY(seen);QVERIFY2(f.window.hasPendingProposal(),qPrintable(f.window.lastError()));
  f.window.applyProposal();const auto rebound=json::parse(m.document().find(root)->attributes.at("foundation_plan"));
  QCOMPARE(rebound["inputs"]["sources"].size(),2u);
  for(const auto& id:ids) QVERIFY(std::find(rebound["inputs"]["sources"].begin(),rebound["inputs"]["sources"].end(),json(id))!=rebound["inputs"]["sources"].end());
}

void GuiPhase1::foundationSupportsSelectActualPartsAndInvalidate() {
  using nlohmann::json;
  Fixture f;QVERIFY(f.setUp(4000,3000));auto& m=f.window.modeler();
  doc::Modeler::MemberSpec spec;spec.start={0,0,540};spec.end={3000,0,540};spec.up=gp::DZ();spec.anchor.up=1;
  spec.section.width=spec.section.depth=120;spec.role="sill";spec.materialClass="timber";spec.name="土台A";
  const auto sill=m.createMember(spec);QVERIFY(sill);
  const auto foundation=m.generateFoundation(json{{"inputs",{{"sources",{*sill}}}}}.dump());QVERIFY(foundation);
  const std::string stem=json::parse(*foundation)["quantities"]["foundation_stem"]["id"];
  spec.start={1500,0,540};spec.end={1500,0,3000};spec.up.reset();spec.anchor.up=0;
  spec.section.width=spec.section.depth=105;spec.role="column";spec.name="柱A";
  const auto column=m.createMember(spec);QVERIFY(column);
  spec.start={1500,1000,400};spec.end={1500,1000,800};spec.role="floor_post";spec.name="床束A";
  const auto post=m.createMember(spec);QVERIFY(post);
  const auto before=serializeDocument(m.document());const auto steps=m.history().undoCount();
  auto* action=f.window.findChild<QAction*>(QStringLiteral("foundationSupportsAction"));QVERIFY(action);action->trigger();
  auto* dialog=f.window.findChild<FoundationSupportsDialog*>();QVERIFY(dialog);
  auto* table=dialog->findChild<QTableWidget*>(QStringLiteral("foundationSupportsTable"));QVERIFY(table);QCOMPARE(table->rowCount(),3);
  int row=-1;for(int i=0;i<table->rowCount();++i) if(table->item(i,0)->text()==QStringLiteral("柱A")) row=i;
  QVERIFY(row>=0);QVERIFY(table->item(row,6)->text().contains(QStringLiteral("形状の経路あり")));
  table->selectRow(row);QCOMPARE(f.window.selection(),std::vector<doc::ObjectId>{*column});
  auto* supports=dialog->findChild<QPushButton*>(QStringLiteral("foundationSupportsSelect"));QVERIFY(supports && supports->isEnabled());supports->click();
  const auto selected=f.window.selection();QVERIFY(std::find(selected.begin(),selected.end(),*sill)!=selected.end());
  QVERIFY(std::find(selected.begin(),selected.end(),stem)!=selected.end());QVERIFY(!f.vp->inspectionMarkerShape().IsNull());
  const auto capture=qEnvironmentVariable("SBR_FOUNDATION_SUPPORTS_CAPTURE");if(!capture.isEmpty()) QVERIFY(dialog->grab().save(capture));
  const auto after=serializeDocument(m.document());
  if(!capture.isEmpty() && after!=before) {
    QFile oldFile(capture+QStringLiteral(".before.json"));if(oldFile.open(QIODevice::WriteOnly)) oldFile.write(QByteArray::fromStdString(before));
    QFile newFile(capture+QStringLiteral(".after.json"));if(newFile.open(QIODevice::WriteOnly)) newFile.write(QByteArray::fromStdString(after));
  }
  QCOMPARE(m.history().undoCount(),steps);QCOMPARE(after,before);
  QVERIFY(m.remove({stem}));QTRY_COMPARE(table->rowCount(),0);QVERIFY(!supports->isEnabled());QVERIFY(f.vp->inspectionMarkerShape().IsNull());
  dialog->findChild<QPushButton*>(QStringLiteral("foundationSupportsRefresh"))->click();QCOMPARE(table->rowCount(),3);
  for(int i=0;i<table->rowCount();++i) if(table->item(i,0)->text()==QStringLiteral("柱A")) QVERIFY(table->item(i,6)->text().contains(QStringLiteral("要確認")));
  dialog->close();QVERIFY(f.vp->inspectionMarkerShape().IsNull());
}

void GuiPhase1::foundationPreviewApplyRejectAndStaleRevision() {
  using nlohmann::json;
  Fixture f; QVERIFY(f.setUp(4000,3000)); auto& m=f.window.modeler();
  const auto frame=m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2,"storeys":1}})");
  QVERIFY(frame);const std::string source=json::parse(*frame)["frame"];
  const auto before=serializeDocument(m.document());const auto undo=m.history().undoCount();
  const auto inputs=json{{"frame",source}}.dump();
  QVERIFY2(f.window.previewFoundation(inputs),qPrintable(f.window.lastError()));
  QVERIFY(f.window.hasPendingProposal());QCOMPARE(serializeDocument(m.document()),before);
  f.window.rejectProposal();QCOMPARE(serializeDocument(m.document()),before);
  QVERIFY(f.window.previewFoundation(inputs));f.window.applyProposal();
  QCOMPARE(m.history().undoCount(),undo+1);
  int plans=0,parts=0;
  for(const auto& o:m.document().objects()) {
    if(o.attributes.count("foundation_plan")) ++plans;
    if(o.attributes.count("foundation_owner")) ++parts;
  }
  QCOMPARE(plans,1);QCOMPARE(parts,2);f.vp->syncNow();f.vp->fitAll();QTest::qWait(50);
  const auto capture=qEnvironmentVariable("SBR_FOUNDATION_CAPTURE");
  if(!capture.isEmpty()) QVERIFY(f.window.exportImage(capture));
  QVERIFY(m.undo());QCOMPARE(serializeDocument(m.document()),before);
  QVERIFY(f.window.previewFoundation(inputs));
  gp_Trsf move;move.SetTranslation(gp_Vec(0,0,100));QVERIFY(m.transform({source},move,"Move Source"));
  const auto moved=serializeDocument(m.document());f.window.applyProposal();
  QCOMPARE(serializeDocument(m.document()),moved); // outdated preview cannot overwrite the edit
  f.window.rejectProposal();
}

void GuiPhase1::foundationDialogCreatesAndRegeneratesPlan() {
  using nlohmann::json;
  Fixture f;QVERIFY(f.setUp(4000,3000));auto& m=f.window.modeler();
  const auto frame=m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2,"storeys":1}})");QVERIFY(frame);
  auto* action=f.window.findChild<QAction*>(QStringLiteral("foundationAction"));QVERIFY(action);
  bool seen=false;
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* width=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationStemWidth"));
    auto* automatic=dialog->findChild<QCheckBox*>(QStringLiteral("foundationAutomaticTop"));
    auto* top=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationTop"));
    auto* button=dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"));
    if(!width || !automatic || !top || !button) { dialog->reject();return; }
    seen=true;width->setValue(180);automatic->setChecked(false);top->setValue(350);button->click();
  });
  const auto before=serializeDocument(m.document());action->trigger();QVERIFY(seen);
  QVERIFY2(f.window.hasPendingProposal(),qPrintable(f.window.lastError()));
  QCOMPARE(serializeDocument(m.document()),before);f.window.applyProposal();
  std::string root;
  for(const auto& o:m.document().objects()) if(o.attributes.count("foundation_plan")) root=o.id;
  QVERIFY(!root.empty());f.window.setSelection({root});seen=false;
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* width=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationStemWidth"));
    auto* automatic=dialog->findChild<QCheckBox*>(QStringLiteral("foundationAutomaticTop"));
    auto* top=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationTop"));
    auto* report=dialog->findChild<QTextBrowser*>(QStringLiteral("foundationReport"));
    auto* button=dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"));
    if(!width || !automatic || !top || !report || !button) {dialog->reject();return;}
    seen=width->value()==180 && !automatic->isChecked() && top->value()==350 &&
        report->toPlainText().contains(QStringLiteral("コンクリート"));
    const auto capture=qEnvironmentVariable("SBR_FOUNDATION_DIALOG_CAPTURE");
    if(!capture.isEmpty()) dialog->grab().save(capture);
    // docs/lanes/smallfix3.md: the 防湿コンクリート (土間) of the strip foundation, 0 (none) until chosen.
    auto* damp=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationDampProof"));
    seen=seen && damp && damp->isVisible() && damp->value()==0;
    if(damp) damp->setValue(60);
    automatic->setChecked(true);width->setValue(160);button->click();
  });
  action->trigger();QVERIFY(seen);QVERIFY2(f.window.hasPendingProposal(),qPrintable(f.window.lastError()));
  f.window.applyProposal();
  const auto stored=json::parse(m.document().find(root)->attributes.at("foundation_plan"));
  QCOMPARE(stored["inputs"]["stem_width"].get<double>(),160.);
  QVERIFY(!stored["inputs"].contains("top_z"));QCOMPARE(stored["top_z"].get<double>(),400.);
  QCOMPARE(stored["inputs"]["damp_proof_thickness"].get<double>(),60.);
  bool damp=false;
  for(const auto& [id,role]:stored["roles"].items()) damp=damp || role=="foundation_damp_proof";
  QVERIFY(damp);
  QVERIFY(m.undo());const auto old=json::parse(m.document().find(root)->attributes.at("foundation_plan"));
  QCOMPARE(old["top_z"].get<double>(),350.);
}

// Mat foundation from the toolbar's timber menu: type, slab and a passage in
// one preview → apply; reopening keeps the type fixed and shows the passage.
void GuiPhase1::foundationMatDialogMakesSlabAndPassage() {
  using nlohmann::json;
  Fixture f;QVERIFY(f.setUp(1500,1000));auto& m=f.window.modeler();
  std::vector<doc::ObjectId> sills;
  auto sill=[&](gp_Pnt a,gp_Pnt b) {
    doc::Modeler::MemberSpec s;s.start=a;s.end=b;s.section.width=s.section.depth=120;s.up=gp::DZ();s.anchor.up=1;
    s.role="sill";s.materialClass="timber";auto id=m.createMember(s);if(id) sills.push_back(*id);
  };
  sill({0,0,540},{3000,0,540});sill({3000,0,540},{3000,2000,540});sill({3000,2000,540},{0,2000,540});
  sill({0,2000,540},{0,0,540});sill({0,1000,540},{3000,1000,540});
  QCOMPARE(sills.size(),std::size_t(5));f.window.setSelection(sills);
  auto* action=f.window.findChild<QAction*>(QStringLiteral("foundationMatAction"));QVERIFY(action);
  QVERIFY(f.window.findChild<QMenu*>(QStringLiteral("architectureTimberMenu"))->actions().contains(action));
  bool seen=false;
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* kind=dialog->findChild<QComboBox*>(QStringLiteral("foundationType"));
    auto* stem=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationStemHeight"));
    auto* slab=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationSlabThickness"));
    auto* foot=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationFootWidth"));
    auto* passages=dialog->findChild<QLineEdit*>(QStringLiteral("foundationPassages"));
    auto* button=dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"));
    if(!kind || !stem || !slab || !foot || !passages || !button) { dialog->reject();return; }
    seen=kind->currentData().toString()==QStringLiteral("mat") && kind->isEnabled() && stem->value()==400 &&
         slab->isVisible() && !foot->isVisible() && passages->isVisible();
    // Switching to strip shows the footing and back to mat hides it again.
    auto* damp=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationDampProof"));
    seen=seen && damp && !damp->isVisible();  // docs/lanes/smallfix3.md: the 土間 is the strip foundation's
    kind->setCurrentIndex(0);seen=seen && foot->isVisible() && !slab->isVisible() && stem->value()==600 && damp && damp->isVisible();
    kind->setCurrentIndex(1);seen=seen && !foot->isVisible() && stem->value()==400 && damp && !damp->isVisible();
    auto* edgeDepth=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationEdgeDepth"));
    seen=seen && edgeDepth && edgeDepth->isVisible() && edgeDepth->value()==150;
    if(edgeDepth) edgeDepth->setValue(200);
    auto* innerDepth=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationInnerDepth"));
    seen=seen && innerDepth && innerDepth->isVisible() && innerDepth->value()==0;
    if(innerDepth) innerDepth->setValue(150);
    slab->setValue(180);passages->setText(QStringLiteral("1500,1000"));button->click();
  });
  const auto before=serializeDocument(m.document());action->trigger();QVERIFY(seen);
  QVERIFY2(f.window.hasPendingProposal(),qPrintable(f.window.lastError()));
  QCOMPARE(serializeDocument(m.document()),before);f.window.applyProposal();
  std::string root;
  for(const auto& o:m.document().objects()) if(o.attributes.count("foundation_plan")) root=o.id;
  QVERIFY(!root.empty());
  const auto stored=json::parse(m.document().find(root)->attributes.at("foundation_plan"));
  QCOMPARE(stored["inputs"]["type"].get<std::string>(),std::string("mat"));
  QCOMPARE(stored["inputs"]["slab_thickness"].get<double>(),180.);
  QCOMPARE(stored["inputs"]["edge_depth"].get<double>(),200.);
  int edges=0;for(const auto& o:m.document().objects()) edges+=o.parent==root && o.attributes.count("kind") && o.attributes.at("kind")=="foundation_edge_footing";
  QCOMPARE(edges,1);
  int beams=0;for(const auto& o:m.document().objects()) beams+=o.parent==root && o.attributes.count("kind") && o.attributes.at("kind")=="foundation_ground_beam";
  QCOMPARE(beams,1);QCOMPARE(stored["inputs"]["inner_depth"].get<double>(),150.);
  QCOMPARE(stored["inputs"]["passages"].size(),std::size_t(1));
  int slabs=0;for(const auto& o:m.document().objects()) slabs+=o.parent==root && o.attributes.count("kind") && o.attributes.at("kind")=="foundation_slab";
  QCOMPARE(slabs,1);QCOMPARE(m.document().find(root)->name,std::string("べた基礎計画"));
  // A passage on the outer stem is refused with nothing changed.
  f.window.setSelection({root});seen=false;
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* kind=dialog->findChild<QComboBox*>(QStringLiteral("foundationType"));
    auto* passages=dialog->findChild<QLineEdit*>(QStringLiteral("foundationPassages"));
    auto* slab=dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationSlabThickness"));
    auto* report=dialog->findChild<QTextBrowser*>(QStringLiteral("foundationReport"));
    auto* button=dialog->findChild<QPushButton*>(QStringLiteral("foundationPreview"));
    if(!kind || !passages || !slab || !report || !button) { dialog->reject();return; }
    seen=!kind->isEnabled() && kind->currentData().toString()==QStringLiteral("mat") && slab->value()==180 &&
         passages->text()==QStringLiteral("1500,1000") && report->toPlainText().contains(QStringLiteral("耐圧盤")) &&
         report->toPlainText().contains(QStringLiteral("根入れ部")) &&
         dialog->findChild<QDoubleSpinBox*>(QStringLiteral("foundationEdgeDepth"))->value()==200;
    const auto capture=qEnvironmentVariable("SBR_FOUNDATION_MAT_CAPTURE");
    if(!capture.isEmpty()) dialog->grab().save(capture+QStringLiteral("-dialog.png"));
    passages->setText(QStringLiteral("1500,0"));button->click();
  });
  const auto applied=serializeDocument(m.document());
  f.window.findChild<QAction*>(QStringLiteral("foundationAction"))->trigger();QVERIFY(seen);
  QVERIFY(!f.window.hasPendingProposal());QVERIFY(f.window.lastError().contains(QStringLiteral("外周")));
  QCOMPARE(serializeDocument(m.document()),applied);
}

// Interior sills from the timber dialog: a grid run and "under interior braces",
// regenerated in place; the stored inputs and the sill count follow.
// docs/365 (U4): a member's mark on the drawing dialog's preview dragged with the mouse is kept with the project
// (one undo step) and drawn where it was put; right-click... and Ctrl+Z put it back.
// docs/367 (U1): the structural and material inputs given on the screen (they were the AI's only): a structural
// material row, the ground survey and the specifications, each tab one undo step.
// docs/367 (U1): the devices the plans show put with their tool (they were the AI's only): a detector with a click
// (at FL+2300), an exhaust fan pressed and dragged the way its air goes (a click alone is refused), a cooking
// appliance with its note.
void GuiPhase1::devicesPutWithTheirTool() {
  Fixture f;
  QVERIFY(f.setUp(3000, 2000));
  auto& m = f.window.modeler();
  QVERIFY(f.window.findChild<QToolButton*>(QStringLiteral("architectureDevice")));
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("deviceKind_smoke_detector")));
  f.vp->syncNow();
  f.window.chooseDevice("smoke_detector");
  click(f.vp, f.vp->toWidget(gp_Pnt(1000, 1000, 0)));
  auto devices = doc::Modeler::devicesIn(m.document());
  QCOMPARE(devices.size(), std::size_t(1));
  QCOMPARE(devices[0].kind, std::string("smoke_detector"));
  QVERIFY(std::abs(devices[0].position.Z() - 2300) < 1e-6);
  // A fan: a click alone is refused (its air's way is needed), a drag puts it.
  f.window.chooseDevice("exhaust_fan");
  f.window.clearLastError();
  click(f.vp, f.vp->toWidget(gp_Pnt(2000, 1000, 0)));
  QVERIFY(!f.window.lastError().isEmpty());
  QCOMPARE(doc::Modeler::devicesIn(m.document()).size(), std::size_t(1));
  const QPoint from = f.vp->toWidget(gp_Pnt(2000, 1000, 0)), to = f.vp->toWidget(gp_Pnt(2000, 2000, 0));
  move(f.vp, from);
  send(f.vp, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
  send(f.vp, QEvent::MouseMove, (from + to) / 2, Qt::NoButton, Qt::LeftButton);
  send(f.vp, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
  send(f.vp, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
  QTest::qWait(20);
  devices = doc::Modeler::devicesIn(m.document());
  QCOMPARE(devices.size(), std::size_t(2));
  const auto fan = std::find_if(devices.begin(), devices.end(), [](const auto& d) { return d.kind == "exhaust_fan"; });
  QVERIFY(fan != devices.end() && fan->airflow);
  QVERIFY2(fan->airflow->Y() > 0.99, qPrintable(QString::number(fan->airflow->Y())));
  QVERIFY(std::abs(fan->position.Z() - 2100) < 1e-6);
  // A cooking appliance with its kind and heat output.
  f.window.chooseDevice("cooking_appliance", "ガスこんろ 都市ガス 10.78kW");
  click(f.vp, f.vp->toWidget(gp_Pnt(3000, 1500, 0)));
  devices = doc::Modeler::devicesIn(m.document());
  QCOMPARE(devices.size(), std::size_t(3));
  QVERIFY(std::any_of(devices.begin(), devices.end(), [](const auto& d) {
    return d.kind == "cooking_appliance" && d.note == "ガスこんろ 都市ガス 10.78kW";
  }));
  // Each one undo step.
  QVERIFY(m.undo());
  QCOMPARE(doc::Modeler::devicesIn(m.document()).size(), std::size_t(2));
}

// docs/378 (A8-9): File > 図面一式の用紙: A3 at first (the permit set's), the choice kept.
void GuiPhase1::drawingSetPaperChoice() {
  Fixture f;
  QVERIFY(f.setUp());
  QSettings().remove(QStringLiteral("drawing/paper"));
  auto* a3 = f.window.findChild<QAction*>(QStringLiteral("drawingPaper_A3"));
  auto* a2 = f.window.findChild<QAction*>(QStringLiteral("drawingPaper_A2"));
  auto* any = f.window.findChild<QAction*>(QStringLiteral("drawingPaper_auto"));
  QVERIFY(a3 && a2 && any);
  QVERIFY(a3->isChecked());
  a2->trigger();
  QCOMPARE(QSettings().value(QStringLiteral("drawing/paper")).toString(), QStringLiteral("A2"));
  QVERIFY(a2->isChecked() && !a3->isChecked());
  any->trigger();
  QCOMPARE(QSettings().value(QStringLiteral("drawing/paper")).toString(), QStringLiteral("auto"));
  a3->trigger();
  QCOMPARE(QSettings().value(QStringLiteral("drawing/paper")).toString(), QStringLiteral("A3"));
  QSettings().remove(QStringLiteral("drawing/paper"));
}

// docs/385 (U6): a placed device moved, raised and turned in its properties, in one undo step.
void GuiPhase1::deviceEditedInItsProperties() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& m = f.window.modeler();
  const auto made = m.placeDevice("exhaust_fan", gp_Pnt(1000, 500, 2100), gp_Dir(1, 0, 0), "");
  QVERIFY(made);
  f.window.setSelection({*made});
  QApplication::processEvents();
  auto* z = f.window.findChild<QDoubleSpinBox*>(QStringLiteral("deviceZ"));
  auto* angle = f.window.findChild<QDoubleSpinBox*>(QStringLiteral("deviceAirflow"));
  QVERIFY(z && angle);
  QCOMPARE(z->value(), 2100.0);
  QCOMPARE(angle->value(), 0.0);
  const auto steps = m.history().undoCount();
  z->setValue(2300);
  angle->setValue(90);
  emit angle->editingFinished();
  QTRY_VERIFY(std::abs(doc::Modeler::devicesIn(m.document())[0].position.Z() - 2300) < 1e-6);
  const auto d = doc::Modeler::devicesIn(m.document())[0];
  QVERIFY(d.airflow && std::abs(d.airflow->Y() - 1) < 1e-6);
  QCOMPARE(m.history().undoCount(), steps + 1);
  QVERIFY(m.undo());
  QVERIFY(std::abs(doc::Modeler::devicesIn(m.document())[0].position.Z() - 2100) < 1e-6);
  // docs/395 (A2-1): a fan's effective airflow and its source; a cooking appliance's fuel and heat.
  auto* flow = f.window.findChild<QDoubleSpinBox*>(QStringLiteral("deviceFlow"));
  auto* source = f.window.findChild<QLineEdit*>(QStringLiteral("deviceFlowSource"));
  QTRY_VERIFY((flow = f.window.findChild<QDoubleSpinBox*>(QStringLiteral("deviceFlow"))) != nullptr);
  source = f.window.findChild<QLineEdit*>(QStringLiteral("deviceFlowSource"));
  QVERIFY(source);
  QVERIFY(!f.window.findChild<QComboBox*>(QStringLiteral("deviceHood")));  // a fan has no hood form
  source->setText(QStringLiteral("架空の機種資料"));
  flow->setValue(250);
  emit flow->editingFinished();
  QTRY_VERIFY(doc::Modeler::devicesIn(m.document())[0].flowM3h.value_or(0) == 250.0);
  QCOMPARE(doc::Modeler::devicesIn(m.document())[0].flowSource, std::string("架空の機種資料"));
  const auto stove = m.placeDevice("cooking_appliance", gp_Pnt(1500, 500, 850), std::nullopt, "ガスこんろ");
  QVERIFY(stove);
  f.window.setSelection({*stove});
  QApplication::processEvents();
  auto* fuel = f.window.findChild<QComboBox*>(QStringLiteral("deviceFuel"));
  auto* heat = f.window.findChild<QDoubleSpinBox*>(QStringLiteral("deviceHeat"));
  QVERIFY(fuel && heat);
  heat->setValue(7.0);
  fuel->setCurrentIndex(fuel->findData(QStringLiteral("city_gas")));
  emit fuel->activated(fuel->currentIndex());
  const auto stoveInfo = [&] {
    for (const auto& d : doc::Modeler::devicesIn(m.document()))
      if (d.id == *stove) return d;
    return doc::Modeler::DeviceInfo{};
  };
  QTRY_COMPARE(stoveInfo().fuel, std::string("city_gas"));
  QVERIFY(std::abs(stoveInfo().heat.value_or(0) - 7.0) < 1e-9);
}

// docs/382 (A1-2): 構造・材料の入力 › 金物の製品（任意）: a product for a joint mark, kept in one undo step.
void GuiPhase1::jointProductsFromTheScreen() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& m = f.window.modeler();
  bool seen = false;
  sbr::test::whenWindow(100, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("jointProductsTable"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!table || !buttons || table->rowCount() != 10) { dialog->reject(); return; }
    seen = table->item(6, 0)->text() == QStringLiteral("(と)") && table->item(6, 1)->text().contains(QStringLiteral("HD-B15"));
    table->setItem(6, 2, new QTableWidgetItem(QStringLiteral("架空のホールダウン金物 15kN")));
    table->setItem(6, 3, new QTableWidgetItem(QStringLiteral("架空のカタログ")));
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) { seen = false; dialog->reject(); }
  });
  f.window.showStructureInputsDialog(4);
  QVERIFY(seen);
  const auto products = doc::Modeler::jointProductsOf(m.document());
  QCOMPARE(products.size(), std::size_t(1));
  QCOMPARE(products[0].mark, std::string("(と)"));
  QCOMPARE(products[0].product, std::string("架空のホールダウン金物 15kN"));
  QVERIFY(m.undo());
  QVERIFY(doc::Modeler::jointProductsOf(m.document()).empty());
}

void GuiPhase1::structureInputsFromTheScreen() {
  Fixture f;
  QVERIFY(f.setUp());
  auto& m = f.window.modeler();
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("structureInputsAction")));
  bool seen = false;
  sbr::test::whenWindow(100, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("structuralMaterialsTable"));
    auto* add = dialog->findChild<QPushButton*>(QStringLiteral("structuralMaterialsAdd"));
    auto* method = dialog->findChild<QLineEdit*>(QStringLiteral("groundSurveyMethod"));
    auto* allowable = dialog->findChild<QLineEdit*>(QStringLiteral("groundAllowable"));
    auto* roofing = dialog->findChild<QLineEdit*>(QStringLiteral("specRoofing"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!table || !add || !method || !allowable || !roofing || !buttons) { dialog->reject(); return; }
    add->click();
    auto* role = qobject_cast<QComboBox*>(table->cellWidget(0, 0));
    if (!role) { dialog->reject(); return; }
    role->setCurrentIndex(role->findData(QStringLiteral("column")));
    table->setItem(0, 1, new QTableWidgetItem(QStringLiteral("すぎ")));
    table->setItem(0, 2, new QTableWidgetItem(QStringLiteral("E70 機械等級区分")));
    table->setItem(0, 4, new QTableWidgetItem(QStringLiteral("D20")));  // docs/373: 含水率
    method->setText(QStringLiteral("スクリューウエイト貫入試験"));
    allowable->setText(QStringLiteral("abc"));  // not a number: refused, the dialog stays
    buttons->button(QDialogButtonBox::Ok)->click();
    auto* message = dialog->findChild<QLabel*>(QStringLiteral("structureInputsMessage"));
    seen = dialog->isVisible() && message && message->text().contains(QStringLiteral("数"));
    allowable->setText(QStringLiteral("30"));
    roofing->setText(QStringLiteral("化粧スレート"));
    // The ground survey and the specifications need their source when anything is given.
    if (auto* g = dialog->findChild<QLineEdit*>(QStringLiteral("groundSource"))) g->setText(QStringLiteral("架空の地盤調査報告書"));
    if (auto* sp = dialog->findChild<QLineEdit*>(QStringLiteral("specSource"))) sp->setText(QStringLiteral("架空の仕様書"));
    if (auto* joint = dialog->findChild<QLineEdit*>(QStringLiteral("specOtherColumnJoint"))) joint->setText(QStringLiteral("短ほぞ差し・かすがい打ち"));  // lane housefix2
    if (auto* attic = dialog->findChild<QLineEdit*>(QStringLiteral("specAtticVent"))) attic->setText(QStringLiteral("軒裏給気・棟排気"));
    // lane jointdraw1: the anchor bolts
    for (const auto& [name, value] : {std::pair{"specAnchorEmbed", 300.0}, std::pair{"specHoldDownEmbed", 480.0}, std::pair{"specHoldDownOffset", 100.0}})
      if (auto* field = dialog->findChild<QDoubleSpinBox*>(QString::fromLatin1(name))) field->setValue(value);
    if (auto* washer = dialog->findChild<QLineEdit*>(QStringLiteral("specAnchorWasher"))) washer->setText(QStringLiteral("W6.0×60"));
    if (auto* dia = dialog->findChild<QComboBox*>(QStringLiteral("specHoldDownDia"))) dia->setCurrentIndex(dia->findData(20.0));
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) {  // refused: say why and do not wait
      if (message) qWarning() << message->text();
      seen = false;
      dialog->reject();
    }
  });
  f.window.showStructureInputsDialog();
  QVERIFY(seen);
  const auto materials = doc::Modeler::structuralMaterialsOf(m.document());
  QCOMPARE(materials.size(), std::size_t(1));
  QCOMPARE(materials[0].role, std::string("column"));
  QCOMPARE(materials[0].material, std::string("すぎ"));
  QCOMPARE(sbr::doc::structuralSpecsOf(m.document()).otherColumnJoint, std::string("短ほぞ差し・かすがい打ち"));
  QCOMPARE(sbr::doc::structuralSpecsOf(m.document()).atticVent, std::string("軒裏給気・棟排気"));
  QCOMPARE(materials[0].moisture, std::string("D20"));
  const auto anchors = sbr::doc::structuralSpecsOf(m.document());
  QCOMPARE(anchors.anchorEmbedMm, 300.0);
  QCOMPARE(anchors.anchorWasher, std::string("W6.0×60"));
  QCOMPARE(anchors.holdDownDiaMm, 20.0);
  QCOMPARE(anchors.holdDownEmbedMm, 480.0);
  QCOMPARE(anchors.holdDownOffsetMm, 100.0);
  const auto ground = doc::foundationGroundOf(m.document());
  QCOMPARE(ground.surveyMethod, std::string("スクリューウエイト貫入試験"));
  QVERIFY(ground.allowableKNm2 && *ground.allowableKNm2 == 30.0);
  QCOMPARE(doc::structuralSpecsOf(m.document()).roofing, std::string("化粧スレート"));
  // Three tabs changed by one OK: one undo step (lane mcpaudit2; three before).
  QVERIFY(m.undo());
  QVERIFY(doc::structuralSpecsOf(m.document()).empty());
  QVERIFY(doc::foundationGroundOf(m.document()).empty());
  QVERIFY(doc::Modeler::structuralMaterialsOf(m.document()).empty());
}

void GuiPhase1::drawingWordDraggedOnPreview() {
  Fixture f;
  QVERIFY(f.setUp(1820, 1820));
  auto& m = f.window.modeler();
  const auto made = m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":4,"storeys":1}})");
  QVERIFY2(made, made.error().c_str());
  DrawingDialog dialog(m.document(), &f.window);
  dialog.setLabelMover([&](const std::string& key, std::optional<std::pair<double, double>> offset) {
    return m.setLabelPlacement(key, offset);
  });
  dialog.resize(1100, 720);
  dialog.show();
  QVERIFY(QTest::qWaitForWindowExposed(&dialog));
  auto* kind = dialog.findChild<QComboBox*>(QStringLiteral("drawingKind"));
  // (lane plainframe1: the 基礎・土台伏図 has no words at its members any more; the 小屋伏図 has the beams' sections)
  const int foundation = kind->findText(QStringLiteral("小屋伏図"));
  QVERIFY(foundation >= 0);
  kind->setCurrentIndex(foundation);
  dialog.refreshNow();
  QVERIFY2(dialog.sheet().has_value(), qPrintable(dialog.lastError()));
  std::string key;
  gp_Pnt2d before;
  for (const draw::Item& i : dialog.sheet()->items)
    if (i.labelKey.find("|member|") != std::string::npos) {
      key = i.labelKey;
      before = i.points.front();
      break;
    }
  QVERIFY(!key.empty());
  auto* preview = dialog.findChild<QLabel*>(QStringLiteral("drawingPreview"));
  const auto at = dialog.labelOnPreview(key);
  QVERIFY(at.has_value());
  const QPoint from = at->toPoint(), to = from + QPoint(40, -30);
  QTest::mousePress(preview, Qt::LeftButton, {}, from);
  QTest::mouseMove(preview, from + QPoint(20, -15));
  QTest::mouseMove(preview, to);
  QTest::mouseRelease(preview, Qt::LeftButton, {}, to);
  const auto placed = doc::labelPlacementsOf(m.document());
  QVERIFY(placed.count(key));
  gp_Pnt2d after;
  for (const draw::Item& i : dialog.sheet()->items)
    if (i.labelKey == key) after = i.points.front();
  QVERIFY(after.X() > before.X() + 1);  // to the right and up, as dragged
  QVERIFY(after.Y() > before.Y() + 1);
  // One undo step takes it back.
  QVERIFY(m.undo());
  QVERIFY(doc::labelPlacementsOf(m.document()).empty());
}

// docs/392 (U5): a grid bubble dragged on the preview of the foundation plan: the bubble (its circle too) goes where it
// was dropped, kept in the project; one undo step takes it back.
void GuiPhase1::gridBubbleDraggedOnPreview() {
  Fixture f;
  QVERIFY(f.setUp(1820, 1820));
  auto& m = f.window.modeler();
  const auto made = m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":4,"storeys":1}})");
  QVERIFY2(made, made.error().c_str());
  DrawingDialog dialog(m.document(), &f.window);
  dialog.setLabelMover([&](const std::string& key, std::optional<std::pair<double, double>> offset) {
    return m.setLabelPlacement(key, offset);
  });
  dialog.resize(1100, 720);
  dialog.show();
  QVERIFY(QTest::qWaitForWindowExposed(&dialog));
  auto* kind = dialog.findChild<QComboBox*>(QStringLiteral("drawingKind"));
  const int foundation = kind->findText(QStringLiteral("基礎・土台伏図"));
  QVERIFY(foundation >= 0);
  kind->setCurrentIndex(foundation);
  dialog.refreshNow();
  QVERIFY2(dialog.sheet().has_value(), qPrintable(dialog.lastError()));
  std::string key;
  gp_Pnt2d before;
  gp_Vec2d beforeOffset;
  for (const draw::Item& i : dialog.sheet()->items)
    if (i.labelKey.find("|grid|") != std::string::npos) {
      key = i.labelKey;
      before = i.points.front();
      beforeOffset = gp_Vec2d(i.labelAnchor, i.points.front());
      break;
    }
  QVERIFY(!key.empty());
  const auto circles = [&](const gp_Pnt2d& at) {
    int n = 0;
    for (const draw::Item& i : dialog.sheet()->items)
      n += i.kind == draw::Item::Kind::Arc && i.centre.Distance(at) < 1.0;
    return n;
  };
  QCOMPARE(circles(before), 1);
  auto* preview = dialog.findChild<QLabel*>(QStringLiteral("drawingPreview"));
  const auto at = dialog.labelOnPreview(key);
  QVERIFY(at.has_value());
  const QPoint from = at->toPoint(), to = from + QPoint(-40, -30);  // left and up on the screen
  QTest::mousePress(preview, Qt::LeftButton, {}, from);
  QTest::mouseMove(preview, from + QPoint(-20, -15));
  QTest::mouseMove(preview, to);
  QTest::mouseRelease(preview, Qt::LeftButton, {}, to);
  QVERIFY(doc::labelPlacementsOf(m.document()).count(key));
  gp_Pnt2d after;
  gp_Vec2d afterOffset;
  for (const draw::Item& i : dialog.sheet()->items)
    if (i.labelKey == key) {
      after = i.points.front();
      afterOffset = gp_Vec2d(i.labelAnchor, i.points.front());
    }
  // To the left and up, as dragged, from the point it names (the drawing may sit a little elsewhere on the paper now).
  QVERIFY(afterOffset.X() < beforeOffset.X() - 1);
  QVERIFY(afterOffset.Y() > beforeOffset.Y() + 1);
  QCOMPARE(circles(after), 1);  // the circle went with its name
  QVERIFY(m.undo());
  QVERIFY(doc::labelPlacementsOf(m.document()).empty());
}

void GuiPhase1::timberInteriorSillsFromDialog() {
  using nlohmann::json;
  Fixture f;QVERIFY(f.setUp(1820,1820));auto& m=f.window.modeler();
  const auto made=m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":4,"storeys":1,"braces":[{"storey":1,"from":[2,0],"to":[2,1]}]}})");
  QVERIFY2(made,made.error().c_str());
  const auto frame=json::parse(*made).at("frame").get<std::string>();
  auto sills=[&]{int n=0;for(const auto& o:m.document().objects()) n+=o.attributes.count("kind") && o.attributes.at("kind")=="sill";return n;};
  const int before=sills();
  f.window.setSelection({frame});
  auto* action=f.window.findChild<QAction*>(QStringLiteral("timberFrameAction"));QVERIFY(action);
  bool seen=false;
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* table=dialog->findChild<QTableWidget*>(QStringLiteral("timberInteriorSills"));
    auto* add=dialog->findChild<QPushButton*>(QStringLiteral("timberAddInteriorSill"));
    auto* braces=dialog->findChild<QCheckBox*>(QStringLiteral("timberSillsUnderBraces"));
    auto* preview=dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
    if(!table || !add || !braces || !preview) { dialog->reject();return; }
    seen=table->rowCount()==0 && braces->isChecked();  // lane persona1a (K-03): on by default
    add->click();seen=seen && table->rowCount()==1;
    const int values[]={0,2,4,2};
    for(int c=0;c<4;++c) qobject_cast<QSpinBox*>(table->cellWidget(0,c))->setValue(values[c]);
    braces->setChecked(true);
    // docs/366 (U3): the stock and the sills' joint offset.
    auto* stock=dialog->findChild<QComboBox*>(QStringLiteral("timberStockLength"));
    auto* offset=dialog->findChild<QSpinBox*>(QStringLiteral("timberSillJointOffset"));
    seen=seen && stock && offset && offset->value()==150 && stock->currentData().toInt()==4000;
    if(stock) stock->setCurrentIndex(stock->findData(6000));  // longer than every run here: the counts below stay
    if(offset) offset->setValue(200);
    preview->click();
  });
  action->trigger();QVERIFY(seen);
  QVERIFY2(f.window.hasPendingProposal(),qPrintable(f.window.lastError()));
  f.window.applyProposal();QVERIFY2(!f.window.hasPendingProposal(),qPrintable(f.window.lastError()));
  const auto& group=std::get<doc::GroupNode>(m.document().find(frame)->recipe.base);
  const auto inputs=json::parse(group.constructionFrame).at("inputs");
  QCOMPARE(inputs.at("interior_sills").size(),std::size_t(1));
  QVERIFY(inputs.at("sills_under_braces").get<bool>());
  QCOMPARE(inputs.at("stock_length").get<int>(),6000);  // docs/366
  QCOMPARE(inputs.at("sill_joint_offset_mm").get<int>(),200);
  QCOMPARE(sills(),before+1);  // docs/362: the run (4 bays, one piece within the stock); lane persona1a (K-03): the one under the interior brace was there from the first frame (on by default)
  // Reopening shows the stored run and the option.
  seen=false;
  sbr::test::whenWindow(100,[&] {
    auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog) return;
    auto* table=dialog->findChild<QTableWidget*>(QStringLiteral("timberInteriorSills"));
    auto* braces=dialog->findChild<QCheckBox*>(QStringLiteral("timberSillsUnderBraces"));
    seen=table && braces && table->rowCount()==1 && braces->isChecked() &&
         qobject_cast<QSpinBox*>(table->cellWidget(0,2))->value()==4;
    dialog->reject();
  });
  f.window.setSelection({frame});action->trigger();QVERIFY(seen);
}

// Structural overlay: wall bars, markers and drawing; reading never edits the model,
// and an edit removes the drawing until the user updates it.
void GuiPhase1::structureDiagnosticsOverlayIsReadOnlyAndClearsOnEdit() {
  using nlohmann::json;
  Fixture f;QVERIFY(f.setUp(3000,2000));auto& m=f.window.modeler();
  auto wall=[](std::string id,std::string direction,double length) {
    return json{{"id",id},{"floor","1"},{"direction",direction},{"spec","brace_45x90"},{"start",{0,0}},
                {"end",direction=="X"?json{length,0}:json{0,length}},{"height_mm",3000},{"verified",true}};
  };
  const json inputs={{"height_m",6},{"co_designated",false},{"wind_coefficient_cm_m2",50},
      {"input_basis","GUIテストの仮想入力（実建物ではない）"},
      {"floors",{{{"id","1"},{"name","1階"},{"area_m2",50},{"weight_kn",98},{"wind_x_m2",30},{"wind_y_m2",6},{"walls_complete",true},
                  {"plan",{{"x",{0,10000}},{"y",{0,4000}}}}}}},
      {"walls",{wall("x","X",10000),wall("y","Y",4000)}}};
  QVERIFY(m.setWallCalculation(inputs.dump()));
  doc::Modeler::MemberSpec s;s.start={1500,1000,400};s.end={1500,1000,800};s.section.width=s.section.depth=90;
  s.role="floor_post";s.materialClass="timber";const auto post=m.createMember(s);QVERIFY(post);
  f.vp->syncNow();
  const auto before=serializeDocument(m.document());const auto revision=m.history().revision();
  auto* action=f.window.findChild<QAction*>(QStringLiteral("structureDiagnosticsAction"));QVERIFY(action);
  QVERIFY(f.window.findChild<QMenu*>(QStringLiteral("architectureTimberMenu"))->actions().contains(action));
  action->trigger();QTest::qWait(50);
  auto* panel=f.window.findChild<QDockWidget*>(QStringLiteral("structureDiagnosticsPanel"));QVERIFY(panel && panel->isVisible());
  auto* walls=panel->findChild<QTableWidget*>(QStringLiteral("structureWallTable"));
  auto* markers=panel->findChild<QTableWidget*>(QStringLiteral("structureMarkers"));
  auto* status=panel->findChild<QLabel*>(QStringLiteral("structureStatus"));
  auto* unassessed=panel->findChild<QLabel*>(QStringLiteral("structureUnassessed"));
  auto* overlay=panel->findChild<QCheckBox*>(QStringLiteral("structureOverlay"));
  auto* refresh=panel->findChild<QPushButton*>(QStringLiteral("structureRefresh"));
  QVERIFY(walls && markers && status && unassessed && overlay && refresh);
  QCOMPARE(walls->rowCount(),2);
  QCOMPARE(walls->item(0,3)->text(),QStringLiteral("足りている（壁量の比較のみ）"));
  QCOMPARE(walls->item(1,3)->text(),QStringLiteral("不足"));
  QVERIFY(qobject_cast<QProgressBar*>(walls->cellWidget(1,2))->text().contains(QStringLiteral("80%")));
  bool supportRow=false;
  for(int r=0;r<markers->rowCount();++r)
    supportRow=supportRow || (markers->item(r,0)->text()==QStringLiteral("支えなし") &&
                              markers->item(r,0)->data(Qt::UserRole).toStringList().contains(QString::fromStdString(*post)));
  QVERIFY(supportRow);
  QVERIFY(unassessed->text().contains(QStringLiteral("四分割法")) && unassessed->text().contains(QStringLiteral("N値")));
  QVERIFY(f.vp->diagnosticShapeCount()>=7);  // two walls, four side-part bands and the post marker
  auto* quarterTable=panel->findChild<QTableWidget*>(QStringLiteral("structureQuarterTable"));
  QVERIFY(quarterTable);QCOMPARE(quarterTable->rowCount(),2);
  QCOMPARE(quarterTable->item(0,4)->text(),QStringLiteral("つり合い不足"));  // the walls are all on one side
  QCOMPARE(serializeDocument(m.document()),before);QCOMPARE(m.history().revision(),revision);
  if(const auto capture=qEnvironmentVariable("SBR_STRUCTURE_CAPTURE");!capture.isEmpty()) {
    panel->grab().save(capture+QStringLiteral("-panel.png"));
    f.window.exportImage(capture+QStringLiteral("-model.png"));
  }
  // Hiding each marker source on screen keeps the walls (and the list).
  auto* frameMarks=panel->findChild<QCheckBox*>(QStringLiteral("structureFrameMarks"));
  auto* supportMarks=panel->findChild<QCheckBox*>(QStringLiteral("structureSupportMarks"));
  QVERIFY(frameMarks && supportMarks);
  const int markerRows=markers->rowCount();
  frameMarks->setChecked(false);supportMarks->setChecked(false);
  QCOMPARE(f.vp->diagnosticShapeCount(),std::size_t(6));QCOMPARE(markers->rowCount(),markerRows);
  auto* bands=panel->findChild<QCheckBox*>(QStringLiteral("structureQuarterBands"));QVERIFY(bands);
  bands->setChecked(false);QCOMPARE(f.vp->diagnosticShapeCount(),std::size_t(2));bands->setChecked(true);
  frameMarks->setChecked(true);supportMarks->setChecked(true);
  overlay->setChecked(false);QCOMPARE(f.vp->diagnosticShapeCount(),std::size_t(0));
  overlay->setChecked(true);QVERIFY(f.vp->diagnosticShapeCount()>=7);
  // An edit clears the drawing and asks for an update; updating draws again.
  gp_Trsf move;move.SetTranslation(gp_Vec(100,0,0));QVERIFY(m.transform({*post},move,"Move Post"));
  QTest::qWait(30);
  QCOMPARE(f.vp->diagnosticShapeCount(),std::size_t(0));
  QVERIFY(status->text().contains(QStringLiteral("モデルが変わりました")));
  QCOMPARE(walls->rowCount(),0);
  refresh->click();QVERIFY(f.vp->diagnosticShapeCount()>=7);QCOMPARE(walls->rowCount(),2);
  panel->close();QCOMPARE(f.vp->diagnosticShapeCount(),std::size_t(0));
}

// Choosing a level shows a floor plan cut at FL+1100 (view only); 3D removes it. The sill
// entry switches to the sill-top plan and two grid clicks draw a sill on its top edge.
void GuiPhase1::planLevelCutsAboveAndSillToolDrawsOnSillTop() {
  using nlohmann::json;
  Fixture f;QVERIFY(f.setUp(1820,910));auto& m=f.window.modeler();
  QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":2,"storeys":1}})"));
  f.vp->syncNow();
  const doc::FloorLevel* first=nullptr;const doc::FloorLevel* sillTop=nullptr;
  for(const auto& l:m.levels()) {
    const auto name=QString::fromStdString(l.name);
    if(name.endsWith(QStringLiteral("1FL"))) first=&l;
    if(name.endsWith(QStringLiteral("土台天端"))) sillTop=&l;
  }
  QVERIFY(first && sillTop);
  const double firstZ=first->elevation,sillZ=sillTop->elevation;const std::string firstId=first->id;
  const auto before=serializeDocument(m.document());
  auto* levelButton=f.window.findChild<QToolButton*>(QStringLiteral("architecturePlanLevel"));QVERIFY(levelButton);
  emit levelButton->menu()->aboutToShow();
  auto* pick=f.window.findChild<QAction*>(QStringLiteral("architectureLevel_")+QString::fromStdString(firstId));QVERIFY(pick);
  pick->trigger();
  QVERIFY(f.vp->planCut().has_value());QCOMPARE(*f.vp->planCut(),firstZ+1100);
  QVERIFY(levelButton->toolTip().contains(QStringLiteral("切断")));
  const auto capture=qEnvironmentVariable("SBR_PLAN_CAPTURE");
  if(!capture.isEmpty()) {f.vp->syncNow();f.vp->fitAll();QTest::qWait(50);f.window.exportImage(capture+QStringLiteral("-1fl.png"));}
  QCOMPARE(serializeDocument(m.document()),before);  // a view setting only
  f.window.findChild<QAction*>(QStringLiteral("architecture3D"))->trigger();
  QVERIFY(!f.vp->planCut().has_value());
  // The sill entry: the sill-top plan, cut just above it.
  auto* sill=f.window.findChild<QAction*>(QStringLiteral("memberEntry_sill"));QVERIFY(sill);
  QVERIFY(f.window.findChild<QToolButton*>(QStringLiteral("architectureMember_sill")));
  sill->trigger();f.vp->syncNow();QTest::qWait(50);
  QVERIFY(f.vp->planCut().has_value());QCOMPARE(*f.vp->planCut(),sillZ+1);
  QCOMPARE(f.vp->workOffset(),sillZ);
  if(!capture.isEmpty()) {f.vp->fitAll();QTest::qWait(50);f.window.exportImage(capture+QStringLiteral("-sill.png"));}
  // Zoom to the frame as a user would: at the fixture's far view one pixel is ~20 mm and a
  // joist corner 22.5 mm from the crossing shares its pixel.
  f.vp->fitAll();f.vp->syncNow();QTest::qWait(50);
  const std::size_t count=m.document().objects().size();
  click(f.vp,f.vp->toWidget(gp_Pnt(910,910,sillZ)));
  QTest::qWait(30);
  click(f.vp,f.vp->toWidget(gp_Pnt(2730,910,sillZ)));
  QTest::qWait(30);
  QVERIFY2(m.document().objects().size()==count+1,qPrintable(f.window.lastError()));
  const auto& made=m.document().objects().back();
  QCOMPARE(made.attributes.at("kind"),std::string("sill"));
  QCOMPARE(made.attributes.at("material_class"),std::string("timber"));
  const auto b=m.document().worldBounds(made);
  QVERIFY2(std::abs(b.CornerMax().Z()-sillZ)<1,qPrintable(QString::number(b.CornerMax().Z())));
  QVERIFY2(std::abs((b.CornerMax().X()-b.CornerMin().X())-1820)<1,qPrintable(QString::number(b.CornerMax().X()-b.CornerMin().X())));
  QTest::keyClick(f.vp,Qt::Key_Escape);
}

// An opening's door kind is chosen in the properties panel (one undo step) and its symbol is
// drawn in the plan cut that passes through it, not in 3D or above it.
void GuiPhase1::openingFittingFromPanelShowsInPlanCut() {
  using nlohmann::json;
  Fixture f;QVERIFY(f.setUp());auto& m=f.window.modeler();
  const auto walls=m.createWalls({gp_Pnt(0,100,0),gp_Pnt(6000,100,0)},200,3000);QVERIFY(walls && walls->size()==1);
  const auto host=m.placeOpenings(walls->front(),gp_Dir(0,-1,0),1,900,2100,0,std::nullopt);
  QVERIFY2(host,host?"":host.error().c_str());
  f.vp->syncNow();
  f.window.setSelection({*host});
  QApplication::processEvents();
  auto* kind=f.window.findChild<QComboBox*>(QStringLiteral("openingFitting1"));QVERIFY(kind);
  QCOMPARE(kind->currentIndex(),0);  // なし
  // docs/188: the kind, then the way it opens.
  const int swing=kind->findText(QStringLiteral("片開き"));QVERIFY(swing>0);
  kind->setCurrentIndex(swing);
  emit kind->activated(swing);
  QTRY_VERIFY(m.document().find(*host)->attributes.count("opening_fittings"));
  QApplication::processEvents();
  {
    auto* way=f.window.findChild<QComboBox*>(QStringLiteral("openingWay1"));QVERIFY(way);
    QVERIFY(f.window.findChild<QToolButton*>(QStringLiteral("openingWayInPlan1")));
    const int right=way->findText(QStringLiteral("右吊元・内開き"));QVERIFY(right>=0);
    way->setCurrentIndex(right);
    emit way->activated(right);
    QTRY_COMPARE(json::parse(m.document().find(*host)->attributes.at("opening_fittings")).begin().value().value("hinge",std::string()),std::string("right"));
  }
  const json stored=json::parse(m.document().find(*host)->attributes.at("opening_fittings"));
  QCOMPARE(stored.size(),std::size_t(1));  // kept under the opening's id, not its number
  QCOMPARE(stored.begin().value().at("hinge").get<std::string>(),std::string("right"));
  // docs/157: the frame's size typed in; another kind keeps it; both undone again.
  {
    QApplication::processEvents();
    auto* frame=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("opening_frame_1"));QVERIFY(frame);
    QVERIFY(frame->isEnabled());
    QVERIFY(std::abs(frame->value()-30)<1e-9);
    const auto steps=m.history().undoCount();
    frame->setValue(50);
    emit frame->editingFinished();
    QTRY_COMPARE(m.history().undoCount(),steps+1);
    auto fitting=[&]{return json::parse(m.document().find(*host)->attributes.at("opening_fittings")).begin().value();};
    QCOMPARE(fitting().value("frame",0.0),50.0);
    QApplication::processEvents();
    auto* kind2=f.window.findChild<QComboBox*>(QStringLiteral("openingFitting1"));QVERIFY(kind2);
    QCOMPARE(kind2->currentText(),QStringLiteral("片開き"));  // still found with its size
    auto* way2=f.window.findChild<QComboBox*>(QStringLiteral("openingWay1"));QVERIFY(way2);
    QCOMPARE(way2->currentText(),QStringLiteral("右吊元・内開き"));
    const int left=way2->findText(QStringLiteral("左吊元・内開き"));QVERIFY(left>=0);
    way2->setCurrentIndex(left);
    emit way2->activated(left);
    QTRY_COMPARE(m.history().undoCount(),steps+2);
    QCOMPARE(fitting().value("hinge",std::string()),std::string("left"));
    QCOMPARE(fitting().value("frame",0.0),50.0);
    QVERIFY(m.undo());
    QVERIFY(m.undo());
    QVERIFY(!fitting().contains("frame"));
    // docs/171: this door registered as a fitting type (one step), then the type chosen again.
    QApplication::processEvents();
    QVERIFY(f.window.findChild<QPushButton*>(QStringLiteral("openingRegisterFittingType1")));
    const auto before=m.history().undoCount();
    QVERIFY(f.window.registerFittingType(*host,1,QString::fromStdString(fitting().dump()),QStringLiteral("SD-1")));
    QCOMPARE(m.history().undoCount(),before+1);
    QCOMPARE(fitting().value("type_name",std::string()),std::string("SD-1"));
    QCOMPARE(fitting().value("hinge",std::string()),std::string("right"));
    const auto saved = m.fittingOpeningSize("SD-1");
    const auto openings = m.openings(*host);
    QVERIFY(saved && openings && !openings->empty());
    QCOMPARE(saved->width, openings->front().width);
    QCOMPARE(saved->height, openings->front().height);
    QCOMPARE(saved->sill, openings->front().sill);
    QApplication::processEvents();
    auto* type=f.window.findChild<QComboBox*>(QStringLiteral("openingFittingType1"));QVERIFY(type);
    QCOMPARE(type->currentText(),QStringLiteral("SD-1"));
    // "型なし": the name off, the door as it is.
    type->setCurrentIndex(0);
    emit type->activated(0);
    QTRY_VERIFY(!fitting().contains("type_name"));
    QCOMPARE(fitting().value("type",std::string()),std::string("swing_single"));
    QVERIFY(m.undo());
    // Lane comparefix1: a type chosen brings its size with it (one undo step), and the size typed by hand is told.
    const double own=m.openings(*host)->front().width;
    QVERIFY(m.setOpeningSize(*host,{1},own-60.0,std::nullopt));
    QApplication::processEvents();
    const auto before2=m.history().undoCount();
    type=f.window.findChild<QComboBox*>(QStringLiteral("openingFittingType1"));QVERIFY(type);
    type->setCurrentIndex(type->findText(QStringLiteral("SD-1")));
    emit type->activated(type->currentIndex());
    QTRY_COMPARE(m.openings(*host)->front().width,own);
    QCOMPARE(m.history().undoCount(),before2+1);
    QCOMPARE(fitting().value("hinge",std::string()),std::string("right"));
    QVERIFY2(f.window.statusText().contains(QStringLiteral("手で変えてあった")),qPrintable(f.window.statusText()));
    QVERIFY(m.undo());
    QVERIFY(m.undo());
    QVERIFY(m.undo());
  }
  f.vp->syncNow();
  QCOMPARE(f.vp->openingSymbolEdgeCount(),std::size_t(0));  // 3D: no symbols
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setPlanCut(1100.0);
  QCOMPARE(f.vp->openingSymbolEdgeCount(),std::size_t(2));  // leaf + arc
  f.vp->setPlanCut(2500.0);
  QCOMPARE(f.vp->openingSymbolEdgeCount(),std::size_t(0));  // above the door
  f.vp->setPlanCut(1100.0);
  m.undo();m.undo();f.vp->syncNow();  // the way, then the kind (docs/188: two choices)
  QCOMPARE(f.vp->openingSymbolEdgeCount(),std::size_t(0));  // undone with the fitting
  f.vp->setPlanCut(std::nullopt);
  // The panel also moves and removes one opening; the other keeps its fitting (docs/90 G-01).
  const auto two=m.placeOpeningAt(*host,gp_Dir(0,-1,0),gp_Pnt(4500,0,0),800,1200,900,R"({"type":"window"})");
  QVERIFY2(two,two?"":two.error().c_str());
  QCOMPARE(*two,*host);  // the wall stays the same object
  f.window.setSelection({*host});
  QApplication::processEvents();
  auto* offset=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("openingOffset2"));QVERIFY(offset);
  QVERIFY2(std::abs(offset->value()-4100)<1e-6,qPrintable(QString::number(offset->value())));
  offset->setValue(4300);
  emit offset->editingFinished();
  QTRY_VERIFY(std::abs(m.openings(*host)->at(1).offset-4300)<1e-6);
  QApplication::processEvents();
  auto* remove=f.window.findChild<QToolButton*>(QStringLiteral("openingRemove1"));QVERIFY(remove);
  remove->click();
  QTRY_COMPARE(m.openings(*host)->size(),std::size_t(1));
  const json left=json::parse(m.document().find(*host)->attributes.at("opening_fittings"));
  QCOMPARE(left.size(),std::size_t(1));
  QCOMPARE(left.begin().value().at("type").get<std::string>(),std::string("window"));
  QVERIFY(m.undo());
  QCOMPARE(m.openings(*host)->size(),std::size_t(2));
}

// The wall kind is chosen on the architecture toolbar: a closed outline drawn on the column
// lines gets the siding build-up outside, whichever way round it was clicked. In the plan cut
// the walls are cut open (no cap) so the columns inside show; other objects keep the cap.
void GuiPhase1::wallTypeFromToolbarAndColumnsShowInPlanCut() {
  Fixture f;QVERIFY(f.setUp(2000,1500));auto& m=f.window.modeler();
  auto* kind=f.window.findChild<QComboBox*>(QStringLiteral("architectureWallType"));QVERIFY(kind);
  auto* flip=f.window.findChild<QToolButton*>(QStringLiteral("architectureWallFlip"));QVERIFY(flip);
  QVERIFY(!flip->isEnabled());
  const int siding=kind->findData(QStringLiteral("exterior_siding"));QVERIFY(siding>0);
  kind->setCurrentIndex(siding);
  emit kind->activated(siding);
  QCOMPARE(f.window.wallTool().settings().type,std::string("exterior_siding"));
  QVERIFY(flip->isEnabled());
  QVERIFY(f.window.statusText().contains(QStringLiteral("窯業系サイディング")));
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->fitAll();f.vp->syncNow();QTest::qWait(30);
  // Anticlockwise, on the column lines.
  for(const gp_Pnt& p:{gp_Pnt(0,0,0),gp_Pnt(3640,0,0),gp_Pnt(3640,2730,0),gp_Pnt(0,2730,0),gp_Pnt(0,0,0)}) {
    click(f.vp,f.vp->toWidget(p));QTest::qWait(20);
  }
  std::vector<doc::ObjectId> walls;Bnd_Box all;
  for(const doc::Object& o:m.document().objects())
    if(o.attributes.count("wall_type")) {walls.push_back(o.id);all.Add(m.document().worldBounds(o));}
  QCOMPARE(walls.size(),std::size_t(4));
  // Outside faces out: 95.5 beyond the lines (clicks are within a few mm).
  QVERIFY2(std::abs(all.CornerMin().X()+95.5)<15,qPrintable(QString::number(all.CornerMin().X())));
  QVERIFY2(std::abs(all.CornerMax().Y()-2730-95.5)<15,qPrintable(QString::number(all.CornerMax().Y())));
  QTest::keyClick(f.vp,Qt::Key_Escape);
  f.window.activateTool(MainWindow::ToolId::Select);
  // A slab is not a wall: it keeps the filled cut.
  QVERIFY(m.createSlab({gp_Pnt(0,0,0),gp_Pnt(3640,0,0),gp_Pnt(3640,2730,0),gp_Pnt(0,2730,0)},0,150));
  f.vp->syncNow();
  QCOMPARE(f.vp->wallsCutOpen(),std::size_t(0));  // 3D: nothing cut
  QCOMPARE(f.vp->wallOutlineEdgeCount(),std::size_t(0));
  f.vp->setPlanCut(1100.0);
  QCOMPARE(f.vp->wallsCutOpen(),std::size_t(4));
  // Cut open, the walls' cut lines are drawn instead (both faces of each wall).
  const std::size_t outline=f.vp->wallOutlineEdgeCount();
  QVERIFY2(outline>=8,qPrintable(QString::number(outline)));
  f.vp->setPlanCut(50000.0);  // above the walls: no line
  QCOMPARE(f.vp->wallOutlineEdgeCount(),std::size_t(0));
  f.vp->setPlanCut(1100.0);
  // A wall made while the cut is on is cut open too.
  QVERIFY(m.createTypedWalls({gp_Pnt(1820,0,0),gp_Pnt(1820,2730,0)},2400,"interior_board"));
  f.vp->syncNow();
  QCOMPARE(f.vp->wallsCutOpen(),std::size_t(5));
  const auto capture=qEnvironmentVariable("SBR_WALL_CAPTURE");
  if(!capture.isEmpty()) {
    // With a timber frame under the walls: its columns show through the cut walls.
    QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":4,"y_bays":3,"storeys":1}})"));
    f.vp->syncNow();f.vp->fitAll();QTest::qWait(80);
    f.window.exportImage(capture);
  }
  QVERIFY(f.vp->wallOutlineEdgeCount()>outline);  // the new wall's line too
  f.vp->setPlanCut(std::nullopt);
  QCOMPARE(f.vp->wallsCutOpen(),std::size_t(0));
  QCOMPARE(f.vp->wallOutlineEdgeCount(),std::size_t(0));
}

// docs/195 (checklist 2-5): in the plan mode on screen the line two walls of one build-up share
// (the diagonal of a mitred corner, the butt line of a plain corner) is not drawn; walls of
// different build-ups keep the line between them.
void GuiPhase1::planCutLeavesOutSeamsBetweenWallsOfOneBuildUp() {
  Fixture f;QVERIFY(f.setUp(2000,1500));auto& m=f.window.modeler();
  using Json=nlohmann::json;
  api::CommandApi api(m);
  const auto made=Json::parse(api.execute(Json{{"command","create_wall"},{"args",{
      {"points",{{0,0},{3640,0},{3640,2730},{0,2730},{0,0}}},{"type","exterior_siding"},{"height",2400},{"mitre",true}}}}.dump()));
  QVERIFY2(made["ok"].get<bool>(),made.dump().c_str());
  QVERIFY(m.createTypedWalls({gp_Pnt(1820,0,0),gp_Pnt(1820,2730,0)},2400,"interior_board"));
  const auto slab=m.createSlab({gp_Pnt(0,0,0),gp_Pnt(3640,0,0),gp_Pnt(3640,2730,0),gp_Pnt(0,2730,0)},0,150);
  QVERIFY(slab);
  // docs/196: a floor painted dark does not show through the open-cut walls.
  QVERIFY(Json::parse(api.execute(Json{{"command","paint"},{"args",{{"ids",{*slab}},{"color","#8a5a2b"}}}}.dump()))["ok"].get<bool>());
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setPlanCut(1100.0);
  f.vp->syncNow();f.vp->fitAll();QTest::qWait(30);
  const TopoDS_Shape lines=f.vp->wallOutlineShape();
  QVERIFY(!lines.IsNull());
  // No drawn line runs across a corner (along a diagonal) or across the outer walls' band at a
  // corner; the partition (another build-up) still has its line where it meets the outer wall.
  int diagonals=0,partitionEnds=0,acrossTheTee=0;
  for(TopExp_Explorer e(lines,TopAbs_EDGE);e.More();e.Next()) {
    BRepAdaptor_Curve c(TopoDS::Edge(e.Current()));
    if(c.GetType()!=GeomAbs_Line) continue;
    const gp_Pnt p=c.Value(c.FirstParameter()),q=c.Value(c.LastParameter());
    const double dx=std::abs(q.X()-p.X()),dy=std::abs(q.Y()-p.Y());
    if(dx>1 && dy>1) ++diagonals;
    // Across the band (shorter than the wall is thick) near x = 1820: the partition's ends.
    if(std::abs(p.X()-q.X())>1 && p.Distance(q)<200 && std::abs((p.X()+q.X())/2-1820)<150) ++partitionEnds;
    // docs/196: the outer walls' inner faces (inside the room's lines) do not run on across the
    // partition's ends (a T).
    const bool inner=(p.Y()>1 && p.Y()<200) || (p.Y()>2530 && p.Y()<2729);
    if(dy<1 && inner && std::min(p.X(),q.X())<1820 && std::max(p.X(),q.X())>1820) ++acrossTheTee;
  }
  QCOMPARE(diagonals,0);
  QCOMPARE(partitionEnds,0);  // the partition's end lines are not drawn either
  QCOMPARE(acrossTheTee,0);
  QVERIFY2(f.vp->wallFloorFaceCount()>=5,qPrintable(QString::number(f.vp->wallFloorFaceCount())));
  // Seen from above through the open cut, nor do the walls' own edges along a corner's diagonal
  // show: each outer wall leaves out the top and bottom of its two mitres.
  for(const auto& id:made["result"]["ids"])
    QVERIFY2(f.vp->hiddenEdgeCount(id.get<std::string>())>=4,qPrintable(QString::number(f.vp->hiddenEdgeCount(id.get<std::string>()))));
  const auto capture=qEnvironmentVariable("SBR_SEAM_CAPTURE");
  if(!capture.isEmpty()) f.window.exportImage(capture);
}

// Walls already drawn change their build-up from the toolbar picker (with them selected) or
// the properties panel: the line stays, the outside faces out, 外⇄内 turns it round.
void GuiPhase1::drawnWallsChangeTypeFromToolbarAndPanel() {
  Fixture f;QVERIFY(f.setUp());auto& m=f.window.modeler();
  const auto ring=m.createWalls({gp_Pnt(0,0,0),gp_Pnt(3640,0,0),gp_Pnt(3640,2730,0),gp_Pnt(0,2730,0),gp_Pnt(0,0,0)},200,2800);
  QVERIFY(ring && ring->size()==4);
  f.vp->syncNow();
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection(*ring);
  QApplication::processEvents();
  auto bounds=[&] {Bnd_Box b;for(const auto& id:*ring) b.Add(m.document().worldBounds(*m.document().find(id)));return b;};
  auto* kind=f.window.findChild<QComboBox*>(QStringLiteral("architectureWallType"));QVERIFY(kind);
  const int mortar=kind->findData(QStringLiteral("exterior_lath_mortar"));QVERIFY(mortar>0);
  kind->setCurrentIndex(mortar);
  emit kind->activated(mortar);
  QCOMPARE(m.document().find(ring->front())->attributes.at("wall_type"),std::string("exterior_lath_mortar"));
  QVERIFY(std::abs(bounds().CornerMin().X()+111.5)<1e-6);  // outside faces out
  auto* flip=f.window.findChild<QToolButton*>(QStringLiteral("architectureWallFlip"));QVERIFY(flip&&flip->isEnabled());
  flip->toggle();
  QVERIFY2(std::abs(bounds().CornerMin().X()+65)<1e-6,qPrintable(QString::number(bounds().CornerMin().X())));
  m.undo();
  QVERIFY(std::abs(bounds().CornerMin().X()+111.5)<1e-6);
  // The panel (one wall selected): board both sides on that wall; its neighbours are refitted.
  f.window.setSelection({ring->front()});
  QApplication::processEvents();
  auto* panelType=f.window.findChild<QComboBox*>(QStringLiteral("wallType"));QVERIFY(panelType);
  const int board=panelType->findData(QStringLiteral("interior_board"));QVERIFY(board>0);
  panelType->setCurrentIndex(board);
  emit panelType->activated(board);
  QTRY_VERIFY(m.document().find(ring->front())->attributes.at("wall_type")==std::string("interior_board"));
  QCOMPARE(m.document().find(ring->back())->attributes.at("wall_type"),std::string("exterior_lath_mortar"));
  const Bnd_Box first=m.document().worldBounds(*m.document().find(ring->front()));
  QVERIFY2(std::abs(first.CornerMin().Y()+65)<1e-6,qPrintable(QString::number(first.CornerMin().Y())));
}

// The opening tool's settings carry the door kind: the opening it cuts has the symbol at once.
void GuiPhase1::openingToolPlacesWithAFitting() {
  Fixture f;QVERIFY(f.setUp(2000,1500));auto& m=f.window.modeler();
  const auto walls=m.createWalls({gp_Pnt(0,100,0),gp_Pnt(6000,100,0)},200,3000);QVERIFY(walls&&walls->size()==1);
  OpeningTool::Settings s{1600,2000,0};
  s.fitting=R"({"type":"sliding_bi"})";
  f.window.openingTool().setSettings(s);
  QVERIFY(f.window.openingTool().settingsText().contains(QStringLiteral("両引き")));
  f.vp->lockView(Viewport::StandardView::Top);
  f.vp->setPlanCut(1100.0);
  f.vp->fitAll();f.vp->syncNow();QTest::qWait(30);
  f.window.activateTool(MainWindow::ToolId::Opening);
  move(f.vp,f.vp->toWidget(gp_Pnt(3000,100,1100)));QTest::qWait(20);
  click(f.vp,f.vp->toWidget(gp_Pnt(3000,100,1100)));QTest::qWait(30);
  doc::ObjectId host;
  for(const doc::Object& o:m.document().objects()) if(o.attributes.count("opening_fittings")) host=o.id;
  QVERIFY2(!host.empty(),qPrintable(f.window.lastError()));
  QVERIFY(m.document().find(host)->attributes.at("opening_fittings").find("sliding_bi")!=std::string::npos);
  f.vp->syncNow();
  QVERIFY(f.vp->openingSymbolEdgeCount()>0);
  f.vp->setPlanCut(std::nullopt);
}

// The Tools menu is a short list of groups (the drawing tools in their own submenu), and the
// proposal bar has its own readable colours (white text on dark blue) in either theme.
void GuiPhase1::toolsMenuIsGroupedAndProposalBarIsReadable() {
  Fixture f;QVERIFY(f.setUp());
  QMenu* tools=nullptr;
  for(auto* a:f.window.menuBar()->actions()) if(a->text().startsWith(QStringLiteral("ツール"))) tools=a->menu();
  QVERIFY(tools);
  int topLevel=0;for(auto* a:tools->actions()) topLevel+=!a->isSeparator();
  QVERIFY2(topLevel<=10,qPrintable(QString::number(topLevel)));
  auto inMenu=[&](const char* menu,const char* action) {
    auto* m=f.window.findChild<QMenu*>(QLatin1String(menu));
    auto* a=f.window.findChild<QAction*>(QLatin1String(action));
    return m && a && m->actions().contains(a);
  };
  QVERIFY(inMenu("timberToolsMenu","timberFrameAction"));
  QVERIFY(inMenu("timberToolsMenu","structureDiagnosticsAction"));
  QVERIFY(inMenu("foundationToolsMenu","foundationMatAction"));
  QVERIFY(inMenu("datumsMenu","createGridAction"));
  QVERIFY(inMenu("membersMenu","memberEntry_sill"));
  QCOMPARE(f.window.findChild<QMenu*>(QStringLiteral("drawingToolsMenu"))->actions().size(),
           f.window.findChild<QDockWidget*>(QStringLiteral("toolsPalette"))->findChildren<QToolButton*>().size());
  // Shortcuts still reach the tools from inside the submenu.
  QAction* rectangle=nullptr;
  for(auto* a:f.window.findChild<QMenu*>(QStringLiteral("drawingToolsMenu"))->actions()) if(a->shortcut()==QKeySequence(QStringLiteral("R"))) rectangle=a;
  QVERIFY(rectangle);QTest::keyClick(f.vp,Qt::Key_R);QVERIFY(rectangle->isChecked());
  QTest::keyClick(f.vp,Qt::Key_Space);
  auto* label=f.window.findChild<QLabel*>(QStringLiteral("proposalSummary"));QVERIFY(label);
  auto* bar=label->parentWidget();QVERIFY(bar->styleSheet().contains(QStringLiteral("#1a5fb4")));
  QVERIFY(bar->styleSheet().contains(QStringLiteral("QLabel#proposalSummary { color: #ffffff")));
  QVERIFY(bar->testAttribute(Qt::WA_StyledBackground));
}

void GuiPhase1::timberFramePreviewApplyLevelsAndUndo() {
  Fixture f;
  QVERIFY(f.setUp(4550, 3640));
  QElapsedTimer timer;
  timer.start();
  QVERIFY2(f.window.previewTimberFrame("{}"), qPrintable(f.window.lastError()));
  QVERIFY(f.window.hasPendingProposal());
  QVERIFY(f.window.modeler().document().objects().empty());
  f.window.applyProposal();
  QVERIFY(!f.window.hasPendingProposal());
  QVERIFY(f.window.modeler().document().objects().size() > 750);
  QCOMPARE(f.window.modeler().history().undoCount(), std::size_t(1));
  f.vp->syncNow();
  f.vp->fitAll();
  QTest::qWait(100);
  qInfo() << "Timber preview, apply and display ms:" << timer.elapsed();
  const QString capture = qEnvironmentVariable("SBR_FRAME_CAPTURE");
  if (!capture.isEmpty()) QVERIFY(f.window.exportImage(capture));
  timer.restart();
  f.window.modeler().setTagVisible("金物", false);
  f.vp->syncNow();
  QTest::qWait(30);
  qInfo() << "Timber hardware hide and display ms:" << timer.elapsed();
  for (const auto& o : f.window.modeler().document().objects())
    if (o.layer == "金物") QVERIFY(!f.window.modeler().document().isVisible(o.id));
  QVERIFY(f.window.modeler().undo());
  doc::ObjectId root;
  for (const auto& o : f.window.modeler().document().objects()) {
    const auto* group = std::get_if<doc::GroupNode>(&o.recipe.base);
    if (group && !group->constructionFrame.empty()) {
      root = o.id;
      break;
    }
  }
  QVERIFY(!root.empty());
  timer.restart();
  gp_Trsf shift;
  shift.SetTranslation(gp_Vec(300, 0, 0));
  QVERIFY(f.window.modeler().transform({root}, shift, "Move Frame"));
  f.vp->syncNow();
  QTest::qWait(50);
  qInfo() << "Timber whole-frame move and display ms:" << timer.elapsed();
  QVERIFY(f.window.modeler().undo());
  QVERIFY(f.window.modeler().undo());
  QVERIFY(f.window.modeler().document().objects().empty());
  QVERIFY(f.window.modeler().levels().empty());
  QVERIFY(f.window.modeler().document().definitions().empty());
  QVERIFY(f.window.modeler().redo());
  auto levels = f.window.modeler().levels();
  for (auto& l : levels)
    if (l.name.find("桁天端") != std::string::npos) l.elevation += 300;
  QVERIFY(f.window.modeler().setLevels(levels));
  f.vp->syncNow();
  QTest::qWait(50);
  QVERIFY(f.window.previewTimberFrame(R"({"storeys":1,"x_bays":2,"y_bays":2})"));
  f.window.rejectProposal();
  QVERIFY(!f.window.hasPendingProposal());
  f.window.setSelection({});
  auto* action = f.window.findChild<QAction*>(QStringLiteral("timberFrameAction"));
  QVERIFY(action);
  bool dialogSeen = false;
  sbr::test::whenWindow(100, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* x = dialog->findChild<QSpinBox*>(QStringLiteral("timberXBays"));
    auto* y = dialog->findChild<QSpinBox*>(QStringLiteral("timberYBays"));
    auto* button = dialog->findChild<QPushButton*>(QStringLiteral("timberPreview"));
    if (!x || !y || !button) {
      dialog->reject();
      return;
    }
    dialogSeen = true;
    x->setValue(2);
    y->setValue(2);
    button->click();
  });
  action->trigger();
  QVERIFY(dialogSeen);
  QVERIFY(f.window.hasPendingProposal());
  f.window.rejectProposal();
}


void GuiPhase1::frameChecksUpdateAndDiscardStaleResults() {
  Fixture f;
  QVERIFY(f.setUp(3000,3000));
  auto& m=f.window.modeler();
  const auto made=m.generateFrame(R"({"inputs":{"x_bays":3,"y_bays":3,"columns":[[1,1]]}})");
  QVERIFY2(made,made.error().c_str());
  doc::ObjectId upper;
  for(const auto& o:m.document().objects())
    if(o.attributes.count("frame_key") && o.attributes.at("frame_key")=="column/1/1/2") upper=o.id;
  QVERIFY(!upper.empty());
  auto* action=f.window.findChild<QAction*>(QStringLiteral("frameCheckAction")); QVERIFY(action); action->trigger();
  auto* panel=f.window.findChild<FrameCheckPanel*>(); QVERIFY(panel); QVERIFY(panel->isVisible());
  QTRY_VERIFY_WITH_TIMEOUT(!panel->resultJson().empty(),30000);
  const auto revision=m.history().revision();
  panel->invalidate();
  QVERIFY(panel->resultJson().empty());
  auto* debounce=panel->findChild<QTimer*>(QStringLiteral("frameCheckDebounce")); QVERIFY(debounce);
  // Launch without processing another event: editing now invalidates an
  // in-flight result even if the worker is already finishing it.
  QVERIFY(QMetaObject::invokeMethod(debounce,"timeout",Qt::DirectConnection));
  gp_Trsf shift; shift.SetTranslation(gp_Vec(200,200,0));
  QVERIFY(m.transform({upper},shift,"Free column move"));
  QVERIFY(panel->resultJson().empty());
  QTRY_VERIFY_WITH_TIMEOUT(!panel->resultJson().empty(),30000);
  const auto result=nlohmann::json::parse(panel->resultJson());
  QCOMPARE(result.at("revision").get<long long>(),static_cast<long long>(m.history().revision()));
  QVERIFY(m.history().revision()>revision);
  for(const auto* rule:{"MOD-01","TMB-01"}) {
    bool failed=false;
    for(const auto& row:result.at("results"))
      if(row.at("rule")==rule && row.at("status")=="fail")
        for(const auto& target:row.at("targets")) if(target==upper) failed=true;
    QVERIFY2(failed,rule);
  }
  auto* table=panel->findChild<QTableWidget*>(QStringLiteral("frameCheckResults")); QVERIFY(table);
  int targetRow=-1;
  for(int row=0;row<table->rowCount();++row)
    if(table->item(row,0)->data(Qt::UserRole).toStringList().contains(QString::fromStdString(upper))) {targetRow=row;break;}
  QVERIFY(targetRow>=0);
  emit table->cellDoubleClicked(targetRow,0);
  const auto selected=f.window.selection();
  QVERIFY(std::find(selected.begin(),selected.end(),upper)!=selected.end());
  QTemporaryDir dir; const auto path=dir.filePath(QStringLiteral("checks.csv")); QVERIFY(panel->exportCsv(path));
  QFile csv(path); QVERIFY(csv.open(QIODevice::ReadOnly)); const auto bytes=csv.readAll();
  QVERIFY(bytes.contains("reason_code")); QVERIFY(bytes.contains("construction-check-1"));
  QVERIFY(bytes.contains(QStringLiteral("意匠・概略").toUtf8()));
  QVERIFY(m.undo());
  QVERIFY(panel->resultJson().empty());
  QTRY_VERIFY_WITH_TIMEOUT(!panel->resultJson().empty(),30000);
  const auto restored=nlohmann::json::parse(panel->resultJson());
  for(const auto& row:restored.at("results")) if(row.at("rule")=="MOD-01")
    for(const auto& target:row.at("targets")) if(target==upper) QCOMPARE(row.at("status").get<std::string>(),std::string("pass"));
  const auto capture=qEnvironmentVariable("SBR_CHECK_CAPTURE");
  if(!capture.isEmpty()) QVERIFY(panel->grab().save(capture));
  panel->hide();
}

// Walls and slabs drawn at a level stand on it (docs/90 G-02): the panel shows the levels,
// changing a storey height takes them along, and a level chosen in the panel moves that end.
void GuiPhase1::wallAndSlabFollowTheirLevelsFromThePanel() {
  Fixture f;QVERIFY(f.setUp());auto& m=f.window.modeler();
  QVERIFY(m.setLevels({{"","1FL",0},{"","2FL",3000},{"","RFL",6000}}));
  std::string l1,l2,lr;
  for(const auto& l:m.levels()) (l.name=="1FL"?l1:l.name=="2FL"?l2:lr)=l.id;
  const auto walls=m.createWalls({gp_Pnt(0,100,0),gp_Pnt(6000,100,0)},200,3000);QVERIFY(walls && walls->size()==1);
  const auto slab=m.createSlab({gp_Pnt(0,0,0),gp_Pnt(6000,0,0),gp_Pnt(6000,4000,0),gp_Pnt(0,4000,0)},3000,200);QVERIFY(slab);
  const doc::ObjectId wall=walls->front();
  auto top=[&](const doc::ObjectId& id){return geom::exactBounds(m.document().worldShape(*m.document().find(id))).CornerMax().Z();};
  auto bottom=[&](const doc::ObjectId& id){return geom::exactBounds(m.document().worldShape(*m.document().find(id))).CornerMin().Z();};
  f.vp->syncNow();
  f.window.setSelection({wall});
  QApplication::processEvents();
  auto* base=f.window.findChild<QComboBox*>(QStringLiteral("levelBase"));QVERIFY(base);
  auto* upper=f.window.findChild<QComboBox*>(QStringLiteral("levelTop"));QVERIFY(upper);
  QCOMPARE(base->currentData().toString(),QString::fromStdString(l1));   // attached when drawn
  QCOMPARE(upper->currentData().toString(),QString::fromStdString(l2));
  // The storey height changes: the wall's top and the slab go with 2FL.
  QVERIFY(m.setLevels({{l1,"1FL",0},{l2,"2FL",3200},{lr,"RFL",6000}}));
  QVERIFY(std::abs(top(wall)-3200)<1e-6);
  QVERIFY(std::abs(top(*slab)-3200)<1e-6 && std::abs(bottom(*slab)-3000)<1e-6);
  QVERIFY(m.undo());
  QVERIFY(std::abs(top(wall)-3000)<1e-6);
  // The top put on the roof level in the panel: the wall reaches it now, one undo step.
  const auto steps=m.history().undoCount();
  const int roof=upper->findData(QString::fromStdString(lr));QVERIFY(roof>0);
  upper->setCurrentIndex(roof);
  emit upper->activated(roof);
  QTRY_VERIFY(std::abs(top(wall)-6000)<1e-6);
  QCOMPARE(m.history().undoCount(),steps+1);
  QVERIFY(std::abs(bottom(wall))<1e-6);
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  // Let go of the top: it stays where it is and no longer follows.
  QApplication::processEvents();
  upper=f.window.findChild<QComboBox*>(QStringLiteral("levelTop"));QVERIFY(upper);
  QCOMPARE(upper->currentData().toString(),QString::fromStdString(lr));
  upper->setCurrentIndex(0);
  emit upper->activated(0);
  QTRY_VERIFY(!m.document().find(wall)->attributes.count("top_level"));
  QVERIFY(m.setLevels({{l1,"1FL",0},{l2,"2FL",3000},{lr,"RFL",6500}}));
  QVERIFY(std::abs(top(wall)-6000)<1e-6);
  // A slab shows its one level.
  f.window.setSelection({*slab});
  QApplication::processEvents();
  QVERIFY(!f.window.findChild<QComboBox*>(QStringLiteral("levelBase")));
  auto* face=f.window.findChild<QComboBox*>(QStringLiteral("levelTop"));QVERIFY(face);
  QCOMPARE(face->currentData().toString(),QString::fromStdString(l2));
  // A refusal (the top below the foot) changes nothing and is reported.
  f.window.setSelection({wall});
  QApplication::processEvents();
  QVERIFY(m.attachToLevels({wall},std::optional<std::string>(l2),std::nullopt));  // foot on 2FL
  QApplication::processEvents();
  upper=f.window.findChild<QComboBox*>(QStringLiteral("levelTop"));QVERIFY(upper);
  const int ground=upper->findData(QString::fromStdString(l1));QVERIFY(ground>0);
  const double before=top(wall);
  upper->setCurrentIndex(ground);
  emit upper->activated(ground);
  QTRY_VERIFY(!f.window.lastError().isEmpty());
  QVERIFY(std::abs(top(wall)-before)<1e-6);
}

// A plan of a level shows that storey (docs/90 G-03): what belongs to the storeys below is
// left out of the view, the floor and what comes up through it stay, lines are never left out,
// and the model is not touched.
void GuiPhase1::planOfALevelLeavesOutTheStoreysBelow() {
  Fixture f;QVERIFY(f.setUp(2000,1500));auto& m=f.window.modeler();
  QVERIFY(m.setLevels({{"","1FL",0},{"","2FL",3000}}));
  std::string l1,l2;
  for(const auto& l:m.levels()) (l.name=="1FL"?l1:l2)=l.id;
  const auto lower=m.createWalls({gp_Pnt(0,0,0),gp_Pnt(6000,0,0)},200,3000);QVERIFY(lower);          // 1FL .. 2FL
  const auto upper=m.createWalls({gp_Pnt(0,0,3000),gp_Pnt(6000,0,3000)},200,2700);QVERIFY(upper);    // on 2FL
  const auto floor=m.createSlab({gp_Pnt(0,0,0),gp_Pnt(3000,0,0),gp_Pnt(3000,4000,0),gp_Pnt(0,4000,0)},3000,200);QVERIFY(floor);
  const doc::ObjectId beam=f.box(0,2000,6000,120,240);                      // a beam just under the floor
  { gp_Trsf t;t.SetTranslation(gp_Vec(0,0,2760));QVERIFY(m.transform({beam},t,"Move")); }
  const doc::ObjectId through=f.box(5000,3000,120,120,5700);                // a post through both storeys
  const doc::ObjectId footing=f.box(0,3500,6000,400,300);                   // below the ground floor
  { gp_Trsf t;t.SetTranslation(gp_Vec(0,0,-900));QVERIFY(m.transform({footing},t,"Move")); }
  const auto line=m.createPolyline({gp_Pnt(0,5000,0),gp_Pnt(6000,5000,0)});QVERIFY(line);                 // drawn on the ground

  f.vp->syncNow();
  for(const auto& id:{lower->front(),upper->front(),*floor,beam,through,footing,*line}) QVERIFY(f.vp->isDisplayed(id));

  // From the toolbar: the plan of 2FL.
  auto* level=f.window.findChild<QToolButton*>(QStringLiteral("architecturePlanLevel"));QVERIFY(level);
  auto* menu=level->menu();
  QVERIFY(QMetaObject::invokeMethod(menu,"aboutToShow"));
  auto* second=menu->findChild<QAction*>(QStringLiteral("architectureLevel_")+QString::fromStdString(l2));QVERIFY(second);
  second->trigger();
  QVERIFY(f.vp->planFloor() && std::abs(*f.vp->planFloor()-3000)<1e-9);
  QVERIFY(!f.vp->isDisplayed(lower->front()));   // the wall of the storey below
  QVERIFY(!f.vp->isDisplayed(footing));
  QVERIFY(f.vp->isDisplayed(upper->front()));
  QVERIFY(f.vp->isDisplayed(*floor));            // the floor itself
  QVERIFY(f.vp->isDisplayed(beam));              // its beam (starts 240 under the floor)
  QVERIFY(f.vp->isDisplayed(through));           // comes up through the floor
  QVERIFY(f.vp->isDisplayed(*line));             // lines are never left out
  QVERIFY2(f.window.statusText().contains(QStringLiteral("下の階は隠しています")),qPrintable(f.window.statusText()));
  // Something made below while in the plan stays out of it as well.
  const doc::ObjectId made=f.box(1000,1000,500,500,2000);
  f.vp->syncNow();
  QVERIFY(!f.vp->isDisplayed(made));

  // The plan of 1FL: the ground floor's wall shows, the footing does not; above the cut is clipped, not hidden.
  QVERIFY(QMetaObject::invokeMethod(menu,"aboutToShow"));
  auto* first=menu->findChild<QAction*>(QStringLiteral("architectureLevel_")+QString::fromStdString(l1));QVERIFY(first);
  first->trigger();
  QVERIFY(f.vp->isDisplayed(lower->front()));
  QVERIFY(f.vp->isDisplayed(made));
  QVERIFY(!f.vp->isDisplayed(footing));

  // Switched off in the menu: everything shows in the plan; on again: left out again.
  QVERIFY(QMetaObject::invokeMethod(menu,"aboutToShow"));
  auto* below=menu->findChild<QAction*>(QStringLiteral("architectureHideBelow"));QVERIFY(below && below->isChecked());
  below->setChecked(false);
  QVERIFY(!f.vp->planFloor());
  QVERIFY(f.vp->isDisplayed(footing));
  below->setChecked(true);
  QVERIFY(!f.vp->isDisplayed(footing));

  // Back to 3D: everything is shown again, and nothing of this changed the model.
  f.vp->unlockView();
  QVERIFY(!f.vp->planFloor());
  for(const auto& id:{lower->front(),upper->front(),*floor,beam,through,footing,*line}) QVERIFY(f.vp->isDisplayed(id));
  for(const auto& o:m.document().objects()) QVERIFY(o.visible);
}

// The properties panel opens with the part itself (docs/90 G-04): kind, storey, reference and
// sizes in the part's own words, in the same order for a wall and a slab; a wall's sizes stay
// editable with openings in it.
void GuiPhase1::partSectionShowsAWallInItsOwnWords() {
  Fixture f;QVERIFY(f.setUp(2000,1500));auto& m=f.window.modeler();
  QVERIFY(m.setLevels({{"","1FL",0},{"","2FL",3000}}));
  const auto walls=m.createTypedWalls({gp_Pnt(0,0,0),gp_Pnt(6000,0,0)},3000,"exterior_siding",105,false);
  QVERIFY2(walls,walls?"":walls.error().c_str());
  const doc::ObjectId wall=walls->front();
  const auto slab=m.createSlab({gp_Pnt(0,0,0),gp_Pnt(6000,0,0),gp_Pnt(6000,4000,0),gp_Pnt(0,4000,0)},3000,200);QVERIFY(slab);
  auto spin=[&](const char* key){return f.window.findChild<QDoubleSpinBox*>(QStringLiteral("partSize_")+QLatin1String(key));};
  auto top=[&](const doc::ObjectId& id){return geom::exactBounds(m.document().worldShape(*m.document().find(id))).CornerMax().Z();};
  f.vp->syncNow();
  f.window.setSelection({wall});
  QApplication::processEvents();
  auto* title=f.window.findChild<QLabel*>(QStringLiteral("partTitle"));QVERIFY(title);
  QVERIFY(title->text().contains(QStringLiteral("壁")));
  auto* reference=f.window.findChild<QLabel*>(QStringLiteral("partReference"));QVERIFY(reference);
  QVERIFY2(reference->text().contains(QStringLiteral("柱心")) && reference->text().contains(QStringLiteral("外側")),qPrintable(reference->text()));
  QVERIFY(f.window.findChild<QComboBox*>(QStringLiteral("wallType")));
  QVERIFY(f.window.findChild<QComboBox*>(QStringLiteral("levelBase")));
  QVERIFY(spin("length") && spin("thickness") && spin("height"));
  QVERIFY(std::abs(spin("length")->value()-6000)<1e-6);
  QVERIFY(std::abs(spin("thickness")->value()-160.5)<1e-6);
  QVERIFY(std::abs(spin("height")->value()-3000)<1e-6);
  QVERIFY(spin("thickness")->isEnabled());
  // The height typed there: one undo step.
  const auto steps=m.history().undoCount();
  spin("height")->setValue(2700);
  emit spin("height")->editingFinished();
  QTRY_VERIFY(std::abs(top(wall)-2700)<1e-6);
  QCOMPARE(m.history().undoCount(),steps+1);
  QVERIFY(m.undo());
  // With an opening the length and height still change; the thickness is the build-up's.
  const auto cut=m.placeOpenings(wall,gp_Dir(0,-1,0),1,1600,1200,900,std::nullopt,R"({"type":"sliding_double"})");
  QVERIFY2(cut,cut?"":cut.error().c_str());
  f.window.setSelection({wall});
  QApplication::processEvents();
  QVERIFY(spin("length") && spin("height") && spin("thickness"));
  QVERIFY(!spin("thickness")->isEnabled());
  QVERIFY(spin("height")->isEnabled());
  if(const auto shot=qEnvironmentVariable("SBR_PART_PANEL_SHOT");!shot.isEmpty()){
    QTest::qWait(200);
    QVERIFY(f.window.grab().save(shot));
  }
  spin("height")->setValue(3300);
  emit spin("height")->editingFinished();
  QTRY_VERIFY(std::abs(top(wall)-3300)<1e-6);
  QVERIFY(std::abs(m.openings(wall)->front().sill-900)<1e-6);
  QApplication::processEvents();
  // A length that would leave the opening outside the wall: refused, reported, unchanged.
  QVERIFY(spin("length"));
  spin("length")->setValue(3000);
  emit spin("length")->editingFinished();
  QTRY_VERIFY(!f.window.lastError().isEmpty());
  QVERIFY(std::abs(m.memberInfo(wall)->fields.front().value-6000)<1e-6);
  // A slab: the same order, its own words.
  f.window.setSelection({*slab});
  QApplication::processEvents();
  title=f.window.findChild<QLabel*>(QStringLiteral("partTitle"));QVERIFY(title);
  QVERIFY(title->text().contains(QStringLiteral("床")));
  QVERIFY(f.window.findChild<QComboBox*>(QStringLiteral("levelTop")));
  QVERIFY(!f.window.findChild<QComboBox*>(QStringLiteral("wallType")));
  QVERIFY(spin("thickness") && !spin("length") && !spin("height"));
  spin("thickness")->setValue(250);
  emit spin("thickness")->editingFinished();
  QTRY_VERIFY(std::abs(m.memberInfo(*slab)->fields.front().value-250)<1e-6);
  QVERIFY(std::abs(top(*slab)-3000)<1e-6);  // the top stays
  // A column: the same four things. Its section is its kind; one of its own is edited here.
  {
    doc::Modeler::MemberSpec spec;
    spec.start=gp_Pnt(9000,0,0);spec.end=gp_Pnt(9000,0,3000);spec.role="column";spec.materialClass="timber";
    spec.section.width=spec.section.depth=105;spec.up=gp::DY();
    const auto column=m.createMember(spec);QVERIFY2(column,column?"":column.error().c_str());
    f.window.setSelection({*column});
    QApplication::processEvents();
    title=f.window.findChild<QLabel*>(QStringLiteral("partTitle"));QVERIFY(title);
    QVERIFY2(title->text().contains(QStringLiteral("柱")),qPrintable(title->text()));
    QVERIFY(f.window.findChild<QLabel*>(QStringLiteral("partSection")));
    auto* storey=f.window.findChild<QLabel*>(QStringLiteral("partStorey"));QVERIFY(storey);
    QVERIFY(storey->text().contains(QStringLiteral("なし")));
    QVERIFY(spin("length") && spin("width") && spin("depth"));
    QVERIFY(std::abs(spin("length")->value()-3000)<1e-6 && spin("length")->isEnabled());
    spin("length")->setValue(2700);
    emit spin("length")->editingFinished();
    QTRY_VERIFY(std::abs(top(*column)-2700)<1e-6);
    QApplication::processEvents();
    QVERIFY(spin("depth"));
    spin("depth")->setValue(120);
    emit spin("depth")->editingFinished();
    QTRY_VERIFY(std::abs(std::get<doc::LinearMember>(m.document().find(*column)->recipe.base).section.depth-120)<1e-6);
  }
  // Something that is no building part has no part section.
  const doc::ObjectId box=f.box(8000,0,500,500,500);
  f.window.setSelection({box});
  QApplication::processEvents();
  QVERIFY(!f.window.findChild<QLabel*>(QStringLiteral("partTitle")));
}

void GuiPhase1::wallQuantityInputsComparisonSaveAndStaleModel() {
  using nlohmann::json;
  try {
    Fixture f;
    QVERIFY(f.setUp(2500, 2500));
    auto& m = f.window.modeler();
    const json in = {{"height_m", 6},
                     {"co_designated", false},
                     {"wind_coefficient_cm_m2", 50},
                     {"input_basis", "GUI検証の仮想入力"},
                     {"floors",
                      {{{"id", "1"},
                        {"name", "1階"},
                        {"area_m2", 50},
                        {"weight_kn", 98},
                        {"wind_x_m2", 30},
                        {"wind_y_m2", 6},
                        {"walls_complete", true}}}},
                     {"walls",
                      {{{"id", "X1"},
                        {"floor", "1"},
                        {"direction", "X"},
                        {"start", {0, 0}},
                        {"end", {10000, 0}},
                        {"height_mm", 3000},
                        {"spec", "brace_45x90"},
                        {"verified", true}},
                       {{"id", "Y1"},
                        {"floor", "1"},
                        {"direction", "Y"},
                        {"start", {0, 0}},
                        {"end", {0, 4000}},
                        {"height_mm", 3000},
                        {"spec", "brace_45x90"},
                        {"verified", true}}}}};
    QVERIFY(m.setWallCalculation(in.dump()));
    WallQuantityDialog dialog(&f.window);
    dialog.show();
    dialog.refreshNow();
    QVERIFY(!dialog.reportJson().empty());
    auto report = json::parse(dialog.reportJson());
    QCOMPARE(report["rows"][0]["status"].get<std::string>(), std::string("pass"));
    QCOMPARE(report["rows"][1]["status"].get<std::string>(), std::string("fail"));
    auto* rows = dialog.findChild<QTableWidget*>(QStringLiteral("wallDesignations"));
    auto* notice = dialog.findChild<QTextBrowser*>(QStringLiteral("wallNotice"));
    QVERIFY(rows);
    QVERIFY(notice);
    QVERIFY(notice->toPlainText().contains("2025-04-01"));
    // A brace over 3200 high needs the post spacing (the last column); the interval length is not used.
    QCOMPARE(rows->columnCount(), 13);  // docs/393: and the 準耐力壁等; docs/lanes/smallfix3.md: and the second specification
    rows->item(0, 7)->setText(QStringLiteral("3640"));
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["walls"][0]["status"].get<std::string>(), std::string("not_evaluated"));
    rows->item(0, 10)->setText(QStringLiteral("910"));
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["walls"][0]["status"].get<std::string>(), std::string("evaluated"));
    QVERIFY(std::abs(report["walls"][0]["ratio"].get<double>() - 1.75) < 1e-9);
    QCOMPARE(report["inputs"]["walls"][0]["bay_mm"].get<double>(), 910.0);
    rows->item(0, 10)->setText(QString());
    rows->item(0, 7)->setText(QStringLiteral("3000"));
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["rows"][0]["status"].get<std::string>(), std::string("pass"));
    QVERIFY(!report["inputs"]["walls"][0].contains("bay_mm"));
    // docs/lanes/smallfix3.md (docs/406 その 3 の 5): a wall of 筋かい and 面材 together: the second specification chosen on
    // the row (構造用合板 2.5 with the 筋かい 2.0 → 4.5); choosing it asks to confirm the wall again; "（なし）" takes it away.
    {
      auto* second = qobject_cast<QComboBox*>(rows->cellWidget(0, 12));
      QVERIFY(second);
      QCOMPARE(second->currentData().toString(), QString());
      QCOMPARE(second->findData(QStringLiteral("plywood_n50_150")) > 0, true);
      second->setCurrentIndex(second->findData(QStringLiteral("plywood_n50_150")));
      QCOMPARE(rows->item(0, 9)->checkState(), Qt::Unchecked);
      rows->item(0, 9)->setCheckState(Qt::Checked);
      dialog.refreshNow();
      report = json::parse(dialog.reportJson());
      QCOMPARE(report["inputs"]["walls"][0]["spec2"].get<std::string>(), std::string("plywood_n50_150"));
      QCOMPARE(report["walls"][0]["status"].get<std::string>(), std::string("evaluated"));
      QVERIFY(std::abs(report["walls"][0]["ratio"].get<double>() - 4.5) < 1e-9);
      QCOMPARE(report["walls"][0]["spec"].get<std::string>(), std::string("brace_45x90+plywood_n50_150"));
      second->setCurrentIndex(0);
      rows->item(0, 9)->setCheckState(Qt::Checked);
      dialog.refreshNow();
      report = json::parse(dialog.reportJson());
      QVERIFY(!report["inputs"]["walls"][0].contains("spec2"));
    }
    auto* tabs = dialog.findChild<QTabWidget*>();
    QVERIFY(tabs);
    tabs->setCurrentIndex(1);
    QTest::qWait(50);
    const auto capture = qEnvironmentVariable("SBR_WALL_QUANTITY_CAPTURE");
    if (!capture.isEmpty()) QVERIFY(dialog.grab().save(capture));
    const auto revision = m.history().revision();
    rows->item(0, 9)->setCheckState(Qt::Unchecked);
    QTemporaryDir dir;
    QVERIFY(dialog.exportCsv(dir.filePath("walls.csv")));
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["rows"][0]["status"].get<std::string>(), std::string("not_evaluated"));
    QCOMPARE(m.history().revision(), revision);
    QFile csv(dir.filePath("walls.csv"));
    QVERIFY(csv.open(QIODevice::ReadOnly));
    const auto bytes = csv.readAll();
    QVERIFY(bytes.startsWith("\xef\xbb\xbf"));
    QVERIFY(bytes.contains("2026-11-04"));
    QVERIFY(dialog.applyInputs());
    QCOMPARE(m.history().revision(), revision + 1);
    QVERIFY(m.undo());
    QVERIFY(!dialog.applyInputs());  // refuses to overwrite newer or undone model
    dialog.reload();
    QCOMPARE(json::parse(dialog.reportJson())["rows"][0]["status"].get<std::string>(), std::string("pass"));
    auto* wind = dialog.findChild<QLineEdit*>(QStringLiteral("wallWindCoefficient"));
    QVERIFY(wind);
    wind->setText("75");
    dialog.refreshNow();
    QCOMPARE(json::parse(dialog.reportJson())["rows"][0]["required_m"].get<double>(), 22.5);
    auto* action = f.window.findChild<QAction*>(QStringLiteral("wallQuantityAction"));
    QVERIFY(action);
    dialog.hide();
    bool seen = false;
    sbr::test::whenWindow(0, [&] {
      if (auto* d = qobject_cast<WallQuantityDialog*>(QApplication::activeModalWidget())) {
        seen = true;
        d->reject();
      }
    });
    action->trigger();
    QVERIFY(seen);
  } catch (const std::exception& e) {
    QFAIL(e.what());
  }
}

// docs/393 (A1-8): a 準耐力壁等 entered by AI stays when the wall quantity screen saves the inputs again (it was lost);
// on the screen a wall is made one with 準耐力壁等... (せっこうボード (十二): 0.9 put in), and the brittle-failure check is
// kept with its basis.
// docs/lanes/permit-gaps.md: the 下屋's own load on the floors' table works out its single-storey value; the keys the
// table does not show (side_areas_m2) stay when the screen saves again.
void GuiPhase1::leanToLoadOnTheWallQuantityScreen() {
  using nlohmann::json;
  try {
    Fixture f;
    QVERIFY(f.setUp(2500, 2500));
    auto& m = f.window.modeler();
    const auto wall = [](const char* id, const char* d, json a, json b) {
      return json{{"id", id}, {"floor", "1"}, {"direction", d}, {"start", a}, {"end", b}, {"height_mm", 3000},
                  {"spec", "brace_45x90"}, {"verified", true}};
    };
    const json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                     {"input_basis", "GUI検証の仮想入力"},
                     {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 50}, {"weight_kn", 147}, {"wind_x_m2", 30},
                                  {"wind_y_m2", 6}, {"walls_complete", true},
                                  {"plan", {{"x", {0, 10000}}, {"y", {0, 4000}}}},
                                  {"side_areas_m2", {{"X", {10, 10}}, {"Y", {10, 10}}}}},
                                 {{"id", "2"}, {"name", "2階"}, {"area_m2", 20}, {"weight_kn", 49}, {"wind_x_m2", 13},
                                  {"wind_y_m2", 3}, {"walls_complete", true}, {"plan", {{"x", {0, 5000}}, {"y", {0, 4000}}}}}}},
                     {"walls", {wall("a", "X", {0, 0}, {2000, 0}), wall("b", "X", {0, 4000}, {2000, 4000}),
                                wall("l", "Y", {0, 0}, {0, 2000}), wall("r", "Y", {10000, 0}, {10000, 2000})}}};
    QVERIFY(m.setWallCalculation(in.dump()));
    WallQuantityDialog dialog(&f.window);
    dialog.show();
    dialog.refreshNow();
    auto* floorsTable = dialog.findChild<QTableWidget*>(QStringLiteral("wallFloors"));
    QVERIFY(floorsTable && floorsTable->columnCount() == 25);  // lane lw1: + その他の荷重・積雪荷重・性能表示の足す面積（各 出典）; lane gridframe: + Lw・出典; lane hfinish: + Wd・出典
    QVERIFY(floorsTable->horizontalHeaderItem(12)->text().contains(QStringLiteral("下屋の重さ")));
    const auto yRow = [&] {
      const json report = json::parse(dialog.reportJson());  // a named value: a temporary's member dangles in range-for
      for (const auto& r : report["quarter_balance"])
        if (r["floor"] == "1" && r["direction"] == "Y") return r;
      return json();
    };
    QCOMPARE(yRow()["status"].get<std::string>(), std::string("not_evaluated"));
    // 29.4 kN over 50 − 20 = 30 m²: 1 × 0.2 × 29.4 / (0.0196 × 30) = 10.0 cm/m².
    floorsTable->item(0, 12)->setText(QStringLiteral("29.4"));
    dialog.refreshNow();
    const json y = yRow();
    QVERIFY2(y["status"] != "not_evaluated", y.dump().c_str());
    QVERIFY(std::abs(y["strips"][1]["lw_cm_m2"].get<double>() - 10.0) < 1e-9);
    QVERIFY(dialog.applyInputs());
    const auto saved = json::parse(m.document().settings().wallCalculation);
    QCOMPARE(saved["floors"][0]["lean_to_weight_kn"].get<double>(), 29.4);
    QVERIFY(saved["floors"][0].contains("side_areas_m2"));  // kept (it was lost before)
    QVERIFY(saved["floors"][0].contains("plan"));
  } catch (const std::exception& e) {
    QFAIL(e.what());
  }
}

// docs/lanes/permit-gaps.md: the 鋼製束 products on the structure inputs' tab (values with their source), the one for
// every steel post; a post chosen apart in the properties; each an undo step.
void GuiPhase1::steelFloorPostProductsFromTheScreen() {
  using nlohmann::json;
  Fixture f;
  QVERIFY(f.setUp());
  auto& m = f.window.modeler();
  // docs/lanes/smallfix3.md: 6 bays, so a post is left besides the two chosen (the girders' ends have no post now).
  QVERIFY(m.generateFrame(R"({"inputs":{"x_bays":6,"y_bays":4}})"));
  std::vector<doc::ObjectId> posts;
  for (const auto& o : m.document().objects())
    if (doc::Modeler::isSteelFloorPost(m.document(), o)) posts.push_back(o.id);
  QVERIFY(posts.size() >= 3);
  bool seen = false;
  sbr::test::whenWindow(100, [&] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) return;
    auto* table = dialog->findChild<QTableWidget*>(QStringLiteral("floorPostProductsTable"));
    auto* use = dialog->findChild<QComboBox*>(QStringLiteral("floorPostProductUse"));
    auto* buttons = dialog->findChild<QDialogButtonBox*>();
    if (!table || !use || !buttons) { dialog->reject(); return; }
    const QStringList a = {QStringLiteral("架空の鋼製束 A"), QStringLiteral("150"), QStringLiteral("600"), QString(),
                           QStringLiteral("架空のカタログ p.3")};
    const QStringList b = {QStringLiteral("架空の鋼製束 B"), QStringLiteral("300"), QStringLiteral("900"), QStringLiteral("10"),
                           QStringLiteral("架空のカタログ p.4")};
    for (int c = 0; c < 5; ++c) {
      table->setItem(0, c, new QTableWidgetItem(a[c]));
      table->setItem(1, c, new QTableWidgetItem(b[c]));
    }
    // The names typed are offered for every post at once.
    use->setCurrentIndex(use->findData(QStringLiteral("架空の鋼製束 A")));
    seen = use->currentIndex() > 0;
    buttons->button(QDialogButtonBox::Ok)->click();
    if (dialog->isVisible()) { seen = false; dialog->reject(); }
  });
  f.window.showStructureInputsDialog(6);
  QVERIFY(seen);
  auto all = doc::Modeler::floorPostProductsOf(m.document());
  QCOMPARE(all.products.size(), std::size_t(2));
  QCOMPARE(all.use, std::string("架空の鋼製束 A"));
  QCOMPARE(all.products[1].loadKn, 10.0);
  QCOMPARE(all.products[0].source, std::string("架空のカタログ p.3"));
  // Two posts selected: their product in the properties, chosen together.
  f.window.setSelection({posts[0], posts[1]});
  QApplication::processEvents();
  auto* combo = f.window.findChild<QComboBox*>(QStringLiteral("floorPostProduct"));
  QVERIFY(combo);
  const int b = combo->findData(QStringLiteral("架空の鋼製束 B"));
  QVERIFY(b > 0);
  combo->setCurrentIndex(b);
  emit combo->activated(b);
  QTRY_COMPARE(doc::Modeler::floorPostProductsOf(m.document()).posts.size(), std::size_t(2));
  QCOMPARE(doc::Modeler::floorPostProductFor(m.document(), *m.document().find(posts[0]))->name, std::string("架空の鋼製束 B"));
  QCOMPARE(doc::Modeler::floorPostProductFor(m.document(), *m.document().find(posts.back()))->name, std::string("架空の鋼製束 A"));
  QVERIFY(m.undo());
  QVERIFY(doc::Modeler::floorPostProductsOf(m.document()).posts.empty());
  QVERIFY(m.undo());
  QVERIFY(doc::Modeler::floorPostProductsOf(m.document()).products.empty());
}

void GuiPhase1::semiBearingWallOnTheWallQuantityScreen() {
  using nlohmann::json;
  try {
    Fixture f;
    QVERIFY(f.setUp(2500, 2500));
    auto& m = f.window.modeler();
    const json semi = {{"clear_height_mm", 2600},
                       {"ends_continue", false},
                       {"layers", {{{"material", "board"}, {"base_ratio", 2.5}, {"base_source", "試験の入力"},
                                    {"faces", 1}, {"heights_mm", {2600}}, {"table2_item", "4"}}}}};
    const json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                     {"input_basis", "GUI検証の仮想入力"},
                     {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 50}, {"weight_kn", 98}, {"wind_x_m2", 30},
                                  {"wind_y_m2", 6}, {"walls_complete", true}}}},
                     {"walls", {{{"id", "X1"}, {"floor", "1"}, {"direction", "X"}, {"start", {0, 0}}, {"end", {1820, 0}},
                                 {"height_mm", 3000}, {"spec", "brace_45x90"}, {"verified", true}},
                                {{"id", "Y1"}, {"floor", "1"}, {"direction", "Y"}, {"start", {0, 0}}, {"end", {0, 1820}},
                                 {"height_mm", 3000}, {"spec", "brace_45x90"}, {"verified", true}, {"semi", semi}}}}};
    QVERIFY(m.setWallCalculation(in.dump()));
    WallQuantityDialog dialog(&f.window);
    dialog.show();
    dialog.refreshNow();
    auto* rows = dialog.findChild<QTableWidget*>(QStringLiteral("wallDesignations"));
    QVERIFY(rows);
    QVERIFY2(rows->item(1, 11)->text().contains(QStringLiteral("準耐力壁等")), qPrintable(rows->item(1, 11)->text()));
    // Saved again from the screen: the 準耐力壁等 stays.
    QVERIFY(dialog.applyInputs());
    auto saved = json::parse(m.document().settings().wallCalculation);
    QVERIFY(saved["walls"][1].contains("semi"));
    QCOMPARE(saved["walls"][1]["semi"]["layers"][0]["table2_item"].get<std::string>(), std::string("4"));
    // Make X1 a 準耐力壁 of せっこうボード on the screen.
    rows->setCurrentCell(0, 0);
    bool filled = false;
    sbr::test::whenWindow(0, [&] {
      auto* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
      if (!d || d->objectName() != QStringLiteral("semiWallDialog")) return;
      auto* enabled = d->findChild<QCheckBox*>(QStringLiteral("semiEnabled"));
      auto* layers = d->findChild<QTableWidget*>(QStringLiteral("semiLayers"));
      if (!enabled || !layers) return d->reject();
      enabled->setChecked(true);
      auto* item = qobject_cast<QComboBox*>(layers->cellWidget(0, 1));
      item->setCurrentIndex(item->findData(QStringLiteral("12")));
      filled = layers->item(0, 2)->text() == QStringLiteral("0.9");  // put in from the notice's table
      d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click();
    });
    dialog.findChild<QPushButton*>(QStringLiteral("wallSemi"))->click();
    QVERIFY(filled);
    dialog.refreshNow();
    auto report = json::parse(dialog.reportJson());
    QCOMPARE(report["walls"][0]["kind"].get<std::string>(), std::string("semi"));
    QVERIFY(std::abs(report["walls"][0]["ratio"].get<double>() - 0.6 * 0.9) < 1e-9);
    QCOMPARE(report["inputs"]["walls"][0]["semi"]["layers"][0]["table2_item"].get<std::string>(), std::string("12"));
    // The brittle-failure check with its basis goes into the inputs.
    dialog.findChild<QLineEdit*>(QStringLiteral("wallSemiBrittleBasis"))->setText(QStringLiteral("試験の根拠"));
    dialog.findChild<QCheckBox*>(QStringLiteral("wallSemiBrittle"))->setChecked(true);
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QVERIFY(report["inputs"].value("semi_brittle_checked", false));
    QCOMPARE(report["inputs"]["semi_brittle_basis"].get<std::string>(), std::string("試験の根拠"));
    // docs/393 (A1-9): the 下屋's single-storey value on the floors' table.
    auto* floorsTable = dialog.findChild<QTableWidget*>(QStringLiteral("wallFloors"));
    QVERIFY(floorsTable && floorsTable->columnCount() == 25);  // lane lw1: + その他の荷重・積雪荷重・性能表示の足す面積（各 出典）; docs/lanes/permit-gaps.md: + 下屋の重さ・床面積; lane gridframe: + Lw・出典; lane hfinish: + Wd・出典
    floorsTable->item(0, 11)->setText(QStringLiteral("11"));
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["inputs"]["floors"][0]["lean_to_cm_m2"].get<double>(), 11.0);
    // Lane gridframe (例題H の抜け 6): the storey's 床面積に乗ずる数値 given as it is, with its source.
    floorsTable->item(0, 14)->setText(QStringLiteral("35"));
    floorsTable->item(0, 15)->setText(QStringLiteral("表計算ツールの出力（テスト）"));
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["inputs"]["floors"][0]["lw_cm_m2"].get<double>(), 35.0);
    QCOMPARE(report["inputs"]["floors"][0]["lw_source"].get<std::string>(), std::string("表計算ツールの出力（テスト）"));
    QVERIFY(report["rows"][0].value("lw_given", false));
    QVERIFY(std::abs(report["rows"][0]["earthquake_cm_m2"].get<double>() - 35.0) < 1e-9);
    // Lane hfinish: the 柱の小径's Wd given as it is, with its source.
    floorsTable->setItem(0, 16, new QTableWidgetItem(QStringLiteral("1800")));
    floorsTable->setItem(0, 17, new QTableWidgetItem(QStringLiteral("荷重の計算書（テスト）")));
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["inputs"]["floors"][0]["wd_n_m2"].get<double>(), 1800.0);
    QCOMPARE(report["inputs"]["floors"][0]["wd_source"].get<std::string>(), std::string("荷重の計算書（テスト）"));
    // Lane colsize (docs/406 その 19): the 柱の小径's second way (告示1349号 第一第2項) with Ae and a row of 告示1452号.
    auto* route = dialog.findChild<QComboBox*>(QStringLiteral("columnSizeRoute"));
    auto* ae = dialog.findChild<QLineEdit*>(QStringLiteral("columnSizeAe"));
    auto* aeSource = dialog.findChild<QLineEdit*>(QStringLiteral("columnSizeAeSource"));
    auto* fcRow = dialog.findChild<QComboBox*>(QStringLiteral("columnSizeFcRow"));
    QVERIFY(route && ae && aeSource && fcRow && dialog.findChild<QTableWidget*>(QStringLiteral("columnSizeResults")));
    QVERIFY(!ae->isEnabled());  // 第1項 (the default): no Ae
    route->setCurrentIndex(route->findData(QStringLiteral("actual_load")));
    QVERIFY(ae->isEnabled());
    ae->setText(QStringLiteral("5"));
    aeSource->setText(QStringLiteral("負担範囲（テスト）"));
    fcRow->setCurrentIndex(fcRow->findData(QStringLiteral("ungraded/sugi")));
    dialog.refreshNow();
    report = json::parse(dialog.reportJson());
    QCOMPARE(report["inputs"]["column_size"]["route"].get<std::string>(), std::string("actual_load"));
    QCOMPARE(report["inputs"]["column_size"]["ae_m2"].get<double>(), 5.0);
    QCOMPARE(report["inputs"]["column_size"]["fc_row"].get<std::string>(), std::string("ungraded/sugi"));
    // Saved and read back.
    { const auto saved = dialog.applyInputs(); QVERIFY2(static_cast<bool>(saved), saved.message().c_str()); }
    QCOMPARE(route->currentData().toString(), QStringLiteral("actual_load"));
    QCOMPARE(ae->text().toDouble(), 5.0);
    QCOMPARE(fcRow->currentData().toString(), QStringLiteral("ungraded/sugi"));
    QCOMPARE(sbr::doc::columnSizeRouteOf(m.document()).route, std::string("actual_load"));
  } catch (const std::exception& e) {
    QFAIL(e.what());
  }
}

void GuiPhase1::timberQuantitiesAndFramingExport() {
  struct DrawingSettings {
    QVariantMap values;
    DrawingSettings() {
      QSettings settings;
      settings.beginGroup("drawing");
      for (const auto& key : settings.allKeys()) values[key] = settings.value(key);
    }
    ~DrawingSettings() {
      QSettings settings;
      settings.remove("drawing");
      settings.beginGroup("drawing");
      for (auto it = values.begin(); it != values.end(); ++it) settings.setValue(it.key(), it.value());
    }
  } drawingSettings;
  try {
    Fixture f;
    QVERIFY(f.setUp(2500, 2500));
    auto& m = f.window.modeler();
    const auto made = m.generateFrame(R"({"inputs":{"x_bays":2,"y_bays":2}})");
    QVERIFY2(made, made.error().c_str());
    const auto frame = nlohmann::json::parse(*made).at("frame").get<std::string>();
    TakeOffDialog quantities(m.document(), &f.window);
    quantities.show();
    quantities.refreshNow();
    QVERIFY(!quantities.reportJson().empty());
    const auto original = nlohmann::json::parse(quantities.reportJson());
    QVERIFY(original.at("complete").get<bool>());
    auto* tags = quantities.findChild<QListWidget*>(QStringLiteral("takeOffTags"));
    QVERIFY(tags);
    for (int i = 0; i < tags->count(); ++i)
      if (tags->item(i)->text() == QStringLiteral("2階床組")) tags->item(i)->setCheckState(Qt::Checked);
    quantities.refreshNow();
    const auto floor = nlohmann::json::parse(quantities.reportJson());
    QVERIFY(floor.at("totals").at("count").get<int>() < original.at("totals").at("count").get<int>());
    QTemporaryDir dir;
    QVERIFY(quantities.exportCsv(dir.filePath(QStringLiteral("takeoff.csv"))));
    QFile csv(dir.filePath(QStringLiteral("takeoff.csv")));
    QVERIFY(csv.open(QIODevice::ReadOnly));
    const auto data = csv.readAll();
    QVERIFY(data.startsWith("\xef\xbb\xbf"));
    doc::Modeler::MemberSpec added;
    added.start = gp::Origin();
    added.end = gp_Pnt(1000, 0, 0);
    added.section.width = 100;
    added.section.depth = 100;
    added.role = "column";
    added.materialClass = "timber";
    QVERIFY(m.createMember(added));
    quantities.refreshNow();
    QVERIFY(nlohmann::json::parse(quantities.reportJson()).at("totals") == floor.at("totals"));
    DrawingDialog drawing(m.document(), &f.window);
    drawing.show();
    auto* kind = drawing.findChild<QComboBox*>(QStringLiteral("drawingKind"));
    QVERIFY(kind);
    kind->setCurrentIndex(5);
    auto* within = drawing.findChild<QComboBox*>(QStringLiteral("drawingWithin"));
    QVERIFY(within);
    within->setCurrentIndex(within->findData(QString::fromStdString(frame)));
    auto* labels = drawing.findChild<QCheckBox*>(QStringLiteral("drawingMemberLabels"));
    QVERIFY(labels);
    QVERIFY(labels->isChecked());
    auto* scale = drawing.findChild<QComboBox*>(QStringLiteral("drawingScale"));
    scale->setCurrentIndex(scale->findData(30));
    drawing.refreshNow();
    QVERIFY2(drawing.sheet().has_value(), qPrintable(drawing.lastError()));
    const auto revision = m.history().revision();
    for (const auto* extension : {"dxf", "jww", "pdf"}) {
      const auto path = dir.filePath(QStringLiteral("framing.") + QString::fromLatin1(extension));
      const auto result = drawing.exportTo(path);
      QVERIFY2(result, result.message().c_str());
      QVERIFY(QFileInfo(path).size() > 100);
    }
    QVERIFY(drawing.exportQuantityCsv(dir.filePath(QStringLiteral("framing.csv"))));
    QFile matched(dir.filePath(QStringLiteral("framing.csv")));
    QVERIFY(matched.open(QIODevice::ReadOnly));
    const auto matchedCsv = matched.readAll();
    for (const auto& row : floor.at("rows")) {
      const auto mark = row.at("mark").get<std::string>();
      // Lane structdraw (the owner's decision 2026-12-17): a 床伏図 does not draw the sheathing's layout nor mark each sheet;
      // it is read from the note (kind, thickness, nails) and its mark is in the take-off (部材符号表, the CSV).
      const bool sheathing = row.value("role", std::string()) == "floor_sheathing" ||
                             (mark.size() > 1 && mark[0] == 'P' && std::isdigit(static_cast<unsigned char>(mark[1])));
      bool shown = false;
      for (const auto& item : drawing.sheet()->items)
        // Lane look1: a sheet with more than one note numbers them (「注1　床下地合板：…」).
        if (sheathing ? (item.text.rfind("床下地合板：", 0) == 0 || (item.text.rfind("注", 0) == 0 && item.text.find("　床下地合板：") != std::string::npos))
                      // Lane plainframe1 (3): a part's section beside it or in the notes, its mark in the CSV and the 部材符号表.
                      : item.text.find(row.value("section", mark)) != std::string::npos)
          shown = true;
      QVERIFY2(shown, mark.c_str());
      QVERIFY(matchedCsv.contains(mark.c_str()));
    }
    QCOMPARE(m.history().revision(), revision);
    QTest::qWait(50);
    const auto tableCapture = qEnvironmentVariable("SBR_QUANTITY_CAPTURE");
    if (!tableCapture.isEmpty()) QVERIFY(quantities.grab().save(tableCapture));
    const auto planCapture = qEnvironmentVariable("SBR_FRAMING_CAPTURE");
    if (!planCapture.isEmpty()) {
      QImage image(1500, 1050, QImage::Format_RGB32);
      image.fill(Qt::white);
      QPainter painter(&image);
      renderSheet(painter, *drawing.sheet(), QRectF(0, 0, 1500, 1050));
      painter.end();
      QVERIFY(image.save(planCapture));
    }
    drawing.hide();
    quantities.hide();
    auto* action = f.window.findChild<QAction*>(QStringLiteral("takeOffAction"));
    QVERIFY(action);
    bool seen = false;
    sbr::test::whenWindow(0, [&] {
      if (auto* dialog = qobject_cast<TakeOffDialog*>(QApplication::activeModalWidget())) {
        seen = true;
        dialog->reject();
      }
    });
    action->trigger();
    QVERIFY(seen);
  } catch (const std::exception& e) {
    QFAIL(e.what());
  }
}

// docs/81_realistic_display: the realistic display (PBR with the materials' metallic /
// roughness, a sun with shadows, a ground): display only, picking and
// editing as usual, and back to the CAD display as it was.
void GuiPhase1::realisticDisplay() {
  Fixture f;
  QVERIFY(f.setUp(500, 500));
  doc::Modeler& m = f.window.modeler();
  const doc::ObjectId box = f.box(0, 0, 1000, 1000, 1000);
  auto material = m.createMaterial("metal", doc::Color{0.8, 0.8, 0.82});
  QVERIFY(material);
  doc::Material changed = *m.document().findMaterial(*material);
  changed.metallic = 1.0;
  changed.roughness = 0.2;
  QVERIFY(m.editMaterial(changed));
  QVERIFY(m.assignMaterial({box}, *material));
  f.vp->syncNow();
  const Graphic3d_TypeOfShadingModel cad = f.vp->occView()->ShadingModel();
  const auto revision = m.history().revision();
  const QString before = QDir::temp().filePath(QStringLiteral("sbr-cad.png"));
  QVERIFY(f.window.exportImage(before));

  auto* action = f.window.findChild<QAction*>(QStringLiteral("realisticAction"));
  QVERIFY(action);
  QCOMPARE(action->shortcut(), QKeySequence(QStringLiteral("F9")));
  action->trigger();
  QVERIFY(f.vp->realistic());
  QCOMPARE(f.vp->occView()->ShadingModel(), Graphic3d_TypeOfShadingModel_Pbr);
  int shadowCasters = 0;
  for (const Handle(V3d_Light)& light : f.vp->occView()->ActiveLights()) shadowCasters += light->ToCastShadows() ? 1 : 0;
  QCOMPARE(shadowCasters, 1);
  QVERIFY(!f.vp->realisticGround().IsNull());
  // The box's material reaches the shading: metal, smooth.
  // docs/83: a sky for the materials to reflect (image-based lighting).
  QVERIFY(f.vp->occView()->IsImageBasedLighting());
  const QString after = QDir::temp().filePath(QStringLiteral("sbr-realistic.png"));
  QVERIFY(f.window.exportImage(after));
  // docs/85: glTF from the File > Export path, for renderers.
  {
    const QString glb = QDir::temp().filePath(QStringLiteral("sbr-render.glb"));
    QVERIFY(f.window.exportGltfFile(glb));
    QFile file(glb);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.read(4), QByteArray("glTF"));
    file.close();
    QFile::remove(glb);
  }
  // docs/84: a scene remembers the realistic display.
  f.window.addScene(QStringLiteral("外観パース"));
  QCOMPARE(m.document().settings().scenes.back().realistic, std::optional<bool>(true));
  action->trigger();
  QVERIFY(!f.vp->realistic());
  QVERIFY(f.window.goToScene(static_cast<int>(m.document().settings().scenes.size()) - 1));
  QVERIFY(f.vp->realistic());
  QVERIFY(action->isChecked());
  // SBR_RENDER_SHOTS=<folder>: keep the two pictures to look at.
  if (const QString keep = qEnvironmentVariable("SBR_RENDER_SHOTS"); !keep.isEmpty()) {
    QFile::copy(before, QDir(keep).filePath(QStringLiteral("cad.png")));
    QFile::copy(after, QDir(keep).filePath(QStringLiteral("realistic.png")));
  }
  QImage a(before), b(after);
  QVERIFY(!a.isNull() && !b.isNull());
  QVERIFY(a != b);  // drawn differently
  // Not black: the lights reach the model.
  double sum = 0;
  for (int y = 0; y < b.height(); y += 8)
    for (int x = 0; x < b.width(); x += 8) sum += qGray(b.pixel(x, y));
  QVERIFY2(sum / ((b.height() / 8 + 1) * (b.width() / 8 + 1)) > 40.0, "realistic display too dark");
  // Editing as usual: the box is picked where it is drawn; nothing changed.
  f.window.setSelection({});
  f.window.activateTool(MainWindow::ToolId::Select);
  click(f.vp, f.vp->toWidget(gp_Pnt(500, 500, 1000)));
  QTest::qWait(30);
  QCOMPARE(f.window.selection(), std::vector<doc::ObjectId>{box});
  QCOMPARE(m.history().revision(), revision);
  // The ground is display only (not in the model) and follows the model.
  Bnd_Box groundBefore;
  f.vp->realisticGround()->BoundingBox(groundBefore);
  f.box(20000, 0, 1000, 1000, 1000);
  f.vp->syncNow();
  Bnd_Box groundAfter;
  f.vp->realisticGround()->BoundingBox(groundAfter);
  QVERIFY(groundAfter.CornerMax().X() > 20000.0);
  QVERIFY(groundBefore.CornerMax().X() < 20000.0);
  // Shadows on the ground can be turned off: then no ground at all.
  auto* groundShadows = f.window.findChild<QAction*>(QStringLiteral("groundShadowsAction"));
  QVERIFY(groundShadows && groundShadows->isChecked());
  groundShadows->trigger();
  QVERIFY(f.vp->realisticGround().IsNull());
  groundShadows->trigger();
  QVERIFY(!f.vp->realisticGround().IsNull());
  // docs/82: the sun from the date, time and place. The light comes from
  // the south at noon (it travels north, +Y); the ground stays unseen
  // (as the background's ground) whatever the sun's height; at night no
  // sun and no shadows.
  auto sunLight = [&]() -> Handle(V3d_Light) {
    for (const Handle(V3d_Light)& light : f.vp->occView()->ActiveLights()) {
      if (light->Name() == "sun") return light;
    }
    return {};
  };
  for (double hour : {7.0, 9.0, 11.75}) {
    geom::SunSettings sun;
    sun.month = 6;
    sun.day = 21;
    sun.hour = hour;
    QVERIFY(m.setSun(sun));
    f.vp->syncNow();
    const Handle(V3d_Light) light = sunLight();
    QVERIFY(!light.IsNull());
    QVERIFY(light->ToCastShadows());
    const geom::SunPosition p = geom::sunPosition(sun);
    QVERIFY(light->Direction().IsParallel(gp_Dir(-p.towardSun[0], -p.towardSun[1], -p.towardSun[2]), 1e-6));
    const QString shot = QDir::temp().filePath(QStringLiteral("sbr-sun.png"));
    QVERIFY(f.window.exportImage(shot));
    const QImage im(shot);
    QFile::remove(shot);
    const QRgb ground = im.pixel(im.width() * 480 / 812, im.height() * 450 / 779);
    const QRgb backdrop = im.pixel(im.width() * 790 / 812, im.height() * 760 / 779);
    QVERIFY2(std::abs(qGray(ground) - qGray(backdrop)) <= 4,
             qPrintable(QStringLiteral("hour %1: ground %2, background %3").arg(hour).arg(qGray(ground)).arg(qGray(backdrop))));
  }
  // Noon: from the south (the light travels north, +Y), not east or west.
  QVERIFY(sunLight()->Direction().Y() > 0.1);
  QVERIFY(std::abs(sunLight()->Direction().X()) < 0.1);
  {
    geom::SunSettings night;
    night.hour = 1.0;
    QVERIFY(m.setSun(night));
    f.vp->syncNow();
    QVERIFY(!sunLight()->ToCastShadows());
    const QString shot = QDir::temp().filePath(QStringLiteral("sbr-night.png"));
    QVERIFY(f.window.exportImage(shot));
    const QImage im(shot);
    QFile::remove(shot);
    const QRgb ground = im.pixel(im.width() * 480 / 812, im.height() * 450 / 779);
    const QRgb backdrop = im.pixel(im.width() * 790 / 812, im.height() * 760 / 779);
    QVERIFY2(std::abs(qGray(ground) - qGray(backdrop)) <= 4,
             qPrintable(QStringLiteral("night: ground %1, background %2").arg(qGray(ground)).arg(qGray(backdrop))));
  }
  QVERIFY(m.setSun(geom::SunSettings{}));
  f.vp->syncNow();
  // The dialog: the time slider moves the sun live; Cancel leaves the
  // model as it was, OK keeps the values (one undo step).
  auto* sunAction = f.window.findChild<QAction*>(QStringLiteral("sunAction"));
  QVERIFY(sunAction);
  for (const bool accept : {false, true}) {
    bool moved = false;
    sbr::test::whenWindow(300, [&] {
      auto* dialog = qobject_cast<SunDialog*>(QApplication::activeModalWidget());
      if (!dialog) return;
      // Closed whatever a check below says (a failed check returns early).
      const auto close = qScopeGuard([&] {
        if (dialog->isVisible()) dialog->reject();
      });
      // The day played: from the night it starts at sunrise, and stops when
      // the sun sets.
      dialog->setMinutes(2 * 60);
      dialog->findChild<QPushButton*>(QStringLiteral("sunPlay"))->click();
      QVERIFY(dialog->playing());
      {
        // Just before sunrise (April in Tokyo: about 5:10).
        geom::SunSettings at = dialog->settings();
        QVERIFY(!geom::sunPosition(at).up());
        at.hour += 10.0 / 60.0;
        QVERIFY(geom::sunPosition(at).up());
        QVERIFY(dialog->minutes() > 4 * 60 && dialog->minutes() < 6 * 60);
      }
      const int start = dialog->minutes();
      QTest::qWait(400);
      QVERIFY(dialog->minutes() > start);
      dialog->setMinutes(17 * 60 + 50);  // sunset in April about 18:15
      QTRY_VERIFY_WITH_TIMEOUT(!dialog->playing(), 5000);
      QVERIFY(dialog->minutes() < 19 * 60);
      QVERIFY(!geom::sunPosition(dialog->settings()).up());
      dialog->setMinutes(8 * 60);
      geom::SunSettings shown = dialog->settings();
      const geom::SunPosition p = geom::sunPosition(shown);
      moved = sunLight()->Direction().IsParallel(gp_Dir(-p.towardSun[0], -p.towardSun[1], -p.towardSun[2]), 1e-6);
      if (accept) dialog->accept(); else dialog->reject();
    });
    const auto steps = m.history().undoCount();
    sunAction->trigger();
    QVERIFY(moved);
    if (accept) {
      QCOMPARE(m.document().settings().sun.hour, 8.0);
      QCOMPARE(m.history().undoCount(), steps + 1);
    } else {
      QCOMPARE(m.document().settings().sun, geom::SunSettings{});
      QCOMPARE(m.history().undoCount(), steps);
    }
  }
  QVERIFY(m.undo());
  f.vp->syncNow();
  // Faces without their outlines in the realistic display (an option), and
  // the AI switching the display as the menu does.
  QVERIFY(!f.vp->faceOutlinesDrawn(box));
  auto display = [&](const char* args) {
    const auto r = QJsonDocument::fromJson(QByteArray::fromStdString(f.window.aiBridge()->execute(
                       std::string(R"({"command": "set_display", "args": )") + args + "}")))
                       .object();
    return r;
  };
  QJsonObject r = display(R"({"edges": true})");
  QVERIFY2(r.value("ok").toBool(), qPrintable(QJsonDocument(r).toJson()));
  QVERIFY(f.vp->faceOutlinesDrawn(box));
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("realisticEdgesAction"))->isChecked());
  r = display(R"({"edges": false})");
  QVERIFY(!f.vp->faceOutlinesDrawn(box));
  QCOMPARE(r.value("result").toObject().value("realistic").toBool(), true);
  r = display(R"({"realistic": false})");
  QVERIFY(!f.vp->realistic());
  QVERIFY(f.vp->faceOutlinesDrawn(box));  // the CAD display draws them
  QVERIFY(!action->isChecked());
  display(R"({"realistic": true})");
  QVERIFY(action->isChecked());
  action->trigger();
  QVERIFY(!f.vp->realistic());
  QCOMPARE(f.vp->occView()->ShadingModel(), cad);
  QVERIFY(f.vp->realisticGround().IsNull());
  QVERIFY(!f.vp->occView()->IsImageBasedLighting());
  QFile::remove(before);
  QFile::remove(after);
}

// docs/90 G-01: with the move tool, a face inside an opening stands for the opening. It
// slides along its wall (↑: up and down); the wall, the opening's size and its fitting stay.
void GuiPhase1::moveToolSlidesAnOpeningWithinItsWall() {
  Fixture f;QVERIFY(f.setUp(3000,0));auto& m=f.window.modeler();
  const auto walls=m.createTypedWalls({gp_Pnt(0,0,0),gp_Pnt(6000,0,0)},3000,"exterior_siding",105,false);
  QVERIFY2(walls,walls?"":walls.error().c_str());
  const doc::ObjectId wall=walls->front();
  const auto cut=m.placeOpenings(wall,gp_Dir(0,-1,0),1,1600,1200,900,std::nullopt,R"({"type":"sliding_double"})");
  QVERIFY2(cut,cut?"":cut.error().c_str());
  QCOMPARE(*cut,wall);
  f.vp->syncNow();
  auto opening=[&]{const auto list=m.openings(wall);return list&&!list->empty()?list->front():doc::Modeler::OpeningInfo();};
  // The middle of the opening's sill (the face inside the hole that looks up).
  auto sill=[&]{
    const TopoDS_Shape world=m.document().worldShape(*m.document().find(wall));
    for(TopExp_Explorer e(world,TopAbs_FACE);e.More();e.Next()){
      const TopoDS_Face face=TopoDS::Face(e.Current());
      const auto normal=geom::planarFaceNormal(face);
      if(!normal||normal->Z()<0.9||!m.openingOfFace(wall,face))continue;
      const auto box=geom::exactBounds(face);
      return gp_Pnt((box.CornerMin().XYZ()+box.CornerMax().XYZ())/2);
    }
    return gp_Pnt(0,0,-1);
  };
  auto left=[&]{return geom::exactBounds(m.document().worldShape(*m.document().find(wall))).CornerMin().X();};
  const double offset0=opening().offset;
  const std::string id0=opening().id;
  const double wallLeft=left();
  QVERIFY(sill().Z()>0);
  const auto steps=m.history().undoCount();

  // Nothing selected: a click inside the hole takes the opening, not the wall.
  f.window.activateTool(MainWindow::ToolId::Move);
  f.window.setSelection({});
  gp_Pnt at=sill();
  click(f.vp,f.vp->toWidget(at));
  move(f.vp,f.vp->toWidget(at.Translated(gp_Vec(700,0,0))));
  type(f.vp,QStringLiteral("500"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QVERIFY2(std::abs(opening().offset-(offset0+500))<1e-6,qPrintable(QStringLiteral("offset %1 -> %2, wall left %3 -> %4, sill at %5 %6 %7").arg(offset0).arg(opening().offset).arg(wallLeft).arg(left()).arg(at.X()).arg(at.Y()).arg(at.Z())));
  QVERIFY(std::abs(opening().sill-900)<1e-6);
  QVERIFY(std::abs(opening().width-1600)<1e-6&&std::abs(opening().height-1200)<1e-6);
  QVERIFY(std::abs(left()-wallLeft)<1e-6);  // the wall stayed
  QVERIFY(m.document().find(wall));
  QCOMPARE(m.history().undoCount(),steps+1);
  QVERIFY(f.window.selection().empty());
  // A distance typed right after replaces the move: still one step.
  type(f.vp,QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QVERIFY(std::abs(opening().offset-(offset0+300))<1e-6);
  QCOMPARE(m.history().undoCount(),steps+1);
  {
    const auto& attributes=m.document().find(wall)->attributes;
    QVERIFY(attributes.count("opening_fittings")&&attributes.at("opening_fittings").find("sliding_double")!=std::string::npos);  // the fitting stays with it
  }

  // By the mouse alone: along the wall only, whatever height the cursor is at.
  f.vp->syncNow();
  at=sill();
  click(f.vp,f.vp->toWidget(at));
  click(f.vp,f.vp->toWidget(at.Translated(gp_Vec(-400,0,350))));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QVERIFY(opening().offset<offset0+300-50);
  QVERIFY(std::abs(opening().sill-900)<1e-6);
  QCOMPARE(m.history().undoCount(),steps+2);
  const double offset1=opening().offset;

  // ↑: up and down instead.
  f.vp->syncNow();
  at=sill();
  click(f.vp,f.vp->toWidget(at));
  QTest::keyClick(f.vp,Qt::Key_Up);
  move(f.vp,f.vp->toWidget(at.Translated(gp_Vec(0,0,-400))));
  type(f.vp,QStringLiteral("300"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QVERIFY(std::abs(opening().sill-600)<1e-6);
  QVERIFY(std::abs(opening().offset-offset1)<1e-6);
  QCOMPARE(m.history().undoCount(),steps+3);

  // Out of the wall: refused and said, nothing changes.
  f.vp->syncNow();
  at=sill();
  click(f.vp,f.vp->toWidget(at));
  move(f.vp,f.vp->toWidget(at.Translated(gp_Vec(600,0,0))));
  type(f.vp,QStringLiteral("5000"));
  QVERIFY(!f.window.lastError().isEmpty());
  f.window.clearLastError();
  QVERIFY(std::abs(opening().offset-offset1)<1e-6);
  QCOMPARE(m.history().undoCount(),steps+3);

  // The face selected first, then the move tool: the opening again (not a stretch of the face).
  f.window.activateTool(MainWindow::ToolId::Select);
  f.vp->syncNow();
  at=sill();
  {
    // (The face is narrow on screen: a click would as likely select one of its edges.)
    std::vector<ElementRef> sillFace;
    for(const ElementRef& el:f.vp->allElements(wall)){
      if(el.type!=TopAbs_FACE)continue;
      const TopoDS_Shape shape=f.vp->elementShape(el);
      const auto normal=shape.IsNull()?std::nullopt:geom::planarFaceNormal(TopoDS::Face(shape));
      if(normal&&normal->Z()>0.9&&m.openingOfFace(wall,TopoDS::Face(shape)))sillFace={el};
    }
    QCOMPARE(sillFace.size(),std::size_t(1));
    f.window.setElementSelection(sillFace);
  }
  QCOMPARE(f.window.elementSelection().size(),std::size_t(1));
  // docs/110: a face of the hole picked stands for the opening: the properties show it alone.
  QCOMPARE(f.window.selectedOpening(),std::size_t(1));
  QApplication::processEvents();
  QVERIFY(f.window.findChild<QLabel*>(QStringLiteral("openingFocus")));
  QVERIFY(f.window.findChild<QLineEdit*>(QStringLiteral("openingMark1")));
  // docs/147: a canopy over it from here; one step, taken back again.
  {
    auto* canopy=f.window.findChild<QToolButton*>(QStringLiteral("openingCanopy"));
    QVERIFY(canopy);
    const auto before=m.history().undoCount();
    const auto objects=m.document().objects().size();
    canopy->click();
    QTRY_COMPARE(m.document().objects().size(),objects+1);
    QCOMPARE(m.history().undoCount(),before+1);
    QVERIFY2(f.window.statusText().contains(QStringLiteral("庇")),qPrintable(f.window.statusText()));
    // docs/154: the canopy picked; its depth changed in the properties: made again, one undo step.
    {
      std::string made;
      for(const auto& o:m.document().objects())
        if(o.attributes.count("kind")&&o.attributes.at("kind")=="canopy") made=o.id;
      QVERIFY(!made.empty());
      f.window.setSelection({made});
      QApplication::processEvents();
      auto* depth=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("canopySize_depth"));
      QVERIFY(depth);
      QVERIFY(std::abs(depth->value()-600)<1e-9);
      const auto steps2=m.history().undoCount();
      depth->setValue(900);
      emit depth->editingFinished();
      QTRY_COMPARE(m.history().undoCount(),steps2+1);
      QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
      std::string now;
      for(const auto& o:m.document().objects())
        if(o.attributes.count("kind")&&o.attributes.at("kind")=="canopy") now=o.id;
      QVERIFY(m.canopySpec(now)&&std::abs(m.canopySpec(now)->depth-900)<1e-9);
      QCOMPARE(m.document().objects().size(),objects+1);
      QVERIFY(m.undo());
    }
    QVERIFY(m.undo());
    QCOMPARE(m.document().objects().size(),objects);
    f.window.setElementSelection(f.window.elementSelection());
  }
  f.window.activateTool(MainWindow::ToolId::Move);
  click(f.vp,f.vp->toWidget(at));
  move(f.vp,f.vp->toWidget(at.Translated(gp_Vec(600,0,0))));
  type(f.vp,QStringLiteral("200"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QVERIFY(std::abs(opening().offset-(offset1+200))<1e-6);
  QVERIFY(std::abs(opening().width-1600)<1e-6);
  QCOMPARE(m.openings(wall)->size(),std::size_t(1));
  QCOMPARE(m.history().undoCount(),steps+4);
  QCOMPARE(QString::fromStdString(opening().id),QString::fromStdString(m.openings(wall)->front().id));

  // The whole wall selected: the wall moves, its opening with it.
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({wall});
  f.window.activateTool(MainWindow::ToolId::Move);
  f.vp->syncNow();
  at=sill();
  click(f.vp,f.vp->toWidget(at));
  move(f.vp,f.vp->toWidget(at.Translated(gp_Vec(800,0,0))));
  type(f.vp,QStringLiteral("1000"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QVERIFY(left()>wallLeft+500);  // (the direction is the mouse's: about along X)
  QVERIFY(std::abs(opening().offset-(offset1+200))<1e-6);

  // Every step comes back.
  while(m.history().undoCount()>steps)QVERIFY(m.undo());
  QVERIFY(std::abs(opening().offset-offset0)<1e-6);
  QVERIFY(std::abs(opening().sill-900)<1e-6);
  QVERIFY(std::abs(left()-wallLeft)<1e-6);

  // docs/110: Ctrl copies the opening instead; "*3" right after makes more at the same spacing.
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({});
  f.window.activateTool(MainWindow::ToolId::Move);
  f.vp->syncNow();
  at=sill();
  click(f.vp,f.vp->toWidget(at));
  QTest::keyClick(f.vp,Qt::Key_Control);
  move(f.vp,f.vp->toWidget(at.Translated(gp_Vec(-700,0,0))));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("コピー")),qPrintable(f.window.statusText()));
  type(f.vp,QStringLiteral("1800"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.openings(wall)->size(),std::size_t(2));
  QVERIFY(std::abs(m.openings(wall)->front().offset-offset0)<1e-6);  // the original stayed
  QCOMPARE(m.history().undoCount(),steps+1);
  {
    const auto& attributes=m.document().find(wall)->attributes;
    const auto fittings=nlohmann::json::parse(attributes.at("opening_fittings"));
    QCOMPARE(fittings.size(),std::size_t(2));  // the copy has the fitting too
  }
  // Two at that spacing do not fit in this 6000 wall: said, and the one copy stays.
  type(f.vp,QStringLiteral("*2"));
  QVERIFY(!f.window.lastError().isEmpty());
  f.window.clearLastError();
  QCOMPARE(m.openings(wall)->size(),std::size_t(2));
  // A distance typed right after: the copy goes there instead, still one step.
  type(f.vp,QStringLiteral("1700"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.openings(wall)->size(),std::size_t(2));
  {
    double lo=1e300,hi=-1e300;
    const auto list=m.openings(wall);QVERIFY(list);
    for(const auto& o:*list){lo=std::min(lo,o.offset);hi=std::max(hi,o.offset);}
    QVERIFY2(std::abs(hi-lo-1700)<1e-6,qPrintable(QString::number(hi-lo)));
  }
  QCOMPARE(m.history().undoCount(),steps+1);
  QVERIFY(m.undo());
  QCOMPARE(m.openings(wall)->size(),std::size_t(1));

  // docs/114: in a plan, a click where the opening's symbol is drawn takes the opening.
  {
    f.window.activateTool(MainWindow::ToolId::Select);
    f.window.setSelection({});
    f.vp->lockView(Viewport::StandardView::Top);
    f.vp->setPlanCut(1500.0);
    f.vp->syncNow();
    f.window.activateTool(MainWindow::ToolId::Move);
    const auto o=opening();
    const gp_Vec out(o.normal);
    const gp_Pnt symbol=gp_Pnt(o.center.X(),o.center.Y(),1500.0).Translated(out*80.0);  // just outside the wall
    const double before=o.offset;
    const auto undos=m.history().undoCount();
    click(f.vp,f.vp->toWidget(symbol));
    move(f.vp,f.vp->toWidget(symbol.Translated(gp_Vec(gp::DZ().Crossed(o.normal))*300.0)));
    type(f.vp,QStringLiteral("250"));
    QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
    QVERIFY2(std::abs(opening().offset-(before+250))<1e-6,qPrintable(QString::number(opening().offset-before)));
    QCOMPARE(m.history().undoCount(),undos+1);
    QVERIFY(std::abs(left()-wallLeft)<1e-6);  // the wall stayed
    QVERIFY(m.undo());
    // docs/119: Ctrl, then a click on another wall: the copy goes into that wall.
    const auto second=m.createTypedWalls({gp_Pnt(0,3000,0),gp_Pnt(6000,3000,0)},3000,"exterior_siding",105,false);
    QVERIFY2(second,second?"":second.error().c_str());
    const doc::ObjectId other=second->front();
    f.vp->syncNow();
    const auto copySteps=m.history().undoCount();
    click(f.vp,f.vp->toWidget(symbol));
    QTest::keyClick(f.vp,Qt::Key_Control);
    const gp_Pnt onOther(2000,3000+60,1500.0);
    move(f.vp,f.vp->toWidget(onOther));
    QVERIFY2(f.window.statusText().contains(QStringLiteral("へコピー")),qPrintable(f.window.statusText()));
    click(f.vp,f.vp->toWidget(onOther));
    QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
    QTRY_COMPARE(m.openings(other)->size(),std::size_t(1));
    QCOMPARE(m.openings(wall)->size(),std::size_t(1));  // the original stays
    QVERIFY(std::abs(m.openings(other)->front().width-1600)<1e-6);
    QVERIFY(std::abs(m.openings(other)->front().sill-900)<1e-6);
    QVERIFY(std::abs(m.openings(other)->front().center.X()-2000)<5.0);
    QCOMPARE(m.history().undoCount(),copySteps+1);
    QVERIFY(m.undo());
    QCOMPARE(m.openings(other)->size(),std::size_t(0));
    // docs/126: the opening selected, Ctrl+C, Ctrl+V, a click on the other wall in the plan.
    {
      f.window.activateTool(MainWindow::ToolId::Select);
      std::vector<ElementRef> hole;
      for(const ElementRef& el:f.vp->allElements(wall)){
        if(el.type!=TopAbs_FACE)continue;
        const TopoDS_Shape shape=f.vp->elementShape(el);
        if(!shape.IsNull()&&m.openingOfFace(wall,TopoDS::Face(shape))){hole={el};break;}
      }
      QCOMPARE(hole.size(),std::size_t(1));
      f.window.setElementSelection(hole);
      QCOMPARE(f.window.selectedOpening(),std::size_t(1));
      QVERIFY(f.window.copySelection());
      QVERIFY2(f.window.statusText().contains(QStringLiteral("開口 1 をコピー")),qPrintable(f.window.statusText()));
      QVERIFY(!f.window.cutSelection());  // not cut: said instead
      f.window.clearLastError();
      f.window.paste();
      const gp_Pnt there(4500,3000+60,1500.0);
      move(f.vp,f.vp->toWidget(there));
      QVERIFY2(f.window.statusText().contains(QStringLiteral("へ貼る")),qPrintable(f.window.statusText()));
      click(f.vp,f.vp->toWidget(there));
      QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
      QTRY_COMPARE(m.openings(other)->size(),std::size_t(1));
      QVERIFY(std::abs(m.openings(other)->front().center.X()-4500)<5.0);
      QVERIFY(std::abs(m.openings(other)->front().sill-900)<1e-6);
      QCOMPARE(m.openings(wall)->size(),std::size_t(1));
      QCOMPARE(m.history().undoCount(),copySteps+1);
      QVERIFY(m.undo());
      QVERIFY(!f.window.pasteInPlace());  // an opening has no "same place"
      f.window.clearLastError();
    }
    QVERIFY(m.undo());  // the second wall
    // Away from any opening: not an opening (the wall itself would move).
    f.vp->setPlanCut(std::nullopt);
  }
  Q_UNUSED(id0);
}

// docs/90 G-05: a wall moved sideways with the move tool takes the ends of the walls joined
// to it along, the status bar says so, and the Tools menu switches it off.
void GuiPhase1::movedWallKeepsItsCornersAndSaysSo() {
  Fixture f;QVERIFY(f.setUp(3000,2000));auto& m=f.window.modeler();
  const auto walls=m.createWalls({gp_Pnt(0,0,0),gp_Pnt(6000,0,0),gp_Pnt(6000,4000,0),gp_Pnt(0,4000,0),gp_Pnt(0,0,0)},200,3000,0);
  QVERIFY2(walls,walls?"":walls.error().c_str());
  QCOMPARE(walls->size(),std::size_t(4));
  const doc::ObjectId south=walls->at(0),east=walls->at(1),west=walls->at(3);
  auto low=[&](const doc::ObjectId& id){return geom::exactBounds(m.document().worldShape(*m.document().find(id))).CornerMin();};
  const double eastY=low(east).Y(),westY=low(west).Y(),southY=low(south).Y();
  f.vp->syncNow();
  const auto steps=m.history().undoCount();
  auto moveSouth=[&](const QString& distance){
    f.window.activateTool(MainWindow::ToolId::Select);
    f.window.setSelection({south});
    f.window.activateTool(MainWindow::ToolId::Move);
    const gp_Pnt at(3000,low(south).Y(),0);
    click(f.vp,f.vp->toWidget(at));
    QTest::keyClick(f.vp,Qt::Key_Left);  // along Y
    move(f.vp,f.vp->toWidget(at.Translated(gp_Vec(0,-900,0))));
    type(f.vp,distance);
  };
  moveSouth(QStringLiteral("455"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QVERIFY(std::abs(low(south).Y()-(southY-455))<1e-6);
  QVERIFY(std::abs(low(east).Y()-(eastY-455))<1e-6);
  QVERIFY(std::abs(low(west).Y()-(westY-455))<1e-6);
  QCOMPARE(m.history().undoCount(),steps+1);
  QVERIFY2(f.window.statusText().contains(QStringLiteral("つながっている壁 2 枚")),
           qPrintable(f.window.statusText()));
  QVERIFY(m.undo());
  QVERIFY(std::abs(low(east).Y()-eastY)<1e-6);
  // Switched off in the Tools menu: the wall alone.
  auto* joins=f.window.findChild<QAction*>(QStringLiteral("keepWallJoinsAction"));QVERIFY(joins);
  QVERIFY(joins->isChecked());
  joins->setChecked(false);
  f.vp->syncNow();
  moveSouth(QStringLiteral("455"));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QVERIFY(std::abs(low(south).Y()-(southY-455))<1e-6);
  QVERIFY(std::abs(low(east).Y()-eastY)<1e-6);
  QVERIFY(std::abs(low(west).Y()-westY)<1e-6);
  QVERIFY(m.undo());
  joins->setChecked(true);
  QVERIFY(m.keepWallJoins());
  // docs/102: the length typed in the properties carries the wall at that corner, and says so.
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({south});
  QApplication::processEvents();
  auto* length=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("partSize_length"));QVERIFY(length);
  const double eastX=low(east).X();
  const auto before=m.history().undoCount();
  length->setValue(length->value()+1000);
  emit length->editingFinished();
  QTRY_VERIFY(std::abs(low(east).X()-(eastX+1000))<1e-6);
  QCOMPARE(m.history().undoCount(),before+1);
  QTRY_VERIFY2(f.window.statusText().contains(QStringLiteral("角の壁 1 枚")),qPrintable(f.window.statusText()));
  QVERIFY(m.undo());
  QVERIFY(std::abs(low(east).X()-eastX)<1e-6);
}

// docs/90 G-07: the room tool shows the region the walls enclose with its areas, a click puts
// the room there, the name typed right after replaces the default; the properties and the
// list read the areas from the walls as they are; an open outline is said, never closed.
void GuiPhase1::roomToolPlacesARoomWhoseAreaFollowsTheWalls() {
  Fixture f;QVERIFY(f.setUp(3000,2000));auto& m=f.window.modeler();
  const auto walls=m.createWalls({gp_Pnt(0,0,0),gp_Pnt(6000,0,0),gp_Pnt(6000,4000,0),gp_Pnt(0,4000,0),gp_Pnt(0,0,0)},200,3000,0);
  QVERIFY2(walls,walls?"":walls.error().c_str());
  f.vp->syncNow();
  const auto steps=m.history().undoCount();
  auto* action=f.window.findChild<QAction*>(QStringLiteral("architectureRoomAction"));QVERIFY(action);
  action->trigger();
  // Pointing inside: both areas before anything is placed.
  move(f.vp,f.vp->toWidget(gp_Pnt(3000,2000,0)));
  QVERIFY2(f.window.statusText().contains(QStringLiteral("24.00"))&&f.window.statusText().contains(QStringLiteral("22.04")),
           qPrintable(f.window.statusText()));
  // Outside: said, nothing placed.
  click(f.vp,f.vp->toWidget(gp_Pnt(8500,2000,0)));
  QVERIFY(!f.window.lastError().isEmpty());
  f.window.clearLastError();
  QVERIFY(m.rooms().empty());
  QCOMPARE(m.history().undoCount(),steps);
  // Inside: a room with a default name; the name typed right after replaces it (one step).
  click(f.vp,f.vp->toWidget(gp_Pnt(3000,2000,0)));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.rooms().size(),std::size_t(1));
  QCOMPARE(f.window.focusWidget(),static_cast<QWidget*>(f.window.measurementBox()));
  f.window.measurementBox()->setText(QStringLiteral("LDK"));
  emit f.window.measurementBox()->returnPressed();
  QTest::qWait(30);
  QCOMPARE(QString::fromStdString(m.rooms().front().name),QStringLiteral("LDK"));
  QCOMPARE(m.history().undoCount(),steps+1);
  const doc::ObjectId room=m.rooms().front().id;
  // A second room in the same place is not made: lane gui3 (hands-on report 4-1) - the room there is picked, its name
  // ready to be typed again (no step until a name is typed).
  click(f.vp,f.vp->toWidget(gp_Pnt(1500,1500,0)));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.rooms().size(),std::size_t(1));
  QCOMPARE(f.window.selection(),std::vector<doc::ObjectId>{room});
  QCOMPARE(m.history().undoCount(),steps+1);
  // The properties: the areas as the walls are.
  auto label=[&](const char* name){auto* l=f.window.findChild<QLabel*>(QLatin1String(name));return l?l->text():QString();};
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({room});
  QApplication::processEvents();
  QVERIFY2(label("partTitle").contains(QStringLiteral("室")),qPrintable(label("partTitle")));
  QVERIFY2(label("roomAreaCentre").contains(QStringLiteral("24.00")),qPrintable(label("roomAreaCentre")));
  QVERIFY2(label("roomAreaInner").contains(QStringLiteral("22.04")),qPrintable(label("roomAreaInner")));
  // The south wall 455 out (its neighbours follow): the room is bigger.
  QVERIFY(m.move({walls->at(0)},gp_Vec(0,-455,0)));
  f.window.setSelection({room});
  QApplication::processEvents();
  QVERIFY2(label("roomAreaCentre").contains(QStringLiteral("26.73")),qPrintable(label("roomAreaCentre")));
  QVERIFY2(label("roomAreaInner").contains(QStringLiteral("24.68")),qPrintable(label("roomAreaInner")));
  // The list.
  bool listed=false;
  QTimer::singleShot(300,&f.window,[&]{
    auto* dialog=f.window.findChild<QDialog*>(QStringLiteral("roomsDialog"));
    if(!dialog)return;
    auto* table=dialog->findChild<QTableWidget*>(QStringLiteral("roomsTable"));
    auto* total=dialog->findChild<QLabel*>(QStringLiteral("roomsTotal"));
    listed=table&&total&&table->rowCount()==1&&table->item(0,0)->text()==QStringLiteral("LDK")&&
           table->item(0,2)->text()==QStringLiteral("26.73")&&table->item(0,3)->text()==QStringLiteral("24.68")&&
           total->text().contains(QStringLiteral("26.73"));
    dialog->reject();
  });
  {auto* list=f.window.findChild<QAction*>(QStringLiteral("roomsListAction"));QVERIFY(list);list->trigger();}
  QVERIFY(listed);
  // A wall taken away: the room says it is open and shows no area.
  QVERIFY(m.remove({walls->at(1)}));
  f.window.setSelection({room});
  QApplication::processEvents();
  QVERIFY(label("roomAreaCentre").isEmpty());
  QVERIFY2(label("roomProblem").contains(QStringLiteral("閉じていません")),qPrintable(label("roomProblem")));
  QVERIFY(m.undo());
  QVERIFY(m.rooms().front().closed);
}

// docs/90 G-08: the roof tool draws a roof over an outline with the kind, pitch and overhangs
// of its settings; the properties change them on the same object, one undo step each.
void GuiPhase1::roofToolDrawsARoofWhoseSizesAreChangedInThePanel() {
  Fixture f;QVERIFY(f.setUp(2000,0));auto& m=f.window.modeler();
  auto* action=f.window.findChild<QAction*>(QStringLiteral("architectureRoofAction"));QVERIFY(action);
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("roofSettingsAction")));
  action->trigger();
  click(f.vp,f.vp->toWidget(gp_Pnt(0,-3000,0)));
  move(f.vp,f.vp->toWidget(gp_Pnt(2000,-3000,0)));
  type(f.vp,QStringLiteral("4000"));
  move(f.vp,f.vp->toWidget(gp_Pnt(4000,-1500,0)));
  type(f.vp,QStringLiteral("2000"));
  move(f.vp,f.vp->toWidget(gp_Pnt(2000,-1000,0)));
  type(f.vp,QStringLiteral("4000"));
  QCOMPARE(m.document().objects().size(),std::size_t(0));
  QTest::keyClick(f.vp,Qt::Key_Return);  // Enter closes the outline
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(),std::size_t(1));
  const doc::ObjectId roof=m.document().objects().front().id;
  QVERIFY(f.window.selection().size()==1&&f.window.selection().front()==roof);  // lane trialwalk2: chosen, its sizes in the panel
  QCOMPARE(QString::fromStdString(m.document().find(roof)->attributes.at("kind")),QStringLiteral("roof"));
  auto info=m.roofInfo(roof);
  QVERIFY2(info,info?"":info.error().c_str());
  // Gable, pitch 4, eave 600, gable overhang 300 over 4000 x 2000 (ridge along the 4000).
  QCOMPARE(QString::fromStdString(info->spec.kind),QStringLiteral("gable"));
  QVERIFY2(std::abs(info->planArea-4600.0*3200)<1.0,qPrintable(QString::number(info->planArea)));
  const double rise4=100*std::sqrt(1.16);
  QVERIFY(std::abs(info->ridgeHeight-(0.4*1000+rise4))<1e-3);
  const auto steps=m.history().undoCount();
  // Selected: the roof's own words at the top of the properties.
  f.window.activateTool(MainWindow::ToolId::Select);
  f.window.setSelection({roof});
  QApplication::processEvents();
  auto* title=f.window.findChild<QLabel*>(QStringLiteral("partTitle"));QVERIFY(title);
  QVERIFY(title->text().contains(QStringLiteral("屋根")));
  auto spin=[&](const char* key){return f.window.findChild<QDoubleSpinBox*>(QStringLiteral("roofSize_")+QLatin1String(key));};
  QVERIFY(spin("pitch")&&spin("eave")&&spin("gable_eave")&&spin("thickness")&&spin("height"));
  QVERIFY(std::abs(spin("pitch")->value()-4)<1e-9&&std::abs(spin("eave")->value()-600)<1e-9);
  auto* area=f.window.findChild<QLabel*>(QStringLiteral("roofPlanArea"));QVERIFY(area);
  QVERIFY2(area->text().contains(QStringLiteral("14.72")),qPrintable(area->text()));
  // Pitch 5: the same object, higher; one step.
  spin("pitch")->setValue(5);
  emit spin("pitch")->editingFinished();
  QTRY_VERIFY(std::abs(m.roofInfo(roof)->ridgeHeight-(0.5*1000+100*std::sqrt(1.25)))<1e-3);
  QCOMPARE(m.history().undoCount(),steps+1);
  // Hip: eaves all round.
  f.window.setSelection({roof});
  QApplication::processEvents();
  auto* kinds=f.window.findChild<QComboBox*>(QStringLiteral("roofKind"));QVERIFY(kinds);
  kinds->setCurrentIndex(kinds->findData(QStringLiteral("hip")));
  emit kinds->activated(kinds->currentIndex());
  QTRY_VERIFY(m.roofInfo(roof)->spec.kind=="hip");
  QVERIFY(std::abs(m.roofInfo(roof)->planArea-5200.0*3200)<1.0);
  QCOMPARE(m.history().undoCount(),steps+2);
  // A wider eave.
  f.window.setSelection({roof});
  QApplication::processEvents();
  QVERIFY(spin("eave"));
  spin("eave")->setValue(900);
  emit spin("eave")->editingFinished();
  QTRY_VERIFY(std::abs(m.roofInfo(roof)->planArea-5800.0*3800)<1.0);
  QVERIFY(m.undo());QVERIFY(m.undo());QVERIFY(m.undo());
  QVERIFY(std::abs(m.roofInfo(roof)->planArea-4600.0*3200)<1.0);
  QCOMPARE(QString::fromStdString(m.roofInfo(roof)->spec.kind),QStringLiteral("gable"));
  // docs/160: sides with an overhang / a pitch of their own, typed as "side:value" pairs.
  {
    f.window.setSelection({roof});
    QApplication::processEvents();
    auto edit=[&](const char* name){return f.window.findChild<QLineEdit*>(QLatin1String(name));};
    QVERIFY(edit("roofSideEave")&&edit("roofSidePitch"));
    QVERIFY(edit("roofSideEave")->text().isEmpty());
    const auto before=m.history().undoCount();
    edit("roofSideEave")->setText(QStringLiteral("1:900, 2: 900、3：900 4=900"));
    emit edit("roofSideEave")->editingFinished();
    QTRY_VERIFY(std::abs(m.roofInfo(roof)->planArea-5800.0*3800)<1.0);
    QCOMPARE(m.history().undoCount(),before+1);
    QCOMPARE(m.roofInfo(roof)->spec.sideEave.size(),std::size_t(4));
    // Shown again the same way.
    f.window.setSelection({roof});
    QApplication::processEvents();
    QVERIFY(edit("roofSideEave"));
    QCOMPARE(edit("roofSideEave")->text(),QStringLiteral("1:900, 2:900, 3:900, 4:900"));
    // Not pairs: said, nothing changes.
    edit("roofSideEave")->setText(QStringLiteral("900"));
    emit edit("roofSideEave")->editingFinished();
    QTRY_VERIFY(f.window.lastError().contains(QStringLiteral("辺ごとの値")));
    f.window.clearLastError();
    QCOMPARE(m.history().undoCount(),before+1);
    // One side steeper: the ridge leaves the middle, the roof is higher on that side's plane.
    f.window.setSelection({roof});
    QApplication::processEvents();
    QVERIFY(edit("roofSidePitch"));
    const double ridge=m.roofInfo(roof)->ridgeHeight;
    edit("roofSidePitch")->setText(QStringLiteral("1:8,3:8"));
    emit edit("roofSidePitch")->editingFinished();
    QTRY_COMPARE(m.roofInfo(roof)->spec.sidePitch.size(),std::size_t(2));
    QVERIFY(m.roofInfo(roof)->ridgeHeight>ridge+100||std::abs(m.roofInfo(roof)->ridgeHeight-ridge)<1e-6);  // eave sides: higher; gable sides: the same
    QCOMPARE(m.history().undoCount(),before+2);
    QVERIFY(m.undo());QVERIFY(m.undo());
    QVERIFY(std::abs(m.roofInfo(roof)->planArea-4600.0*3200)<1.0);
    QVERIFY(m.roofInfo(roof)->spec.sideEave.empty());
    // docs/161: sides against a higher wall: typed; "find" says so when no wall stands there.
    f.window.setSelection({roof});
    QApplication::processEvents();
    QVERIFY(edit("roofWallSides"));
    auto* find=f.window.findChild<QPushButton*>(QStringLiteral("roofFindWallSides"));QVERIFY(find);
    const double planBefore=m.roofInfo(roof)->planArea;
    edit("roofWallSides")->setText(QStringLiteral("1"));
    emit edit("roofWallSides")->editingFinished();
    QTRY_COMPARE(m.roofInfo(roof)->spec.wallSides.size(),std::size_t(1));
    QVERIFY(m.roofInfo(roof)->planArea<planBefore-1.0);  // no overhang on that side
    QCOMPARE(m.history().undoCount(),before+1);
    f.window.setSelection({roof});
    QApplication::processEvents();
    find=f.window.findChild<QPushButton*>(QStringLiteral("roofFindWallSides"));QVERIFY(find);
    find->click();
    QTRY_VERIFY(f.window.lastError().contains(QStringLiteral("見つかりません")));
    f.window.clearLastError();
    QCOMPARE(m.history().undoCount(),before+1);
    QVERIFY(m.undo());
    QVERIFY(m.roofInfo(roof)->spec.wallSides.empty());
  }
  // docs/97 N-05: walls under the roof stand up to it from the roof's properties, and come
  // back flat. (The roof was drawn at height 0: lift it onto walls 2400 high.)
  {
    geom::RoofSpec spec=m.roofInfo(roof)->spec;spec.height=2400;
    QVERIFY(m.changeRoof(roof,spec));
    const auto walls=m.createWalls({gp_Pnt(0,-3000,0),gp_Pnt(4000,-3000,0),gp_Pnt(4000,-1000,0),gp_Pnt(0,-1000,0),gp_Pnt(0,-3000,0)},200,2400,0);
    QVERIFY2(walls,walls?"":walls.error().c_str());
    auto top=[&](const doc::ObjectId& id){return geom::exactBounds(m.document().worldShape(*m.document().find(id))).CornerMax().Z();};
    const doc::ObjectId gableEnd=walls->at(1);  // along y at x = 4000
    f.window.setSelection({roof});
    QApplication::processEvents();
    auto* state=f.window.findChild<QLabel*>(QStringLiteral("roofWallsState"));QVERIFY(state);
    QVERIFY2(state->text().contains(QStringLiteral("下に 4 枚")),qPrintable(state->text()));
    auto* fit=f.window.findChild<QPushButton*>(QStringLiteral("roofFitWalls"));QVERIFY(fit&&fit->isEnabled());
    const auto before=m.history().undoCount();
    fit->click();
    QTRY_VERIFY(std::abs(top(gableEnd)-(2400+0.4*1000))<1e-3);  // the ridge is 1000 in: 400 up
    QCOMPARE(m.history().undoCount(),before+1);
    QTRY_VERIFY(f.window.findChild<QLabel*>(QStringLiteral("roofWallsState"))->text().contains(QStringLiteral("4 枚が屋根まで")));
    // The wall says so, and is released there.
    f.window.setSelection({gableEnd});
    QApplication::processEvents();
    QVERIFY(f.window.findChild<QLabel*>(QStringLiteral("wallTopRoof")));
    auto* release=f.window.findChild<QPushButton*>(QStringLiteral("wallReleaseRoof"));QVERIFY(release);
    release->click();
    QTRY_VERIFY(std::abs(top(gableEnd)-2400)<1e-6);
    QVERIFY(std::abs(top(walls->at(3))-2800)<1e-3);  // the other gable end stays fitted
    // The rest from the roof.
    f.window.setSelection({roof});
    QApplication::processEvents();
    auto* all=f.window.findChild<QPushButton*>(QStringLiteral("roofReleaseWalls"));QVERIFY(all&&all->isEnabled());
    all->click();
    QTRY_VERIFY(std::abs(top(walls->at(3))-2400)<1e-6);
    QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  }
}

// C1-1 (docs/lanes/roof.md): a lower roof drawn over the whole ground floor is cut by the upper
// storey's shape from its properties ("上の階の形で切る"); where there is no upper storey it says so.
void GuiPhase1::lowerRoofIsCutByTheUpperStoreyFromThePanel() {
  Fixture f;QVERIFY(f.setUp(5000,3500));auto& m=f.window.modeler();
  api::CommandApi api(m);
  auto call=[&](const char* command,nlohmann::json args){
    return nlohmann::json::parse(api.execute(nlohmann::json{{"command",command},{"args",args}}.dump()));
  };
  const auto made=call("create_roof",{{"outline",{{0,0},{10920,0},{10920,7280},{0,7280}}},{"kind","hip"},{"height",2900}});
  QVERIFY2(made["ok"].get<bool>(),made.dump().c_str());
  const doc::ObjectId roof=made["result"]["id"].get<std::string>();
  const double planBefore=m.roofInfo(roof)->planArea;
  const auto before=m.history().undoCount();
  auto button=[&]{
    f.window.setSelection({roof});
    QApplication::processEvents();
    return f.window.findChild<QPushButton*>(QStringLiteral("roofCutByUpperStorey"));
  };
  // No upper storey yet: said, nothing changes.
  QVERIFY(button());
  button()->click();
  QTRY_VERIFY(f.window.lastError().contains(QStringLiteral("上の階")));
  f.window.clearLastError();
  QCOMPARE(m.history().undoCount(),before);
  // The upper storey over the west 7280: its walls stand from 2900.
  QVERIFY(call("create_wall",{{"points",{{0,0},{7280,0},{7280,7280},{0,7280},{0,0}}},{"thickness",120},{"height",2700},{"base",2900}})["ok"].get<bool>());
  const auto withWalls=m.history().undoCount();
  QVERIFY(button());
  button()->click();
  QTRY_COMPARE(m.roofInfo(roof)->spec.wallSides.size(),std::size_t(1));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(),withWalls+1);
  QVERIFY(std::abs(m.roofInfo(roof)->planArea-4240.0*8480.0)<1.0);  // 3640 + 600 east, 7280 + 600 + 600; none at the wall
  QVERIFY(std::abs(m.roofInfo(roof)->spec.outline.front().X()-7280.0)<1e-6);
  // The panel shows the cut side as a side against a wall.
  f.window.setSelection({roof});
  QApplication::processEvents();
  auto* sides=f.window.findChild<QLineEdit*>(QStringLiteral("roofWallSides"));QVERIFY(sides);
  QCOMPARE(sides->text(),QStringLiteral("4"));
  // One step back: the roof as drawn.
  QVERIFY(m.undo());
  QVERIFY(std::abs(m.roofInfo(roof)->planArea-planBefore)<1.0);
  QVERIFY(m.roofInfo(roof)->spec.wallSides.empty());
  // The upper storey in the middle instead: roof all round it (a hole), said in the panel and filled from there.
  QVERIFY(m.undo());  // the walls over the west
  QVERIFY(call("create_wall",{{"points",{{3640,1820},{7280,1820},{7280,5460},{3640,5460},{3640,1820}}},{"thickness",120},{"height",2700},{"base",2900}})["ok"].get<bool>());
  const auto middle=m.history().undoCount();
  QVERIFY(button());
  QVERIFY(!f.window.findChild<QPushButton*>(QStringLiteral("roofFillHoles")));
  button()->click();
  QTRY_COMPARE(m.roofInfo(roof)->spec.holes.size(),std::size_t(1));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(),middle+1);
  QVERIFY(std::abs(m.roofInfo(roof)->planArea-(planBefore-3640.0*3640.0))<5.0);
  QVERIFY(f.window.statusText().contains(QStringLiteral("囲む")));
  f.window.setSelection({roof});
  QApplication::processEvents();
  auto* holes=f.window.findChild<QLabel*>(QStringLiteral("roofHoles"));QVERIFY(holes);
  QVERIFY(holes->text().contains(QStringLiteral("1")));
  auto* fill=f.window.findChild<QPushButton*>(QStringLiteral("roofFillHoles"));QVERIFY(fill);
  fill->click();
  QTRY_VERIFY(m.roofInfo(roof)->spec.holes.empty());
  QCOMPARE(m.history().undoCount(),middle+2);
  QVERIFY(std::abs(m.roofInfo(roof)->planArea-planBefore)<5.0);
}

// C1-1 (docs/lanes/roof.md): a lower wing's roof that runs into a higher roof's slope is joined to
// it from its properties ("当たる屋根と取り合わせる"), stays joined when changed, and is released there.
void GuiPhase1::roofsRunningIntoEachOtherAreJoinedFromThePanel() {
  Fixture f;QVERIFY(f.setUp(5000,1000));auto& m=f.window.modeler();
  api::CommandApi api(m);
  auto make=[&](nlohmann::json outline,double height){
    const auto r=nlohmann::json::parse(api.execute(nlohmann::json{{"command","create_roof"},{"args",{{"outline",outline},{"kind","gable"},{"height",height}}}}.dump()));
    return r["ok"].get<bool>()?r["result"]["id"].get<std::string>():std::string();
  };
  const doc::ObjectId main=make({{0,0},{10000,0},{10000,6000},{0,6000}},5600);
  const doc::ObjectId alone=make({{30000,0},{36000,0},{36000,5000},{30000,5000}},3000);
  QVERIFY(!main.empty()&&!alone.empty());
  auto volume=[&](const doc::ObjectId& id){return geom::volume(m.document().worldShape(*m.document().find(id)));};
  auto button=[&](const doc::ObjectId& id,const char* name){
    f.window.setSelection({id});
    QApplication::processEvents();
    return f.window.findChild<QPushButton*>(QLatin1String(name));
  };
  // No roof runs into it: said, nothing changes.
  const auto before=m.history().undoCount();
  QVERIFY(button(alone,"roofJoin"));
  QVERIFY(!f.window.findChild<QPushButton*>(QStringLiteral("roofReleaseJoins")));
  button(alone,"roofJoin")->click();
  QTRY_VERIFY(f.window.lastError().contains(QStringLiteral("当たっている")));
  f.window.clearLastError();
  QCOMPARE(m.history().undoCount(),before);
  // The wing's roof, lower, drawn up to under the main roof's ridge.
  const doc::ObjectId wing=make({{3000,-4000},{7000,-4000},{7000,3000},{3000,3000}},5000);
  QVERIFY(!wing.empty());
  const double mainWhole=volume(main),wingWhole=volume(wing);
  const auto drawn=m.history().undoCount();
  QVERIFY(button(wing,"roofJoin"));
  button(wing,"roofJoin")->click();
  QTRY_COMPARE(m.roofInfo(wing)->joins.size(),std::size_t(1));
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(),drawn+1);
  QVERIFY(volume(wing)<wingWhole-1.0);
  QVERIFY(volume(main)<mainWhole-1.0);
  QVERIFY(f.window.statusText().contains(QStringLiteral("取り合わせました")));
  // Both roofs' panels say so; changed in the panel, the wing is joined again.
  f.window.setSelection({main});
  QApplication::processEvents();
  auto* joins=f.window.findChild<QLabel*>(QStringLiteral("roofJoins"));QVERIFY(joins);
  QVERIFY(joins->text().contains(QStringLiteral("1")));
  const double joinedWing=volume(wing);
  geom::RoofSpec spec=m.roofInfo(wing)->spec;spec.height=5200;
  QVERIFY(m.changeRoof(wing,spec));
  QVERIFY(std::abs(volume(wing)-joinedWing)>1.0);
  QVERIFY(volume(wing)<wingWhole-1.0);
  QCOMPARE(m.roofInfo(wing)->joins.size(),std::size_t(1));
  QVERIFY(m.undo());
  // Released from the main roof's panel: both whole again, one step.
  QVERIFY(button(main,"roofReleaseJoins"));
  button(main,"roofReleaseJoins")->click();
  QTRY_VERIFY(m.roofInfo(main)->joins.empty());
  QCOMPARE(m.history().undoCount(),drawn+2);
  QVERIFY(std::abs(volume(main)-mainWhole)<1.0);
  QVERIFY(std::abs(volume(wing)-wingWhole)<1.0);
  f.window.setSelection({wing});
  QApplication::processEvents();
  QVERIFY(!f.window.findChild<QLabel*>(QStringLiteral("roofJoins")));
}

// C1-1 (docs/lanes/roof.md): the flashing where a roof ends against a wall (雨押さえ) is put on,
// sized and taken off in the roof's properties.
void GuiPhase1::roofFlashingIsPutOnSizedAndTakenOffFromThePanel() {
  Fixture f;QVERIFY(f.setUp(5000,1000));auto& m=f.window.modeler();
  api::CommandApi api(m);
  auto make=[&](nlohmann::json args){
    const auto r=nlohmann::json::parse(api.execute(nlohmann::json{{"command","create_roof"},{"args",args}}.dump()));
    return r["ok"].get<bool>()?r["result"]["id"].get<std::string>():std::string();
  };
  const doc::ObjectId plain=make({{"outline",{{20000,0},{26000,0},{26000,4000},{20000,4000}}},{"kind","gable"},{"height",3000}});
  const doc::ObjectId lean=make({{"outline",{{0,0},{6000,0},{6000,2000},{0,2000}}},{"kind","shed"},{"height",3000},{"wall_sides",{2}}});
  QVERIFY(!plain.empty()&&!lean.empty());
  auto button=[&](const doc::ObjectId& id,const char* name){
    f.window.setSelection({id});
    QApplication::processEvents();
    return f.window.findChild<QPushButton*>(QLatin1String(name));
  };
  // A roof with no side at a wall: said, nothing changes.
  const auto before=m.history().undoCount();
  QVERIFY(button(plain,"roofFlash"));
  button(plain,"roofFlash")->click();
  QTRY_VERIFY(f.window.lastError().contains(QStringLiteral("壁に付く辺")));
  f.window.clearLastError();
  QCOMPARE(m.history().undoCount(),before);
  // The lean-to roof: one step, 6 m along the wall.
  QVERIFY(button(lean,"roofFlash"));
  button(lean,"roofFlash")->click();
  QTRY_VERIFY(m.roofFlashing(lean).has_value());
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(),before+1);
  QVERIFY(f.window.statusText().contains(QStringLiteral("雨押さえを付けました")));
  QVERIFY(std::abs(m.roofFlashing(lean)->length-6000.0)<1e-3);
  const doc::ObjectId sheet=m.roofFlashing(lean)->id;
  auto top=[&]{return m.document().worldBounds(*m.document().find(sheet)).CornerMax().Z();};
  const double top120=top();
  // The panel now says its length and has its sizes; a higher upstand typed in.
  f.window.setSelection({lean});
  QApplication::processEvents();
  QVERIFY(!f.window.findChild<QPushButton*>(QStringLiteral("roofFlash")));
  auto* length=f.window.findChild<QLabel*>(QStringLiteral("roofFlashingLength"));QVERIFY(length);
  QVERIFY(length->text().contains(QStringLiteral("6.00")));
  auto* rise=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("roofFlashing_rise"));QVERIFY(rise);
  QVERIFY(f.window.findChild<QDoubleSpinBox*>(QStringLiteral("roofFlashing_width")));
  QCOMPARE(rise->value(),120.0);
  rise->setValue(200.0);
  emit rise->editingFinished();
  QTRY_VERIFY(std::abs(m.roofFlashing(lean)->rise-200.0)<1e-9);
  QCOMPARE(m.history().undoCount(),before+2);
  QCOMPARE(m.roofFlashing(lean)->id,sheet);
  QVERIFY(std::abs(top()-(top120+80.0))<1e-3);
  // The roof changed: the flashing with it, in the same step.
  geom::RoofSpec spec=m.roofInfo(lean)->spec;spec.height+=300;
  QVERIFY(m.changeRoof(lean,spec));
  QCOMPARE(m.history().undoCount(),before+3);
  QVERIFY(std::abs(top()-(top120+380.0))<1e-3);
  // Taken off in the panel: one step; the button to put it on is back.
  QVERIFY(button(lean,"roofRemoveFlashing"));
  button(lean,"roofRemoveFlashing")->click();
  QTRY_VERIFY(!m.roofFlashing(lean).has_value());
  QCOMPARE(m.history().undoCount(),before+4);
  QVERIFY(!m.document().find(sheet));
  QVERIFY(button(lean,"roofFlash"));
  QVERIFY(m.undo());
  QVERIFY(m.roofFlashing(lean).has_value());
}

// docs/90 G-13: File > Export writes an IFC file; the status says what went in, and what was
// assumed or left out is kept for the message shown after the dialog.
// docs/90 G-09, docs/103: the stair tool draws a stair along its walking line; its turn is
// winders or a landing, its sizes are changed in the properties, and the floor over it opens.
void GuiPhase1::stairToolDrawsAStairWithWindersAndOpensTheFloor() {
  // docs/143: a spiral one first: the centre, then the foot, Enter.
  {
    Fixture f;QVERIFY(f.setUp(2000,0));auto& m=f.window.modeler();
    QVERIFY(m.setLevels({{"","1FL",0},{"","2FL",2800}}));
    StairTool::Settings s=f.window.stairTool().settings();
    s.spiral=true;
    s.sweep=270;
    f.window.stairTool().setSettings(s);
    QVERIFY(f.window.stairTool().settingsText().contains(QStringLiteral("らせん")));
    f.window.findChild<QAction*>(QStringLiteral("architectureStairAction"))->trigger();
    QVERIFY2(f.window.statusText().contains(QStringLiteral("中心")),qPrintable(f.window.statusText()));
    click(f.vp,f.vp->toWidget(gp_Pnt(0,-3000,0)));
    move(f.vp,f.vp->toWidget(gp_Pnt(900,-3000,0)));
    type(f.vp,QStringLiteral("900"));
    QTest::keyClick(f.vp,Qt::Key_Return);
    QTest::qWait(30);
    QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
    QCOMPARE(m.document().objects().size(),std::size_t(1));
    const auto info=m.stairInfo(m.document().objects().front().id);
    QVERIFY2(info,info?"":info.error().c_str());
    QCOMPARE(QString::fromStdString(info->spec.shape),QStringLiteral("spiral"));
    QVERIFY(std::abs(info->spec.sweep-270)<1e-9);
    QVERIFY(std::abs(info->spec.path[0].Distance(info->spec.path[1])-900)<1.0);
    QCOMPARE(info->winders,13);
  }
  Fixture f;QVERIFY(f.setUp(2000,0));auto& m=f.window.modeler();
  QVERIFY(m.setLevels({{"","1FL",0},{"","2FL",2800}}));
  auto* action=f.window.findChild<QAction*>(QStringLiteral("architectureStairAction"));QVERIFY(action);
  QVERIFY(f.window.findChild<QAction*>(QStringLiteral("stairSettingsAction")));
  const auto steps=m.history().undoCount();
  action->trigger();
  // East 2000, then north 1500: an L.
  click(f.vp,f.vp->toWidget(gp_Pnt(0,-3000,0)));
  move(f.vp,f.vp->toWidget(gp_Pnt(2000,-3000,0)));
  type(f.vp,QStringLiteral("2000"));
  move(f.vp,f.vp->toWidget(gp_Pnt(2000,-1500,0)));
  type(f.vp,QStringLiteral("1500"));
  QCOMPARE(m.document().objects().size(),std::size_t(0));
  QTest::keyClick(f.vp,Qt::Key_Return);
  QTest::qWait(30);
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.document().objects().size(),std::size_t(1));
  QCOMPARE(m.history().undoCount(),steps+1);
  const doc::ObjectId stair=m.document().objects().front().id;
  QCOMPARE(QString::fromStdString(m.document().find(stair)->attributes.at("kind")),QStringLiteral("stair"));
  auto info=m.stairInfo(stair);
  QVERIFY2(info,info?"":info.error().c_str());
  // Up to 2FL: 14 risers of 200; three winders at the turn; 6 + 4 straight treads.
  QCOMPARE(info->risers,14);
  QVERIFY(std::abs(info->spec.rise-2800)<1e-6);
  QCOMPARE(info->winders,3);
  QVERIFY2(std::abs(info->goingMin-1600.0/6)<1e-6,qPrintable(QString::number(info->goingMin)));
  QVERIFY(!info->baseLevel.empty()&&!info->topLevel.empty());
  QVERIFY2(f.window.statusText().contains(QStringLiteral("階段を作成しました"))&&
           f.window.statusText().contains(QStringLiteral("蹴上 200.0 × 14 段"))&&
           f.window.statusText().contains(QStringLiteral("上に床がまだ無い")),qPrintable(f.window.statusText()));
  // Selected: its own words, what it measures, and what is not judged.
  f.window.activateTool(MainWindow::ToolId::Select);
  auto select=[&]{f.window.setSelection({stair});QApplication::processEvents();};
  select();
  auto* title=f.window.findChild<QLabel*>(QStringLiteral("partTitle"));QVERIFY(title);
  QVERIFY(title->text().contains(QStringLiteral("階段")));
  auto* storey=f.window.findChild<QLabel*>(QStringLiteral("partStorey"));QVERIFY(storey);
  QVERIFY2(storey->text().contains(QStringLiteral("1FL"))&&storey->text().contains(QStringLiteral("2FL")),qPrintable(storey->text()));
  auto* winder=f.window.findChild<QLabel*>(QStringLiteral("stairWinderGoing"));QVERIFY(winder);
  QVERIFY2(winder->text().contains(QStringLiteral("155.3")),qPrintable(winder->text()));
  auto* checks=f.window.findChild<QLabel*>(QStringLiteral("stairChecks"));QVERIFY(checks);
  QVERIFY2(checks->text().contains(QStringLiteral("蹴上 200.0（230 以下）：範囲内"))&&
           checks->text().contains(QStringLiteral("手すり：未評価")),qPrintable(checks->text()));
  // The turn as a landing: the same object, one step.
  auto* turn=f.window.findChild<QComboBox*>(QStringLiteral("stairTurn"));QVERIFY(turn);
  QCOMPARE(turn->currentData().toInt(),3);
  turn->setCurrentIndex(turn->findData(1));
  emit turn->activated(turn->currentIndex());
  QTRY_VERIFY(m.stairInfo(stair)->landings==1);
  QCOMPARE(m.stairInfo(stair)->winders,0);
  QCOMPARE(m.history().undoCount(),steps+2);
  QVERIFY2(f.window.statusText().contains(QStringLiteral("階段を変更しました")),qPrintable(f.window.statusText()));
  QVERIFY(m.undo());
  QCOMPARE(m.stairInfo(stair)->winders,3);
  // 16 risers: lower ones.
  select();
  auto* risers=f.window.findChild<QSpinBox*>(QStringLiteral("stairRisers"));QVERIFY(risers);
  QCOMPARE(risers->value(),0);  // automatic
  risers->setValue(16);
  emit risers->editingFinished();
  QTRY_VERIFY(m.stairInfo(stair)->risers==16);
  QVERIFY(std::abs(m.stairInfo(stair)->riser-175)<1e-6);
  // Wider.
  select();
  auto* width=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("stairSize_width"));QVERIFY(width);
  width->setValue(900);
  emit width->editingFinished();
  QTRY_VERIFY(std::abs(m.stairInfo(stair)->spec.width-900)<1e-6);
  QVERIFY(m.undo());QVERIFY(m.undo());
  // A floor over it: opened from the stair's properties, and closed again.
  const auto slab=m.createSlab({gp_Pnt(-1000,-4000,0),gp_Pnt(4000,-4000,0),gp_Pnt(4000,0,0),gp_Pnt(-1000,0,0)},2800,200);
  QVERIFY(slab);
  const double full=5000.0*4000*200;
  auto slabVolume=[&]{return geom::volume(m.document().find(*slab)->shape);};
  QVERIFY(std::abs(slabVolume()-full)<1.0);
  select();
  auto* state=f.window.findChild<QLabel*>(QStringLiteral("stairFloorState"));QVERIFY(state);
  QVERIFY(state->text().contains(QStringLiteral("開口なし")));
  auto* open=f.window.findChild<QPushButton*>(QStringLiteral("stairOpenFloor"));QVERIFY(open);
  auto* close=f.window.findChild<QPushButton*>(QStringLiteral("stairCloseFloor"));QVERIFY(close);
  QVERIFY(!close->isEnabled());
  open->click();
  QTRY_VERIFY(m.stairInfo(stair)->openedSlabs.size()==1);
  QVERIFY(slabVolume()<full-1e6);
  QVERIFY(m.memberInfo(*slab));  // still a slab
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  select();
  state=f.window.findChild<QLabel*>(QStringLiteral("stairFloorState"));QVERIFY(state);
  QVERIFY2(state->text().contains(QStringLiteral("1 枚に開口あり")),qPrintable(state->text()));
  close=f.window.findChild<QPushButton*>(QStringLiteral("stairCloseFloor"));QVERIFY(close);
  QVERIFY(close->isEnabled());
  close->click();
  QTRY_VERIFY(m.stairInfo(stair)->openedSlabs.empty());
  QVERIFY(std::abs(slabVolume()-full)<1.0);
  // The words for the turns.
  // docs/119: a U-turn's two turns chosen one by one in the properties.
  {
    QVERIFY(m.changeStair(stair,[&]{auto s=m.stairInfo(stair)->spec;s.path={gp_Pnt(0,-3000,0),gp_Pnt(1500,-3000,0),gp_Pnt(1500,-2200,0),gp_Pnt(0,-2200,0)};s.turns={3};return s;}()));
    f.window.setSelection({stair});
    QApplication::processEvents();
    auto* second=f.window.findChild<QComboBox*>(QStringLiteral("stairTurn2"));QVERIFY(second);
    second->setCurrentIndex(second->findData(1));
    emit second->activated(second->currentIndex());
    QTRY_VERIFY(m.stairInfo(stair)->spec.turns==std::vector<int>({3,1}));
    QCOMPARE(m.stairInfo(stair)->winders,3);
    QCOMPARE(m.stairInfo(stair)->landings,1);
    QVERIFY(m.undo());QVERIFY(m.undo());
  }
  // docs/116: a handrail from the properties.
  {
    f.window.setSelection({stair});
    QApplication::processEvents();
    auto* rail=f.window.findChild<QComboBox*>(QStringLiteral("stairHandrail"));QVERIFY(rail);
    rail->setCurrentIndex(rail->findData(QStringLiteral("right")));
    emit rail->activated(rail->currentIndex());
    QTRY_VERIFY(m.stairInfo(stair)->spec.handrail=="right");
    f.window.setSelection({stair});
    QApplication::processEvents();
    auto* checks=f.window.findChild<QLabel*>(QStringLiteral("stairChecks"));QVERIFY(checks);
    QVERIFY2(checks->text().contains(QStringLiteral("手すり 1.0（1 以上）：範囲内")),qPrintable(checks->text()));
    QVERIFY(f.window.findChild<QDoubleSpinBox*>(QStringLiteral("stairSize_handrail_height")));
    QVERIFY(m.undo());
    QCOMPARE(QString::fromStdString(m.stairInfo(stair)->spec.handrail),QStringLiteral("none"));
  }
  // docs/112: in a plan the stair carries its walking line, arrow and break (with the symbols).
  {
    f.vp->setPlanCut(std::nullopt);
    QCOMPARE(f.vp->openingSymbolEdgeCount(),std::size_t(0));
    f.vp->lockView(Viewport::StandardView::Top);
    f.vp->setPlanCut(1100.0);
    QVERIFY2(f.vp->openingSymbolEdgeCount()>=7,qPrintable(QString::number(f.vp->openingSymbolEdgeCount())));
    f.vp->setPlanCut(std::nullopt);
  }
  QVERIFY(StairTool::turnText(1).contains(QStringLiteral("踊り場")));
  QVERIFY(StairTool::turnText(3).contains(QStringLiteral("3 段回り")));
}

// docs/104 (G-11, N-10, N-11): the tables are read from the model, saved as CSV, and the marks
// and room areas drawn on the plan are those of the tables.
void GuiPhase1::schedulesAreReadFromTheModelAndTheirMarksShowOnThePlan() {
  Fixture f;QVERIFY(f.setUp(4000,3000));auto& m=f.window.modeler();
  QVERIFY(m.setLevels({{"","1FL",0},{"","2FL",3000}}));
  api::CommandApi api(m);
  auto call=[&](const std::string& command,const nlohmann::json& args){
    const auto r=nlohmann::json::parse(api.execute(nlohmann::json{{"command",command},{"args",args}}.dump()));
    return r.value("ok",false)?r["result"]:nlohmann::json();
  };
  const auto walls=call("create_wall",{{"points",{{0,0},{8000,0},{8000,6000},{0,6000},{0,0}}},{"thickness",200},{"height",3000}})["ids"];
  QCOMPARE(walls.size(),std::size_t(4));
  const std::string south=walls[0],east=walls[1];
  call("place_openings",{{"host",south},{"face_normal",{0,-1,0}},{"count",2},{"width",1600},{"height",1200},{"sill",900}});
  call("set_opening_fittings",{{"host",south},{"fitting",{{"type","sliding_double"}}}});
  call("place_openings",{{"host",east},{"face_normal",{1,0,0}},{"count",1},{"width",900},{"height",2100},{"sill",0}});
  call("set_opening_fittings",{{"host",east},{"fitting",{{"type","swing_single"},{"hinge","left"},{"swing","in"}}}});
  const std::string room=call("create_room",{{"at",{4000,3000}},{"name","LDK"}})["id"];
  QVERIFY(!room.empty());
  // docs/146: the fittings as solids in 3D. Lane sashmodel1: as their parts are (frame, sashes, glass, catch, inner casing) where
  // they were 3 frames, 4 sliding panes, 1 door leaf.
  f.vp->syncNow();
  QCOMPARE(f.vp->fittingSolidCount(),std::size_t(21));
  QApplication::processEvents();
  // The room's tag: its name and its area on the wall lines; it follows the walls.
  QTRY_COMPARE(f.vp->annotationText(room),QStringLiteral("LDK  48.00 m²"));
  QVERIFY(m.move({east},gp_Vec(1000,0,0)));
  QApplication::processEvents();
  QTRY_COMPARE(f.vp->annotationText(room),QStringLiteral("LDK  54.00 m²"));
  f.window.setSelection({room});  // selecting it keeps the tag
  QApplication::processEvents();
  QCOMPARE(f.vp->annotationText(room),QStringLiteral("LDK  54.00 m²"));
  f.window.setSelection({});
  QVERIFY(m.undo());
  QApplication::processEvents();
  QTRY_COMPARE(f.vp->annotationText(room),QStringLiteral("LDK  48.00 m²"));
  // In a plan the openings cut by it carry the schedule's marks; none without a plan.
  QVERIFY(f.vp->openingTagTexts().empty());
  f.vp->setPlanCut(1100.0);
  QApplication::processEvents();
  QStringList marks;
  for(const QString& t:f.vp->openingTagTexts())marks<<t;
  marks.sort();
  QCOMPARE(marks,QStringList({QStringLiteral("AD1"),QStringLiteral("AW1"),QStringLiteral("AW1")}));
  f.vp->setPlanCut(500.0);  // under the windows' sills
  QApplication::processEvents();
  QCOMPARE(f.vp->openingTagTexts().size(),std::size_t(1));
  // The tables.
  bool shown=false;QString why;
  QTimer::singleShot(300,&f.window,[&]{
    auto* dialog=f.window.findChild<QDialog*>(QStringLiteral("schedulesDialog"));
    if(!dialog){why=QStringLiteral("no dialog");return;}
    auto* tabs=dialog->findChild<QTabWidget*>(QStringLiteral("schedulesTabs"));
    auto* types=dialog->findChild<QTableWidget*>(QStringLiteral("openingTypesTable"));
    auto* each=dialog->findChild<QTableWidget*>(QStringLiteral("openingRowsTable"));
    auto* rooms=dialog->findChild<QTableWidget*>(QStringLiteral("roomScheduleTable"));
    auto* areas=dialog->findChild<QTableWidget*>(QStringLiteral("areaTable"));
    auto* note=dialog->findChild<QLabel*>(QStringLiteral("areaTableNote"));
    auto* save=dialog->findChild<QPushButton*>(QStringLiteral("scheduleSaveCsv"));
    if(!tabs||!types||!each||!rooms||!areas||!note||!save){why=QStringLiteral("a table is missing");dialog->reject();return;}
    // docs/136: the types of floors and roofs as the fifth tab.
    shown=tabs->count()==20&&tabs->tabText(16)==QStringLiteral("換気能力")&&tabs->tabText(17)==QStringLiteral("外皮の入力")&&tabs->tabText(18)==QStringLiteral("床面積の区分")&&tabs->tabText(19)==QStringLiteral("外皮の参考計算")&&dialog->findChild<QTableWidget*>(QStringLiteral("envelopeInputTable"))&&dialog->findChild<QTableWidget*>(QStringLiteral("airPathTable"))&&dialog->findChild<QTableWidget*>(QStringLiteral("columnJointTable"))&&tabs->tabText(15)==QStringLiteral("柱頭柱脚金物")&&dialog->findChild<QTableWidget*>(QStringLiteral("energyTable"))&&dialog->findChild<QTableWidget*>(QStringLiteral("summaryTable"))&&dialog->findChild<QTableWidget*>(QStringLiteral("wallQuantityTable"))&&dialog->findChild<QTableWidget*>(QStringLiteral("daylightTable"))&&dialog->findChild<QTableWidget*>(QStringLiteral("layerQuantityTable"))&&dialog->findChild<QTableWidget*>(QStringLiteral("typeTable"))&&types->rowCount()==2&&types->item(0,0)->text()==QStringLiteral("AW1")&&
          types->item(0,2)->text()==QStringLiteral("引違い")&&types->item(0,5)->text()==QStringLiteral("2")&&
          types->item(1,0)->text()==QStringLiteral("AD1")&&types->item(1,1)->text()==QStringLiteral("扉")&&
          each->rowCount()==3&&
          rooms->rowCount()==1&&rooms->item(0,0)->text()==QStringLiteral("LDK")&&rooms->item(0,2)->text()==QStringLiteral("48.00")&&
          areas->rowCount()==4&&areas->item(0,0)->text()==QStringLiteral("1FL")&&areas->item(0,1)->text()==QStringLiteral("48.00")&&
          // docs/141: no slab here: every enclosed part counted (said in the note); the building area.
          areas->item(0,7)->text()==QStringLiteral("48.00")&&areas->item(1,0)->text().startsWith(QStringLiteral("合計"))&&
          // docs/162: the total the floor area ratio is worked out from (no room marked: the same).
          areas->item(2,0)->text()==QStringLiteral("容積率の算定の延べ面積")&&areas->item(2,7)->text()==QStringLiteral("48.00")&&
          areas->item(3,0)->text()==QStringLiteral("建築面積")&&areas->item(3,7)->text()==QStringLiteral("48.00")&&
          note->text().contains(QStringLiteral("施行令"))&&note->text().contains(QStringLiteral("未評価"));
    if(!shown)why=QStringLiteral("types %1, each %2, rooms %3, areas %4").arg(types->rowCount()).arg(each->rowCount()).arg(rooms->rowCount()).arg(areas->rowCount());
    dialog->reject();
  });
  {auto* action=f.window.findChild<QAction*>(QStringLiteral("schedulesAction"));QVERIFY(action);action->trigger();}
  QVERIFY2(shown,qPrintable(why));
  // Saved as CSV: what a spreadsheet opens (UTF-8 with a byte order mark).
  QTemporaryDir dir;QVERIFY(dir.isValid());
  const QString path=dir.filePath(QStringLiteral("doors.csv"));
  QVERIFY(f.window.saveScheduleCsv(0,path));
  QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));
  const QByteArray bytes=file.readAll();
  QVERIFY(bytes.startsWith(QByteArray::fromHex("efbbbf")));
  QVERIFY2(QString::fromUtf8(bytes).contains(QStringLiteral("AW1,窓,引違い,1600,1200,2,900")),bytes.constData());
  QVERIFY2(f.window.statusText().contains(QStringLiteral("CSV に保存しました")),qPrintable(f.window.statusText()));
  QVERIFY(f.window.scheduleCsv(1).contains(QStringLiteral("LDK,1FL,48.00")));
  QVERIFY(f.window.scheduleCsv(2).contains(QStringLiteral("未評価")));
  // docs/113: the table as a drawing (PDF), from the same window.
  {
    const QString pdf=dir.filePath(QStringLiteral("doors.pdf"));
    QVERIFY(f.window.saveScheduleDrawing(0,pdf));
    QVERIFY(QFileInfo(pdf).size()>1000);
    QVERIFY2(f.window.statusText().contains(QStringLiteral("図面（A4）")),qPrintable(f.window.statusText()));
  }
  // docs/125: every drawing in one PDF with sheet numbers.
  {
    const QString set=dir.filePath(QStringLiteral("set.pdf"));
    const int sheets=f.window.saveDrawingSet(set);
    QVERIFY2(sheets>=8,qPrintable(QString::number(sheets)));
    QVERIFY(QFileInfo(set).size()>10000);
    QVERIFY2(f.window.statusText().contains(QStringLiteral("A-00")),qPrintable(f.window.statusText()));  // lane hfinish: the cover
    // docs/131: the tables beside the 1FL plan: fewer sheets, in the File menu too.
    QVERIFY(f.window.findChild<QAction*>(QStringLiteral("exportDrawingSetWithTablesAction")));
    const QString together=dir.filePath(QStringLiteral("set_tables.pdf"));
    const int fewer=f.window.saveDrawingSet(together,true);
    QVERIFY2(fewer>0&&fewer<sheets,qPrintable(QStringLiteral("%1 %2").arg(fewer).arg(sheets)));
    QVERIFY(QFileInfo(together).size()>10000);
    // docs/306: the plans on one sheet and the elevations and sections on another.
    QVERIFY(f.window.findChild<QAction*>(QStringLiteral("exportDrawingSetCombinedAction")));
    const QString combined=dir.filePath(QStringLiteral("set_combined.pdf"));
    const int merged=f.window.saveDrawingSet(combined,false,true);
    QVERIFY2(merged>0&&merged<sheets,qPrintable(QStringLiteral("%1 %2").arg(merged).arg(sheets)));
    QVERIFY(QFileInfo(combined).size()>10000);
  }
  // docs/115: a room's finish typed in its properties goes into the finish schedule.
  {
    f.window.setSelection({room});
    QApplication::processEvents();
    auto* floorEdit=f.window.findChild<QLineEdit*>(QStringLiteral("roomFinish_floor"));QVERIFY(floorEdit);
    auto* height=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("roomFinish_ceiling_height"));QVERIFY(height);
    const auto before=m.history().undoCount();
    floorEdit->setText(QStringLiteral("フローリング t15"));
    emit floorEdit->editingFinished();
    QTRY_VERIFY(m.document().find(room)->attributes.count("room_finish"));
    QCOMPARE(m.history().undoCount(),before+1);
    f.window.setSelection({room});
    QApplication::processEvents();
    height=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("roomFinish_ceiling_height"));QVERIFY(height);
    height->setValue(2400);
    emit height->editingFinished();
    // Lane draftfix2 (A-10, 決定 4): the 仕上げ表 has its 下地・巾木・廻り縁 columns always and writes 「未入力」 for what is not
    // given: the room's row read by the columns' names (床・天井高・床高), not by its places.
    const auto finishCell=[&](const QString& column){
      const QStringList lines=f.window.scheduleCsv(3).split(QLatin1Char('\n'));
      if(lines.size()<2) return QString();
      QString head=lines[0];
      if(head.startsWith(QChar(0xFEFF))) head.remove(0,1);
      const int at=head.trimmed().split(QLatin1Char(',')).indexOf(column);
      const QStringList cells=lines[1].trimmed().split(QLatin1Char(','));
      return at>=0&&at<cells.size()?cells[at]:QString();
    };
    QTRY_COMPARE(finishCell(QStringLiteral("天井高")),QStringLiteral("2400"));
    QCOMPARE(finishCell(QStringLiteral("床")),QStringLiteral("フローリング t15"));
    QCOMPARE(finishCell(QStringLiteral("壁")),QStringLiteral("未入力"));
    QVERIFY2(f.window.statusText().contains(QStringLiteral("仕上げ")),qPrintable(f.window.statusText()));
    // docs/321: the room's floor from the storey's FL, typed in its properties.
    f.window.setSelection({room});
    QApplication::processEvents();
    auto* floorLevel=f.window.findChild<QLineEdit*>(QStringLiteral("roomFinish_floor_offset"));QVERIFY(floorLevel);
    floorLevel->setText(QStringLiteral("-180"));
    emit floorLevel->editingFinished();
    QTRY_VERIFY(doc::roomFinishOf(*m.document().find(room)).floorOffset==std::optional<double>(-180.0));
    QTRY_COMPARE(finishCell(QStringLiteral("床高")),QStringLiteral("-180"));  // docs/322: in the finish schedule
    QCOMPARE(finishCell(QStringLiteral("天井高")),QStringLiteral("2400"));
    // docs/325: the room's use (code and name in one field), and back to the main use when emptied.
    f.window.setSelection({room});
    QApplication::processEvents();
    auto* useClass=f.window.findChild<QLineEdit*>(QStringLiteral("roomFinish_use_class"));QVERIFY(useClass);
    useClass->setText(QStringLiteral("08440　物品販売業を営む店舗"));
    emit useClass->editingFinished();
    QTRY_VERIFY(doc::roomFinishOf(*m.document().find(room)).useCode=="08440");
    QCOMPARE(QString::fromStdString(doc::roomFinishOf(*m.document().find(room)).useName),QStringLiteral("物品販売業を営む店舗"));
    f.window.setSelection({room});
    QApplication::processEvents();
    useClass=f.window.findChild<QLineEdit*>(QStringLiteral("roomFinish_use_class"));QVERIFY(useClass);
    useClass->setText(QString());
    emit useClass->editingFinished();
    QTRY_VERIFY(doc::roomFinishOf(*m.document().find(room)).useCode.empty());
    // docs/162: the room as a garage: left out of the floor area for the ratio up to 1/5 of the total.
    f.window.setSelection({room});
    QApplication::processEvents();
    auto* part=f.window.findChild<QComboBox*>(QStringLiteral("roomRatioPart"));QVERIFY(part);
    QCOMPARE(part->currentIndex(),0);
    QCOMPARE(part->count(),10);  // docs/166: the basements of dwellings too
    const auto steps=m.history().undoCount();
    part->setCurrentIndex(part->findData(QStringLiteral("garage")));
    emit part->activated(part->currentIndex());
    QTRY_VERIFY(doc::roomFinishOf(*m.document().find(room)).ratioPart=="garage");
    QCOMPARE(m.history().undoCount(),steps+1);
    const doc::AreaTable marked=doc::areaTable(m.document());
    QVERIFY(marked.ratioKnown);
    QVERIFY2(std::abs(marked.ratioTotal-(marked.legalTotal-marked.legalTotal/5))<1.0,qPrintable(QString::number(marked.ratioTotal)));
    f.window.setSelection({room});
    QApplication::processEvents();
    part=f.window.findChild<QComboBox*>(QStringLiteral("roomRatioPart"));QVERIFY(part);
    QCOMPARE(part->currentData().toString(),QStringLiteral("garage"));
    QVERIFY(m.undo());
    QVERIFY(doc::roomFinishOf(*m.document().find(room)).ratioPart.empty());
  }
  // docs/204: the room's kind for daylight and its ventilation chosen in its properties.
  {
    f.window.setSelection({room});
    QApplication::processEvents();
    auto* kind=f.window.findChild<QComboBox*>(QStringLiteral("roomDaylightKind"));QVERIFY(kind);
    auto* vent=f.window.findChild<QComboBox*>(QStringLiteral("roomVentilation"));QVERIFY(vent);
    QCOMPARE(kind->currentIndex(),0);
    const auto steps=m.history().undoCount();
    kind->setCurrentIndex(kind->findData(QStringLiteral("dwelling")));
    emit kind->activated(kind->currentIndex());
    QTRY_VERIFY(m.document().find(room)->attributes.count("room_daylight"));
    QCOMPARE(m.history().undoCount(),steps+1);
    QVERIFY2(f.window.statusText().contains(QStringLiteral("居室の区分")),qPrintable(f.window.statusText()));
    f.window.setSelection({room});
    QApplication::processEvents();
    vent=f.window.findChild<QComboBox*>(QStringLiteral("roomVentilation"));QVERIFY(vent);
    QCOMPARE(f.window.findChild<QComboBox*>(QStringLiteral("roomDaylightKind"))->currentData().toString(),QStringLiteral("dwelling"));
    vent->setCurrentIndex(vent->findData(QStringLiteral("equipment")));
    emit vent->activated(vent->currentIndex());
    QTRY_VERIFY(m.document().find(room)->attributes.at("room_daylight").find("equipment")!=std::string::npos);
    // docs/213: the ventilation unit's name and its airflow; the kind and ventilation stay.
    f.window.setSelection({room});
    QApplication::processEvents();
    QVERIFY(f.window.findChild<QComboBox*>(QStringLiteral("roomJoinedWith")));
    auto* unit=f.window.findChild<QLineEdit*>(QStringLiteral("roomFanUnit"));QVERIFY(unit);
    unit->setText(QStringLiteral("第3種換気 1"));
    emit unit->editingFinished();
    QTRY_VERIFY(m.document().find(room)->attributes.at("room_daylight").find("第3種換気 1")!=std::string::npos);
    f.window.setSelection({room});
    QApplication::processEvents();
    auto* fan=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("roomFanAirflow"));QVERIFY(fan);
    QCOMPARE(fan->text(),fan->specialValueText());
    const auto fanSteps=m.history().undoCount();
    fan->setValue(60.0);
    emit fan->editingFinished();
    QTRY_VERIFY(m.document().find(room)->attributes.at("room_daylight").find("\"fan_m3h\":60")!=std::string::npos);
    QCOMPARE(m.history().undoCount(),fanSteps+1);
    const std::string stored=m.document().find(room)->attributes.at("room_daylight");
    QVERIFY2(stored.find("equipment")!=std::string::npos&&stored.find("第3種換気 1")!=std::string::npos,stored.c_str());
  }
  // docs/109: a mark and a product number typed in the wall's properties.
  f.window.setSelection({south});
  QApplication::processEvents();
  auto* mark=f.window.findChild<QLineEdit*>(QStringLiteral("openingMark1"));QVERIFY(mark);
  auto* product=f.window.findChild<QLineEdit*>(QStringLiteral("openingProduct1"));QVERIFY(product);
  QVERIFY2(mark->text().isEmpty()&&mark->placeholderText().contains(QStringLiteral("AW1")),qPrintable(mark->placeholderText()));
  const auto before=m.history().undoCount();
  mark->setText(QStringLiteral("AW-1"));
  product->setText(QStringLiteral("APW330"));
  emit mark->editingFinished();
  QTRY_VERIFY(m.document().find(south)->attributes.count("opening_marks"));
  QCOMPARE(m.history().undoCount(),before+1);
  QVERIFY2(f.window.statusText().contains(QStringLiteral("符号・品番を決めました")),qPrintable(f.window.statusText()));
  const QString csv=f.window.scheduleCsv(0);
  QVERIFY2(csv.contains(QStringLiteral("AW-1,窓,引違い,1600,1200,1,900,APW330,,手で決めた符号")),qPrintable(csv));
  QVERIFY(csv.contains(QStringLiteral("AW1,窓,引違い,1600,1200,1,900,,")));  // the other one keeps the worked-out mark
  f.vp->setPlanCut(1100.0);
  QApplication::processEvents();
  {const auto& tags=f.vp->openingTagTexts();QVERIFY(std::count(tags.begin(),tags.end(),QStringLiteral("AW-1"))==1);}
  // Shown again: what was typed; emptied: worked out again.
  f.window.setSelection({});QApplication::processEvents();
  f.window.setSelection({south});QApplication::processEvents();
  mark=f.window.findChild<QLineEdit*>(QStringLiteral("openingMark1"));QVERIFY(mark);
  product=f.window.findChild<QLineEdit*>(QStringLiteral("openingProduct1"));QVERIFY(product);
  QCOMPARE(mark->text(),QStringLiteral("AW-1"));
  QCOMPARE(product->text(),QStringLiteral("APW330"));
  mark->clear();product->clear();
  emit product->editingFinished();
  QTRY_VERIFY(!m.document().find(south)->attributes.count("opening_marks"));
  QVERIFY(f.window.scheduleCsv(0).contains(QStringLiteral("AW1,窓,引違い,1600,1200,2,900")));
  QVERIFY(m.undo());
  QVERIFY(m.document().find(south)->attributes.count("opening_marks"));
  // docs/204: the first south window's daylight factor, its basis and its area open for ventilation.
  {
    f.window.setSelection({});QApplication::processEvents();
    f.window.setSelection({south});QApplication::processEvents();
    auto* factor=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("openingDaylightFactor1"));QVERIFY(factor);
    auto* basis=f.window.findChild<QLineEdit*>(QStringLiteral("openingDaylightBasis1"));QVERIFY(basis);
    auto* vent=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("openingVentilation1"));QVERIFY(vent);
    QCOMPARE(factor->text(),factor->specialValueText());  // not given yet
    const auto steps=m.history().undoCount();
    factor->setValue(1.5);
    basis->setText(QStringLiteral("架空：D/H から"));
    vent->setValue(0.9);
    emit vent->editingFinished();
    QTRY_VERIFY(m.document().find(south)->attributes.count("opening_daylight"));
    QCOMPARE(m.history().undoCount(),steps+1);
    const doc::OpeningSchedule rows=doc::openingSchedule(m.document());
    const auto first=std::find_if(rows.rows.begin(),rows.rows.end(),[&](const doc::OpeningRow& r){return r.host==south&&r.index==1;});
    QVERIFY(first!=rows.rows.end());
    QCOMPARE(first->daylightFactor,1.5);
    QCOMPARE(first->daylightBasis,std::string("架空：D/H から"));
    QCOMPARE(first->ventilationM2,0.9);
    QVERIFY(m.undo());
    QVERIFY(!m.document().find(south)->attributes.count("opening_daylight"));
  }
  // docs/213: a veranda outside the first south window.
  {
    f.window.setSelection({});QApplication::processEvents();
    f.window.setSelection({south});QApplication::processEvents();
    auto* veranda=f.window.findChild<QCheckBox*>(QStringLiteral("openingVeranda1"));QVERIFY(veranda);
    QVERIFY(!veranda->isChecked());
    veranda->click();
    QTRY_VERIFY(m.document().find(south)->attributes.count("opening_daylight"));
    const doc::OpeningSchedule rows=doc::openingSchedule(m.document());
    const auto first=std::find_if(rows.rows.begin(),rows.rows.end(),[&](const doc::OpeningRow& r){return r.host==south&&r.index==1;});
    QVERIFY(first!=rows.rows.end()&&first->veranda);
    QVERIFY2(f.window.statusText().contains(QStringLiteral("縁側")),qPrintable(f.window.statusText()));
    QVERIFY(m.undo());
  }
  // docs/133: both south windows AW-1; the first made smaller by hand; picked by its hole, the
  // button makes the other one like it.
  QVERIFY(m.setOpeningMarks(south,{},"AW-1","P-1"));
  QVERIFY(m.setOpeningSize(south,{1},1400.0,1000.0));
  f.window.setSelection({});
  f.vp->syncNow();
  {
    std::vector<ElementRef> hole;
    for(const ElementRef& el:f.vp->allElements(south)){
      if(el.type!=TopAbs_FACE)continue;
      const TopoDS_Shape shape=f.vp->elementShape(el);
      if(!shape.IsNull()&&m.openingOfFace(south,TopoDS::Face(shape))==std::optional<std::size_t>(1)){hole={el};break;}
    }
    QCOMPARE(hole.size(),std::size_t(1));
    f.window.setElementSelection(hole);
  }
  QCOMPARE(f.window.selectedOpening(),std::size_t(1));
  QApplication::processEvents();
  auto* match=f.window.findChild<QToolButton*>(QStringLiteral("openingMatchType"));
  QVERIFY(match);
  QVERIFY2(match->text().contains(QStringLiteral("AW-1"))&&match->text().contains(QStringLiteral("1 個")),qPrintable(match->text()));
  const auto steps=m.history().undoCount();
  match->click();
  QTRY_COMPARE(m.history().undoCount(),steps+1);
  const auto matched=m.openings(south);
  QVERIFY(matched);
  for(const auto& o:*matched){
    QVERIFY(std::abs(o.width-1400)<1e-6);
    QVERIFY(std::abs(o.height-1000)<1e-6);
  }
  QVERIFY2(f.window.statusText().contains(QStringLiteral("1 個")),qPrintable(f.window.statusText()));
  // docs/134: two slabs; a type name typed in the properties; the other made like the first.
  {
    const std::string lower=call("create_slab",{{"outline",{{0,0},{8000,0},{8000,6000},{0,6000}}},{"top",0},{"thickness",150}})["id"];
    const std::string upper=call("create_slab",{{"outline",{{0,0},{8000,0},{8000,6000},{0,6000}}},{"top",3000},{"thickness",200}})["id"];
    QVERIFY(!lower.empty()&&!upper.empty());
    QVERIFY(m.setTypeName({upper},"F1"));
    f.window.setSelection({lower});
    QApplication::processEvents();
    auto* name=f.window.findChild<QLineEdit*>(QStringLiteral("typeName"));
    QVERIFY(name);
    QVERIFY(!f.window.findChild<QToolButton*>(QStringLiteral("typeMatch")));  // no name yet: nothing to match
    name->setText(QStringLiteral("F1"));
    emit name->editingFinished();
    QTRY_VERIFY(m.document().find(lower)->attributes.count("type_name"));
    QApplication::processEvents();
    QTRY_VERIFY(f.window.findChild<QToolButton*>(QStringLiteral("typeMatch")));
    auto* match=f.window.findChild<QToolButton*>(QStringLiteral("typeMatch"));
    QVERIFY2(match->text().contains(QStringLiteral("F1")),qPrintable(match->text()));
    const auto before=m.history().undoCount();
    match->click();
    QTRY_COMPARE(m.history().undoCount(),before+1);
    const Bnd_Box b=geom::exactBounds(m.document().worldShape(*m.document().find(upper)));
    QVERIFY(std::abs(b.CornerMax().Z()-3000)<1e-6);
    QVERIFY(std::abs(b.CornerMin().Z()-2850)<1e-6);  // 150 thick like the lower one, its top kept
    // docs/149: registered from the lower one; a third slab named F1 takes 150.
    f.window.setSelection({lower});
    QApplication::processEvents();
    QTRY_VERIFY(f.window.findChild<QToolButton*>(QStringLiteral("typeRegister")));
    auto* reg=f.window.findChild<QToolButton*>(QStringLiteral("typeRegister"));
    QVERIFY2(reg->text().contains(QStringLiteral("登録する")),qPrintable(reg->text()));
    const auto steps2=m.history().undoCount();
    reg->click();
    QTRY_COMPARE(m.history().undoCount(),steps2+1);
    QCOMPARE(m.elementTypes().size(),std::size_t(1));
    QApplication::processEvents();
    QTRY_VERIFY(f.window.findChild<QToolButton*>(QStringLiteral("typeRegister")));
    QVERIFY2(f.window.findChild<QToolButton*>(QStringLiteral("typeRegister"))->text().contains(QStringLiteral("登録を")),
             qPrintable(f.window.findChild<QToolButton*>(QStringLiteral("typeRegister"))->text()));
    const std::string third=call("create_slab",{{"outline",{{0,0},{8000,0},{8000,6000},{0,6000}}},{"top",6000},{"thickness",300}})["id"];
    f.window.setSelection({third});
    QApplication::processEvents();
    auto* name3=f.window.findChild<QLineEdit*>(QStringLiteral("typeName"));
    QVERIFY(name3&&name3->completer());  // the registered names offered
    name3->setText(QStringLiteral("F1"));
    emit name3->editingFinished();
    QTRY_VERIFY(m.document().find(third)->attributes.count("type_name"));
    const Bnd_Box c=geom::exactBounds(m.document().worldShape(*m.document().find(third)));
    QVERIFY(std::abs(c.CornerMin().Z()-5850)<1e-6);
  }
  // docs/163: a balcony from the wall's properties; its sizes and how it counts in its own.
  {
    f.window.clearLastError();
    f.window.setSelection({south});
    QApplication::processEvents();
    auto* add=f.window.findChild<QPushButton*>(QStringLiteral("wallAddBalcony"));QVERIFY(add);
    const auto before=m.history().undoCount();
    add->click();
    auto balcony=[&]{
      for(const doc::Object& o:m.document().objects())
        if(o.attributes.count("kind")&&o.attributes.at("kind")=="balcony")return o.id;
      return doc::ObjectId();
    };
    QTRY_VERIFY(!balcony().empty());
    QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
    QCOMPARE(m.history().undoCount(),before+1);
    QTRY_VERIFY(f.window.selection().size()==1&&f.window.selection().front()==balcony());
    QApplication::processEvents();
    auto* title=f.window.findChild<QLabel*>(QStringLiteral("partTitle"));QVERIFY(title);
    QVERIFY2(title->text().contains(QStringLiteral("バルコニー")),qPrintable(title->text()));
    auto* depth=f.window.findChild<QDoubleSpinBox*>(QStringLiteral("balconySize_depth"));QVERIFY(depth);
    QVERIFY(std::abs(depth->value()-910)<1e-9);
    depth->setValue(1500);
    emit depth->editingFinished();
    QTRY_VERIFY(m.balconySpec(balcony())&&std::abs(m.balconySpec(balcony())->depth-1500)<1e-9);
    QCOMPARE(m.history().undoCount(),before+2);
    QTRY_VERIFY(f.window.selection().size()==1&&f.window.selection().front()==balcony());
    QApplication::processEvents();
    auto* how=f.window.findChild<QComboBox*>(QStringLiteral("balcony_floor_area"));QVERIFY(how);
    QCOMPARE(how->currentIndex(),0);
    how->setCurrentIndex(how->findData(QStringLiteral("count")));
    emit how->activated(how->currentIndex());
    QTRY_VERIFY(m.balconySpec(balcony())&&m.balconySpec(balcony())->floorArea=="count");
    QCOMPARE(doc::areaTable(m.document()).balconiesCounted,1);
    auto* rail=f.window.findChild<QComboBox*>(QStringLiteral("balcony_rail"));QVERIFY(rail);
    QVERIFY(f.window.findChild<QComboBox*>(QStringLiteral("balcony_side")));
    QVERIFY(f.window.findChild<QComboBox*>(QStringLiteral("balcony_posts")));  // docs/167
    QVERIFY(m.undo());QVERIFY(m.undo());QVERIFY(m.undo());
    QVERIFY(balcony().empty());
  }
}

// docs/120 (N-09): in 3D one storey only; the model is not changed.
void GuiPhase1::oneStoreyShownIn3d() {
  Fixture f;QVERIFY(f.setUp());auto& m=f.window.modeler();
  QVERIFY(m.setLevels({{"","1FL",0},{"","2FL",2800}}));
  const auto down=m.createWalls({gp_Pnt(0,0,0),gp_Pnt(4000,0,0)},120,2800);QVERIFY(down);
  const auto slab=m.createSlab({gp_Pnt(0,0,0),gp_Pnt(4000,0,0),gp_Pnt(4000,3000,0),gp_Pnt(0,3000,0)},2800,200);QVERIFY(slab);
  std::vector<gp_Pnt> up={gp_Pnt(0,0,2800),gp_Pnt(4000,0,2800)};
  const auto upper=m.createWalls(up,120,2600);QVERIFY(upper);
  f.vp->syncNow();
  auto shown=[&](const doc::ObjectId& id){f.vp->syncNow();return f.vp->isDisplayed(id);};
  QVERIFY(shown(down->front())&&shown(*slab)&&shown(upper->front()));
  auto* button=f.window.findChild<QToolButton*>(QStringLiteral("architecturePlanLevel"));QVERIFY(button);
  emit button->menu()->aboutToShow();
  auto* first=f.window.findChild<QAction*>(QStringLiteral("architectureShowStorey_")+QString::fromStdString(m.levels().front().id));QVERIFY(first);
  auto* all=f.window.findChild<QAction*>(QStringLiteral("architectureShowAllStoreys"));QVERIFY(all);
  QVERIFY(!all->isEnabled());
  first->trigger();
  QVERIFY(shown(down->front()));
  QVERIFY(!shown(*slab));          // the floor above starts 200 under 2FL
  QVERIFY(!shown(upper->front()));
  QVERIFY(f.window.statusText().contains(QStringLiteral("1FL")));
  QCOMPARE(m.document().objects().size(),std::size_t(3));  // nothing changed
  QVERIFY(all->isEnabled());  // the local AI can activate actions without closing the menu
  auto* second=f.window.findChild<QAction*>(QStringLiteral("architectureShowStorey_")+QString::fromStdString(m.levels().back().id));QVERIFY(second);
  second->trigger();
  QVERIFY(!shown(down->front()));
  QVERIFY(shown(*slab)&&shown(upper->front()));
  all->trigger();
  QVERIFY(!all->isEnabled());
  QVERIFY(shown(down->front())&&shown(*slab)&&shown(upper->front()));
  // docs/121: 1FL copied to 2FL from the same menu: refused while 2FL has walls, then made.
  auto copyUp=[&]{
    emit button->menu()->aboutToShow();
    auto* action=f.window.findChild<QAction*>(QStringLiteral("architectureCopyStorey_")+QString::fromStdString(m.levels().front().id));
    QVERIFY(action);action->trigger();
  };
  copyUp();
  QVERIFY(!f.window.lastError().isEmpty());
  f.window.clearLastError();
  QVERIFY(m.remove({upper->front()}));
  const auto before=m.history().undoCount();
  copyUp();
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QCOMPARE(m.history().undoCount(),before+1);
  QVERIFY2(f.window.statusText().contains(QStringLiteral("へ写しました（壁 1")),qPrintable(f.window.statusText()));
}

void GuiPhase1::ifcExportWritesTheBuildingAndSaysWhatItLeftOut() {
  Fixture f;QVERIFY(f.setUp(3000,2000));auto& m=f.window.modeler();
  const auto walls=m.createWalls({gp_Pnt(0,0,0),gp_Pnt(6000,0,0),gp_Pnt(6000,4000,0),gp_Pnt(0,4000,0),gp_Pnt(0,0,0)},200,3000,0);
  QVERIFY2(walls,walls?"":walls.error().c_str());
  QVERIFY(m.placeOpenings(walls->at(0),gp_Dir(0,-1,0),1,1600,1200,900,std::nullopt,R"({"type":"sliding_double"})"));
  QVERIFY(m.createRoom(gp_Pnt(3000,2000,0),"LDK"));
  QTemporaryDir dir;QVERIFY(dir.isValid());
  const QString path=dir.filePath(QStringLiteral("家.ifc"));
  f.window.exportIfcFile(path);
  QVERIFY2(f.window.lastError().isEmpty(),qPrintable(f.window.lastError()));
  QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));
  const QByteArray text=file.readAll();
  QVERIFY(text.startsWith("ISO-10303-21;"));
  QVERIFY(text.contains("FILE_SCHEMA(('IFC4'));"));
  QVERIFY(text.contains("IFCWALL(")&&text.contains("IFCOPENINGELEMENT(")&&text.contains("IFCWINDOW(")&&text.contains("IFCSPACE("));
  QVERIFY(text.trimmed().endsWith("END-ISO-10303-21;"));
  QVERIFY2(f.window.lastIfcSummary().contains(QStringLiteral("壁 4"))&&f.window.lastIfcSummary().contains(QStringLiteral("窓 1"))&&
           f.window.lastIfcSummary().contains(QStringLiteral("室 1")),qPrintable(f.window.lastIfcSummary()));
  // No levels in this model: said (in Japanese), not silently assumed.
  QVERIFY2(f.window.lastIfcNotes().join(QLatin1Char('|')).contains(QStringLiteral("レベルが無い")),
           qPrintable(f.window.lastIfcNotes().join(QLatin1Char('|'))));
  // Nothing to export: an error, no file.
  QVERIFY(m.undo());QVERIFY(m.undo());QVERIFY(m.undo());
  const QString empty=dir.filePath(QStringLiteral("empty.ifc"));
  f.window.exportIfcFile(empty);
  QVERIFY(!f.window.lastError().isEmpty());
  QVERIFY(!QFile::exists(empty));
}
