# レーン drawsmall：平面図の換気経路の矢印（A2-2）と断熱ライン（A6-2）

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/drawsmall`。日付 2026-12-02。docs/338・384（換気経路の表）、docs/222（断熱の範囲）、docs/392（字の位置の手直し）の続き。

BIM の約束（docs/90）：GUI と AI が同じ Modeler・Undo の経路（ペンは `Modeler::setInsulationLinePen`、矢印の位置は `Modeler::setLabelPlacement`）。図に出る物は画面で直せる（矢印はドラッグ、ペンは画面で色・太さ）。

## 読んだ資料（2026-12-02 に自分で開いて見た）

PDF は落として、ページを画像にして目で見た（pypdfium2 で描いて、拡大）。

| 資料 | 開いた場所 | 確かめた事 |
|---|---|---|
| **豊中市「シックハウス対策 記載例」2/6「シックハウス平面図記載例」**（toyonaka 08/2008） | `https://www.city.toyonaka.osaka.jp/machi/kenchiku_kaihatsu/kentiku_kijunho.files/03sikukisairei.pdf` | 平面図に、給気の換気扇・給気口から部屋を横切って戸（アンダーカット・ガラリ）へ、廊下・ホールを通って排気の換気扇までの**矢印**。凡例「**→ 空気の流れ**」：細い直線の先に**塗りつぶしの矢じり**。部屋ごとに 1 本（LD は給気口から戸へ斜めに 1 本、ホールは曲がった矢印）。2 階の洋室は破線・一点鎖線の矢印もある（凡例に区別の説明は無い）。表「建具・二次製品リスト」に通気性の有無（ドアアンダーカット・ガラリ）。**矢印の描き方はこの資料に倣った** |
| 国交省 住宅局 編集協力「改正建築基準法 2階建ての木造一戸建て住宅（軸組構法）等の確認申請・審査マニュアル（経過措置対応版）」p.18（3）平面図 ①1階平面図、p.19 チェックリスト | `https://www.mlit.go.jp/common/001860611.pdf` | 凡例「→ ドアのｱﾝﾀﾞｰｶｯﾄ等（通気措置）」：戸ごとの短い矢印だけ。部屋を横切る矢印は無い。チェックリスト 3-9「火を使用する室に関する換気経路」、「給気機又は給気口等の位置、排気機又は排気口等の位置」 |
| 福井県「確認申請図書の作成例（2階建て木造戸建住宅）」令和7年3月26日時点 p.3 平面図 | `https://www.pref.fukui.lg.jp/doc/kenchikujyuutakuka/r04_datutannso_kaisei_d/fil/250326_tosyo_rei.pdf` | 国交省マニュアルと同じ凡例（ドアのアンダーカット等の矢印）。部屋を横切る矢印は無い |
| 練馬区「シックハウス対策に係る申請図書の記載方法」 | `https://www.city.nerima.tokyo.jp/dl/sumai/shidown.files/83p.pdf`・`85p.pdf` | 「各階平面図等に、換気計画及び通気経路を明記して下さい」。描き方の決まりは無い |
| **熊本県「省エネ仕様基準適合説明図」の記載例**（熊本県版 確認申請図書の作成例） | `https://www.pref.kumamoto.jp/uploaded/attachment/271257.pdf` | 1 階・2 階平面図と 1 面断面図で、断熱材の位置を**青い帯（太線）**で描いている。平面は外壁に沿って建物を一周、窓の所も切れずに続く。断面は基礎・壁・天井（下屋）・屋根を**一続き**につなぐ。引出しで「外壁 高性能グラスウール14K 厚95mm」など。下に仕様表。**断熱ラインの描き方はこの資料に倣った**（docs/222 で見た物を開き直した） |

使わなかった物：名古屋市の「定期検査（建築設備）記入上の注意」は、図に「換気経路（給気及び排気）」を着色して書く事を求めているが、定期検査の図なので、描き方の根拠にはしていない。

まとめ：
- 換気経路：国交省・福井県の作成例は「戸のアンダーカットの矢印」（もう描いている、docs/334）。それに加えて、豊中市の記載例の「空気の流れ」（部屋を横切る直線と塗りの矢じり）を足した。
- 断熱ライン：熊本県の記載例の「色の太線で一続き」。色・太さは決まりが無い（例は青）ので、既定を青・1.0 mm にして、案件ごとに変えられるようにした。

## 作った物

### 1. 空気の流れの矢印（A2-2）

