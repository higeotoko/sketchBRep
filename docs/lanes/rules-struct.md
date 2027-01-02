# レーン rules-struct：柱頭・柱脚の表の「構造用合板等」の行（A1-3）・換気の P-Q と抵抗の交点（A2-6）

日付：2026-12-02。ブランチ `lane/rules-struct`。番号はマージの時にまとめ役が付ける。
前の記録：docs/lanes/struct2.md（A1-3 の表の道）・docs/lanes/vent3.md（A2-6 の計算書）。調べ物：`docs/research/notice_1100_table_current.md`・`docs/research/ventilation_pq_method.md`。

BIM の約束（docs/90）：GUI と AI が同じ Modeler・Undo の経路（B-01 相当）、入力は 1 回の元に戻す、足りない時は「未評価」で合格にしない。

## 読んだ本文（2026-12-02 に自分で取って読んだ）

| 資料 | 確かめた事 |
|---|---|
| 建研「エネルギー消費性能の計算方法（住宅）」第五章 換気設備 Ver.07（`https://www.kenken.go.jp/becc/documents/house/5_210401_v07.pdf`、pypdf で文字を取り出した） | 5-2：3.8 設計風量の定義（送風機の静圧－風量特性と搬送経路の静圧－風量特性から推定する風量）、3.15 ダクト式＝1 台に合計 1 m 以上のダクト。5-8〜5-9：付録 B.1（最大圧力損失経路の合計圧力損失 Pr を Σqi で求め、運転ポイント（Σqi, Pr）が送風機の曲線より下なら Σqi を設計風量。換気回路網計算法など同等の方法も可）。5-10：B.2 壁付け式（壁貫通管・屋外端末の特性から Pr、（q, Pr）が曲線より下）。5-12〜5-14：付録 D（部材の特性は ΔPd(Q)=aQ^n の累乗近似、表 D.1 試験風量範囲。既定の係数は無い） |
| 平成30年国交省告示第490号の新旧対照表（`https://www.mlit.go.jp/common/001258315.pdf`）p.54〜55 | 告示1460号 表一・表二の字が「(一)項又は(二)項」から「(四)項又は(五)項」に改められている（文字の取り出しの字化けを直して読んだ） |
| 令和6年国交省告示第447号の新旧対照表（`https://www.mlit.go.jp/jutakukentiku/build/content/001753395.pdf`）p.14〜15 | 別表第二 (一) 構造用パーティクルボード・構造用MDF 4.3、(二) 構造用合板 9 mm 以上 CN50 3.7、(三) 構造用パネル 3.7、(四) 構造用合板・化粧ばり構造用合板 N50／NZ50・15 cm 以下 2.5、(五) パーティクルボード 12 mm 以上・構造用パーティクルボード・構造用MDF・構造用パネル（同じ方法）の字。p.38（1460号の改正）は文字が取れず、調べ物のメモの読みのまま |

使わなかった物：直管の摩擦・曲がりの局部損失・指数 n の**公的な係数表**。上の資料にも無く（付録 D は測る方法だけ）、調べ物のメモでも官庁営繕の公開版などに無かった。なので**選べる係数表は作っていない**（値は資料から入れる。注記にそう書いた）。

## 作った物

### A1-3：表一・表二の「構造用合板等」の行

- `jointTableSpec(name, joint_table, 倍率, table2_item)`（`ConstructionJointTable.cpp`、前の `jointTableKindOfSpec` を置き換え）：
  1. 壁倍率の表の仕様の `joint_table`（lath・board・none）は人の判断としてそのまま。board で倍率が 2.5 でない時は注記（`table_way.notes`）。
  2. **仕様の `table2_item`（告示1100号 別表第二の項）があれば、その項で決める**：「4」「5」で倍率 2.5（又は倍率なし）→ 構造用合板等。ほかの項、又は倍率が 2.5 でない（両面張り・組合せ）→ **表に行の無い面材**。
  3. 項が無ければ名前（構造用合板・パーティクルボード・構造用パネル・**構造用MDF／構造用ＭＤＦ**）＋**倍率 2.5** → 構造用合板等。倍率が 2.5 でない（別表第二 (一)〜(三)項の 4.3・3.7 など）→ 表に行の無い面材。倍率が無い → 未評価（理由つき）。木ずりは今のまま。
