# 455 波 1（小屋組・床組と基礎・図の表記）の取り込み（2026-12-16）

docs/453 §4.2 の残り（D-5〜D-28）を「全部つぶす」とした回（2026-12-15 オーナー「潰していこうしっかり」）の波 1。
3 本のレーンを本線に入れた記録。各レーンの中身は `docs/lanes/roofframe.md`・`docs/lanes/floorfound.md`・`docs/lanes/drawlabels.md`。

## 1. 取り込み

| 順 | レーン | 項目 | 先端 | 本線の合流 | 衝突と解き方 |
|---|---|---|---|---|---|
| 1 | lane/roofframe | D-6・D-7・D-14・D-21・D-23 | cc09ab92 | 0227070d | なし |
| 2 | lane/floorfound | D-12・D-13・D-17・D-18・D-24・D-26 | 74706f83 | 9c15b952 | `tests/CMakeLists.txt`（両方残す）・`test_frame_through_columns.cpp` の `beam_end_plate`：床組の 144（D-17 の大梁・小梁）＋小屋の 8（隅の火打梁 4 本×2 端）＝ **152** |
| 3 | lane/drawlabels | D-19・D-20・D-22・D-25・D-27・D-28 | 3906a588 | cd4fc596 | `Drawing.cpp` 2 か所：人通口の字は drawlabels の置き方（`view.bracingMarks`、ほかの字と同じ避け方）を取り、floorfound の `addPassageMarks` を消した（同じ字を 2 度置かないため）。開口の字の区画は drawlabels の「全役割」を取った（roofframe の役割の絞り込み lintel・window_sill・hip_rafter・valley_rafter・rafter_hanger を含む） |
| 4 | （まとめ役） | — | 本記録の commit | — | 下の 2. の 3 件 |

CI（Linux）：roofframe 49709369738 成功、floorfound 49707393856 成功、drawlabels 49710645139 は GoldenSheets だけ失敗（golden はまとめ役が作り直す決まり）。

## 2. 合わせて直した所

- **隅木・谷木の頭文字**：roofframe は roles.json の `mark_prefix` で SG・TG・TK、drawlabels は `ConstructionQuantity.cpp prefix()` で SM・TN を付けていた。roles.json が先に効くので図には SG・TG が出ていたが、`prefix()` の SM・TN は使われない死んだ行で、読む人を迷わせる。`prefix()` も SG・TG・TK に揃えた（テストは SG・TK を見ている）。頭文字そのものはオーナーへの問い（4.）。
- **`RoofFitTest.ALeanToFollowsTheLShapedHipRoof`**：「ほか」の行が 4 以上 → 3。roofframe の D-21（小屋伏図の垂木は屋根面ごとに端の数本だけ、下屋は下屋伏図へ）と drawlabels の D-19（長さの向きに並ぶ垂木を 1 行にまとめない）が重なって 3 行になった。どちらも決まりどおりなので期待値を 3 に。各レーン単独ではそれぞれ 4 以上だった。
- **`verify_portable_mat.py`**：人通口を入れない計画と入れた計画の体積を比べる所で、D-13 の自動の人通口が「入れない」側にも入り、同じ体積になって落ちた。入れない側を `passages_auto: false` にした（台本が見たいのは入力した人通口で立上りが欠けることなので）。
- **docs/06**：generate_frame の入力 `roof_braces`・`bath_floors`・`floor_beams`・`floor_buildup`・`sections.floor_secondary_beam` と結果、generate_foundation の `passages_auto` と結果を 2 段落で。**docs/90 §3** に小屋組・床組・基礎の行（△：画面の入力がまだ無い）。

## 3. 確かめ

- ビルド ok。golden（`GoldenSheets.*`）は落ち、作り直した（`tests/data/golden_sheets.json`）。差は drawlabels の矩計図だけ（1:30 → 1:50、内法高・窓高の書き方、層の名前、寸法の基準の注）。作り直したあと PASS。
- コア：取り込み直後は 1711 PASS・1 失敗（`RoofFitTest.ALeanToFollowsTheLShapedHipRoof`、2. のとおり）。直したあと **1712 PASS**。
- `beam_end_plate = 152`（衝突を解いた値）はコアの全件の中で通った。
- GUI 281 PASS・6 失敗（`GuiPhase1` の `topEdgesCopiedDownDivideTheSides`・`offsetToolOnSolidFace`・`selectionDotsKeepTheMaterialColour`・`selectionOutlineOnOnePlacementOnly`・`paintedFaceFollowsItsMaterial`・`movedObjectsPickWhereTheyAre`）。画面の色を読む・クリックする物で、**3 本のレーンのそれぞれのビルド（取り込み前）でも同じ 4 件が同じように落ちる**。Linux の CI（Xvfb）では 3 本とも通る。このマシンの画面の状態によるもので、取り込みとは関係ないと判断した（docs/453 §2.2 の GUI の揺れに足す）。
- ポータブル版の照合（cd4fc59 の包み）：pads ok（gui 18・失敗 0）、mat ok（2. の台本の直しのあと。slab 2.154615 m³、check_structure passed、目印 41）。結果は `docs/validation/2026-12-16-portable-cd4fc59*.json`。
- 例題 E・F・FB・G・GB・H・N：止まった呼び出しは「作業の復旧」の窓が無い 1 件だけ（いつもの物）。

