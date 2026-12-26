# レーン persona5：区切りの点検で出た persona4 の残り（2026-12-20）

依頼：まとめ役（2026-12-20）。所見は共有メモの `cutcheck.md`（区切りの線の短い点検、ビルド e2052a7）の C-3・C-6・C-4。土台：作業ブランチ `be893c13`。ブランチ `lane/persona5`。作業は Opus 5.5。

## 1. 直した事

| 所見 | 何が悪かったか | 直し | テスト |
|---|---|---|---|
| C-3（= N2-01 の残り。審査で止まる） | 提出用の A-36 柱頭柱脚金物算定表（例題 H の 4/4・5/5、G も）の注に「（AI は 壁量の計算の入力 の壁の spec と spec2）。前の形（表の項目の combined）も読める。」と印刷された。persona4 は工程の行の出口にだけ `withoutToolHints` を入れていて、紙の字には入れていなかった | 紙の字を作る所（`paperWords`：紙の字・表のセル・表の注・紙の注は全部ここを通る）でも `withoutToolHints` を通す。注の文は、JSON の鍵（spec・spec2・combined）を AI の括弧の中にまとめた（「（AI は set_wall_calculation の壁の spec と spec2。前の形の表の項目 combined も読める）」）。紙では括弧ごと消える。AI が読む N値計算の結果には今までどおり残る。「壁に 2 つの仕様、または表の combined」は「壁に 2 つの仕様を入れた壁」にした | `Persona5Examples.ThePapersOfBothSetsSayNoAiWordsAndTheApplicationNoAsides`（例題 G・H） |
| C-6（= S-6 の残り） | 提出用の断面図（A-A・B-B）、東・西立面図、道路斜線の検討図（南・北）に「法規の適合は未評価」が残った。sheets3 の断り書きの一覧に、この文が入っていなかった | 断り書きの文を 1 か所（`doc::lawNotJudgedAside()`、SubmissionSet）で作り、断面の高さ制限・立面の道路斜線の 3 か所はそれを使う。提出用の書き換え（`asSubmittedCalculation`）の断り書きの一覧に「法規の適合は未評価」を入れた。同じ種類の残り（cutcheck の S-6 の行）も同じ一覧に入れた：高さ制限の表の「法規適合は未評価」、省エネの表の「適合の判定（審査）ではありません」、基礎の「安全を確かめたものではありません」。どれも文ごと外す（前後の文は残る）。保存用・全部の組・画面は前のまま。「接道は未評価」は一覧に入れていない（オーナーの決め、docs/406 その 9） | 同上（提出用に無い・保存用に有る・「接道は未評価」は保存用に有れば提出用にも有る） |
| C-4（軽い） | 例題 H の容積率 74.78 % が、紙の延べ面積 122.13 m²（各階を切り捨てて足した値）から出なかった（122.13 ÷ 163.35 → 切り上げで 74.77 %）。容積率だけ、切り捨て前の合計 122.144 m² を 1 回切り捨てた 122.14 m² で割っていた | `permitRatioFloorArea`（Schedules）を作った。容積率の算定の延べ面積を、紙が書く値で返す（何も除かない時は延べ面積の紙の値＝各階の和、除く物がある時はその面積の紙の値）。容積率の出口は全部、これを `permitRatioPercent`（sheets3 の決まり：紙の面積どうしを割り、小数第3位を切り上げ）に渡す | `Persona5Ratio.TheFloorAreaRatioIsTheWrittenTotalOverTheWrittenSite`（例題 H） |

## 2. 容積率の出口（C-4 で確かめた所）

| 出口 | 前 | 後 |
|---|---|---|
| 計画概要（A-02）・表紙（A-00）の「建蔽率／容積率」 | `permitRatioPercent(ratioTotal)`（切り捨て前の合計） | `permitRatioPercent(permitRatioFloorArea)` |
| 計画概要の「容積率の算定の延べ面積」の行 | その場で各階を足していた | `permitRatioFloorArea`（同じ値。出し方を 1 つにした） |
| 面積の表（A-20）の容積率の行（`addSiteRatioRows`） | `ratioTotal` | `permitRatioFloorArea` |
| 工程の行「容積率（前面道路の幅員：法第52条第2項）」（persona4） | 生の面積の割り算を小数 2 桁で四捨五入 | `permitRatioPercent(permitRatioFloorArea)`・`permitRatioText` |
| 地区計画の照合（工程の行と表） | 行は `ratioTotal`、表の「計画」の欄は生の割り算（建蔽率も） | 行・表とも `permitRatioPercent`（建蔽率は建築面積、容積率は `permitRatioFloorArea`） |
| 申請書の書式（PermitForms、人が入れた確認済みの面積） | 割り算を小数 2 桁で四捨五入（41.5 ÷ 120 → 34.58 %） | 同じ決まり（小数第3位を切り上げ → 34.59 %）。入れた値をそのまま割る |

