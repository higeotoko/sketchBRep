find_package(GTest REQUIRED)
include(GuiSlots.cmake)  # at the end: the GUI tests side by side, each on a display of its own
include(QtTestJson.cmake)  # at the end: MSVC, how a json is written when a QCOMPARE of it fails

add_executable(sbr_core_tests
  test_structfix1.cpp  # lane structfix1 (docs/lanes/structfix1.md)
  test_jointsheet1.cpp  # docs/lanes/jointsheet1.md
  test_entrancefit1.cpp  # docs/lanes/entrancefit1.md
  test_permitread2.cpp  # lane permitread2 (docs/lanes/permitread2.md)
  test_permitread3.cpp  # lane permitread3 (docs/lanes/permitread3.md)
  test_guispeed1.cpp  # lane guispeed1 (docs/lanes/guispeed1.md)
  test_guispeed2.cpp  # lane guispeed2 (docs/lanes/guispeed2.md)
  test_lawaudit1.cpp  # lane lawaudit1 (docs/lanes/lawaudit1.md)
  test_examplefix1.cpp  # lane examplefix1 (docs/lanes/examplefix1.md)
  test_sheeteyes1.cpp  # lane sheeteyes1 (docs/lanes/sheeteyes1.md)
  test_drawreview6.cpp  # lane drawreview6 (docs/lanes/drawreview6.md)
  test_permitreview2.cpp  # lane permitreview2 (docs/lanes/permitreview2.md)
  test_drawsmall3.cpp  # lane drawsmall3 (docs/lanes/drawsmall3.md)
  test_drawsmall4.cpp  # lane drawsmall4 (docs/lanes/drawsmall4.md)
  test_partdetail2.cpp  # docs/lanes/partdetail2.md
  test_detailrest1.cpp  # lane detailrest1 (docs/lanes/detailrest1.md)
  test_detailfix1.cpp  # lane detailfix1 (docs/lanes/detailfix1.md)
  test_sheeteyes2.cpp  # lane sheeteyes2 (docs/lanes/sheeteyes2.md)
  test_robust1.cpp  # lane robust1 (docs/lanes/robust1.md)
  test_geometry_exchange.cpp
  test_stl.cpp
  test_dxf.cpp
  test_units.cpp
  test_geometry.cpp
  test_document.cpp
  test_native_format.cpp
  test_inference.cpp
  test_snaps.cpp  # lane snaps (docs/lanes/snaps.md)
  test_display.cpp
  test_phase2.cpp
  test_freeform.cpp
  test_api.cpp
  test_transactions.cpp
  test_materials.cpp
  test_components.cpp
  test_reshape.cpp
  test_delete.cpp
  test_followme_edges.cpp
  test_arrays.cpp
  test_open_pushpull.cpp
  test_stretch.cpp
  test_overlaps.cpp
  test_flows.cpp
  test_split_across.cpp
  test_curved_split.cpp
  test_members.cpp
  test_construction.cpp
  test_sun.cpp
  test_gltf.cpp
  test_wall_quantity.cpp
  test_frames.cpp
  test_frame_joints.cpp
  test_frame_rim_eave_runs.cpp
  test_frame_beam_supports.cpp
  test_effects1.cpp
  test_frame_opening_side_columns.cpp  # A1-11 (docs/lanes/opening-columns.md)
  test_framegen.cpp  # docs/lanes/framegen.md
  test_drawmarks.cpp  # docs/lanes/drawmarks.md
  test_drawfix2.cpp  # docs/lanes/drawfix2.md
  test_look1.cpp  # docs/lanes/look1.md
  test_energyfix.cpp  # docs/lanes/energyfix.md
  test_smoke2.cpp  # docs/lanes/smoke2.md
  test_look2.cpp  # docs/lanes/look2.md
  test_look3.cpp  # docs/lanes/look3.md
  test_draw3.cpp  # docs/lanes/draw3.md
  test_layout1.cpp  # docs/lanes/layout1.md
  test_houses2.cpp  # docs/lanes/houses2.md
  test_housefix1.cpp  # docs/lanes/housefix1.md
  test_housefix2.cpp  # docs/lanes/housefix2.md
  test_houses3.cpp  # docs/lanes/houses3.md
  test_houses6b.cpp  # docs/lanes/houses6b.md
  test_houses7.cpp
  test_framefix1.cpp  # docs/lanes/framefix1.md
  test_stairfix1.cpp  # docs/lanes/stairfix1.md
  test_fittings1.cpp  # docs/lanes/fittings1.md
  test_fix1.cpp  # docs/lanes/fix1.md
  test_fix2.cpp  # docs/lanes/fix2.md
  test_fix3.cpp  # docs/lanes/fix3.md
  test_sway1.cpp  # docs/lanes/sway1.md
  test_lw1.cpp  # docs/lanes/lw1.md
  test_seismic1.cpp  # docs/lanes/seismic1.md
  test_wind1.cpp  # docs/lanes/wind1.md
  test_floor1.cpp  # docs/lanes/structurecalc.md
  test_ground3.cpp  # docs/lanes/structurecalc.md
  test_fbeam1.cpp  # docs/lanes/structurecalc.md
  test_drawlabels.cpp  # docs/lanes/drawlabels.md
  test_drawsmall2.cpp  # docs/lanes/drawsmall2.md
  test_frame238.cpp  # docs/lanes/frame238.md
  test_bearingwall.cpp  # docs/lanes/bearingwall.md (M-5)
  test_frame238b.cpp  # docs/lanes/frame238b.md
  test_facepanel.cpp  # docs/lanes/facepanel.md (M-7)
  test_refbuild1.cpp  # docs/lanes/refbuild1.md
  test_refbuild2.cpp  # docs/lanes/refbuild2.md
  test_refbuild3.cpp  # docs/lanes/refbuild3.md
  test_slopewin1.cpp  # docs/lanes/slopewin1.md
  test_refbuild4.cpp  # docs/lanes/refbuild4.md
  test_refbuild5.cpp  # docs/lanes/refbuild5.md
  test_refbuild6.cpp  # docs/lanes/refbuild6.md
  test_refbuild6fix.cpp  # docs/lanes/refbuild6fix.md
  test_digdetail1.cpp  # docs/lanes/digdetail1.md
  test_stepcrawl1.cpp  # docs/lanes/stepcrawl1.md
  test_upperfloor1.cpp  # docs/lanes/upperfloor1.md
  test_lowerfix1.cpp  # docs/lanes/lowerfix1.md
  test_houses6fix.cpp  # docs/lanes/houses6fix.md
  test_bwspeed.cpp  # docs/lanes/bwspeed.md
  test_calcspeed1.cpp  # docs/lanes/calcspeed1.md
  test_wallframe.cpp  # docs/lanes/wallframe.md (M-6)
  test_wallframe2.cpp  # docs/lanes/wallframe2.md (M-6 の残り)
  test_framefix.cpp  # docs/lanes/framefix.md (docs/453 D-1〜D-4)
  test_roofframe.cpp  # docs/lanes/roofframe.md (docs/453 D-6・D-7・D-14・D-21・D-23)
  test_floorfound.cpp  # docs/lanes/floorfound.md (docs/453 D-12・D-13・D-17・D-18・D-24・D-26)
  test_structdraw.cpp  # docs/lanes/structdraw.md
  test_plainframe1.cpp  # docs/lanes/plainframe1.md
  test_drawcheck.cpp  # docs/lanes/drawcheck.md
  test_posts.cpp  # docs/lanes/posts.md (docs/453 D-5・D-15・D-16)
  test_bugfix1.cpp  # docs/lanes/bugfix1.md (the week's review, handson 9)
  test_bugfix1_examples.cpp  # docs/lanes/bugfix1.md (no unsupported 2nd-floor beam on the examples F・G・H・N)
  test_bugfix3.cpp  # docs/lanes/bugfix3.md (the code review of 2026-12-20: 11, 14, 18, 20, 27)
  test_bugfix5.cpp  # docs/lanes/bugfix5.md (a storey's floor by floorLevelStorey everywhere: 1階・1F as 1FL)
  test_frame5.cpp  # docs/lanes/frame5.md (N3-02, N3-01, N1-01, G-09)
  test_loads1.cpp  # docs/lanes/loads1.md (loads read from the model: 読み替え)
  test_beams2.cpp  # docs/lanes/beams2.md (every 横架材 checked)
  test_wallasd1.cpp  # docs/lanes/structurecalc.md (鉛直構面の検討)
  test_ground2.cpp  # docs/lanes/ground2.md (令90・91・93条, contact pressure)
  test_ground1.cpp  # docs/lanes/ground1.md (SWS table, qa, self-settling layers, improvement)
  test_wood1.cpp  # docs/lanes/wood1.md (JAS E of grades, glulam rows)
  test_sheetfix1.cpp  # docs/lanes/sheetfix1.md (例題H の紙の食い違い)
  test_sitefix1.cpp  # docs/lanes/sitefix1.md (納まらない物を図と点検に)
  test_drawpolish1.cpp  # docs/lanes/drawpolish1.md
  test_drawpolish2.cpp  # docs/lanes/drawpolish2.md
  test_drawpolish3.cpp  # docs/lanes/drawpolish3.md
  test_drawpolish4.cpp  # docs/lanes/drawpolish4.md
  test_workset2.cpp  # docs/lanes/workset2.md
  test_workset3.cpp  # docs/lanes/workset3.md
  test_workset4.cpp  # docs/lanes/workset4.md
  test_sitefix3.cpp  # docs/lanes/sitefix3.md (実施図の言葉：無い紙・未照査・品番・床下・階段)
  test_wood2.cpp  # docs/lanes/wood2.md (告示1024 集成材・LVL, 告示1113 qa・自沈層, 告示1347 の号)
  test_timber2.cpp  # docs/lanes/timber2.md (告示1452 の Ft・枠組壁工法, 告示1024 のめりこみ・化粧ばり柱, 読めなかった行)
  test_found2.cpp  # docs/lanes/found2.md (人通口の手引きとの照合・独立基礎の接地圧)
  test_beams3.cpp  # docs/lanes/beams3.md (横架材の検討表・母屋の支え)
  test_calls1.cpp  # docs/lanes/calls1.md (lists in one call)
  test_fuzz1.cpp ../tools/fuzz/Sequence.cpp ../tools/fuzz/Watch.cpp  # docs/lanes/fuzz1.md (commands one after another)
  test_sameid1.cpp  # docs/lanes/sameid1.md
  test_fuzz3.cpp  # docs/lanes/fuzz1.md, second round (what a command did without a word)
  test_fuzz2.cpp  # docs/lanes/fuzz2.md (what the reading of the commands found)
  test_mcpwalk1.cpp  # docs/lanes/mcpwalk1.md (the first house by the commands alone)
  test_mcpaudit1.cpp  # docs/lanes/mcpaudit1.md (what only the screen could do)
  test_mcpaudit2.cpp  # docs/lanes/mcpaudit2.md (the screen and MCP side by side)
  test_mcpgap1.cpp  # docs/lanes/mcpgap1.md (an ok that changed nothing; the rest of what only the screen gave)
  test_wallsfirst2.cpp  # docs/lanes/wallsfirst2.md (from walls alone to a frame that stands)
  test_wallsfirst3.cpp  # docs/lanes/wallsfirst3.md (overhang, lean-to, a window under the corner)
  test_shapes3.cpp  # docs/lanes/shapes3.md (six houses of shapes no example has)
  test_persona4.cpp  # docs/lanes/persona4.md (the persona re-check: N2-01・U-05, N2-02, F-07, N4-01, 法第52条第2項)
  test_persona5.cpp  # docs/lanes/persona5.md (the cut line's check: C-3, C-6, C-4)
  test_readfix.cpp  # docs/lanes/readfix.md (the permit set's sheets a person could not read or follow)
  test_forms1.cpp  # docs/lanes/forms1.md (the 確認申請書・建築計画概要書 as sheets)
  test_otherlaw1.cpp  # docs/lanes/otherlaw1.md (その他の申請・届出と照合の範囲)
  test_dxffix1.cpp  # docs/lanes/dxffix1.md (DXF・JWW の字)
  test_otherlaw2.cpp  # docs/lanes/otherlaw2.md (法第20条の規模と構造の確かめ方の道)
  test_route1.cpp  # docs/lanes/structurecalc.md (許容応力度計算の入口)
  test_forms2.cpp  # docs/lanes/forms2.md (the forms' 案: 設計図書・法第61条・高さ; 概要書 第三面 の付近見取図)
  test_ownerans1.cpp  # docs/lanes/ownerans1.md (the owner's answers of 2026-12-16 to docs/455 §5)
  test_upperfree.cpp  # docs/lanes/upperfree.md (L 字・張り出しの 2 階)
  test_persona1a.cpp  # docs/lanes/persona1a.md (ペルソナ点検 若手・平屋 F-10〜F-25)
  test_wallrates2.cpp  # docs/lanes/wallrates2.md (告示1100号 第一第六号・別表第四：床勝ちの面材)
  test_wallrates3.cpp  # docs/lanes/wallrates3.md (告示1100号 第一第三〜五号・第七号、別表第三・第五、鉄筋の筋かい)
  test_wallrates.cpp  # docs/lanes/wallrates.md (告示1100号 別表第一・第二の欠けた行、第四ただし書き、令43条2項・4項)
  test_frame_through_columns.cpp
  test_frame_lshape.cpp
  test_frame_roof_fit.cpp
  test_supports2.cpp
  test_loads.cpp
  test_guidefix1.cpp  # docs/lanes/guidefix1.md (手引きの家で見つけた不具合)
  test_sillwall.cpp
  test_earth_floor.cpp  # docs/lanes/doma.md
  test_foundation_piles.cpp  # docs/lanes/pile1.md
  test_pile_sheets.cpp  # docs/lanes/pile2.md
  test_pile3.cpp  # docs/lanes/pile3.md
  test_frameinputs.cpp  # docs/lanes/frameinputs.md
  test_smallfix10.cpp  # docs/lanes/smallfix10.md
  test_nobori1.cpp  # docs/lanes/nobori1.md
  test_nobori2.cpp  # docs/lanes/nobori2.md
  test_nobori7.cpp  # docs/lanes/nobori7.md
  test_nobori3.cpp  # docs/lanes/nobori3.md
  test_nobori4.cpp  # docs/lanes/nobori4.md
  test_porch.cpp  # docs/lanes/porch.md
  test_porch2.cpp  # docs/lanes/porch2.md
  test_smallfix6.cpp  # docs/lanes/smallfix6.md
  test_mockreview3.cpp  # docs/lanes/mockreview3.md
  test_gridframe.cpp  # docs/lanes/gridframe.md
  test_draftfix.cpp  # docs/lanes/draftfix.md
  test_draftfix2.cpp  # docs/lanes/draftfix2.md
  test_sheets3.cpp  # docs/lanes/sheets3.md
  test_rule13b.cpp  # docs/lanes/rule13b.md
  test_auditfix2.cpp  # docs/lanes/auditfix2.md
  test_formcheck1.cpp  # docs/lanes/formcheck1.md (確認申請書・建築計画概要書の欄)
  test_blankwalk2.cpp  # docs/lanes/blankwalk2.md
  test_framecheck.cpp  # docs/lanes/framecheck.md
  test_baywindow.cpp  # docs/lanes/baywindow.md
  test_sheetnotes.cpp  # docs/lanes/sheetnotes.md
  test_energydoc.cpp  # docs/lanes/energydoc.md
  test_energyext.cpp  # 床・基礎壁の外気に接する部分 (docs/lanes/energyext.md)
  test_septic.cpp  # 浄化槽 (docs/lanes/septic.md)
  test_draw4.cpp  # 製図の見直し 3（断面・矩計・求積） (docs/lanes/draw4.md)
  test_draw5.cpp  # 2 項道路の後退部分を敷地面積から引く (docs/lanes/draw5.md)
  test_draw6.cpp  # 見付面積算定図の値を 1 つに・凡例 (docs/lanes/draw6.md)
  test_auditfix1.cpp  # 申請図の模擬審査の A の直し (docs/lanes/auditfix1.md)
  test_tablefix.cpp  # 図面と表の食い違い 9 件 (docs/lanes/tablefix.md)
  test_sheetfix2.cpp  # docs/467
  test_region1.cpp  # 市区町村から地域の値の候補（出典つき） (docs/lanes/region1.md)
  test_region2b.cpp  # 北海道の郡・特定行政庁の積雪と凍結深度 (docs/lanes/region2.md 2 本目)
  test_snow2.cpp  # 残りの市町村の垂直積雪量 (docs/lanes/snow2.md)
  test_change1.cpp  # 確認済証の後の変更：凍結・規則3条の2 の照合・軽微な変更説明書 (docs/lanes/change1.md)
  test_persona1b.cpp  # docs/lanes/persona1b.md
  test_sitedraw.cpp  # docs/lanes/sitedraw.md
  test_rebarloft.cpp  # docs/lanes/rebarloft.md
  test_rebardraw1.cpp  # docs/lanes/rebardraw1.md
  test_marks1.cpp  # docs/lanes/marks1.md
  test_rebarcorner1.cpp  # docs/lanes/rebarcorner1.md
  test_hfinish.cpp  # lane hfinish
  test_colsize.cpp  # lane colsize
  test_lawaudit3.cpp  # lane lawaudit3
  test_hdraw.cpp  # lane hdraw (例題H の最後の比べ)
  test_sectab.cpp  # lane sectab (例題H の 2 回目の比べ)
  test_layout.cpp  # lane layout (余白に並べる字、docs/406 その 14)
  test_sitedims.cpp  # lane sitedims (配置図の寸法の段、docs/406 その 24)
  test_f6.cpp  # lane f6 (紙のレイアウトを人が仕上げる、docs/428 F6)
  test_permitspeed.cpp  # lane permitspeed (申請の工程の画面の反応)
  test_perfdrawings.cpp  # lane perfdrawings (docs/lanes/perfdrawings.md)
  test_perfdrawings2.cpp  # lane perfdrawings2 (docs/lanes/perfdrawings2.md)
  test_perfdrawings3.cpp  # lane perfdrawings3 (docs/lanes/perfdrawings3.md)
  test_perf4.cpp  # lane perf4 (docs/lanes/perf4.md)
  test_perf5.cpp  # lane perf5 (docs/lanes/perf5.md)
  test_perf6.cpp  # lane perf6 (docs/lanes/perf6.md)
  test_perf7.cpp  # lane perf7 (docs/lanes/perf7.md)
  test_drawspeed1.cpp  # lane drawspeed1 (docs/lanes/drawspeed1.md)
  ExampleHouse.cpp  # lane perf4: the example houses made once for the suite
  test_wallmove.cpp  # lane wallmove (docs/lanes/wallmove.md)
  test_pointref.cpp  # lane pointref (docs/lanes/pointref.md)
  test_hlast.cpp  # lane hlast (例題H の 3 回目の比べ)
  test_ifix.cpp  # lane ifix (例題I の 1 回目の比べの誤り)
  test_roofdraw.cpp
  test_beamcheck.cpp
  test_member1.cpp  # docs/lanes/member1.md
  test_joint1.cpp  # docs/lanes/structurecalc.md
  test_sill1.cpp  # docs/lanes/structurecalc.md
  test_post2.cpp  # docs/lanes/structurecalc.md
  test_eave1.cpp  # docs/lanes/structurecalc.md
  test_beam2.cpp  # docs/lanes/structurecalc.md
  test_codereview1.cpp  # docs/lanes/codereview1.md
  test_codereview2.cpp  # docs/lanes/codereview2.md
  test_codereview3.cpp  # docs/lanes/codereview3.md
  test_windbeam1.cpp  # docs/lanes/structurecalc.md
  test_review10.cpp  # docs/lanes/review10.md
  test_houses4.cpp  # docs/lanes/houses4.md
  test_houses3_made.cpp  # docs/lanes/houses3.md (the four houses made again)
  test_codereview4.cpp  # docs/lanes/codereview4.md
  test_beamgap1.cpp  # docs/lanes/beamgap1.md (梁の持ち出しに載る荷重)
  test_beamgap2.cpp  # docs/lanes/beamgap2.md
  test_beamgap3.cpp
  test_beamgap4.cpp  # docs/lanes/beamgap3.md
  test_codereview5.cpp  # docs/lanes/codereview5.md
  test_codereview14.cpp  # docs/lanes/codereview14.md
  test_codereview15.cpp  # docs/lanes/codereview15.md
  test_codereview16.cpp  # docs/lanes/codereview16.md
  test_houses5.cpp  # docs/lanes/houses5.md
  test_houses6.cpp  # docs/lanes/houses6a.md
  test_wallpart1.cpp  # docs/lanes/wallpart1.md
  test_oneanswer1.cpp  # docs/lanes/oneanswer1.md
  test_plainelev1.cpp  # docs/lanes/plainelev1.md
  test_handcheck1.cpp  # docs/lanes/handcheck1.md
  test_handcheck3.cpp  # docs/lanes/handcheck3.md
  test_gable1.cpp  # docs/lanes/gable1.md
  test_gable2.cpp  # docs/lanes/gable2.md
  test_beamend1.cpp  # docs/lanes/beamend1.md
  test_loadsets1.cpp  # docs/lanes/loadsets1.md
  test_openingfollow.cpp  # docs/lanes/guide2.md (3 回目)
  test_own_temp_dir.cpp  # each test process a temporary directory of its own
  test_openingfollow2.cpp  # docs/lanes/codereview16.md (2 回目)
  test_lowerfix2.cpp  # docs/lanes/lowerfix2.md
  test_wallmove1.cpp  # docs/lanes/wallmove1.md
  test_examplefix2.cpp  # docs/lanes/examplefix2.md
  test_sitefix1b.cpp  # docs/lanes/sitefix1b.md
  test_wallsafe1.cpp  # docs/lanes/wallsafe1.md (the wall quantity and the N value on the unsafe side)
  # docs/lanes/lawsafe1.md (the checks of the 申請図 on the unsafe side), one file per chapter of the law
  test_lawsafe1_area.cpp
  test_lawsafe1_daylight.cpp
  test_lawsafe1_energy.cpp
  test_lawsafe1_examples.cpp
  test_lawsafe1_fire.cpp
  test_ruleedge1.cpp  # lane ruleedge1: the law's judgements at their limits, one house turned, mirrored and moved
  test_lawsafe1_height.cpp
  test_lawsafe1_shadow.cpp
  test_lawsafe1_vent.cpp
  test_lawsafe1_wall.cpp
  test_foundation.cpp
  test_foundation_supports.cpp
  test_foundation_pads.cpp
  test_foundation_mat.cpp
  test_frame_interior_sills.cpp
  test_opening_symbols.cpp
  test_opening_identity.cpp
  test_wall_joins.cpp
  test_wall_corners2.cpp
  test_wall_junctions.cpp
  test_wall_modeler_c.cpp
  test_rooms.cpp
  test_roof.cpp
  test_roof_cut.cpp
  test_roof_flashing.cpp
  test_roof_join.cpp
  test_roof_skeleton.cpp
  test_roofspec.cpp  # docs/lanes/roofspec.md
  test_interior1.cpp  # docs/lanes/interior1.md
  test_finishspec1.cpp  # docs/lanes/finishspec1.md
  test_stdspec1.cpp  # docs/lanes/stdspec1.md
  test_stdspec2.cpp  # docs/lanes/stdspec2.md
  test_stdspec3.cpp  # docs/lanes/stdspec3.md
  test_jointsize1.cpp  # docs/lanes/jointsize1.md
  test_furniture1.cpp  # docs/lanes/furniture1.md
  test_fitout1.cpp  # docs/lanes/fitout1.md
  test_roofparts1.cpp  # docs/lanes/roofparts1.md
  test_roofparts2.cpp  # docs/lanes/roofparts1.md (その 2)
  test_roofmat1.cpp  # docs/lanes/roofmat1.md
  test_stair.cpp
  test_schedules.cpp
  test_command_api_files.cpp
  test_ifc_export.cpp
  test_exchange1.cpp  # docs/lanes/exchange1.md
  test_exchange2.cpp  # docs/lanes/exchange2.md
  test_exchange2_files.cpp  # docs/lanes/exchange2.md (second round)
  test_level_attachment.cpp
  test_wall_types.cpp
  test_structural_diagnostics.cpp
  test_structure_assist.cpp
  test_quarter_balance.cpp
  test_permit_small.cpp
  test_struct2.cpp
  test_timber_workflow.cpp
  test_frame_checks.cpp
  test_quantities.cpp
  test_follow.cpp
  test_grid.cpp
  test_levels.cpp
  test_collada.cpp
  test_skp.cpp
  test_surfaces.cpp
  test_curved_pushpull.cpp
  test_drawing.cpp
  test_ground_zones.cpp
  test_basement.cpp
  test_ventilation_basis.cpp
  test_ventilation_vent2.cpp
  test_fire_lane.cpp
  test_fire_draw_lane.cpp
  test_rules_fire.cpp
  test_smallfix4.cpp  # docs/lanes/smallfix4.md
  test_ventilation_calc.cpp
  test_drawsmall.cpp  # A2-2, A6-2 (docs/lanes/drawsmall.md)
  test_roof_layers.cpp  # A8-6, A3-4 (docs/lanes/rooflayers.md)
  test_kanabakari.cpp  # A6-6 (docs/lanes/kanabakari.md)
  test_work_grid.cpp  # C9-1 (docs/lanes/ux4.md)
  test_tenkaizu.cpp  # A6-6 展開図 (docs/lanes/kanabakari.md)
  test_rules_struct.cpp
  test_smallfix.cpp  # A8-7, A2-6, A2-4 (docs/lanes/smallfix.md)
  test_smallrules.cpp  # A1-5, A7-1, A2-4, A8-6 (docs/lanes/smallrules.md)
  test_owner_small.cpp  # A6-3, A8-8 (docs/lanes/owner-small.md)
  test_owner_small_roofing.cpp  # 屋根ふき材の種別 (docs/lanes/owner-small.md)
  test_region_layers.cpp  # 地域の層・世田谷区 (docs/lanes/region-layers.md)
  test_region2.cpp  # 地域の条例の照合 (docs/lanes/region2.md)
  test_kanto1.cpp  # 川崎市の地域データ (docs/lanes/kanto1.md)
  test_kanto2.cpp  # 相模原市・さいたま市・千葉市、市の中の区域 (docs/lanes/kanto2.md)
  test_kanto3.cpp  # 茨城・栃木・群馬と水戸市・宇都宮市・前橋市 (docs/lanes/kanto3.md)
  test_ordinance2.cpp  # 33 道府県の建築条例（がけ・路地状・隅切り・日影・角地） (docs/lanes/ordinance2.md)
  test_regionhiro.cpp  # 広島県・庄原市、省エネの地域区分・積雪の式・がけの上下 (docs/lanes/regionhiro.md)
  test_sash.cpp  # サッシのカタログ (docs/lanes/sash.md)
  test_fixtures.cpp  # 衛生器具 (docs/lanes/fixtures.md)
  test_mep.cpp  # 設備図 段 1 (docs/lanes/mep1.md)
  test_lighting.cpp  # 電灯・コンセント図 (docs/lanes/light1.md)
  test_persona3a.cpp  # lane persona3a (docs/lanes/persona3a.md)
  test_intake_lane.cpp  # 受付票・手数料算定表、付近見取図、採光の区分の推し (docs/lanes/intake.md)
  test_height2.cpp  # 令132条の区域・日影規制の対象 (docs/lanes/height2.md)
  test_trimedit.cpp  # lane trimedit: points on edges, trim / extend (docs/lanes/trimedit.md)
  test_mirror.cpp  # lane mirror: mirror, distribute, two-way array (docs/lanes/mirror.md)
  test_stretch_region.cpp  # lane stretch: stretch by a region (docs/lanes/stretch.md)
  test_intersect.cpp  # lane intersect: intersect faces, soften edges (docs/lanes/intersect.md)
  test_mcp_thick.cpp  # read-backs, place_openings at a point, list_devices (docs/lanes/mcp-thick.md)
  test_smalltools.cpp  # lane smalltools: interference check, selection helpers (docs/lanes/smalltools.md)
  test_energy_shading_rooms.cpp
  test_envelope_inputs.cpp  # docs/lanes/energy1.md
  test_envelope_performance.cpp  # docs/lanes/energy2b.md
  test_energy_web.cpp  # docs/lanes/energy4.md
  test_energy_house.cpp  # docs/lanes/energy5.md
  test_energy_house6.cpp  # docs/lanes/energy6.md
  test_envelope_energy3.cpp  # docs/lanes/energy3.md
  test_example_f.cpp
  test_site_fence.cpp  # docs/lanes/fence.md
  test_district_plan.cpp  # lane district
  test_district_papers.cpp  # lane district2
  test_smallfix8.cpp  # lane smallfix8 (docs/lanes/smallfix8.md)
  test_smallfix9.cpp  # lane smallfix9 (docs/lanes/smallfix9.md)
  test_visual1.cpp  # lane visual1 (docs/lanes/visual1.md)
  test_attachment_exemption.cpp  # 新3号の添付を要しない図書 (docs/lanes/smallfix7.md)
  test_ceiling.cpp  # 実施図の一式・天井伏図 (docs/lanes/ceiling1.md)
  test_workdraw.cpp  # lane workdraw1 (docs/lanes/workdraw1.md)
  test_exterior.cpp  # lane exterior1
  test_exterior3.cpp  # lane exterior3 (docs/lanes/exterior3.md)
  test_refcompare1.cpp  # docs/lanes/refcompare1.md
  test_refcompare2.cpp  # docs/lanes/refcompare2.md
  test_refcompare3.cpp  # docs/lanes/refcompare3.md
  test_refcompare4.cpp  # docs/lanes/refcompare4.md
  test_plainplan1.cpp  # docs/lanes/plainplan1.md
  test_detailrest2.cpp  # docs/lanes/detailrest2.md
  test_elevparts1.cpp  # docs/lanes/elevparts1.md
  test_drawfix2b.cpp  # docs/lanes/drawfix2.md
  test_drawfix3.cpp  # docs/lanes/drawfix3.md
  test_sashshape1.cpp  # docs/lanes/sashshape1.md
  test_sashmodel1.cpp  # docs/lanes/sashmodel1.md
  test_sashshape2.cpp  # docs/lanes/sashshape2.md
  test_sashshape3.cpp  # docs/lanes/sashshape3.md
  test_codereview17.cpp  # docs/lanes/codereview17.md
  test_drawfix4.cpp  # docs/lanes/drawfix4.md
  test_anchorseat1.cpp  # docs/lanes/anchorseat1.md
  test_basestd1.cpp  # docs/lanes/basestd1.md
  test_stairrail1.cpp  # docs/lanes/stairrail1.md
  test_roughopen1.cpp  # docs/lanes/roughopen1.md
  test_codereview18.cpp  # docs/lanes/codereview18.md
  test_worksafe1.cpp  # docs/lanes/worksafe1.md
  test_importfuzz1.cpp  # docs/lanes/importfuzz1.md
  test_codereview19.cpp  # docs/lanes/codereview19.md
  test_codereview20.cpp  # docs/lanes/codereview20.md
  test_decided1.cpp  # docs/lanes/decided1.md
  test_wronganswer1.cpp  # docs/lanes/wronganswer1.md
  test_within1.cpp  # docs/lanes/within1.md
  test_twozones1.cpp  # docs/lanes/twozones1.md
  test_blankwalk4.cpp  # docs/lanes/blankwalk4.md
  test_drawreview7.cpp  # docs/lanes/drawreview7c.md
  test_openair1.cpp  # docs/lanes/drawreview7b.md
  test_blankwalk5.cpp  # docs/lanes/blankwalk5.md
  test_blankwalk6.cpp  # docs/lanes/blankwalk6.md
  test_slopedends1.cpp
  test_outerface1.cpp  # docs/lanes/outerface1.md
  test_outerface2.cpp  # docs/lanes/outerface2.md
  test_outerdefault1.cpp  # docs/lanes/outerdefault1.md
  test_subfloor1.cpp  # docs/lanes/subfloor1.md
  test_frameends1.cpp  # docs/lanes/frameends1.md
  test_worklist1.cpp  # docs/lanes/worklist1.md
  test_detailrest3.cpp  # docs/lanes/detailrest3.md
  test_refcompare5_a.cpp test_refcompare5_b.cpp test_refcompare5_c.cpp test_refcompare5_d.cpp  # docs/lanes/refcompare5.md
  test_partialdetails.cpp  # lane exterior1
  test_plandetail.cpp  # 平面詳細図 (docs/lanes/plandetail.md)
  test_sitefix2.cpp  # lane sitefix2 (docs/lanes/sitefix2.md)
  test_precut1.cpp  # lane precut1 (docs/lanes/precut1.md)
  test_submitset.cpp  # 提出用・保存用の図面一式 (docs/lanes/submitset.md)
  test_report1.cpp  # 構造計算書の 1 冊 (docs/lanes/structurecalc.md)
  test_structaudit1_sill.cpp  # docs/lanes/structurecalc.md
  test_structaudit1_loads.cpp
  test_structaudit1_floor.cpp
  test_structaudit1_beam.cpp
  test_structaudit1_chain.cpp
  test_structaudit1_wall.cpp
  test_structaudit1_post.cpp
  test_structaudit1_found.cpp
  test_structaudit2_loads.cpp  # docs/lanes/structurecalc.md
  test_structaudit2_wall.cpp
  test_structaudit2_floor.cpp
  test_structaudit2_post.cpp
  test_structaudit2_beam.cpp
  test_structaudit2_sill.cpp
  test_structaudit2_found.cpp
  test_structaudit2_chain.cpp
  test_link1.cpp  # docs/lanes/structurecalc.md
  test_struct1.cpp  # docs/lanes/structurecalc.md
  test_structview1.cpp  # docs/lanes/structurecalc.md
  test_structfig1.cpp  # docs/lanes/structurecalc.md
  test_structaudit3.cpp  # docs/lanes/structurecalc.md
  test_structverify1.cpp  # docs/lanes/structurecalc.md
  test_structverify2.cpp test_structverify3.cpp  # docs/lanes/structurecalc.md
  test_structview2.cpp  # docs/lanes/structurecalc.md
  test_structwalk1.cpp  # docs/lanes/structurecalc.md
  test_structgui3.cpp  # docs/lanes/structurecalc.md
  test_closing_faces.cpp
  test_follow_me.cpp
  test_ux_gate1.cpp
  test_rhino3dm.cpp
  test_scenarios.cpp
  test_golden_sheets.cpp
)
set_source_files_properties(test_dxf.cpp test_golden_sheets.cpp test_handcheck1.cpp test_handcheck3.cpp PROPERTIES
  COMPILE_DEFINITIONS SBR_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
set_source_files_properties(test_frame_opening_side_columns.cpp test_dxffix1.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_guispeed2.cpp test_fuzz1.cpp test_fuzz2.cpp test_wronganswer1.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_framefix1.cpp test_frame_beam_supports.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_gable2.cpp test_beamend1.cpp test_loadsets1.cpp test_lowerfix2.cpp test_wallmove1.cpp test_schedules.cpp test_codereview14.cpp test_entrancefit1.cpp test_jointsheet1.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_smallfix10.cpp test_lawaudit3.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_housefix2.cpp test_plainelev1.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_bugfix1_examples.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_examplefix1.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_bugfix3.cpp test_persona4.cpp test_persona5.cpp test_readfix.cpp test_forms1.cpp test_forms2.cpp test_otherlaw1.cpp test_otherlaw2.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(ExampleHouse.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")  # lane perf4
set_source_files_properties(test_codereview18.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_shapes3.cpp test_houses3_made.cpp test_houses6.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_wallsafe1.cpp test_lawsafe1_examples.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_mep.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")  # lane mep1
set_source_files_properties(test_workset2.cpp test_codereview15.cpp test_openingfollow.cpp test_openingfollow2.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_source_files_properties(test_workset3.cpp test_workset4.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(sbr_core_tests PRIVATE sbr::core nlohmann_json::nlohmann_json GTest::gtest_main)
# Lane perfdrawings3: the hidden lines worked out in processes of their own (sbr_cli --hlr-job), when sbr_cli is built.
if(TARGET sbr_cli)
  add_dependencies(sbr_core_tests sbr_cli)
  set_source_files_properties(test_perfdrawings3.cpp test_perf5.cpp test_perf7.cpp test_drawspeed1.cpp PROPERTIES COMPILE_DEFINITIONS SBR_HLR_WORKER_PATH="$<TARGET_FILE:sbr_cli>")
  set_source_files_properties(test_importfuzz1.cpp PROPERTIES COMPILE_DEFINITIONS SBR_READ_WORKER_PATH="$<TARGET_FILE:sbr_cli>")
endif()
if(SBR_WITH_OPENNURBS)
  # The 3DM import report tests write their fixture with openNURBS itself.
  target_sources(sbr_core_tests PRIVATE test_rhino3dm_report.cpp)
  target_link_libraries(sbr_core_tests PRIVATE opennurbsStatic)
  target_compile_definitions(sbr_core_tests PRIVATE ON_CMAKE_BUILD)
  set_source_files_properties(test_exchange1.cpp PROPERTIES COMPILE_DEFINITIONS SBR_TEST_HAS_3DM)  # docs/lanes/exchange1.md
endif()

include(GoogleTest)
# Listing the tests starts the executable; on Windows runners loading the
# OCCT / Qt DLLs can exceed the 5 s default, so allow more time.
# Lane structview1: the 許容応力度計算's joined tests and the 直し案's alone, a quick build of its own (all of them are in sbr_core_tests too).
add_executable(sbr_struct_tests EXCLUDE_FROM_ALL test_structverify1.cpp test_structverify2.cpp test_structverify3.cpp test_structaudit3.cpp test_structfig1.cpp test_structload2.cpp test_structload1.cpp test_structcalc1.cpp test_structbase2.cpp test_structview1.cpp test_structview2.cpp test_structgui3.cpp test_structwalk1.cpp test_wallplan1.cpp test_link1.cpp test_struct1.cpp test_structaudit2_chain.cpp test_structural_diagnostics.cpp
  test_fix1.cpp test_fix2.cpp test_fix3.cpp)
target_link_libraries(sbr_struct_tests PRIVATE sbr::core nlohmann_json::nlohmann_json GTest::gtest_main)
gtest_discover_tests(sbr_core_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR} DISCOVERY_TIMEOUT 120)

if(SBR_BUILD_TOOLS)
  add_test(NAME phase0_cli
           COMMAND sbr_phase0 1000 2000 3000 ${CMAKE_CURRENT_BINARY_DIR}/phase0_box.step)
  set_tests_properties(phase0_cli PROPERTIES PASS_REGULAR_EXPRESSION "PHASE 0: PASS")

  # Headless scripting: 1 slab + 4 columns, saved and re-opened.
  add_test(NAME cli_script
           COMMAND sbr_cli --save ${CMAKE_CURRENT_BINARY_DIR}/cli_columns.sbr ${CMAKE_CURRENT_SOURCE_DIR}/data/columns.jsonl)
  add_test(NAME cli_reopen
           COMMAND ${CMAKE_COMMAND} -DCOMMAND=$<TARGET_FILE:sbr_cli>|--open|${CMAKE_CURRENT_BINARY_DIR}/cli_columns.sbr
                   -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/data/list_objects.jsonl
                   "-DEXPECT=\"name\":\"C1\".*\"name\":\"Slab\"|\"name\":\"Slab\".*\"name\":\"C1\""
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/RunWithInput.cmake)
  set_tests_properties(cli_reopen PROPERTIES DEPENDS cli_script)
  # Every entrance of the screen has its command, or says why not (docs/lanes/mcpgap1.md).
  find_package(Python3 COMPONENTS Interpreter QUIET)
  if(Python3_Interpreter_FOUND)
    add_test(NAME screen_commands
             COMMAND ${CMAKE_COMMAND} -E env PYTHONUTF8=1 ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_screen_commands.py ${PROJECT_SOURCE_DIR} $<TARGET_FILE:sbr_cli>)
  endif()
  if(Python3_Interpreter_FOUND)  # docs/lanes/decided1.md
    add_test(NAME step_names
             COMMAND ${CMAKE_COMMAND} -E env PYTHONUTF8=1 ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_step_names.py ${PROJECT_SOURCE_DIR})
  endif()
  # MCP over stdio (headless): initialize, list tools, call a tool.
  add_test(NAME mcp_headless_cli
           COMMAND ${CMAKE_COMMAND} -DCOMMAND=$<TARGET_FILE:sbr_cli>|--mcp
                   -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/data/mcp_session.jsonl
                   "-DEXPECT=\"protocolVersion\":\"2025-06-18\".*create_box.*\"isError\":false"
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/RunWithInput.cmake)
  # Lane sashmodel1: nothing but answers on stdout, whatever file is written (the STEP writer of the kernel talks).
  foreach(server cli mcp)
    if(TARGET sbr_${server})
      if(server STREQUAL "cli")
        set(way --mcp)
      else()
        set(way --headless)
      endif()
      add_test(NAME mcp_exports_quiet_${server}
               COMMAND ${CMAKE_COMMAND} -DCOMMAND=$<TARGET_FILE:sbr_${server}>|${way}
                       -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/data/mcp_exports.jsonl
                       "-DEXPECT=\"id\":2,.*\"id\":3,.*\"id\":4,.*\"id\":5,.*\"id\":6,"
                       "-DREJECT=^[^{]|\n[^{]|\"isError\":true"
                       -P ${CMAKE_CURRENT_SOURCE_DIR}/RunWithInput.cmake)
      set_tests_properties(mcp_exports_quiet_${server} PROPERTIES RESOURCE_LOCK mcp_exports_files)
    endif()
  endforeach()
  if(TARGET sbr_mcp)
    add_test(NAME mcp_headless
             COMMAND ${CMAKE_COMMAND} -DCOMMAND=$<TARGET_FILE:sbr_mcp>|--headless
                     -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/data/mcp_session.jsonl
                     "-DEXPECT=\"protocolVersion\":\"2025-06-18\".*create_box.*\"isError\":false"
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/RunWithInput.cmake)
  endif()
endif()

# End-to-end GUI test (needs a display; run under xvfb-run on headless CI).
if(SBR_BUILD_APP)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  # Raster-only widget tests run on Windows too, without an OCCT/OpenGL view.
  # GUI tests run on a real window system: X11 (Xvfb in CI) on Linux, the
  # desktop on Windows (CI: Mesa's software OpenGL, see .github/workflows).
  if(WIN32)
    set(SBR_GUI_QPA windows)
  else()
    set(SBR_GUI_QPA xcb)
  endif()
  add_executable(sbr_tool_palette_tests test_tool_palette.cpp ${PROJECT_SOURCE_DIR}/src/app/branding.qrc)
  set_target_properties(sbr_tool_palette_tests PROPERTIES AUTOMOC ON AUTORCC ON)
  target_link_libraries(sbr_tool_palette_tests PRIVATE sbr_ui Qt6::Test)
  foreach(scale IN ITEMS 1 1.5 2)
    string(REPLACE "." "_" scale_name "${scale}")
    add_test(NAME tool_palette_${scale_name} COMMAND sbr_tool_palette_tests)
    set_tests_properties(tool_palette_${scale_name} PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=${scale}")
  endforeach()

  add_executable(sbr_chatgpt_transport_tests test_chatgpt_transport.cpp)
  set_target_properties(sbr_chatgpt_transport_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_chatgpt_transport_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME chatgpt_transport COMMAND sbr_chatgpt_transport_tests)

  add_executable(sbr_geometry_exchange_gui_tests test_geometry_exchange_gui.cpp)
  set_target_properties(sbr_geometry_exchange_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_geometry_exchange_gui_tests PRIVATE sbr_ui Qt6::Test)
  if(SBR_WITH_OPENNURBS)
    target_compile_definitions(sbr_geometry_exchange_gui_tests PRIVATE SBR_TEST_HAS_3DM)
  endif()
  add_test(NAME gui_geometry_exchange COMMAND sbr_geometry_exchange_gui_tests)
  set_tests_properties(gui_geometry_exchange PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_stl_gui_tests test_stl_gui.cpp)
  set_target_properties(sbr_stl_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_stl_gui_tests PRIVATE sbr_ui Qt6::Test)
  add_test(NAME gui_stl_export COMMAND sbr_stl_gui_tests)
  set_tests_properties(gui_stl_export PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_energy_shading_rooms_gui_tests test_energy_shading_rooms_gui.cpp)  # A3-3, A3-5 (docs/lanes/energy2.md)
  set_target_properties(sbr_energy_shading_rooms_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_energy_shading_rooms_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_energy_shading_rooms COMMAND sbr_energy_shading_rooms_gui_tests)
  set_tests_properties(gui_energy_shading_rooms PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_envelope_inputs_gui_tests test_envelope_inputs_gui.cpp)  # A3-2 段1 (docs/lanes/energy1.md)
  set_target_properties(sbr_envelope_inputs_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_envelope_inputs_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_envelope_inputs COMMAND sbr_envelope_inputs_gui_tests)

  add_executable(sbr_route1_gui_tests test_route1_gui.cpp ExampleHouse.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_route1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_route1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json GTest::gtest)
  add_test(NAME gui_route1 COMMAND sbr_route1_gui_tests)
  set_tests_properties(gui_envelope_inputs PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ventilation_basis_gui_tests test_ventilation_basis_gui.cpp)  # A2-3 (docs/lanes/vent.md)
  set_target_properties(sbr_ventilation_basis_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ventilation_basis_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ventilation_basis COMMAND sbr_ventilation_basis_gui_tests)
  set_tests_properties(gui_ventilation_basis PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_fittings1_gui_tests test_fittings1_gui.cpp)  # docs/lanes/fittings1.md
  set_target_properties(sbr_fittings1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_fittings1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_fittings1 COMMAND sbr_fittings1_gui_tests)
  set_tests_properties(gui_fittings1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ventilation_vent2_gui_tests test_ventilation_vent2_gui.cpp)  # docs/lanes/vent2.md
  set_target_properties(sbr_ventilation_vent2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ventilation_vent2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ventilation_vent2 COMMAND sbr_ventilation_vent2_gui_tests)
  set_tests_properties(gui_ventilation_vent2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_fire_lane_gui_tests test_fire_lane_gui.cpp)  # A7-1, A8-7 (docs/lanes/fire.md)
  set_target_properties(sbr_fire_lane_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_fire_lane_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_fire_lane COMMAND sbr_fire_lane_gui_tests)
  set_tests_properties(gui_fire_lane PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_fire_draw_lane_gui_tests test_fire_draw_lane_gui.cpp)  # A8-6, A8-7 (docs/lanes/firedraw.md)
  set_target_properties(sbr_fire_draw_lane_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_fire_draw_lane_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_fire_draw_lane COMMAND sbr_fire_draw_lane_gui_tests)
  set_tests_properties(gui_fire_draw_lane PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_roof_layers_gui_tests test_roof_layers_gui.cpp)  # A8-6, A3-4 (docs/lanes/rooflayers.md)
  set_target_properties(sbr_roof_layers_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_roof_layers_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_roof_layers COMMAND sbr_roof_layers_gui_tests)
  set_tests_properties(gui_roof_layers PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_rules_fire_gui_tests test_rules_fire_gui.cpp)  # A7-1, A2-4 (docs/lanes/rules-fire.md)
  set_target_properties(sbr_rules_fire_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_rules_fire_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_rules_fire COMMAND sbr_rules_fire_gui_tests)
  set_tests_properties(gui_rules_fire PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_basement_gui_tests test_basement_gui.cpp)  # A4-4 (docs/lanes/basement.md)
  set_target_properties(sbr_basement_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_basement_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_basement COMMAND sbr_basement_gui_tests)
  set_tests_properties(gui_basement PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_region_layers_gui_tests test_region_layers_gui.cpp)  # 地域の層・世田谷区 (docs/lanes/region-layers.md)
  set_target_properties(sbr_region_layers_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_region_layers_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_region_layers COMMAND sbr_region_layers_gui_tests)
  set_tests_properties(gui_region_layers PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_region2_gui_tests test_region2_gui.cpp)  # 敷地の条例の条件 (docs/lanes/region2.md)
  set_target_properties(sbr_region2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_region2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_region2 COMMAND sbr_region2_gui_tests)
  set_tests_properties(gui_region2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_district_gui_tests test_district_gui.cpp)  # 地区計画・建築協定 (docs/lanes/district.md)
  set_target_properties(sbr_district_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_district_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_district COMMAND sbr_district_gui_tests)
  set_tests_properties(gui_district PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_smallfix7_gui_tests test_smallfix7_gui.cpp)  # 新3号の添付を要しない図書 (docs/lanes/smallfix7.md)
  set_target_properties(sbr_smallfix7_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_smallfix7_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_smallfix7 COMMAND sbr_smallfix7_gui_tests)
  set_tests_properties(gui_smallfix7 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_smallfix8_gui_tests test_smallfix8_gui.cpp)  # 建具なし・照合のタブの戻り (docs/lanes/smallfix8.md)
  set_target_properties(sbr_smallfix8_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_smallfix8_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_smallfix8 COMMAND sbr_smallfix8_gui_tests)
  set_tests_properties(gui_smallfix8 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_visual1_gui_tests test_visual1_gui.cpp)  # 重ねて見せる (docs/lanes/visual1.md)
  set_target_properties(sbr_visual1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_visual1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_visual1 COMMAND sbr_visual1_gui_tests)
  set_tests_properties(gui_visual1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_kanto1_gui_tests test_kanto1_gui.cpp)  # 川崎市の地域データ (docs/lanes/kanto1.md)
  set_target_properties(sbr_kanto1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_kanto1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_kanto1 COMMAND sbr_kanto1_gui_tests)
  set_tests_properties(gui_kanto1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_kanto2_gui_tests test_kanto2_gui.cpp)  # 市の中の区域 (docs/lanes/kanto2.md)
  set_target_properties(sbr_kanto2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_kanto2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_kanto2 COMMAND sbr_kanto2_gui_tests)
  set_tests_properties(gui_kanto2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_kanto3_gui_tests test_kanto3_gui.cpp)  # 前橋市の積雪の区域・未確認の言葉 (docs/lanes/kanto3.md)
  set_target_properties(sbr_kanto3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_kanto3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_kanto3 COMMAND sbr_kanto3_gui_tests)
  set_tests_properties(gui_kanto3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_region2b_gui_tests test_region2b_gui.cpp)  # 敷地の条例の条件の「地域の値の候補」 (docs/lanes/region2.md 2 本目)
  set_target_properties(sbr_region2b_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_region2b_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_region2b COMMAND sbr_region2b_gui_tests)
  set_tests_properties(gui_region2b PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_regionhiro_gui_tests test_regionhiro_gui.cpp)  # 庄原市の地域の値・敷地の標高・がけの上下 (docs/lanes/regionhiro.md)
  set_target_properties(sbr_regionhiro_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_regionhiro_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_regionhiro COMMAND sbr_regionhiro_gui_tests)
  set_tests_properties(gui_regionhiro PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_sash_gui_tests test_sash_gui.cpp)  # サッシを選ぶ (docs/lanes/sash.md)
  set_target_properties(sbr_sash_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_sash_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_sash COMMAND sbr_sash_gui_tests)
  set_tests_properties(gui_sash PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_fixtures_gui_tests test_fixtures_gui.cpp)  # 水回りの器具を置く (docs/lanes/fixtures.md)
  set_target_properties(sbr_fixtures_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_fixtures_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_fixtures COMMAND sbr_fixtures_gui_tests)
  set_tests_properties(gui_fixtures PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_lighting_gui_tests test_lighting_gui.cpp)  # 照明・電気を置く、室からの案 (docs/lanes/light1.md)
  set_target_properties(sbr_lighting_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_lighting_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_lighting COMMAND sbr_lighting_gui_tests)
  set_tests_properties(gui_lighting PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_persona3a_gui_tests test_persona3a_gui.cpp)  # バルコニーの防水・排水、建具の符号の固定 (docs/lanes/persona3a.md)
  set_target_properties(sbr_persona3a_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_persona3a_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_persona3a COMMAND sbr_persona3a_gui_tests)
  set_tests_properties(gui_persona3a PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_energyfix_gui_tests test_energyfix_gui.cpp)  # 排煙（無窓の扱い）の入力 (docs/lanes/energyfix.md)
  set_target_properties(sbr_energyfix_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_energyfix_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_energyfix COMMAND sbr_energyfix_gui_tests)
  set_tests_properties(gui_energyfix PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_energyext_gui_tests test_energyext_gui.cpp)  # 床・基礎壁の外気に接する部分 (docs/lanes/energyext.md)
  set_target_properties(sbr_energyext_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_energyext_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_energyext COMMAND sbr_energyext_gui_tests)
  set_tests_properties(gui_energyext PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_draw4_examples test_draw4_examples.cpp)  # 例題の写しの点検と絵 (docs/lanes/draw4.md)
  target_link_libraries(sbr_draw4_examples PRIVATE sbr_ui nlohmann_json::nlohmann_json)
  set_source_files_properties(test_draw4_examples.cpp PROPERTIES COMPILE_DEFINITIONS SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_executable(sbr_septic_gui_tests test_septic_gui.cpp)  # 浄化槽 (docs/lanes/septic.md)
  set_target_properties(sbr_septic_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_septic_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_septic COMMAND sbr_septic_gui_tests)
  set_tests_properties(gui_septic PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_intake_lane_gui_tests test_intake_lane_gui.cpp)  # 受付票の突き合わせ・付近見取図・採光の推し (docs/lanes/intake.md)
  set_target_properties(sbr_intake_lane_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_intake_lane_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_intake_lane COMMAND sbr_intake_lane_gui_tests)
  set_tests_properties(gui_intake_lane PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_height2_gui_tests test_height2_gui.cpp)  # 令132条の区域・日影規制 (docs/lanes/height2.md)
  set_target_properties(sbr_height2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_height2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_height2 COMMAND sbr_height2_gui_tests)
  set_tests_properties(gui_height2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ventilation_calc_gui_tests test_ventilation_calc_gui.cpp)  # A2-6 (docs/lanes/vent3.md)
  set_target_properties(sbr_ventilation_calc_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ventilation_calc_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ventilation_calc COMMAND sbr_ventilation_calc_gui_tests)
  set_tests_properties(gui_ventilation_calc PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ui_driver_gui_tests test_ui_driver_gui.cpp)  # docs/407 (ui_list on long Japanese texts)
  set_target_properties(sbr_ui_driver_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ui_driver_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ui_driver COMMAND sbr_ui_driver_gui_tests)
  set_tests_properties(gui_ui_driver PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_hfinish_gui_tests test_hfinish_gui.cpp)  # lane hfinish (docs/406 その 11 の 1)
  set_target_properties(sbr_hfinish_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_hfinish_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_hfinish COMMAND sbr_hfinish_gui_tests)
  set_tests_properties(gui_hfinish PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_hdraw_gui_tests test_hdraw_gui.cpp)  # lane hdraw (docs/439)
  set_target_properties(sbr_hdraw_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_hdraw_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_hdraw COMMAND sbr_hdraw_gui_tests)
  set_tests_properties(gui_hdraw PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_layout_gui_tests test_layout_gui.cpp)  # lane layout (docs/406 その 14 の 3)
  set_target_properties(sbr_layout_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_layout_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_layout COMMAND sbr_layout_gui_tests)
  set_tests_properties(gui_layout PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_f6_gui_tests test_f6_gui.cpp)  # lane f6 (docs/428 F6)
  set_target_properties(sbr_f6_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_f6_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_f6 COMMAND sbr_f6_gui_tests)
  set_tests_properties(gui_f6 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  # docs/lanes/exchange2.md: files saved, recovered and written out.
  add_executable(sbr_exchange2_gui_tests test_exchange2_gui.cpp)
  set_target_properties(sbr_exchange2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_exchange2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_exchange2 COMMAND sbr_exchange2_gui_tests)
  set_tests_properties(gui_exchange2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_worksafe1_gui_tests test_worksafe1_gui.cpp)  # docs/lanes/worksafe1.md
  set_target_properties(sbr_worksafe1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_worksafe1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_worksafe1 COMMAND sbr_worksafe1_gui_tests)
  set_tests_properties(gui_worksafe1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_viewtext_gui_tests test_viewtext_gui.cpp)  # docs/lanes/base522.md
  set_target_properties(sbr_viewtext_gui_tests PROPERTIES AUTOMOC ON)
  target_compile_definitions(sbr_viewtext_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  target_link_libraries(sbr_viewtext_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_viewtext COMMAND sbr_viewtext_gui_tests)
  set_tests_properties(gui_viewtext PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_importfuzz1_gui_tests test_importfuzz1_gui.cpp)  # docs/lanes/importfuzz1.md
  set_target_properties(sbr_importfuzz1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_importfuzz1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  if(TARGET sbr_cli)
    add_dependencies(sbr_importfuzz1_gui_tests sbr_cli)
    target_compile_definitions(sbr_importfuzz1_gui_tests PRIVATE SBR_READ_WORKER_PATH="$<TARGET_FILE:sbr_cli>")
  endif()
  add_test(NAME gui_importfuzz1 COMMAND sbr_importfuzz1_gui_tests)
  set_tests_properties(gui_importfuzz1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  # Every sheet of a set as PDF, DXF and JWW, to be read by other programs (tools/exchange/check_sheets.py). Built when asked for.
  add_executable(sbr_write_sheets EXCLUDE_FROM_ALL ${PROJECT_SOURCE_DIR}/tools/exchange/write_sheets.cpp)
  target_link_libraries(sbr_write_sheets PRIVATE sbr_ui nlohmann_json::nlohmann_json)
  add_executable(sbr_drawhub_gui_tests test_drawhub_gui.cpp)  # lane drawhub (docs/lanes/drawhub.md)
  set_target_properties(sbr_drawhub_gui_tests PROPERTIES AUTOMOC ON)
  target_compile_definitions(sbr_drawhub_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")  # lane twozones1: an example read
  target_link_libraries(sbr_drawhub_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_drawhub COMMAND sbr_drawhub_gui_tests)
  set_tests_properties(gui_drawhub PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_report1_gui_tests test_report1_gui.cpp)  # lane report1 (docs/lanes/structurecalc.md)
  set_target_properties(sbr_report1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_report1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_report1 COMMAND sbr_report1_gui_tests)
  set_tests_properties(gui_report1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ceiling_gui_tests test_ceiling_gui.cpp)  # lane ceiling1 (docs/lanes/ceiling1.md)
  set_target_properties(sbr_ceiling_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ceiling_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ceiling COMMAND sbr_ceiling_gui_tests)
  set_tests_properties(gui_ceiling PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_permitspeed_gui_tests test_permitspeed_gui.cpp)  # lane permitspeed (docs/lanes/permitspeed.md)
  set_target_properties(sbr_permitspeed_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_permitspeed_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_permitspeed COMMAND sbr_permitspeed_gui_tests)
  set_tests_properties(gui_permitspeed PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_effects1_gui_tests test_effects1_gui.cpp)  # docs/lanes/effects1.md
  set_target_properties(sbr_effects1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_effects1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_effects1 COMMAND sbr_effects1_gui_tests)
  set_tests_properties(gui_effects1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_guispeed1_gui_tests test_guispeed1_gui.cpp)  # lane guispeed1 (docs/lanes/guispeed1.md)
  set_target_properties(sbr_guispeed1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_guispeed1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_guispeed1 COMMAND sbr_guispeed1_gui_tests)
  set_tests_properties(gui_guispeed1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_guispeed2_gui_tests test_guispeed2_gui.cpp)  # lane guispeed2 (docs/lanes/guispeed2.md)
  set_target_properties(sbr_guispeed2_gui_tests PROPERTIES AUTOMOC ON)
  target_compile_definitions(sbr_guispeed2_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  target_link_libraries(sbr_guispeed2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_guispeed2 COMMAND sbr_guispeed2_gui_tests)
  set_tests_properties(gui_guispeed2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_perfviewport_gui_tests test_perfviewport_gui.cpp)  # lane perfviewport (docs/lanes/perfviewport.md)
  set_target_properties(sbr_perfviewport_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_perfviewport_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_perfviewport COMMAND sbr_perfviewport_gui_tests)
  set_tests_properties(gui_perfviewport PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_perfdrawings_gui_tests test_perfdrawings_gui.cpp)  # lane perfdrawings (docs/lanes/perfdrawings.md)
  set_target_properties(sbr_perfdrawings_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_perfdrawings_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_perfdrawings COMMAND sbr_perfdrawings_gui_tests)
  set_tests_properties(gui_perfdrawings PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_perfdrawings2_gui_tests test_perfdrawings2_gui.cpp)  # lane perfdrawings2 (docs/lanes/perfdrawings2.md)
  set_target_properties(sbr_perfdrawings2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_perfdrawings2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_perfdrawings2 COMMAND sbr_perfdrawings2_gui_tests)
  set_tests_properties(gui_perfdrawings2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_drawsmall_gui_tests test_drawsmall_gui.cpp)  # A2-2, A6-2 (docs/lanes/drawsmall.md)
  set_target_properties(sbr_drawsmall_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_drawsmall_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_drawsmall COMMAND sbr_drawsmall_gui_tests)
  set_tests_properties(gui_drawsmall PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_kanabakari_gui_tests test_kanabakari_gui.cpp)  # A6-6 (docs/lanes/kanabakari.md)
  set_target_properties(sbr_kanabakari_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_kanabakari_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_kanabakari COMMAND sbr_kanabakari_gui_tests)
  set_tests_properties(gui_kanabakari PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_finishspec1_gui_tests test_finishspec1_gui.cpp)  # docs/lanes/finishspec1.md
  set_target_properties(sbr_finishspec1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_finishspec1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_finishspec1 COMMAND sbr_finishspec1_gui_tests)
  set_tests_properties(gui_finishspec1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_interior1_gui_tests test_interior1_gui.cpp)  # docs/lanes/interior1.md
  set_target_properties(sbr_interior1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_interior1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_interior1 COMMAND sbr_interior1_gui_tests)
  set_tests_properties(gui_interior1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_fitout1_gui_tests test_fitout1_gui.cpp)  # docs/lanes/fitout1.md
  set_target_properties(sbr_fitout1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_fitout1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_fitout1 COMMAND sbr_fitout1_gui_tests)
  set_tests_properties(gui_fitout1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_furniture1_gui_tests test_furniture1_gui.cpp)  # docs/lanes/furniture1.md
  set_target_properties(sbr_furniture1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_furniture1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_furniture1 COMMAND sbr_furniture1_gui_tests)
  set_tests_properties(gui_furniture1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_frameinputs_gui_tests test_frameinputs_gui.cpp)  # docs/lanes/frameinputs.md
  set_target_properties(sbr_frameinputs_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_frameinputs_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_frameinputs COMMAND sbr_frameinputs_gui_tests)
  set_tests_properties(gui_frameinputs PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_handfix_gui_tests test_handfix_gui.cpp)  # docs/lanes/handfix.md
  set_target_properties(sbr_handfix_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_handfix_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_handfix COMMAND sbr_handfix_gui_tests)
  set_tests_properties(gui_handfix PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_smallfix10_gui_tests test_smallfix10_gui.cpp)  # docs/lanes/smallfix10.md
  set_target_properties(sbr_smallfix10_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_smallfix10_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_smallfix10 COMMAND sbr_smallfix10_gui_tests)
  set_tests_properties(gui_smallfix10 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_nobori1_gui_tests test_nobori1_gui.cpp)  # docs/lanes/nobori1.md
  set_target_properties(sbr_nobori1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_nobori1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_nobori1 COMMAND sbr_nobori1_gui_tests)
  set_tests_properties(gui_nobori1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_nobori2_gui_tests test_nobori2_gui.cpp)  # docs/lanes/nobori2.md
  set_target_properties(sbr_nobori2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_nobori2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_nobori2 COMMAND sbr_nobori2_gui_tests)
  set_tests_properties(gui_nobori2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_nobori3_gui_tests test_nobori3_gui.cpp)  # docs/lanes/nobori3.md
  set_target_properties(sbr_nobori3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_nobori3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_nobori3 COMMAND sbr_nobori3_gui_tests)
  set_tests_properties(gui_nobori3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_nobori4_gui_tests test_nobori4_gui.cpp)  # docs/lanes/nobori4.md
  set_target_properties(sbr_nobori4_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_nobori4_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_nobori4 COMMAND sbr_nobori4_gui_tests)
  set_tests_properties(gui_nobori4 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_frame_beam_supports_gui_tests test_frame_beam_supports_gui.cpp)  # A1-15 (docs/lanes/struct3.md)
  set_target_properties(sbr_frame_beam_supports_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_frame_beam_supports_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_frame_beam_supports COMMAND sbr_frame_beam_supports_gui_tests)
  set_tests_properties(gui_frame_beam_supports PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_frame_opening_side_columns_gui_tests test_frame_opening_side_columns_gui.cpp)  # A1-11 (docs/lanes/opening-columns.md)
  set_target_properties(sbr_frame_opening_side_columns_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_frame_opening_side_columns_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_frame_opening_side_columns COMMAND sbr_frame_opening_side_columns_gui_tests)
  set_tests_properties(gui_frame_opening_side_columns PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_gridframe_gui_tests test_gridframe_gui.cpp)  # docs/lanes/gridframe.md
  set_target_properties(sbr_gridframe_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_gridframe_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_gridframe COMMAND sbr_gridframe_gui_tests)
  set_tests_properties(gui_gridframe PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_frame_lshape_gui_tests test_frame_lshape_gui.cpp)  # C2-5 (docs/lanes/lshape.md)
  set_target_properties(sbr_frame_lshape_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_frame_lshape_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_frame_lshape COMMAND sbr_frame_lshape_gui_tests)
  set_tests_properties(gui_frame_lshape PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ownerans1_gui_tests test_ownerans1_gui.cpp)  # docs/lanes/ownerans1.md
  set_target_properties(sbr_ownerans1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ownerans1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ownerans1 COMMAND sbr_ownerans1_gui_tests)
  set_tests_properties(gui_ownerans1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_frame_roof_fit_gui_tests test_frame_roof_fit_gui.cpp)  # C2-5 (docs/lanes/frame-roof.md)
  set_target_properties(sbr_frame_roof_fit_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_frame_roof_fit_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_frame_roof_fit COMMAND sbr_frame_roof_fit_gui_tests)
  add_executable(sbr_supports2_gui_tests test_supports2_gui.cpp)  # docs/lanes/supports2.md
  set_target_properties(sbr_supports2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_supports2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_supports2 COMMAND sbr_supports2_gui_tests)
  set_tests_properties(gui_supports2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_beam2_gui_tests test_beam2_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_beam2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_beam2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_beam2 COMMAND sbr_beam2_gui_tests)
  set_tests_properties(gui_beam2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_windbeam1_gui_tests test_windbeam1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_windbeam1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_windbeam1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_windbeam1 COMMAND sbr_windbeam1_gui_tests)
  set_tests_properties(gui_windbeam1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_member1_gui_tests test_member1_gui.cpp)  # docs/lanes/member1.md
  set_target_properties(sbr_member1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_member1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_member1 COMMAND sbr_member1_gui_tests)
  set_tests_properties(gui_member1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_joint1_gui_tests test_joint1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_joint1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_joint1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_joint1 COMMAND sbr_joint1_gui_tests)
  set_tests_properties(gui_joint1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_sill1_gui_tests test_sill1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_sill1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_sill1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_sill1 COMMAND sbr_sill1_gui_tests)
  set_tests_properties(gui_sill1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_post2_gui_tests test_post2_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_post2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_post2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_post2 COMMAND sbr_post2_gui_tests)
  set_tests_properties(gui_post2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_link1_gui_tests test_link1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_link1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_link1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_link1 COMMAND sbr_link1_gui_tests)
  set_tests_properties(gui_link1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_structview1_gui_tests test_structview1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_structview1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_structview1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_structview1 COMMAND sbr_structview1_gui_tests)
  set_tests_properties(gui_structview1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_structview2_gui_tests test_structview2_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_structview2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_structview2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_structview2 COMMAND sbr_structview2_gui_tests)
  set_tests_properties(gui_structview2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_structgui3_gui_tests test_structgui3_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_structgui3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_structgui3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_structgui3 COMMAND sbr_structgui3_gui_tests)
  set_tests_properties(gui_structgui3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_structwalk1_gui_tests test_structwalk1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_structwalk1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_structwalk1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_structwalk1 COMMAND sbr_structwalk1_gui_tests)
  set_tests_properties(gui_structwalk1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_eave1_gui_tests test_eave1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_eave1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_eave1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_eave1 COMMAND sbr_eave1_gui_tests)
  set_tests_properties(gui_eave1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_beamcheck_gui_tests test_beamcheck_gui.cpp)  # docs/lanes/beamcheck.md
  set_target_properties(sbr_beamcheck_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_beamcheck_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_beamcheck COMMAND sbr_beamcheck_gui_tests)
  set_tests_properties(gui_beamcheck PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ground2_gui_tests test_ground2_gui.cpp)  # docs/lanes/ground2.md
  set_target_properties(sbr_ground2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ground2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ground2 COMMAND sbr_ground2_gui_tests)
  set_tests_properties(gui_ground2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ground3_gui_tests test_ground3_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_ground3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ground3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ground3 COMMAND sbr_ground3_gui_tests)
  set_tests_properties(gui_ground3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_fbeam1_gui_tests test_fbeam1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_fbeam1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_fbeam1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_fbeam1 COMMAND sbr_fbeam1_gui_tests)
  set_tests_properties(gui_fbeam1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_loads_gui_tests test_loads_gui.cpp)  # docs/lanes/loads.md
  set_target_properties(sbr_loads_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_loads_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_loads COMMAND sbr_loads_gui_tests)
  add_executable(sbr_bearingwall_gui_tests test_bearingwall_gui.cpp)  # docs/lanes/bearingwall.md (M-5)
  set_target_properties(sbr_bearingwall_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_bearingwall_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_bearingwall COMMAND sbr_bearingwall_gui_tests)
  set_tests_properties(gui_bearingwall PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_facepanel_gui_tests test_facepanel_gui.cpp)  # docs/lanes/facepanel.md (M-7)
  set_target_properties(sbr_facepanel_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_facepanel_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_facepanel COMMAND sbr_facepanel_gui_tests)
  set_tests_properties(gui_facepanel PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_wallrates_gui_tests test_wallrates_gui.cpp)  # docs/lanes/wallrates.md
  set_target_properties(sbr_wallrates_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_wallrates_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_wallrates COMMAND sbr_wallrates_gui_tests)
  set_tests_properties(gui_wallrates PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_wallasd1_gui_tests test_wallasd1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_wallasd1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_wallasd1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_wallasd1 COMMAND sbr_wallasd1_gui_tests)
  set_tests_properties(gui_wallasd1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_wallframe_gui_tests test_wallframe_gui.cpp)  # docs/lanes/wallframe.md (M-6)
  set_target_properties(sbr_wallframe_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_wallframe_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_wallframe COMMAND sbr_wallframe_gui_tests)
  set_tests_properties(gui_wallframe PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_sitefix1b_gui_tests test_sitefix1b_gui.cpp)  # docs/lanes/sitefix1b.md
  set_target_properties(sbr_sitefix1b_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_sitefix1b_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_sitefix1b COMMAND sbr_sitefix1b_gui_tests)
  set_tests_properties(gui_sitefix1b PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_roofux1fix_gui_tests test_roofux1fix_gui.cpp)  # docs/lanes/roofux1fix.md
  set_target_properties(sbr_roofux1fix_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_roofux1fix_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_roofux1fix COMMAND sbr_roofux1fix_gui_tests)
  set_tests_properties(gui_roofux1fix PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_sameid1_gui_tests test_sameid1_gui.cpp)  # docs/lanes/sameid1.md
  set_target_properties(sbr_sameid1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_sameid1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_sameid1 COMMAND sbr_sameid1_gui_tests)
  set_tests_properties(gui_sameid1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_roofmat1_gui_tests test_roofmat1_gui.cpp)  # docs/lanes/roofmat1.md
  set_target_properties(sbr_roofmat1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_roofmat1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_roofmat1 COMMAND sbr_roofmat1_gui_tests)
  set_tests_properties(gui_roofmat1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_uifuzz1_gui_tests test_uifuzz1_gui.cpp)  # docs/lanes/uifuzz1.md
  set_target_properties(sbr_uifuzz1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uifuzz1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_uifuzz1 COMMAND sbr_uifuzz1_gui_tests)
  set_tests_properties(gui_uifuzz1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")

  add_executable(sbr_memgrow1_gui_tests test_memgrow1_gui.cpp)  # docs/lanes/memgrow1.md
  set_target_properties(sbr_memgrow1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_memgrow1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_memgrow1 COMMAND sbr_memgrow1_gui_tests)
  set_tests_properties(gui_memgrow1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  add_executable(sbr_uxwalk3_gui_tests test_uxwalk3_gui.cpp)  # docs/lanes/uxwalk3.md
  set_target_properties(sbr_uxwalk3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uxwalk3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_uxwalk3 COMMAND sbr_uxwalk3_gui_tests)
  set_tests_properties(gui_uxwalk3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_blankwalk1_gui_tests test_blankwalk1_gui.cpp)  # docs/lanes/blankwalk1.md
  set_target_properties(sbr_blankwalk1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_blankwalk1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_blankwalk1 COMMAND sbr_blankwalk1_gui_tests)
  set_tests_properties(gui_blankwalk1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_blankwalk2_gui_tests test_blankwalk2_gui.cpp)  # docs/lanes/blankwalk2.md
  set_target_properties(sbr_blankwalk2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_blankwalk2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_blankwalk2 COMMAND sbr_blankwalk2_gui_tests)
  set_tests_properties(gui_blankwalk2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_blankwalk4_gui_tests test_blankwalk4_gui.cpp)  # docs/lanes/blankwalk4.md
  set_target_properties(sbr_blankwalk4_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_blankwalk4_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_blankwalk4 COMMAND sbr_blankwalk4_gui_tests)
  set_tests_properties(gui_blankwalk4 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_blankwalk6_gui_tests test_blankwalk6_gui.cpp)  # docs/lanes/blankwalk6.md
  set_target_properties(sbr_blankwalk6_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_blankwalk6_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_blankwalk6 COMMAND sbr_blankwalk6_gui_tests)
  set_tests_properties(gui_blankwalk6 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_blankwalk5_gui_tests test_blankwalk5_gui.cpp)  # docs/lanes/blankwalk5.md
  set_target_properties(sbr_blankwalk5_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_blankwalk5_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_blankwalk5 COMMAND sbr_blankwalk5_gui_tests)
  set_tests_properties(gui_blankwalk5 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_uifix3_gui_tests test_uifix3_gui.cpp)  # docs/lanes/uifix3.md
  set_target_properties(sbr_uifix3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uifix3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_uifix3 COMMAND sbr_uifix3_gui_tests)
  set_tests_properties(gui_uifix3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_fix1_gui_tests test_fix1_gui.cpp)  # docs/lanes/fix1.md
  set_target_properties(sbr_fix1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_fix1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_fix1 COMMAND sbr_fix1_gui_tests)
  set_tests_properties(gui_fix1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_fix3_gui_tests test_fix3_gui.cpp)  # docs/lanes/fix3.md
  set_target_properties(sbr_fix3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_fix3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_fix3 COMMAND sbr_fix3_gui_tests)
  set_tests_properties(gui_fix3 PROPERTIES LABELS gui RUN_SERIAL ON ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_floor1_gui_tests test_floor1_gui.cpp)  # docs/lanes/structurecalc.md
  set_target_properties(sbr_floor1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_floor1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_floor1 COMMAND sbr_floor1_gui_tests)
  set_tests_properties(gui_floor1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_lw1_gui_tests test_lw1_gui.cpp)  # docs/lanes/lw1.md
  set_target_properties(sbr_lw1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_lw1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_lw1 COMMAND sbr_lw1_gui_tests)
  set_tests_properties(gui_lw1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_seismic1_gui_tests test_seismic1_gui.cpp)  # docs/lanes/seismic1.md
  set_target_properties(sbr_seismic1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_seismic1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_seismic1 COMMAND sbr_seismic1_gui_tests)
  set_tests_properties(gui_seismic1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_wind1_gui_tests test_wind1_gui.cpp)  # docs/lanes/wind1.md
  set_target_properties(sbr_wind1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_wind1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_wind1 COMMAND sbr_wind1_gui_tests)
  set_tests_properties(gui_wind1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_sway1_gui_tests test_sway1_gui.cpp)  # docs/lanes/sway1.md
  set_target_properties(sbr_sway1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_sway1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_sway1 COMMAND sbr_sway1_gui_tests)
  set_tests_properties(gui_sway1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_layout1_gui_tests test_layout1_gui.cpp)  # docs/lanes/layout1.md
  set_target_properties(sbr_layout1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_layout1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_layout1 COMMAND sbr_layout1_gui_tests)
  set_tests_properties(gui_layout1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_gui2_gui_tests test_gui2_gui.cpp)  # docs/lanes/gui2.md (docs/453 §2.3)
  set_target_properties(sbr_gui2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_gui2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_gui2 COMMAND sbr_gui2_gui_tests)
  set_tests_properties(gui_gui2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_wallmove1_gui_tests test_wallmove1_gui.cpp)  # docs/lanes/wallmove1.md
  set_target_properties(sbr_wallmove1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_wallmove1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_wallmove1_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME gui_wallmove1 COMMAND sbr_wallmove1_gui_tests)
  set_tests_properties(gui_wallmove1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_uiwin1_gui_tests test_uiwin1_gui.cpp)  # docs/lanes/uiwin1.md
  set_target_properties(sbr_uiwin1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uiwin1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_uiwin1_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  foreach(part 1 2)  # lane structfix1: longer than Qt lets one run on CI: two that run on their own (its main)
    add_test(NAME gui_uiwin1_${part} COMMAND sbr_uiwin1_gui_tests)
    set_tests_properties(gui_uiwin1_${part} PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA};SBR_UIWIN1_PART=${part}")
  endforeach()
  add_executable(sbr_uiwin5_gui_tests test_uiwin5_gui.cpp)  # docs/lanes/uiwin5.md
  set_target_properties(sbr_uiwin5_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uiwin5_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_uiwin5_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME gui_uiwin5 COMMAND sbr_uiwin5_gui_tests)
  set_tests_properties(gui_uiwin5 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_openingfollow_gui_tests test_openingfollow_gui.cpp)  # docs/lanes/guide2.md (3 回目)
  set_target_properties(sbr_openingfollow_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_openingfollow_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_openingfollow_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME gui_openingfollow COMMAND sbr_openingfollow_gui_tests)
  set_tests_properties(gui_openingfollow PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_guide2_gui_tests test_guide2_gui.cpp)  # docs/lanes/guide2.md
  set_target_properties(sbr_guide2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_guide2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_guide2_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME gui_guide2 COMMAND sbr_guide2_gui_tests)
  set_tests_properties(gui_guide2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_gui3_gui_tests test_gui3_gui.cpp)  # docs/lanes/gui3.md
  set_target_properties(sbr_gui3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_gui3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_gui3 COMMAND sbr_gui3_gui_tests)
  set_tests_properties(gui_gui3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_bugfix3_gui_tests test_bugfix3_gui.cpp)  # docs/lanes/bugfix3.md (2, 21, 28)
  set_target_properties(sbr_bugfix3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_bugfix3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_bugfix3 COMMAND sbr_bugfix3_gui_tests)
  set_tests_properties(gui_bugfix3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_guifix4_gui_tests test_guifix4_gui.cpp)  # docs/lanes/guifix4.md
  set_target_properties(sbr_guifix4_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_guifix4_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_guifix4 COMMAND sbr_guifix4_gui_tests)
  set_tests_properties(gui_guifix4 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_persona1b_gui_tests test_persona1b_gui.cpp)  # docs/lanes/persona1b.md
  set_target_properties(sbr_persona1b_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_persona1b_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_persona1b COMMAND sbr_persona1b_gui_tests)
  set_tests_properties(gui_persona1b PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_frame238_gui_tests test_frame238_gui.cpp)  # docs/lanes/frame238.md (B)
  set_target_properties(sbr_frame238_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_frame238_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_frame238 COMMAND sbr_frame238_gui_tests)
  set_tests_properties(gui_frame238 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_table_columns_gui_tests test_table_columns_gui.cpp)  # docs/lanes/uifix.md
  set_target_properties(sbr_table_columns_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_table_columns_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_table_columns COMMAND sbr_table_columns_gui_tests)
  set_tests_properties(gui_table_columns PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  set_tests_properties(gui_loads PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  set_tests_properties(gui_frame_roof_fit PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_rules_struct_gui_tests test_rules_struct_gui.cpp)  # A2-6 運転点 (docs/lanes/rules-struct.md)
  set_target_properties(sbr_rules_struct_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_rules_struct_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_rules_struct COMMAND sbr_rules_struct_gui_tests)
  set_tests_properties(gui_rules_struct PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_smallfix_gui_tests test_smallfix_gui.cpp)  # A2-4, A2-6 (docs/lanes/smallfix.md)
  set_target_properties(sbr_smallfix_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_smallfix_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_smallfix COMMAND sbr_smallfix_gui_tests)
  set_tests_properties(gui_smallfix PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_smallfix4_gui_tests test_smallfix4_gui.cpp)  # docs/lanes/smallfix4.md
  set_target_properties(sbr_smallfix4_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_smallfix4_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_smallfix4 COMMAND sbr_smallfix4_gui_tests)
  set_tests_properties(gui_smallfix4 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_pile3_gui_tests test_pile3_gui.cpp)  # docs/lanes/pile3.md
  set_target_properties(sbr_pile3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_pile3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_pile3 COMMAND sbr_pile3_gui_tests)
  set_tests_properties(gui_pile3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_partdetail2_gui_tests test_partdetail2_gui.cpp)  # docs/lanes/partdetail2.md
  set_target_properties(sbr_partdetail2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_partdetail2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_partdetail2 COMMAND sbr_partdetail2_gui_tests)
  set_tests_properties(gui_partdetail2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_stdspec1_gui_tests test_stdspec1_gui.cpp)  # docs/lanes/stdspec1.md
  set_target_properties(sbr_stdspec1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_stdspec1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_stdspec1 COMMAND sbr_stdspec1_gui_tests)
  set_tests_properties(gui_stdspec1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_detailrest2_gui_tests test_detailrest2_gui.cpp)  # docs/lanes/detailrest2.md
  set_target_properties(sbr_detailrest2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_detailrest2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_detailrest2 COMMAND sbr_detailrest2_gui_tests)
  set_tests_properties(gui_detailrest2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_codereview14_gui_tests test_codereview14_gui.cpp)  # docs/lanes/codereview14.md
  set_target_properties(sbr_codereview14_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_codereview14_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_codereview14_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  add_test(NAME gui_codereview14 COMMAND sbr_codereview14_gui_tests)
  set_tests_properties(gui_codereview14 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_elevparts1_gui_tests test_elevparts1_gui.cpp)  # docs/lanes/elevparts1.md
  set_target_properties(sbr_elevparts1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_elevparts1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_elevparts1 COMMAND sbr_elevparts1_gui_tests)
  set_tests_properties(gui_elevparts1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_detailrest3_gui_tests test_detailrest3_gui.cpp)  # docs/lanes/detailrest3.md
  set_target_properties(sbr_detailrest3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_detailrest3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_detailrest3 COMMAND sbr_detailrest3_gui_tests)
  set_tests_properties(gui_detailrest3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_rebarloft_gui_tests test_rebarloft_gui.cpp)  # docs/lanes/rebarloft.md
  set_target_properties(sbr_rebarloft_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_rebarloft_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_rebarloft COMMAND sbr_rebarloft_gui_tests)
  set_tests_properties(gui_rebarloft PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_baywindow_gui_tests test_baywindow_gui.cpp)  # docs/lanes/baywindow.md
  set_target_properties(sbr_baywindow_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_baywindow_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_baywindow COMMAND sbr_baywindow_gui_tests)
  set_tests_properties(gui_baywindow PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_roofparts_gui_tests test_roofparts_gui.cpp)  # docs/lanes/roofparts1.md
  set_target_properties(sbr_roofparts_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_roofparts_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_roofparts COMMAND sbr_roofparts_gui_tests)
  set_tests_properties(gui_roofparts PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_porch_gui_tests test_porch_gui.cpp)  # docs/lanes/porch.md
  set_target_properties(sbr_porch_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_porch_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_porch COMMAND sbr_porch_gui_tests)
  set_tests_properties(gui_porch PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_earth_floor_gui_tests test_earth_floor_gui.cpp)  # docs/lanes/doma.md
  set_target_properties(sbr_earth_floor_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_earth_floor_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_earth_floor COMMAND sbr_earth_floor_gui_tests)
  set_tests_properties(gui_earth_floor PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_smallrules_gui_tests test_smallrules_gui.cpp)  # docs/lanes/smallrules.md
  set_target_properties(sbr_smallrules_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_smallrules_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_smallrules COMMAND sbr_smallrules_gui_tests)
  set_tests_properties(gui_smallrules PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_owner_small_gui_tests test_owner_small_gui.cpp)  # A1-16 (docs/lanes/owner-small.md)
  set_target_properties(sbr_owner_small_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_owner_small_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_owner_small COMMAND sbr_owner_small_gui_tests)
  set_tests_properties(gui_owner_small PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_wall_corners_gui_tests test_wall_corners_gui.cpp)  # C2-1 (docs/lanes/corners.md)
  set_target_properties(sbr_wall_corners_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_wall_corners_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_wall_corners COMMAND sbr_wall_corners_gui_tests)
  set_tests_properties(gui_wall_corners PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_perf6_gui_tests test_perf6_gui.cpp)  # lane perf6 (docs/lanes/perf6.md)
  set_target_properties(sbr_perf6_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_perf6_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_perf6 COMMAND sbr_perf6_gui_tests)
  set_tests_properties(gui_perf6 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_exterior_gui_tests test_exterior_gui.cpp)  # lane exterior1 (docs/lanes/exterior1.md)
  set_target_properties(sbr_exterior_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_exterior_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_exterior COMMAND sbr_exterior_gui_tests)
  set_tests_properties(gui_exterior PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_exterior3_gui_tests test_exterior3_gui.cpp)  # lane exterior3 (docs/lanes/exterior3.md)
  set_target_properties(sbr_exterior3_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_exterior3_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_exterior3 COMMAND sbr_exterior3_gui_tests)
  set_tests_properties(gui_exterior3 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_trimedit_gui_tests test_trimedit_gui.cpp)  # lane trimedit (docs/lanes/trimedit.md)
  set_target_properties(sbr_trimedit_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_trimedit_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_trimedit COMMAND sbr_trimedit_gui_tests)
  set_tests_properties(gui_trimedit PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_mirror_gui_tests test_mirror_gui.cpp)  # lane mirror (docs/lanes/mirror.md)
  set_target_properties(sbr_mirror_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_mirror_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_mirror COMMAND sbr_mirror_gui_tests)
  set_tests_properties(gui_mirror PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_stretch_gui_tests test_stretch_gui.cpp)  # lane stretch (docs/lanes/stretch.md)
  set_target_properties(sbr_stretch_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_stretch_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_stretch COMMAND sbr_stretch_gui_tests)
  set_tests_properties(gui_stretch PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_intersect_gui_tests test_intersect_gui.cpp)  # lane intersect (docs/lanes/intersect.md)
  set_target_properties(sbr_intersect_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_intersect_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_intersect COMMAND sbr_intersect_gui_tests)
  set_tests_properties(gui_intersect PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_smalltools_gui_tests test_smalltools_gui.cpp)  # lane smalltools (docs/lanes/smalltools.md)
  set_target_properties(sbr_smalltools_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_smalltools_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_smalltools COMMAND sbr_smalltools_gui_tests)
  set_tests_properties(gui_smalltools PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_snaps_gui_tests test_snaps_gui.cpp)  # lane snaps (docs/lanes/snaps.md)
  set_target_properties(sbr_snaps_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_snaps_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_snaps COMMAND sbr_snaps_gui_tests)
  set_tests_properties(gui_snaps PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_uxreview1_gui_tests test_uxreview1_gui.cpp)  # docs/lanes/uxreview1.md
  set_target_properties(sbr_uxreview1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uxreview1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_uxreview1_gui_tests PRIVATE SBR_EXAMPLE_E="${PROJECT_SOURCE_DIR}/examples/example_e.sbr")
  add_test(NAME gui_uxreview1 COMMAND sbr_uxreview1_gui_tests)
  set_tests_properties(gui_uxreview1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_uxreview2_gui_tests test_uxreview2_gui.cpp)  # docs/lanes/uxreview2.md
  set_target_properties(sbr_uxreview2_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uxreview2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_uxreview2_gui_tests PRIVATE SBR_EXAMPLE_E="${PROJECT_SOURCE_DIR}/examples/example_e.sbr")
  add_test(NAME gui_uxreview2 COMMAND sbr_uxreview2_gui_tests)
  set_tests_properties(gui_uxreview2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_mcpaudit1_gui_tests test_mcpaudit1_gui.cpp)  # docs/lanes/mcpaudit1.md
  set_target_properties(sbr_mcpaudit1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_mcpaudit1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_mcpaudit1 COMMAND sbr_mcpaudit1_gui_tests)
  set_tests_properties(gui_mcpaudit1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_mcpaudit2_gui_tests test_mcpaudit2_gui.cpp
                 ${PROJECT_SOURCE_DIR}/assets/materials/builtin/integration/materials.qrc)  # docs/lanes/mcpaudit2.md
  set_target_properties(sbr_mcpaudit2_gui_tests PROPERTIES AUTOMOC ON AUTORCC ON)
  target_link_libraries(sbr_mcpaudit2_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_mcpaudit2 COMMAND sbr_mcpaudit2_gui_tests)
  set_tests_properties(gui_mcpaudit2 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_mcpgap1_gui_tests test_mcpgap1_gui.cpp)  # docs/lanes/mcpgap1.md
  set_target_properties(sbr_mcpgap1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_mcpgap1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_mcpgap1 COMMAND sbr_mcpgap1_gui_tests)
  set_tests_properties(gui_mcpgap1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_uxwalk1_gui_tests test_uxwalk1_gui.cpp)  # docs/lanes/uxwalk1.md
  set_target_properties(sbr_uxwalk1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uxwalk1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_uxwalk1 COMMAND sbr_uxwalk1_gui_tests)
  set_tests_properties(gui_uxwalk1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_modeltools1_gui_tests test_modeltools1_gui.cpp)  # docs/lanes/modeltools1.md
  set_target_properties(sbr_modeltools1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_modeltools1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_modeltools1 COMMAND sbr_modeltools1_gui_tests)
  set_tests_properties(gui_modeltools1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_guidefix1_gui_tests test_guidefix1_gui.cpp)  # docs/lanes/guidefix1.md
  set_target_properties(sbr_guidefix1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_guidefix1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_guidefix1 COMMAND sbr_guidefix1_gui_tests)
  set_tests_properties(gui_guidefix1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_panelfix1_gui_tests test_panelfix1_gui.cpp)  # docs/lanes/panelfix1.md
  set_target_properties(sbr_panelfix1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_panelfix1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_panelfix1 COMMAND sbr_panelfix1_gui_tests)
  set_tests_properties(gui_panelfix1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_uilayout1_gui_tests test_uilayout1_gui.cpp)  # docs/lanes/uilayout1.md
  set_target_properties(sbr_uilayout1_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_uilayout1_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_uilayout1 COMMAND sbr_uilayout1_gui_tests)
  set_tests_properties(gui_uilayout1 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  add_executable(sbr_ux4_gui_tests test_ux4_gui.cpp)  # C9-1 (docs/lanes/ux4.md)
  set_target_properties(sbr_ux4_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_ux4_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  add_test(NAME gui_ux4 COMMAND sbr_ux4_gui_tests)
  set_tests_properties(gui_ux4 PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  # What the cursor picks at the display's scales (docs/lanes/dpi175.md); the machine's own scale is left out.
  add_executable(sbr_dpi175_gui_tests test_dpi175_gui.cpp)
  set_target_properties(sbr_dpi175_gui_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_dpi175_gui_tests PRIVATE sbr_ui Qt6::Test)
  foreach(scale IN ITEMS 1 1.25 1.5 1.75 2)
    string(REPLACE "." "_" scale_name "${scale}")
    add_test(NAME gui_dpi175_${scale_name} COMMAND sbr_dpi175_gui_tests)
    set_tests_properties(gui_dpi175_${scale_name} PROPERTIES LABELS gui
      ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA};QT_ENABLE_HIGHDPI_SCALING=0;QT_FONT_DPI=96;QT_SCALE_FACTOR=${scale}")
  endforeach()
  add_executable(sbr_gui_tests test_gui.cpp ${PROJECT_SOURCE_DIR}/src/app/branding.qrc
                               ${PROJECT_SOURCE_DIR}/assets/materials/builtin/integration/materials.qrc)
  set_target_properties(sbr_gui_tests PROPERTIES AUTOMOC ON AUTORCC ON)
  target_link_libraries(sbr_gui_tests PRIVATE sbr_ui Qt6::Test nlohmann_json::nlohmann_json)
  target_compile_definitions(sbr_gui_tests PRIVATE SBR_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
  # The one big program in groups that run side by side: a test function goes to its group by its name (GuiGroups.h).
  # COST: ctest -j starts these first, the short ones fill in after.
  set(SBR_GUI_PHASE1_GROUPS 8)
  foreach(group RANGE 1 ${SBR_GUI_PHASE1_GROUPS})
    add_test(NAME gui_phase1_${group} COMMAND sbr_gui_tests --group ${group}/${SBR_GUI_PHASE1_GROUPS})
    set_tests_properties(gui_phase1_${group} PROPERTIES LABELS gui COST 100 ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
  endforeach()
  # Tests with a time limit run with nothing beside them (as gui_fix3 above).
  add_test(NAME gui_phase1_alone COMMAND sbr_gui_tests --group alone)
  set_tests_properties(gui_phase1_alone PROPERTIES LABELS gui RUN_SERIAL ON ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
endif()

if(SBR_BUILD_APP)
  add_executable(sbr_fake_oda fake_oda.cpp)
  target_link_libraries(sbr_fake_oda PRIVATE Qt6::Core)
  add_executable(sbr_drawing_import_tests test_drawing_import.cpp)
  set_target_properties(sbr_drawing_import_tests PROPERTIES AUTOMOC ON)
  target_link_libraries(sbr_drawing_import_tests PRIVATE sbr_ui Qt6::Test)
  target_compile_definitions(sbr_drawing_import_tests PRIVATE SBR_FAKE_ODA="$<TARGET_FILE:sbr_fake_oda>")
  target_compile_definitions(sbr_drawing_import_tests PRIVATE SBR_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
  add_dependencies(sbr_drawing_import_tests sbr_fake_oda)
  add_test(NAME gui_drawing_import COMMAND sbr_drawing_import_tests)
  set_tests_properties(gui_drawing_import PROPERTIES LABELS gui ENVIRONMENT "QT_QPA_PLATFORM=${SBR_GUI_QPA}")
endif()
