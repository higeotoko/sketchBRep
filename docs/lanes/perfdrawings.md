# レーン perfdrawings：図面一式を作り直さない（F6・書き出し・AI で 1 つのキャッシュ）

日付：2026-12-11　ブランチ：`lane/perfdrawings`（main 993940b5 から）

元：オーナーの実機確認で一番重い所（F6 を開いて紙が出るまで、例題H で約 3.5 分）。perfscan（調べ）の案 B「図面一式」1〜4。
**図の中身は変えていない**（§4）。例題に寄った作りは入れていない（名前・id・座標での分かれ道は無い）。

## 0. まとめ（例題H の写し、このPC、1 回ずつ）

| 操作 | 直す前 | 直した後 |
|---|---|---|
| 図面一式の PDF を書き出す（1 回目） | 75.3 s | 81.8 / 85.3 / 82.3 s（作るのは同じ。ぶれの内） |
| **何も変えずに 2 回目の書き出し** | **70.6 s** | **0.4〜0.5 s** |
| **書き出した後に F6 を開く**（紙が出るまで） | **90.3 s**（全部できるまで何も出ない） | **0.1 s**（重なりの印まで 0.5 s） |
| **F6 を開き直す** | **97.6 s** | **0.1 s**（印まで 0.6 s） |
| AI の `export_drawing_set`（DXF、アプリで作った後） | 105.0 s | **13.4〜14.6 s**（図は使い回し、紙の割り付けと DXF の書き出しだけ） |
| `export_drawing_set` 2 回目（同じフォルダ＝断る） | **69.9 s 作ってから断る** | **0.0 s で断る** |

前の数字の測り直し 1 回目は、2 回目の書き出しが 182.8 s だった（同じ時に別の重い処理が走っていた様子。採らない）。

## 1. 測り方

- GUI のテスト `tests/test_perfdrawings_gui.cpp`（`sbr_perfdrawings_gui_tests`）の `measure`。環境変数 `SBR_PERFDRAWINGS_FILES` に例題の写し（`;` 区切り）を渡すと、
  開いて、ファイル › 図面一式の書き出し（`MainWindow::saveDrawingSet`、PDF）を 2 回、F6（`sheetLayoutAction`）を 2 回開き（窓が出るまで・最初の紙が出るまで・全部できるまで）、
  AI の `export_drawing_set`（DXF）を同じフォルダへ 2 回。渡さない時は飛ばす（CI では走らない）。
  - 例：`SBR_PERFDRAWINGS_FILES=…\H.sbr QTEST_FUNCTION_TIMEOUT=3600000 sbr_perfdrawings_gui_tests.exe measure -o out.txt,txt`
  - `SBR_PERFDRAWINGS_COMPARE=0` で、最後の「一から作った図との突き合わせ」（§4）を飛ばす。
- 例題H は配布ファイルの**写し**（scratchpad）。保存はしていない。
- 「前」は、このレーンの変更を入れる前のビルド（993940b5）で同じテストを流した数字。

## 2. 原因（コードで確かめた）

1. **キャッシュがばらばら**：`doc::drawingSet` は `spec.cache` がある時だけ前の図（`draw::ViewCache`）を使い回す。ところが
   - F6（`SheetLayoutDialog`）は窓を開くたびに新しいキャッシュを作っていた → 開くたびに一から（約 90〜140 s）。
   - ファイル › 図面一式の書き出し（`saveDrawingSet`）、アプリの `render_drawing_set`、申請書類の照合、省エネ書類の照合は、キャッシュ無し → 毎回一から。
   - AI のキャッシュ（`CommandApi.cpp` の `apiDrawingSetCache`）は別に 1 つ。`export_drawing_set` は使っていなかった。
2. **キャッシュが 1 つの spec しか持てない**：spec（縮尺・紙・まとめ方）が変わると前の図を捨てていた。F6 と AI は spec が違う（地図の絵、表題）ので、交互に使うと互いに捨て合う。
3. **高さの検討を渡すとキャッシュを使わない**：`heightEvidence` / `roadSlant` / `heightStudy` があると素通り（`saveDrawingSet` と F6 は、高さの下書きがあると渡す）。
4. **F6 は全部できるまで何も出さない**：裏の糸で作る間、紙は空。
5. **`export_drawing_set` の同名ファイルの確認が、作った後**：2 回目は 70 s 作ってから断っていた。

## 3. 直した事

1. **アプリで 1 つのキャッシュ** `doc::sharedDrawingSetCache()`（`Schedules.h`）。F6（窓の既定）、ファイル › 図面一式の書き出し・アプリの `render_drawing_set`（`drawingSetSpecFor` で付ける）、
   申請書類の照合（`showPermitSubmission`）、省エネ書類の照合、AI の命令（`apiDrawingSetCache` はこれを返す。`export_drawing_set` も使う）が共用する。
