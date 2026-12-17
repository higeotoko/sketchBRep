# レーン bugfix1：今週の取り込みのレビューの直し・実機の通し確認の段 9・法の値の照らし合わせ

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/bugfix1`（作業ブランチの e0e6f53e から）。日付 2026-12-17。
元：今週の取り込みのコードレビュー（2541c04 → e0e6f53e、確実 6・ありそう 2・判断が要る 2）、実機の通し確認（画面操作だけで 2 階建て 1 軒、本線 8c73c80）の段 9 の高 2 件、法の値の照らし合わせの調べ物（壁量・柱・N 値）の違う物 4 件。

方針：どれも、まず落ちるテスト（`tests/test_bugfix1.cpp`、このレーンの家。例題ではない）を書いてから直した。直しは例題合わせでなく、どの家でも効く決まりにした。

## 0. 先に結論

| # | 何が起きていたか | 今（どの家でも同じに効く決まり） | テスト |
|---|---|---|---|
| R1 人通口 | 自動で足した人通口（`auto: true`）を、保存する入力 `inputs.passages` に書き戻していた。同じ入力の呼び直しが「同じ土台の基礎計画があります」で止まる。作り直しで自動の分も「20 個まで」に数える | 自動の分は**計画の記録**（manifest の `auto_passages`）に置き、`inputs` には手で入れた物だけ。照合（unchanged）は自動の分を作ってから、記録どうしで比べる。上限 20 は手で入れた物だけ。古いファイル（自動の分が `inputs.passages` に `auto: true` で入っている）は、読む時に自動の分を入力から外して同じに扱う。基礎伏図の人通口の印・人通口の補強図・基礎・地盤説明書・支えの照合は、両方を読む（`doc::foundationPassageRows`）。配筋・人通口の画面は自動の行を手の行として読み込まない | `AddedPassagesAreKeptApartFromTheInputs` |
| R2 バルコニーの壁 | 東の壁のバルコニー（幅 Y2〜Y3）を、幅の端が Y の通り芯から 300 以内なので「Y2 の壁から +Y へ出る」と読み、通り芯が 2 本無いと要確認で何も作らない | 通りが壁とみなされるのは、**バルコニーの幅の中で、その通りの内側に 2 階の床があり、外側に無い**時だけ（2 階の外周の外へ出ている）。両方の向きを見て、合う方を取る | `ABalconyOnAnEastWallIsCarriedOnMainBeams` |
| R3 跳ね出し梁 | 東西の壁のバルコニーでは X 方向の床梁を延ばすので、D-17 の小梁（幅×150）がそのまま跳ね出し梁になる | **延ばす梁が小梁なら、床梁（大梁）の断面にして `floor_beam_grade` を外す**（符号・名前・拾いも大梁）。架構の結果の大梁・小梁の数も直す | 同上 |
| R4 玄関の戸 2 つ | 同じ土台の通りに玄関の戸が 2 つあると、戸の間の土台は `entrance_cut` が後から付いた `end` だけになり、基礎は 1 つ目の戸の前の土台と 2 つ目の戸の後の土台を組にして、間の土台の下まで立上りを下げる（土台が浮く） | 戸の手前で終わる土台が**その戸の幅**（`entrance_gap_after`、反対側は `entrance_gap_before`）を持ち、基礎は組み合わせずに戸ごとの区間を作る。`entrance_cut` は前のまま書く（前の架構から作った基礎は前の組み方） | `TwoEntranceDoorsOnOneLineEachLowerTheirOwnWidth` |
| R5 BRC-03 | 「いちばん下の階」を筋かいの下端の最小で決めていた。1 階が面材だけ（筋かい 0）の家は、2 階の筋かいが全部飛ばされて BRC-03 が 1 行も出ない | 筋かいの階は**架構のレベル**で決める（筋かいの中ほどが 2FL より上なら 2 階）。レベルが無い時は、筋かいと面材の低い方から | `UpperBracesAreToldWhenTheFirstStoreyHasNone` |
| R6 人通口と柱 | 柱を避ける幅を 105 角（52.5＋50）で決め打ち | 柱の**実際の断面**（その立上りに沿う向きの幅の半分）＋50 で避ける | `AddedPassagesKeepClearOfTheColumnsOwnFace` |
| R7 2 階の大梁 | 「通り芯を 1 本おき」と数で決める。通り芯の間が 1,820 の格子では小梁が 3,640 飛ぶ | **距離で決める**：内側の最初の通り芯、そのあとは前の大梁から 1,820 以内の最後の通り芯。910 の格子では前と同じ線（@1,820） | `SecondaryBeamsSpanNoMoreThanTwoModules` |
| R8 2 階平面の下屋 | 外形の下端が 2FL より下の屋根を全部「下屋」と読み、2 階の上から 1 階の軒まで 1 枚の屋根も切らずに描く | 屋根の平面（縦横の 1/4・1/2・3/4 の点）のどこかが 2 階の床の上にあれば、その階の屋根として前のとおり切る。下屋は 2 階の床の外だけ（`DrawingStoreys.cpp` の 1 か所） | `AOneSheetRoofOverTheUpperStoreyIsNotALeanTo` |
| H9-1 架構チェックの例外 | 「key 'supports' not found」で毎回落ち、不適合だけの表が 0 行。TMB-01 の「開口の上で省いた通し柱の 2 階の部分」の行の `measured` に `supports` が無かった | 書く側：その行にも `supports`（下の受け梁）・`unclassified` を入れる。読む側（`FrameCheckPanel.cpp`）：無いキーは 0／「—」で描き、1 行の失敗で表を空にしない | `FrameCheckRowsWithAPlaceCarryTheirSupports` |
| H9-2 壁から作った架構の重なり | 壁を屋根に合わせた（壁の上端を屋根に合わせる）家では、外周の壁の上端が厚みの中で傾き、箱の上端は内側の面の高さ（屋根の受けの 6,300 より 26 高い 6,326）。壁から架構はそれを桁天端にしたので、桁が垂木の載せ掛けより 26 高く、桁 2 本×垂木の COM-01 が 45〜57 件 | **納まりとして許す重なりではなく、位置のずれ**（垂木欠きの表 `rafter_seat` は、桁の天端が垂木の下端の面に合う時の勾配 × 桁の幅の半分の欠きだけを許す）。壁から架構は、屋根に合わせた壁（`top_roof`）の上端を**壁の芯の所**で読む（芯の縦の線と壁の形の交点）。屋根の受けと同じ 6,300 になり、重なりは 0 | `FrameFromWallsHasNoOverlapOfItsOwnMembers`（実機の家：1 階 7,280×5,460・2 階 4,550×5,460・東に下屋、と総 2 階 7,280×6,370 の 2 軒。直後の check_frame の不適合 0） |

方針（オーナーから任されて慣習で決めた）：

| # | 決まり | テスト |
|---|---|---|
| P1 開口の脇の柱 | 2 階の窓柱・戸の柱（D-1、`opening_post`）には「上階柱」（`upper_column_on_beam`）・`beam_over_opening` を付けず、胴差・床梁にも `carries_column(s)` を付けない（開口の脇の柱が胴差の上に立つのは普通の納まり）。印は構造の管柱で下に 1 階の柱が無い物だけ。梁の荷重の照合（`check_upper_column_beams`）は形から数えるので、開口の脇の柱も今のまま数える | `OpeningPostsAreNoUpperColumnsOnBeams` |
| P2 既定の変わり | 既定は新しい方のまま。架構の記録に `defaults_version`（今 2）を残す。それが無い（前の版の）架構を作り直す時、保存された入力にも今の入力にも無い項目で既定が変わった物（通し柱 `perimeter→key`・2 階の床梁 `grid→main_and_secondary`・大引 `two_modules→module`・床の積み上げ `as_given→standard`・浴室の床組 `false→auto`・屋根の火打 `false→true`・頭つなぎ `false→true`・跳ね出し梁 `off→auto`）を、結果の `defaults_changed`（`items`・`restore_inputs`・`text`）と警告で知らせる。画面は木造架構の窓のプレビューと「壁から架構を作る」のステータスに同じ文。基礎も同じ（`passages_auto` 既定 true、前に戻す入力 `{"passages_auto": false}`。自動で人通口を足した時だけ） | `AFrameMadeBeforeTellsTheDefaultsThatChanged` |

法の値の照らし合わせ（調べ物の指摘。**値と条文は一次資料の本文で確かめた**：令6国交告447号 新旧対照表 https://www.mlit.go.jp/common/001746169.pdf の改正後の欄、国住指第147号 https://www.mlit.go.jp/common/001752270.pdf。どちらも 2026-12-17 に読んだ。縦書きの PDF は pdfminer で取り出し、改行と空白を消して読んだ）：

| # | 本文 | 前 | 今 |
|---|---|---|---|
| L1 準耐力壁等の 1/2 | 告示1100号 第三 第1項第一号（447号 p.8〜9）：「…を乗じて得た数値（以下この号において「必要壁量」という。）。…準耐力壁等…以外のものの長さに当該軸組の倍率の数値を乗じて得た長さの合計は、…確かめられた場合を除き、必要壁量の二分の一以上としなければならない」。必要壁量は第一号（地震）の数値 | 地震と風の大きい方の 1/2 と比べた（風が大きい家で NG が余計に出る） | **地震の必要壁量（`earthquake_m`）の 1/2** と比べる（`ConstructionWall.cpp`） |
| L2 注記の出どころ | 見付面積に乗ずる数値の表は告示1100号 第三 第1項第二号（447号 p.9〜10。同じ第三の第 2 項に「前項第一号の「小屋裏面積」」とあるので第1項） | 図面の注記「壁量計算（令第46条第4項 表3）に使う」 | 「壁量計算（昭56建告1100号 第三第1項第二号）に使う」（`SheetNotes.cpp`。図に出る字なので golden が変わる） |
| L3 N 値の準耐力壁等 | 国住指第147号 第4 3（p.7〜8）：「存在壁量に算入する準耐力壁等の必要壁量に対する割合が各階・各方向いずれも２分の１以下である場合は、柱頭・柱脚の接合方法の検証については、準耐力壁等の壁倍率は０とすることが選択できる」「いずれかで…２分の１を超える場合は、存在壁量に算入した全ての準耐力壁等を含めて接合方法の検証を行う」（二次資料：技術的助言） | いつも 0（1.5 を超える物だけ入れる） | 壁量の行の `semi_m` が、各階・各方向とも地震の必要壁量の 1/2 以下の時だけ 0（1.5 超は入れる）。どこかで超えたら全部入れる。結果に `semi_walls_as_zero`、注記も直した（`ConstructionNValue.cpp`）。どの必要壁量かは通知に書いてないので、L1 と同じ第一号（地震）にした（割合が大きく出る＝入れる側） |
| L4 docs/58 | 告示1100号 別表第二（447号 p.15）：㈢ 構造用パネル、㈣ 構造用合板・化粧ばり構造用合板（N50・15 cm 以下・2.5） | 「告示別表第二(三)の合板仕様は2.5」 | (四) に直した（docs だけ。`wall_tables.json` は (四) で合っていた） |

テスト：`TheHalfRuleOfSemiWallsIsOfTheEarthquakesQuantity`（L1）・`SemiWallsCountInTheNValuesWhenOverHalf`（L3）。

ほか：壁から架構を初めて作った時のステータスの誤字「架構を作しました」を「架構を作成しました」に直した（`src/app/WallFrameUi.cpp` の 1 行、d1775505）。

## 1. 落ちるテスト（直す前）

直す前のコード（src だけ e0e6f53e に戻し、テストはこのレーンの物）で `BugFix1.*` を流した結果：11 件のうち 10 件が落ちた（落ちなかった 1 件は R6 の最初の形で、柱の無い立上りしか通らなかった。壁から作った架構の内部壁の柱の間に、1,615 の人通口がちょうど入る形に作り直した）。

| テスト | 直す前 |
|---|---|
| FrameCheckRowsWithAPlaceCarryTheirSupports | TMB-01 `column_on_beam_over_opening` の行に `supports` が無い |
| FrameFromWallsHasNoOverlapOfItsOwnMembers | COM-01（桁×垂木）45 件（実機の家）・57 件（総 2 階） |
| AddedPassagesAreKeptApartFromTheInputs | `inputs.passages` に `auto: true` の行、`auto_passages` が無い、呼び直しが requires_decision |
| ABalconyOnAnEastWallIsCarriedOnMainBeams | 「バルコニーの幅の中に通り芯が 2 本ありません」で要確認、跳ね出し梁なし |
| TwoEntranceDoorsOnOneLineEachLowerTheirOwnWidth | 1 つ目の区間が 2 つ目の戸の先まで（1,534 長い） |
| UpperBracesAreToldWhenTheFirstStoreyHasNone | BRC-03 が 1 行（対象外）だけ |
| AOneSheetRoofOverTheUpperStoreyIsNotALeanTo | 1 枚の屋根が SeenFromAbove（下屋） |
| SecondaryBeamsSpanNoMoreThanTwoModules | 小梁 3,640 |
| OpeningPostsAreNoUpperColumnsOnBeams | 窓柱 2 本に `upper_column_on_beam`、胴差に `carries_columns` |
| AFrameMadeBeforeTellsTheDefaultsThatChanged | 架構の記録に `defaults_version` が無い（知らせも無い） |

L1・L3 のテストは法の直しの時に足した（前のコードでは L1 は `fail`、L3 は `semi_walls_as_zero` が無い）。

## 2. 確かめ

- 作業ブランチ（6baeb26a：structdraw・draftfix2 の入った物）をこのレーンに merge した（05185691。rebase はしていない）。衝突は無かった。
- `sbr.py build`（既定の全部と各レーンの GUI テスト）：通った。
- コア：merge の前に全件 1,762 件のうち 1,745 合格・スキップ 16・不合格 1（`GoldenSheets.TheDrawingSetSaysWhatItSaidBefore`。差は 1,335 語で、敷地・面積の図などこのレーンが触っていない図が大半（このチェックアウトの golden とビルドがそろっていない）。このレーンの直しによる字の差は見分けていない。golden はまとめ役が作り直す）。merge の後に、関係する組（BugFix1・FloorFound・Posts・OwnerAns1・Foundation*・FrameFix・RoofFrame・LeanTo・WallFrame*・SemiBearingWalls・QuarterBalance・SmallRules・RulesStruct*・GridFrame・SheetNotes*・StructDraw*・DraftFix2*・RebarLoft*・EarthFloor*・UpperFree*・DrawFix2*）203 件：全部合格。merge の後の全件は §2.1。
- GUI：`sbr_gui_tests` の架構チェック・基礎・木造架構・壁から架構・配筋・人通口（`--match 'rameCheck|oundation|imberFrame|allFrame|ebar|assage'`）10 件合格。`sbr_ownerans1_gui_tests` 4・`sbr_gui2_gui_tests` 8・`sbr_wallframe_gui_tests` 6・`sbr_frameinputs_gui_tests` 3・`sbr_rebarloft_gui_tests` 4：全部合格。
- 既に有るテストの直し：`test_floorfound.cpp`（自動の人通口は `auto_passages` に）・`test_ownerans1_gui.cpp`（同じ）。
- 架構チェックの窓（`FrameCheckPanel.cpp`）の読み方の直しには、窓の中だけを試す GUI テストを足していない（`measures()` は窓の中の関数）。書く側の直しをコアのテストで確かめ、窓は全部の行を描くテスト（上の `rameCheck`）が通ることを見た。

### 2.1 merge の後のコア全件

1,773 件のうち **1,757 合格・スキップ 16・不合格 0**（c75c22d2、`GoldenSheets` も合格。merge で入った作業ブランチの golden と、このレーンの直しの後の図面一式が同じだった）。

## 3. 例題の前後（写し。保存していない）

流し方：`tools/examples/example_{f,g,h,i,n}_calls.json` を、画面なしの `sbr_cli --mcp` で頭から流した（`ui_*`・`save`・`open`・`select`・`export_*` は飛ばした。`SBR_AI_BRIDGE_NAME=sbr-bugfix1-lane`）。台本の中の permit_checks（各段階）を全部記録し、最後に `check_frame`・`check_drawing_set`・`check_foundation`。前＝作業ブランチのビルド、後＝このレーン。

前＝作業ブランチ bc6bf000 のビルド（本体のチェックアウト。6baeb26a はその後の docs と golden だけ）、後＝このレーン（同じ作業ブランチを merge した物）。

| 例題 | permit_checks（台本の中の全段階） | check_frame（不適合／未評価／合格／対象外） | 図面の点検（check_drawing_set） | 基礎 |
|---|---|---|---|---|
| F | 同じ | 0／326／1554／85 → 0／292／1546／86 | 同じ（指摘 0） | 人通口 1 か所は `inputs` から `auto_passages` へ。ほかは同じ |
| G | 同じ | 0／233／1724／87 → 0／230／1720／86 | 同じ（指摘 0） | 同上 |
| H | 同じ | 0／355／1572／61 → 0／335／1567／61 | 同じ（指摘 0） | 同上 |
| I | 同じ | 30／95／622／64 → 同じ（COM-02・TMB-02 各 14、BRC-01 2：前からの物） | 同じ（A-08 2・A-10 1・A-12 1・A-14 1・A-45 2・A-52 3：前からの物） | 同上 |
| N | 同じ | 0／274／1468／84 → 0／241／1460／85 | 同じ（指摘 0） | 同上 |

check_frame の差の中身（規則ごと）：

- **TMB-01 の「開口の上で省いた通し柱の 2 階の部分」の要確認が減った**（F 10→5、G 5→2、H 6→1、N 9→5）。2 階の窓柱・戸の柱に「上階柱」の印を付けなくなった分（P1）。その柱は `lower_bearing_found`（受け材あり）の合格になる。例題 F の 2 つ目の架構では、架構の結果の `upper_columns_on_beams` が 17 → 6 本。
- **2 階の床梁が少し減った**（F：大梁の行 9→7、小梁 33→28、床梁 47→39 本）。R7 の距離の決まりで、壁の通りの大梁からも数え直すので、壁の通りのすぐ隣の通り芯には大梁を置かなくなった、とコードから読んでいる（どの小梁も 1,820 以内。910 の格子で壁の通りが無ければ前と同じ線）。それにつれて COM-02・TMB-02 の側面の仕口の未評価、COM-03 の定尺の合格、端の金物（beam_end_plate）が減った。
- H：COM-02・TMB-02 の `long_cantilever` が 1 件ずつ増えていた（まとめ役が見つけた。§7 で直した。直した後は 0 件）。
- 不適合（fail）はどの例題も増えも減りもしない。

壁から作った家（実機の通し確認の段 9 の家と総 2 階）は §0 の H9-2 のテストのとおり、直す前 COM-01 45・57 件 → 0 件（ほかの規則の不適合も 0）。

## 4. docs/06 に足す行（まとめ役へ）

- 床組・基礎の段落（`generate_foundation`）：「自動で足した人通口は、入力でなく計画の記録 `auto_passages`（結果にも `auto_passages`）。`inputs.passages` は手で入れた物だけ（20 個まで）。前の版のファイルの `auto: true` の行は読む時に入力から外す。」
- 柱と通りの段落（posts）：「2 階の窓柱・戸の柱（D-1）には上階柱・受け梁の印を付けない（梁の荷重の照合は数える）。バルコニーは、幅の中で 2 階の外周の外へ出ている通りの壁の物と読む。跳ね出し梁に延ばす小梁は大梁の断面になる。BRC-03 は筋かいの階を架構のレベルで決める。」
- 床組の段落（D-17）：「2 階の大梁は距離で置く（内側の最初の通り芯、あとは前の大梁から 1,820 以内の最後の通り芯）。」
- `generate_frame` の結果：「`defaults_changed`（前の版の架構の作り直しで、新しい既定を使った項目・前の並びに戻す入力 `restore_inputs`・文）。架構の記録に `defaults_version`。`generate_foundation` も同じ（`passages_auto`）。」
- 玄関の戸：「土台は戸の幅を `entrance_gap_after`／`entrance_gap_before` に持ち、基礎はそれで戸ごとに下げる。」
- 壁から架構：「屋根に合わせた壁の桁天端は、壁の芯の所の上端で読む（`from_walls.levels.eave_top` の from は「最上階の外周の壁の上端（芯の所）の低い方」）。」
- 壁量・N 値：「準耐力壁等の 1/2 は地震の必要壁量と比べる。N 値の準耐力壁等 0 は、各階・各方向とも 1/2 以下の時だけ（結果の `semi_walls_as_zero`）。」

## 5. 確認の段階

- **計算テスト済み**：§1・§2。
- **GUI 自動確認済み**：§2（関係する GUI のテスト）。
- **Windows 実機確認（人の操作）**：していない。架構チェックの窓の表が出るかは、実機の通し確認の段 9 の手順でもう一度見てほしい。

## 6. 残り（ほかの担当・次の時へ）

- 壁倍率の表の欠けた行（せっこうボードなど）と、令第43条第2項・第4項は、値を足す仕事が大きいので触っていない（調べ物の「アプリに無い」）。
- 実機の通し確認の段 9 の 9-3（構造の診断の壁量の数字・同じ規則の行をまとめる・MCP の名前）と、ほかの段の指摘は、このレーンでは触っていない（画面の担当）。
- 既定の知らせ（P2）は、記録に `defaults_version` の無い架構みな（今週の版で作った物も）に出る。今週の版で作った物では、出る項目は「新しい既定のまま」で形は変わらない。
- 人通口の補強図・基礎伏図の印は、自動の分も描く（前と同じ）。golden は merge の後の全件で合格した（L2 の注記の図は golden の家に出ていない）。まとめ役の取り込みの後に違えば作り直す。
- 木造架構の窓の「2 階の床梁」のツールチップ（`src/app/FrameWave1Rows.h`）は「1 本おき（@1,820）」のまま（画面の担当の範囲なので触っていない）。架構の結果の文は R7 に合わせて直した。

## 7. 追加：例題H の支えの無い跳ね出し梁（まとめ役の指摘 2026-12-17）

- 起きた事：例題H の check_frame に、COM-02・TMB-02 の `long_cantilever`（`at` [6370, 2730, 3290]、`cantilever` 1308、`back_span` 0、`supports` 空）。中身は南のバルコニーの新しい跳ね出し梁 `balcony/…/beam/6370`。R7 で X=6370 の通り芯に 2 階の大梁が無くなった（壁の通りの大梁から数え直した）ので、バルコニーはその通りに新しい梁を作り、内側の端を「跳ね出しの 2 倍以上奥の最初の通り」（y=2730）に置いた。そこを通るのは小梁（幅×150）だけで、跳ね出し梁の後ろの端の下に受けが無かった。
- 決まり（どの家でも）：バルコニーの新しい跳ね出し梁の内側の端は、**その通り芯を横切る大梁か外周の梁（胴差）がある行**にだけ置く。小梁の行には置かない。そういう行が跳ね出しの 2 倍以上奥に無ければ、受けのある行のうち一番奥（向かいの外周）まで延ばす。途中の小梁は前のとおり、跳ね出し梁で切って側面に納める。大梁の並び（R7）はそのまま。結果として、受けの無くなった通りには、跳ね出し梁が奥の受けまで延びて大梁の役をする。
- テスト：`tests/test_bugfix1_examples.cpp` の `BugFix1/ExampleHouses.NoSecondFloorBeamEndIsHeldByNothing`。例題 F・G・H・N の台本（`tools/examples/example_*_calls.json`）をコマンドの API でそのまま流し（画面・照合・書き出しの段は飛ばす）、2 階を含む床梁のどの端にも、受けの無い端（不適合、または `back_span` 0 で受けも未分類も無い持ち出し）が無いことを見る。直す前（ConstructionFrame.cpp だけ戻した）は H が落ちた（上の 1 か所）。F・G・N は前から通る。直した後は 4 つとも通る。1 つ 50〜60 秒。
- 例題H の前後（前＝bc6bf000、後＝この直し）：check_frame 0／355／1572／61 → 0／342／1570／61（不適合／未評価／合格／対象外）。`long_cantilever` は 0 件。permit_checks・図面の点検は同じ。
- 確かめ：`BugFix1*`・`Posts.*`・`FloorFound.*`・`UpperFree*` の 36 件合格。
