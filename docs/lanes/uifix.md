# レーン uifix：表の列の幅を中身に合わせる（構造・材料の入力ほか）

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/uifix`。日付 2026-12-04。main（732e3da）から始めた。
もとにした物：実機の確かめ（docs/417 の A、2026-12-04 早朝の節）で見つかった見え方の事と、寝ている間の任せ方（docs/406 その 4）。

## 見つかった事

「ファイル › 構造・材料の入力」の「使用構造材料」タブの表で、部材の選び（「（ほかの部材すべて）」）・等級・規格・資料の欄が狭く、175% 表示で字が切れていた。表の右には余白があった。

わけは 2 つあった。

- このダイアログの表は、どれも列の幅を決めていなかった（`setStretchLastSection(true)` だけ）。それで、中身にかかわらずどの列も Qt の既定の幅（100 px ほど）になっていた。175% 表示では字が大きくなるのに列の幅は同じ物差しのままなので、字が切れた。
- 最後の列を残りいっぱいに伸ばす Qt の仕組み（`setStretchLastSection`）が、**後から開いたタブの表では働いていなかった**。最初に見えるタブ（使用構造材料）の表では伸びるが、ほかのタブの表は列の和が表の幅より短いまま、右が空いていた（GUI テストで測って分かった。例：内装材の区分 列の和 442 px・表 770 px）。

## 直した事

- **共通の道具** `src/app/TableColumns.h/.cpp` の `fitColumnsToContents(QTableView*)` を足した。
  - 各列を、見出しの字と、その列でいちばん長い中身の広い方に合わせる。中身にはセルの中の部品（コンボボックスなら一番長い選択肢）も入る。
  - 余りは最後の列へ。上の Qt の仕組みには頼らず、道具が最後の列の幅を「残りの幅」と「中身の幅」の広い方に決める。表の大きさが変わった時、人がほかの列の幅を動かした時も、決め直す。
  - 合わせるのは 3 回：呼んだ時、表が初めて見えた時（スタイルと字が決まった後。タブの裏の表は、そのタブを開いた時）、行が増えたり字が変わって入らなくなった列を広げる時。
  - 人が列の幅を手で動かした後は、狭めず、広げるだけにした。
- **構造・材料の入力**（`StructureInputsDialog.cpp`）の 6 つの表に付けた：
  - 使用構造材料、内装材の区分、金物の製品、防火の仕様（火を使用する室）、鋼製束、荷重。
  - 荷重の表にあった決め打ちの幅（230・300 px）は外した。中身から決まる幅の方が広い時に切れるので。
  - 「基礎・地盤」と「構造の仕様」のタブは表ではない（欄の並び）ので、手を入れていない。
  - ダイアログの幅は、今までの決め打ち（820）から、**いちばん広い表が横にスクロールせずに収まる幅**にした（画面の 9 割まで、820 より狭くはしない）。荷重の表は、列を中身に合わせると 820 では収まらず、最後の列「値の出典」が横のスクロールの先に隠れていたため。道具に `tableWidthNeeded()` を足した。
- **ほかのダイアログで同じ作りの表**（入力の表なのに列の幅を決めていない物）も、同じ道具で直した：
  - 換気の計算（`VentilationCalcDialog.cpp`）の送風機の表・経路の部分の表。
  - 敷地の排水（`SiteDrainageDialog.cpp`）の 4 つの表（雨水・汚水の点、経路、本管、塀）。

## 見ただけで、直していない表

洗い出し：`src/app` の `new QTableWidget` 48 か所のうち、列の幅を何も決めていない物は次のとおり。ほかは、すでに `resizeColumnsToContents`・`ResizeToContents`・`setColumnWidth` のどれかで決めている。

| 表 | 置き場 | 直さなかったわけ |
|---|---|---|
| `levelsTable`（レベル GL・FL の窓） | MainWindow.cpp | 列が 2 つ（名前・高さ）で中身が短く、切れない。ほかのレーンと重なりやすい MainWindow.cpp は触らない |
| 通りの表（通り芯の窓、名前・間隔の 2 列） | MainWindow.cpp | 同上 |
| `structureQuarterTable`・`structureMarkers` | StructureDiagnosticsPanel.cpp | 入力ではなく結果の表（パネル）。最後の列は長い文なので、中身に合わせると横に流れる。今の、最後の列が残りを取る形の方が読める |

壁量のダイアログ（WallQuantityDialog.cpp）の 4 つの表は、`setup()` の中で `ResizeToContents` にしてあるので、もう合っている。

## 確かめ

- **新しい GUI テスト** `tests/test_table_columns_gui.cpp`（`sbr_table_columns_gui_tests`）：構造・材料の入力の 8 つのタブを順に開き、見えている表ごとに次を見る。
  - 列の幅が、見出しの字（見出しの余白込み）、セルの字（字の余白込み）、セルの部品の sizeHint より狭くない事。
  - 列の和が表の幅より短くない事（最後の列が残りを取る。右が空かない）。
  - 行を足して長い等級（「JAS 構造用集成材 E95-F315 同一等級構成」）を入れると、その列が広がる事。
  - 物差しは、そのダイアログの字とスタイル。なので表示の倍率によらない。175% と 1 倍（`QT_SCALE_FACTOR`）の両方でパスした。
  - 直す前の形（中身は合わせたが、最後の列は Qt に任せていた途中の版）では「列の和＜表の幅」で 5 つの表が落ちた。テストが空きを見つける事の確かめになった。
- 関係する GUI テスト：
  - `sbr_loads_gui_tests`・`sbr_ventilation_calc_gui_tests`・`sbr_fire_lane_gui_tests`・`sbr_rules_fire_gui_tests`・`sbr_rules_struct_gui_tests`・`sbr_smallfix_gui_tests`：すべてパス。
  - `sbr_gui_tests` の `cornerSiteRoadAndDrainageOnTheScreen`・`jointProductsFromTheScreen`・`structureInputsFromTheScreen`・`steelFloorPostProductsFromTheScreen`：すべてパス。
- コア全件：1230 本、パス 1222・スキップ 8・落ち 0。
- **CI**：run 47203254335（bc92fbb）linux success。1273 本すべてパス（新しい `gui_table_columns` を含む）。
- **実機の 175% 表示の絵**（MCP の `ui_capture`、ブリッジ `sbr-lane-uifix`、架空の例題F を入れた状態）：8 つのタブすべてで字の切れが無く、右の空きも無い事を目で見た。
  - 使用構造材料：`docs/images/uifix/structural_materials_175.png`（「（ほかの部材すべて）」「無等級（防腐処理）」「架空（通し確認用の例題F）」が切れずに出る）
  - 内装材の区分：`docs/images/uifix/interior_materials_175.png`（「規制対象外（F☆☆☆☆など）」の選び）
  - 荷重：`docs/images/uifix/loads_175.png`（部位の長い名前と表の行の選びが切れず、最後の列「値の出典（自分の値の時は必須）」まで横のスクロールなしで出る）

## マージの注意

- 新しいファイル：`src/app/TableColumns.h/.cpp`、`tests/test_table_columns_gui.cpp`。
- `src/app/CMakeLists.txt`・`tests/CMakeLists.txt` に 1 行ずつ足した。
- MainWindow.cpp・CommandApi.cpp は触っていない。