- 表に行の無い面材の壁がある柱：`table_way.status = "not_applicable"`、`not_applicable_by = "spec"`、理由は「…表一・表二に行がありません（N値計算による）」。表のセルは「**使えない（表に無い面材）**」（3.2 m 超は今のまま「使えない（3.2 m 超）」）。全体に `table_not_applicable_spec`、段階7 の文は「横架材の上端間 3.2 m 超」か「表一・表二に行の無い面材」を分けて書く。
- 見た軸組の欄（`frames`）は、項が分かれば「構造用合板等（告示1100号 別表第二(四)項）」。`table_basis` を今の字（490号で (一)(二)→(四)(五)、447号で別表第一→別表第二、確認日）に直した。
- **組み込みの壁倍率の表 `assets/construction/timber/wall_tables.json` の誤りを直した**：`plywood_n50_150` の注記「告示1100号別表第二(三)」→「(四)」（(三) は構造用パネル 3.7）。`"table2_item": "4"` も足した。版の名前（version）は変えていない（字の誤りの直しで、倍率は同じ）。保存済みの計画の表の写しは、前の字のまま残る（項は注記の字からは読まないので、結果は変わらない）。
- AI：`column_n_values` の説明に `table2_item` と `not_applicable_by`。壁倍率の表の仕様は `set_wall_calculation` の `table_snapshot` の `entries.<id>.table2_item` で入れる。

### A2-6：P-Q と経路の抵抗の確かめ方

- **今の判定はそのまま**（設計風量での機器の静圧 ≧ 全圧力損失 → 足りる）。建研 付録 B の「運転ポイントが曲線より下」と同じ形なので、注記の出典に足した（URL・確認日）。言葉を「最長の経路」→「最大圧力損失経路（屋外端末から送風機を経て室内端末まで。候補が複数なら全部）」に。
- **運転点（交点、参考）**：経路の部分に任意の `exponent`（指数 n、資料の値。0 を超え 4 まで。既定値なし）。全部の部分に n がある時だけ、抵抗 ΣΔP(Q) = Σ 数量 × 1 当たり × (Q/設計風量)^n と P-Q の線（点の間を直線、点の外は読まない）の交点を、点の区間ごとに二分法で求める（`ventOperatingPoint`）。n の無い部分・点の外は「出さない」と理由。**足りる／不足の比べには使わない**。
  - 計算書：経路の部分の名前に「（指数 n 2.00）」、小計の次の行に「運転点（参考）」と風量・静圧（無い時は理由）。送風機の結果の文に「運転点（参考）：79.3 m³/h・87.4 Pa」。
- **壁付けでも屋外端末の損失を入れられる**（建研 付録 B.2）：`ducted: false` で `losses` が直管（壁貫通管）・端末（屋外フード）だけなら、ダクトありと同じ比べ。入れなければ今の開放状態（0 Pa）の比べ。曲がりなどは断る。
- 入力：
  - 画面：室のプロパティ「能力の計算…」の経路の表の最後に「**指数 n（資料の値。空なら運転点なし）**」の列（見出しのツールチップに出典）。入れたそばから下の欄に運転点が出る。OK で 1 回の元に戻す。説明の文に B.2 と n のこと。
  - AI：`set_ventilation_calc` の `losses[].exponent`、読み返し `ventilation_calc` に `operating_flow_m3h`・`operating_pa`・`operating_why`。

## 確かめ

### 計算テスト済み

新しいテスト `tests/test_rules_struct.cpp`（コア 5 本、全部パス）：

- `RulesStruct.TheBoardRowIsItemsFourAndFiveOfTable2`：構造用MDF（半角・全角）・化粧ばり構造用合板 2.5 は構造用合板等。構造用合板 3.7・4.3 は表に行なし（理由に「N値計算による」）。倍率なしは未評価。項「4」「5」は構造用合板等、「2」「6」・項「4」で 5.0 は行なし。joint_table board は人の判断のまま注記つき。組み込みの表の合板が (四)項。
- `RulesStructJoint.TheColumnsOfABoardWallReadTheirRow`：2 階の面材の壁の端の柱。組み込みの合板 2.5 は表一 出隅 (ほ)・隣 (ろ)（前と同じ）、見た軸組に「別表第二(四)項」。構造用MDF 2.5・項 (五) も (ほ)。構造用合板 3.7・構造用ＭＤＦ 4.3・項 (二)・両面 5.0 は「使えない（表に無い面材）」で N 値は計算される。柱頭柱脚金物算定表の最後の列にその字。
- `RulesStruct.TheOperatingPointMeetsTheFansLine`：調べ物の例（50 Pa @ 60 m³/h、n = 2、P-Q (0,150)(60,110)(120,40)(150,0)）で、交点が式の解 Q² + 84Q − 12960 = 0（≈ 79.34 m³/h）と 0.1 以内。判定は「足りる」のまま。n の無い部分・点の外は出さない。n は保存して読み直しても残る。違う n（0・負・5・文字）を断る。
- `RulesStruct.AWallFanMayHaveItsPipeAndHood`：壁付けで損失なしは開放状態、フード 15 Pa で 60 m³/h の静圧 10 Pa と比べて不足、8 Pa で足りる。曲がりは断る。
- `RulesStruct.TheAiAndTheSheetCarryTheOperatingPoint`：AI で n を入れて `operating_flow_m3h` ≈ 79.3、計算書に「運転点（参考）」79.3 の行と「（指数 n 2.00）」、注記に建研の URL・「最大圧力損失経路」・「既定の値は持ちません」。

