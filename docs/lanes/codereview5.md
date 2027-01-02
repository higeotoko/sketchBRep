# レーン codereview5：コード点検 4 の直しに、足りなかったテストを足す

- 枝：`lane/codereview5`（土台は `lane/base487` の 4136f95e）。
- 点検 4（`docs/lanes/codereview4.md`）で、テストの無かった 8 件と、弱かった 1 件が相手。
- 直す前なら赤になる事は、直しだけを外した枝 `lane/codereview5-red` の CI で見る（**取り込まない枝**）。

## 1. 足したテスト

番号は点検 4 の表の番号。

| # | 見る事 | テスト |
|---|---|---|
| 8 | 室の側から切った窓の姿図に「見る側」が付き、外から切った窓には付かない | `CodeReview5.AWindowCutFromTheRoomSaysItIsSeenFromInside` |
| 9 | 閉じていない線を選ぶと断る。輪郭が 2 つで何も選ばない時は、どれかを聞く | `GuiUxWalk1::groundOutlineIsNotAnotherOnesInItsPlace` |
| 13 | 引っ込んだポーチの床面積が、地階でなく 1 階に入る | `CodeReview5.APorchIsNotTheBasementsFloor` |
| 17 | 外壁の外の面に置いた換気扇が、展開図に出る | `CodeReview5.AFanOnTheOuterFaceIsOnTheRoomsElevation` |
| 18 | 地階のある家で、下屋の隅を「2 階の柱が無い隅」と数える。確認した地下階数の違いを言う | `CodeReview5.TheSecondStoreyIsNotCountedFromTheBasement`・`TheConfirmedBasementsAreHeldAgainstTheModel` |
| 20 | 途中まで作ってから断られた段が、`batch {atomic:false}` に何も残さない | `CodeReview5.AStepThatStopsHalfWayLeavesNothingInALooseBatch` |
| 22 | 照明に `outside_guard`・`mount`・`flow_m3h`・`fuel` を渡すと断る | `CodeReview5.ALightRefusesAFansArguments` |
| 23 | 「ほかの窓にも同じ値」が、先に入れた枠の種類を変えない。自分の枠を「未入力」に戻すと消える | `GuiUxWalk1::theOtherWindowsKeepTheirFrames`（2 通り） |
| 26 | 両方の版で断られた命令を「同じ」と数えない | `tools/bench/test_compare_sets.py`（CI の lint の段で流す） |

20 は、断られる前に箱を 1 つ作る命令をテストの中で足して使う。アプリの命令の作りが変わっても弱くならない。

## 2. 一緒に直した物

- **`set_text_heights`**：字の高さと引出線の角度を一緒に渡すと、取り消しが 2 段になっていた。1 つにまとめた（`CodeReview5.TheTextHeightsAreAllOrNone`）。73b2b09c の commit 文の「断られると残る」は誤りで、断られた時は前から丸ごと戻っていた。

## 3. 点検 4 の誤り（このレーンで分かった物）

直しを外しても赤にならないテストがあり、調べて分かった。どちらも、もともと有った守りを見落としていた。

- **22 番**：照明・スイッチ・コンセントに換気・火気の引数を渡すと、`mount`・`flow_m3h`・`fuel` などは前から断っていた。黙って無視していたのは `outside_guard` だけ。点検 4 で足した二重の確認を消し、元の一覧に `outside_guard` を足した。
- **19 番**：断られた命令は、`CommandApi::execute` が前から丸ごと戻していた（lane fuzz1）。直ったのは「取り消しが 1 段になる」事だけ。途中の変更が残るのは、`batch {atomic:false}` の中（20 番）だけだった。

ほかの項目に同じ誤りが無いかは、点検 4 のテストを直す前のコード（base484）で流して見る（`lane/codereview4-red`、**取り込まない枝**）。結果は §4。

## 4. 直す前のコードでの結果

| 何を | どこで | 結果 |
|---|---|---|
| 8・9・17・18・20・23 と `set_text_heights` | 直しだけを外した枝 `lane/codereview5-red`（928230bd、CI 51727321237） | 全部赤 |
| 13 | houses4 の手元の EXE（点検 4 の直しが無い版）に同じ家 | ポーチの 0.5 m² が 1 階でなく地階に足された（48.0 → 48.5 m²） |
| 26 | 直す前の `compare_sets.py` に同じテスト | 赤 |
| 22 | 同じ CI | **赤にならない**（§3）。`outside_guard` は、直す前の一覧に無い事をコードで見ただけ |

## 5. 点検 4 のほかの項目の再確認（CI 51735306676、直す前の base484 のコード）

点検 4 の計算テスト 14 本を、直しで足した関数を使う所だけ外して流した。

- **赤（起きると確かめた）**：11 本。2・3・4・5・10・11・12・14・16・19（取り消しの段数だけ）・21 番。
- **この方法では確かめられていない**：7 番と 15 番。7 番は見る所が直しで足した値なので外した（直す前のコードが符号の頭の「W」で内と決めていた事は、差分で見た）。15 番は、点検 4 の表に「有り」と書いたが、テストは壁の閉じない階だけで、**「どの階の高さにも無い室」の場合のテストは無い**。直しは、2 つの読み方を 1 つの関数にまとめた物。
- **通った**：`ARefusedStepOfALooseBatchLeavesNothing`（20 番）。弱いと分かっていた物で、点検 5 の `AStepThatStopsHalfWay…` が代わりに赤になる。
- **通った**：1 番の `AColumnOverTheTable…`。外し方の誤り（「1 階だけ」の条件まで外し、評価済みの 2 階の柱を数えた）で、証拠にならない。直しの無い EXE（houses4）に同じ家を入れて確かめ直した。1 階の未評価の柱は、引き寄せ金物用の M16 の本数（1 本）に入らず、その行に断りも無かった。**ただし同じ接合金物の表の別の行に「柱頭・柱脚 未評価 1」とは出ていた**。点検 4 の「黙って抜ける」は、その行と図についての話。
- **飛ばした**：6 番。直す前のコードは `foundationDepth(document)` が計画を 1 つだけ読む事をコードで見た。紙の上では確かめていない。

この枝の赤には、点検 4 と関係の無い物も 5 件ある（`WallSafe1Examples` の e・f・g・n、`gui_guidefix1`）。どれもこの枝で変えた物ではない（変えたのはテスト 1 本の追加だけ）。
