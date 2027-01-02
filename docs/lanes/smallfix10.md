# レーン smallfix10：小さな直し 3 つ

日付：2026-12-10。ブランチ `lane/smallfix10`（main 7aa272f から）。作業フォルダは使い回しの `sketchBRep-lanes/hlast`。
docs/90 の約束：B-02（入力は残り、作り直しで消えない）・B-07（分からない物は言う）・B-09（画面と AI が同じ道 `move_levels`）。

## 1. 直した物

### 1-1 例題 E・F・G の段階9「換気設備の品番」未入力

- **原因**：例題の `set_equipment` の換気の機器に `model`（品番）が無い。段階9 は品番の無い換気の機器を「未入力」と言う（必要換気量の計算の表の「品番 未入力」と同じ）。
- **直し**：docs/406 その 16 の 2 と同じ考え（例題H と同じ）で、品番に「架空の品番（例題）」と書き、出典にも「（品番も架空の品番（例題））」と書いた。
  - F・G：`tools/examples/example_f.py`・`example_g.py` の換気の項に `model`、出典を直し、`example_f_calls.json`・`example_g_calls.json` を台本から書き出し直した（差は各 1 項だけ）。
  - E：`tools/examples/example_e_fan_calls.json`（新）。前の `example_e_*_calls.json` と同じ形：作業の復旧 → `open {example_e}` → `list_equipment` → `set_equipment` → `list_equipment` → `save {example_e}` → 段階9。
    - `set_equipment` は一覧を丸ごと置き換えるので、ほかの 3 つ（給湯・エアコン・照明）は配布の `例題E_通し確認_2026-11-28.sbr` の物をそのまま並べた（読んだだけ。配布ファイルは保存していない）。
    - 換気の項は、その物に `model` を足し、出典を直した。
    - 当てる前の `list_equipment` で、4 つが同じか見られる。

### 1-2 基礎パッキンの厚さを変えたら、レベルも一度に動かす（frameinputs 聞く事 2）

- **原因**：作り直しの架構の高さはレベルに従う（frameinputs の決まり）。そのため、違うパッキンは警告だけになり、先にレベル編集で土台天端を動かす 2 手が要った。
- **直し**：`generate_frame` に `move_levels: true` を足した（`replace` と `inputs.sill_packing` と一緒に使う）。
  - 今のすき間（`framePacking`）との差だけ、この架構の**土台天端と、その上のこの架構のレベル**（1FL・2FL・軒高など）を動かす。動かすのは `construction::levelsForPacking()`。
  - GL と基礎天端は動かない。
  - 階高を保つため、1FL だけでなく上のレベルも同じだけ動かす。動かさないと 1 階の階高が縮む。
  - 動かすのは `set_levels` と同じ `Modeler::setLevels` なので、レベルに付いた壁・床なども一緒に動く。
  - レベルの移動と架構の作り直しを 1 つの元に戻すにまとめた。どちらかが失敗すれば何も変わらない（`beginGroup`／`abortGroup`）。
  - プレビュー（`preview: true`）も、写しの上でレベルを動かしてから作る。結果の `moved_levels [{id, name, from, to}]` で、どれが動くか分かる。
  - `replace` か `sill_packing` が無い時は断る。
- **画面**：木造架構の画面で作り直す時、「基礎パッキンの厚さ」は**今の架構のすき間から始まる**（今までは入力の値）。
  - その下に「作り直す時、土台天端と 1FL・2FL・軒高のレベルも同じだけ動かす」（既定は入り、作り直しの時だけ選べる）を足した。
  - パッキンを変えてプレビューすると、`move_levels` 付きでプレビューされ、適用 → 元に戻す 1 回で戻る。
  - 切ると、今まで通り（レベルはそのまま、警告）。

### 1-3 断面の一覧の「量販で確かめられない」印（frameinputs 聞く事 3）

- **直し**：断面の項ごとに `normative` を持てるようにした（表全体の `normative` の上書き。値は表と同じ market_practice・specification・law・user、違う値は断る）。
  - 間柱 33×105・垂木 50×75 を `specification`（図面の指定・注文寸法）にした。ほかは表の `market_practice` のまま。
- **見え方**：
  - `construction::sectionLabel()`：選ぶ画面の名前が「33×105（図面の指定・注文寸法：量販で未確認）」になる。使う所は、架構の部材の断面の画面（右クリック）・床束・登り梁などの断面の選び。
  - 架構の部材の断面の画面では、項にカーソルを合わせると `note`（出典）が出る。
  - `list_sections` の `normative` は項ごとの値。
- 妻垂木 50×63・JAS 1083 の規格寸法の表は、このレーンでは触っていない。

## 2. 確かめた事

- **計算テスト** `tests/test_smallfix10.cpp`（3 件、例題でない家）：
  - 2 階建ての 4×3 間。パッキン 20 → 30：
    - `move_levels` が無い時は警告。
    - プレビューで `moved_levels` が GL・基礎天端以外の全部で、レベルは動かない。
    - 適用でそれらが +10、すき間 30、警告なし。
    - 元に戻す 1 回で全部戻る。
    - 作り直しでない時は断る。
  - 断面：33×105・50×75 は specification、30×105 は market_practice。名前の印、`list_sections` の項ごとの値。違う値の上書きは断る。
  - 例題：E の新しい手と F・G の calls.json の換気の項に `model`「架空の品番（例題）」、出典に「架空」。
- 既存：コア全件 1,515 本（成功 1,507・skip 8・失敗 0）。**`GoldenSheets` 通過（golden の差なし）**。
- **GUI 自動確認**：
  - 新しい `sbr_smallfix10_gui_tests`：架構を選んで画面 → パッキンは 20 から、チェックが入って選べる → 35 にしてプレビュー → 適用で土台天端 +15・GL そのまま → 元に戻す 1 回で戻る。
  - `sbr_frameinputs_gui_tests`・`sbr_nobori1_gui_tests` 通過。
- **例題F**（台本 `example_f_calls.json` そのまま、このレーンのアプリ `SBR_AI_BRIDGE_NAME=sbr-lane-smallfix10`、保存は scratchpad の写し）：185 手、失敗 0。段階9 に「換気設備の品番」の行が出ない（「設備 入力済み」だけ）。紙 99 枚・`check_drawing_set` 4 件（前の数は控えが無く、比べていない）。E・G・H は流していない（まとめ役）。

## 3. 聞く事

1. パッキンを変えた時に動かすのは、土台天端と**この架構の上のレベル全部**（階高を保つ）にした。頼みは「土台天端と 1FL」だったが、2FL・軒高も動かしてよいか（動かさないと 1 階の階高が変わる）。
2. 例題E の換気以外の機器は、配布の 11-28 の物から写した。配布の .sbr がその後に機器を変えていたら、`set_equipment` で戻ってしまう。当てる前の `list_equipment` で確かめてほしい（まとめ役）。
3. 部材ツール（create_member の画面）の断面の一覧には、印をまだ出していない（架構の表を読む所だけ）。要るか。

## 4. 結果

- コードのコミットと、この記録のコミット（`git log lane/smallfix10`）。push 済み。Linux CI は待っていない。
- Windows 実機確認（人の操作）はしていない。見てほしい所：架構の画面の「レベルも同じだけ動かす」、断面の選びの「量販で未確認」の印。
