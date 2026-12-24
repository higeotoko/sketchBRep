# レーン codereview2：夕方から取り込んだ変更のコード点検

日付：2026-12-24　ブランチ：`lane/codereview2`（`origin/lane/base476` の 3e868c08 から）
範囲：`git diff a17d44b2..3e868c08 -- src tests tools`（`src` は 196 ファイル、＋14,753／−1,518 行）。

**読むだけの仕事。ビルドもテストの実行もしていない**（この PC が混んでいるため）。下の「確か」は、呼ぶ側から結果までコードを追って起きると分かった物で、動かして見た物ではない。直した物も、組めるか・テストが通るかは**未確認**（まとめ役の一括ビルドで確かめる）。

進め方：領域を 5 つ（法と敷地・構造・図面・命令と書き出し・画面と造作）に分けて subagent に読ませ、出た物をまとめ役でない私が 1 件ずつコードを追い直した。設定の並び・図の鍵・マージの傷み・MSVC の書き方は私が見た。

## 1. 直した物（確か。未ビルド）

「テスト」の番号は `tests/test_codereview2.cpp`（`CodeReview2.*`、13 本）。— はテストを書いていない物。

| # | 起きる事（直す前） | 場所 | 直し方 | テスト |
|---|---|---|---|---|
| 1 | スラブの無い階で、室の名前に「吹抜」が入るだけで床が消える：1 階の「居間（上は吹抜け）」「吹抜けリビング」が**延べ面積・容積率から抜ける**（危険側） | `Schedules.cpp` `namedAsVoid` | 「上は…」「（上部…」の後と、「吹抜けの…」「吹抜けリビング」などは室と読む。「リビング吹抜け」「玄関上吹抜け」は今までどおり吹抜け | `ARoomUnderAVoidIsNotTheVoid` |
| 2 | `permit_checks {}` が「開口 未入力」「壁と階 未入力・階待ち」「申請先で確かめる事 未評価」などを**「残っていない行」として数えて隠す** | `CommandHelp.cpp` `shortStage` | 未入力・未評価・階待ち・通り芯待ちは、押す所が無くても残りに出す（後ろに並べる） | `WhatIsNotFilledInIsNotSettled` |
| 3 | 居室から排気までの経路の室に天井高が無いと、必要換気量から黙って抜けて**「必要量以上」** | `VentilationUnits.cpp` | その機器を「未評価」にして室を名指し | `AWayWithoutItsHeightLeavesTheUnitOpen` |
| 4 | 廊下を共に受け持つ相手の設備が風量未入力でも、こちらは**「必要量以上（参考）」・参考値内** | `SheetNotes.cpp`、`Schedules.cpp` `roomDaylightCheck` | 「未評価（共に受け持つ設備の値が未入力）」 | `RoomsSharedWithAnOpenUnitAreNotCompared` |
| 5 | 紙は「必要量に足りない」と書くのに、`check_drawing_set` は黙る（平面に置いた換気扇で見る時） | `DrawingSetCheck.cpp` | 紙と同じ条件 `ventilationFromPlacedFans` で見る | `TheCheckLooksAtTheFansTheSheetLooksAt` |
| 6 | 架構のタグか筋かいを隠すと、開口を通る筋かいの壁が**また壁量に数えられる**（合格になり得る）。N 値も決まった顔になる | `Schedules.cpp` `membersThroughOpenings` | 筋かいは隠れていても照らす（壁量が隠れた筋かいも数えるため） | `AHiddenBraceThroughADoorIsStillNotCounted` |
| 7 | 敷地内の通路だけ古い階の数え方：RFL のある 2 階建てが「階数 3」で**適用**、架構の 1FL・2FL があると必要幅が 900 でなく 1,500 | `SitePassage.cpp` | `buildingStoreys` | `ThePassagesStoreysAreTheBuildings` |
| 8 | 同じ所：「店舗併用住宅」が**対象外**（「兼用」だけ見ていた）。階も床も無いモデルも対象外 | 同上 | 併用・店舗・事務所は「未判定」。階数・延べ面積が出ない時も「未判定」 | 同上 |
| 9 | 同じ工程で、共同住宅が通路では「適用」、避難施設では「対象外（住宅）」 | `Schedules.cpp` `isHouse` | 共同住宅・兼用・併用・店舗・事務所は住宅と読まない | — |
| 10 | 他の建築物の数が「1棟」だと「無い」と読み、**この家だけの建蔽率・容積率**を書く。数 0・面積 9 ㎡ だと、率には入るのに合計に入らない | `Schedules.cpp` `otherSiteBuildings` | 読めない数は「有る」。面積があれば数 0 でも合計に入れる | `TheOtherBuildingsNumberIsRead` |
| 11 | `batch {atomic: false}` の中で、まとまりを巻き戻す命令が断られると、**前の段が消えたまま「できた」と答える** | `CommandApi.cpp` `runBatch` | 巻き戻ったら止めて「全部戻した」と断る（下の §3-1 も） | `ABatchSaysWhenARefusalTookItBack` |
| 12 | `set_site_boundary {outline: null, points}` が、敷地を作らず**消す** | `CommandApi.cpp` | 点があれば作る。両方に値があれば断る | `TheSitesPointsWinOverANullOutline` |
| 13 | `generate_frame {inputs: {from_walls: {walls: […]}}}` が黙って無視され、10×8 間の家になる | 同上 | `axes` のある物だけを架構の記録と読む | `TheWallsToReadAreReadAmongTheInputs` |
| 14 | IFC：造作が `IfcFurniture` でなく `IfcBuildingElementProxy`（furniture1.md の記録と違う） | `IfcExport.cpp` | 部材の表へ移す | `AFurnishingIsAnIfcFurniture` |
| 15 | IFC：木材の型の GlobalId が、書き出すたびに変わり得る（材料の行の番号を鍵にしていた）。構成が同じ切妻と片流れの屋根が 1 つの型になる | 同上 | 鍵を役の名前に。屋根の形も鍵に入れる | — |
| 16 | 造作をドラッグ → 別の造作を選ぶ → 数値、で**前の造作が変わる**。間に建具を動かすと、**建具の移動が取り消される**（逆向きも） | `FurnishingTool.cpp`・`OpeningGrips.cpp`・`Tools.h` | どちらのつまみの操作かを覚え、選んでいる物が同じ時だけ受ける | — |
| 17 | 造作を向かいの壁へ動かした後の数値で、部屋の真ん中に置かれる（`gp_Dir::IsParallel` は 180° も真。OCCT 8 のヘッダーで確認） | `FurnishingTool.cpp` | `IsEqual` | — |
| 18 | 建具と造作の間で選び直すと、つまみが消える | `Tools.cpp` `SelectTool::mouseMove` | 前の物のつまみを先に消してから出す | — |
| 19 | 造作の写しを同じ大きさに直しても、符号が別になる（furniture1.md の決めた事 5 と違う） | `Furnishing.cpp` | 同じ物があればその符号 | `AFurnishingMadeTheSameTakesItsMark` |
| 20 | 「敷地内の通路・主な出入口」だけがファイルの下に残り、案内の道順も無いメニューを指す | `MainWindow.cpp`・`SitePassage.cpp` | 申請 › 敷地・配置図 へ | GUI `placesInTheMenus` に 1 つ足した |
| 21 | 構造詳細図：妻側の断面で、表は「けらばの出」、隣の図は「軒の出」 | `EnvelopeDetails.cpp` | 図も同じ言葉に | — |
| 22 | 矩計図：吹抜けの下の室で、天井の仕上げと記号が下の室の物 | `SectionDetails.cpp` | 吹抜けの室の物 | — |
| 23 | 平面詳細図：階段の端がちょうど通り芯の上だと、踏面の字が 2 回か「0」の寸法 | `PlanDetails.cpp` | 同じ点を 1 つに | — |
| 24 | 接合金物の一覧が「位置は伏図の注」と言う隅木・谷木（と 6 m を超える登り梁）の継手が、注に無い | `WorkMarks.cpp`・`PrecutTables.cpp` | 注に足す（斜めの材は縦横の通りで） | — |
| 25 | 小さい物：間取りの表の `@Aa` が必ず断られる／接地圧の「地盤の種類が未入力」「液状化…未入力」から行けない／道路の窓を OK するだけで路面の高さが整数になる／`structure_assist {brief}` が問題の無い梁を「見る物」に出す／平面詳細図の「1 回だけ」の注が今の図と違う | `LayoutStoreyUi`・`InputLinks`・`MainWindow`・`CommandHelp`・`PlanDetails` | それぞれ 1〜3 行 | — |

