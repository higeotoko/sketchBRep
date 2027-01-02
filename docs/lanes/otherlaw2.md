# レーン otherlaw2：許容応力度計算が要る規模は判定の範囲外、構造の確かめ方の道（2026-12-21）

依頼：まとめ役（2026-12-21）。otherlaw1 の続き。土台は lane/otherlaw1 の先 `b1503c26`。ブランチは `lane/otherlaw2`。作業は Opus 5.5。

オーナーの答え（otherlaw1 の聞く事について）：「許容応力度が必要になるからでしょ。いずれ許容応力度を組み込もうと思っているから、一旦範囲外でいいけどルートは残しておきたいね」。

## 1. 一次資料（e-Gov 法令 API v2、2026-12-21 に読んだ）

建築基準法 第20条第1項。版は `325AC0000000201_20261124_508AC0000000023`、2026-11-24 施行。

- 第二号：高さが六十メートル以下の建築物のうち、「木造の建築物（地階を除く階数が四以上であるもの又は高さが十六メートルを超えるものに限る。）」。
- 第三号：「第六条第一項第一号又は第二号に掲げる建築物（木造の建築物にあつては、地階を除く階数が三以上であるもの又は延べ面積が三百平方メートルを超えるものに限る。）」。
  - その構造方法は、第三号イ「構造耐力上主要な部分ごとに応力度が許容応力度を超えないことを確かめることその他の政令で定める基準に従つた構造計算」で確かめる。

## 2. できた事

- **規模の行**：照合の範囲に「規模（建築基準法 第20条第1項）」を足した。
  - 木造で地上 3 階以上・延べ 300 m² 超（第三号）、地上 4 階以上・高さ 16 m 超（第二号）は「**判定の範囲外**（許容応力度計算が要る）」。
  - 値の取り方：
    - 地上階数：計画概要の地上階数とモデルのレベル（…FL）の大きい方。
    - 高さ：計画概要の最高の高さとモデル（地盤面から）の大きい方。
    - 延べ面積：面積の表。
  - 地階と準耐火・耐火は範囲内のまま（SketchBRep が照らす）。
- **構造の行は参考だけ**：範囲外の時は、壁量・四分割・N値・柱の小径・横架材が「参考」だけを言う。OK・NG・参考値内・規定外は言わない。
  - 申請図の工程の 7（耐力壁・N値・柱の小径）：全部の行を「参考」にし、先頭に行「構造の確かめ方（建築基準法 第20条）」を足す（状態：判定の範囲外、法第20条の号と理由）。
  - 工程の 8：横架材の 2 行だけ「参考」。
  - 図面一式の表：「照合」「判定」「令43条1項」「令43条6項」の欄を「参考（範囲外）」にし、最初の注に法第20条の一文を書く。
    - 対象の表：壁量計算表、四分割（側端部分）、柱頭柱脚金物算定表、横架材の検討表、構造詳細図（柱の小径・有効細長比）。
  - check_structure：pass / fail を "reference" にし、元の値は app_status に残す。verdict も reference にして、法第20条の一文を返す。構造の診断の窓は「参考（判定しない）」と灰色で出す。
- **構造計算書の記録（道を残す）**：
  - 記録するのは、名前・番号（title）、作成者（by：構造設計者・登録）、日付（date）。title と by の両方が要る。構造設計者の書類から人が写す。アプリは入れない。
  - 入れると道は「構造計算書」になる。構造の行は「構造計算書による（入力どおり）」、表の欄は「参考（構造計算書）」。計算書の中身は照らさない。
  - 規模の行は「入力どおり」になり、照合の範囲の判定から外れない。
- **コードの道は 1 か所**：`doc::StructureRoute`（OtherLaws.h）と `doc::structureRoute(document)`。
  - 値は `WallQuantity`（壁量の道）、`CalculationAttached`（構造計算書）、`AppAllowableStress`（アプリの許容応力度計算：まだ出さない）。
  - 構造の照合の出口は `StructureRouteState::reference()`・`rowState()`・`cellWord()`・`sentence()` だけを読む。
  - 出口は `permitChecks`（工程 7・8）、`scheduleTable` の 7・9・15・20、`columnTable` を図面一式に入れる所、`structuralDiagnostics`（check_structure）。
  - **後のレーンは、`AppAllowableStress` を返す条件（例：アプリの計算をした・人が選んだ）と、その道の行・表を足すだけ**でよい。出口は reference() で分かれている。
