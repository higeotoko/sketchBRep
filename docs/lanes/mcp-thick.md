# レーン mcp-thick：書いた物を AI が読み返せる事・開口を点で置く・機器の一覧

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/mcp-thick`（作業ブランチ 5b8fa4b から）。日付 2026-12-03。
オーナーの方針「MCP は最大限太くして、AI から全部動かせる事」（docs/90 B-09「人と AI が同じ言葉」）。
2026-12-02 に見つかった弱い所（`set_site_*` 7 つに読み返しが無い、`place_openings` が壁を番号でしか指せない（docs/410）、機器の一覧が無い）を直す。

## 1. 対応表：書く命令と読み返しの命令

- 決め事：`describe` で `effect` が `model_write` の命令は、全部 `read_back`（読み返しの命令）を持つ。表はコード（`src/core/src/CommandApi.cpp` の `readBacks()`）にあり、ここはその写し。
- `describe` の要素に `read_back` が付き、MCP の道具の説明の最後に「Read back with ○○.」と出る（`McpServer.cpp`）。
- 「中身」の欄：**同じキー** ＝ 書いた時のキーのまま読める。**形が違う** ＝ 読めるが、表・判定の形（キーが違う、または計算した値と一緒）。**今回足した** ＝ このレーンで足した・広げた読み返し。

### 敷地（今回、ここが穴だった）

| 書く命令 | 読み返し | 中身 |
|---|---|---|
| set_site_boundary | site_info `boundary` | 今回足した。同じキー（outline, source）＋ area_m2・vertices |
| set_site_road | site_info `roads` | 今回足した。同じキー（start, end, kind, source, width_m, frontage_m）＋ first（前面道路） |
| set_site_north | site_info `north` | 今回足した。同じキー（angle, source, checked_on） |
| set_site_zone | site_info `zone` | 今回足した。同じキー（zone, source） |
| set_site_ground | site_info `ground`（状態は get_site_ground_status） | 今回足した。同じキー（outline, datum, source, samples, building, datum_z, zones） |
| set_ground_zones | site_info `ground.zones`（判定は ground_level_table） | 今回足した。spans は [[X, Y], [X, Y]]（set_ground_zones が受け取る形の 1 つ） |
| set_site_drainage | site_info `drainage` | 今回足した。保存した JSON のまま（set_site_drainage が返す物と同じ） |
| set_energy_route | site_info `energy_route` | 今回足した。同じキー（route, region, source） |
| set_vicinity_map | site_info `vicinity_map` | 今回足した。同じキー（lat, lon, zoom, layer, marks） |
| set_fire_spread_conditions | fire_spread_conditions（site_info にも同じ物） | 今回足した。同じキー（boundaries [{start, end}], parallel_road_confirmed, source）。読んだ物を書き戻しても変わらない（テストで確かめた） |
| set_site_height_conditions | site_height_conditions | 同じキー（前から） |
| set_height_study | height_study | 形が違う（計算した結果と一緒） |
| set_sun | get_sun | 同じキー（前から） |
| set_levels・set_level_basement | get_levels | 同じキー（basement, ground_zone も） |
| set_work_grid | work_grid | 同じキー（snap, pitch, axis_angle, origin）。レーン ux4 の命令。マージの時にまとめ役が足した（docs/414） |

### 機器・設備

| 書く命令 | 読み返し | 中身 |
|---|---|---|
| place_device・change_device | list_devices | 今回足した。同じキー（kind, position, airflow, note, mount, fuel, heat, sealed, hood, flow_m3h, flow_source）＋ label・room |
| set_equipment | list_equipment | 同じキー（前から。省エネの機器表） |

### 開口

| 書く命令 | 読み返し | 中身 |
|---|---|---|
| place_openings・set_opening_size・copy_opening・move_opening・delete_openings・point_opening_fitting・set_opening_fittings・change_opening_type | list_openings | 形が違う（幅・高さ・中心・窓台・fitting） |
| set_opening_mark | list_openings | 今回足した。mark, product |
| set_opening_daylight・set_opening_veranda・apply_daylight_factors | list_openings | 今回足した。daylight {factor, basis, ventilation_m2}・veranda |
| set_opening_performance | list_openings | 今回足した。performance {u_value, glass, source, solar_gain, glass_solar_gain, shading} |
| set_opening_fire_equipment | list_openings | 今回足した。fire_equipment {spec, certification, source} |
| define_fitting_type・remove_fitting_type | list_fitting_types | 前から（キーは見比べていない） |

### 室

| 書く命令 | 読み返し | 中身 |
|---|---|---|
| create_room | list_rooms | 形が違う（面積・輪郭） |
| set_room_finish | room_schedule（set_room_finish 自身も全部の値を返す） | 同じキー |
| set_room_daylight・set_room_ventilation | room_opening_inputs | 形が違う（室ごとの採光・換気の入力の表） |
| set_opening_smoke・set_room_smoke | smoke_windowless_rooms | 形が違う（室ごとの排煙上の無窓の判定。開口の `ratio`・`how`、室の `smoke_equipment`）。lane smoke2 |
| set_ventilation_calc | ventilation_calc | 形が違う（計算書の形） |

### 建物の要素

| 書く命令 | 読み返し | 中身 |
|---|---|---|
| create_roof・change_roof・set_roof_type・cut_roof_by_upper_storey・join_roofs・flash_roof | roof_info | 前から（kind, outline, height, pitch, eave… と面積。キーの全部は見比べていない） |
| create_stair・change_stair・open_floor_for_stair・close_floor_for_stair | stair_info | 前から（キーは見比べていない） |
| create_balcony・change_balcony | balcony_info | 前から（host, along, side, width…。全部は見比べていない） |
| create_member・change_member | member_info | 前から（編集項目 fields の形） |
| place_members_on_grid・make_ceilings・copy_storey | list_objects | 形が違う |
| generate_frame | check_frame | 形が違う（判定） |
| generate_foundation | check_foundation | 形が違う（判定） |
| set_type_name・change_type・define_type・remove_type | list_types | 前から（name, part, layers, count。値の全部は見比べていない） |
| create_wall・set_wall_type・mitre_wall_corners・fit_walls_to_roof・release_walls_from_roof・set_insulation・create_slab・make_canopy・change_canopy | get_object | 形が違う（parameters と attributes。断熱・庇の値は attributes の JSON） |

### 敷地の外の、申請の入力

| 書く命令 | 読み返し | 中身 |
|---|---|---|
| set_project_outline | project_outline | 形が違う（fields [{key, label, …}]） |
| confirm_permit_stage | permit_checks | 形が違う（段階の確認の印） |
| set_structural_materials | structural_material_table | 形が違う（表） |
| set_foundation_ground | foundation_ground_table | 形が違う（表） |
| set_structural_specs | structural_spec_table | 形が違う（表） |
| set_joint_products | used_hardware_table | 形が違う（使用金物一覧） |
| set_frame_joints | frame_joints | 同じキー（input の roles・members）に、表と選んだ部材の今の行（レーン frame238） |
| add_bearing_wall・remove_bearing_wall | bearing_walls | 形が違う（レーン bearingwall）。入れた耐力壁ごとに、書いた時のキー（id・kind・kind2・verified・height_mm・from・to）と、今の架構の筋かい（端の柱・横架材）・端の柱の接合（N値）・壁量への効き（倍率×長さ、数えたか・数えない理由、その階・方向の存在／必要） |
| generate_frame {from_walls} | frame_from_walls | 形が違う（レーン wallframe、M-6）。壁から作った架構ごとに、読んだ記録（通り芯の線と出どころ（壁・壁の端・モジュールの埋め）・補助の通り芯、階の範囲、読んだ壁（階・通り・外周か内部・開口の数）、読まなかった壁と理由、内部の壁の柱と理由、梁に立つ 2 階の柱、下に 1 階の壁が無い 2 階の壁と受ける物、梁の断面（表から選んだか要確認）、レベル）、今の壁ごとの部材（役割ごとの本数）、壁が作った時から変わったか（stale・changed） |
| set_interior_materials | interior_material_table | 形が違う（表） |
| set_fire_envelope | fire_envelope | 前から（chosen に選んだ物、options・延焼の部分の外壁・段階10 の行） |
| set_fire_compartment_boundary・set_fire_compartment_equipment | fire_compartment_review | 前から（mark, kind, requirement, source / 機器は equipment, reference。行の表の形） |
| set_wall_calculation | check_wall_quantity | 形が違う（比較） |
| set_construction_overrides | get_construction_guide | 形が違う（効いている値） |

### 図面

| 書く命令 | 読み返し | 中身 |
|---|---|---|
| set_drawing_pen | set_drawing_pen（キーを何も渡さない時は今の値を返す） | 同じキー |
| other_laws | other_laws（`set` を渡さない時は読むだけ。レーン otherlaw1） | 同じキー |
| set_detail_drawings | detail_drawings | 前から（キーは見比べていない） |
| set_label_position | drawing_labels | 前から（key で引ける。図面一式を組むので重い） |

### 形・素材・表示（汎用）

| 書く命令 | 読み返し |
|---|---|
| create_rectangle・create_circle・create_regular_polygon・create_arc・create_dimension・create_guide・create_text・set_text・create_polygon・create_curve・create_box・extrude・push_pull・face_from_loop・create_line・split_face・delete_faces・fill_holes・reverse_faces・erase_edge・move_vertices・erase_line・set_parameter・offset・move・rotate・scale・boolean・revolve・loft・follow_me・sweep・sweep2・edge_surface・patch・fillet_edges・chamfer_edges・fillet_corners・fillet_lines・shell・make_component・make_unique・mirror_placement・set_component_axes・rename・set_tag・hide・set_attribute・set_follow・align・assign_levels・attach_to_levels・place_on_grid・pin_to_grid・unpin_from_grid・create_grid・set_grid・paint・assign_material | get_object |
| add_edge_points・trim・extend（レーン trimedit、docs/lanes/trimedit.md） | get_object（線の点・形の `corners`）。壁・部材の長さは member_info。trim・extend は `preview: true` で何も変えずに結果を返す |
| intersect_faces（レーン intersect、docs/lanes/intersect.md） | get_object（`faces`：分けた面に番号が付く。`history` に「Intersect faces」）。`preview: true` で何も変えずに、分ける物（`divided`：面の数の前後）と分けない物（`skipped`：理由）を返す |
| soften_edges・unsoften_edges（レーン intersect） | get_object `soft_edges`（柔らかくした辺の番号。レーン intersect で足した）と `hidden_edges`（柔らかくした辺も入る） |
| mirror・distribute・array_grid（レーン mirror、docs/lanes/mirror.md） | mirror は get_object（鏡に映した物。`history` に「Mirror」。壁は member_info で長さ・壁のまま、建具の左右は list_openings、階段は stair_info の `path`・`handrail`、器具は list_fixtures の `mirrored`）。返事に `ids`・`hands_flipped`・`fixtures_flipped`。distribute・array_grid は list_objects（返事の `ids` が新しいコピー） |
| stretch（レーン stretch、docs/lanes/stretch.md） | get_object（点・角を動かした物）、壁・部材は member_info の `length`・`height`、動いた開口は list_openings の `center`。返事に `items`（物ごとの `action`：move・length・height・points・openings と `change`）・`refused`・`left`。`preview: true` で何も変えずに同じ返事 |
| set_locked | get_object `locked`（今回足した） |
| save_selection・remove_saved_selection（レーン smalltools、docs/lanes/smalltools.md） | saved_selections | 同じキー（name, ids）＋ count・missing（消した物の数）。モデルと一緒に保存し、Undo できる |
| set_edges_hidden・show_hidden_edges | get_object `hidden_edges`（今回足した。隠した線の番号） |
| copy_array・group・ungroup・delete・unhide_all・clear_guides | list_objects |
| set_definition_parameter・set_placement_parameter・clear_placement_parameters | placement_parameters |
| set_tag_visible | list_tags |
| set_section | get_section（今回足した。origin, normal, name と、全部の断面） |
| go_to_scene（アプリの命令） | list_scenes |
| create_material・update_material・duplicate_material・delete_material | list_materials |
| paint_faces・clear_face_materials | material_at |
| explode・paste（レーン mcpaudit1、docs/lanes/mcpaudit1.md） | list_objects |
| rename_definition（同） | placement_parameters `definition_name` |
| set_visible・set_curve_points（同） | get_object（`visible`、`curve_points`） |
| change_section・remove_section・set_section_display（同） | get_section（`sections`、`display`） |
| change_scene（アプリの命令。同） | list_scenes |
| undo・redo・batch・edit_each | get_changes |

- ファイルの命令（save・open・import_*・export_* など、`external_io`）と、画面の命令（select・set_view・ui_* など、`view_write`）は、モデルを書かないので表に入れない。
- レーン smalltools：読むだけの `check_interference`（干渉検査）・`saved_selections` を足した。画面の命令 `select_similar`・`invert_selection`・`select_saved` は `view_write`（選んだ結果は get_selection で読める）。

### 読むだけなのに「書く」になっていた命令（今回「読む」にした）

roof_types・roof_info・stair_info・room_at・ventilation_calc・list_types・balcony_info・list_fitting_types・layer_quantities・opening_schedule・room_schedule・list_equipment・fire_envelope・area_table・list_rooms・column_n_values・get_levels・member_info・drawing_labels（19 個）。

- 前は `builtinEffect` の「読む」の並びに入っていなかった。MCP の `readOnlyHint` が false になり、AI の側が毎回聞く元になっていた。アプリでは「書く」命令の前後に作図のツールを止めて戻す（docs/252）ので、作図の途中で読むと、ツールが止まっていた。
- どれも、ハンドラーの中でモデルを変えていない事を読んで確かめた。

## 2. 足した命令

- `site_info`（読むだけ）：上の表のとおり。どの欄も、書く命令の名前の `set_`・`site_` を取った名前で、書く命令と同じキー。入っていない物は null。
- `fire_spread_conditions`（読むだけ）：`configured`・`basis_changed`（敷地・道路が変わって選び直しが要る）・`issue`・`boundaries`・`parallel_road_confirmed`・`source`。延焼の照合の結果は前からの `fire_spread_review`。
- `list_devices`（読むだけ）：`devices` [{id, kind, label, position, airflow, note, mount, fuel, heat, sealed, hood, flow_m3h, flow_source, room}]。`kind` で絞れる。
  - 室：その階（機器の高さ ≧ 室の印の高さ、次の FL 未満）の閉じた室で、平面の輪郭の中にある物。段階3 の「火を使用する室」（`fireRoomVentilation`）と同じ探し方。
- `get_section`（読むだけ）：`section` {origin, normal, name}（切っていない時 null）と `sections`（保存した断面の全部、active 付き）。
- `list_openings`・`get_object`（`locked`・`hidden_edges`）を広げた（上の表）。
- `describe` の `read_back`、MCP の道具の説明の「Read back with ○○.」。

## 3. `place_openings` を点で置く

- `at` を渡せば `host` を省ける。人がクリックした所の壁に置くのと同じ（B-09）。`face_normal` も `at` と一緒なら省ける（壁の線の左の面。両面とも同じ開口になる）。
- 探し方（`Modeler::wallsAtPoint`、新しい関数）：壁の道具で描いた壁（`wallBand` が読める物）の、厚みの中（±1 mm）、長さの中（±1 mm）、高さは **下端から上端の手前まで**。2 階の床の高さ（＝1 階の壁の上端）の点は 2 階の壁だけに入る。
- 断る時（何も変えない。わけを日本語で返す）：
  - 壁が無い：「点 [x, y, z] を通る壁がありません（…z を階の床から上の高さ（例：FL+1000）にするか、'host' で壁を指してください）」
  - 2 枚以上：「点 … は 2 枚以上の壁（Wall 1・Wall 2）に当たります（壁の端と端の境目か、重なった壁）…」
  - `host` を渡して、点がその壁の線の上だが端より外で、同じ向きの隣の壁の中：「点 … は壁 Wall 1 に入らず、同じ線の隣の壁 Wall 2 の中にあります（交点で分かれた壁、docs/410）…」
  - `host` の中の点でも、開口の幅が端を越えて同じ線の隣の壁にかかる時：元の断り（The opening does not fit…）に「（開口の幅が壁 Wall 1 の端を越えて、同じ線の隣の壁 Wall 2 にかかります…）」を足す。
- 結果に `host`・`face_normal`、点で探した時は `found_by_point: true`。
- `host` を渡す今までの使い方は、そのまま動く（例題の台本は変えていない）。`face_normal` は `required` から外した（`at` も無い時は今までどおり既定 [0, 1, 0]）。

## 確かめ

### 計算テスト済み

- 新しいファイル `tests/test_mcp_thick.cpp`（`sbr_core_tests` に入る。7 本）：
  - `EveryWritingCommandHasAReadBack`：`describe`（アプリの命令も入れた物）で `model_write` の命令が 150 より多く、全部に `read_back` があり、`read_back` が「読む」命令である事。**足し忘れると、名前を並べて落ちる**（5 の確かめ）。
  - `ReadingCommandsAreMarkedAsReads`：`list_`・`get_` で始まる、`_info`・`_table`・`_review`・`_schedule`・`_types` で終わる命令は「読む」である事（ファイルの書き出しは除く）。
  - `SiteInfoReadsBackTheSiteCommandsWithTheirKeys`：敷地の命令 9 つを入れて、`site_info` に同じキーで出る事。`fire_spread_conditions` を読んだ物で書き戻しても revision が変わらない事。`drainage` が set_site_drainage の返す物と同じ事。
  - `PlaceOpeningsFindsTheWallAtThePoint`：同じ線を 2 枚に分けた壁で、点で置く（東の壁に入る）・2 階の床の高さの点は 2 階の壁・壁の無い所・2 枚の境目・`host` の隣の壁の中の点・幅が隣の壁にかかる、の 6 つ。`host` を渡す今までの使い方も確かめた。
  - `ListDevicesGivesWhatPlaceAndChangeDeviceTake`：感知器・こんろ・換気扇。付け方・燃料・発熱量・風の向き・室（台所／壁の外は null）・`kind` で絞る・読んだ値で change_device。
  - `ListOpeningsReadsBackTheOpeningSetters`：符号・製品・採光補正係数・換気の面積・バルコニー・熱貫流率・η・防火設備。
  - `SectionAndLockedReadBack`：`get_section`、`get_object` の `hidden_edges`・`locked`。
- ビルド：通った（レーン `-j 3`）。
- コア全件：1117 本（パス 1109、スキップ 8）。最後の小さい直し（`hidden_edges`）の後にもう一度流して、同じ 1117 本（パス 1109、スキップ 8）。
- MCP の層（`sbr_mcp --headless` に JSON-RPC を流した）：道具 295 個。`set_site_north` の説明の最後に「Read back with site_info.」、`site_info`・`list_devices`・`get_levels`・`roof_info` の `readOnlyHint` が true。点で置く・2 枚で断る（日本語のわけ）・空の `site_info`（全部 null）・空の `list_devices`。

### GUI 自動確認済み

- `test gui --match "^ai|Bridge|chatGpt"`：13 本のうち 12 本パス。
  - 落ちた 1 本は `chatGptConnectionDialogControlsBridge` の `copied`（ダイアログの「コピー」の後、クリップボードの字が窓口の URL と同じか）。単独で流しても落ちた。このレーンはダイアログもクリップボードも触っていない。docs/412 でも同じテストがクリップボードで揺れた（ほかのセッションのアプリが同時に動いていた）。CI で確かめる。
  - 読む命令を「読む」に直したので、作図の途中に読む命令が来てもツールが止まらない（`aiReadsKeepDrawingInProgress`・`aiReadsPreserveToolStatus` はパス）。
- `sbr_chatgpt_transport_tests`（MCP の道具の一覧を HTTP で読む。別の実行ファイル）：パス（exit 0）。

### Windows 実機（MCP で実機確認済み）

- レーンのビルドのアプリ（`build/src/app/SketchBRep.exe --ai`、`SBR_AI_BRIDGE_NAME=sbr-lane-mcp-thick`）を起動し、レーンの `sbr_mcp --no-launch` から JSON-RPC で動かした（docs/407 のやり方）。

| 確かめた事 | 結果 |
|---|---|
| 道具の一覧 | 295 個。`set_site_road` の説明の最後に「Read back with site_info.」、`list_rooms` の readOnlyHint が true |
| 外周の壁（6×5 m）と室 LDK を作り、`place_openings` に `at` [3000, 0, 1000] だけ | Wall 1 に幅 1600・高さ 1100・窓台 900 の窓が入った（`found_by_point`、`face_normal` [0, 1, 0]）。`list_openings` で中心 x 3000 |
| 煙感知器を天井付けで置いて `list_devices` | 種類・凡例「住宅用防災機器（煙式感知器）」・付け方 ceiling・注記・室 LDK（1FL） |
| `set_section` → `get_section` | 原点 z 1100・上向きの断面が返った |
| 終わり | `ui_trigger` で「ファイル/終了」、保存の問いに `ui_click` Discard。アプリは閉じた（Stop-Process はしていない） |

- オーナーに残す事：無し（画面の見た目は変えていない。断りの日本語の読みやすさは、使って気になれば）。

### Linux CI

- run 46981268188（aae9d5d）：緑。1147 本全部パス（GUI を含む。手元で落ちた `chatGptConnectionDialogControlsBridge` も通った）。

## 残り

- 「形が違う」の読み返し（表の欄）：project_outline・構造の表・`room_opening_inputs` などは、書いた時のキーそのままではなく、表・判定の形で返す。読めるが、AI が書き戻しに使うには組み直しが要る。必要になった物から、`site_info` と同じに同じキーの欄を足す。
- 「前から（見比べていない）」の読み返し（roof_info・stair_info・balcony_info・list_types・detail_drawings など）：キーの全部の見比べはしていない。
- `place_openings` の点で探すのは、壁の道具で描いた壁（形を手で変えていない物）だけ。手で変えた壁は「通る壁がありません」になる。その時は `host` で指す。
- 機器の一覧の **画面**（表の窓の「機器」のタブなど）は作っていない。人は平面図の記号と、選んだ時のプロパティで見る。オーナーの「直感操作が 1 の 1」に合わせるなら、表の窓に機器の一覧を足すのが次（小さい）。
- `set_drawing_pen` は自分が読み返し（キーを渡さない時に今の値）。別の読む命令にはしていない。`other_laws`（レーン otherlaw1）も同じ。

## マージの注意

- 触ったファイル：`src/core/src/CommandApi.cpp`（新しい命令 4 つ・`list_openings`・`get_object`・`place_openings`・`builtinEffect`・`readBacks()`・`schemaJson`）、`src/core/src/McpServer.cpp`（説明に読み返しを足す）、`src/core/include/sbr/doc/Modeler.h`・`src/core/src/Modeler.cpp`（`wallsAtPoint`）、`tests/test_mcp_thick.cpp`（新しい）、`tests/CMakeLists.txt`（1 行）、`docs/06_ai_integration.md`（節 2 つ）、この記録。
- docs/361・golden はコミットしていない。図面は変えていないので golden は変わらないはず。
- **ほかのレーンが書く命令を足したら**、`readBacks()` に 1 行足さないと `McpThick.EveryWritingCommandHasAReadBack` が落ちる（わざと）。マージの時に、owner-small・opening-columns・ux4・example-g が足した命令を見て、表に足す。落ちた時のメッセージに、足りない命令の名前が並ぶ。
- 読む命令の名前の決め（`list_`・`get_`・`_info`・`_table`・`_review`・`_schedule`・`_types`）で「書く」になっている命令があると、`ReadingCommandsAreMarkedAsReads` が落ちる。
- `place_openings` の `required` から `host`・`face_normal` を外した。MCP の道具の型が変わる（AI の側が覚えている型は、次に一覧を読んだ時に変わる）。
