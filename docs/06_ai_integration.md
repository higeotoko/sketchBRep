# 06. AI 連携（バイパス）の設計と活用方針

> **初めての人へ**：AI とつなぐ手順は [手引き](guide/README.md) の 3、家を 1 棟作る命令の順番は [通しの手順](guide/house.md)（画面と MCP を並べた表）と [命令の一覧の例](guide/house_calls.json) を見てください。この文書は設計と命令の一覧です。

`generate_foundation {inputs:{type:"pads",sources:[床束・柱ID],width?,depth?,height?,top_z?}}` は束石・独立基礎の計画。
初期値は仮の300×300×150mmで、地盤・必要断面等の照査は含まない。対象は実部材の明示選択。
同位置の参照をまとめ、既存立体との体積の重なりは生成前に止める。プレビュー・適用・置換は既存の布基礎と同じ経路。
複数の束石の数量は `quantities.foundation_pad.ids` と体積で返す。[詳細](68_foundation_pads.md)。

`generate_foundation {inputs:{type:"mat",frame|sources,stem_width?,stem_height?,slab_thickness?,edge_width?,edge_depth?,inner_width?,inner_depth?,packing_mm?,top_z?,passages?:[{at:[x,y],width?,height?}]}}` はべた基礎の計画。
土台の下の立上り（`stem_height` は耐圧盤の上から）と、その外周の輪郭の内側の耐圧盤を作る。外周が閉じていない土台は拒否。
人通口は内部の立上りだけ。種別は置換で変えられない。外周の立上りの下に根入れ部（`edge_depth` は耐圧盤の下から、0でなし）。数量は `foundation_stem`・`foundation_slab`・`foundation_edge_footing`。[詳細](72_mat_foundation.md)。

`check_foundation_supports {within?,ids?,tolerance_mm?,search_depth_mm?,packing_mm?,pair_budget?}` は、
柱・土台・床束の下面と支持面の重なり・隙間、および土台を経由する基礎への形状対応を読み取り専用で返す。
未評価・部分支持・重複候補・基礎計画の変更状態を区別する。耐力や接合の合否ではない。
詳しくは [基礎までの支持先](67_foundation_support_paths.md)。

基礎計画の追加：`generate_foundation` は既存土台から立上り・底盤を計画し、APIの初期動作は読み取り専用プレビュー。
適用には `preview:false` と `expected_revision`、または既存のbatch/propose経路を使う。
`check_foundation {foundation?}` は参照変更・手編集・土台下の隙間・生成部材の正味体積を読み取りで返す。
いずれも地盤・構造・配筋等の合否ではない。入力・置換・未対応範囲は [布基礎計画](66_foundation_planning.md) を参照。
杭（基礎ぐい・小口径鋼管杭、[docs/lanes/pile1.md](lanes/pile1.md)）：`generate_foundation` の `inputs.piles {spec, at}`（べた・布・独立基礎のどれにも）、
杭だけを直す `set_foundation_piles {foundation, spec?, at?, move?, remove?, add?}`（コンクリートはそのまま、1 回の元に戻す）、
読み返し `foundation_piles {foundation?}`（杭ごとの番号・位置・杭頭＝上のコンクリートの下面・先端・形、仕様の未入力、本数、照合の行と出典）。
`check_foundation` の `piles`（本数・長さの計。コンクリートの量には入れない）。IFC は IfcPile。値は入力と出典だけで、支持力などは未評価。
紙（[docs/lanes/pile2.md](lanes/pile2.md)）：図面一式の基礎・土台伏図の次に「杭位置図」（⊕・P 番号・通り芯に乗らない杭の寸法、杭の仕様表・杭の位置の表）、
基礎・土台伏図の ⊕、基礎・地盤説明書（`foundation_ground_table`）の「（基礎ぐい）」の行、断面詳細の杭頭、`permit_intake_review` の「杭位置図」の行。
`foundation_piles` の杭ごとの `grid`（「X2+455・Y1」）。杭位置図だけは `export_drawing {kind: framing, preset: foundation, pile_plan: true}`。

仕様書の「AI からの操作でも同じコマンド基盤を使用」を、**今の段階で配線まで通した**もの。
AI 専用の裏口は作らず、GUI のツールと同じ `doc::Modeler` を JSON で呼べるようにしただけ、というのが基本方針。

