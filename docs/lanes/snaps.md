# レーン snaps：推論の追加と、吸い付く種類の入り切り（G-B）

日付：2026-12-11　ブランチ：`lane/snaps`（perfviewport の先 a34205e1 から）

元：調べ `modelgap.md` の 4 位「推論の種類を足す」と、オーナーの指定（2026-12-11）「スナップの種類の入り切りを AutoCAD のオブジェクトスナップのように。画面の面積を取らないこと」。
どのモデルにも効く作り（例題の名前・id・座標での分かれ道は無い）。

## 1. 足した推論（コア `src/core/src/Inference.cpp`）

| 種類（SnapKind） | どこに | 条件 | 画面の印・名前 |
|---|---|---|---|
| Center | 円・円弧・楕円の中心 | カーソルが中心の近く | ⊕（O_PLUS）赤紫「中心」 |
| Intersection（物の線どうし） | 2 本のまっすぐな線が本当に交わる所 | 両方の線がカーソルの近くを通る。角（端点）は端点に任せる | ×「交点」 |
| ApparentIntersection | 画面の上でだけ交わる所（高さ・奥行きの違う線） | 同上。点は**手前の線の上** | ×「見かけの交点」 |
| Extension | まっすぐな線の端の先、その線の延長の上 | その端にカーソルを一度止めた（追いかける点 trackedPoints） | ○ 紫「延長」、端まで点線 |
| PerpendicularFoot | 描き始めた点から、近くのまっすぐな線へ下ろした垂線の足 | 描いている途中（anchor あり）、足が線分の上 | ⊗（O_X）橙「垂線の足」、描き始めから破線 |
| Tangent | 描き始めた点から円・円弧へ引いた接線の接点 | anchor あり、点が円の外、接点が円弧の範囲 | ◎（RING1）青「接点」、描き始めから破線 |

- 点の段は 2 段：今までの点（端点・中点・中心・ガイドの交点）に吸い付ける時はそれが先。何も無い時だけ、線から作る点（交点 0.25、見かけの交点 0.35、垂線の足・接点 0.75：画面の上の距離＋この差で並べる）を見る。隠れた点（面の向こう）は今まで通り選ばない。
  - 直し（CI 48701903997 の gui_wall_corners）：初めは同じ列に並べていたため、壁の道具で角の点（中点）をクリックした所が、すぐ横の線どうしの見かけの交点（差 0.35 ＜ 中点 0.5）に取られ、壁が (3971.7, 3969.7) まで伸びた。2 段に分けて元の優先に戻した。テスト `Snaps.PointsComeBeforeCrossingsBesideThem` を足した。
- 延長は、軸の推論（anchor から赤・緑・青）の後、平行・直角の前。anchor が無い時は「点から」の前。
- 線どうしの交点は、カーソルの近くを通るまっすぐな線（48 本まで）の組だけを調べる（全部の組は見ない）。
- 中心・交点は、追いかける点（trackedPoints）にも入れた（`Tools.cpp` の snapAt）。中心は吸い付きを保つ点（sticky）にも。

## 2. 種類の入り切り

- コア：`snap::SnapToggle`（15 種：endpoint, midpoint, center, intersection, extension, perpendicular_foot, tangent, on_edge, on_face, axis, parallel, perpendicular, guide, grid, origin）と `snap::SnapFilter`（`enabled` 全体のスイッチ＋外した種類のビット）。`SnapQuery::filter` に入れると、外した種類は候補にならない。`toggleOf(result)` でどのスイッチの物かが分かる。
  - axis は赤・緑・青の軸と「点から」。intersection は本当の交点と見かけの交点。guide はガイド・通り芯の線とその交点（物の交点とは別）。
  - 全体を切ると、残るのは作業面だけ（Shift のロックは効く）。
  - `Viewport::faceAt` などアプリの中の読み取り（人の操作でない物）は今まで通り全部の種類。
- 画面（`src/app/SnapUi.{h,cpp}`）：状態バーに小さな **［スナップ］** を 1 つだけ（`snapButton`、QToolButton の MenuButtonPopup）。
  - 押す：全体の入・切（押し込まれた見た目＝入）。
  - **▾**：一覧（`snapMenu`）＝「全部入れる」「全部外す」＋ 15 種のチェック（`snapToggle_<id>`）。種類ごとのボタンは並べていない。
  - 切っている種類はボタンのツールチップに出る。種類にチェックを入れると、全体も入になる。
