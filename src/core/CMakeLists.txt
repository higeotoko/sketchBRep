add_library(sbr_core STATIC
  src/Units.cpp
  src/Profile.cpp
  src/Section.cpp
  src/ConstructionGuide.cpp
  src/ConstructionFrame.cpp
  src/ConstructionRoofFit.cpp
  src/ConstructionRoofParts.cpp src/RoofMembers.cpp
  src/ConstructionSlopedBeams.cpp
  src/ConstructionFoundation.cpp
  src/FoundationSupports.cpp
  src/Loads.cpp
  src/UndrawnWalls.cpp  # docs/lanes/gable2.md
  src/SeismicLoad.cpp  # docs/lanes/seismic1.md
  src/WindLoad.cpp  # docs/lanes/wind1.md
  src/FoundationPressure.cpp src/FoundationPressureLanes.cpp  # docs/lanes/structurecalc.md
  src/FoundationBeam.cpp src/FoundationBeamStatics.cpp  # docs/lanes/structurecalc.md
  src/BeamCheck.cpp
  src/WallLineCheck.cpp
  src/MemberCheck.cpp  # docs/lanes/member1.md
  src/JointCheck.cpp  # docs/lanes/structurecalc.md
  src/FloorDiaphragm.cpp  # docs/lanes/structurecalc.md
  src/SillCheck.cpp  # docs/lanes/structurecalc.md
  src/PostAxial.cpp src/PostCheck.cpp  # docs/lanes/structurecalc.md
  src/EaveCheck.cpp  # docs/lanes/structurecalc.md
  src/BeamDetailCheck.cpp  # docs/lanes/structurecalc.md
  src/WindBeamCheck.cpp  # docs/lanes/structurecalc.md
  src/ConstructionCheck.cpp
  src/CheckMemo.cpp  # lane bwspeed (docs/lanes/bwspeed.md)
  src/WallShapes.cpp  # lane perf6 (docs/lanes/perf6.md)
  src/ConstructionDiagnostics.cpp
  src/FrameBraces.cpp
  src/ConvexOverlap.cpp  # docs/lanes/frame238b.md
  src/FlatSolid.cpp  # docs/lanes/calcspeed1.md
  src/FrameJoints.cpp  # lane frame238 (B)
  src/BearingWall.cpp  # lane bearingwall (M-5)
  src/WallFrame.cpp  # lane wallframe (M-6)
  src/LayoutStorey.cpp  # lane layout1
  src/StructureFixes.cpp  # lane fix1
  src/BearingWallLayout.cpp  # lane wallsfirst2
  src/DeviceFit.cpp  # lane wallsfirst2
  src/SiteFitFix.cpp  # docs/lanes/sitefix1b.md
  src/FrameMemberNotes.cpp  # lane gui2 (docs/453 §2.3)
  src/PanelWalls.cpp  # lane facepanel (M-7)
  src/ConstructionAssist.cpp
  src/OpeningSymbols.cpp
  src/FittingExtras.cpp  # docs/lanes/fittings1.md
  src/ShutterShapes.cpp src/ShutterDetail.cpp  # docs/lanes/sashshape3.md
  src/RoomRegions.cpp
  src/WallJunctions.cpp
  src/TrimExtend.cpp  # lane trimedit
  src/IntersectSoften.cpp  # lane intersect
  src/StretchRegion.cpp  # lane stretch
  src/Roof.cpp
  src/RoofCut.cpp
  src/RoofFlashing.cpp
  src/RoofJoin.cpp
  src/RoofSkeleton.cpp
  src/Stair.cpp
  src/InputDiffers.cpp
  src/DaylightGiven.cpp  # lane permitread2
  src/HeightGround.cpp  # lane permitread2
  src/StraddledSections.cpp  # lane permitread3
  src/FoundationLoads.cpp  # lane permitread2
  src/Schedules.cpp
  src/FoundationInsulation.cpp  # lane energyfix
  src/SheetAgreement.cpp  # lane energyfix
  src/SiteFit.cpp  # lane sitefix1
  src/SiteFitWork.cpp  # lane drawpolish4
  src/SiteFitFraming.cpp  # lane workset2
  src/SiteFitOutside.cpp  # docs/lanes/worklist1.md
  src/SiteFitPlaces.cpp  # lane examplefix2
  src/VentOutlets.cpp  # lane drawpolish1
  src/OpenAir.cpp  # lane drawreview7b: 壁の向こうが外か中か
  src/UnderfloorReach.cpp  # lane sitefix3: 床下の行き来
  src/StairWork.cpp  # lane sitefix3: 階段の寸法
  src/WorkHeights.cpp  # lane detailrest1: 高さの一覧・床の見切りの表
  src/WorkSetLabels.cpp  # docs/lanes/worklist1.md
  src/WorkSetWords.cpp  # lane sitefix3: 実施図の参照と未照査・未入力の一覧
  src/SmokeWindowless.cpp  # docs/lanes/smoke2.md
  src/FireSpread.cpp
  src/FireEnvelope.cpp
  src/PermitIntake.cpp
  src/SubmissionDocuments.cpp src/HeightEvidence.cpp src/WallCore.cpp src/CommandInside.cpp  # lane mcpgap1
  src/PermitApplication.cpp  # lane forms1
  src/OtherLaws.cpp  # lane otherlaw1
  src/StructuralRoute.cpp  # lane route1
  src/AttachmentExemption.cpp  # lane smallfix7
  src/SubmissionSet.cpp  # lane submitset
  src/ReportLayout.cpp  # lane report1
  src/StructuralReport.cpp  # lane report1
  src/StructuralReportLanes.cpp  # lane report1
  src/StructuralFigures.cpp  # lane structfig1
  src/StructuralChain.cpp  # docs/lanes/structurecalc.md
  src/MemberResults.cpp  # docs/lanes/structurecalc.md
  src/StructuralSteps.cpp  # docs/lanes/structurecalc.md
  src/MemberFixes.cpp  # docs/lanes/structurecalc.md
  src/WallPlan.cpp  # docs/lanes/structurecalc.md
  src/StructuralAgreement.cpp  # docs/lanes/structurecalc.md
  src/IntakeSheets.cpp  # A5-3 (docs/lanes/intake.md)
  src/DaylightKindGuess.cpp  # A3-5 (docs/lanes/intake.md)
  src/GroundLevel.cpp
  src/GroundZones.cpp
  src/Basement.cpp
  src/FoundationGround.cpp
  src/GroundStress.cpp
  src/FoundationRebar.cpp  # docs/lanes/rebarloft.md
  src/FoundationSections.cpp  # docs/lanes/rebardraw1.md
  src/FoundationSectionDraw.cpp  # docs/lanes/rebardraw1.md
  src/MaterialMark.cpp  # docs/lanes/marks1.md
  src/ConcreteMark.cpp  # docs/lanes/codereview17.md
  src/SectionInk.cpp  # docs/lanes/rebardraw1.md
  src/RebarShapes.cpp  # docs/lanes/rebardraw1.md
  src/HardwareShapes.cpp  # docs/lanes/jointdraw1.md
  src/DetailInputs.cpp src/EntrancePlatform.cpp  # docs/lanes/partdetail2.md
  src/DetailSheet.cpp src/StairDetails.cpp src/StepDetails.cpp src/DeckDetails.cpp  # docs/lanes/partdetail2.md
  src/RebarPanels.cpp  # docs/lanes/rebarcorner1.md
  src/RebarJoints.cpp  # docs/lanes/rebarcorner1.md
  src/RebarOpenings.cpp  # docs/lanes/rebarcorner1.md
  src/RebarEarthFloors.cpp  # docs/lanes/rebarcorner1.md
  src/RebarList.cpp  # docs/lanes/rebarcorner1.md
  src/FoundationStems.cpp src/DrainHeights.cpp src/SillPacking.cpp  # docs/lanes/drawfix3.md
  src/FoundationPiles.cpp  # docs/lanes/pile1.md
  src/PileSheets.cpp  # docs/lanes/pile2.md
  src/AtticStorage.cpp  # docs/lanes/rebarloft.md
  src/JointDetails.cpp
  src/JointPlaces.cpp
  src/JointFigures.cpp  # docs/lanes/jointdraw1.md
  src/EnvelopeDetails.cpp
  src/SectionDetails.cpp
  src/InteriorElevations.cpp
  src/SpecInputs.cpp  # docs/lanes/interior1.md
  src/FinishMaterials.cpp  # docs/lanes/finishspec1.md
  src/BuildUpPictures.cpp
  src/SpecClauses.cpp
  src/BeamHoles.cpp
  src/WoodJoints.cpp  # docs/lanes/stdspec3.md
  src/WoodJointPlaces.cpp  # docs/lanes/jointsize1.md
  src/StandardSpecs.cpp src/StandardSpecsApi.cpp  # docs/lanes/stdspec1.md
  src/Furnishing.cpp  # lane furniture1: the 造作 (docs/lanes/furniture1.md)
  src/FurnishingSheets.cpp  # lane furniture1: the 造作の図, the 造作表
  src/FitoutMarks.cpp src/FinishLaying.cpp  # docs/lanes/fitout1.md
  src/JoineryElevations.cpp  # lane refcompare4: the 建具の姿図
  src/InteriorFace.cpp  # lane plainplan1
  src/PlainWords.cpp  # lane plainplan1
  src/InteriorDetailSheets.cpp  # lane interior1: the construction set's 展開図 (docs/lanes/interior1.md)
  src/Region.cpp
  src/RegionValues.cpp  # lane region1: the national region values per municipality (候補)
  src/PermitChanges.cpp  # lane change1: changes after the 確認済証 (規則第3条の2)
  src/ShadowRegulation.cpp  # docs/lanes/height2.md
  src/RoadZones.cpp  # docs/lanes/height2.md
  src/HeightTwoApi.cpp  # docs/lanes/height2.md
  src/Interference.cpp  # lane smalltools (docs/lanes/smalltools.md)
  src/SelectionTools.cpp  # lane smalltools
  src/RegionalRules.cpp
  src/SiteDrainage.cpp
  src/SiteFence.cpp
  src/ExteriorSections.cpp  # lane detailrest2
  src/ExteriorDevices.cpp  # lane exterior3
  src/ExteriorGround.cpp  # lane exterior3
  src/ExteriorPaving.cpp  # lane exterior3
  src/ExteriorWorks.cpp  # lane exterior1: the 外構図
  src/SiteMarkers.cpp  # lane refcompare2: 境界標 (杭) and the boundary's sides on the 敷地面積求積図
  src/SitePassage.cpp  # lane refcompare1: 敷地内の通路 (令128条)
  src/PartialDetails.cpp  # lane exterior1: the 部分詳細図
  src/BuildingParts.cpp  # docs/lanes/partshape1.md
  src/SillFigure.cpp
  src/EaveFigure.cpp
  src/VentilationBasis.cpp
  src/VentilationCalc.cpp
  src/VentilationUnits.cpp  # docs/lanes/auditfix2.md
  src/EnvelopeInputs.cpp  # docs/lanes/energy1.md
  src/EarthFloor.cpp  # docs/lanes/doma.md
  src/LoweredFloor.cpp  # docs/lanes/refbuild3.md
  src/FoundationDeep.cpp  # docs/lanes/refbuild6.md
  src/FoundationDeepWork.cpp  # docs/lanes/digdetail1.md
  src/FoundationStepPassage.cpp  # docs/lanes/stepcrawl1.md
  src/OpeningTop.cpp  # docs/lanes/slopewin1.md
  src/Porch.cpp  # docs/lanes/porch.md
  src/FoundationOutdoor.cpp  # docs/lanes/porch2.md
  src/Zoning.cpp  # docs/lanes/sitedraw.md
  src/DistrictPlan.cpp  # lane district
  src/DistrictPlanSheets.cpp  # lane district2
  src/SitePlanMarks.cpp  # docs/lanes/sitedraw.md
  src/SheetScales.cpp  # lane hfinish (docs/406 その 11 の 1)
  src/LabelEdits.cpp  # lane f6 (docs/428 F6)
  src/BuildUps.cpp  # the parts' build-ups and their symbols
  src/RoofPlan.cpp  # 屋根伏図 (docs/lanes/roofspec.md)
  src/RoofParts.cpp src/RoofPartsApi.cpp  # docs/lanes/roofparts1.md
  src/SpecSheet.cpp  # 特記仕様書 (the same)
  src/CeilingPlan.cpp  # lane ceiling1: the 天井伏図
  src/PlanDetails.cpp  # lane plandetail: the 平面詳細図
  src/WorkMarks.cpp  # lane sitefix2: the 実施図 marks
  src/PipeSleeves.cpp  # lane elevparts1
  src/GroundWork.cpp  # lane refcompare3: the foundation under the ground, on the same sheets
  src/PrecutTables.cpp  # lane precut1: the members and the hardware of the 実施図 counted whole
  src/ConstructionSet.cpp  # lane ceiling1: the 実施図 set
  src/SheetParts.cpp  # lane hfinish: the cover, the member marks' table
  src/SubmissionControl.cpp  # lane oneanswer1: what the app did not check, beside the application set
  src/BalconyArea.cpp  # docs/lanes/smallfix6.md
  src/OpeningFrame.cpp  # docs/lanes/smallfix6.md
  src/RoughOpening.cpp  # docs/lanes/roughopen1.md
  src/BayWindow.cpp  # docs/lanes/baywindow.md
  src/SheetNotes.cpp  # docs/lanes/sheetnotes.md
  src/OtherColumns.cpp  # docs/lanes/housefix2.md
  src/RoomVolumes.cpp  # docs/lanes/housefix2.md
  src/OpeningSwing.cpp  # docs/lanes/housefix2.md
  src/HouseWords.cpp  # docs/lanes/housefix2.md
  src/AtticVent.cpp  # docs/lanes/housefix2.md
  src/DraftTables.cpp  # lane draftfix2
  src/DrawingElevationMarks.cpp  # lane draftfix2
  src/DrawingFronts.cpp  # lane plainelev1
  src/OpeningFront.cpp
  src/PlainNotes.cpp
  src/KanabakariParts.cpp  # lane plainelev1
  src/DrawingElevationParts.cpp  # lane elevparts1
  src/SectionRooms.cpp  # lane hdraw
  src/PlanPlaces.cpp  # docs/lanes/houses5.md
  src/DrawnOnce.cpp  # lane housefix1
  src/CeilingHoles.cpp  # lane housefix1
  src/SectionDetailSheets.cpp  # lane workdraw1: the construction set's 断面詳細図
  src/JoineryKeyPlan.cpp  # lane workdraw1: its 建具キープラン
  src/DrawingSeen.cpp  # lane sectab
  src/DrawingStoreys.cpp  # lane drawfix2
  src/GroundProfile.cpp  # lane tablefix
  src/PipeMaterialMatch.cpp  # lane tablefix
  src/DrawingColumnTags.cpp  # lane drawlabels
  src/DrawingSlopedBeams.cpp  # lane nobori3
  src/DrawingFloorFraming.cpp  # lane floorfound
  src/DrawingPosts.cpp  # lane posts
  src/DrawingPlanBeams.cpp  # lane submitset
  src/PlainFraming.cpp  # lane plainframe1
  src/DrawingStructMarks.cpp  # lane structdraw
  src/DrawingSetCheck.cpp  # lane drawcheck
  src/DrawingSetModel.cpp  # lane effects1
  src/EditEffects.cpp  # lane effects1
  src/OpeningFollow.cpp  # lane guide2
  src/EnvelopePerformance.cpp  # docs/lanes/energy2b.md
  src/EnergyDocuments.cpp  # docs/lanes/energy3.md
  src/EnergyDesignStatement.cpp  # docs/lanes/energydoc.md
  src/ConstructionGuidePeople.cpp  # docs/lanes/persona1b.md (F-04)
  src/EnergyWeb.cpp  # docs/lanes/energy4.md
  src/EnergyHouse.cpp  # docs/lanes/energy5.md
  src/EnergyHouseCandidates.cpp
  src/EnergyHouseHistory.cpp  # docs/lanes/energy6.md
  src/DrawingLines.cpp  # A2-2, A6-2 (docs/lanes/drawsmall.md)
  src/DrawingStyle.cpp  # A6-2 (docs/lanes/drawsmall.md)
  src/WorkGrid.cpp  # C9-1 (docs/lanes/ux4.md)
  src/ColumnCheck.cpp
  src/Overlays.cpp  # lane visual1 (docs/lanes/visual1.md)
  src/ArchitectCheck.cpp
  src/FireCompartments.cpp
  src/AreaEvidence.cpp
  src/VicinityMap.cpp
  src/IfcExport.cpp
  src/WallTypes.cpp
  src/RoofTypes.cpp  # docs/lanes/rooflayers.md
  src/RoofLayers.cpp  # docs/lanes/rooflayers.md
  src/RoofBoards.cpp  # docs/lanes/panelfix2.md
  src/SlopedCeiling.cpp  # docs/lanes/nobori4.md
  src/Roofing.cpp  # docs/lanes/owner-small.md
  src/ConstructionQuantity.cpp
  src/ConstructionWall.cpp
  src/WallSupport.cpp
  src/PanelContact.cpp  # docs/lanes/outerface1.md
  src/FrameLine.cpp  # docs/lanes/outerface1.md
  src/ConstructionNValue.cpp
  src/ConstructionJointTable.cpp
  src/ConstructionWallBays.cpp
  src/Operations.cpp
  src/Arrangement.cpp
  src/Validation.cpp
  src/Measure.cpp
  src/ShapeIO.cpp
  src/GeometryExchange.cpp
  src/Stl.cpp
  src/FaceRef.cpp
  src/DisplayMesh.cpp
  src/Recipe.cpp
  src/Object.cpp
  src/Document.cpp
  src/Material.cpp
  src/Codec.cpp
  src/ChangeSummary.cpp
  src/CommandStack.cpp
  src/NativeFormat.cpp
  src/Modeler.cpp
  src/CurveJunctions.cpp
  src/SelectedFace.cpp
  src/Inference.cpp
  src/Freeform.cpp
  src/CommandApi.cpp
  src/CommandFiles.cpp  # docs/lanes/worksafe1.md
  src/CommandHelp.cpp  # docs/lanes/mcpwalk1.md
  src/ColumnStacking.cpp
  src/WallLevel.cpp  # docs/lanes/wallsfirst3.md
  src/CommandHints.cpp src/CommandBriefs.cpp src/CommandUnits.cpp src/KeptInputs.cpp src/AuditReads.cpp  # docs/lanes/mcpaudit2.md
  src/PointRef.cpp  # docs/lanes/pointref.md
  src/McpServer.cpp
  src/Annotation.cpp
  src/Dxf.cpp
  src/Rhino3dm.cpp
  src/Collada.cpp
  src/RegionOrdinances.cpp  # docs/lanes/region2.md
  src/SashCatalog.cpp  # docs/lanes/sash.md
  src/SashSection.cpp  # docs/lanes/sashshape1.md
  src/FrameHole.cpp src/SashSolids.cpp src/StraightMesh.cpp  # docs/lanes/sashmodel1.md
  src/InnerDoorDetail.cpp  # docs/lanes/sashshape1.md
  src/WindowDetail.cpp  # docs/lanes/sashshape1.md
  src/Fixtures.cpp  # docs/lanes/fixtures.md
  src/Mep.cpp  # docs/lanes/mep1.md
  src/SepticTank.cpp  # docs/lanes/septic.md
  src/MepDrawing.cpp
  src/Lighting.cpp src/LightingProposal.cpp src/LightingDrawing.cpp  # docs/lanes/light1.md
  src/Switchboard.cpp src/AirPlan.cpp  # docs/lanes/refcompare5.md
  src/MepRun.cpp
  src/PipeClash.cpp  # lane detailrest3
  src/Skp.cpp
  src/DrawingLayout.cpp
  src/Drawing.cpp
  src/DrawMemo.cpp  # lane perfdrawings2 (docs/lanes/perfdrawings2.md)
  src/DrawHiddenJobs.cpp  # lane perfdrawings3 (docs/lanes/perfdrawings3.md)
  src/DrawTogether.cpp  # lane drawspeed1 (docs/lanes/drawspeed1.md)
  src/DrawingSheet.cpp
  src/SheetCheck.cpp
  src/DrawingDxf.cpp
  src/DrawingJww.cpp
  src/DrawingPicture.cpp  # A6-4 (docs/lanes/intake.md)
  src/DrawingInternal.cpp
  src/TextEncoding.cpp
  src/InputGuard.cpp  # docs/lanes/robust1.md
  src/ReadApart.cpp  # docs/lanes/importfuzz1.md
  src/FileWrite.cpp  # docs/lanes/exchange2.md
  src/Probe.cpp
  src/JwwRead.cpp
  src/Surfaces.cpp
  src/Progress.cpp
  src/Sun.cpp
  src/Gltf.cpp
)
add_library(sbr::core ALIAS sbr_core)