既存のテストは 2 つ触った：`Mcpwalk1.PermitChecksWithoutArgumentsIsWhatIsLeft`（残りの行は `attention` だけ、という条件に 2 の状態を足した）、`placesInTheMenus`。

### 一括ビルドで見てほしい所

- **今まで「参考値内」だった家が「未評価」になる事がある**：3 と 4。例題 F〜K・N は、台本に室の天井高が入っている事だけ見た（廊下に無い例題は見つからなかった）。
- **図の字が変わる**：21（妻側の家の構造詳細図。申請の図にも出る）、22（吹抜けのある家の矩計図）、23・24 と平面詳細図の注（実施図だけ）。golden が動くかは見ていない。golden は触っていない。
- 9 で「住宅でない」になる用途が増える（避難施設の行が 対象外 → 要確認）。
- 15 で IFC の型の GlobalId が 1 回だけ変わる（物の GlobalId は変わらない）。

## 2. 確かだが直していない物（決めが要る・小さくない）

大きい順。

1. **容積率の前面道路が、申請書に書く道路と違う**：`Zoning.cpp` `roadFloorAreaRatio` は全部の道の広い方、`Schedules.cpp` `widestSiteRoad`（第三面 6 欄・計画概要）は接する長さ 2 m 未満と分かっている道を外す。4 m の道（10 m 接する）と 12 m の道（1.5 m だけ接する）だと、6 欄は 4 m、7 欄と工程 10 は「12 m 以上なので第52条第2項は掛からない」。**食い違いは確か、どちらに合わせるかは法の読み**なので本文を読んでから決める。直し方：`widestSiteRoad` と同じ条件を 1 つの関数にして両方で使う。
2. **地震力：架構の無い下屋の逃がし方で、母屋の小屋組も 0 になる**（`SeismicLoad.cpp` の `bare[s]`）。案内どおり小屋組の値に 0 と出典を入れると、架構のある 2 階の小屋組も 0 kN で `ok`。ΣW と Q が小さく出る。値が全部の階で 1 つなのが原因。直し方：下屋の階だけは、その階の「その他の荷重」と出典があれば通す（codereview1 の決めの変更になる）。
3. **床に穴を開けても天井が付いてこない**（`Modeler.cpp` `followCeilings`）：動くのは壁・室・屋根・登り梁が変わった時だけで、比べるのも高さと外形だけ（`ceiling_made` に `holes` はある）。`make_ceilings` の後に `open_floor_for_stair` をすると、断面と IFC で板が穴を塞ぐ。直し方：穴も比べ、床・階段・架構の変更でも見る（架構の作り直しのたびに走るので、重さを測ってから）。
4. **造作：幅を先に打つと、見えていた奥行と違う奥行で置かれる**（`Furnishing.cpp` の `given()` が、幅だけでも `guide` を外す）。奥行 650 の押入に 800 が入り、向かいの壁に掛かる（「はみ出しています」は出る）。直し方：浅くするかを「奥行を人が入れたか」で決める。`guide` は保存と表の注にも使うので、意味を分ける必要がある。
5. **描けない造作しか無い時、造作の図も「描けなかった」の知らせも出ない**（`FurnishingSheets.cpp` の `if (out.empty()) return out;`）。まれ。直し方：造作表の注にも書く。
6. **柱と梁の検定：入れた積雪量と地域の値が食い違う理由が窓に出ない**（`MemberCheck.cpp` `snowOf`、`MemberCheckDialog.cpp:257`）。「多雪区域かどうかが未入力」だけになる。判定は未評価のままで、間違った合格は無い。
7. **`area_m2` の案内が古い**：`set_wall_calculation` の説明と作業の順の文は「structure_assist の `area_m2` は床の板の面積で少ない」と言うが、guidefix1 で `suggested_wall_floors` の値は法の床面積になった。害は無い（空けておけば同じ値）。
8. **接地圧の「底の面積」「力（長期か短期）」など、残りの未入力の行**から入れる所へ行けない（`InputLinks.cpp`）。