- 経路は換気経路の表（docs/338・384 の `ventilationPaths`）と同じ。表の行に `steps`（室ごとの入口と出口の点）を足した：
  - 入口：はじめの室は給気口（いくつかあれば床の中ほどに近い物、無ければ床の中ほど）、次の室からは通ってきたアンダーカット等。
  - 出口：次の室へのアンダーカット等、最後の室は入口に近い換気扇・レンジフード。
- 平面図（その室の階の平面図だけ。伏図・耐力壁図・断熱範囲図には出さない）に、部屋ごとに 1 本の直線の矢印。2 つの居室が同じ道を通る時は 1 本だけ。
- 経路の起点は、居室か、給気口のある室だけ（居室でない洗面などの「床の中ほど→換気扇」は描かない。居室の道の途中としては描く）。
- 矢印は両端の記号（給気口・換気扇は約 3 mm）にかからないよう、紙の上で 3 mm（長さの 4 分の 1 まで）ずつ縮める。矢じりは長さ 2.5 mm・幅 1.6 mm の塗り（豊中市の例の形）。線は細線（見えがかり線のペン）。
- 自動の位置では、字（室名・面積・印）を通る時は、矢印を横へ 2.5 mm ずつ（片側、反対側の順に 15 mm まで）ずらして字を避ける。どこも空かなければ元の所。
- 凡例：「空気の流れ（給気口から排気まで、換気経路の表の経路）」に矢印の見本。
- **位置を手で直せる**（docs/392 の仕組みに乗せた）：
  - プレビューで矢印の線をつかんで（線から 1.2 mm 以内）ドラッグ。矢印ごと動き、案件に保存（Ctrl+Z で戻る）。右クリック「自動の位置に戻す」。
  - 鍵は `図名|airflow|空気の流れ 室名|中ほどの点`。AI は `drawing_labels`（字の欄が「空気の流れ 居間」）と `set_label_position`。
  - プレビューの案内に「空気の流れの矢印」を足した。

### 2. 断熱ライン（A6-2）

- 新しいペン `Pen::Insulation`（DXF の画層 `INSULATION`、JWW はグループ 1 の画層 2「断熱ライン」・線色 6、シートの点検の名前「断熱ライン」）。
- 断熱範囲図の平面と断面に、断熱の印（波線）の位置に沿った太線を描く（波線・壁の線の下）。
- **一続きに**（`draw::insulationLines`）：
  1. 同じ物（壁・床・屋根）の、一直線上の切れ端を 1 本にする（窓・戸で切れた所も線は続く）。
  2. 線の端が、ほかの線と出会う所（600 mm 以内）まで延ばす。相手の端も近ければ両方そこへ（角）。相手の途中なら T 字（壁の上端を天井・屋根の線まで）。
  3. 出会わない平行な線（上下の階の壁）は、端どうしが 600 mm 以内ならまっすぐつなぐ。
  4. 端と端でつながった線を 1 本の折れ線にする（一周すれば閉じた線）。
- ペン（色・太さ）は案件の設定 `drawingStyle`（`{"insulation_line": {"color": "#0000FF", "width": 1.0}}`）。既定は青・1.0 mm。太さは 0.13〜3.0 mm。保存は設定した時だけ書く（ほかのファイルは今までと同じ）。
  - 画面：「ファイル › 図面のペン（断熱ライン）...」（`DrawingPenDialog.cpp`）。色のボタン（色の選択）と #RRGGBB、太さ、見本の線。OK で 1 回の元に戻す。「既定に戻す」。色が違う形なら OK を押せない。
  - AI：`set_drawing_pen`（`line: insulation`、`color`、`width`、`default`。引数が無ければ今の値）。
  - 画面のプレビューと PDF はその色・太さ。DXF（R12）は色番号 1〜7 のいちばん近い色を線ごとに（62）。凡例の見本も同じペン。
- 注記：「太線：断熱ライン（断熱材の位置を一続きに。色・太さは図面のペンの設定）」。凡例：「断熱ライン（断熱材の位置）」。

### 3. ヘルプ

- `06_drawings.md` に「換気経路の矢印（空気の流れ）」「断熱ライン」と、矢印のドラッグ。

## 確かめ

### 計算テスト済み

