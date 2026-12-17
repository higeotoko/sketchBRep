# レーン persona1a：ペルソナ点検（若手・平屋）の架構・レベルまわりの直し

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/persona1a`（本線 1ffa09fe から）。日付 2026-12-18。
元の所見：ペルソナ点検のメモ persona_1_wakate.md（調べ物のセッションの共有フォルダ）の F-10・F-11・F-12・F-13・F-19・F-22・F-25。
決まり：どの家にも効く決まりで直す（例題だけの手当てはしない）。docs/90 の約束では B-02（基準に付く：架構がモデルの階のレベルに付く）・B-05（どこから見ても同じ物：階が 1 つなら平面図・面積も 1 つ）・B-09（画面と AI が同じ結果：画面の架構も開口を見る）。

## 0. 先に結論

| 所見 | 直した事 | どこ |
|---|---|---|
| **F-10**（審査で止まる）平屋に 木造架構を作成 で、架構が自前の「木造架構 1 1FL」（+624）を足し、地上 2 階・延べ 2 倍・同じ平面図 2 枚 | **新しく作る架構は、モデルの「1FL」（名前がちょうど 1FL のレベル）に乗る**。基礎天端・土台天端はその下へ合わせ（前からある「1FL を渡した時」の決まり）、架構の 1FL・GL を別に作らない。2 階建ての架構はモデルの「2FL」にも乗る。土台と床がモデルの 1FL の下、GL の上に入らない時（1FL が低すぎる）は前のとおり架構の 1FL を作り、「1FL が 2 つになります」と知らせる。架構に 1FL を渡した時（levels.first_fl）はそれが勝つ | `ConstructionFrame.cpp`（生成） |
| **F-11** 架構の窓の初期値がモデルと合わない | 新しく作る時、窓はモデルから始める：通り芯（選んでいなくても、モデルに 1 つだけならそれ）とマス数、階数（モデルの …FL のレベルの数。1 なら平屋）、最上階FL→桁天端（「軒高」「桁天端」の名前のレベル − 最上階の FL）。窓の頭に何から取ったかを書く | `ConstructionFrame.cpp`（`frameStartFromModel`）、`TimberFrameDialog.cpp` |
| **F-12** メニューから作った架構が開口を見ず、開口の中に柱・間柱 | 窓から作る・作り直す時、**開口のある壁を全部 opening_hosts に入れ、開口の中の柱を省く（omit_columns_in_openings）**。AI の frame_from_walls と同じ。段階 3 の直し方の文を画面の言葉に（「木造 › 木造架構を作成・作り直し で作り直すと…」、AI の引数は括弧で） | `TimberFrameDialog.cpp`、`Schedules.cpp` |
| **F-13** 屋根を描くと内壁も屋根まで伸びる | 屋根に合わせる壁の既定は、**屋根の外周の線から 300 mm 以内の壁**（外壁・妻壁）だけ。内部の間仕切りは今の高さのまま。名前を渡せば内壁も合わせられる（`fit_walls_to_roof` の walls、属性の「合わせる」で選んだ壁）。好みの問い：§9 問い 1 | `Modeler.cpp`（`wallsUnderRoof`） |
| **F-19** 寝室の煙感知器が数えられない | 原因は F-10：室は「1FL」(+500)、天井の感知器 (+2900) は「木造架構 1 1FL」(+624) の階に分けられ、別の階と数えられていた。F-10 の直しで階が 1 つになり数えられる（テストで確かめた） | （F-10） |
| **F-22** check_drawing_set のレベルの食い違いの文が自分と食い違う | 1 枚の紙に同じ名前のレベルが 2 つの高さで書かれている時は、「この紙に『1FL』の高さが 2 つ（+500・+624）書かれています。同じ名前のレベルがモデルに 2 つ以上あります」と原因を言う。ほかの紙と比べる文では、自分の紙を相手に数えない | `DrawingSetCheck.cpp` |
| **F-25** 段階 2 の「階（レベル）」がレベルの数を「階」と言う | 「レベル 3 つ（うち階として数える物 1：名前が FL で終わるレベル）」。同じ階の名前のレベルが 2 つ以上ある時（1FL と「木造架構 1 1FL」）は、要確認の行「同じ階のレベルが 2 つ以上」を足す（前に作った架構の家で効く） | `Schedules.cpp` |

## 1. 決まりの中身

### 1.1 F-10：架構がモデルの階のレベルに乗る

- 対象：**新しく作る**架構（作り直しは前のとおり、架構が結び付いたレベルの上で作る）。
- モデルのレベルで、名前がちょうど「1FL」の物があり、架構に levels.first_fl・foundation_top・sill_top・foundation_top（入力）が渡されていない時。
- 床の積み上げ（床組・床板・仕上げ）＋土台のせい＋基礎パッキンをモデルの 1FL から引いた高さ（＝基礎天端）が、GL（モデルの「GL」、無ければ通り芯の高さ）以上なら、levels.first_fl にモデルの 1FL、levels.gl にモデルの GL、2 階建てなら levels.second_fl にモデルの 2FL（1FL より上の時）を入れて作る。架構の入力（manifest）にも残るので、作り直しても同じレベルに乗る。
- 基礎天端が GL+30 cm に届かない時は、前からの文（告示1347号 第一 第3項三号の 30 cm と比べた知らせ）が出る。例：1FL +500、根太レス 24＋仕上げ 12＋床板 0 で積み上げ 84、土台 120、パッキン 20 → 基礎天端 +276（30 cm に 24 mm 足りないと知らせる）。
- 入らない時（例：1FL +150）は前のとおり架構の 1FL を作り、警告「モデルの 1FL（+150）の下に、土台と床（… mm と土台・パッキン）が GL の上で組めないので、架構は自分の 1FL を作りました。階として数える 1FL が 2 つになります。…」。段階 2 にも要確認の行が出る（F-25）。
- 結果に `levels_from_model`（真偽）。
- 前から AI の `frame_from_walls`（M-6）は、名前の末尾でモデルのレベルに乗っていた。メニューの「木造架構を作成」（`generate_frame`）だけが乗っていなかった。

### 1.2 F-11・F-12：窓の初期値と開口

`construction::frameStartFromModel(modeler, 選んだ通り芯)`：`{grid, x_bays, y_bays, storeys, eave_height, opening_hosts, omit_columns_in_openings, notes}`。

- 通り芯：選んだ物、無ければモデルの通り芯が 1 つだけならそれ（2 つ以上なら「選んでから開きます」と書く）。
- 階数：モデルの階のレベル（名前が FL で終わり、空白を含まない＝架構の物でない、地階と言った物を除く）の数が 1 か 2 の時、その数。
- 最上階FL→桁天端：名前に「軒高」か「桁天端」があるモデルのレベルが最上階の FL より上にあれば、その差。
- opening_hosts：開口のある壁（今ある物）。作り直しでは架構が前に持っていた物（消えた壁を除く）と合わせる。開口がある時は omit_columns_in_openings も（架構の入力に前から値があればそれのまま）。

### 1.3 F-13：屋根に合わせる壁

`Modeler::wallsUnderRoof` の既定：屋根の載る高さより下に足があり、**壁の線の中点が屋根の外周の辺から 300 mm 以内**の壁（その階の壁、何階分も通る壁の決まりは前のまま）。外周の内側の壁は入らない。`fit_walls_to_roof` で walls を渡せば内壁も合わせる（前と同じ）。屋根ツールで描いた時・属性の「合わせる」も同じ既定。

## 2. テスト

### 計算テスト済み

`tests/test_persona1a.cpp`（5 件、全部成功）。直す前のコードでは、上の 2 件（架構が自前の 1FL を作る・寝室の感知器 0）と窓の初期値（関数が無い）・屋根（内壁も合わせる）で落ちる中身（直す前のビルドでは流していない。理由は §2.1）。

- **AFrameStandsOnTheModelsFirstFloorLevel**：GL 0・1FL 500・軒高 3200 の平屋（6×4 の通り芯、外壁と間仕切り、寝室と天井の煙感知器、南の窓）に平屋の架構 → 階のレベルは「1FL」1 つ、「木造架構 1 GL」を作らない、土台天端 < 500、基礎天端 < 土台天端、桁天端 = 500＋2700、警告「モデルの階のレベル」。寝室の煙感知器 1。段階 2 は「うち階として数える物 1」、重複の行なし。作り直しても 1FL は 1 つ。
- **AFirstFloorTooLowIsToldNotTaken**：1FL 150 → 階のレベル 2 つ、警告「1FL が 2 つ」、段階 2 の「同じ階のレベルが 2 つ以上」（要確認、「木造架構 1 1FL」の名前）。
- **AGivenFirstFloorLevelWins**：levels.first_fl 700 を渡すと、架構の 1FL は 700。
- **TheWindowStartsFromTheModel**：通り芯・6×4・平屋・2700・南の壁（窓あり）が opening_hosts、間仕切りは入らない。それで作ると段階 3「開口を通る柱・間柱・筋かい」は「入力済み」（無い）。
- **ARoofFitsOnlyTheWallsOnItsOutline**：切妻の屋根の下の壁に間仕切りは入らず、南の外壁は入る。名前を渡すと間仕切りも合わせられる。

前からのテストの直し（既定が変わったので）：`tests/test_roof.cpp` の `WallsUnderRoof.TheLowerStoreysWallsStayAsTheyAre`（6 → 外周の 4、通る壁・低い壁は名前で合わせて前と同じ高さを確かめる。下の屋根は 5 → 4）と `WallsUnderRoof.WhatCannotBeFittedIsRefusedAndNothingChanges`（5 → 4、間仕切りは名前で合わせて 4200 を確かめる）。

コアの全件（4 つに分けて流した、1,821 件）：不合格は上の `WallsUnderRoof` の 2 件だけ（既定が変わった物）。その 2 件を直した後、`WallsUnderRoof.*`・`Persona1a.*` ほか屋根の 25 件を流し直して成功。

### 2.1 GUI（Qt のテスト）

- **流せていない（GUI 自動確認はまだ）。** sbr_gui_tests を offscreen で流すと、架構の窓・屋根・レベルの関数がどれも 240〜300 秒の上限で止まる（`timberFramePreviewApplyLevelsAndUndo`・`timberInteriorSillsFromDialog`・`roofToolDrawsARoofWhoseSizesAreChangedInThePanel`）。**本線 1ffa09fe のビルド（この直しの前）でも `timberFramePreviewApplyLevelsAndUndo` は同じく止まった**ので、このPC の offscreen の問題（CLAUDE.md にも「offscreen では止まる」）とみた。
- 実表示の GUI テストは、ペルソナ点検のエージェントが C:\Apps\SketchBrep のアプリと MCP を使っているので、まとめ役の「空いた」を待っている。流す物：上の 3 つと `timberFloorPostChoicePersistsInRegeneration`・`timberOpeningConflictsRemainVisibleInPreview`・`timberStairwellRegenerationMatchesDialogAndExports`・`timberQuantitiesAndFramingExport`・`lowerRoofIsCutByTheUpperStoreyFromThePanel`・`roofsRunningIntoEachOtherAreJoinedFromThePanel`・`roofFlashingIsPutOnSizedAndTakenOffFromThePanel`・`permitWorkflowShowsGridAndPlanChecks`・`levelsInElevationsAndPlans`・`planLevelCutsAboveAndSillToolDrawsOnSillTop`・`openingToolTellsTheFrameBeforePlacing`。CI（Linux の Xvfb・Windows）でも流れる。
- 窓の変更（`TimberFrameDialog.cpp`）はビルドが通った所まで。窓の初期値と opening_hosts の中身は、窓が使う関数 `frameStartFromModel` をコアのテストで確かめた。
- Windows 実機確認（人の操作）：していない。

## 3. 例題とペルソナの家の前後（写し。保存していない）

`sbr_cli --open 写し 台本`（読むだけ）。前＝本線 1ffa09fe のビルド、後＝このレーン。

| 家 | 前 | 後 |
|---|---|---|
| 例題 E・F・G・H・I・N | レベルは同じ。段階 2「6 階　GL 0　基礎天端 …」 | レベルは同じ。段階 2 の文だけ「レベル 6 つ（うち階として数える物 2：名前が FL で終わるレベル）…」（I は 5 つ・階 1）。段階 3・12 は同じ |
| ペルソナの家（架構の後に保存した物 persona1_step3_final） | 段階 2「8 階　GL 0　GL 0　…1FL 500…1FL 624…」 | 「レベル 8 つ（うち階として数える物 2…）」と、要確認「同じ階のレベルが 2 つ以上：1FL +500・1FL +624」。段階 3 の直し方の文が画面の言葉に。段階 12 の残りが 1 増える（この要確認） |
| ペルソナの家の架構の前（persona1_step1_walls）に平屋の架構を作り直して流した | レベル 8：「木造架構 1 GL 0／基礎天端 400／土台天端 540／1FL 624／桁天端 3324」が足される（1FL が 2 つ） | レベル 6：GL 0・木造架構 1 基礎天端 276・土台天端 416・**1FL 500（モデルの物 1 つ）**・軒高 3200・桁天端 3200。段階 2「レベル 6 つ（うち階 1）」 |

- 例題は架構を先に作り、モデルに「1FL」の名前のレベルが無かったので、F-10 の決まりは効かない（例題のレベル・図面は変わらない）。
- golden は変わらないはず（図面の中身は変えていない。段階 2 の文と、同じ名前のレベルがある時の図面の点検の文だけ）。

## 4. docs/06 に足す行（まとめ役へ）

- `generate_frame`：新しく作る時、モデルに「1FL」（と「GL」「2FL」）のレベルがあり、土台と床がその下・GL の上に入るなら、架構はそれに乗る（levels を渡したのと同じ。結果の `levels_from_model`）。入らない時は架構の 1FL を作り、警告。
- `fit_walls_to_roof`：walls を省くと、屋根の外周の線から 300 mm 以内の壁（外壁・妻壁）だけ。内壁は walls で渡す。
- `permit_checks` 段階 2：「階（レベル）」の文はレベルの数と階として数える数。「同じ階のレベルが 2 つ以上」（要確認）。
- `check_drawing_set` の height_mismatch：1 枚に同じ名前のレベルが 2 つの高さの時は、その原因の文。
- 画面：木造 › 木造架構を作成 の窓の初期値はモデルから（通り芯・マス数・階数・桁天端）。窓から作る・作り直す架構は開口のある壁を見る。

## 9. オーナーへの問い（おすすめの案で進めた）

1. **屋根に合わせる壁の既定（F-13、好み）。** 案 A（おすすめ・今）：外周の壁（外壁・妻壁）だけ。間仕切りは天井高のまま、要る物は選んで「合わせる」。案 B：前のとおり屋根の下の壁を全部。案 C：外周の壁と、壁の型が外壁の物。
2. **モデルの 1FL が低すぎる時（F-10）。** 今は架構の 1FL を作って知らせる（1FL が 2 つ残り、段階 2 で要確認）。案 A（今）：知らせるだけ。案 B：「1FL を +624 に上げます」と聞いて、モデルの 1FL を動かす（壁・室も一緒に）。
3. **基礎天端が GL+30 cm に届かない時（1FL 500 の平屋で +276）。** 今は知らせるだけ（告示1347号の 30 cm は前から知らせている）。床の積み上げか 1FL を見直すのは設計の判断。
4. **レベル編集の初期値（F-09、このレーンでは触っていない）。** 今は新しいモデルで窓を開くと GL 0・1FL 150・2FL 3150。木造の 1FL 150 は低く、F-10 の決まりでは架構が乗れない（1FL が 2 つになる）。1FL の初期値を 500 前後にするか、平屋／2 階建てのひな形にするかを決めてほしい。
