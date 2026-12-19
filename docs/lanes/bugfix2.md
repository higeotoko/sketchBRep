# レーン bugfix2：コードレビュー（6036f972..8ad3f01e）の図面一式と点検の分（2026-12-20）

依頼：まとめ役（2026-12-20）。レビューの全件は共有メモ `codereview_1220.md`。このレーンの受け持ちは 1・5・6・7・8・9・13・15・17・22・23・24・25・26。架構（3・4・10・12・16・19）とほか（2・11・14・18・20・21・27・28）は別のセッション。

土台：作業ブランチ `a81f7b20`。ブランチ `lane/bugfix2`。作業は Opus 5.5。

決まり：それぞれ、どの家でも効く決まりで直し、落ちるテストを足した（§2 に、直す前のコードで落ちることを確かめた結果）。

## 1. 直した事

| 番号 | 何が悪かったか | 直し | テスト |
|---|---|---|---|
| 1（最優先） | 提出用の「未完」の数を、紙の全部の字の「未入力」「要確認」から数えていた。いつも出る注（設計内容説明書「入力の無い欄は「未入力」」「…比べ、要確認）。」、面積の表・展開図の注）にもあるので、全部入れた家でも 0 にならず、「未入力が残る時は書き出さない」がどの家でも断る。仕様表の 1 行（内容「未入力（…）」と状態「未入力」）も 2 つに数えていた | 印から数える（`unfinishedWords`、SubmissionSet.cpp）：文（「。」のある字）と「」の中の言葉は数えない。紙の上で同じ行（字の下端が 0.6 mm 以内）は 1 つに数える（未入力が 1 つでもあればその行は未入力） | `SubmitSetRules.TheUnfinishedAreTheMarksNotTheNotes` |
| 5 | `check_drawing_set` の `limit`：言葉の点検が limit 件ある紙では、新しい点検（statement_missing・height_mismatch など）の指摘を捨て、errors・warnings・total にも数えていなかった | 全部の指摘を数え、並べる物だけを limit で切る。error を先に並べる。切った数は紙ごとの `more` | `DrawCheck.TheLimitCutsTheListNotTheCount` |
| 6 | 一式全体の指摘（`kWholeSet`：断面図も矩計図も無い一式の「断面図が 0 面」など）はどの紙にも当たらず消えていた | `model`（一式全体の欄）に出して数える | `DrawCheck.StoreyNamesAreReadAlikeAndTheUnreadAreTold`（一式全体の指摘 height_unchecked が model に出る） |
| 7 | 敷地を越える部分（法第44条）：2項道路の後退部分に出た軒・壁を見落としていた（道路の辺を敷地の辺そのものとしていた） | 道路の辺は、壁面後退の点検（Zoning.cpp `measuredBoundaryLines`、docs/304）と同じく、4 m 未満の 2項道路なら中心線から 2 m の後退線で測る。敷地の中でも後退線を越えた所は道路側の error | `DrawCheck.PartsPastTheSetbackCornerAndInnerCornerAreTold` |
| 8 | 角の外の頂点を、いちばん近い 1 辺（番号の小さい方）にだけ割り振っていた。道路が最後の辺だと、角から出た軒が道路の辺に付かず error が出ない。隅切りの辺も道路でなかった | 頂点が外側の半平面に入り、いちばん近い辺の全部（角なら両方）に、その辺からの垂直距離で付ける。道路の辺 2 本にはさまれた 5 m 以下の辺（隅切り）は道路の辺 | `DrawCheck.ACornerPartIsToldOnBothEdges` |
| 24 | 部材の頂点しか見ていなかった（旗竿地などの凹んだ角を屋根の辺が横切っても出ない） | 頂点と、辺の上の点（100 mm ごと、1 辺 400 点まで）を見る | `DrawCheck.AnEdgeAcrossAnInnerCornerIsTold` |
| 9 | 図面一式の窓で「出す範囲」を変えた後に Ctrl+Z すると、モデルの選びは戻るが、窓の選択欄と書き出しは前の値のまま | 窓が図を作り直すたびに、モデルの選び（drawing_set_purpose）を読み直し、選択欄と書き出しをそれに合わせる（元に戻す・やり直す、AI が変えた時も） | `DrawHubGui::thePurposeChoosesTheSheets`（元に戻すで選びも窓も前の範囲に） |
| 13 | 符号を固定した行（fix_opening_marks）に、品番の違う開口が後から加わっても、mark_over_products（品番の違い）が出なかった | 固定・手入力の符号の行でも、その符号の開口の品番を集め、2 つ以上なら出す | `Persona3a.AFixedMarkOverDifferentProductsIsSaid` |
| 15 | 階の名前が「1階」「1F」だと、図面どうしの高さの比べ（height_mismatch）と延焼の照合（防火設備）が黙って止まっていた | 階の名前の読みを 1 つにした（`storeyOfLevelName`：最後の語の「1FL」「1F」「1階」「１階」）。高さの比べと延焼の階は同じ読み。読めない名前のレベルは一式全体の warning（height_unchecked）、延焼の照合で階が読めない時は model の warning（fire_levels_unread） | `DrawCheck.StoreyNamesAreReadAlikeAndTheUnreadAreTold` |
| 17 | 小屋伏図の勾配の字の読みが、表題欄の日付「2026/10/05」「12/10」に当たり、勾配が無くても structure_missing が出なかった | 表題欄・枠の字は読まない。「n/10」は前後が数字・「/」・「.」でない時だけ | `DrawCheck.ADateIsNotARoofsPitch` |
| 22 | 「未入力」の行を、同じ高さの字なら左右の位置を見ずに同じ行とみていた（左右 2 列の表で、別の表の未入力に当たる） | 同じ表の行（その行の近くに、両方の字の下にかかる表の横線がある）だけ | `DrawCheck.ABlankOfTheTableBesideIsNotThisRows` |
| 23 | 「ただし書」と「令22条」が一式のどこかに別々にあれば、令第22条のただし書とみていた | 1 つの字の中に両方ある時だけ | `DrawCheck.TheProvisoIsReadInOnePlace` |
| 25 | height_mismatch で、同じ枚数どうし（断面図 1 枚と矩計図 1 枚）なら、低い方を正しいとして片方にだけ error を付けていた | 同じ枚数の時はどちらも正しいとせず、両方に相手の高さを書いて出す | `DrawCheck.AHeightTieIsToldOnBothSides` |
| 26 | 凡例の見本の読み：同じ中心の形の重なりをまとめる時、○ の中の ○（◎）も ○ 1 つに読んでいた。見本の「一部」を選ぶ時、形の数と文字列のバイト数を比べていた | まとめるのは □ の中の □ だけ（◎ は「○の中に○」）。一部の見本は形の数で選ぶ | `DrawCheck.ARingInARingIsNotARing` |

