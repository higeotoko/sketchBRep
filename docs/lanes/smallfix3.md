# レーン smallfix3：小さいコードの直しと、例題の入力の不足

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/smallfix3`（main 89a1f50 から。途中で main f8fc676＝permit-gaps・intake・height2・energy2b のマージを取り込んだ）。日付 2026-12-03。

オーナーの声（まとめ役から）：「申請に要る物で足りない物は全部そろったか」「直感的にわかりやすいように」。

## 作った物

### コード

1. **`sbr_cli --open` に日本語のパス**（docs/lanes/region-layers.md の残り 5）：Windows の `argv` は ANSI（CP932）で、コアは UTF-8 のパスを読むので、
   日本語のパスで落ちていた（`0xC0000409`）。
   - `sbr_cli`：引数を `GetCommandLineW` から UTF-8 に直して読む（`tools/cli/main.cpp`、shell32 をリンク）。台本のファイルも `u8path` で開く。
   - `sbr_mcp`：`--open` を `QCoreApplication::arguments()`（Unicode）から UTF-8 で読む（`tools/mcp/main.cpp`）。
   - アプリ本体は前から `QApplication::arguments()` で読んでいて、直す所は無かった。
2. **高度地区の MCP の命令に地域によらない名前**（オーナーがおすすめで決めた）：`height_district_at`・`compare_height_district`。
   - 前の名前 `yokohama_height_district_at`・`compare_yokohama_height_district` は同じ命令として残す（前の台本が動く）。
     説明は新しい名前を先にし、前の名前の説明は「The first name of …, kept so earlier scripts run; use …」で始まる。
   - 表に 1 行ずつ足すのではなく、`withRegionNeutralNames` で同じ処理を別名で足す（処理は 1 つ）。どちらも読むだけ（Effect::Read）。
   - docs/06 の説明を新しい名前に。
3. **`mcpcall.py`・`run_handson.py` の標準出力を UTF-8**（docs/lanes/example-g.md の見つけた事 10）：`run_handson.utf8_console()`（stdout・stderr）。
   `PYTHONIOENCODING` 無しで「²」などを出しても落ちない（cp932 のコンソールで確かめた）。
4. **布基礎の防湿コンクリート（土間）**（例題の入力のために足した。「ソフトの方で足りない物」）：前は `generate_foundation` の布基礎に土間を入れる手段が無かった。
   - `generate_foundation` の布基礎に `damp_proof_thickness`（mm、0・無しは作らない）。立上りの外周の内側を、底盤の上（立上りの下端）から厚さ分だけ埋め、
     立上りの所は抜く（コンクリートを二重に数えない）。部材の種類 `foundation_damp_proof`、名前「防湿コンクリート（土間・計画）」。土台が一周つながっている要（べた基礎と同じ）。
   - 段階8「土台・柱の支え」：鋼製束がこの上に立てば支えあり（`FoundationSupports` のコンクリートの種類に足した）。
   - 段階8「布基礎計画」の行・基礎の画面の数量に「防湿コンクリート」。プレビューの注意に「下の砕石・防湿フィルム・地盤面との高さは確認していない」。
   - **直感的に**：基礎の画面（布基礎）に「防湿コンクリート（土間）の厚さ mm」（0 で作らない。ツールチップに「鋼製束はこの上に立つ」）。べた基礎では隠れる。
     開き直すと入れた厚さが出る。0 に戻すと土間を消す（同じ計画のまま）。
5. **併用の壁は壁に 2 つの仕様**（オーナーの決定 docs/406 その 3 の 5「壁の倍率の表は、一般的な書き方にしてほしい」。まとめ役から足された項目）：
   - 前：筋かいと面材の併用の壁は、壁倍率の表の 1 項目（`combined {brace, other}`）で表していた。
   - 今：表は単体の項目のまま（筋かい 45×90 たすき・構造用合板 など）。壁の行に `spec`（1 つ目）と **`spec2`（2 つ目）** を持つ（告示1100号 第三の書き方）。
     - 筋かいの仕様 1 つと面材等の仕様 1 つ（順は問わない）。筋かい 2 つ・表の併用の項目を 2 つ目に・同じ仕様 2 回・準耐力壁等に付ける、は未評価か断る（理由を出す）。
     - 倍率：筋かいの分（高さ 3.2 m 超の低減は筋かいだけ）＋面材等の分、7 を超える時は 7。N値には実態の値（`brace_ratio`・`other_ratio`、7 で切らない。国住指第147号）。
       N値の表の道（告示1460号 表一・表二）では、筋かいの方の仕様で軸組を決める（前の combined と同じ）。
     - 報告：壁の `spec` は `"spec+spec2"`、`specs` に 2 つ。報告の `table_snapshot` にだけその組の項目（名前「筋かい ＋ 面材」、倍率は和で 7 まで、`combined`）を足すので、
       壁記号・耐力壁仕様一覧・耐力壁の一覧・存在壁量の算定・耐力壁図は 1 つの仕様として読む。入力の表は単体の項目のまま。
     - 前の形（表の `combined` の項目）も今までどおり読む（互換）。新しく作る時は 2 つの仕様の形。
   - **直感的に**：木造 › 木造の壁量... の耐力壁の行に「併用の仕様（2つ目）」の欄（行の右端、初めは「（なし）」。見出しのツールチップに倍率の足し方）。
     選ぶと「仕様確認」が外れる（1 つ目の仕様を変えた時と同じ）。表の併用の項目は 2 つ目の候補に出さない。ヘルプ 05_architecture.md に入れ方。
   - AI：`set_wall_calculation` の説明に `spec2`。`column_n_values` の注記の入れ方も新しい形に。
   - 例題 E・F・G に併用の壁は無い（どれも筋かいだけ）ので、例題の結果は変わらない（E の壁量の計算の仕様：たすき 15・片掛け 6）。
6. **docs/374 にレーンのビルドで例題を流す手順**（見つけた事 11）：下の「確かめ」の通り、docs/374 の `SBR_AI_BRIDGE_NAME` の手順だけでは足りなかった。

### 例題の入力（人と同じ操作。台本と MCP）

| 例題 | 足した物 | どう |
|---|---|---|
| E（配布の .sbr） | LDK の外の扉 AD1（Wall 2）に採光補正係数 1.0・換気 1.6 m² | 隣の開口と同じ根拠（隣地境界線までの水平距離、架空）。換気は開き戸なので全部開く 0.8×2.0。 |
| G（台本） | 主寝室の西の窓（W2_）に係数 1.0・換気 0.9 | 採光の係数を入れる壁の並びに W2_ を足した（ほかの窓と同じ根拠）。 |
| F（台本） | 子供室の南の窓 1650×1100（窓台 900）→ **1650×1200（窓台 800）** | 設計の方を直した（架空の例題なので）。窓の上端 2000 はそのまま。有効面積 1.65×1.20×1.0 = 1.98 m² ≧ 13.25/7 = 1.89 m²。 |
| E・F・G | 布基礎に防湿コンクリート（土間）60 mm | `generate_foundation` の `damp_proof_thickness: 60`（基礎の画面の欄と同じ）。E は今の計画を `replace` で作り直し。 |
| E | 鋼製束の製品「鋼製束（架空）」200〜700 mm | F・G と同じ（permit-gaps で台本に入った物。E の .sbr には入っていなかった）。 |
| E・F・G | 1 階の床（床ツールの床、合板 24、上面 1FL）と床の断熱（押出法ポリスチレンフォーム 3種 65 mm λ0.028 充填、架空）・工法「剛床」 | `create_slab`・`set_insulation`・`set_envelope_inputs`（method rigid。架構の床は根太レスなので）。 |

- E の手順は `tools/examples/example_e_smallfix3_calls.json`（保存先は `{example_e}`）。配布フォルダの前の物は `例題E_通し確認_2026-11-28_採光前.sbr` に残した。

## 確かめ

### 計算テスト済み

- `RegionLayers.HeightDistrictCommandsHaveRegionNeutralNames`（新）：両方の名前が一覧にあり、新しい名前の説明が前の名前に触れて、前の名前の説明が新しい名前を指す、どちらも読むだけ。
  世田谷区の試算のテストを新しい名前にし、前の名前でも同じ答えを確かめた。
- `SmallRules.WallOfTwoSpecificationsAddsTheBracePartAndTheBoardPart`（新）：面材 5.0 ＋ たすき 4.0 を 3.3 m の壁に 2 つの仕様で：倍率 7、brace_ratio 4.0×αh、
  other_ratio 5.0、N値の壁の倍率 4.0×αh＋5.0（表の combined の項目と同じ数）。報告の spec・specs・組の項目の名前、入力の表は単体のまま、壁記号。たすき＋合板 2.7 m で 6.5。
  筋かい 2 つは未評価（理由）、同じ仕様 2 回は断る。
- `FoundationMat.StripDampProofSlabFillsInsideTheStemsAndCarriesAFloorPost`（新）：土間の体積 2.85×1.85×0.06、高さ −200〜−140、床束が土間の上で detected、
  null で消すと同じ計画で土間が無くなる、べた基礎には付けられない、立上り高さ以上は断る。
- コア全件（main の取り込み前）：1160 本（パス 1152、スキップ 8、失敗 0）。取り込み後（e22b68a 以降）：1188 本（パス 1180、スキップ 8、失敗 0）。

### GUI 自動確認済み

- `foundationDialogCreatesAndRegeneratesPlan`（開き直した画面で土間の欄が出て 0、60 を入れて保存に `damp_proof_thickness` と土間の部材）、
  `foundationMatDialogMakesSlabAndPassage`（べた基礎で土間の欄が隠れ、布基礎に切り替えると出る）、`foundationPreviewApplyRejectAndStaleRevision`、
  `foundationSupportsSelectActualPartsAndInvalidate`：4 本パス。
- `wallQuantityInputsComparisonSaveAndStaleModel`（足した）：壁の表が 13 列、2 つ目の仕様の欄が「（なし）」で始まり、構造用合板を選ぶと仕様確認が外れ、
  確認し直すと spec2 が入って 筋かい 2.0＋合板 2.5 = 4.5、spec は「brace_45x90+plywood_n50_150」、「（なし）」に戻すと spec2 が消える。
  ほかに壁量の画面のテスト（leanToLoad・structureInputs・jointProducts ほか）を流してパス。

### CLI（実機の Windows で）

- 日本語のフォルダ・名前（`…\日本語\例題.sbr`、台本 `台本.jsonl`）で `sbr_cli --save` → `--open` が通る（終了コード 0）。

### 例題 E・F・G（MCP、レーンのビルド、`SBR_AI_BRIDGE_NAME=sbr-lane-smallfix3`）

比べの元は同じレーンのビルドで流した main（f8fc676）の台本（E は配布の .sbr をそのまま）。台本の失敗はどれも「作業の復旧」の空振り 1 手だけ（前と同じ）。

| | 図面の点検 | 枚数 | 変わった行 |
|---|---|---|---|
| E | 0 → 0 | 76 → 76 | 段階4 LDK：未評価 → 参考値内（採光 6.71／5.68、換気 3.40／1.99）。段階8：鋼製束の製品 未入力 → 入力済み、布基礎計画に防湿コンクリート 3.829 m³、土台・柱の支え（要確認のまま）支えあり 35 → 51／59。段階9 床・屋根の断熱 1 → 2。段階11・12 の基礎の残り 2 → 1。段階3 の文（換気の面積 1.80 → 3.40㎡、状態は同じ）。段階6 建築面積の注記（1FL に床ができた）。 |
| F | 0 → 0 | 83 → 83 | 段階4 子供室：参考値を外れる → 参考値内（1.98／1.89）。段階8：防湿コンクリート 4.385 m³、支えあり 54 → 66／92。段階9 床・屋根の断熱 2 → 3。段階6 の注記。段階10 の窓の記号 AW3 → AW4（子供室の窓の大きさが変わり別の種類になった）。 |
| G | 0 → 0 | 87 → 87 | 段階4 主寝室：未評価 → 参考値内（採光 2.52／1.42、換気 1.80／0.50）。段階8：防湿コンクリート 4.461 m³、支えあり 73 → 87／103。段階9 2 → 3。段階6 の注記。 |

- ほかの段階・行は変わらない。
- **外皮の入力表の床の行**：例題はどれも仕様基準（`set_energy_route spec`）なので、段階9 の「外皮の入力表」の行は出ない（仕様基準では Web プログラムの入力が要らない、energy1 の決め）。
  `envelope_inputs` で確かめた：床の行は前「LDKの床 … 床ツールの床が無い」が 1 階の室の数（E 2・F 3・G 5）→ 後「Slab 1」1 行、断熱・工法が入り未入力なし。
  残る未入力は土間床等の「土間の高さ」だけ（E 1・F 2・G 2。下の残り）。
- **docs/374 の手順で足りるか（見つけた事 11）**：足りなかった。レーンの build では `SketchBRep.exe`（`build/src/app`）と `sbr_mcp.exe`（`build/tools/mcp`）が別のフォルダで、
  `sbr_mcp` は隣のアプリしか起こさないので「SketchBRep is not running, and it is not next to sbr_mcp to start it」で止まる（docs/412 の直しの後でも）。
  アプリを `SBR_AI_BRIDGE_NAME` 付きで自分で `--ai` で起こしてから流す手順を docs/374 に書いた（まとめ役のステージ・別のレーンのアプリが動いていても、窓口の名前が違えばぶつからない事を、この流しで確かめた）。

### 実機（人の操作）

- まだ（基礎の画面の土間の欄）。

## 見つけた事（直していない）

1. **架構が大引の両端（外周の土台の上）と、内部の土台をまたぐ所に鋼製束を置く**：段階8「土台・柱の支え」の残り（E 8・F 16・G 9 本）は全部これ。
   大引の端は土台に載るのに、`ConstructionFrame.cpp` の床束の並び（`for (int j = area.x0; j <= area.x1; j += 2)`）が端の j にも束を置き、その束が立上りの上 50 mm に立つ
   （製品の調整の外）。直し方：大引の下を土台が通る所（外周の縦の辺 `bayY == 1`、内部の土台 `innerSills`）には束を置かない。
   試しに直すと、計算テスト 3 本（`FrameInteriorSills.GirderOnTheSameLineGivesWayAndLosesItsPostsThere`・`FoundationPads.TwoStoreyHouseCanPlanOnlyMissingRealFloorPostsAndExportFoundationPlan`・
   `FoundationSupports.SharedFramePlaceholdersAndUpperRoutesAreUnassessed`）が「端にも束がある」前提で落ち、例題の束の本数・伏図も変わるので、このレーンでは戻した。
   架構の決め（大引の端に束を置かない）として、まとめ役・オーナーが決める。直せば段階8 の束の行は E・F・G とも埋まる見込み（例題E の .sbr は架構の作り直しが要る）。
2. **段階8 の残りのもう一つ**：2 階の柱（F 10・G 7 本）は「上階・梁上から基礎までの経路は未対応」で未評価（前から。このレーンでは変わらない）。
3. **扉の採光**：採光の面積は開口の幅×高さ×係数で、扉のガラスの部分だけを数える手段が無い（E の AD1・AD2、例題 F・G の掃き出し）。今は扉も全部を数える。
4. **令22条の床の高さの行**：べた基礎（耐圧盤）の時だけ「床下をコンクリートで覆う」として対象外にしている。布基礎の防湿コンクリートも同じ扱いになり得るが、
   e-Gov の本文で「コンクリート…で覆う場合」の読みを確かめてからにする（法の値は一次資料から）。今は布基礎＋土間でも床の高さ 45 cm で照らす（例題は 600 mm で参考値内のまま）。
5. **基礎の断面詳細図**：布基礎の断面に土間を描いていない（`FoundationGround.cpp` の断面は立上り・底盤だけ）。
6. 床の名前が「Slab 1」：外皮の入力表で「1階の床」などの方が分かりやすい。床ツールの床に既定の名前を付けるか、台本で名前を付けるか。

## 残り

0. 併用の壁の 2 つ目：面材と面材（両面に違う面材など）は、今は断る（筋かい 1 つ＋面材等 1 つだけ）。告示1100号 第三は面材どうしの併用も足すので、要れば広げる。

1. 上の 1（大引の端の束）・4（令22条）・5（断面詳細図）。
2. 土間床等の「土間の高さ」（玄関・浴室の室のプロパティ「床の高さ（FL から）」）：E・F・G の外皮の入力表に残る未入力。例題の入力の足し（仕様基準の例題では行に出ない）。
3. 基礎の画面の土間の欄の実機の確認。
4. docs/lanes/example-g.md の見つけた事 10・11 は済み（10：UTF-8、11：docs/374）。docs/06・ロードマップへの反映はまとめ役。

## マージの注意

- `ConstructionWall.cpp`：壁の項目に `spec2`、評価の所（2 つの仕様の倍率）、報告の `table_snapshot` に組の項目（`withCombinedEntries`）。
  `ConstructionNValue.cpp`：筋かいかどうかを 2 つ目からも見る。`WallQuantityDialog.cpp`：壁の表に 13 列目（ほかのレーンが列を足す時は後ろに）。
- `CommandApi.cpp`：命令の表を `withRegionNeutralNames({...})` で包んだ（表の初めと終わりの 2 行）。ほかのレーンが表に命令を足すのはそのまま中に。
  `generate_foundation` の説明、builtinEffect の読む一覧に 2 つ。
- `ConstructionFoundation.cpp`：布基礎の許す項目に `damp_proof_thickness`、`dampProofSlab`、作る所。`FoundationSupports.cpp` のコンクリートの種類、`Schedules.cpp` の数量の名前、
  `FoundationDialog.cpp` の欄。
- 例題 F・G の台本（*.py と *_calls.json）を変えた。json は py から作り直した。例題F の子供室の窓が 1650×1200 になり、記号が AW3 → AW4。
- 配布フォルダの例題E を差し替えた（前の物は `_採光前.sbr`）。
- docs/105_hands_on_checklist_オーナー回答.md・tools/handson/__pycache__ は触っていない。

## CI

- Linux CI（GitHub Actions run 47126860189、cdaa85f）：成功（38 分）。windows のジョブはいつもどおり飛ばされる。
- Linux CI（run 47137623381、aa205e0＝併用の壁の 2 つの仕様まで）：成功。