- 保存：アプリの設定（QSettings の `snap/enabled`・`snap/off`＝外した id の一覧）。次に開いても残る。案件（.sbr）には入れない。
- AI（MCP）：`snap_settings`（読む）・`set_snap_settings`（`all` → `kinds` → `enabled` の順。知らない id や真偽でない値は何も変えずに断る）。アプリの命令（`appCommandSpecs` に登録だけ、中身は MainWindow のハンドラ）。`ui_click` で `snapButton`、`ui_trigger` で `snapToggle_<id>` / `snapAllOn` / `snapAllOff` も使える（人と同じ操作）。
- ヘルプ `03_drawing.md`（推論）と docs/06 に書いた。

## 3. 確かめ

- コア `tests/test_snaps.cpp`（`Snaps.*` 9 件）：中心、交点、見かけの交点（手前の線の上）、延長（端の先だけ、手前では出ない）、垂線の足、接点、それぞれを外すと出ない、端点 → 辺上 → 面上 → 作業面の順に外す、全体の切、中点・原点・ガイド・軸・グリッドの切、id の行き来。既存の `Inference.*` 21 件と合わせて 30 件成功。
- GUI `tests/test_snaps_gui.cpp`（`sbr_snaps_gui_tests`）：ボタンが 1 つ・小さい・▾ に 全部入れる／全部外す＋15 種、チェックを外すとビューの推論から外れて設定に残る、ボタンで全体の入切、全部外す・全部入れる、次に開いても残る、AI の snap_settings / set_snap_settings（知らない id は断って何も変えない）、ui_list にボタン、ui_click・ui_trigger で切り替わる。5 件成功（このPC、175%）。
- 例題H の写し（scratchpad、**保存していない**。配布ファイルとバイト一致のまま）：`SBR_SNAPS_MODEL=<写し> sbr_snaps_gui_tests exampleModelDrawsWithNewSnaps`。
  一番長い壁の上の辺を選び、その壁以外を隠して（上から見ると屋根や壁の層が辺を覆うため。写しなので保存しない）、上から見て線ツールを AI のマウス（ui_view_hover / ui_view_click）で：
  1. 辺の端にカーソルを止め、その先をクリック → ビューの表示は「延長」。描いた線の始点は**辺の線の上（ずれ 0.000 mm）、端から 498.8 mm 先**。
  2. 地面の何もない所から描き始め、辺の上（ビューで辺上に吸い付く所）へ → 表示は「垂線の足」。線の終わりは**辺の線の上（0.000 mm）、辺と直角（cos 0.000000）**。
  通った。
- 全体（このPC、main を取り込む前の 52ee4afe の内容）：コア全件 1538 件中 1529 成功・8 飛ばし・失敗 1（アプリ命令の数を数える `McpServer.AppCommandSpecsAreValidSchemas`。26 → 28 に直して成功）。
  本体の GUI 全件（sbr_gui_tests）は 279 成功・8 失敗・9 飛ばし。8 件はどれも、この PC（175%・クリップボード）で前から落ちると記録のある物：
  `topEdgesCopiedDownDivideTheSides`・`offsetToolOnSolidFace`（docs/192・208）、`selectionDotsKeepTheMaterialColour`・`selectionOutlineOnOnePlacementOnly`・
  `paintedFaceFollowsItsMaterial`・`movedObjectsPickWhereTheyAre`（画素）、`helpWindowAndCrashLog`・`chatGptConnectionDialogControlsBridge`（クリップボード）。CI が正。
  Linux CI は待っていない。

## 4. 残り・マージの注意

- `CommandApi.cpp` は `appCommandSpecs` に 2 命令を足しただけ（pointref の点の参照には触れていない）。
- `Viewport.cpp`（perfviewport の後）：`snap()` で filter を渡す 1 行と、印の色・形の分け。`Tools.cpp`：snapLabel と追いかける点の 2 か所。`MainWindow.cpp`：状態バーにボタン、AI のハンドラ 2 つ。
- golden は変わらないはず（図面に触っていない）。
- 気づいた事（直していない）：上から見た時、壁の上の辺の一部が別の層の面に覆われて吸い付かない所がある（例題H の壁。隠れた点を選ばない今の作り通りの動き）。