2. **spec ごとに置き場所**（`DrawingSetCache::Entry`、4 つまで、古く使った物から捨てる）。置き場所ごとに鍵（mutex）を持つので、F6 が裏で作っている間も、別の spec の書き出しは待たない。
   - 置き場所の鍵＝縮尺・紙・番号の頭・まとめ方・断面＋**高さの検討（根拠の断面と表、道路斜線、検討の中身）を中身で**（ハッシュ）。
   - 地図の絵（付近見取図）と表題は、図（view）を作る所に入らないので、置き場所ではなく「出来上がった一式」の鍵に入れた。これで AI（地図の絵なし・表題なし）は F6 の図をそのまま使う（105 s → 14.6 s）。
   - モデル・設定（手で動かした字の位置を除く）が前と同じかの見比べは、前のまま（`sameModelForDrawings`）。
3. **F6 を開いた時、前に作った一式をすぐ出す**（`doc::keptDrawingSet`）。
   - モデルが同じなら、そのまま（印も前の物。裏で確かめて入れ替える）。
   - モデルが変わっていたら、**前の一式を「古い図」と印を付けて出しておく**：窓の題に「― 古い図（描き直し中）」、下の行に橙で「【古い図】いま出ているのは前に作った図です。描き直しています…」。描き終わると入れ替わり、印は消える。空の灰色は見せない。
   - 重なりの印（赤丸）は、紙ごとの指紋が同じ紙だけ前の物を出す（作り終わると計算し直した物に入れ替わる）。
   - `SheetLayoutDialog::showingOld()` を足した（テスト用）。
4. **`export_drawing_set` は作る前にフォルダを見る**：同じ番号の頭（`A-` など）の図面ファイル（`<頭><数字>_….dxf` / `.jww`）が 1 つでもあれば、すぐ断る（何も書かない）。LayOut は `<頭>drawings.layout` を先に見る。作った後の名前ごとの確認も、前のまま残した。
   - 振る舞いが少し変わる：前は、名前が 1 つも重ならなければ、古い一式のあるフォルダに新しい一式を足して書けた（番号の混ざった一式になる）。今は同じ頭の一式があれば断る。命令の説明に書いた。

入れなかった物：
- **5. 変わった図だけ作り直す**（モデルを少し変えた後の全部作り直し）は大きいので、次のレーン（perfscan の perf-drawings2）に残す。
- **1 枚だけ描く時に全部作る**（`render_drawing_set` の `sheet`、N で 1 枚 63 s）：今回の作りでは、2 回目からは使い回すので速いが、1 回目は全部作る。1 枚だけ作るには図面一式の組み立て（`drawingSetMade`）を割る必要があり、5 と同じ所なので次のレーンへ。

## 4. 確かめた事

- **図の中身は同じ**：
  - core `SharedDrawingSet`（`tests/test_perfdrawings.cpp`）：共用キャッシュから出した一式が、キャッシュ無しで一から作った一式と、全部の紙の全部の線・字（種類・ペン・座標・字・字の鍵・手で動かした印 など）で同じ。1 回目・何も変えずに 2 回目・壁を動かした後・元に戻した後・spec が 2 つ・道路斜線と高さの検討を渡した時・その勾配を変えた時。
  - GUI `keptSetShownAtOnce`：書き出した後の F6 は、すぐに紙を出し（古い印なし）、それが一から作った紙と同じ。壁を足した後の F6 は、前の紙を「古い図」の印付きで出し、作り終わると印が消えて、一から作った紙と同じ。
  - 例題H：AI の `export_drawing_set` の後、共用キャッシュの一式と、キャッシュ無しで一から作った一式（78 s）を紙ごとに突き合わせた：**112 枚のうち 112 枚が同じ**（番号・名前・線と字）。
- golden：`GoldenSheets` 通過（差なし）。golden は commit していない。
- テスト：下の §5。

## 5. テストの結果（計算テスト済み / GUI 自動確認済み）

- core 全件：1525 件、1517 通過・8 飛ばし（前から）・失敗 0。新しい `SharedDrawingSet` 2 件と `GoldenSheets` を含む。
- GUI：`sbr_perfdrawings_gui_tests` 4 通過（`keptSetShownAtOnce`、例題H の `measure`）。
  f6 3、drawhub 4（1 飛ばし、前から）、hdraw 3、hfinish 3、layout 4、drawsmall 4、kanabakari 5、intake_lane 5、height2 3、
  gui_phase1 の図面一式の 3 件（`aiPicturesOfDrawingsAndWindows`・`combinedHeightShowsLowestSurface`・`schedulesAreReadFromTheModelAndTheirMarksShowOnThePlan`）：全部通過。
- Windows 実機確認：まだ（オーナーの確認待ち）。Linux CI は待たずに push した。

## 6. 残っている重い所

- モデルを少しでも変えると、図面一式は全部作り直す（例題H で 75〜85 s）。F6 は前の図を「古い図」で出しておくので待たずに見られるが、新しい図が出るまでは同じだけかかる。→ 次のレーン（変わった図だけ作り直す）。
- AI の `render_drawing_set {sheet}` の 1 回目は全部作る（N で 63 s）。→ 同じ。
- ファイル › 図面一式の書き出し（F6 の中の PDF ボタンでない、古い入口）は GUI の糸で同期して作る。今は入口が F6（プレビュー）1 つなので、F6 で作った物を書くだけになり、待ちは無い。

## 7. 聞く事

なし。