## 3. たぶん

1. **まとまりの中の巻き戻し**：`CommandStack::abortGroup` は、内側の失敗でも**いちばん外のまとまり全部**を戻す。11 は `batch` が気付いて断るようにしただけ。ほかの所（`eachItem`、`Canopies Follow`・`Balconies Follow` の `abortGroup` は「元のまま」のつもりで書いてある）で、外側の作業ごと戻る道が残っていると思う。画面から起きる手順は見つけていない。直し方：内側の始まりに目印を付け、そこまでだけ戻す。`abortGroup` を呼ぶ所が多いので、別のレーンで。
2. **計画概要の「階数」の行**だけ、面積の表の行数で数える（`Schedules.cpp`）。架構の 1FL とモデルの 1FL の高さが違うと「地上 4」になり得る。その時は延べ面積も二重のはずで、元の原因は別。そういうモデルを作って確かめていない。
3. **壁に付いたままの造作の「近くの壁に付け直す」**で、何も変わらない「元に戻す」が 1 つ増える。画面の道で空の段を捨てるかを確かめていない。

## 4. 見て、傷が無かった物

- **設定**：`PersistentSettings` の宣言と `of()` の並びをスクリプトで突き合わせた。41 対 41 で全部同じ順。`applyTo` と `==` にも抜け無し。新しい `sitePassage`・道路の `surfaceZ` は、保存は入れた時だけ、古いファイルでは空、違う形なら開く時に断る。
- **図の鍵**：`ViewSpec` に足した `forWork`・`workInFull` は `DrawKeys.h` に入っている（書き忘れると組めない作り）。新しい印が読む設定と物は、モデルの世代の番号で全部効く。図の外の `labelPlacements`・`sheetScales` は図面一式の側の鍵にある。造作の図も同じ番号で効く。
- **命令の取り消し**（`beginTrial`／`endTrial`）：戻す順・やり直しの列・足し込んだ段・上限で落ちた段を追い、抜けは無かった。足し込みで段が消え、続けて次の段にも足し込む時だけは戻しきれない読みだが、そうなる命令は見つからなかった。
- **マージの傷み**：最初の親をたどった 24 個のマージで、両側が触ったファイルの行の数を機械的に比べた。違いは 73 行で、どれも衝突の解決か、後のコミットで入り直した物。二重・消えは無し。
- **見付面積**：壁量・風圧力・算定図は同じ切り方・同じ外形・同じ端数。
- **MSVC**：足された行に、マクロの引数の生文字列（中に `"` のある物）は 0、16 KB を超える文字列は 0、入れ子のラムダで構造化束縛を捕まえる所も見つからなかった。`near`・`small`・`far` の名前は 3 か所（`DrawingDxf.cpp`・`SitePassage.cpp`・`PermitApplication.cpp`）で、どれも `windows.h` を直に読まないファイル。足りない include は無し（使う物のヘッダーから届く）。

## 5. 読んだ範囲

- **足された行を全部読んだ**：`src/core` と `src/app` の変わったファイル、`tools/mcp`。
- **流し読み**：`tools/fuzz`・`tools/exchange`・`tools/permit_forms`（様式の段落の番号は国の様式と照らしていない）、`tests` の GUI テスト（空の確認・逆の確認が無いかだけ）、`SiteFit.cpp` の一部の図形の計算、`Messages.cpp` の 1 行。
- **読んでいない**：`tools/examples` の JSON と台本、`tools/fuzz` の `.jsonl`、作った図そのもの、CI の結果。
- 法令の本文は、今回は読み直していない（§2 の 1 は読んでから決める）。

## 6. 確認の 3 段階

- **計算テスト**：未実行。
- **GUI 自動確認**：未実行。
- **Windows 実機確認**：していない。