- 新しいテスト `tests/test_drawsmall.cpp`（コア 7 本、全部パス）：
  - `DrawSmallLines.InsulationPiecesMeetAndRunOnAcrossGaps`：角の手前で止まった 4 辺（床は窓で 2 つに切れた物）が、角で出会って閉じた 1 本（5 点）になる。離れた線はつながない。壁の上端は天井の線まで延びる（T 字）。上下の階の壁はまっすぐつなぐ。
  - `DrawSmallLines.AirflowArrowHasAFilledHead`：線は矢じりの所まで（1:100 で 2.5 mm）、矢じりは塗り。
  - `DrawSmall.AirflowArrowsFollowTheVentilationPath`：機器が無いと矢印なし。給気口・アンダーカット・換気扇を置くと、居間の行の `steps` が 2 つ（居間：給気口 x=200 → アンダーカット x=4000、洗面：4000 → 換気扇 7800）で、表の経路「居間 → 洗面」と同じ。1 階の平面図に 2 本（洗面だけの道は描かない）、2 階・断熱範囲図には無い。シートでは 2 本とも室名を避けて 2.5 mm 以上ずれる、凡例に「空気の流れ…」。手で動かす（5, 8 mm）と矢印ごとその位置に、元に戻すで消える。アンダーカットを逆向きにすると居間の矢印は無い。
  - `DrawSmall.AirflowArrowsAreListedForTheAi`：`drawing_labels` に「空気の流れ 居間」、`set_label_position`（by・auto）で動く・戻る。
  - `DrawSmall.InsulationLineGoesRoundUnbroken`：窓のある外壁 4 枚の断熱の平面に、閉じた 1 本（4 点）の断熱ライン、既定の青・1.0 mm、図の一番下（最初の item）、注記。普通の平面図には無い。図面一式の「断熱範囲図（1FL）」に線と凡例の見本・凡例の字。
  - `DrawSmall.InsulationLinePenIsTheProjects`：`set_drawing_pen` で #E60012・0.7 mm → 線がその色・太さ。違う色・太さ・範囲外の色は断り、何も変えない。保存して読み直しても残る。DXF は画層 INSULATION、色番号 1（赤）。元に戻すで既定、`default` で既定。
  - `DrawSmall.InsulationLineInTheSectionMeetsTheRoof`：切妻の屋根と外壁を断熱した断面で、壁の線が屋根の線とつながった折れ線（3 点以上）。
- 既存のテストの直し（断熱ラインを「波線の印」と数えないように）：`Schedules.InsulationPlansMarkTheWallsWithInsulation`・`InsulationSectionsMarkWallsAndFloors`・`InsulationZigzagsFollowTheScale` の数え方で `Pen::Insulation` を外した（印の数の期待値は前のまま）。
- コア全件：1043 本中 1034 パス・8 スキップ・落ちは golden の 1 本だけ（狙った変化）→ `SBR_UPDATE_GOLDEN=1` で取り直して `GoldenSheets` パス。矢印が字を避ける直しの後にもう一度全件：**1043 本中 1035 パス・8 スキップ・落ち 0**。
- golden の変わった所（`tests/data/golden_sheets.json` 17 行足し・3 行消し）：断熱範囲図（1FL）・（A-A 断面）・（B-B 断面）の 3 枚だけ。各シートに断熱ラインの線（`polyline/insulation` 1〜2、凡例の見本 `line/insulation` 1）、字「太線：断熱ライン（…）」「断熱ライン（断熱材の位置）」、断面の 2 枚は「凡例」も（今まで凡例が無かった）。golden の例題には給気口・換気扇が無いので、矢印は出ない（平面図は変わらない）。

### GUI 自動確認済み

- 新しい GUI テスト `tests/test_drawsmall_gui.cpp`（別の実行ファイル `sbr_drawsmall_gui_tests`、ctest 名 `gui_drawsmall`）2 本パス（終了コード 0、JUnit XML で failures 0）：
  - `airflowArrowDraggedOnPreview`：図面のプレビュー（1FL 平面図）に矢印が 2 本。案内に「空気の流れの矢印」。居間の矢印を本物のマウス操作で上へドラッグ → 案件に覚えられ、上へ動き、横にはずれない。元に戻すで消える。
  - `insulationLinePenFromTheFileMenu`：「ファイル › 図面のペン（断熱ライン）...」の画面が #0000FF・1.0 mm で開く。#12 では OK を押せない。#E60012・0.7 mm で OK → 1 回の元に戻す、断熱範囲図の絵に赤い線が出る。元に戻すで既定。
- 絵を目で見た（テストの環境変数で書き出した画像）：平面図で、矢印が給気口の先から戸のアンダーカットの手前まで・アンダーカットの先から換気扇の手前まで、室名の少し上に描かれ、凡例に「空気の流れ」。断熱範囲図の平面で、外壁を一周する赤（設定した色）の線の上に波線。断面で、壁の線が屋根の線まで延び、屋根に沿って続く。
- 既存の GUI：`test gui --match "DraggedOnPreview|[Ii]nsulation|[Dd]rawing|[Vv]entilation|[Dd]evice"` 16 本パス・1 スキップ。