既存のテストの直し：`tests/test_struct2.cpp`（`jointTableKindOfSpec` → `jointTableSpec`、5 行）、`tests/test_ventilation_calc.cpp`（壁付けで断る例を直管から曲がりに。直管・端末は入れてよくなったため）。

- コア全件：1041 本中 1033 パス・8 スキップ・落ち 0（GoldenSheets も変わらず。golden は取り直していない）。

### GUI 自動確認済み

- 新しい GUI テスト `tests/test_rules_struct_gui.cpp`（別の実行ファイル `sbr_rules_struct_gui_tests`、ctest 名 `gui_rules_struct`）：「能力の計算…」で開いた画面の経路の表が 7 列。送風機と部分 2 つを入れ、n を 1 つだけ入れた時は運転点が出ず、両方に入れると下の欄に「運転点（参考）：79.3 m³/h」と「足りる」。OK で 1 回の元に戻す、n が室に入る、元に戻すで消える。パス（終了コード 0、JUnit XML で failures 0）。
- 既存の `sbr_ventilation_calc_gui_tests` パス。`test gui --match "schedulesAreReadFromTheModel|[Vv]entilation|[Cc]olumn|[Ww]allQuantity|[Pp]ermit"` 14 本パス。

### Windows 実機確認（人の操作）

- まだ。

## 残り

- 壁倍率の表の仕様の `table2_item` は、AI（`table_snapshot`）か組み込みの表でしか入れられない。画面で仕様ごとに項を選ぶ所はまだ無い（壁量の画面の仕様の選択肢のツールチップは注記だけ）。
- 柱頭柱脚金物算定表のセル「使えない（表に無い面材）」の理由の文は、表には出ていない（AI の `column_n_values` の `table_way.reasons` に出る）。
- 真壁（受材・貫）・床勝ち・胴縁の面材の壁が「構造用合板等」の行に入るか（調べ物の未確認のまま）。そういう仕様は、項か joint_table を人が入れる。
- 今の告示1460号の全部の改正を入れた全文は読めていない（490号・447号の新旧対照表で読んだ）。
- 換気：交点は参考値。分岐のある経路の回路網計算（各端末の風量）はしていない。審査機関が運転点の記載を求めるかは未確認。公的な係数表が見つかれば、選べる表にする。

## マージの注意

- 中心のファイルの変更は少ない：`CommandApi.cpp`（`column_n_values`・`set_ventilation_calc` の説明、`ventilation_calc` の読み返しに 4 行）、`tests/CMakeLists.txt`（コアのテスト 1 行・GUI の実行ファイル 1 つ 5 行）。`Schedules.cpp` は触っていない。
- `ConstructionWall.h` の `jointTableKindOfSpec` を `jointTableSpec`（構造体を返す）に置き換えた。ほかのレーンがこの関数を使っていたら合わせる。
- `assets/construction/timber/wall_tables.json` の合板の注記を (三)→(四)、`table2_item` を足した。
- golden（`tests/data/golden_sheets.json`）は変わらなかった（コア全件で GoldenSheets パス）。
- GUI のテストは別の実行ファイル `sbr_rules_struct_gui_tests`（ctest 名 `gui_rules_struct`）。`sbr.py build`・`test gui` の既定には入らない。

## レーンの CI

- run 46805660216（29ec11f。コードは 26e2ed0）：linux **success**（ctest 1061 本全部パス）、windows は skipped（いつもどおり）。26e2ed0 の run 46805639429 は、次の push（間違って入れた Python のキャッシュ .pyc を消すコミット）で取り消し。
