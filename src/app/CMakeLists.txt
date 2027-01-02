find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Network PrintSupport)

set(CMAKE_AUTOMOC ON)

# UI code as a library so the GUI tests can drive the real main window.
add_library(sbr_ui STATIC
  MainWindow.cpp MainWindow.h
  WindowFit.cpp WindowFit.h  # lane persona1b (U-01・U-02)
  RightColumn.cpp RightColumn.h FoldSection.cpp FoldSection.h CheckTable.cpp CheckTable.h DialogButtons.cpp DialogButtons.h  # lane uilayout1 (案 1・2)
  InputLinks.cpp InputLinks.h  # docs/lanes/uxreview2.md
  ViewText.cpp ViewText.h  # lane base522
  ElidedLabel.h ProposalWords.h  # docs/lanes/uxreview1.md
  FieldEscape.cpp FieldEscape.h  # lane panelfix1
  NumberFields.cpp NumberFields.h  # lane persona1b (G-06・G-08・G-13)
  SiteInputDialogs.cpp SiteInputDialogs.h  # lane persona1b (F-06・F-08)
  SourceMemory.cpp SourceMemory.h  # lane trialwalk2
  FireCompartmentReview.cpp
  VicinityMapFetcher.cpp VicinityMapFetcher.h VicinityAsk.cpp
  VicinityMapPreview.cpp VicinityMapPreview.h  # A6-4 (docs/lanes/intake.md)
  UiDriver.cpp UiDriver.h
  StatusBarStyle.cpp StatusBarStyle.h  # C9-1 (docs/lanes/ux4.md)
  DisplayCommand.cpp  # lane mcpgap1
  StatusGuide.cpp StatusGuide.h  # lane uifix3: 「もっと」「くわしく」
  MeaningColors.cpp MeaningColors.h  # lane uifix3 (docs/lanes/uifix3.md)
  WorkGridUi.cpp WorkGridUi.h  # C9-1 (docs/lanes/ux4.md)
  SnapUi.cpp SnapUi.h  # lane snaps (docs/lanes/snaps.md)
  WorkAxisTool.cpp WorkAxisTool.h  # C9-1 (docs/lanes/ux4.md)
  FenceTool.cpp FenceTool.h  # lane smallfix6
  ExteriorTool.cpp ExteriorTool.h  # lane exterior3
  FollowGhost.cpp FollowGhost.h  # lane perf6 (docs/lanes/perf6.md)
  PileTool.cpp PileTool.h PilePanel.cpp  # lane pile3 (docs/lanes/pile3.md)
  IntersectMenu.cpp  # lane intersect (docs/lanes/intersect.md)
  TimberFrameDialog.cpp
  RoofFramingEditor.cpp  # lane nobori1
  StructureInputsDialog.cpp
  MemberCheckDialog.cpp  # docs/lanes/member1.md
  BeamDetailTab.cpp  # docs/lanes/structurecalc.md
  WindBeamTab.cpp  # docs/lanes/structurecalc.md
  GroundStressDialog.cpp
  JointCheckDialog.cpp  # docs/lanes/structurecalc.md
  SillCheckDialog.cpp  # docs/lanes/structurecalc.md
  PostCheckDialog.cpp  # docs/lanes/structurecalc.md
  EaveCheckDialog.cpp  # docs/lanes/structurecalc.md
  StructuralChecksDialog.cpp  # docs/lanes/structurecalc.md
  TableColumns.cpp TableColumns.h  # docs/lanes/uifix.md
  BasementDialog.cpp
  HeightTwoDialogs.cpp  # docs/lanes/height2.md
  FoundationDialog.cpp
  SiteDrainageDialog.cpp
  SiteFenceDialog.cpp
  ExteriorWorksDialog.cpp
  SiteMarkersDialog.cpp
  SitePassageDialog.cpp
  MepDialog.cpp  # docs/lanes/mep1.md
  PipeRunTool.cpp  # docs/lanes/mep1.md 段 2
  LightTool.cpp LightTool.h LightPanel.cpp  # docs/lanes/light1.md
  CircuitPanel.cpp JoinerySpecDialog.cpp JoinerySpecDialog.h  # docs/lanes/refcompare5.md
  DetailInputsDialog.cpp DetailInputsDialog.h  # docs/lanes/partdetail2.md
  VentilationCalcDialog.cpp
  EnvelopeInputDialog.cpp  # docs/lanes/energy1.md
  EnergyDocumentDialog.cpp  # docs/lanes/energy3.md
  EnergyWebDialog.cpp EnergyWebClient.cpp EnergyWebClient.h  # docs/lanes/energy4.md
  EnergyHouseDialog.cpp  # docs/lanes/energy5.md
  DrawingPenDialog.cpp  # A6-2 (docs/lanes/drawsmall.md)
  SheetScaleDialog.cpp  # lane hfinish (docs/406 その 11 の 1)
  DrawingChoicesUi.cpp  # lane layout (docs/406 その 14 の 3)
  SiteOrdinanceDialog.cpp  # docs/lanes/region2.md
  PermitChangesDialog.cpp  # lane change1: 確認済の図書と変更（軽微な変更）
  DistrictPlanDialog.cpp  # lane district
  SashDialog.cpp  # docs/lanes/sash.md
  SpecInputsDialog.cpp  # docs/lanes/interior1.md
  StructuralRouteDialog.cpp  # docs/lanes/structurecalc.md
  FinishMaterialsDialog.cpp SheetTable.cpp SheetTable.h  # docs/lanes/finishspec1.md
  SpecClausesPage.cpp SpecClausesPage.h WoodJointsPage.cpp WoodJointsPage.h BeamHolesPage.cpp BeamHolesPage.h
  StandardSpecsDialog.cpp  # docs/lanes/stdspec1.md
  WoodJointPlacesDialog.cpp  # docs/lanes/jointsize1.md
  DetailDrawingsDialog.cpp  # A6-6 (docs/lanes/kanabakari.md)
  EarthFloorDialog.cpp  # docs/lanes/doma.md
  FoundationPressureDialog.cpp  # docs/lanes/structurecalc.md
  FoundationBeamDialog.cpp  # docs/lanes/structurecalc.md
  LoweredFloorDialog.cpp  # docs/lanes/refbuild3.md
  PorchDialog.cpp  # docs/lanes/porch.md
  BayWindowDialog.cpp  # docs/lanes/baywindow.md
  FurnishingTool.cpp  # docs/lanes/furniture1.md
  RoofPartsDialog.cpp  # docs/lanes/roofparts1.md
  RoofMembersUi.cpp  # docs/lanes/roofmat1.md
  RebarLoftDialogs.cpp  # docs/lanes/rebarloft.md
  FoundationSupportsDialog.cpp FoundationSupportsDialog.h
  SeismicLoadDialog.cpp SeismicLoadDialog.h  # docs/lanes/seismic1.md
  FrameCheckPanel.cpp FrameCheckPanel.h
  StructureDiagnosticsPanel.cpp StructureDiagnosticsPanel.h
  MemberResultsView.cpp MemberResultsView.h  # docs/lanes/structurecalc.md
  StructuralDoors.cpp StructuralDoors.h  # docs/lanes/structurecalc.md
  OverlayPanel.cpp OverlayPanel.h  # lane visual1
  TakeOffDialog.cpp TakeOffDialog.h
  WallQuantityDialog.cpp WallQuantityDialog.h
  WallLineDialog.cpp WallLineDialog.h  # docs/lanes/structurecalc.md
  WindLoadDialog.cpp  # docs/lanes/wind1.md
  FloorDiaphragmDialog.cpp FloorDiaphragmDialog.h  # docs/lanes/structurecalc.md
  WallBaysDialog.cpp WallBaysDialog.h
  BearingWallUi.cpp  # docs/lanes/bearingwall.md (M-5)
  WallFrameUi.cpp  # docs/lanes/wallframe.md (M-6)
  LayoutStoreyUi.cpp  # docs/lanes/layout1.md
  StructureFixesUi.cpp  # docs/lanes/fix1.md
  SiteFitFixUi.cpp  # docs/lanes/sitefix1b.md
  ShowThingsUi.cpp  # docs/lanes/uxwalk3.md
  RowPlaces.cpp RowPlaces.h  # docs/lanes/uiwin5.md
  PanelFrameRows.cpp  # docs/lanes/gui2.md (docs/453 §2.3)
  DwgConverter.cpp DwgConverter.h
  FittingExtrasRow.cpp FittingExtrasRow.h  # docs/lanes/fittings1.md
  PropertiesPanel.cpp PropertiesPanel.h
  MaterialsPanel.cpp MaterialsPanel.h
  MaterialEditor.cpp MaterialEditor.h
  Tools.cpp Tools.h
  OpeningGrips.cpp OpeningGrips.h  # lane gui3 (docs/lanes/gui3.md)
  OpeningFollowUi.cpp OpeningFollowUi.h  # lane guide2
  WallDrag.cpp WallDrag.h  # docs/lanes/uiwin1.md
  StepNames.cpp StepNames.h  # lane gui3
  ListNames.cpp ListNames.h  # lane guifix4 (docs/lanes/guifix4.md)
  TrimTools.cpp TrimTools.h  # lane trimedit (docs/lanes/trimedit.md)
  MirrorTools.cpp MirrorTools.h  # lane mirror (docs/lanes/mirror.md)
  StretchTools.cpp StretchTools.h  # lane stretch (docs/lanes/stretch.md)
  SelectionUi.cpp SelectionUi.h InterferenceDialog.cpp InterferenceDialog.h  # lane smalltools (docs/lanes/smalltools.md)
  Viewport.cpp Viewport.h
  WheelZoom.cpp WheelZoom.h
  Cursors.cpp Cursors.h Branding.h
  ToolPalette.cpp ToolPalette.h
  PanelDock.cpp PanelDock.h
  AiBridge.cpp AiBridge.h
  McpHttpServer.cpp McpHttpServer.h
  Messages.cpp Messages.h
  ProgressDialog.cpp ProgressDialog.h
  DrawingExport.cpp DrawingExport.h LeftJobs.h
  DrawingSetWait.cpp DrawingSetWait.h  # lane uifuzz1
  WorkAside.cpp WorkAside.h  # lane guispeed2
  WorkedAhead.cpp WorkedAhead.h WindowsAhead.cpp WindowsAhead.h  # lane guispeed1
  SheetLayoutDialog.cpp SheetLayoutDialog.h  # lane f6 (docs/428 F6)
  DrawingSetMenu.cpp  # lane drawhub (docs/lanes/drawhub.md)
  PermitWorkflowPanel.cpp PermitWorkflowPanel.h
  PermitForms.cpp PermitForms.h PermitApplicationArea.h
  PermitSubmission.cpp PermitSubmission.h
  CrashLog.cpp CrashLog.h
  HelpWindow.cpp HelpWindow.h
  SunDialog.cpp SunDialog.h
  UndoStep.h KeptAnswers.cpp KeptAnswers.h ScreenInputs.cpp ScreenInputs.h  # lane mcpaudit2
)
target_include_directories(sbr_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
                          PRIVATE ${PROJECT_SOURCE_DIR}/assets/materials/builtin/integration)