- **画面**：申請 › その他の申請・届出と照合の範囲（otherlaw1 と同じ窓）。照合の範囲に規模の行、その下に「添付する構造計算書」の 3 つの欄。OK で Undo 1 回。
- **MCP**：`other_laws` の `set.structure_calc`（{title, by, date} か null）。返す物に `structure_route`（route・needs_calculation・clause・reasons・measured・calculation・text）を足した。check_structure にも `structure_route`。

## 3. 決めた事（おまかせの分）

| # | 問い | 決めた事 | わけ |
|---|---|---|---|
| 1 | 階数・高さの値の出どころ | 計画概要の値とモデルの値の**大きい方**（片方しか無ければそれ） | はじめは計画概要を先にした。例題H の写しを 3 階にした時、計画概要の「地上階数 2」が残っていて範囲内のままだった。違いで範囲が小さく見えないよう、大きい方を取り、どちらから取ったかを書く（「モデルのレベル（計画概要の地上階数 2 より多い）」） |
| 2 | 構造計算書の記録の置き場 | otherlaw1 の記録（計画概要の other_laws）の `structure_calc` | 照合の範囲と同じ窓・同じ Undo |
| 3 | 計画概要の「構造の確かめ方」（仕様規定・構造計算）との関係 | 自動では書き換えない | 人の選び。構造計算書を記録したら「構造計算」を選ぶよう、窓の注で促すのは残り |
| 4 | 生の計算の道具（check_wall_quantity・column_n_values・check_beams・check_frame） | 値はそのまま（計算機として） | 判定の言葉を出すのは、申請の行・図面の表・check_structure。生の道具は残り（§5） |

## 4. 確かめた事

### 計算テスト済み

- 新しいテスト `tests/test_otherlaw2.cpp`（3 本、MCP の道だけで書いた）：
  - `ASmallHouseKeepsTheWallQuantityRoute`：例題H（2 階・122 m²）は壁量の道のまま。工程 7 に「構造の確かめ方」の行は無く、壁量計算表の照合も元の言葉。
  - `ThreeStoreysNeedAnAllowableStressCalculation`：計画概要の地上階数を 3 にすると第三号で判定の範囲外。
    - 工程 7 は先頭が「構造の確かめ方」（判定の範囲外、第20条第1項第三号）で、ほかは全部「参考」。工程 8 の横架材も「参考」。
    - 壁量計算表の照合は全部「参考（範囲外）」で、最初の注に法第20条。
    - check_structure は reference（pass / fail が無い）。check_drawing_set は errors 0 で、check_scope_out が出る。
    - 高さ 16.5 m にすると第二号。
  - `ARecordedCalculationIsPrintedAsEntered`：作成者の無い記録は断り、何も変えない。名前と作成者を入れると道は calculation_attached。行は「構造計算書による（入力どおり）」、表は「参考（構造計算書）」。Undo 1 回で戻る。
- 直す前（土台 `b1503c26` に新しいテストだけを入れた物）：3 本とも落ちた（structure_route が無い、structure_calc を断る）。
- core 全件（大きい方を取る直しの前の形）：1978 通過・21 スキップ・1 落ち。落ちたのは `FrameCheck.WallQuantityFollowsTheFrame`（テストの途中で 0xc0000005）。
  - このテストは check_wall_quantity と部材の削除だけで、このレーンの道を通らない。
  - 一つだけ回すと FrameCheck・OtherLaw2 の 24 本が通過。
  - 全件の 2 回目（コミット `4c17b1e4` の形）：**1979 通過・21 スキップ・落ち 0**（FrameCheck も通過）。1 回目の落ちは再現しなかった。
