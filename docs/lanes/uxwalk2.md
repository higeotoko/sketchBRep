# uxwalk1 の赤を直して合わせる（uxwalk2、2026-12-25）

`origin/lane/base481`（23f95fac）に `lane/uxwalk1`（dc9dc675）と `lane/trialguide1`（555c1aed）を merge した。衝突は無し。
手元ではビルドしていない。確かめは CI。画面では未確認。

## 赤だった 2 件

| テスト | 正しかった方 | 理由と直し |
|---|---|---|
| `GuiUxWalk1::columnsHaveRoomToType` | 画面 | 列は「10 文字ぶん」に広がる作り。CI の機械は日本語の字が無く 1 字 7 px なので 70 px で合っている。テストの 100 px は特定の字の大きさの値だった。表の字で測った 10 文字ぶんに変えた |
| `LayoutStoreyGui::roomsInATableBecomeWallsOpeningsAndRoomsInOneStep` | 画面（ただし穴が 1 つ） | uxwalk1 で、間取りの窓は「まだ室の無い階」から開く。1FL を作った後は 2FL で開くのが正しい。テストは 1FL を作り直す場面なので、1FL を選ぶようにした |

2 件目で見つけた穴：2FL の上にレベルが無いと、窓に英語の断り（`give 'height' ...`）が出ていた。
次の階から開くようになって出やすくなったので、「「壁の高さ」に mm で入れるか、レベル（軒高など）を足します」と日本語で出すようにし、テストに入れた。

## golden

uxwalk1 の CI で出ていた差は A-27 敷地面積求積図の 1 枚だけ（境界の点と辺の表、境界標が増えた）。
これは refcompare2 の変更で、base481 に golden の更新（e5bfd5c6）が入っている。uxwalk1 による差ではないので、ここでは golden を変えていない。

uxwalk1 の CI のほかの赤（CodeReview3 など 21 件）は base480 から来た物で、base481 の a2ce84a7 で直っている。

## 耐力壁の「2 回開く」

trialguide1 で直した物をそのまま入れた。中身は [trialguide1 の記録](trialguide1.md)。

## 道具の指摘

`src/app/FoundationDialog.cpp`（uxwalk1）に `#include <algorithm>` が無く、Windows で止まる恐れがあった。足した。

## 取り込み前の点検で出た 2 件

- **ガスこんろを電気と読む**：「ガスこんろ（電気点火）10kW」の「電気」だけに当たり、火を使う室の確かめから台所が黙って落ちていた。「ガス」とあって都市ガスか LP か書いていない時は、燃料を空のまま（人が選ぶ）にした。テスト：`GuiUxWalk1::aGasCookerIsNotReadAsElectric`。
- **同じ階のレベルが 2 つある家の、誤った「平面　未入力」**：名前で比べていたので、「1FL」に室があっても「木造架構 1 1FL の平面」が未入力と出ていた。階の番号で比べ、1 つの階に 1 行だけ出す。テスト：`Schedules.AStoreyWithTwoLevelsIsNotAskedForTwice`。

点検の「後でよい物」（接地外周の候補、「1,820」の読み方、換気口の室の決め方、サッシ枠の上書き）は、ここでは直していない。