target_link_libraries(sbr_ui PUBLIC sbr::core Qt6::Widgets Qt6::Network Qt6::PrintSupport TKService TKV3d TKOpenGl
                             PRIVATE nlohmann_json::nlohmann_json)
# The help topics (ヘルプ > 操作方法), embedded; with a static library Qt
# links the resources into every program using it.
file(GLOB SBR_HELP_FILES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS help/*.md)
qt_add_resources(sbr_ui "help" PREFIX "/help" BASE help FILES ${SBR_HELP_FILES})
set(SBR_PERMIT_FORMS ${PROJECT_SOURCE_DIR}/assets/permit_forms)
qt_add_resources(sbr_ui "permit_forms" PREFIX "/permit_forms" BASE ${SBR_PERMIT_FORMS}
  FILES ${SBR_PERMIT_FORMS}/second.sbrform ${SBR_PERMIT_FORMS}/third.sbrform ${SBR_PERMIT_FORMS}/agreement.sbrform)

# The logo (assets/branding): window icon and About box as Qt resources;
# on Windows also the executable's own icon and version information.
set(SBR_APP_RESOURCES branding.qrc)
# The pictures of the ready-made materials (assets/materials/builtin), in the
# executable: added materials embed them in the document from there.
list(APPEND SBR_APP_RESOURCES ${PROJECT_SOURCE_DIR}/assets/materials/builtin/integration/materials.qrc)
if(WIN32)
  set(SBR_ICON_FILE "${PROJECT_SOURCE_DIR}/assets/branding/05-windows/sketchbrep-compact.ico")
  file(TO_NATIVE_PATH "${SBR_ICON_FILE}" SBR_ICON_FILE)
  string(REPLACE "\\" "\\\\" SBR_ICON_FILE "${SBR_ICON_FILE}")
  configure_file(sketchbrep.rc.in ${CMAKE_CURRENT_BINARY_DIR}/sketchbrep.rc @ONLY)
  list(APPEND SBR_APP_RESOURCES ${CMAKE_CURRENT_BINARY_DIR}/sketchbrep.rc)
endif()
add_executable(SketchBRep WIN32 main.cpp ${SBR_APP_RESOURCES})
set_target_properties(SketchBRep PROPERTIES AUTORCC ON)
target_compile_definitions(SketchBRep PRIVATE SBR_VERSION="${PROJECT_VERSION}")
target_link_libraries(SketchBRep PRIVATE sbr_ui)
