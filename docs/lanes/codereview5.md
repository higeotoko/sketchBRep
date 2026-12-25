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
| 22 | 照明に `mount`・`flow_m3h`・`fuel` を渡すと断る | `CodeReview5.ALightRefusesAFansArguments` |
| 23 | 「ほかの窓にも同じ値」が、先に入れた枠の種類を変えない。自分の枠を「未入力」に戻すと消える | `GuiUxWalk1::theOtherWindowsKeepTheirFrames`（2 通り） |
| 26 | 両方の版で断られた命令を「同じ」と数えない | `tools/bench/test_compare_sets.py`（CI の lint の段で流す） |

20 は、断られる前に箱を 1 つ作る命令をテストの中で足して使う。アプリの命令の作りが変わっても弱くならない。

## 2. 一緒に直した物

- **`set_text_heights`**：字の高さと引出線の角度を一緒に渡して角度が断られると、字の高さだけ変わったまま残っていた。通った時も、取り消しが 2 段になっていた。1 つにまとめた（`CodeReview5.TheTextHeightsAreAllOrNone`）。