## 2. 直す前に落ちることの確かめ

直した `src/` を土台（`a81f7b20`）に戻し（新しい関数 `storeyOfLevelName` だけ「読めない」を返す仮の物を置いてテストを組めるようにした）、足したテストを流した：コアの 12 件が全部落ちた（DrawCheck の 10 件・Persona3a 1 件・SubmitSetRules 1 件）。直したコードに戻して全部通る。9 の GUI のテスト（drawhub）は、直す前は元に戻しても窓の出す範囲が戻らない（読み直す所が無い）ので、確かめは直した後に流した物だけ。

## 3. 残した事・読みの違い

- 22：表の行を「その行の近くに、両方の字の下にかかる表の横線がある」で決めた。図面一式の表（drawTable）は行ごとに表の幅いっぱいの横線を引くので、それで足りる。前からのテスト `DrawCheck.TheStatementsTheRulesAskFor` の作り物の表には横線が無かったので、本物の表と同じく行の下に 1 本足した（テストの書き換え）。
- 1：同じ高さの左右 2 列の表（図面リストの 2 列など）の「未入力」は 1 行に数える（数が少なめに出る側）。印を数えるので、注にしか未入力が無い家は 0 になる。
- 8：「隅切り」は、道路の辺 2 本にはさまれた 5 m 以下の辺とした（入力に隅切りの印が無いため）。
- 15：読めない名前の扱いで、基礎・土台・軒・最高・天井・棟・桁・胴差・小屋・屋根・GL・RFL を含む名前は、階でないレベルとして warning にしない。
- 7：後退線の幅は、壁面後退の点検と同じ（道路の種類に「2項」があり幅 4 m 未満の時、中心線から 2 m）。法第42条第2項のがけ側の片側後退などは見ていない（Zoning と同じ）。

## 4. 確かめた事

| 段階 | 内容 |
|---|---|
| 計算テスト済み | コア全件 1848 件成功・20 件飛ばし・失敗 0（GoldenSheets も成功、golden は変わらず） |
| GUI 自動確認済み | 実の画面で `sbr_drawhub_gui_tests`（9 の元に戻すを含む、5 件・1 件飛ばし）・`sbr_f6_gui_tests` 3・`sbr_layout_gui_tests` 4・`sbr_persona3a_gui_tests` 3・`sbr_intake_lane_gui_tests` 5・`sbr_fire_lane_gui_tests` 3・`sbr_fire_draw_lane_gui_tests` 3・`sbr_rules_fire_gui_tests` 3・`sbr_persona1b_gui_tests` 10。全部成功 |
| Windows 実機確認（人の操作） | まだ |
| CI | 見ていない |

例題の写し（`sbr_cli --mcp`、構造の確かめ方＝仕様規定をメモリで入れた。保存していない）、`check_drawing_set`：

| 例題 | 全部（紙・error・warning） | 提出用 | 保存用 |
|---|---|---|---|
| E | 105・0・1 | 95・0・0 | 105・0・1 |
| F | 113・0・1 | 100・0・0 | 114・0・1 |
| G | 124・0・2 | 102・0・1 | 124・0・2 |
| H | 127・0・1 | 103・0・1 | 127・0・1 |
| N | 117・0・5 | 101・0・0 | 117・0・5 |

- error 0。warning の中身：
  - **legend_sample_differs（26 の直しで新しく見えた物）**：E・F・G の小屋伏図「○の中に□の中に○」、N の小屋伏図（桁の高さ）「○の中に○」。小屋伏図で、柱の記号（通し柱の ○□）と小屋束の ○ が同じ点に重なって描かれている（前は ○ の重なりを 1 つに読んで見えていなかった）。点検の文どおり「記号が重なっていないか確かめる」物で、図の描き方（このレーンの外）の問い。
  - G・H の statement_missing（立面図の軒裏の構造が未入力、warning）と N の legend_sample_unused 4 件は前から（drawcheck の点検）。
- small_text が前より減ったのは、本線の取り込み（ほかのレーンの直し）による。
- コード `5ce9abc6`。

## 5. まとめ役への申し送り

- 小屋伏図で小屋束と柱の記号が重なる件（上の legend_sample_differs）：小屋束を柱の上に置かない、または記号をずらす・凡例に重なった形の見本を足すかは、図の描き方の担当で決める。