# The built-in section catalog (docs/41), compiled in: members keep working
# without any file next to the program.
set(SBR_STEEL_CATALOG ${CMAKE_CURRENT_SOURCE_DIR}/data/steel_sections.json)
set(SBR_STEEL_CATALOG_CPP ${CMAKE_CURRENT_BINARY_DIR}/SteelCatalogData.cpp)
add_custom_command(
  OUTPUT ${SBR_STEEL_CATALOG_CPP}
  COMMAND ${CMAKE_COMMAND} -DINPUT=${SBR_STEEL_CATALOG} -DOUTPUT=${SBR_STEEL_CATALOG_CPP} -DNAME=kSteelCatalog
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake
  DEPENDS ${SBR_STEEL_CATALOG} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake
  COMMENT "Embedding the section catalog")
target_sources(sbr_core PRIVATE ${SBR_STEEL_CATALOG_CPP})

foreach(table IN ITEMS sections roles presets recipes hardware checks outputs wall_tables bearing_walls)
  set(input ${PROJECT_SOURCE_DIR}/assets/construction/timber/${table}.json)
  set(output ${CMAKE_CURRENT_BINARY_DIR}/Timber_${table}.cpp)
  add_custom_command(OUTPUT ${output}
    COMMAND ${CMAKE_COMMAND} -DINPUT=${input} -DOUTPUT=${output} -DNAME=kTimber_${table}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake
    DEPENDS ${input} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake)
  target_sources(sbr_core PRIVATE ${output})
