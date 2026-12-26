# レーン framecheck：筋かいの端・まぐさと窓台の受け・壁量と架構の照らし合わせ・1 回で返す成立の照合（M-1・M-2・M-4）

位置づけ：実装のレーン。docs/lanes/framerules.md（調べと決まりの案）の §5.2・§5.3・§5.5.3 を入れた。
オーナーの答え（まとめ役経由、2026-12-11）：「法規に沿って、合理的な対応をして。」 §6 の案は全部おすすめ（A）。
ブランチ `lane/framecheck`（ローカル main の 6b210f0 から。lane/framerules の記録を取り込み済み）。生成（`ConstructionFrame.cpp`）は別レーン framegen の担当なので触っていない。

## 1. 入れた物

### 1.1 check_frame（`ConstructionCheck.cpp`、新しい `FrameBraces.cpp`）

| 規則 | 中身 | 結果 |
|---|---|---|
| **BRC-01**（新） | 筋かいの軸の両端それぞれに、その階を通る柱（平面で柱の断面の中に端がある）と、端が接する横架材（土台・胴差・床梁・桁・小屋梁・大引・梁）があるか | 両端とも柱が無い：fail `brace_without_columns`（**令45条3項**）。片端だけ無い：fail `brace_end_without_column`（**平12建告1460号 第一号**の仕口が作れない）。柱はあるが横架材に届かない：fail `brace_end_without_horizontal`（柱の頭・脚までの mm を出す）。そろえば pass。編集した筋かいは not_evaluated |
| **BRC-02**（新） | 柱のある端で、筋かいの上端が柱の頭（その上の横架材の下端）より上、下端が柱の脚より下に出ていないか | 出ていれば fail `brace_end_past_column`（何 mm 出ているか） |
| COM-02・TMB-02 | **窓台**も対象に足した。まぐさ・窓台の端は、開口の脇の**間柱**（まぐさ受け・窓台受け）との接触も受けとみなす | 端の下に何も無ければ fail `bearing_not_found`（今までのまぐさと同じ） |

- どの fail も、場所（`measured.ends[].at`、世界座標 mm）と「直し方：」を文に入れた。`required` に法の名前と読んだ日。
- 形の確かめだけ。金物・仕口の耐力は評価しない（`assets/construction/timber/checks.json` の BRC-01・BRC-02 の scope にも書いた）。
- 柱と横架材は文書全体から探す（筋かいが別の架構の土台に載っていてもよい）。手で置いた筋かい（`create_member` の role brace）も対象。

### 1.2 壁量（`ConstructionWall.cpp`、check_wall_quantity）

モデルに木造の架構（柱か筋かい。`inputs.frame` があればその中）がある時、筋かいの仕様の壁（spec か spec2 が表の brace の項目）を、その階・その通りの架構の筋かいと照らす。

- **W-2**：架構の筋かいが壁の区間を埋めていなければ数えない（理由「架構に、この区間を埋める筋かいがありません」）。
- **W-1**：区間の筋かいのどれかの端に柱が無ければ数えない（理由「筋かいの端に柱がありません（建築基準法施行令 第45条第3項・平12建告1460号 第一号）：筋かいと場所」）。
- **W-3**：数えなかった壁は理由を持つので、今までの決まりでその階・方向の行が not_evaluated になる（合格にしない）。
- 照らした筋かいは `walls[].frame_braces` に出す。
- 階の当て方：筋かいの下端の高さを 400 mm 以上離れた組に分け、低い方から floors の順（下から）に当てる。
- **架構が 1 本も無いモデル**は今までどおり（人の `verified` を使う）。照らす物が無いため。壁だけで壁量を先に見る使い方を止めない。

### 1.3 成立の照合（`ConstructionDiagnostics.cpp`、check_structure）

`check_structure` の結果に `checks` と `verdict` を足した（今までの `wall_quantity`・`walls`・`markers`・`counts` はそのまま。画面の重ね表示は変わらない）。

- `checks`：全部の行を 1 つの形 `{item, rule, status pass|fail|not_evaluated, reason_code, message, fix, targets, at, count}` で返す。
  - 出どころ：check_frame の全行（BRC・COM・TMB・MOD・NOB・LAT-01 壁量・LAT-02 四分割法 …）、N 値（`column_n_values`）、柱→土台→基礎（`check_foundation_supports`：detected は pass、missing は fail、そのほかは not_evaluated）。
  - 並び：**fail を上に 1 件ずつ**（場所 `at`・直し方 `fix`）→ not_evaluated（規則と理由でまとめ、`count`）→ pass（規則ごとに 1 行、`include_pass: true` なら 1 件ずつ）。同じ状態の中は項目の順（筋かいの端 → 筋かいの高さ → 横架材の受け → 上の階の柱 → 通し柱 → 壁量 → 四分割法 → N 値 → 基礎への支え → 登り梁 → ぶつかり → そのほか）。
  - N 値は接合方法を選ぶ計算で、金物の実物との照合をしていないので、**いつも not_evaluated**（合格と言わない）。
- `verdict`：`{status, fail, not_evaluated, pass, fail_items（項目ごとの件数）, text}`。fail が 1 つでもあれば fail、無くて未評価があれば not_evaluated。

### 1.4 MCP の説明

`check_frame`・`check_wall_quantity`・`check_structure` の説明に上の事を足した（`check_structure` に `include_pass`）。

## 2. 例題での結果（写しを `sbr_cli` で開いた。保存していない）

check_frame の fail（理由ごと）：