- OtherLaw1・OtherLaw2・McpThick：14 本通過。

### GUI 自動確認済み（Windows の実表示）

- `otherLawsDialogRecordsTheStructuralCalculation`（新しい）：
  - 窓に規模の行と構造計算書の 3 つの欄がある。
  - 名前だけで OK すると断る（Undo の段は増えない、道は壁量の道のまま）。
  - 名前と作成者で OK すると、段が 1 つ増えて道は構造計算書になる。Undo で戻る。
- 一緒に通過：`otherLawsDialogRecordsInOneStep`、`projectOutlineDialogGivesTheItems`、`structureDiagnosticsOverlayIsReadOnlyAndClearsOnEdit`、`structureInputsFromTheScreen`。
- 新しい GUI テストは直す前には回していない。GUI の全件はローカルでは回していない（CI を正とする）。

### 例題の写し（sbr_cli、保存しない）

- E〜H はそのまま。どれも壁量の道で、規模は範囲内（例：H は地上 2 階・高さ 7.98 m・延べ 122.14 m²）。
  - 紙の数・errors・warnings は otherlaw1 の先と同じ。
  - 紙の数（all / submit / keep）：E 111 / 124 / 130、F 119 / 132 / 138、G 129 / 142 / 148、H 136 / 145 / 155。
  - errors は全部 0。warnings は E 20、F 11、G 14、H 10。
- 例題H の写しを 3 階にした（レベル 3FL を足し、2 階を copy_storey で上へ写した）：
  - 規模の行は「地上 3 階（モデルのレベル（計画概要の地上階数 2 より多い））・高さ 10.92 m・延べ 175.14 m²」で判定の範囲外（第三号）。
  - 工程 7 は「判定の範囲外」と「参考」だけ。工程 8 の横架材は「参考」。check_structure は reference。
  - 構造計算書を記録すると、工程 7 は「構造計算書による（入力どおり）」と「参考」だけになり、規模の行は「入力どおり」。
  - この写しの check_drawing_set は errors 3。中身は断面図 A-29 と東・西立面図 A-32・A-34 の字の重なり（「高度地区」「道路境界線」が斜線の字と重なる）。2 階を写して建物が高くなったための重なりで、このレーンの変更から来た物ではない。
- 例題H の写しで、計画概要の地上階数だけを 3 にした（形は変えない）：
  - 判定の範囲外（第三号）。errors 0、warnings 10。
  - 紙の数は all 136 → 138、keep 155 → 156（構造の表の最初の注に法第20条の一文が入り、表が次の紙に送られたため）。submit は 145 のまま。

### Windows 実機確認（人の操作）

していない。

## 5. 残り

- **後のレーン（オーナーの「いずれ許容応力度を組み込む」）**：
  - `StructureRoute::AppAllowableStress` を返す条件（アプリで計算した時）を `structureRoute()` に足す。
  - その道の行・表を作る。今は reference() が真になり、構造の行は「参考」になる。後のレーンは、その道で自分の判定を出す分岐を足す。
- 生の計算の道具（check_wall_quantity・column_n_values・check_beams・check_upper_column_beams・check_frame の LAT 行）は pass / fail を返したまま。AI が判定の言葉として使わないよう、`structure_route` を足すのが次。
- 画面の残り：壁量の窓（WallQuantityDialog の「適合」「不適合」）、架構の確認の窓（FrameCheckPanel の「満たす」）、柱の N値の行（PanelFrameRows の「照合：NG」）、重ねて見せる（Overlays の色）は、範囲外でも元の言葉のまま。
- 柱頭柱脚金物算定平面図の「柱頭NG」の印、仕様表（structuralSpecTable の状態欄）は元のまま。
- 構造計算書を記録した時、計画概要の「構造の確かめ方」を「構造計算」にするよう窓で促すこと（今は人が選ぶ）。
- copy_storey で高くした写しの、立面・断面の字の重なり（上の errors 3）。このレーンの外。
- golden は触っていない（範囲外の建物でだけ表の注が変わる）。