endforeach()

# docs/388: the regions' data (one file per region), built in like the timber tables. docs/lanes/region-layers.md:
# every assets/regions/*.json (a file added is a region added, after CMake runs again), listed in RegionFiles.cpp.
file(GLOB SBR_REGION_FILES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/assets/regions/*.json)
list(SORT SBR_REGION_FILES)
set(SBR_REGION_DECLS "")
set(SBR_REGION_ROWS "")
foreach(input IN LISTS SBR_REGION_FILES)
  get_filename_component(region ${input} NAME_WE)
  string(MAKE_C_IDENTIFIER ${region} name)
  set(output ${CMAKE_CURRENT_BINARY_DIR}/Region_${name}.cpp)
  add_custom_command(OUTPUT ${output}
    COMMAND ${CMAKE_COMMAND} -DINPUT=${input} -DOUTPUT=${output} -DNAME=kRegion_${name}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake
    DEPENDS ${input} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake)
  target_sources(sbr_core PRIVATE ${output})
  string(APPEND SBR_REGION_DECLS "extern const char* const kRegion_${name}[];\nextern const unsigned kRegion_${name}_parts;\n")
  string(APPEND SBR_REGION_ROWS "    {kRegion_${name}, &kRegion_${name}_parts},\n")
endforeach()
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/RegionFiles.cpp
  CONTENT "// Generated by src/core/CMakeLists.txt from assets/regions/*.json; do not edit.\n#include <vector>\nnamespace sbr::embedded {\n${SBR_REGION_DECLS}struct RegionFile {\n  const char* const* parts;\n  const unsigned* count;\n};\nconst std::vector<RegionFile>& regionFiles() {\n  static const std::vector<RegionFile> files = {\n${SBR_REGION_ROWS}  };\n  return files;\n}\n}  // namespace sbr::embedded\n"
  @ONLY)
target_sources(sbr_core PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/RegionFiles.cpp)

# Lane region1 (docs/lanes/region1.md): the national region values per municipality (Z, V0, 省エネの地域の区分, the
# 特定行政庁's snow and frost where read), built in like the regions' data.
set(SBR_NATIONAL_VALUES ${PROJECT_SOURCE_DIR}/assets/national/jp-municipal-values.json)
set(SBR_NATIONAL_VALUES_CPP ${CMAKE_CURRENT_BINARY_DIR}/NationalValues.cpp)
add_custom_command(OUTPUT ${SBR_NATIONAL_VALUES_CPP}
  COMMAND ${CMAKE_COMMAND} -DINPUT=${SBR_NATIONAL_VALUES} -DOUTPUT=${SBR_NATIONAL_VALUES_CPP} -DNAME=kNationalValues
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake
  DEPENDS ${SBR_NATIONAL_VALUES} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake)
target_sources(sbr_core PRIVATE ${SBR_NATIONAL_VALUES_CPP})

# Lane stdspec1 (docs/lanes/stdspec1.md): the standard specifications with where each was read.
set(SBR_STANDARD_SPECS ${PROJECT_SOURCE_DIR}/assets/standards/standard_specs.json)
set(SBR_STANDARD_SPECS_CPP ${CMAKE_CURRENT_BINARY_DIR}/StandardSpecsData.cpp)
add_custom_command(OUTPUT ${SBR_STANDARD_SPECS_CPP}
  COMMAND ${CMAKE_COMMAND} -DINPUT=${SBR_STANDARD_SPECS} -DOUTPUT=${SBR_STANDARD_SPECS_CPP} -DNAME=kStandardSpecs
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake
  DEPENDS ${SBR_STANDARD_SPECS} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedText.cmake)
target_sources(sbr_core PRIVATE ${SBR_STANDARD_SPECS_CPP})

# docs/lanes/sash.md: the sash catalog (assets/sash/*.json, made by tools/sash/import_wood_sash_library.py) is a data
# folder, not built in (owner 2026-12-04: 人に配る時に外せるよう別のデータファイルに): the ZIP has it as sash\ beside the
# program (tools/package_windows_local.py); a developer build and the tests read the source tree's.
set_source_files_properties(src/NativeFormat.cpp PROPERTIES COMPILE_DEFINITIONS SBR_VERSION="${PROJECT_VERSION}")  # docs/lanes/worksafe1.md
target_compile_definitions(sbr_core PRIVATE SBR_SASH_SOURCE_DIR="${PROJECT_SOURCE_DIR}/assets/sash")
# docs/lanes/fixtures.md: the sanitary fixtures' catalog (LIXIL; values and their sources only) the same way: a data
# folder fixtures/ beside the program in the ZIP, the source tree's for a developer build and the tests.
target_compile_definitions(sbr_core PRIVATE SBR_FIXTURE_SOURCE_DIR="${PROJECT_SOURCE_DIR}/assets/fixtures")

target_include_directories(sbr_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
# OCCT headers are third party: keep their warnings out of our build output.
target_include_directories(sbr_core SYSTEM PUBLIC ${OpenCASCADE_INCLUDE_DIR})

# OCCT 7.8 merged the STEP toolkits into TKDESTEP; 7.6/7.7 use the old split.
if(TARGET TKDESTEP)
  set(SBR_OCCT_EXCHANGE TKDE TKXSBase TKDESTEP TKDEIGES)
else()
  set(SBR_OCCT_EXCHANGE TKXSBase TKSTEP TKSTEPBase TKSTEPAttr TKSTEP209 TKXDESTEP TKIGES)
endif()
# glTF (docs/85_gltf_export): TKDEGLTF from 7.8, TKRWMesh before.
if(TARGET TKDEGLTF)
  list(APPEND SBR_OCCT_EXCHANGE TKDEGLTF TKRWMesh)
else()
  list(APPEND SBR_OCCT_EXCHANGE TKRWMesh)
endif()

target_link_libraries(sbr_core
  PUBLIC
    TKernel TKMath TKG2d TKG3d TKGeomBase TKBRep
    TKGeomAlgo TKTopAlgo TKPrim TKBO TKBool TKShHealing TKMesh TKOffset TKFeat
    ${SBR_OCCT_EXCHANGE} TKXCAF TKLCAF TKCAF TKVCAF TKService
  PRIVATE
    nlohmann_json::nlohmann_json
)

if(SBR_SKETCHUP_SDK_DIR)
  if(NOT WIN32 OR NOT EXISTS "${SBR_SKETCHUP_SDK_DIR}/headers/SketchUpAPI/sketchup.h")
    message(FATAL_ERROR "SBR_SKETCHUP_SDK_DIR: no SketchUp SDK for Windows at ${SBR_SKETCHUP_SDK_DIR}")
  endif()
  # Only Skp.cpp sees the SDK's headers; nothing is linked (the DLL is loaded when needed).
  set_source_files_properties(src/Skp.cpp src/DrawingLayout.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${SBR_SKETCHUP_SDK_DIR}/headers"
    COMPILE_DEFINITIONS "SBR_WITH_SKETCHUP;SBR_SKETCHUP_SDK_DIR=\"${SBR_SKETCHUP_SDK_DIR}\"")
endif()

if(SBR_WITH_OPENNURBS)
  target_link_libraries(sbr_core PRIVATE opennurbsStatic)
  target_compile_definitions(sbr_core PRIVATE SBR_WITH_OPENNURBS ON_CMAKE_BUILD)
endif()