### レーンの CI

- run 46793917485（`lane/drawsmall`、コミット 111e0ab の push）linux **success**：1063 本中 1063 パス・0 失敗（windows は skipped、いつもどおり）。

### Windows 実機確認（人の操作）

- まだ。矢印のつかみやすさ（線から 1.2 mm 以内）と、断熱ラインの既定の太さ 1.0 mm が濃すぎないかを、オーナーに見てほしい。

## 残り

- 豊中市の例の、部屋の中で曲がる矢印（ホール）：直線だけにした。曲げたい時はドラッグで位置をずらす。
- 2 階の居室から階段を通って 1 階の換気扇へ、のような階をまたぐ経路：換気経路の表が階をまたがないので、矢印も階ごと。
- 断熱ライン：屋根の軒の出（外壁より外）の部分も、屋根の印のとおり線が出る（印が軒先までなので）。外壁の線は屋根の線と出会う所まで延ばしている。
- JWW の線の太さは Jw_cad の線色の設定による（線色 6 にした）。LayOut は既定の太さ（1.0 mm）・黒のまま（案件のペンを使わない）。
- 例題での見え方（本体の仕事）。

## マージの注意

- 新しいファイル：`src/core/src/DrawingLines.cpp`・`DrawingLines.h`、`src/core/src/DrawingStyle.cpp`・`include/sbr/doc/DrawingStyle.h`、`src/app/DrawingPenDialog.cpp`、`tests/test_drawsmall.cpp`・`test_drawsmall_gui.cpp`。
- 中心のファイルの変更（どれも小さなかたまり）：
  - `Drawing.h`：`Pen::Insulation`（`kPenCount` 18 → 19）、`Item::rgb`・`width`、`View::airflows`、関数 2 つの宣言。**ほかのレーンがペンを足していたら、両方の番号と `kPenCount`・golden の `kPenNames` を合わせる。**
  - `Drawing.cpp`：ペンの名前・太さ、断面の印の切れ端を集める 2 行、平面の印の 1 行、断熱ラインのかたまり（断面の凡例の後）、平面の矢印のかたまり（筋かいの前）。
  - `DrawingSheet.cpp`（firedraw とぶつかりやすい）：include 2 行、`layoutViewOnly` の頭に 1 行（`placeAirflows`）、凡例の表に 1 行＋見本のペン（`penOf`）、凡例の「空気の流れ」2 か所。
  - `Schedules.cpp`：`ventilationPaths` の中だけ（`leadsTo` を map に、給気口・排気の位置、`steps`）。`Schedules.h`：`VentilationPathRow::Step`。
  - `CommandApi.cpp`：include 1 行、`drawing_labels` の字の取り方、道具 `set_drawing_pen` 1 つ。
  - `Document.h`（`drawingStyle` を設定に 1 つ。`PersistentSettings` の 4 か所）、`NativeFormat.cpp`（書く・読む）、`Modeler.h`・`Modeler.cpp`（`setInsulationLinePen`）。
  - `DrawingDxf.cpp`・`DrawingJww.cpp`・`SheetCheck.cpp`：新しいペンの case、DXF の線ごとの色。
  - `src/app/DrawingExport.cpp`：色・太さの上書き、線（矢印）をつかむ、案内の字。`MainWindow.h`・`.cpp`：1 行ずつ。`src/app/CMakeLists.txt`・`src/core/CMakeLists.txt`：1 行ずつ。
  - `tests/CMakeLists.txt`：コアのテスト 1 行・GUI の実行ファイル 1 つ。`tests/test_schedules.cpp`：断熱の印を数える 3 か所。`tests/test_golden_sheets.cpp`：`kPenNames` に `insulation`。
  - ヘルプ `src/app/help/06_drawings.md`。
- golden：レーンで取り直してコミットした（レーンの CI を緑にするため。レーン energy2 と同じ）。ほかのレーンの golden の変化と重なったら、マージ後に本体で `SBR_UPDATE_GOLDEN=1` で取り直す。
- 換気経路の表の `ventilationPaths` は、経路の探し方を変えていない（`leadsTo` の中身に戸の位置を足しただけ。次の室の順は前と同じ）。
- 例題に給気口・換気扇があれば、平面図に矢印が出る。例題 E・F で見え方を確かめるのは本体の仕事。