| 例題 | BRC-01 両端に柱なし | BRC-01 片端に柱なし | BRC-01 横架材に届かない | BRC-02 | COM-02（まぐさ・窓台の端など） |
|---|---|---|---|---|---|
| E | 0 | 2 | 0 | 0 | 48 |
| F | 4 | 6 | 8 | 1 | 74 |
| G | 0 | 14 | 24 | 1 | 80 |
| H | 0 | 0 | 4 | 0 | 52 |
| I | 0 | 0 | 7 | 0 | 48 |
| N | 4 | 8 | 8 | 1 | 74 |

（筋かいはたすき掛けの 2 本を別に数える。COM-02 は TMB-02 にも同じ数。F の COM-02 は前は 48（まぐさだけ）。窓台を足して 74。床の高さの窓台は土台に載るので pass）

- 「横架材に届かない」は今回初めて見えた。**下屋の桁の下の筋かい**で、筋かいの頭が桁の下端より 28〜40 mm 低い（生成が筋かいの頭を胴差の背で決めているため。framerules §5.1 G-7）。例：例題G の Y1 X2 で筋かいの頭 3232、柱の頭（桁の下端）3260。
- 例題F の「Y1 X6〜X7」は `brace_without_columns`（令45条3項）で先頭に出る。

壁量（check_wall_quantity）：

| 例題 | 数えなくなった壁 | 行（存在の分かっている量 / 必要量） |
|---|---|---|
| E | w4 | 1F X：pass → **not_evaluated**（14.56 / 17.35 m） |
| F | w2・w5・w6・w17・w29 | 1F X **not_evaluated**（21.84 / 23.47）、1F Y・2F Y も not_evaluated |
| G | w18・w19・w24・w25・w28・w42・w43 | 1F X・1F Y・2F Y が not_evaluated |
| H | なし | 全部 pass（今までどおり） |
| I | なし | 今までどおり（荷重が未入力で not_evaluated） |
| N | w2・w5・w6・w17・w29・w30 | 4 行とも not_evaluated |

check_structure の verdict は 6 例題とも fail（先頭の行はどれも BRC-01）。

**golden・例題の期待値**：例題の壁量・照合の件数が変わる。golden（tests/data/golden_sheets.json）はコミットしていない。壁量の表・照合の表が載る紙は、まとめ役が作り直す。

## 3. 確認

- **計算テスト済み**：`tests/test_framecheck.cpp`（例題に依らない小さな架構）5 本。
  - `BraceEndsNeedColumns`：外周の筋かいは pass、内部の通りの筋かい（柱が立たない）は fail（令45条3項）。片端だけ柱を足すと 1460号の行、両端に足すと pass、BRC-02 も pass。
  - `BraceEndPastTheColumnsTopFails`：柱を 200 mm 縮めると BRC-02 が fail。
  - `WallQuantityFollowsTheFrame`：架構が無ければ今までどおり数える。柱の無い筋かいの壁（W-1）・架構に筋かいの無い壁（W-2）は数えず、X の行は not_evaluated。柱を入れると数える。2 本の筋かいで埋めた 2 間の壁も数える。
  - `LintelAndWindowSillNeedSomethingUnderTheirEnds`：まぐさ・窓台の両端が fail、開口の脇に間柱を置くと pass。
  - `StructureCheckPutsTheFailsFirst`：先頭が BRC-01 の fail（直し方・場所 2 つ）、fail → 未評価 → 合格の順、N 値は未評価、柱を入れると BRC-01 の fail が消える、`check_structure` の命令でも返る。
- コアのテスト全件：1546 本中 1535 本合格・11 本スキップ・不合格 0（2026-12-12、このレーンのビルド）。
  - 前からのテストのうち、壁量の壁と架構の筋かいが合っていなかった 4 本を直した（新しい決まりどおりの動き）：
    - `Visual1.WagoyaFrameIsColoured`・`NoboribariFrameIsColoured`、`Loads.TheQuarterBalanceUsesTheSumAndThePersonsValueComesFirst`：架構に筋かいが無いのに壁量の筋かいの壁を数えていた。テストの架構に、その壁の筋かいを足した（Loads は壁を 2000 → 2 間 1820 に）。
    - `TimberWorkflow.ColumnNValuesFollowTheManualsFormula`：架構に無い筋かいの壁は、N 値の手前の壁量で外れるようになった。N 値は「未評価の壁が 1 枚」の理由で partial（`ConstructionNValue.cpp`：壁量で外れた壁があれば evaluated にしない、を足した）。申請の段階7 は今までどおり「要確認」。
  - 途中で直した事：筋かいの階を、最初は「筋かいの下端の高さの組を下から順に floors に当てる」にしていたが、2 階だけに筋かいがある架構で 1 階に当ててしまった。階のレベル（名前が「nFL」）で決めるようにした（無い時だけ前のやり方）。
- GUI 自動確認・Windows 実機確認：していない（画面は変えていない。構造の診断パネルは今までの欄を読む）。CI は待たずに push（まとめ役の指示）。

## 4. 残り

- 生成の直し（framerules §5.1 G-1〜G-7）は framegen レーン。とくに G-4（筋かいの端に柱）・G-5（通し柱を階ごとに省く）・G-7（筋かいの頭を横架材の下端に）で、今回の fail の大半が消える見込み。
- 例題の台本（筋かい・柱・壁量の壁）の直しと golden の作り直しはまとめ役。
- 部材のぶつかり（COM-01）の fail が多い（たすき掛けの筋かいの交差が大半）。令45条4項（たすき掛けの欠込みと補強）として扱い直すのは別の仕事。
- 面材の耐力壁（M-7）、耐力壁を入れる命令（M-5）、壁から架構（M-6）は未着手。