- AI の `area_table` の `ratio_floor_area`（生の値）と CSV の書き出しは、紙ではないので前のまま。

## 3. 確かめた事

- 計算テスト済み：
  - 直す前のコード（`be893c13` の src）に新しいテストだけを入れて流し、3 件とも落ちた：
    - 例題 G・H：提出用・保存用の A-36 に「a hint」「a key combined」（4/4、H は 5/5 も）。提出用の A-A・B-B 断面図、東・西立面図、道路斜線の検討図（南・北）に「法規の適合は未評価」。
    - 例題 H：提出用・保存用の表紙・計画概要・面積の表に 74.78 %、74.77 % は 0 か所。
  - 直した後：関係のテスト 45 件（Persona5・Persona4・提出用・GoldenSheets・地区計画・計画概要・面積の表・N値 ほか）全部成功。golden は変わらない（golden は「全部」の組で、変えた字は提出用だけ）。
  - コア全件：1937 件のうち 1916 件成功・21 件スキップ・失敗 0。
  - 例題 E〜N の写し（all／submit／keep）：error 0（§5）。
- GUI 自動確認済み：実表示で GUI テスト 14 本（drawhub・hdraw・district・height2・kanto1〜3・fire_lane・fire_draw_lane・perfdrawings2・drawsmall・gui2・permitspeed・intake_lane）が全部成功。大きい `sbr_gui_tests` は全件は流していない。その中の `permitWordFormsTransferAndEmbedDrawings`・`permitSubmissionReviewFindsModelAndFileCandidates`（申請書の書式の 34.59 %）を実表示で流して成功。
- Windows 実機確認（人の操作）：していない。
- CI：見ていない。

## 4. 変えたテストの期待

| テスト | 前 | 後 | 理由 |
|---|---|---|---|
| test_gui.cpp `permitWordFormsTransferAndEmbedDrawings` | 「34.58 %」 | 「34.59 %」 | 申請書の書式の建蔽率を紙と同じ決まり（小数第3位を切り上げ）にした |

## 5. 結果

例題の写し（`sbr_cli --mcp` で開いて check_drawing_set。保存していない）。比べる元は本体のチェックアウトのビルド（be893c13 の直前、draw3fix の取り込みの前。紙の字は同じ）。紙の枚数と所見は、15 通り全部が元と同じ。

| 例題 | all（枚／警告） | submit | keep |
|---|---|---|---|
| E | 105／0 | 94／0 | 105／0 |
| F | 113／0 | 99／0 | 113／0 |
| G | 123／4 | 101／2 | 123／4 |
| H | 126／1 | 102／1 | 126／1 |
| N | 116／0 | 100／0 | 116／0 |

- error はどれも 0。G の警告 4（南立面図の軒裏の構造が未入力・見付面積算定図の字に線・下屋伏図 2 枚の凡例の見本）と H の警告 1（南立面図の軒裏）は、元のビルドでも同じ。このレーンの変更から出た物ではない。

## 6. 申し送り

- 申請書の書式（PermitForms）の「延べ面積」の候補（`floor_area`・`detail_floor_total`）は、切り捨て前の合計を 1 回切り捨てた値（例題 H なら 122.14 m²）で、紙の延べ面積（各階の和 122.13 m²）と 0.01 違いうる。容積率ではないのでこのレーンでは直していない。`permitTotalFloorArea(document, areas)` にそろえるのが筋。
- cutcheck の残り（このレーンの外）：N3-02（壁から作り直した架構に下屋が無い）、C-1（見付面積が 1 枚に 3 つの値）、C-2（見付面積算定図の凡例）、C-5（2 階 AW1 の符号の置き場）。