## 4. 例題（a4323787 → cd4fc596、通しの手順で作り直し）

| 例題 | 紙 | 図面の点検 | permit_checks の変化 |
|---|---|---|---|
| E | 98 → 96 | 0 → 0 | 同じ |
| F・FB | 105 → 103 | 4 → 0 | 人通口 1 → 6、鋼製束 48 → 44、土台・柱 151 → 150、基礎の量 |
| G・GB | 123 → 111 | 4 → 0 | 人通口 1 → 7、鋼製束 50 → 48、梁で受ける柱 9 → 10（土台・柱 159 → 158）、基礎の量 |
| H | 130 → 117 | 15 → 2 | 人通口 1 → 11、鋼製束 30 → 29、べた基礎の量 |
| N | 110 → 107 | 4 → 0 | 人通口 1 → 6、鋼製束 48 → 44、土台・柱 148 → 147、基礎の量 |

- **紙が減った**：部材符号表を図ごとでなく一式で 1 つ（数枚に分けて）にした（drawlabels）。小屋伏図・2 階床伏図は、下屋を下屋伏図に分けた（roofframe D-23）ので 1 枚に収まり、代わりに下屋伏図が増えた。図面リストは 5 枚 → 4 枚。
- **図面の点検**：F・G・N の 4 件（2 階耐力壁配置図・柱頭柱脚金物算定平面図の柱の番号と見えがかり線・文字の重なり）は drawlabels の柱の番号の引出線で 0。H に残る 2 件は配置図の寸法「4,000」と面積の字に線がかかる物で、前からある（波のあとの図面の見直しで扱う）。
- **人通口**：床下の区画が全部つながるまで足した（D-13）。数が多い（G 7・H 11）のは内部の立上りで細かく区切られているため。補強の入力は手で入れた 1 か所だけで、足した物には補強の入力が無い（オーナーへの問い：数と補強）。
- **鋼製束**：浴室（ユニットバス）と玄関の床組を抜いた分だけ減った（D-24・D-12）。
- **土台・柱が 1 減る**：玄関の戸の下で土台を切った（D-12）。G で「梁で受ける柱」が 1 増えたのもその戸の脇。
- **矩計図（golden の家）**：1:30 → 1:50（drawlabels D-25）。縮尺を下げたので golden の重なりの数（線×寸法 20 → 25 など）が増えた。1:50 にするかはオーナーへの問い。

## 5. オーナーへの問い（3 レーンのまとめ）

各レーンの文書の問いを、決める重さの順に並べた（詳しい案は各レーンの文書）。

1. **床の積み上げを既定にするか**（floorfound 問い 1、D-26）：`floor_buildup: standard` を既定にすると 1FL・2FL・軒高・最高の高さが 24 mm 上がり、斜線・高さ制限・階高の数値が変わる。**今は前のまま（as_given）**。法の数値に関わるのでオーナーが決める。
2. **人通口の数と補強**（floorfound 問い 2）：区画が全部つながるまで足す（今。例題で 6〜11 か所）か、点検口からの入り方で減らすか。足した人通口に補強の入力が無いこと（今は手で入れた 1 か所だけ）。
3. **符号の頭文字**（roofframe 問い 4・drawlabels 問い 2）：土台 DD・大引 OB・床束 YT・胴差 DS・桁 KG・小屋梁 KB・小屋束 KT・母屋 MY・棟木 MN・隅木 SG・谷木 TG・垂木掛け TK・火打梁 HU。drawlabels の文書の「隅木 SM・谷木 TN」は本線では SG・TG に揃えた。事務所で使い慣れた記号があれば合わせる。
4. **矩計図の縮尺**（drawlabels 問い 4）：入らない家は 1:50（golden の家）か、1:30 を守り表を別の紙に回すか。
5. **断面の決まり**：隅木・谷木 105×105（roofframe 問い 5）、小梁 120×150（floorfound 問い 4）。決める資料があれば読む。
6. **床の火打**（roofframe 問い 1）：剛床（根太レス）でも出隅に火打梁を入れている。剛床なら要らないとするか。
7. **登り梁のけらば**（roofframe 問い 2）・**G の下屋の垂木掛け**（roofframe 問い 3）：どの絵が正しいか。
8. **ユニットバスの無い洗面・浴室の室**（floorfound 問い 3）、**継手を模型でも分けるか**（floorfound 問い 5）。
9. **図の好み**：垂木を屋根面ごとに端の 4 本（roofframe 問い 6）、混んだ軸組図の符号の引出線（drawlabels 問い 1）、部材符号表を一式で 1 つ（drawlabels 問い 3）。

## 6. 次

- 波 2：柱と通り（D-5・D-15・D-16）と GUI（docs/453 §2.3：耐力壁を外す、耐力壁の面材の選択、壁から架構の古さの表示、no_head の表示）。**この波の新しい入力（`roof_braces`・`bath_floors`・`floor_beams`・`floor_buildup`・`passages_auto`）の画面の置き場所も波 2 の GUI に足す**（直感操作が 1-1）。
- 波 2 のあと：例題の図面を製図の目で見直す（docs/453 の約束）。