`height_district_at` は登録した高度地区（どの地域の物でも：横浜市・世田谷区など）と地盤面を使い、敷地内の点ごとに制限Zと、最高高さ・北側斜線のどちらで決まるかを返す。 `compare_height_district` は部材の最大鉛直差と、その差を決めた面を返す。 [高度地区の試算と引数](277_yokohama_height_district_study.md#点の試算)
初めの名前 `yokohama_height_district_at`・`compare_yokohama_height_district`（横浜市で作った時の名前）も、前の台本が動くように同じ命令として残してある（[smallfix3](lanes/smallfix3.md)）。新しく書く時は地域によらない名前を使う。

## 全体像

```
 Claude Desktop / Claude Code / 自作エージェント（MCP クライアント）
        │  MCP (JSON-RPC 2.0, stdio)
        ▼
  sbr_mcp ──────────────┐  --headless のときはアプリなしでメモリ上のモデルを操作
        │ ローカルソケット │
        │（Windows: 名前付きパイプ。同じユーザーのみ）
        ▼                ▼
  SketchBRep アプリ   api::CommandApi  ←── sbr_cli（JSON Lines スクリプト / --mcp）
  AiBridge（既定 OFF）      │
        └────────────►  doc::Modeler  ← GUI のツールもここを呼ぶ
                            │  検証・失敗時ロールバック・Undo/Redo
                         Geometry / Document 層（OCCT B-rep）
```

| 部品 | 場所 | 役割 |
|---|---|---|
| `api::CommandApi` | `src/core/.../api/CommandApi.h` | `{"command", "args"}` → `{"ok", "result" \| "error"}`。一覧は `schemaJson()` から出力。Qt 非依存 |
| `api::McpServer` | `src/core/.../api/McpServer.h` | MCP の `initialize` / `tools/list` / `tools/call` / `ping` を CommandApi に変換。通信路に依存しない |
| `sbr_cli` | `tools/cli` | ヘッドレス実行。JSON Lines のスクリプト、`--schema`、`--mcp`（ヘッドレス MCP） |
| `sbr_mcp` | `tools/mcp` | MCP サーバー。起動中のアプリへ転送（`--headless` でアプリなし） |
| `AiBridge` | `src/app/AiBridge.*` | アプリ内の共通入口。ローカルパイプと任意のChatGPT用HTTPから同じモデルを操作。「外部AIからの操作を許可」でON |
| `McpHttpServer` | `src/app/McpHttpServer.*` | リモートMCP用のStreamable HTTP。ループバック待受＋秘密URL。利用者が用意するHTTPSトンネルを経由 |

ChatGPTの経路は `ChatGPT → 利用者のHTTPSトンネル → McpHttpServer → AiBridge → doc::Modeler`。上記のローカル接続と同じ検証・Undoを使う。

## コマンド（ツール）一覧

`sbr_cli --schema` で JSON Schema 付きの一覧が出る（そのまま LLM の tool 定義になる）。

- 調べる: `list_objects`, `get_object`（面の番号・法線・重心・面積、パラメータ一覧つき。辺 `edges`（番号・始点・終点・中点・長さ）と角 `corners`（番号・点）も。`elements: false` で省く。docs/lanes/pointref.md）
- 点を「モデルの物」で言う（docs/lanes/pointref.md）: 点を受ける所はどこでも `[x, y, z]` の代わりに参照が書ける。`{"id", "corner": "min"|"max"|"center" か 軸ごとに [x, y, z]}`（外接箱）、`{"id", "vertex": n}`、`{"id", "face": n か {normal, near}}`（面の中心）、`{"id", "edge": n か {near}, "at": "start"|"mid"|"end" か "t": 0〜1}`、`{"grid": "X1/Y2"}`、`{"from": 点, "to": 点, "t": 0.5}`（間の点）。どれにも `"level": "2FL"`（高さ＝そのレベル、`z` はその上）・`"z"`（絶対）・`"offset": [dx, dy, dz]` を足せる。ベクトル・方向は `{"from", "to"}`・`{"id", "edge"}`（始点→終点）・`{"id", "face"}`（平らな面の法線）、`length`・`reverse`。`move` / `copy_array` / `move_vertices` は `vector`・`delta` の代わりに `from` と `to`（その点をこの点へ）、`rotate` は `angle` の代わりに `from_direction` と `to_direction`（結果に使った `angle`）、`move_vertices` は `vertices`（corners の番号）。読めない参照は何も変えずに、何が無いかを言って断る
- 測る: `measure {a, b}`（点・物の id・`{id, face}`・`{id, edge}` の最短距離、両側の点、`delta`、触れている／重なっていれば `touching`、まっすぐな辺・平らな面どうしなら `angle`（鋭角）・`parallel`・`perpendicular`。読むだけ。絵を撮らずに置き場所を確かめる）
- 大きいモデルを読む: `query_objects`（種類・タグ・名前・親・グループ配下・部品定義・可視・範囲で絞り込み、`fields` で返す項目を指定、`limit` と `next_cursor` でページ分け）, `aggregate`（件数・体積・面積の合計、`group_by` で種類・タグ・定義ごと）, `get_changes`（`sequence` 以降に変わった／消えた ID。`full: true` なら読み直し）。体積・面積・外接箱は形状ごとにキャッシュし、同じ部品の配置では 1 回だけ計算
- 作る: `create_line`, `face_from_loop`（線・円弧で囲んだ輪郭を面に）, `create_rectangle`, `create_circle`, `create_regular_polygon`（正多角形。半径・辺の数を後から変更可）, `create_arc`（正確な円弧・弓形の面）, `create_polygon`, `create_curve`, `create_box`
- 注記: `create_dimension`, `create_text`, `set_text`（寸法・部屋名や面積のラベル。`get_object` で文字も読める）
- 補助: `create_guide`（点と方向で無限長のガイド線。作図の吸着先、出力対象外）, `clear_guides`（通り芯は残す）, `create_grid`（通り芯 X1.. / Y1.. を符号・スパン寸法つきで一括作成。Undo 1 回。結果の `grid` が通り芯のまとまり（グループ）、`lines` で「X3」のように名前から ID を引ける）, `set_grid`（通り芯の名前・位置・間隔・本数を後から変更。符号と寸法も作り直し、乗っている柱・梁も動く）, `place_members_on_grid`（交点に柱、通りに梁をまとめて配置し、通り芯に固定する。docs/43。`base_level` / `top_level` でレベルの間に置くと、レベルにも付いていく）, `export_dae` / `import_dae`（SketchUp Pro とのやり取り用の COLLADA。docs/46）, `export_drawing`（平面図・断面図・立面図を図面枠つきで DXF・JWW に。docs/50）, `get_levels` / `set_levels`（GL・FL などのレベル。高さを変えると付いている柱・梁も上下する。docs/45）, `get_sun` / `set_sun`（リアル表示の太陽の日付・時刻・場所・真北。今の高さ・方位も返す。docs/82）, `set_display`（アプリの表示：リアル表示・面の線・地面の影の切り替え。docs/83）, `export_gltf`（レンダラー向けの glTF。材質の色・透明度・金属感・粗さ付き、メートル・Y 上。docs/85。ファイル操作なのでアプリ内 AI では使えない）
- スナップの種類（docs/lanes/snaps.md、アプリの設定。アプリに繋いだ時だけ）: `snap_settings`（読むだけ。`enabled`・`kinds` {id: 入/切}・`labels`）, `set_snap_settings`（`all` → `kinds` → `enabled` の順に直す。知らない id は何も変えずに断る）。id は endpoint, midpoint, center, intersection, extension, perpendicular_foot, tangent, on_edge, on_face, axis, parallel, perpendicular, guide, grid, origin。状態バーの［スナップ］と同じ設定（`ui_click` で `snapButton`、`ui_trigger` で `snapToggle_<id>` / `snapAllOn` / `snapAllOff`）
- 作図のグリッドと作業軸（C9-1、docs/lanes/ux4.md）: `work_grid`（読むだけ）, `set_work_grid`（平面の吸着グリッドの入・切とピッチ 910・455・任意、作業軸の角度・原点、`reset_axis`。Undo 1 回、案件に保存。モデル・真北・図面は回らない）
- 編集: `split_face`（面を線で分割）, `extrude`, `push_pull`（面は番号か `{"normal": [0,0,1]}`）, `set_parameter`, `offset`, `move`, `rotate`, `scale`（等倍・パラメトリック）, `copy_array`（直線・円形）, `boolean`, `revolve`, `loft`, `sweep`、ライノ的操作（docs/47）: `sweep2`（レール 2 本と断面）, `edge_surface`（2〜4 本の縁から面）, `patch`（閉じた輪郭に曲面）, `fillet_edges` / `chamfer_edges`（辺を `{"near": [x,y,z]}` などで指定。結果の `parameter` で後から寸法を変えられる）, `shell`（`open` に開ける面。空ならば閉じた空洞）, `fillet_corners`（平らな面の角）, `fillet_lines`（AutoCAD 風に線どうしをつなぐ。`near` の側が残る）
- 構造・属性: `group`, `ungroup`, `make_component`, `set_definition_parameter`, `rename`, `set_tag`, `paint`, `delete`
- コンポーネントの配置: `placement_parameters`（読み取り）, `set_placement_parameter`, `clear_placement_parameters`, `make_unique`, `mirror_placement {ids, axis}`, `set_component_axes {id, origin, x_axis?}`（docs/14_components.md）
- 形の変形: `move_vertices {id, points | vertices | edge, delta | from+to}`（面を平らに保てない動きは拒否、docs/15_reshape.md）
- 線の非表示: `set_edges_hidden {id, edges, hidden}`, `show_hidden_edges {ids}`（表示だけ、面は分かれたまま）
- 面の交差・柔らかく（レーン intersect、docs/lanes/intersect.md）: `intersect_faces {ids, with: "selection"|"model", preview}`（交わる線で面を分ける。形は変えない。建築の物は分けず `skipped` に理由）、`soften_edges {ids, angle}`（角度以下の辺を隠して滑らかに。0 で戻す）、`unsoften_edges {ids}`。読み返しは get_object（`faces`・`soft_edges`）
- 範囲で伸縮（レーン stretch、docs/lanes/stretch.md）: `stretch {region: {min, max} | {outline: [[x, y]…], z?: [lo, hi]}, vector | from+to, ids?, preview?}`（範囲の中の点だけ動かす。丸ごと入った物は移動、壁は片端が入れば長さ（壁に沿う向きだけ）・上だけなら高さ、部材は端、線・立体は点、床は外形の角、開口は中心が入れば一緒に動く。壁のつながりが切れる・屋根などを横切る時は理由を返して何も変えない）。読み返しは get_object・member_info・list_openings
- 消しゴム（線）: `erase_line {id, edge}`（区間だけ消す / 面の外周なら面を消して線を残す / ソリッドの角なら 2 面を消して開いた形に）
- 表示状態: `hide` / `unhide_all`（非表示は描画・吸着・出力の対象外）, `set_section`（断面。平面図・断面図の切断）, `list_tags`, `set_tag_visible`
- 画面だけだった操作（レーン mcpaudit1、docs/lanes/mcpaudit1.md）: `change_section` / `remove_section` / `set_section_display`（保存済み断面と断面の表示）, `add_image_underlay {path, origin?, width?}`（画像の下敷き。ファイル系）, `explode {id}`（分解）, `rename_definition {definition | id, name}`, `copy_to_clipboard` → `paste {at | delta | from+to}`（別の .sbr を `open` した後でも貼れる）, `set_curve_points`, `set_visible {ids, visible}`, `split_face {curve}`, `new_document {discard?}`（ファイル系）, `change_scene`・`export_permit_form`（アプリ起動中のみ）
- 3DM: `export_3dm` / `import_3dm`（ファイル系なのでアプリ経由では無効、`sbr_cli` 等で使用）
- 履歴・ファイル: `undo`, `redo`, `save`, `save_copy`, `open`, `new_document`, `export_*`（この PC の AI は初めから使える。メニューで止められる。リモート接続からは無効）。決まりは下の「ファイルを失わない決まり」
- STL: `export_stl {path, ids?, linear_deflection_mm?}`（バイナリSTL・mm、近似精度の既定0.1 mm／最小0.001 mm）。ファイル系のためアプリ経由・preview・原子的batchでは実行しない。表示中の面／立体のみが対象で、線・マテリアルは含めない
- STEP: `import_step {path}` / `export_step {path, ids?}`。読み込みは製品ごとに 1 つの物（名前・色・位置つき、mm。操作の履歴とタグ・建物の情報は STEP に無い）。ファイルI/Oのため、アプリ経由・preview・原子的batchでは実行しない（[docs/lanes/exchange1.md](lanes/exchange1.md)）。
- BREP / IGES: `import_brep {path}` / `import_iges {path}` / `export_brep {path, ids?}` / `export_iges {path, ids?}`。曲線・面・立体の形状のみ、mm基準。4つともファイルI/Oのためアプリ経由・preview・原子的batchでは実行しない。詳細は [形式追加の説明](30_geometry_exchange_formats.md)。
- アプリ起動中のみ: `get_selection`（ユーザーが選んだ物・面）, `select`, `set_view`, `capture_view`（ビューの PNG を AI に画像で返す）, `list_scenes`, `go_to_scene`（保存ビューの表示・保存）, `render_drawing_set`（図面一式をファイルメニューと同じ PDF と、シートごとの PNG に。docs/241）, `capture_window`（メイン画面や各窓を、利用者が見る姿のまま PNG に。窓は開いて撮ってキャンセルで閉じる。docs/241）。この PC の AI だけ（docs/242）：ファイルのコマンド（save・open・export_*）、`ui_windows`・`ui_list`・`ui_capture`・`ui_set`・`ui_click`・`ui_trigger`・`ui_key`（メニュー・窓を人と同じに操作）。ChatGPT の接続（クラウドからトンネル経由）には、ファイルと窓の操作は出さない
- 意味の属性: `set_attribute`（`kind=wall`、`level=2F` などのキーと値。複数対象を Undo 1 回で）。`query_objects` / `edit_each` の `attributes` 条件（`"*"` はキーがあれば何でも）と、`aggregate` の `group_by: "attribute:level"` で使える。形状には影響せず、名前や AI の推測を事実扱いしないための「明示的な意味」
- 消しゴム: `erase_edge {id, edge: 番号 か {near: [x,y,z]}}`（split_face や線で分けた面の境の線を消して一枚に戻す。形は変わらない。角の辺は拒否）
- 開いた形状: `delete_faces {id, faces}`（面だけ消す → kind Shell）, `fill_holes {ids}`（平らな穴をふさいでソリッドに）, `reverse_faces {ids}`（開いた形状・単独の面の表裏）
- ロック: `set_locked {ids, locked}`（ロック中は移動・尺度・削除を拒否。画像の下敷きは kind `Image`、読み込みはファイル操作なので GUI から）
- 素材: `list_materials`, `create_material`, `update_material`, `delete_material`, `assign_material`（部材全体、"" で継承）, `paint_faces`（面ごと）, `clear_face_materials`, `material_at`（面の素材と由来＝スポイト）。`query_objects` / `edit_each` の `material` 条件、`aggregate` の `group_by: "material"`。「この面と同じ素材を壁全部に」は material_at → edit_each（preview → batch、1 Undo）。詳細は docs/11_materials.md
- 建築の要素: `create_wall`（点列 `[x, y]` か通り芯の交点 `"X1/Y1"` を結ぶ壁。厚さ・高さ・芯の位置 center/left/right。角は突き付け（直角で正確）、長さ・厚さ・高さはパラメータで後から変更可、`kind=wall`）, `create_slab`（多角形か通り芯の範囲＋はね出しで床スラブ、天端と厚さ、`kind=slab`）, `place_openings`（壁の面に同じ開口を等間隔、または中心間隔 `spacing` で中央振り分け、`at` で指定位置に 1 つ。既にある開口と重なる配置・大きさ変更は断る（穴がつながるのを防ぐ）。`list_openings` は各開口の面の向き `normal` も返す。手で描いて押し抜くのと同じ処理、Undo 1 回）
- 木造レシピ（[docs/55](55_timber_frame_stage2.md)）: `generate_frame`（平屋・2階建て、切妻・片流れ・和小屋。既定はプレビュー。確定はUndo1回。共有部品とレベル追従、手編集の保護に対応）
- 構造種別の手引き（[docs/54](54_construction_guides_stage1.md)）: `get_construction_guide {system}`（表から生成したデータとMarkdown。段階1はtimber）、`list_sections {system:timber, role}`（木造の役割別候補と既定断面）、`set_construction_overrides`（出典つきの上書きをプロジェクトに保存。Undo・preview対応）。MCPリソース `sketchbrep://construction/timber` とヘルプも同じデータを使う。
- 部材（[docs/40](40_members_stage_a.md)）: `list_sections`（鋼材カタログ1,204断面の検索。完全一致 `exact` と部分一致 `matches` を分け、種類 `family`・ページ `limit/offset`。無い規格を別サイズへ置き換えない）, `create_member`（カタログIDか長方形・H形の寸法で、2点間か始点＋長さ・方向に部材を作る。配置基準 anchor、断面の向き up・回転 roll、任意の用途 `role`→`kind`、材料種別 `material_class`）, `member_info`（今の編集項目・値・根拠。加工後の長さは形状から測った値を返し、生成時の値を現在値として返さない）, `change_member`（カタログ交換・独自寸法・直径・絶対長さ・回転・基準を1操作でまとめて変更。壁は厚さ（描いた線を保つ）・高さ・長さ、スラブは厚さ（既定で上面を保つ）。加工が再適用できなければ何も変えずに理由を返す。同じIDのまま）
- 追従（[docs/42](42_follow.md)）: `set_follow`（`ids` を `host` に追従させる。`host: null` で解除。頼まれた物だけ、位置と向きだけ。手で動かしても解除しない。自分自身・包含関係・循環は断る）。`get_object` は `follow: {host, state}` を返す
  - 同じ操作は GUI からも使える: 壁ツール（`W`）、スラブツール（`Shift+W`）、開口ツール（`O`）、ツール › 開口を等間隔に配置、ツール › 通り芯・レベル › 階を割り当て、整列、プロパティパネルの開口サイズ。AI が作った壁を人が手で直す・その逆が同じ Modeler 経由で混ざっても Undo の順序は 1 本
- 建築の意図: `list_openings`（壁などの開口一覧：番号・幅・高さ・中心・窓台の高さ）, `set_opening_size`（開口の幅・高さを変更。既定は横の中心と窓台を保ち、`keep: "center"` で中心を保つ。パラメトリックのまま。全部の壁なら `edit_each` で `host: "$id"`）。**開口を変える命令（`move_opening`・`set_opening_size`・`set_opening_top`・`copy_opening`・`delete_openings`・`place_openings`・`change_opening_type`）は、両脇の柱・まぐさ・窓台・間柱も同じ 1 手で直す**（骨組みは作り直さない。手で決めた太さ・材・金物は残る）。答えの `frame_followed` に、動いた・足した・外した部材、動かせない柱と訳（`stays`）、案（`proposals`・`move_along_mm`・`width_mm`）、壁量・筋かい・金物・梁の点検の変化（`checks`）。骨組みを残す時は `frame_follows: false`（docs/lanes/guide2.md）, `assign_levels`（`levels: [{name, elevation}]` から各オブジェクトの一番下の高さで `level` 属性を付ける。どの階より下の物は返すだけで変えない）, `align`（外接箱の min/max/center を x/y/z 方向で値か最初の物にそろえる）
- まとめて編集: `edit_each`（`where` に query_objects と同じ条件、`commands` の中の `"$id"` が各対象・`"$index"` が順番。`expect_count` で「何個のつもりか」を渡すと、ずれていたら何も変えずに拒否。全体で Undo 1 回、1 件でも失敗したら全部戻す。preview / propose の中でも使える）, `place_on_grid`（柱などを通り芯 X*/Y* の交点にコピー。`x`・`y`・`skip` で範囲指定、同じ名前の通り芯が 2 本あれば曖昧として拒否）
- `preview`: コマンド列を一時コピーで試して差分（追加・変更・削除）を返す。本体は無変更。返された `revision` を `batch` の `expected_revision` に渡すと、その間にモデルが変わっていた場合は適用を拒否
- アプリ起動中のみ `propose` / `proposal_status`: 提案を半透明で表示し、ユーザーが「適用／却下」を選ぶ（AI が勝手に確定しない）
- `batch`: 複数コマンドを **Undo 1 回分**として実行。既定で原子的（途中で失敗したら全部元に戻す）。`"$1.id"` で 1 番目の結果を後のステップから参照できる。`inside` にグループかコンポーネントの配置の id を渡すと、画面で中に入った時と同じに、その中で実行する（コンポーネントは全部の配置に反映。`commands: []` は中の物の id を読むだけ。docs/lanes/mcpgap1.md）
- **変わっていない時・未評価の時**（docs/lanes/mcpgap1.md）：モデルを変える命令が何も変えなかった時は、答えに `changed: false` と知らせ（`notes`）が付く。未評価の行がある読み取りには、入れる命令の名前が `notes` に付く

```jsonc
{"command": "batch", "args": {"name": "柱を並べる", "commands": [
  {"command": "create_box", "args": {"origin": [0,0,200], "width": 400, "depth": 400, "height": 3000}},
  {"command": "copy_array", "args": {"ids": ["$1.id"], "vector": [3900,0,0], "count": 3}},
  {"command": "paint",      "args": {"ids": ["$1.id"], "color": "#a0a0a0"}}
]}}
```

単位は mm・度、Z が上。数値はすべて CAD の正確な値で扱い、表示メッシュは使わない。

## 効果分類と変更セット（設計レビュー A/B/C 対応）

- **効果分類**: 各コマンドは `read`（読むだけ。`preview` も一時コピーなので read）/ `view_write`（視点・選択・提案表示）/ `model_write`（モデルと永続設定）/ `external_io`（ファイル）に分類され、`describe` の各要素の `effect` と MCP の `annotations.readOnlyHint` で分かる。`batch` は手順の中で一番強い効果。不明なコマンドは `model_write` 扱い
- **ファイルは試さない・巻き戻さない**: `preview` と `batch`（`atomic`、既定）は、`external_io` の手順（save / open / import_* / export_* / set_material_texture など）を含むと**何も実行せずに**拒否する。一時コピーやロールバックではファイルの読み書きを取り消せないため。ファイル操作は単独で、または `atomic: false` の batch で行う（review 2026-10-23 P0-02）
- **3DM の部分読込は明示**: `import_3dm` はメッシュ・点・曲線・変換失敗・面やトリムの欠落があると、何が欠けるかを並べて拒否する（何も読まない）。`allow_partial: true` で読めた分だけ読み込み、結果の `report`（objects / imported / failed / partial / skipped_faces / skipped_trims / unsupported / units / complete）で内訳が分かる（P0-03）
- **長い演算の途中には書かない**: アプリで長い形状計算（進捗ダイアログ）が走っている間、AI の要求はソケットで順番待ちになり、終わってから順に実行される。直接呼び出しの書き込みは `busy` で拒否、自動保存も終わってから（P0-04）
- **作図を消さない**: アプリ側は `model_write` / `external_io` のときだけ作図途中のツールを中断する。読み取り・`preview`・視点変更では、ユーザーが置いた始点や入力中の数値はそのまま
- **設定も原子的**: タグの表示・断面・シーンは Undo 履歴に載る（1 操作 = 1 Undo）。`batch` が途中で失敗すると、形状と一緒にこれらも実行前に戻り、未保存フラグ・Undo 数・`revision` も変わらない
- **変更セット**: `batch` の結果の `changes` と `preview` の `changes` は、実行で記録された Undo 1 手分の差分そのもの（`added` / `removed` / `modified[{id, aspects}]` / `definitions` / `settings`）。aspects は `geometry` / `placement`（回転を含む全行列）/ `visibility` / `attributes`（名前・タグ・色）/ `hierarchy`。提案（`propose`）のゴーストと件数も同じ変更セットから作り、適用時に結果と照合する

### 直した後の点検の差：`effects`（[docs/lanes/effects1.md](lanes/effects1.md)、2026-12-27）

モデルを変える命令（`effect` が `model_write` の物）の `args` に `effects` を付けると、答えの `effects` に、その変更で点検の答えがどう変わったかが付く。付けなければ何も読まず、速さは今までと同じ。

- `true`：図を描かずに読める物。`permit_checks` の工程 1〜9（壁量は工程 7 の行）と、`check_drawing_set` の `model` の点検。
- `"stages"`：工程 7 の見付面積の照らし合わせと工程 10 も読む（画面の工程のパネルと同じ範囲）。`"all"`：図面一式も作って点検する（一番重い）。
- 答え：`counts`（added・gone・changed の数）、`added`（増えた問題）・`gone`（消えた問題）・`changed`（状態か値が変わった行）。行は `id`・`title`・`stage`・`before`／`after`（状態の言葉。無かった・無くなった物は null）・`where`（通り芯の場所）・`text`（直し方の言葉があればそれも）・`was`／`is`（違う行だけ、3 行まで）・`command`・`ids`。1 つの一覧は 15 行まで（全部の数は `counts`）。
- `not_looked_at`：その範囲で見ていない物と、読めなかった物。ここにある物は「変わらない」とは言っていない。
- `batch` では、中のどの手順に付けても、全体で最後に 1 回だけ。初めの 1 回は変更の前も読むので長い。続けて付ければ、前の答えで読んだ物を使う。
- 点検の答えの比べで、合否の判断ではない。

### 書いた物を読み返す（docs/lanes/mcp-thick.md、2026-12-03）

- **書く命令には、必ず読み返しの命令がある。** `describe` の `model_write` の各要素に `read_back`（読み返しの命令の名前）が付く。MCP の道具の説明の最後にも「Read back with ○○.」と出る。足し忘れると `tests/test_mcp_thick.cpp` が落ちる。
- 書いた後は、`.sbr` を開いて確かめずに、`read_back` の命令で確かめる。
- 屋根の部品（docs/lanes/roofparts1.md）：`add_roof_part`（軒樋 roof_gutter・竪樋 downspout・雪止め snow_guard・トップライト skylight・換気棟 ridge_vent を屋根に置く。`all` ですべての軒先、`from_drainage` で配置図の竪樋から）・`change_roof_part`（渡したキーだけ直す）・`remove_roof_part`・`roof_parts`（読む：置いた物と、部品が付く線）。`site_info` の `roof_downspouts` は、屋根に置いた竪樋（`set_site_drainage` には持たない）。
- 新しく足した読み返し（どれも読むだけ）：
  - `site_info`：敷地の命令が入れた物を、命令の名前の下に、その命令と同じキーで返す。`boundary`（set_site_boundary）・`roads`（set_site_road、`first` が前面道路）・`north`（set_site_north）・`zone`（set_site_zone）・`height_conditions`（set_site_height_conditions）・`energy_route`（set_energy_route）・`ground`（set_site_ground と set_ground_zones）・`drainage`（set_site_drainage）・`fire_spread_conditions`・`vicinity_map`（set_vicinity_map）・`exterior`（set_exterior_works）・`passage`（set_site_passage）。無い物は null。
  - `set_exterior_works`（docs/lanes/exterior1.md）：外構（`works`：門扉・門柱・駐車・アプローチ・舗装・植栽帯・樹木、`heights`：計画高・現況高、`none`：「無い」と決めた種類、`source`）。渡したキーだけを入れ替える（`works` はその全部）。読み返しは `site_info` の `exterior`。実施図（`purpose: construction`）の「外構図」「外構表」と「塀・門の断面図」（塀・門柱・門扉、入れた寸法だけ。既存の塀は薄い線）に出る。門柱は `footing_width_mm`・`footing_depth_mm`・`embedment_mm`（基礎の幅・丈・根入れ）と `bar_diameter_mm`・`bar_spacing_mm`（鉄筋）も。塀（`set_site_fences`）の基礎の幅は `footing_width_mm`、控壁の高さは `buttress_height_mm`。枠の見込みとちりは `set_opening_fittings` の `frame_depth`・`reveal`（室内の仕上げの面から、0 は面一）。どれも入れなければ「未入力」。近い 2 点の計画高（現況高どうしも）の差から、地面の勾配の矢印と 1/n が出る。塀・ます・排水・擁壁・浄化槽・ポーチは、それぞれの命令の入力から描く。
  - `set_site_markers`（docs/lanes/refcompare2.md）：敷地境界の点ごとの境界標（杭）の種類（`points`：`point` 1 = K1 か `at`、`marker`、`note`）と確認資料。測量図などで確かめた物だけ入れる（無い点は「未入力」）。敷地面積求積図の「境界の点と辺」の表に出る。読み返しは `site_info` の `markers`（辺の名前・長さ・接する所も返す）。
  - `site_passage`・`set_site_passage`（docs/lanes/refcompare1.md）：敷地内の通路（令第128条。`passages`：出口から道までの線・有効幅・備考）と主な出入口（`entrance`、無ければ玄関の外の扉）。読む方は、令第127条で当たるか・要る幅・候補の線も返す。幅はアプリが推さない。配置図に出る。
  - `fire_spread_conditions`：延焼の基準線を set_fire_spread_conditions と同じキー（`boundaries` [{start, end}]・`parallel_road_confirmed`・`source`）で。読んだ物をそのまま書き戻しても何も変わらない。
  - `list_fixtures`（docs/lanes/fixtures.md）：place_fixture で置いた水回りの器具。製品・位置（外形の中心、床）・正面の向き・左右反転・大きさ・外形・**室**・照合（ユニットバスは据付必要寸法と室の内法、便器は取付最小スペース＝目安）。`fixture_catalog` がカタログ（種類・系列・出典・サイズ）、`place_fixture`（`front` を省くと画面のクリックと同じ置き方）・`change_fixture`（サイズを選び直すと背の位置はそのまま、`refit` で置き直す）が書く命令。
  - `list_furnishings`（docs/lanes/furniture1.md）：place_furnishing で置いた造作（玄関収納・カウンター・棚・押入の中段と枕棚・ハンガーパイプ・洗面台・キッチン・手すり・紙巻器・タオル掛け・鏡・物干し金物・カーテンレール・ニッチ・吹抜けと階段の柵。後ろの下地の範囲 `backing_width`・`backing_bottom`・`backing_top`、`shelf_type`・`drawers`・`drawer_side`・`bars` は [fitout1](lanes/fitout1.md)）。符号（造N、同じ物は同じ符号）・寸法・位置（背の中央、床）・室・`missing`（未入力の言葉）・`guide`（寸法が目安のまま）・`problems`（壁から離れている、戸の前など）。`furnishing_catalog` が種類と既定の寸法、`place_furnishing`（`position` に近い壁へ背を付ける。`furnishings` で何個でも 1 回）・`change_furnishing`（渡したキーだけ直す。`keep` で幅を変えた時に残す端、`refit` で壁に付け直す）が書く命令。材料・仕上・金物・下地は、人が言った事だけを入れる。
  - `detail_inputs {id?}`・`set_detail_inputs {id, values}`（docs/lanes/partdetail2.md、実施図の部分詳細図だけ）：階段（踏板・蹴込み板・側板・手すりの受け）、土間のある室（上がり框・土間の仕上げと下地・式台の受け）、バルコニーと屋上の床（勾配・下地・防水の立上り・水切り・笠木・手すりの取付け・軒天）の材・厚さ・留め方。`detail_inputs` は部位ごとの `fields`（`key`・名前・単位・範囲・選択肢・今の値）、`missing`（未入力の物）、`model`（モデルから決まっていて、ここでは変えない値）を返す。`set_detail_inputs` は渡したキーだけ変え、`null` か `""` で消す（1 呼びが Undo 1 回）。分からない値は入れない（図は「未入力」）。式台は `place_furnishing` の `kind` `entrance_platform`（近い上がり框に付く）。
  - `attic_storages`（docs/lanes/rebarloft.md）：set_attic_storages で置いた小屋裏物置。面積（固定階段を含む `counted_m2`）・利用する階の床面積・`not_a_storey`（住指発第682号：1.4 m・1/2）・`floor_area_handling`（地域の取扱い：値の内／要確認／未評価。横浜市は神奈川県取扱基準 第6章）・`lines`（照らした事）・`to_check`（見る事）・`wall`（告示1100号 第三 第2項の小屋裏面積 a と式）。基礎の配筋・人通口は `generate_foundation` の `inputs.rebar`・`passages[].reinforcement` で書き、`foundation_ground_table` と段階8で告示1347号 第一と照らす。
  - `district_plan`（docs/lanes/district.md）：set_district_plan（地区計画：`status` unchecked／outside／inside_no_rules／inside、名前・地区・条例・`source`（必須）・`items`（条例の値。"none"＝定めなし、無い＝未入力）・`notification_only`（届出だけの項目）・`procedures`）と set_building_agreement（建築協定：状況・協定名・協議。確認の対象外）で入れた物と、段階1（地区計画の区域・敷地面積の最低限度・用途・建蔽率容積率・届出認定の知らせ・建築協定）と段階10（壁面の位置・高さの最高限度・垣又はさく）の行。`wall_position`（道路側・隣地側の限度、`limit_line`、`closest`、`under`）と `height`（高さ・軒の高さ・軒で選んだ真北方向の行）。値は条例の別表から人が写す（アプリは持たない・推測しない）。画面：敷地 › 地区計画・建築協定…
  - `permit_intake_review` の `attachment_exemption`（docs/lanes/smallfix7.md）：新3号（法第6条第1項第3号）を建築士が設計した時に添付を要しない図書（法第6条の4第1項第3号・令第10条第3号／第4号・規則第1条の3第5項第2号 表二）。`state`（適用／候補／要確認／適用しない）、入力の `building_class`・`architect_designed`（set_project_outline。推測しない）と、モデルの階数・延べ面積から読んだ `building_class_from_model`・`model_basis`、`documents`（図書の種類ごとに 添付不要／一部添付不要／添付が要る・根拠・図面一式の紙）、`plans_need_not_show`。照合の行の注にも出る。画面：提出図書の照合 ›「添付を要しない図書（新3号）」
  - `list_devices`：place_device で置いた機器。種類・凡例の名前・位置・風の向き・注記・付け方・燃料・発熱量・密閉式・フードの形・有効換気量とその資料、それと **室**（その階の閉じた室で、平面の中にある物）。`kind` で絞れる。（`list_equipment` は省エネの書類の機器表＝set_equipment の読み返し。別の物。）
  - `plumbing_info`（docs/lanes/mep1.md）：set_pipe_materials・set_plumbing_spec・set_electrical_service・set_fixture_plumbing で入れた物と、器具の排水の行き先（自動は最寄りの汚水ます）、系統（給水・排水・電気）。`mep_review` は表一（三）（五）（十）の明示事項ごとの入力の有無（合格は出さない）。
  - `get_section`：set_section の断面。
  - `list_openings` に、各開口の `mark`・`product`（set_opening_mark）、`daylight` {factor, basis, ventilation_m2}・`veranda`（set_opening_daylight・set_opening_veranda）、`performance` {u_value, glass, source, solar_gain, glass_solar_gain, shading}（set_opening_performance）、`fire_equipment` {spec, certification, source}（set_opening_fire_equipment）を足した。
  - `get_object` に `locked`（set_locked）と `hidden_edges`（set_edges_hidden の隠した線の番号）。
- 読むだけなのに「書く」に分けられていた命令（`list_rooms`・`get_levels`・`roof_info`・`stair_info`・`member_info`・`room_schedule`・`opening_schedule` など 19 個）を「読む」にした。AI の側は聞かずに流せる。

### 開口を点で置く（docs/lanes/mcp-thick.md）

- `place_openings` は、`at`（点）を渡せば `host`（壁）を省ける。人がクリックした所の壁に置くのと同じに、点が入っている壁を探す。`face_normal` も省ける（壁の線の左の面）。結果に使った `host` と `face_normal` を返す。
- 探すのは、壁の道具で描いた壁の、厚みの中で、**下端から上端の手前まで** の高さ。2 階の床の高さの点は 2 階の壁に入る。z は階の FL＋1000 などにする。
- 断る時（何も変わらない）：
  - 点を通る壁が無い：「点 [x, y, z] を通る壁がありません…」。
  - 2 枚に当たる（壁の端と端の境目・重なった壁）：「…2 枚以上の壁（Wall 1・Wall 2）に当たります…」。
  - `host` を渡して、点がその壁に入らず、同じ線の隣の壁に入る（交点で分かれた壁、docs/410）：「…同じ線の隣の壁 Wall 2 の中にあります…」。
  - 開口の幅が `host` の端を越えて、同じ線の隣の壁にかかる：元の断りのわけに「…同じ線の隣の壁 Wall 2 にかかります…」を足す。
- 結果の `members_in_opening[].text` は、通り芯の間隔が狭い時も文がある（docs/lanes/persona1b.md）。
- 開口の中に柱は無いが、サッシの枠の外形とすき間が両脇の柱に掛かる時は、`frame_room`（`between_columns_mm`・`asked_mm`・`max_width_mm`）と文が出る。`generate_frame` の答えでは `opening_fits`（`max_width`・`standard_width`・`shift_mm`・`head_lacks_mm`・`foot_lacks_mm`）。値と出所は docs/lanes/roughopen1.md。

### 太い編集の流れ（例：「2 階の窓を全部青く、1 つずつ 10 mm 上げて」。`level=2F`・`kind=window` の属性があれば `attributes` で一発）

1. `query_objects`（`name` / `tag` / `within` / `region` など）で対象を探し、`total` で件数を確認（必要なら `select` でユーザーに見せる）
2. `preview` に `edit_each`（`where` と同じ条件、`expect_count` = 件数）を入れて、変更セットを確認。アプリなら `propose` でゴースト表示
3. 同じ内容を `batch`（`expected_revision` つき）で確定 → Undo 1 回で全部戻せる。人は直後に GUI で数値を直せる

## 使い方

### リモートMCP接続（サービス側の利用条件あり）

「AI連携 > リモートMCP接続...」でHTTP接続口を開始し、必要なHTTPS到達経路のURLからMCPクライアント用接続URLを生成する。MCP登録・読み取り・モデル作成／編集の権限は別条件。ChatGPTのプラン別条件とPlusのWindowsデスクトップでの実測、HTTPSと認証の違いは接続マニュアルを参照する。トンネルはサービス側の利用制限を解除しない。[手順・権限・検証範囲](33_chatgpt_connection.md)を参照。

### 1. ローカルMCPクライアント（Claude Desktop / Claude Code / Codex等）から操作する

同一PCからのローカルMCPは通常HTTPSトンネル不要。クライアントは利用者が選び、特定のAIモデルや有料AI API、OpenAI APIキーを必須としない。ローカルLLMはモデルとクライアント双方のツール呼び出し対応が必要。「MCP 接続設定をコピー」のJSONが使えるかはクライアントの設定形式によるため、各製品の登録手順に従う。Codex等の開発環境で接続できることは、ChatGPT通常チャットでの編集権限を意味しない。

1. SketchBRep を起動 → メニュー「AI 連携 > 外部 AI からの操作を許可」を ON（ステータスバーに「AI 連携 ON」）
2. 「AI 連携 > MCP 接続設定をコピー」→ Claude Desktop の設定（`claude_desktop_config.json`）に貼り付け
   ```json
   { "mcpServers": { "sketchbrep": { "command": "C:\\SketchBRep\\sbr_mcp.exe" } } }
   ```
   Claude Code なら `claude mcp add sketchbrep -- C:\SketchBRep\sbr_mcp.exe`
3. 「選択している壁に幅 900・高さ 2100 のドアを開けて」などと頼む。AI の操作は画面にすぐ反映され、**Ctrl+Z で 1 手ずつ戻せる**

### 2. アプリなしでスクリプト実行（バッチ生成・CI・検証）
```bash
sbr_cli --save out.sbr tests/data/columns.jsonl     # 1 行 1 コマンド。失敗があれば終了コード 1
sbr_cli --open out.sbr --mcp                        # ヘッドレス MCP サーバー
```

## 安全設計

| リスク | 対策 |
|---|---|
| AI が壊れた形状を作る | GUI と同じ `Modeler` 経由なので、B-rep 検証・失敗時に一切変更しない・Undo がそのまま効く |
| 途中まで実行して中途半端になる | `batch` は原子的（失敗したら全ステップを戻す）。成功しても Undo 1 回で全部戻る |
| 知らないうちに外部から操作される | アプリ側は **既定 OFF**・明示的にON。通常のローカルソケットは同じユーザーのみ（`UserAccessOption`）。リモートMCP用HTTPは別途開始し、ループバック待受・秘密URL・Host/Origin検証を使う。HTTPSトンネルは利用者が用意する。OFFで両方停止。詳細は33章 |
| ファイルの上書き・消失 | 下の「ファイルを失わない決まり」。リモート接続からはファイルの命令を断る |
| 作図中に割り込まれる | AI のコマンド実行前に、作図途中のツール操作をキャンセルしてから実行 |
| 面の番号がずれる | 番号は `get_object` の結果に対応（表示・選択と同じ順序）。`{"normal": [...]}` 指定なら番号に依存しない。押し出しでトポロジーが変わったら `get_object` で取り直す方針を `instructions` で AI に伝えている |

## 活用方法（建築設計での使いどころ）

1. **言葉でたたき台**: 「8m×12m、階高 3m の 2 階建てのボリュームに、3.6m スパンで柱」→ 寸法はパラメータのまま残るので、後から GUI で直接いじれる
2. **選択 + 指示の合わせ技**: ユーザーが面を選んで「ここに 900×2100 のドア」「この壁を 200 厚く」。`get_selection` で選択を読み、`push_pull` / `set_parameter` を使う。直感操作は GUI、数の多い・面倒な操作は AI という分担
3. **繰り返し・パターン**: 柱割り、窓の等間隔配置、ルーバー、階段の段（`batch` + `copy_array`）。コンポーネント化すれば、定義を変えるだけで全部更新
4. **チェックと説明**: `list_objects` の体積・面積・外接箱から床面積・壁量・概算数量を集計、寸法の食い違い（柱の通り芯ずれなど）の指摘、モデル内容の説明文作成
5. **見て直す**: `capture_view` でビュー画像を AI が見て、見た目の確認や「ここが変」の指摘 → 修正
6. **自動化・連携**: `sbr_cli` で敷地条件 → ボリューム案を量産し STEP 出力、CI での回帰テスト、他ツール（表計算・BIM）とのつなぎ

## 今後の拡張（ロードマップ）

| 段階 | 内容 |
|---|---|
| 次 | **アプリ内 AI パネル**: Claude API の tool use で同じスキーマ（`schemaJson()`）をそのまま渡すチャット欄。API キーはユーザー設定、モデルは最新の Claude を既定に |
| 次 | **提案プレビュー**: AI の `batch` をまず半透明のゴーストで表示し、「適用 / 却下」を選べるモード（Undo に頼らない確認フロー） |
| 済 | 寸法線・通り芯のコマンド化（`create_grid` の `lines` で「通り芯 X3」を ID に引ける）。レベル（階高）は次 |
| 中期 | 面・エッジの **意味的な名前**（「上面」「押出 2 の側面 3」）。TNP 強化と合わせて、番号より壊れにくい参照に |
| 中期 | マクロ記録: GUI 操作を JSON Lines に記録 → AI が一般化して再利用 |
| 中期 | MCP の resources（モデル概要・選択状態の購読）と、変更通知 |

## テスト

| テスト | 内容 |
|---|---|
| `Transactions.*` | 失敗した batch で設定・未保存フラグ・Undo 数・revision が戻る、設定変更が 1 Undo、preview と commit の変更セット一致（回転・非表示・塗り・名前・グループ・パラメータ・定義）、効果分類 |
| `CommandApi.*`（7 件） | 箱 → 面の押し出し → パラメータ再編集 → Undo、エラー時に何も変えない、`batch` が Undo 1 回・`$N` 参照、失敗した `batch` の全ロールバック、壁に描いたドアの押し込み、スキーマ、拡張コマンドとファイル系の無効化 |
| `McpServer.*`（2 件） | initialize・通知・tools/list・tools/call（成功・失敗は `isError`）・未知メソッド・パースエラー・ping、アプリ専用コマンドのスキーマ |
| `cli_script` / `cli_reopen` | スクリプトでスラブ + 柱 4 本を作って保存 → 開き直して確認 |
| `mcp_headless` / `mcp_headless_cli` | 実バイナリに MCP セッションを標準入力で流す |
| `gui_phase1: aiReadsKeepDrawingInProgress` / `proposalShowsRotationAndHide` | 矩形の 1 点目を置いたまま AI が読み取り・preview をしても続きを描ける（書き込みは中断する）、提案が回転と非表示を拾い、適用結果と一致 |
| `gui_phase1: aiBridgeOverLocalSocket` | 既定 OFF で接続拒否 → ON にして実ソケットで作成・選択・選択読み出し・ビュー画像、保存は拒否、Ctrl+Z 相当で AI の操作を戻せる、OFF で切断 |
| Windows CI | zip に `sbr_cli.exe` / `sbr_mcp.exe` を同梱し、zip のフォルダから MCP セッションを実行 |
- マテリアル第 2 段: `update_material` に `opacity` / `texture` / `metallic` / `roughness` / `reflectance`、`duplicate_material`、`set_material_texture {material, file, width, height, colorize}`（docs/11_materials.md）


## DXF の取り込み（ヘッドレス CLI）

`import_dxf` は ASCII DXF のモデル空間を線図として取り込む。
`path` を指定する。単位不明の図面は `unitless_scale_to_mm`（既定 1）で指定する。
未対応要素があると拒否する。`allow_partial: true` のときだけ読める要素を取り込む。
成功時の `report` に取り込み数・除外要素・単位を返す。
アプリ内 AI ではファイル操作として禁止する。
DWG は GUI から ODA File Converter で変換する。
対応範囲は [24_dxf_dwg_import.md](24_dxf_dwg_import.md) を参照。
`import_jww` は Jw_cad の図面（.jww）を同じように取り込む。`path`、`allow_partial`、`group_by_layer`（レイヤごとにグループ）を指定する。文字・点・塗りがあると、`allow_partial: true` のときだけ取り込む。


## 架構チェック（段階3）

`check_frame {system:"timber", frame?, rules?, pair_budget?}` は読み取り専用。
4段階の結果、対象ID、理由コード、測定値と単位、必要値と出典、検査器の版、検査時のrevisionを返す。
例：`{"command":"check_frame","args":{"rules":["MOD-01","TMB-01"]}}`。

階段の上の開口（[stairfix1](lanes/stairfix1.md)）：架構が階段の上に開けた穴が、ただ 1 つの開口。`open_floor_for_stair` で開けた床の板と天井は、その穴と同じ大きさになり、架構を作り直すと付いて来る。`check_drawing_set` の `model` に、`stair_hole_floor`（開口の中に残った床の板・壁）と `stair_meets_frame`（階段の段が梁・柱・壁に食い込む長さ。`text` に mm、直し方に階段の端を何 mm 手前にするか）、`stair_through_ceiling`（階段の下の室の平らな天井に段が当たる最大の mm と、段の裏の床からの高さ。直し方は `set_room_finish` の `ceiling_height: 0`・`no_ceiling: true` か、低い天井高）が出る。

床の開口（[framefix1](lanes/framefix1.md)）：`generate_frame` の `stair_openings` は `auto`（既定：階段の上の開口を階段の端までにし、升目の途中に受け梁。階段を動かして作り直すと付いて来る）・`grid`（通り芯の升目まで）・`off`。答えの `stair_openings` に受け梁の位置 `edge_beams`、`merged_beams` に 1 本にまとめた梁と終わる id（`gone_ids`）、`void_openings` の `given_in_part` は人の開口が一部だけの吹抜け。

小屋組の振れ止め（[sway1](lanes/sway1.md)）：`generate_frame` の `roof_sway {members: none|nuki|brace, when: over600|all, route: null|notice691_3}` で、母屋・棟木の下に並ぶ小屋束の間に小屋貫（`roof_nuki` 27×105）か桁行筋かい（`roof_sway_brace` 15×90、端部 N50×2）を作る（結果の `roof_sway`：made・lines・skipped・not_reached）。`check_frame` の `SWAY-01`：`route` が `notice691_3`（平28国交告691号 第三号の小屋ばり組と人が決めた）の時だけ、600 mm を超える小屋束に振れ止めが無いのを不合格（`required.fix`）、ほかは「振れ止めを図に示す」の未評価の行（令46条3項、寸法の決まりは無い）。
未評価を合格と扱わず、結果によって人の編集を止めない。
詳しい判定範囲・情報不足・接合の扱いは [56_frame_checks_stage3.md](56_frame_checks_stage3.md)。


## 拾い出しと伏図（段階4）

`take_off {system:"timber", within?, tags?, visible_only?, stock_length?, include_csv?}` は読み取り専用。
配置数・役割・断面・長さ・材積・実形状体積・定尺換算を返す。未評価の量は空欄にし、0で埋めない。
`export_drawing {kind:"framing", preset:"second_floor", within?, tags?, path, scale?}` で伏図をDXF/JWWに出す。
同じ対象条件の拾い出し表と符号が対応する。詳しくは [57_quantities_framing_stage4.md](57_quantities_framing_stage4.md)。

## 壁量（段階5）

`set_wall_calculation {inputs}` で耐力壁・荷重と係数表の写しを保存する（Undo可）。
`check_wall_quantity {inputs?, include_csv?}` は読み取り専用で、階・X/Yごとの比較と壁内訳、未評価理由、
根拠・版・施行日・確認日の但し書き、検査時revisionを返す。`check_frame` のLAT-01にも反映する。
荷重は上階を含む累積kN。形状から仕様・荷重を推測して入力しない。
同梱表は `get_construction_guide`、保存済みの表は比較結果の `table_snapshot` で確認する。
詳しい入力・適用範囲は [58_wall_quantity_stage5.md](58_wall_quantity_stage5.md)。

`list_wall_bays {ids?:[wallId], elevation?:worldZ_mm}` は、開口の横幅を除いた壁の幾何的な区間候補を
読み取り専用で返す。host、世界座標のstart/end、t0/t1、geometry_height_mm、source_signature、
document sequenceとrevisionを持つ。候補IDはスナップショット内だけで有効。
未対応の壁・加工はexcluded、非表示の壁は省略数を返す。柱・横架材・施工仕様・壁倍率は未確認で、
壁量には自動計上しない。詳細は [64_wall_bay_candidates.md](64_wall_bay_candidates.md)。

`wall-bays-2` では既存柱の位置でも分割し、`supports` に両端柱・上下材の候補と状態、
`frame_geometry` と `joint_distances_mm` に実形状の接触・隙間を返す。
`split_at_posts:false` は従来の開口除外区間を維持する。仕様確認・接合耐力とは別の幾何診断で、
壁量には自動計上しない。[65_wall_bay_member_references.md](65_wall_bay_member_references.md) を参照。

`generate_frame` の `interior_sills:[{from:[i,j],to:[i,j]}]` は内部の通りの土台（1スパン1本、外周は拒否）。`sills_under_braces:true` で1階の内部の筋かいの下にも土台。
`generate_frame` の `sill_packing`（mm、既定 20）は土台の下の基礎パッキン（土台天端＝基礎天端＋パッキン＋土台せい）。この架構から作る基礎は同じすき間を `packing_mm` にする。`member_sections:{frame_key:断面ID|null}` は部材ごとの断面（梁ごとのせい）で、作り直しても残り、下の柱・束・間柱は梁の下端まで伸び縮みする。選んだ部材の ID からは `set_frame_member_sections {members, section, preview?, expected_revision?}`（docs/lanes/frameinputs.md）。建具の種類 `projected`（すべり出し窓：`pivot` vertical＋`hinge`／horizontal）と、扉の `transom`（欄間付き、mm）。
同じ通りの1階の大引はその区間を外す。べた基礎の `inner_depth` は内部の地中梁（初期0＝なし）。[詳細](73_interior_sills_and_ground_beams.md)。

`check_structure {frame_rules?}` は読み取り専用の構造診断のまとめ（壁量の行・耐力壁の世界座標・架構チェックと支持先の印・未評価の一覧）。画面の重ね描きと同じ関数。四分割法・N値は未評価として返す。[詳細](74_structure_diagnostics_overlay.md)。

`structure_assist {storeys?, cell_mm?, wind_cut_mm?, floor_band_mm?, span_depth_limit?, limit_basis?}` は読み取り専用。モデルの形から、階・方向ごとの見付面積（床面＋1.35m以下を除く）、床スラブの面積と平面の範囲、柱直下率と陸立ちの柱（何に乗っているか）、梁ごとの支点間スパンと梁せいの比を返す。`suggested_wall_floors` は `set_wall_calculation` の floors と同じ形の案。荷重・接合・断面・法適合は評価しない。[詳細](87_structure_assist.md)。

`check_wall_quantity` は `quarter_balance`（四分割法：階・方向ごとの側端部分の必要・存在・充足率、壁率比、判定）と `quarter_balance_basis` も返す。入力は `floors[].plan:{x:[min,max],y:[min,max]}`（任意で `side_areas_m2`）。下屋・一部だけ上階が載る側端部分は未評価。[詳細](76_quarter_balance.md)。

数えていない壁（[wallpart1](lanes/wallpart1.md)、docs/406 その 33）：数えてよいか決められない耐力壁は 0 として比べ、`rows[]` に `walls_left_out {id, place, spec, reasons, text}` を足す。除いても足りれば `status: pass`＋`uncounted_walls {ids, reasons, text}`、足りなければ `status: not_evaluated`＋`to_confirm: true`（要確認）・`shortage_m`・`state_text`。`quarter_balance` は、除いても両側端とも充足率が 1 を超える時だけ `pass`＋`uncounted_walls`、ほかは `to_confirm`。その壁に付く柱の `column_n_values` は未評価。

面材が材に届いているか（[outerface1](lanes/outerface1.md)、告示1100号 第一 第一号・第二号）：`check_wall_quantity` の `panel_contact_notices`（`check_structure` は `wall_quantity.panel_contact_notices`、`column_n_values` にも）に、面材の耐力壁の板が柱・間柱・横架材のどれかから離れている階・方向を「要確認」で返す。`{status, floor, name, direction, walls, per_wall, max_gap_mm, members, counted_walls, text, sheet_text, basis}`。数え方と合否は変えない。`check_frame` は規則 `PNL-03`、`bearing_walls` は壁ごとの `panel_contact`。架構に板が無い壁は測れないので何も言わない。直すには `align_outer_beams {frame?, outer_beams?: "column_face"|"centre", preview?}` か `generate_frame` の `outer_beams`（新しく作る架構は `column_face`。値の無い前の架構は、作り直しても `centre` のまま）：外周の土台・胴差・桁の外面を柱の外面にそろえる。結果の `outer_beams {aligned, offsets_mm, left, column_half_mm}`。通り芯と計算は変わらない。

片筋かいの向き（[gable1](lanes/gable1.md)）：`check_wall_quantity` の `brace_notices`（`check_structure` は `wall_quantity.brace_notices`）に、片筋かいが全部同じ向きの階・方向（`scope: storey`）と通り（`line`）を「要確認」で返す。`{status, floor, direction, upper_end, walls, text, sheet_text, basis, proposal {turn_walls, text}}`。設計の注意で、合否は変えない。`text` の初めの 2 文（`sheet_text`）が耐力壁配置図の注に、`text` の全部が `check_drawing_set` の warning `braces_one_way` に出る。向きを替えるのは、人が決めてから（`add_bearing_wall` で入れた壁は `remove_bearing_wall` → from と to を入れ替えて `add_bearing_wall`、それ以外は `generate_frame` の `braces` の from と to を入れ替える）。

手で入れた値とモデルの値（[oneanswer1](lanes/oneanswer1.md)）：見付面積・床面積・平面の範囲・高さ h・重さ・Lw・準耐力壁等の内法寸法は、入れた値での判定の後、モデルの値でも判定する（`checkWallQuantity` の中の 1 か所）。入れた値なら足りてモデルの値で足りない行は `not_evaluated`・`to_confirm:true`・`model_short:true`（要確認）で、`state_text`・`model_check {required_m, existing_m, shortage_m, differs}` が付く。入れた値と `required_m` は変えない。どちらでも足りる時は `pass` と参考の注。命令・窓・工程・表・図面の点検は全部この答えを読む。

壁量の入力の確かめ：`set_wall_calculation` に `eccentricity {checked, basis, rows: [{floor, direction, ratio}]}`（告示1100号 第四ただし書き。全部の階・両方向が 0.3 以下で四分割法の行が合格・`exempt`。足りない・超える時は `eccentricity_note`）と、`column_size.notch_checked`・`notch_basis`（令43条4項を人が確かめた事）。`column_table` に `article43`（`paragraph2`：地階を除く階数・1 階の 13.5 cm 未満の柱、`paragraph4`：行ごとの所要断面積とその 1/3・確かめた事）（[wallrates](lanes/wallrates.md)）。`check_wall_quantity` は壁に `floor_receiver`（別表第四の項・倍率・根拠）（[wallrates2](lanes/wallrates2.md)）。入力の床面積がモデルと違えば `model_differs`、見付面積の概算と違えば `wind_estimates`、行に `input_differs`・`input_notes`（[persona3a](lanes/persona3a.md)）。準耐力壁等の 1/2 は地震の必要壁量と比べる。N 値の準耐力壁等 0 は、各階・各方向とも 1/2 以下の時だけ（結果の `semi_walls_as_zero`）（[bugfix1](lanes/bugfix1.md)）。

梁の検定の続き（[beam2](lanes/structurecalc.md)）：`beam_detail_checks {status?, kind?, key?}` は読み取り専用。梁の支えの間ごとに、欠き取りを引いた断面の曲げ、梁に載る耐力壁が足す曲げとせん断、両端の継手・仕口が受ける力（支えの真下に柱がある端は梁のせん断と同じ、ほかは支えの反力の全部。違う所は `why` に理由）、積載を応力用とたわみ用に分けたたわみを、式と途中の値つきで返す（`within`・`over`・`not_evaluated` と `missing`）。荷重・材・積雪は `set_load_inputs`・`set_beam_timber`・`set_member_check` の入力、耐力壁は `set_wall_calculation` の 2 階から上の壁。`set_beam_detail {notches?, places?, sag_section?, joints?, ends?, sag_limits?, walls?}` は、欠き取りの寸法か割合・仕口の受ける部分の寸法か Ae・金物の短期耐力・たわみの限度・壁の耐力を出典つきで入れる（鍵ごとに置き換え、null で消す。1 回の元に戻す）。割合・耐力・限度は法令の本文に無いので、推定で埋めない。参考値で、適合の判定ではない。

耐風梁・外周の柱・横架材の軸力（[windbeam1](lanes/structurecalc.md)）：`wind_beam_checks {group?: beams|columns|axial, status?, key?}` は読み取り専用。吹抜け・階段に面する梁の鉛直と風の 2 方向の曲げ・せん断・横のたわみ、外周の柱の面外の風、水平構面と耐力壁の通りから入る軸力と曲げを、式と途中の値つきで返す（`links` にどの章から受けたか、`missing` に足りない物）。`set_wind_beam {held?, splice?, end?, sag?, strength?, axial?, buckling?}` は、ほかの章に無い値だけを `{だれ: {value, source}}` で入れる（`source` が無ければ断る。null で消す。1 回の元に戻す）。値を推測して入れない。`set_beam_detail` の `notches` は `joist`・`rafter`・`crossing`・`bolt` も受け、`parallel {member:<key>: {panel, source}}` は人が並列材の条件を満たすと示した時だけ。

地盤・鉄筋・コンクリートの許容応力度と接地圧（[ground2](lanes/ground2.md)）：`set_ground_stress {ground?, rebar?, concrete?, loads?}` は、令93条の表の地盤の種類、土質試験・平板載荷試験の値、短期の値、液状化のおそれ、鉄筋の種類、設計基準強度、建物と基礎の重さを出典つきで入れる（書いた区分だけ置き換え、null で消す。1 回の元に戻す）。`ground_stress` は、地盤（令93条・平13国交告1113号 第2 の (1)〜(3)項）・鉄筋（令90条・平12建告2464号）・コンクリート（令91条・平12建告1450号）の長期と短期の許容応力度、モデルの布基礎・べた基礎の底の面積、接地圧と地盤の許容応力度の比べを返す。どれも参考値で、足りない物は名指しして合計を出さない。底盤・立上りの検定は無い。

水平構面（床・屋根）の検定（参考値）：`floor_diaphragm` は読むだけ。`storeys[].directions[]` に耐力壁線 `lines`（P下・P上）と区間 `bays`（`qa_kn`・`parts`・`cases.k`／`cases.w` の `q0_kn`・`q1_kn`・`m0_knm`・`m1_knm`・`ratio0`・`ratio1`）、`joints`（外周の継手・仕口 T = |M|/h）、`brace_tops`（筋かい上端の横架材 T = Pa×Cμ）、`missing`（足りない物）、`notes`（確かめる事）、`rows`・`joint_rows`（告示1347号の表の行）。`status` は within｜over｜not_evaluated で、適合の判定ではない。`set_floor_diaphragm` は `lines`（耐力壁線の負担 kN。`source` が必須）、`surfaces`（床・屋根の行 `row` か `kn_m`＋`source`）、`areas`、`braces`、`brace_regions`、`joints`、`joint_unit_kn`、`brace_plate`、`friction`、`wall_pa` を 1 回の元に戻すで入れ、同じ結果を返す。`storey` は結果の `storeys[].name`（レベルの名前）で渡す。[詳細](lanes/structurecalc.md)

必要壁量の Lw をモデルの荷重から（[lw1](lanes/lw1.md)）：`set_wall_calculation` の floors で `weight_kn`・`area_m2` を空けると、`set_load_inputs` の行・値（令第84条、床の積載は令第85条（は）600 N/㎡）とモデルの部位から各階の Σwi を、床面積はモデルの法の床面積を使い、Lw = Ai·C0·Σwi/(0.0196·Afi)（告示1100号 第三、令和7年国交告第215号）。行・値の無い部位があれば Lw は未評価で、足りない物を `rows[].lw_model.missing` に名指し。人の `lw_cm_m2`・`weight_kn` が先（`rows[].lw_route` given_lw / given_weight / model、`rows[].lw_model` にモデルの値を並べる、`rows[].seismic_weight` に内訳。外壁が軒で終わり屋根まで描かれていない所（妻の三角・片流れの高い側）は足して、`undrawn_walls` に足した分か「要確認：…入っていません」を書く（[gable2](lanes/gable2.md)））。階に `extra_kn`・`snow_kn`・`performance_extra_m2`（各 出典つき）。`lw_options {round_up, performance_area, snow}` は法ではない（安全側の選び方）で初めは切。`set_load_inputs` の部位に `floor_upper`・`floor_live_seismic`・`purlin`・`floor_beam_upper`。

令第84条の表に無い材の荷重（[loadsets1](lanes/loadsets1.md)）：`load_inputs` の `table` には、公的な資料から読んだ行（id が `src_` で始まり、`source`・`url`・`includes`・`excludes` を持つ）もある。`parts[].candidates [{row, why}]` はモデルの層・仕上げから当たりそうな行、`candidates_note` は出せない理由。候補は見せるだけで、`set_load_inputs` で選ぶまで入らない（決めるのは人）。`load_inputs {try: {部位: {row} か {n_m2, source} か null}}` は、何も変えずに `trial`（`check_beams`・`check_upper_column_beams` の本数の前後、`settled`、`still_missing`）を返す。`set_load_inputs {parts, keep_others: true}` は名指しした部位だけ変える（null で取り消す）。選んだ行と出典は、梁の検討の `assumptions` に出る。

建物の重さと地震力（[seismic1](lanes/seismic1.md)）：`seismic_load`（読むだけ）は、階ごとの `w_kn`・`sum_kn`・`alpha`・`ai`・`ci`・`qi_kn`・`pi_kn` と、部位の行 `parts`、係数の出どころ `factors`、足りない物 `missing` を返す（令第88条、昭55建告第1793号）。足りない物がある間は `not_evaluated` で合計なし。`set_seismic_inputs {soil {type, source}, soft_ground, height_m, heavy_snow {is, source}, others {部位: {value, source}}, storeys {階: {extra_kn, extra_source, snow_kn, snow_source}}}` は、与えたキーだけ変え、null で消す。屋根・壁・天井・床の重さは `set_load_inputs`、Z は `set_site_region {accept: ["seismic_z"]}`。壁量計算に入れた高さ・区域・階の荷重はそのまま使う。参考値で、合格の判定はしない。
風圧力（[wind1](lanes/wind1.md)）：`set_wind_load {roughness: I|II|III|IV, source, split: half|fl1350, height_m, eave_height_m}`（書いたキーだけ変える。null・"" で外す。粗度区分は人の言葉でだけ入れる）と、読み取り専用の `wind_load`。令第87条・平12建告1454号の H・Er・Gf・E・V0・q と、`rows`（方向・階・面積・q・Cf・力・層せん断力。上の階から）、`sides`（風の 4 つの向きと面ごとの係数、基礎へ直接伝わる分）、`roof`（屋根の面ごとの Cpe・Cf・1 ㎡ あたりの風圧力。吹上げは係数まで）。粗度区分・V0・高さ・階のどれかが無ければ `not_evaluated` と `missing`（面積だけ出す）。`reading`（階への分け方は法の定めでなく読み）と `notes` を数字と一緒に伝える。

接合部の引抜き力（[joint1](lanes/structurecalc.md)）：読み取り専用の `column_joint_checks {storey?, status?}` は、柱頭・柱脚の引抜き力 T＝ΔQa·H·B＋Σ上の階（·β·α）−Nw を力の向きごとの式（`columns[].cases[]`）で出し、実際の風の時の屋根の吹上げ（`storm`・`wall_share`・`lift_kn`、[structaudit3](lanes/structurecalc.md)）も同じ所に並べ、付けた金物の許容引張耐力と比べ（`ends.head`・`ends.foot`）、筋かいの端の引張力も見る（`braces[]`）。N 値（`n_value`・`n_joint`）を並べる。入力は `set_column_joint_check {capacity, brace_joint, axial, storey_ratio, friction, corner_head_b, unit_shear}` で、どれも `source`（出典）が要る。値を推し量って入れない。軸力・検定比が無い時は引抜きを大きめに見て、それで足りなければ `not_evaluated` と `missing`。参考値で、適合とは言わない。付けた金物は `set_column_joints`。長期・積雪時に鉛直の荷重だけで引き上げられる柱は、`capacity` の `ta_long_kn`（長期の許容引張耐力、出典つき、短期以下）と比べて `ends.*.vertical[]` に出す（無ければ `not_evaluated`、[structfig1](lanes/structurecalc.md)）。

柱の軸力・座屈・めり込み（[post2](lanes/structurecalc.md)）：読み取り専用の `column_post_checks {storey?, status?}` は、屋根・天井・壁・床の荷重（令第84条の行・令第85条の柱用の積載）を梁の支えへてこの割合で配り、上の階から土台まで流して、柱ごとの軸力（`columns[].axial`、渡してくる物ごとの内訳 `parts`、荷重の釣り合い `balance`）を出す。令第82条の組合せごとの座屈と、外壁の柱の面外の風との組合せ（`columns[].cases[]`）、柱脚のめり込み（`bearings[]`）を見る。引張りになる組合せは圧縮の比を出さず `kind: "tension"` と `pull_kn`（`status: "not_needed"` は引抜きの検定が見る物、常時は `not_evaluated`）。入力は `set_column_post_check {snow, column_timber, live, wind, bearing, tenon, columns}` で、数には `source`（出典）が要る。地震・暴風で壁が柱へ入れる圧縮・速度圧・めり込みの基準強度は、入力が無ければ `not_evaluated` と `missing`。推し量って入れない。`member_forces` は柱ごとの軸力（ほかの検定へ渡す形）。参考値で、適合とは言わない。

基礎の接地圧と転倒（べた基礎 [ground3](lanes/structurecalc.md)、布基礎 [structcalc1](lanes/structurecalc.md)）：`foundation_pressure`（読むだけ）が、仕様の照合（`spec`、平12建告1347号）、区画ごとの長期（`regions[]`：重さの内訳 `parts`、`pressure_kn_m2`・`effective_kn_m2`・`ratio`、途中の式 `lines`）、X・Y × 地震・風の転倒と短期（`overturning[]`）、足りない物（`missing`）を返す。`set_foundation_pressure {concrete_unit?, qa_short?, live?, storeys?, extras?, snow?, first_floor?}` はモデルに無い値を出典つきで入れる（布基礎は `first_floor {to: "strip"|"ground", source}`＝1 階の床の重さを布基礎に載せるか地面へ逃がすかと、`set_ground_stress` の `loads.soil_kn` が要る。渡した項目だけ変わり、null で消える。1 回の元に戻す）。参考値で、適合とは言わない。

軒先・けらば・屋根ふき材の風（[eave1](lanes/structurecalc.md)）：読み取り専用の `eave_checks {group?, status?}` は、屋根を下から持ち上げる風を参考値で出す。`members[]`＝垂木（軒の出・支えの間）と軒桁・母屋・棟木（けらばの出・支えの間）の曲げ、`joints[]`＝垂木の接合部の引張、`wind_beams[]`＝外周で吹抜けに接する梁の面外の風と鉛直、`roofing[]`＝令82条の4・告示1458号の部位ごとの引きはがす力。行ごとに `cases[]`（式の文つき）・`ratio`・`worst`・`missing`。垂木は屋根の面ごとに、場合ごとのいちばん厳しい 1 本。入力は `set_eave_check {wind, increase, rafter_timber, roof_dead, sections, joints, roofing, wind_beams}`。金物の耐力・ふき材の許容の引上げ荷重・断面の残りは `source`（出典）が要り、無ければ `not_evaluated`。`wind` は風圧力の計算と同じ場所（`wind_load`）に 1 つだけ持つ。母屋・棟木・軒桁・耐風梁の材は `set_beam_timber`、屋根の重さは `set_load_inputs`、V0 は `set_site_region`。

基礎梁と底盤の曲げ・せん断（[fbeam1](lanes/structurecalc.md)）：`foundation_beam_checks`（読むだけ）が、立上り 1 本ごとの長期・短期のせん断と曲げ（`beams[]`：断面 `section`、交わる基礎梁の間の力 `spans`（途中の柱・壁の端は支えに数えない）、壁の脚の力 `feet`、検定 `checks`、途中の式 `lines`）、人通口・玄関に残る断面（`beams[].openings`）、底盤の区画ごとの曲げ（`slabs[]`）、布基礎の底盤（`footings[]`）、足りない物（`missing`）を返す。断面と配筋は `generate_foundation` の `rebar` から。`set_foundation_beams {steel?, concrete?, young?, short_shear?, short_pressure?, shear_factor?, unit_shear?, inflection?, faces?, pressure?, walls?, storey_ratio?, beams?, slabs?, openings?, slab_table?}` はモデルに無い値を出典つきで入れる（渡した項目だけ変わり、null で消える。1 回の元に戻す）。参考値で、適合とは言わない。

`add_bearing_wall {wall?, from, to | columns:[id,id], storey?, kind, kind2?, verified?, id?, height_mm?, brace_section?, pattern?, frame?, preview?, expected_revision?, on_modified?, complete_when_enough?}` は耐力壁を 1 か所入れる（M-5）。`complete_when_enough: true`（既定は false）は、適用した時に、その階の壁量と四分割が両方向とも足りていれば「壁入力完了」も同じ 1 回で付ける（答えの `walls_complete.marked`。長さだけ足りた階は `balance`）。画面はいつもこれを使う。区間は壁と通り芯の交点（`"X6/Y1"`）・柱の id・`[x, y]`、または柱 2 本。種類は壁量の表の行（`brace_45x90`・`brace_cross_45x90`・`plywood_n50_150` など）。筋かい・端の柱・1 階の内部なら土台・端の柱の柱頭柱脚の接合（N値。製品は選ばない）・壁量の壁を、1 回の元に戻すで入れ、架構から作った基礎は同じ入力で作り直す。開口のある区間・もう筋かいがある区間・表に無い種類・入れると `check_structure` に新しい不合格が出る入れ方などは、何も変えずに `refused`［{rule, reason, fix}］で断る。既定はプレビューで、適用は `preview:false` とプレビューの `revision`。`verified:false` は壁量に登録するが数えない。読み返しは `bearing_walls {}`（入れた耐力壁ごとの区間・種類・今の筋かいと端の柱・接合・壁量への効き）、外すのは `remove_bearing_wall {id, preview?, expected_revision?, on_modified?}`。画面は壁を選んで「この壁の耐力壁」の「耐力壁 bwN を外す」、または耐力壁の筋かい・面材を選んで「耐力壁を外す」（lane gui2）。画面は壁（か柱 2 本）を選んで属性パネルの「耐力壁を入れる」、または 木造 › 耐力壁を入れる...。[詳細](lanes/bearingwall.md)。

面材の耐力壁（M-7）：`add_bearing_wall` の `kind` を面材の行（告示1100号 別表第二：`pb_mdf_n50_75` (一) 4.3・`plywood_cn50_75_9` (二) 3.7・`osb_n50_75_9` (三) 3.7・`plywood_n50_150` (四) 2.5・`particleboard_n50_150` (五) 2.5）にすると、架構に面材の板（`wall_panel`。1 枚ずつ、材料・厚さ・くぎの種類と間隔を持つ）、継ぎ目の下に柱・間柱が無ければ継ぎ目の間柱（45×105）、板の中の受けが 500 mm を超えれば間柱、横の継ぎ目が横架材から外れれば受け材（胴つなぎ `panel_blocking`）を作る（`generate_frame` の `panels`）。`panel {material?, thickness_mm?, grade?, exterior?, nail?, edge_spacing_mm?, field_spacing_mm?, side?, sheet_width_mm?, sheet_height_mm?}` で仕様を渡せる。渡さない物は描いた壁の型の面材の層（構造用合板 9 mm、外壁なら屋外壁等）、無ければ表の行の物。仕様が表の行に合わない時は入れるが壁量に数えない（`panel_problems`、`check_wall_quantity` は理由つきの未評価）。筋かいとの併用（`kind2`）は倍率の和で 7 まで（告示1100号 第二第十三号）。`kind2` に面材の行（同じ行でもよい）を入れると両面張り（別表第十一(一)、和で 7 まで。反対の面の仕様は `panel2`、既定は `panel` と同じ。[refbuild1](lanes/refbuild1.md)）。照合は `check_frame` の PNL-01（縦の継ぎ目と端の柱・間柱）・PNL-02（横の継ぎ目と上下の横架材・受け材）。`bearing_walls` に `panel`・`panel_problems`・`panel_sheets`・`panel_studs`・`panel_blocking`。画面は属性パネルの「耐力壁を入れる」と 木造 › 耐力壁を入れる... の窓（lane gui2）で、面材の行を選ぶと「面材」「くぎ」を選べる。[詳細](lanes/facepanel.md)。

耐力壁の種類の残り（[docs/lanes/wallrates.md](lanes/wallrates.md)）：`add_bearing_wall` の `kind` に、告示1100号 別表第一の木ずり等（`lath_one_side` 0.5・`lath_both_sides` 1.0。架構の部材は作らない）、15×90 の筋かい（`brace_15x90` 1.0）、たすき掛け（`brace_cross_15x90` 2.0・`brace_cross_30x90` 3.0・`brace_cross_90x90` 5.0）、別表第二 (六)〜(十四)（`hardboard_n50_150` 2.0・`cement_board_n50_150` 2.0・`magnesium_board_gnf40_150` 2.0・`pulp_cement_gnf40_150` 1.5・`gypsum_structural_a_150` 1.7・`gypsum_structural_b_150` 1.2・`gypsum_board_150` 0.9・`sheathing_sn40_100` 1.0・`lath_sheet_n38_150` 1.0）。`panel.class`（ハードボード 450/350、木片セメント板 0.9C）、`panel.lath_thickness_mm`（ラスシートのメタルラス）。せっこうボードの行は外壁では既定で室内側、外側の面では数えない（屋外壁等以外に限る）。

床勝ちの面材と土塗壁（[docs/lanes/wallrates2.md](lanes/wallrates2.md)）：`add_bearing_wall` で床の上に立つ面材（室内側・内部の通り）は、告示1100号 第一第六号の床勝ちとして、架構に受け材（N75、別表第四の幅・くぎの間隔）を作り、別表第四の倍率で数える（せっこうボードA種 1.6・B種 1.0）。別表第四に無い材料・床の下に土台や梁の無い所は数えない。`kind` に `mud_wall`（土塗壁、別表第一 (一) 0.5）。`bearing_walls`・`generate_frame` の `panels` の結果に `floor_receivers`（作った受け材）か `floor_receiver`（作らない理由）。`check_frame` の PNL-02 は、受け材に載る床勝ちの板の足元も見る。 入隅で 2 つの壁の面材が当たる時は、柱の脇に受け材を作って止め、`panel_corners`（`at`・`wall`・`with`・`over_the_other`・`stud`・`thickness_mm`・`status`）で返す。その納まりの壁は壁量に数えない（未評価。[docs/lanes/refbuild4.md](lanes/refbuild4.md)）。柱を越えて続く壁どうしの十字は断る。

`set_column_joints {items: [{key | at, floor, end, mark}]}` は、柱の端ごとに付けた金物の接合方法（告示1460号 表三の記号）を入れる（lane fix2）。N値で要る接合方法より低いと check_structure の N-VALUE が NG、入れていない端は未評価（入れる物の名前つき）、どこにも無ければ前と同じ未評価 1 行。直し案は「金物を (x) に上げる」（製品は記号ごとに人が選んだ物だけ）。`add_bearing_walls {walls, preview?, expected_revision?, complete_when_enough?}` は耐力壁を何枚かまとめて入れ、架構を 1 回だけ作り直して確かめる。propose_structure_fixes は壁量の計算の行から数え（架構を作り直さない、例題H で 1 秒未満）、確かめと適用で 1 回作り直す。[詳細](lanes/fix2.md)

付けた金物の画面（[docs/lanes/fix3.md](lanes/fix3.md)）：MCP は今まで通り `set_column_joints`。画面では架構の柱を選ぶとプロパティに「柱頭・柱脚の金物」が出て、同じ命令で入れる（何本でも 1 回の Undo）。`propose_structure_fixes` の N値 の `ngs` と `joint` 案に `column`（柱のオブジェクト ID）、`ngs` に `key`（端の鍵）が付いた。柱頭柱脚金物算定表・平面図は、どこかの端に金物が入っていると「付けた金物」「照合」と NG を出す（無ければ今まで通り）。

納まらない所を直す（[docs/lanes/sitefix1b.md](lanes/sitefix1b.md)）：`site_fit_fixes {fit?}` は、工程 3 の「納まらない所」を 1 つずつ、写しで試した直す案（または案が無い理由）と一緒に返す（モデルは変えない）。`apply_site_fit_fix {fit, preview?}` で 1 つ入れる（1 回の Undo）。案が無い物は人が決める。画面は工程 3 の行の「直す...」。

床下地合板の端の受け（[subfloor1](lanes/subfloor1.md)）：`support_floor_edges {frame?, edge_joists?: "beside_wall"|"on_line", preview?}` か `generate_frame` の `inputs.edge_joists`。`beside_wall`（新しく作る架構の初めの値）は、1 階の根太床で根太と平行な壁ぎわの根太を土台の室内側の面に寄せ（際根太。室内の壁は両側）、下げた床の合板の端には梁・大引の間に受け材を入れる。値の無い前の架構は、作り直しても `on_line`（壁の芯）のまま。結果の `edge_joists {edge_joists, beside_walls, ledgers}`。受けの無い端は `site_fit_fixes` の `floor_edge_loose`（`apply_site_fit_fix` で直せる）。

けらばの桁と開口の上の梁（[frameends1](lanes/frameends1.md)）：`run_beams_to_verge {frame?, verge_beams?: "through"|"split", preview?}` と `merge_opening_beams {frame?, opening_beams?: "one"|"under", preview?}`、または `generate_frame` の `inputs.verge_beams`・`inputs.opening_beams`。`through`・`one` が新しく作る架構の初めの値で、値の無い前の架構は作り直しても `split`・`under` のまま。通せない所は `verges[].split_why`、2 本になる所は `added_supports[].form`（`one`・`under`）・`holds`・`why` と部材の属性 `opening_beam`・`holds`、どちらも「要確認」の警告に出る。

`propose_structure_fixes {max_per_ng?, max_trials?, kinds?}` は、構造の NG（壁量 LAT-01・四分割法 LAT-02・check_frame の点の NG）ごとに、直し案（描いた壁の空いた区間に耐力壁、1 枚で足りない時は組、交点に架構の柱）を写しで試して、効果（壁量の前後・NG の前後・端の柱の接合方法）と一緒に返す（何も変えない。lane fix1）。`apply_structure_fixes {ids, preview?}` は選んだ案を 1 つの元に戻すで入れる（全部か無し。案の後にモデルが変わったら断る）。`add_frame_column {at, storey, preview?, expected_revision?}` は交点に架構の柱を 1 本（新しい NG が出る・下に受けが無い時は断る）。太くする案は出さない。画面は 木造 › 直し案（構造の NG）...（チェック → 効果を確かめる → 青いプレビュー →「適用」）。[詳細](lanes/fix1.md)

耐力壁をまとめて足す案（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）：`propose_structure_fixes {"plan": "walls", "kinds"?}`（読むだけ。画面の「足りるまでまとめて足す案...」と同じ答え）。許容応力度計算で超えている通りの全部に、どの通りへ・どの種類の壁を・何枚足すか（または倍率を上げるか）を 1 つの案で出す。使うのは開口の無い壁だけ。`status`＝`enough`（全部の通りが足りる）／`short`（足せる所を使ってもまだ足りない。案は `partial: true`、足りない通りは `effect.why_not`）／`none`（案なし。訳は `not_proposed`）。`plan` に通りごとの前後 `lines`・偏心率 `eccentricity`・入れる物 `walls`・上げる金物 `joints`・引抜きと基礎と接地圧 `checks`・新しく超える物 `newly_over`。`newly_over` がある時は人に伝えてから入れる。入れるのは `apply_structure_fixes {"ids": [...]}`（1 回の undo）。`add_bearing_walls` は `raise: [{id, kind, panel?}]`（前からある耐力壁に面材を足す・面材を強い種類に替える）と `raise_joints`（足りなくなる金物を同じ 1 手で上げる）も受ける。

`divide_room {points, base?, name?, at?}`：壁の無い所で室を線で分ける（レーン refbuild2）。面積・仕上は室ごと、採光・換気・排煙・内装制限は一つの室として照らす。線を消すと戻る。`list_rooms` の `lines`・`one_space_with`。

`set_opening_top {host, openings?, left?, right?}` か `{under: roof|ceiling, clearance?}`：開口の上の辺を傾ける（台形・三角、屋根なり・勾配天井なり。レーン slopewin1）。左右は開口を切った面から見て。`place_openings` の `top_left`・`top_right`・`top_under`・`top_clearance` で置くのと同時に。この形の製品の有無は言わない（未評価）。

`lower_floor {room, drop, method?, dig?, keep_ceiling?, step?, frame?, foundation?}`：1 階か 2 階の室の床を、木の床のまま一段下げる（レーン refbuild3）。床・床組・基礎の立上り・上がり框・天井高を 1 回の元に戻すで。答えの `checks` は要確認と未評価。作れない深さ・上げる床は断る。2 階の室は、下げ方 `method: beams | hung | layers`（床梁を下げる・梁の間に落とし込む・床の層を薄くする）を人が選ぶ。無ければ何も変えず `status: needs_input` と 3 つの選び（入るか・なぜ）を返す（レーン upperfloor1）。`dig: true`（床と同じだけ）か mm で、基礎の底も掘り下げる（べた基礎・布基礎。根切りの増える分、段差の断面図も。レーン refbuild6）。`restore_floor {room}` で戻す、`lowered_floors {}` で読む。段差の壁の配筋・余掘りの幅・法の勾配は、人の値だけを `generate_foundation {replace, inputs: {deep_work}}` に入れると、本数・根切りの計・埋戻し・残土が `lowered_floors` と `check_foundation` の `deep_work`、図、表に同じ数で出る（無い値は 未入力。レーン [digdetail1](lanes/digdetail1.md)）。深さの違う床下どうしの間を人が通る口は、`passages` に `{at, from: "step", width, height, sill?, reinforcement?}`（段差の壁の人通口。幅・高さ・位置は人の値で、既定は無い。入らない時は断り、入る寸法を言う）。通れるかは `check_foundation` の `step_passages` と `deep_work.ways`（レーン [stepcrawl1](lanes/stepcrawl1.md)）。架構に手で直した部材がある時は `requires_decision` で断り、`on_modified: preserve` で残して作り直す（`restore_floor` も同じ）。下げた後に室を消すと `lowered_floors` に `room_gone: true` で出て、その `room` の id で `restore_floor` できる（レーン lowerfix1）。

`layout_storey {level | base, height?, rooms: [{name, rect | points, use?, finish?, daylight?, ventilation?, at?, room?, openings?: [{side | to, kind?, at | offset?, width?, height?, sill?, fitting | sash?, no_fitting?}]}], walls?, split_at?, exterior_type?, interior_type?, core?, others?, remove?, preview?}` は、1 つの階の室を並べて渡すと、外周の外壁（外形ごとに 1 周）・2 つの室の境の内壁（1 本の線に 1 枚）・開口・室（用途・仕上げ・採光の区分）を 1 つの元に戻すで作る（lane layout1）。どの部品も create_wall・place_openings・create_room・set_room_finish… を通り、1 つでも断られたら全部戻す。同じ階に壁がある時は、立っている壁・開口・室を残して足りない物だけ作り、間取りに無い壁は `others: keep | remove`（または `remove`）が無いと断る（黙って消さない）。`preview: true` は何も変えない。読み返しは `list_rooms`。画面は ツール › 壁（間取り・角の留め）› 間取りから壁・開口・室を作る...（表と言葉の開口、青いプレビュー →「適用」）。[詳細](lanes/layout1.md)


[docs/lanes/calls1.md](lanes/calls1.md)：同じ道具を値だけ変えて何回も呼ぶ所は、一覧で 1 呼びにできる（1 つずつの形もそのまま使える）。`place_device {devices: [{kind, position, airflow?, note?, mount?, fuel?, heat?, sealed?, hood?, flow_m3h?, flow_source?}]}`（置く時に `change_device` の鍵も渡せる）・`place_fixture {fixtures: [...]}`・`set_opening_daylight {items: [{host, openings?, factor?, basis?, ventilation_m2?}]}`・`permit_checks {stages: [1, 2, …]}`。一覧は 1 つの元に戻す（1 つでも断られたら全部取り消し、「devices 2: …」のように番号を言う）。渡した物だけで、既定の値は作らない。例題H（`tools/examples/example_h.py`）は 270 呼びが 90 呼びになった。
`generate_frame {from_walls: true | {walls?, module?, column_pitch?, interior_sills?, size_beams?, grid?}, inputs?, replace?, preview?, expected_revision?, on_modified?}` は描いた壁から木造の架構を作る（M-6）。通り芯が無くてもよい。壁の芯・角・T 字・十字・壁の端・開口から、通り芯（今の通り芯の上に壁があればそれを使う。無ければ壁の芯と端をモジュールで埋める）、1 階・2 階の範囲、内部の壁の柱（角・T・十字・端・長い壁は 2 モジュール以内）、2 階の柱の下の 1 階の柱、1 階の部屋の上に立つ 2 階の外周の柱（梁に立てる `no_first_storey_columns`）、1 階の内部の壁の下の土台、開口（G-1〜G-7・窓の脇は片側 1 本）を読んで、今の `generate_frame` で作る。`inputs` に渡した物はキーごとに勝つ（`columns`・`interior_sills` は足す）。2 階の柱を受ける梁は `set_beam_timber` があれば表の断面から選び、無ければ「要確認」。結果の `from_walls` に、どの壁から何を読んだかと壁ごとの部材の数。閉じていない外周・長方形でない 2 階・3 階は理由と直し方で断る（何も変えない）。読み返しは `frame_from_walls {}`（記録・壁ごとの部材・壁が変わったか）。そのあと `add_bearing_wall` で耐力壁を入れる。画面は壁を選んで属性パネルの「壁から架構を作る」、または 木造 › 壁から架構を作る。[詳細](lanes/wallframe.md)。壁が変わって stale になると、画面はステータスバーの「⚠ 架構を壁に合わせる」と、壁・部材を選んだ属性パネルの頭で知らせ、押すと作り直す。作った時の部材の知らせ（`interior_studs.no_head[].key`、`member_notes`、`from_walls.beams`）は `member_info {id}` の `frame_notes {frame, key, bearing_wall?, notes:[{code: no_head|upper_beam|bearing_wall, status, text}]}` で読め、画面は部材を選んだ属性パネルの「この部材の知らせ」（lane gui2）。屋根に合わせた壁の桁天端は、壁の芯の所の上端で読む（`from_walls.levels.eave_top` の from は「最上階の外周の壁の上端（芯の所）の低い方」。レーン bugfix1）。

小屋組（docs/453 波 1、[docs/lanes/roofframe.md](lanes/roofframe.md)）：`generate_frame` の入力 `roof_braces`（既定 true：屋根の区域ごと（2 階の屋根・下屋）の出隅に火打梁。false で作らず知らせる）。結果に `roof_braces`（区域ごとの火打梁の数と高さ）・`rafter_hangers`（垂木掛け：キー、通り、範囲、天端、載る垂木の数、継いだ本数、断面）・`gable_walls`（妻の小屋束・間柱 @455）・`verges`（けらば）。隅木・谷木・垂木掛けは役割 `hip_rafter`・`valley_rafter`・`rafter_hanger`、符号 SG・TG・TK。小屋伏図は 2 階の屋根と下屋（`下屋伏図`）に分け、垂木は屋根面ごとに端の数本だけ描く（注に全本数）。画面は木造架構の窓の「小屋の出隅に火打梁を入れる」（lane gui2）。

床組・基礎（docs/453 波 1、[docs/lanes/floorfound.md](lanes/floorfound.md)）：`generate_frame` の入力 `bath_floors`（`"auto"` 既定：ユニットバス・浴室だけの室の床組を抜き周りに土台／`false`／`[{x:[i0,i1],y:[j0,j1]}]`）・`floor_beams`（`main_and_secondary` 既定：2 階は Y 方向の大梁と X 方向の小梁 @910。大梁は距離で置く：内側の最初の通り芯、あとは前の大梁から 1,820 以内の最後の通り芯（レーン bugfix1）／`grid` で前の格子）・`sections.floor_secondary_beam`（小梁の断面、既定 梁の幅×150）・`floor_buildup`（**`standard` 既定**（レーン ownerans1、オーナーの答え 2026-12-16）：土台天端の上に床の積み上げ（根太工法は根太＋下地合板 12＋仕上げ 12、根太レスは架構の合板＋仕上げ 12）を積み、1FL はその上。層は `first_floor_board`・`finish_thickness` の入力 → `floor_type`（登録した床の種類の名前。床組より上の層）→ 標準の順。`levels.first_fl` で 1FL を与えると 1FL はそのまま、基礎天端がその下に合わせて決まる（地上 30 cm 未満は知らせる：告示1347号 第一 第3項三号）。作り直しはレベルを動かさず、入らない分を `shortfall_mm` で知らせる／`as_given`：入力のまま）。結果 `floor_buildup` に `source`・`levels`・`wanted_mm`・`shortfall_mm`・`foundation_rise_mm`・`notes`。結果に `entrance_cuts`（土間に面した戸の下で切った土台）・`bath_floors`・`floor_beams`・`floor_buildup`。`generate_foundation` の入力 `passages_auto`（既定 true：床下の区画が全部つながるまで内部の立上りに人通口を足す。足した物は入力でなく計画の記録 `auto_passages`（結果にも `auto_passages`）で、`inputs.passages` は手で入れた物だけ（20 個まで。前の版のファイルの `auto: true` の行は読む時に入力から外す。レーン bugfix1）、**補強は手で入れた人通口の補強と同じ、無ければ既定（横筋 D13 両側 550・斜め筋 D10 定着 400、慣行の目安。告示1347号に人通口の値は無し）で `reinforcement_from` に given / default**（レーン ownerans1）。false で足さない）、結果に `underfloor_passages`・`entrances`（玄関で下げた立上り。土台は戸の幅を `entrance_gap_after`／`entrance_gap_before` に持ち、基礎はそれで戸ごとに下げる：レーン bugfix1）。画面は木造架構の窓の「浴室の床組」「2 階の床梁」「小梁の断面」、基礎の窓の「床下の区画が全部つながるまで、内部の立上りに人通口を自動で足す」（lane gui2。`floor_buildup` は lane ownerans1）。床の積み上げの画面は、木造架構の窓の「床の積み上げ」（標準／入力のまま／床の種類の層）と「1階の根太の上の床下地」の「床の積み上げに従う」（lane ownerans1）。

部材符号の頭の字（レーン ownerans1、オーナーの答え 2026-12-16「慣習的なわかりやすいものを」）：構造図で共通の字は意味どおり **C 管柱・TC 通し柱・G 梁（床梁・小屋梁・登り梁）・B 小梁（2 階床の小梁、名称「床小梁」）**、木造だけの材はローマ字の頭 2 字（DD 土台・OB 大引・YT 床束・DS 胴差・KG 桁・KT 小屋束・MY 母屋・MN 棟木・SG 隅木・TG 谷木・TK 垂木掛け・HU 火打梁・MG まぐさ・MD 窓台・PN 面材・DT 受け材）、小さい材は 1 字（J 根太・R 垂木・S 間柱・D 筋かい・P 床下地合板・K 転び止め）。`roles.json` の `mark_prefix`（小梁は `secondary_mark_prefix`）と `take_off` の符号は同じ。図の「部材符号の頭の字」は 1 字に複数の名称を並べる（G：床梁・小屋梁・登り梁）。

架構の既定（レーン ownerans1、オーナーの答え 2026-12-16 の問い 5〜8）：隅木・谷木は **105×150**（慣行の目安。`sections.hip_rafter`・`valley_rafter`、1 本ずつは `set_frame_member_sections`・右クリックの「架構の部材の断面」。1 本ずつの断面でも上端は屋根の線）。**剛床（根太レス）の床は出隅の火打梁を作らない**（根太の床は作る。結果 `floor_braces`、告示691号 二の同等以上は要確認）。**登り梁の屋根のけらば**（出 100 mm 以上、上の端が棟木に載る所）は出し桁＋けらばの登り梁で受ける（結果 `verges` の `status: made`、参考図面に無し・慣行）。**ユニットバスの無い「洗面・浴室」の室**は、外壁に面する長さがいちばん長い隅に浴室 1 坪を取り、床組を抜いて周りに土台（`bath_floors` の `rule: shared_room_corner`）。

矩計図（レーン ownerans1、「慣習に則って」）：いつも 1:30。表と一緒に紙に入らない時は、表（各部の構成・仕上げ）を次の紙に回す（前は 1:50 に落としていた）。

柱と通り（docs/453 波 2、[docs/lanes/posts.md](lanes/posts.md)）：`generate_frame` の入力 `through_columns` に `key`（**既定**。2 階の隅と、1 階の隅が 2 階の外周に来る所。オーナー 2026-12-16 決定で docs/406 A1-16 の「外周を全部」を置き換え。`perimeter` は前の既定）、`overhang_members: auto|off`（バルコニーの跳ね出し梁・鼻先の梁、出窓の持ち出し材）。結果に `upper_columns_on_beams`（下に 1 階の柱が無い 2 階の柱と受け梁）・`overhang_members`。`check_frame` に BRC-03（2 階の筋かいの下の 1 階の耐力壁・梁。そろえば合格、無ければ要確認）。図は 2 階床伏図・軸組図の「上階柱」「受け梁」、軸組図の通し柱の線、床伏図の跳ね出し梁・持ち出し材の字。2 階の窓柱・戸の柱（D-1）には上階柱・受け梁の印を付けない（梁の荷重の照合は数える）。バルコニーは、幅の中で 2 階の外周の外へ出ている通りの壁の物と読む。跳ね出し梁に延ばす小梁は大梁の断面になる。BRC-03 は筋かいの階を架構のレベルで決める（レーン bugfix1）。

架構の既定の版（[docs/lanes/bugfix1.md](lanes/bugfix1.md)）：`generate_frame` の結果に `defaults_changed`（前の版の架構の作り直しで、新しい既定を使った項目・前の並びに戻す入力 `restore_inputs`・文）。架構の記録に `defaults_version`。`generate_foundation` も同じ（`passages_auto`）。

モデルのレベルに乗る架構（[docs/lanes/persona1a.md](lanes/persona1a.md)）：`generate_frame` で新しく作る時、モデルに「1FL」（と「GL」「2FL」）のレベルがあり、土台と床がその下・GL の上に入るなら、架構はそれに乗る（`levels` を渡したのと同じ。結果の `levels_from_model`）。入らない時は架構の 1FL を作り、警告。`fit_walls_to_roof` は `walls` を省くと、屋根の外周の線から 300 mm 以内の壁（外壁・妻壁）だけを合わせる。内壁は `walls` で渡す。画面は 木造 › 木造架構を作成・作り直し... の窓の初期値がモデルから（通り芯・マス数・階数・桁天端）。窓から作る・作り直す架構は開口のある壁を見る。

## 図面一式と点検

図面の点検（[docs/lanes/drawcheck.md](lanes/drawcheck.md)）：`check_drawing_set` の指摘に `severity`（error / warning）、新しい種類には `basis`（根拠）。字の重なりのほか、構造の図の記号と凡例（`mark_not_in_legend`・`legend_sample_differs`・`legend_sample_unused`）、構造の図に要る物（`structure_missing`：基礎・土台伏図の柱とアンカー M12 ○・M16 △、2 階床伏図の下の階の柱と梁せい、小屋伏図の流れと勾配、矩計図の地盤面と基礎天端）、施行規則 第1条の3 の明示事項（`statement_missing`：住宅用防災機器、階段・手すり・蹴上げ踏面、令22条の床高・防湿・換気孔・ねずみよけ、断面図の地盤面・各階の高さ・天井高・軒の出。どの紙にあってもよい＝第6項）、紙と枠（`drawing_off_paper`・`drawing_off_frame`）、縮尺（`scale_mismatch`：立面図・各階平面図は error）、字の高さ（`small_text`：2.5 mm）。全体の数は `errors`・`warnings`。`content: false` で字の点検だけ。建物が法に合うかは言わない。`height_mismatch` は、1 枚に同じ名前のレベルが 2 つの高さの時は、その原因を文で言う（[persona1a](lanes/persona1a.md)）。`model` の指摘に `room_without_floor`・`wall_inputs_differ`・`mark_over_products`（[persona3a](lanes/persona3a.md)）。

図面と表の食い違い（[docs/lanes/tablefix.md](lanes/tablefix.md)）：`check_drawing_set` に `pipe_material_differs`（warning：構造の仕様の給排水管と `set_pipe_materials` の行の材料が違う。`mep_review` の同じ行も要確認）。`set_site_ordinance` の `cliff` に `place`（がけの位置を言葉で。1 行 60 字まで。配置図と断面図の注に出る。空で消す）。`area_table` の `ground` は、地盤面算出表の地盤面を基準点のモデル高さ付きで出せる時はその値（無ければレベル「GL」）。

構造計算書（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）：`structural_report`（引数なし。施行規則 第1条の3 表三（四）項の図書を章にして、章ごとの状態〔計算済み／一部だけ計算／未計算〕・足りない物・検定比のまとめを返す。`kind` が `reference` の答えは仕様規定の確かめで、状態に数えない）。1 冊の PDF（A4 縦、P-01…）は `render_drawing_set {"purpose": "structure"}`、頁ごとの DXF・JWW は `export_drawing_set {"purpose": "structure"}`。`set_drawing_choices` の `drawing_set_purpose` には入れない（プロジェクトの図面一式の選びとは別の本）。参考値で、適合の判定ではない。

構造計算の図（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）：`structural_figures {kind?: "ratio_plan"|"ratio_frame"|"stress_frame"|"reaction", brief?}`（読むだけ。計算書の断面検定比図・応力図・基礎反力図に書く、部材ごとの検定比・状態・紙の字。応力図は `load` が「鉛直」と「地震 X」「地震 Y」「暴風 X」「暴風 Y」（`id` は `stress_frame/quake/X/<通り>`、荷重と直交する通りは `stress_frame/quake/X/out/<通り>`）で、出ていない力は「？」。数は `member_results` と章の答えのままで、計算し直さない）。絵は `render_drawing_set {"purpose": "structure_figures"}`、DXF・JWW は `export_drawing_set`。`foundation_pressure` の `regions` に `outline`（区画の線、mm）、`wind_load` の `roof` に `where`（面の範囲、軒の出を含む）が付いた。

構造計算の一覧（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）：`structural_checks`（引数なし・読むだけ。全部の章の検定比の一番大きい物 `worst`・超える所 `over`・未評価の数・足りない入力 `missing` を 1 つの答えに。`rows` は画面の表と同じ。`agreement` は、同じ力・積雪・材料が章ごとに同じ値かの照合で、`different` が有れば全体は within にならない（[struct1](lanes/structurecalc.md)））。章の命令（`check_wall_lines`・`floor_diaphragm`・`column_joint_checks`・`sill_checks`・`column_post_checks`・`member_checks`・`beam_detail_checks`・`foundation_pressure`・`foundation_beam_checks`）は前の章の答えを受けて計算し、`links` に「受けた物・計算の値の数 `worked`・人の入力の数 `given`・無い数 `none`・わけ `why`」を返す。人の入力が先

部材ごとの検定（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）：`member_results {group?: "beam"|"column"|"wall"|"foundation", id?, status?, brief?}`（読むだけ。画面の「部材の検定を 3D で見る（梁・柱・壁・基礎）」、前の名前「梁の検定を 3D で見る」と同じ答え。部材ごとに `status`＝`over`／`within`／`not_evaluated`、`ratio`、`says`、`findings`、`missing`。「以内」が見ていない章は `not_included` に出るので、人に伝える。部材が 1 つも無い時は `missing` に訳。足りない入力は `needs` に、待っている部材の多い順）。`not_evaluated` は、比が小さくても「以内」と言わない。超える部材は `propose_structure_fixes {"member": id, "group"?}` で案を出し（梁は柱・せい、柱は断面・金物、耐力壁は既にある耐力壁の案、基礎は案が無く `not_proposed` に理由と章）、`apply_structure_fixes {"ids": [...]}` で入れる（1 回の undo）。架構を作り直すと部材の id は変わるので、もう一度 `member_results` を読む。

許容応力度計算の道順（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）：`structural_steps {brief?}`（読むだけ。画面の「入れる順」と同じ答え。梁・柱・壁・基礎が待っている入力を、同じ物は 1 つにまとめ、入れる順に並べる。`next` が次に入れる段、段ごとに `title`・`how`・`state`〔todo／done／quiet：今は聞かれていないが、前が入ると聞かれる事がある〕・入れる `commands`・待つ部材の数 `waiting`・`asks`。`kind` が `input` の段だけが入力で、`model` は形を直す所、`beyond` はまだ計算しない所、`follows` は前の入力から自動で出る値）。耐力壁か基礎がモデルに無い時は、値より先に `bearing_walls`・`foundation_shape` の段が出る。入れた値が前の章の計算より危ない側の時は `differs`（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）。`propose_structure_fixes` に `section`（例 `TIMBER-120x300`。`member` の梁か柱にその断面を写しで試す。足りるようにならなくても `effect.mends: false` と `why_not` を付けて数字を返す）。案の `effect.changes` と `apply_structure_fixes` の答えの `effects` に、変わった部材だけの前と後（`counts`・`members[].ratio_before／ratio_after・status_before／status_after`）。流れは、`structural_steps` → `next.commands` で入れる → くり返す → `member_results {status: "over"}` → `propose_structure_fixes {member}` → `apply_structure_fixes` → `effects` を見て、採らないなら `undo` 1 つで足りる案が無い時は、いちばん近づく案が 1 つだけ `partial: true`（`effect.mends: false`、`why_not` に残る不足と、新しく足りなくなる部材）で出る。入れてから、もう一度 `propose_structure_fixes` をかけると次の 1 つが出る（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）。

実施図（[docs/lanes/ceiling1.md](lanes/ceiling1.md)）：`export_drawing_set`・`render_drawing_set`・`check_drawing_set`・`set_drawing_choices` の `purpose` に `construction`（工事に使う図面の一式。階ごとの天井伏図が加わり、申請だけに要る紙を外して、図番を意匠 A-・構造 S-・設備 M- で振る。`permit_intake_review`・`intake_sheets` は申請の一式だけ）。`place_device` の `ceiling_hatch`（天井点検口。`note` に寸法「450×450」、無ければ図面は「寸法 未入力」）。

実施図の展開図と特記仕様書の入力（[docs/lanes/interior1.md](lanes/interior1.md)）：`purpose` が `construction` の一式には、`set_detail_drawings` の `elevation_rooms` が空でも全部の室の展開図が入る（室を選んであればその室だけ。1/50 で 1 枚に何室も）。`spec_inputs`（読む：`items`・`rows`・`missing`＝特記仕様書でまだ「未入力」の行と、それを入れる窓・命令）と `set_spec_inputs`（`items` {key: 言葉}・`rows` [{work, item, words}] は全体の置き換え）。ほかに置き場所のある行は、その命令の名前を付けて断る。基礎の下は `ground_base`（地業）・`ground_blinding`（捨てコンクリート）・`ground_damp`（防湿シート）。空は「未入力」、前の 2 つは「厚 60」のように厚さがあれば実施図の基礎の断面にも描く（[docs/lanes/refcompare3.md](lanes/refcompare3.md)）。

仕上材の製品（[docs/lanes/finishspec1.md](lanes/finishspec1.md)、実施図の「仕上材の一覧」）：`finish_materials`（読む：家で使っている材 `materials`・使われなくなった `unused`・材ごとの `missing`＝その材に要る欄だけ。クロスの大きさ、畳・タイル・塩ビの塗装は聞かない。名前の「厚 12」「H60」は読む）と `set_finish_materials {materials: [{material または symbol, maker, product, color, size, coat, note}]}`。何十件でも 1 回・1 undo。送らない欄は残り、"" は消す。同じ材は 1 度入れれば全部の図に出る。`only`（記号）はその所だけ別の製品、`together: true` で戻す。`from` は仕上げの名前を変えた時の移し替え、`remove: true` は消す。**人が言っていないメーカー・品番・色を書かない**（空は「未入力」）。

特記仕様書の決まった項目：`spec_inputs` の `clauses`（項目ごとの文と欄）を読み、`set_spec_inputs {clauses: {erection_plumb: {count: "…", tilt: "…"}, warranty_contract: true, …}}` で選ぶ（`false` で外す）。空いた欄は「未入力」のまま図に出る。梁の孔の決まり：`beam_holes`・`set_beam_holes {size, height, ends, spacing, forbidden, strengthening, source}`。値は構造を決めた人の物だけで、`source`（出所）が要る。どちらも「ふつうの値」を提案しない。

標準の仕様で未入力を埋める（[docs/lanes/stdspec1.md](lanes/stdspec1.md)）：`standard_specs`（読むだけ。`purpose`：`construction` 既定／`submit`。`open`＝図に「未入力」と出ている物を図面の種類ごとに：`state` が `standard` 候補 1 つ／`choose` 候補 2 つ以上／`person` 人が決める（`why` に理由、`window`・`command` に入れる所）、`choices` に行の id・値・出所・条や頁・位置づけ。`extras`＝入れた時だけ図に出る欄、`standards_in`＝今 標準で入っている値）と `apply_standard_specs`（`items` [{row, field}] か `all`: true＝候補が 1 つの物だけ全部。元に戻す 1 回。もう値のある欄と法令の最低の行は断る。答えは `applied`・`left`・`left_counts`。`left`: false で残りを数えない＝速い）。人に見せて選んでもらってから入れる。
部位の納まり・人通口の補強・掘り下げた所の余掘りにも入る（[docs/lanes/stdspec2.md](lanes/stdspec2.md)）：部位は `detail.<部位>.<項目>#<id>`。`items` に `id` を付けるとその部位だけ、付けなければ空いている同じ部位の全部。`detail_inputs` の各項目の `standards` が候補。`confirm` の付いた行はモデルから分からない条件（フックの角度、根太の間隔、土の種類など）なので、`all` では入らない。人に確かめて選ぶ。

継手・仕口の形と寸法（[docs/lanes/stdspec3.md](lanes/stdspec3.md)）：`wood_joints`（読むだけ。柱・束のほぞ、土台の継手、梁・桁の継手、梁の端、通し柱の仕口の `fields` と、空の欄に入る標準の行 `standards`、種類をどこから読んだか `kind.from`、食い違い `kind.conflict`）、`set_wood_joints`（`values` {項目: 値、null で消す}、`sources` {所: 根拠}。人の値には根拠が要る）。部材ごとの継手の選びと緊結は `set_frame_joints` のまま。基礎の標準の印は入れた所だけに付き、`standards_in` の `places`・`of` で「何か所のうち何か所」が分かる。入れた時の条件が変わった値は `standard_specs` の `again` に出る（`where` に何か所のうち何か所と位置）。`apply_standard_specs` の `items` に `replace: true` を付けると、その場所だけを入れ直す。ほかの場所と人の値は変えない。継手を 1 か所ずつ変える時（[docs/lanes/jointsize1.md](lanes/jointsize1.md)）：`wood_joint_places`（読むだけ。印ごとの場所・断面・形・寸法・根拠・足りない寸法）と `set_wood_joint_places`（`ids` は継手の印か部材、`values` か `standards`、`source`。`building: true` で建物の値に戻す）。

提出用・保存用（[docs/lanes/submitset.md](lanes/submitset.md)）：`export_drawing_set`・`render_drawing_set`・`check_drawing_set` の `purpose`（`all` 既定／`submit` 提出用：特定木造建築物の伏図・軸組図、新3号の添付を要しない図書を外して図番を振り直す／`keep` 保存用：全部、図面リストに「区分」）。`set_project_outline` の `structural_method`（`specification` 仕様規定／`calculation` 構造計算。木造で仕様規定なら特定木造建築物）。`set_structural_specs` の `beam_notch`（令44条）・`brace_notch`（令45条4項）・`floor_bracing`（令46条3項）は、仕様表の「部材（伏図・軸組図の事項）」の行に出る。

出さない控え（[oneanswer1](lanes/oneanswer1.md)）：`purpose: submit` で書き出すと、一式とは別のファイルに「アプリが照らしていない物の一覧」が付く（図で消した断り書き・一式から外れた図書・未評価の点検。確かめた印の欄つき）。答えの `control_sheet {files, rows, text}`。`sheets` には入らない。

省エネの設計内容説明書（[docs/lanes/energydoc.md](lanes/energydoc.md)・[docs/lanes/energyext.md](lanes/energyext.md)）：`sheet_note_tables` に `energy_design_statement`（設計内容説明書（省エネ基準・仕様基準）。建築基準法施行規則 第1条の3 表二（八十五の二）。国交省 仕様表作成ツールの C 仕様表の並び：基本情報・断熱仕様 7 部位・窓・ドア・設備 5 種・判定。入力の無い欄は未入力。適用ルートが仕様基準の時だけ行がある。「記入日」の行は、図面の日付が無いので未入力）。図面一式の紙の並びでは、チェックリストの後に「設計内容説明書（省エネ基準・仕様基準）」（提出用）。`list_equipment`・機器表の位置・制御方法の列は、適用ルートによらず出る（規則 表二（八十五の二）も求める）。`set_insulation` の `exposure`（`outside_air` 外気に接する部分／`other` その他の部分／""。床と基礎の立上りだけ）は、`material` なしで区別だけ変えられる。

申請図の段階（`permit_checks`）：段階 2 の「階（レベル）」の文はレベルの数と階として数える数を言い、同じ階のレベルが 2 つ以上なら要確認（[persona1a](lanes/persona1a.md)）。段階 4 など居室の採光・換気の行は未評価のまま、モデルから求めた係数・引違いの片側分での参考の面積と見込みを文に足す（[persona1b](lanes/persona1b.md)）。段階 7 に「柱の小径 13.5 cm（令第43条第2項）」（地階を除く階数が 3 以上の時）と「柱の欠き取り（令第43条第4項）」（柱がある時。未評価／入力済み）（[wallrates](lanes/wallrates.md)）。
構造の確かめ方（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）：`structural_route` は、階数・高さ・延べ面積・用途から法第20条第1項の号と要る確かめ方（対象／対象外／要確認／未評価）を条文と一緒に返し、計算で外せる仕様規定・残る仕様規定の一覧に今の点検の答えを付ける（読むだけ。適合の判定ではない）。外す条件の答えは `set_structural_route {calc, stress, column, …}`（構造設計者の計算から写す。null で消す。1 回の元に戻す）。画面は 木造 › 構造の確かめ方。

排煙上の無窓居室（[docs/lanes/smoke2.md](lanes/smoke2.md)）：`smoke_windowless_rooms` は居室ごとに、令和7年国交告第992号の帯（天井高 2.6 m 以下は天井から下方 80 cm 以内、超えると床から 1.8 m 以上）の中の開放できる部分を床面積の 1/50 と比べ、`state`（無窓／無窓でない／未判定）と理由、開口ごとの `in_band_mm`・`ratio`・`how`・足りない `input`、無窓（又は未判定）の室の `smoke_equipment`（令126条の2 と告示1436号 第三号イ：設計者の決め `set_room_smoke` がある時だけ「要しない」。条件がモデルで見えても決めが無ければ「未入力」）、`interior_restricted`（令128条の3の2）、`not_done`（SketchBRep が照らさない物）を返す。`set_opening_smoke`（`ratio` 0〜1 と `basis` 必須。すべり出し窓のメーカーの角度など）、`set_room_smoke`（`exemption`：notice1436_3i／equipment／other／、`source` 必須）。工程 4 に「排煙上の無窓居室」「排煙設備」「無窓居室の内装の制限」の行、採光・換気計算表に「排煙に有効な面積」の列。`list_openings` の開口に `smoke` {ratio, basis}。

図面どうしの食い違い（[docs/lanes/energyfix.md](lanes/energyfix.md)）：`check_drawing_set` の `model` に warning で `equipment_differs`（機器表と平面図の機器の台数・位置）、`insulation_over_layer`（入る層より厚い充填断熱）、`smoke_handling_missing`（排煙上の無窓居室の扱いが未入力）。どれも `text` と `ids`。`set_equipment` の結果に `differs`、`set_insulation` の結果に `warning`（有る時だけ）。`smoke_windowless_rooms` の室に `handling`（扱いと出どころ、又は「未入力」）と `handling_given`。**除外を AI が選ばない**：設計者に聞いてから `set_room_smoke`。

納まらない物（[docs/lanes/sitefix1.md](lanes/sitefix1.md)）：`check_drawing_set` の `model` に warning で `column_in_passage`（人通口の上の柱）、`bolt_beside_passage`（人通口の縁から 50 mm 未満のアンカーボルト。描くための目安で、法令の値ではない）、`floor_over_level`（床の仕上げ＋下地が、FL と大引・土台天端の間より厚い）、`door_off_earth_floor`（外の戸の下端が土間の高さと違う）、`sill_across_entrance`（その戸の下を土台が通る）、`kitchen_on_earth_floor`（土間の上の台所の器具）、`underfloor_unreached`（床下点検口が無く、点検口のある床下へ行ける人通口も無い区画。[sitefix3](lanes/sitefix3.md)）、`underfloor_no_hatch`（床下点検口が 1 つも無い）。どれも `text`（直し方まで）と `ids`、`at`。実施図（`purpose` construction）には同じ事が「要確認（このままでは納まりません）」の注で出る。申請の図面には出ない。

架構の部材どうし（[docs/lanes/framefix3.md](lanes/framefix3.md)）：同じ所に `column_through_beam`（柱の下端が、切れ目なく通る梁の上端より下。貫く寸法 mm）と `header_off_beam`（受け梁と、上を渡る梁が 1〜80 mm 離れる・重なる。その梁を直に受ける柱がある所は除く）。どちらも `generate_frame` で作り直すと直る事が多い。実施図の伏図の注にも出る。

引出線・換気の外の口（[docs/lanes/drawpolish1.md](lanes/drawpolish1.md)）：`check_drawing_set` に warning で `leader_off_target`（引出線の先から紙の上で 1.0 mm 以内に、描いた線・記号が無い。描き方の目安で、法令の値ではない）。`place_device`・`change_device` に `outside_guard`（換気の給気口・排気口の外の口の、雨水・ねずみ・虫・ほこりを防ぐ設備。文字。空の文字で消す）、読み返しは `list_devices`。入力が無ければ機器表に「未入力」。

建具の符号とバルコニー（[docs/lanes/persona3a.md](lanes/persona3a.md)）：`fix_opening_marks` は今の建具の符号を固定する（`release: true` で外す）。後で足した同じ物は同じ符号、新しい物は後ろの番号。読み返しは `opening_schedule`（行に `fixed`・`products`＝品番の違い）。`create_balcony`／`change_balcony` に `waterproof`・`drain`（文字）、読み返しは `balcony_info`。

## 給排水衛生・電気設備

[docs/lanes/mep1.md](lanes/mep1.md)：`place_device` の種類に `service_point`（受電点）・`power_meter`（電力量計）・`distribution_board`（分電盤）・`water_meter`（水道メーター）・`stop_valve`（止水弁）・`outdoor_tap`（屋外水栓）・`drain_stack`（排水立て管）・`vent_pipe`（通気管）・`trap`（器具の外の排水トラップ）・`cleanout`（掃除口）・`gas_meter`・`gas_cock` を足した。`change_device`・`delete` は今まで通り、`list_devices` に `system`。
書く命令の読み返しは、どれも `plumbing_info`：`set_pipe_materials {rows: [{system, material（必須）, place, diameter, measure, source}]}`（全体を置き換え。1 回の Undo）、`set_plumbing_spec {items: {キー: 字}}`（渡したキーだけ変わる。"" で消す）、`set_electrical_service {supply, service, note, source}`（全体を置き換え）、`set_fixture_plumbing {id（器具）, drain_to（auto／basin:N／立て管の id）, hot（auto／yes／no）}`。
器具の立ち上げの位置と品番（実施図だけ）：`set_fixture_plumbing` に `tap {side_mm, back_mm, height_mm}`・`drain {side_mm, back_mm}`・`position_source`（side は器具に向かって右が＋・器具の芯から、back は背から、height は床から。null で消す。分からない値は渡さない＝未入力）、読み返しは `plumbing_info` の fixtures。`change_fixture` に `part_number`（品番）・`accessories`（付属品・色）、読み返しは `list_fixtures`。実施図の「衛生器具表」と給排水衛生・電気設備図に出る。
追焚きの口と、配管が構造に当たる所（[docs/lanes/detailrest3.md](lanes/detailrest3.md)）：ユニットバスは `set_fixture_plumbing` の `reheat_outlet {side_mm, back_mm, height_mm}` も入る（ほかの器具は断る）。位置を入れると `propose_pipe_routes` に追焚き管（`system: "reheat"`、往き・戻りを 1 本の線で）の案が出る。`list_pipe_runs` の `clashes` に、配管が基礎の立上り・柱・横架材・耐力壁に当たる所（番号・管・相手・位置・高さ・決める事）。`mep_review` にも 1 行出る。**道は自動では変えない。通してよいかも決めない**（構造の設計者が決める）。直す時は `set_pipe_run` の `points`。
`plumbing_info`（読む）は materials・spec・spec_items（表一の言葉・値・マニュアルの例）・electrical・fixtures（行き先・給湯・追焚き）・basins・system（supply／drain／electrical の木、end＝末端の連結先、notes＝足りない物）・point_kinds・pipe_systems。`mep_review`（読む）は表一とチェックリスト 11-1〜11-5 の行ごとに状態・詳細。

## 照明・スイッチ・コンセント・エアコン（電灯・コンセント図）

[docs/lanes/light1.md](lanes/light1.md)：`place_device` の種類に `ceiling_light`・`downlight`・`wall_light`・`switch`・`switch_3way`・`outlet`・`data_outlet`（LAN）・`tv_outlet`・`ac_indoor`・`ac_outdoor`。`position` は壁の近く・室の中の点でよく（z はその階の高さならどこでも）、種類に合う壁の面か天井に付く（答えの `placed_as`）。`height`（床から）・`count`（口数・連数）・`earth`・`weatherproof`・`product`・`note`。`front` か `snap: false` を渡すと、渡した位置のまま。`devices` で一覧を 1 呼び。`change_device` も同じキー。
`place_device_row {kind, from, to, count, height?, ports?}`：並べて置く。`room_device_proposal {room}`（読むだけ）：室の種類と広さからの案。数・高さはどれも「目安」とその出どころ（`basis`）付き。人に見せてから `apply_room_devices {room, rows?: [{key, on, height, count, position}]}`（`rooms` で何室でも 1 呼び）で置く。`room` は id か名前（同じ名前があれば「2FL トイレ」）。
家の全部を 1 回で（[docs/lanes/refcompare4.md](lanes/refcompare4.md)）：`house_device_proposal`（読むだけ）で室ごとの案、`apply_room_devices {all: true}` で置く。案から置いた物には「案」の印（`list_devices` の `proposed`）が付き、図と器具表に【案】（案）と出る。人が見て「よい」と言った物だけ `confirm_devices {ids | rooms | all: true}` か `change_device {id, confirmed: true}` で印を外す。`apply_room_devices` の `confirmed: true` は、人がその行を見て決めた時だけ。
`set_light_switches {lights, switches}`（`items` で一覧）：どのスイッチでどの照明を点けるか。図では同じ字（イ・ロ・ハ…）。どれも読み返しは `list_devices`（`height`・`count`・`guide`＝目安のまま・`switches`・`letters`）。1 呼びが 1 回の Undo。
分電盤の回路（[docs/lanes/refcompare5.md](lanes/refcompare5.md)、実施図）：`list_circuits`（読むだけ）、`set_circuits {circuits: [{name, use, voltage, breaker, note, add: [器具の id], remove}], main, spare, off}`、`circuit_proposal`（読むだけ）→ `apply_circuit_proposal`（案の印付き）→ 人が見てから `confirm_circuits {names | all: true}`。電圧・ブレーカー・主幹は人が言った値だけで、空は「未入力」。1 個ずつは `change_device {id, circuit, use}`（用途：冷蔵庫・エアコン専用 など）。種類に `intercom_main`・`intercom_door`・`heater_remote` を足した。

建具の材質・金物（[docs/lanes/refcompare5.md](lanes/refcompare5.md)、実施図）：`set_joinery_spec {marks: ["AW1"], openings: [id], material, finish, hardware, screen: "yes"|"no", note, handle_height, clear_width, lock}`（後の 3 つは [fitout1](lanes/fitout1.md)：引手の高さ・有効幅は mm の整数、錠は言葉）。符号の開口ぜんぶを 1 回で（渡したキーだけ変わり、`""` で消える。Undo 1 回）。製品からは決めない。読むのは `opening_schedule`・`list_openings` の `joinery`。建具表（姿図と一緒の格子）に出て、無い項目は「着工前に確かめる事」に残る。画面は 表（建具表）の「材質・金物…」。

ますの深さと管底（[docs/lanes/refcompare5.md](lanes/refcompare5.md)、実施図の外構図だけ）：`set_site_drainage` の `points` に `size`（言葉）・`depth_mm`（地盤面から）・`invert_mm`（管底、図面の ±0 から。下は −）・`cover`（ふた）。管の両端のますに管底があると勾配を出し、入力した `slope` と 10 mm を超えて違う時・下流が低くない時は「要確認」（設計の判定ではない）。

室の一部の土間の仕上げ：`make_earth_floor {room, finish}` だけなら言葉だけを変える（架構・基礎は作り直さない）。実施図の仕上げ表に「○○の土間」の行が出る。室ぜんぶの土間は `set_room_finish` の `floor`。特記仕様書の `set_spec_inputs` の項目に `approval`・`submittals`・`inspections`・`separate_works`・`waterproof`・`tile` を足した（空なら行は出ない）。
`set_drawing_choices {electrical_plans: "on"}`：電灯・コンセント図（階ごと）と器具表を図面一式の「全部」の最後に入れる（初めは off。提出用・保存用には入らない）。

## 換気・空調（換気・空調図）

実施図だけの図（階ごと）と「換気・空調 機器表」。`change_device`（`place_device` も）の `product`（品番）・`duct`（ダクトや穴の径、例 `100φ`）・`flow_m3h` を給気口・換気扇・レンジフードに。`set_pipe_run` の `system` に `duct`（ダクト）・`refrigerant`（冷媒管。室内機から室外機まで引くと、その組が図に出る）。入れていない値は「未入力」と出る。

基礎を貫くスリーブ（[docs/lanes/elevparts1.md](lanes/elevparts1.md)、実施図）：`set_pipe_run` の `sleeve`（スリーブの径、例 `150φ`）・`sleeve_bars`（まわりの補強筋、例 `斜め 4-D13`）。`list_pipe_runs` の `foundation.sleeves` に、配管の線と基礎のコンクリートが交わる所（番号・通り芯からの位置・GL と基礎天端からの高さ・近い物）が出る。`foundation.in_concrete` は、コンクリートの中で終わる線と、中を通って行く線。`check_drawing_set` の `sleeve_near`・`pipe_in_foundation` にも出る。近さはこのアプリの目安で、法令の値ではない。

配管と器具（[docs/lanes/detailrest2.md](lanes/detailrest2.md)）：器具や設備の点を `move`・`rotate`・`change_fixture`・`change_device`・グループごとの移動などで動かすと、つないだ配管（`list_pipe_runs` の `from`／`to`）の端が同じ 1 回の Undo で付いて行く。人がほかで止めた端は残る。`copy_array` などで配管も一緒に写すと、写しどうしがつながる。`delete` で器具を消すと、残った配管の本数を `notes` に出し、その端の `from`／`to` は空になる。

## 画面の操作（人と AI が同じ画面）

レーンで足した画面の操作（docs/90 の B-09）。括弧の英字は `ui_list`・`ui_set`・`ui_click` で使う部品の名前。

- 選択の道具：平面で室の中をクリックで室。開口を押してドラッグで壁に沿って動かす。選んだ開口の両端のつまみで幅（反対の端はそのまま）。離した直後の数値で距離・幅を直す（[gui3](lanes/gui3.md)）。開口・開口の端のドラッグは、通り芯・柱の面・ほかの開口の端（同じ壁と平行な壁）・455 mm のモジュールに吸い付き、吸い付いた所に印と名前。ドラッグ中に Shift で切る（[guifix4](lanes/guifix4.md)）。
- 吸着：通り芯の交点の近く（許容の半分以内）にある別の点より、交点が先（[persona1b](lanes/persona1b.md)）。
- 開口の道具：通り芯（中心・端・収まる間の中央）に吸い付く。通り芯の間隔が開口より狭い時は注意にせず、最初の 8 秒だけ説明（persona1b）。
- 壁の道具：上端はすぐ上の階のレベル（…FL。無ければ次のレベル）まで、そのレベルに付く。壁の設定の「上端をすぐ上のレベルに付ける」（guifix4）。
- スラブの道具：下に階段があれば、その上に開口をあける（`open_floor_for_stair` と同じ。1 回の元に戻す）（guifix4）。
- 屋根の道具：下の壁の上端を屋根の下面に合わせる（`fit_walls_to_roof` と同じ。1 回の元に戻す）。屋根の設定の「下の壁の上端を屋根に合わせる」（guifix4）。
- 室の道具：既にある室をクリックで室名の付け替え（gui3）。画面の上で IME の日本語を室名に入れられる（guifix4）。室を置いた直後・付け替えの間は英字も室名に入り、Enter・Esc の後は近道キー（persona1b）。
- 右の列：属性・タグ・マテリアルは 1 列のタブ。属性のツリーは畳める・分割線で高さを変える（gui3）。
- 属性パネル：頭に選んだ物（`attributesHeading`。persona1b）。壁を何枚か選ぶと、下端・上端のレベルをまとめて付ける。柱・梁・壁の「通り芯」の行と「通り芯に付ける／外す」（gui3）。
- 壁の属性の開口：「通り芯から中心まで」（`openingGridLine1`・`openingGridDistance1`、番号は開口の番号）。開口の幅・高さの欄は `openingWidth1`・`openingHeight1`（persona1b）。
- 片流れの屋根の属性「流れの向き」（`roofFall`）：AI の `change_roof` の `fall` と同じ値（persona1b）。
- 室のプロパティ：6 つの見出し。名前の欄は「名前（一覧・AI）」「室名（図面）」（persona1b）。
- オブジェクトの一覧：室は室名で出る。属性の開口は「開口 n（符号）」（guifix4）。
- 耐力壁を入れた知らせ：「1階 Y 方向の壁量 … m／必要 … m」。番号は今ある一番大きい番号の次（guifix4）。
- 壁量の窓のボタン（`wallQuantityButtons`：保存して閉じる｜保存｜キャンセル）。保存していない入力で閉じると聞く（`wallQuantityUnsaved`）（persona1b）。
- 申請図の工程：選んでいた項目が片付いたら、次の未確認の項目へ選びが移る（persona1b）。
- 敷地境界・用途地域の区分・真北（角度）：値と確認資料を 1 枚の窓で（`sourcedValueDialog`・`sourcedValueChoice`・`sourcedValueNumber`・`sourcedValueSource`）。真北の窓は度分秒と「東へ／西へ」を受け、計画概要の真北は「図面の上から西へ 5°15′」の形（persona1b）。
- 道路・接道情報：道路種別は法42条の項・号から選べる（`siteRoadKind`・`siteRoadKindText`、書き込みも可）（persona1b）。
- 計画概要：計画のタブに見出し（`projectOutlineHeading_<key>`）（persona1b）。
- 元に戻す・やり直しの名前は日本語（gui3）。AI の `open` で開いたファイルは窓の題に出る（`Modeler::loadedPath`。persona1b）。
- 起動の時・新規の時の既定：選択ツール・外壁 窯業系サイディング・申請図の工程が 1 で開く（`MainWindow::startNewProject`。[wording](lanes/wording.md)）。
- 物の初めの名前は和文（壁 1 など）。`query_objects` の `name` で絞る時は和文で。架構チェック・構造の診断の画面の言葉は「満たす／満たさない」（wording）。
- ヘルプの木造の手引きは人向けの版。AI の `get_construction_guide` は今まで通り（persona1b）。
- 土台とアンカーボルトの検定（参考）：`sill_checks {table?: columns|anchors|lines, status?}` が、柱ごとの土台の曲げ・せん断、柱にいちばん近いアンカーボルトの引張りと座金、通りごとのせん断を、式と足りない物つきで返す。`set_sill_check` で材・ボルト・柱ごとの引抜き力・通りの耐力などを入れる（法令に無い値は出典が要る。値を推し量らない）。画面は 申請 › 土台とアンカーボルトの検定（参考）...（`sillCheckDialog`）（[sill1](lanes/structurecalc.md)）。

### 初めての AI のための追加（[docs/lanes/mcpwalk1.md](lanes/mcpwalk1.md)、2026-12-24）

- `find_commands {query, limit?}`：言葉（日本語・英語）で命令をさがす。`{names: [...]}` でその命令の説明と引数を全部読む。読むだけ。
- `get_construction_guide {system: timber, section}`：手引きを 1 章ずつ読む。`section: work_order` が「家を 1 棟作る順」（敷地から申請図・実施図まで、段ごとの命令と、つまずきやすい所）。`section` を書かなければ今までどおり全部。
- `brief: true`：答えの短い形。`list_objects`・`list_openings`・`generate_frame`・`generate_foundation`・`check_structure`・`structure_assist`・`add_bearing_walls`・`check_wall_quantity`・`set_wall_calculation`・`roof_types`・`permit_checks`・`check_drawing_set`・`render_drawing_set`・`export_drawing_set`。省いた物は `left_out` に名前が出る。書かなければ今までの答えのまま。
- `permit_checks {}`（引数なし）：全部の工程の、残っている行だけ。工程の `title` と、行ごとに入れる命令の名前 `command` が付く。
- 答えの横の知らせ（`notes`。MCP では 2 つ目の文 `note: …`）：説明に無い引数を渡した時、短い形のある長い答えの時。答えの中身の形は変わらない。
- 断る時の文：足りない引数の名前と、その命令が受け取る引数の一覧を言う。
- `set_site_boundary` の `points`、`set_site_ground` の `outline` の省略：外周の線を先に描かなくてよい。`set_wall_calculation` の `merge: true`：渡した所だけ直す。
- 環境変数 `SBR_MCP_SHORT_TOOLS=1`：`tools/list` の説明を始めの 1 文ほどに短くする（一覧の全部は約 500 KB）。続きは `find_commands {names}`。

### 壁だけから架構と申請図まで（[docs/lanes/wallsfirst2.md](lanes/wallsfirst2.md)、2026-12-30）

- 順番は `get_construction_guide {system: timber, section: walls_to_frame}`。preview の答えの `apply` を足して同じ引数でもう 1 回呼ぶと入る。
- `set_load_inputs {suggested: true, parts?}`：壁・天井・屋根の層に合う荷重の行を入れ、`filled` と、人が選ぶ `left` を返す。
- `set_wall_calculation {from_model: true, inputs}`：階・範囲・見付面積・高さ・柱の小径の Wd をモデルから。人に聞く物は `from_model.to_give`、細い柱は `from_model.columns_too_thin`。
- `layout_bearing_walls {outer?, inner?, complete_when_enough?, preview, expected_revision}`：壁量と四分割法が足りる耐力壁の配置。足りない時は `status: short` と理由。入れた後の `next` は基礎を作り直す命令。
- 壁だけの家（[wallsfirst3](lanes/wallsfirst3.md)）：`split_wall {wall, at}` 壁を点で分ける（開口は入っている側へ。開口の中では断り、ずらす寸法を言う）。`fit_walls_to_roof {roof, split: true}` 下屋の下に途中から入る壁を分けて合わせる（書かない時は答えの `left` に残した壁）。`list_rooms` の `without_room` 壁で囲まれてまだ室の無い所。`layout_storey {rooms: [{name, at}]}` 四角を書かず中の点だけで室にする。`column_stacking {}` 柱の直下率（参考の値。合格・不合格は言わない）。
- `fit_devices {ids?, alarms?, preview, expected_revision}`：換気の穴を柱・間柱・筋かい・窓からずらし、足りない住宅用火災警報器を足す案。段・ます・竪樋に重なる外の機器を壁に沿ってずらし、壁・柱・梁に近いダウンライトを室の中でずらす案も出す（近さと機器の大きさはこの図の目安）。こんろと一緒の換気扇は `left` に残す。
- `apply_daylight_factors {ventilation: true}`：窓の開き方から換気に有効な面積も入れる。決められない窓は `left`。
- `check_drawing_set` の `form_fields_to_give`：申請書の未入力の欄を、`set_project_outline` のキーで返す。

軒の腕木（[docs/lanes/refbuild5.md](lanes/refbuild5.md)）：`generate_frame` の `noboribari {eave_joint:"arms"}` で、登り梁を桁の内側で止め、軒は桁の上の腕木（`eave_arm`、登り梁の側面に添える）で受ける。`eave_arm_back`（mm、null は出る長さの 2 倍＝慣行の目安）・`eave_arm_hardware`・`sections.eave_arm`。結果の `noboribari[].eave_arms`、読むのは `sloped_beams`。点検は `check_frame` の NOB-07（形だけ。強さ・吹き上げ・留め付けは未評価）。

屋根まわりの部材（[docs/lanes/roofparts1.md](lanes/roofparts1.md) その 2）：`generate_frame` の `inputs.roof_parts {sheathing, fascia, verge_arms}` で、野地板・鼻隠し・登り梁の屋根のけらばの腕木を、選んだ家だけに作る（和小屋・登り梁、切妻・片流れ・寄棟・下屋）。`sheathing {thickness?, material?, fixing?}`（厚さを省くと屋根の構成の野地板の層）、`fascia {thickness, depth, material?, fixing?}`、`verge_arms {section, spacing, back?, hardware?}`。寸法に既定値は無い（標準仕様書は特記）。`null` で消える。結果の `roof_parts` に作った物と作れなかった理由。点検は `check_frame` の NOB-08（形だけ。強さ・吹き上げ・留め付けは未評価）。桁に当たって軒先まで作れない野地板は `sheathing.eaves_not_made`。材料・厚さ・仕上げ・留め方を後から屋根ごとに入れるのは `set_roof_members`（`roof` 1 つ、`roofs` いくつか、`all: true` で全部そろえる、`like` でほかの屋根と同じに。渡した欄だけ替わり、`null` で未入力。undo 1 回）、今の値・未入力の所・候補は `roof_members`（[docs/lanes/roofmat1.md](lanes/roofmat1.md)）。屋根ごとの値は `roof_parts.by_roof`。

屋根が変わった知らせ（[docs/lanes/roofux1fix.md](lanes/roofux1fix.md)）：架構を作った後に屋根の形・高さ（野地板を選んだ架構では板の厚さと下の層も）が変わると、`check_frame` の MOD-03 が不合格になり、`take_off` の `stale_frames` にも出る。`generate_frame {replace}` で消える。合っている時と、前の版の架構では何も言わない。

建具の種類と、窓の雨戸・シャッター（[docs/lanes/fittings1.md](lanes/fittings1.md)）：`set_opening_fittings` の `fitting.type` に `shutter`（`form` roll | overhead）・`sliding_pocket`（引込み戸）・`sliding_triple`（3枚引き戸、`slide` both は 3枚引違い）・`hatch`（壁の点検口）、`folding` に `fold: "both"`（両側へたたむ）、引戸に `hung: "top"`（上吊り）。窓と、開き・引違いなどの戸には `cover` shutter（窓シャッター）| amado（雨戸、`cover_side` は屋外から見た戸袋の側）| none。書かなければ今の物が残る。`case_height`・`case_depth`・`case_width` は製品が決まった時だけ入れる（既定値は無い。無い時は図に「未入力」と出る）。結果の `notes` は、引込み戸の壁の中や戸袋に当たる物。画面と同じ一覧は `list_fitting_types` の `choices`。

枠まわり（[docs/lanes/detailrest3.md](lanes/detailrest3.md)）：`set_opening_fittings` の `fitting` に `frame_material`（枠の材。言葉）、戸だけの `undercut`（戸の下のすき間。0 は「無い」という値）、`threshold`（`none`／`shikii` 敷居／`kutsuzuri` 沓摺）と `threshold_height`・`threshold_width`、`casing`（`none`／`yes`）と `casing_width`・`casing_thickness`。`fitting` は全体の置き換えなので、残す値も一緒に渡す。入れない物は「未入力」のまま（人が言った値だけを入れる）。3D・部分詳細図・実施図の建具表に出る。

建具の種類を替えた時の値（[docs/lanes/detailfix1.md](lanes/detailfix1.md)）：`set_opening_fittings`・`change_opening_type`・型の登録し直しで種類（`type`）が変わると、前の建具だけの値（ガラスの面積、換気の面積、排煙の割合、熱貫流率などの性能、防火設備、品番と選んだ製品、金物。窓・戸・シャッター・点検口をまたぐ時は材質・仕上げ・網戸も）を外し、何を外したかを `notes` に出す。位置・大きさ・符号・採光補正係数・縁側・備考・付けられる雨戸は残る。新しい建具の値は、種類を替えた**後**に入れる。

型を名前で替える（[docs/lanes/comparefix1.md](lanes/comparefix1.md)）：`change_opening_type {mark, type_name}`、1 か所だけなら `{only: {host, opening}, type_name}`。カタログの製品の型なら、幅・高さ・品番・性能・防火設備もその製品の物になる。ほかの型は、型に登録した寸法になる。`said` に前と後の寸法（手で変えてあった寸法も）、`misfits` に型・寸法・製品の合わない所を返す。`set_opening_fittings` は寸法も製品も変えない。申請の点検の段階 3 に「建具の型・寸法と製品」の行が出る。`permit_checks` の長い行には、1 行にまとめた `summary` が付く。

作り直しても同じ部材（[docs/lanes/sameid1.md](lanes/sameid1.md)）：`generate_frame {replace}` は、通り芯が増えた・減った・動いた時も、同じ場所の部材の id を残し、部材に付けた物を一緒に動かす。筋かいなど、番号で覚えた入力も同じ通り芯に残る。答えの `same_parts {kept, new, gone}` は部材の数、`let_go {selections, followers}` は部材が無くなって外れた選択と付いた物（`warnings` にも名前が出る）。`check_foundation` の `added_sills` は、土台を選んで作った基礎に入っていない、後から増えた土台。

耐力壁を今の壁に合わせる（[docs/lanes/wallmove1.md](lanes/wallmove1.md)）：描いた壁が動いた・消えた・短くなった・開口が掛かった耐力壁は、`check_wall_quantity` の `walls_off`（場所と訳）に出て、壁量に数えない。`fit_bearing_walls` は、まず案（`items`・`candidates`・`refused`・`effect.new_fails`）を返し、`preview: false` と `expected_revision` で入れる（1 回の Undo）。黙って筋かいを動かさない。

壁の高さ（[docs/lanes/structurecalc.md](lanes/structurecalc.md)）：`set_wall_calculation` の壁の `height_mm` は、下の土台・梁の上端から上の梁の上端まで（柱の長さではない）。モデルより 5 mm を超えて小さい壁は、`check_wall_lines` が `not_evaluated` にし、引抜き・柱・基礎梁も未評価になる。`fit_wall_heights` は、まず案（`items` に今の値とモデルの値、`unread` に上下の横架材が読めない壁）を返し、`preview: false` と `expected_revision` で入れる（1 回の Undo）。大きい方の入力は、`all: true` の時だけモデルの値にする。

外構の設備・舗装の層・地面の勾配（[docs/lanes/exterior3.md](lanes/exterior3.md)、実施図だけ）：
- `place_device` の `kind` に `gate_light` 門灯・`garden_light` 庭園灯・`site_outlet` 外のコンセント（回路・品番・防雨形は今までの照明・コンセントと同じ）、`nameplate` 表札・`mailbox` ポスト・`ground_tap` 散水栓（`product`・`note`・`height`・`front`）。`position` が門柱・塀から 600 mm 以内ならその面に、無ければ地面に置く。`height` は地面から。`intercom_door`・`outlet`・`wall_light`・`security_camera` も門柱の近くなら同じ。直す時は `change_device`、読む時は `list_devices`。
- `set_exterior_works` の `works` に `apron` 犬走り（壁に沿った線と `width_mm`。線の右側へ広がる）・`carport`・`shed`・`cycle_shed`。舗装の類には `bed`・`bed_mm`・`base`・`base_mm`・`curb`・`curb_width_mm`・`curb_height_mm`・`joint`・`joint_width_mm`・`joint_spacing_mm`。`slopes` `[{from, to}]` は、勾配を表に出したい `heights` の 2 点。
- `set_site_drainage` の `points` に `top_mm`（ますの天端、図面の ±0 から）。管底は 1 つ分かれば、管の `slope` と長さから他を計算して「（計算）」と出す。
- 実施図の前に `check_drawing_set`：逆に流れる排水管・管底と勾配の食い違い・ますの深さと管底・建物へ下がる地面・建築物かどうかの確認。

## ファイルを失わない決まり（docs/lanes/worksafe1.md）

| 命令 | 断る時 | 通す時 |
|---|---|---|
| `open`・`new_document` | 保存していない変更がある | `discard: true`。アプリの中では、付いていても人に聞く（保存して開く・保存しないで開く・開かない。120 秒 返事が無ければ開かない）。置き換えた作業は「置き換える前の作業に戻す」で戻せる |
| `save`（今のファイル） | 開いた後にほかで書き替えられた・新しい版のアプリが書いた | `replace: true`（`overwrite` も同じ）。前の物は `.bak1` |
| `save`（ほかの場所） | 同じ名前の物がある | 写しとして書く（答えに `copy: true`）。元のファイルは保存していない扱いのまま。替えるのは `replace: true` |
| `save_copy`・`export_*`・`export_permit_form` | 同じ名前の物がある・拡張子が違う | `replace: true`。前の物は `<名前>.bak1`（3 つまで。答えの `kept`）。この起動で自分が書いた物の書き直しは、控えを増やさない |
| `export_drawing_set` | 同じ番号の図面がフォルダにある | 別のフォルダか `prefix` にする（替える指定は無い） |

人のいない実行（道具がアプリを起動して動かす時）は、環境変数 `SBR_UNATTENDED=1` で人に聞かない。その時は `discard: true` が決める（作業を残すのは同じ）。

## 外のファイルを読む時の決まり（docs/lanes/importfuzz1.md）

- 外のファイル（DXF・JWW・STEP・IGES・BREP・3DM・DAE、前の版か保存の後に変わった `.sbr`）は、別に動かした `sbr_cli --read-file` が読む。中で落ちても、答えは `「…」は読めません：…。開いているモデルはそのままです` で、モデルは前のまま。`sbr_cli` は本体・`sbr_mcp` と同じ場所に置く（環境変数 `SBR_READ_WORKER` で別の場所。空にすると使わない）。
- 読めない物が混じっていた時：`import_step`・`import_iges` は `missing`（言葉）、`import_dxf`・`import_jww` は `report.omitted`、`import_3dm`・`import_dae` は `report.unsupported`、`open` は `warnings`。
- `import_dxf`・`import_jww` で線が 10 万本を超えると、頼んでいなくても画層ごとに 1 つの物になり、`report.gathered_by_layer: true` が付く。
- 1 行の命令は 64 MB まで、入れ子は 200 段まで、1 つの輪郭の点は 5,000 点まで（`create_curve` を除く）。
