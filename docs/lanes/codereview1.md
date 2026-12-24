# レーン codereview1：14 レーンの合流と構造計算の見直し

日付：2026-12-24　ブランチ：`lane/codereview1`（`origin/lane/base470` の e0829605 から）
見た範囲：`3dde0c44..origin/lane/base470`。直したのは、**直す前のコードで落ちるテストがある物だけ**。結果は全部「参考値」のまま。

## 1. 直した物

テストは全部 `tests/test_codereview1.cpp`（`CodeReview1.*`）。「直す前」は、直していない `sbr_core` に同じテストをつないで実行した結果。

| # | 起きていた事（直す前） | テスト | 直し方 |
|---|---|---|---|
| 1 | 2 階の壁が閉じず床面積が読めないと、2 階を黙って飛ばし、**1 階建てとして地震力が `ok`** | `SeismicAStoreyWhoseWallsDoNotCloseIsNamed` | 名前が階のレベルに壁が立つのに面積が読めない時は、階を名指しし、どの階の地震力も出さない（`SeismicLoad.cpp`） |
| 2 | 屋根が 1 つも無い家で、屋根の重さ 0 のまま `ok` | `SeismicAHouseWithoutItsRoofIsNotWhole`・`SeismicTheStoreyLoadsNameTheRoofThatIsNotThere` | 最上階に載る屋根が無ければ名指し（`Loads.cpp`。**壁量計算の重さにも効く**） |
| 3 | 屋根はあるが桁・小屋梁が無いと、小屋組の重さ 0 のまま `ok` | `SeismicARoofWithoutItsFrameIsNamed` | 名指しして未評価。重さを「その他の荷重」に入れた時は、小屋組の値に 0 と出典 |
| 4 | 足元が 1FL より 100 mm を超えて低い壁（土間・車庫）は、**どの階にも数えない** | `SeismicAWallFromBelowTheFirstFloorIsWeighed` | 1 階の壁として数える。1FL で終わる地下の壁は入れない。1 m を超えて下から来る壁は 1FL から上だけ |
| 5 | 風圧力：1FL と 3FL だけで 2FL が無くても、2 階の抜けた表で `ok` | `WindAStoreyWithoutItsLevelIsNamed` | 抜けた階を名指しして未評価（`WindLoad.cpp`） |
| 6 | 部材の検定：**確定していない候補**の積雪量で「多雪区域でない」と決める。1 m 以上と入れても変わらない | `MemberTheSnowRegionIsNotTakenFromAValueNotConfirmed` | 確定した値だけで決める（地震力と同じ関数 `confirmedHeavySnow`）。入れた積雪量と食い違えば「分からない」 |
| 7 | 集成材の柱の曲げを、強い方（積層方向）の Fb で見る。向きは分からないのに「参考値内」 | `MemberAGlulamColumnsBendingTakesTheLowerWay` | 積層方向（寸法調整係数を乗じる）・幅方向（乗じない）・負の曲げの低い方 |
| 8 | 母屋・棟木・桁が見つからない屋根の下の梁が、**屋根の荷重なしで「参考値内」** | `MemberABeamUnderARoofThatRestsOnNothingIsNotWithin` | その屋根の下の小屋梁・桁を未評価にする（`BeamCheck.cpp`。`check_beams` にも効く） |
| 9 | 支えが 1 つで計算できない母屋の荷重が、それを受ける梁で黙って抜ける | `MemberABeamUnderAMemberWithOneSupportIsNotWithin` | 受ける梁に「載る柱・梁の荷重が出せません」 |
| 10 | 保存ファイルの設定の中身が違う形だと例外。地盤の `use` が知らない名前だと不正な番地を読む | `SettingsOfAnotherShapeInAFileAreAnswered` | 読めない値は未入力として扱う |
| 11 | Linux：図面の下請けプロセスが仕事の間に終わると、**アプリごと落ちる**（SIGPIPE、終了コード 141） | `DrawingAWorkerThatStopsListeningDoesNotEndTheProgram` | 書き込みの失敗として受け、自分で計算する（`DrawHiddenJobs.cpp`）。Windows は元から起きない作り |

`SeismicTheWholeHouseIsWorkedOut` は、欠けの無い家が今までどおり `ok` になる事の確認（直す前も通る）。

### 決めた事

- 欠けを見つけた時は、推定で埋めず「未評価」と名指しにした。**今まで `ok` だった家が未評価に変わる事がある**（3 は架構を作っていない家で必ず出る）。
- 3 は地震力だけ。壁量計算の「母屋が無い屋根のもやは 0」は lw1 の意図した決まりなので触っていない（下の疑い）。

## 2. 疑い（テストで示していないので直していない）

- **壁量計算**：母屋の無い屋根のもや 0、桁・小屋梁の重さも必要な項目に出ない。必要壁量が少なめに出る側。lw1 の決まりを変えるかはオーナーの判断。
- **風圧力**：平屋で 2FL のレベルが軒より上に残っていると、1 階の分け目が上がり、1 階の力が小さめに出る（注記は出る）。
- **部材の検定**：多雪区域か不明でも、長期・常時だけの `long_status` は「参考値内」になる。全体は未評価で、記録された作り。
- **壁量計算の階の対応**：名前が合わない時は下からの順で当てる。
- **もやの支点間**：`frame_key` の無い（手で置いた）母屋・束を数えない。
- **塔屋**：階の名前でないレベル（RFL など）に立つ壁は、上の 1 の名指しの対象外。
- **バルコニー・庇の保存データ**：外形の点が数でないファイルを開くと、地震力の計算が例外になり得る。

## 3. 合流の傷み

- 最初の親をたどった全マージについて、両側が触ったファイルの行の数を「元＋こちら＋レーン」と合流後で機械的に比べた。違いは 33 か所で、`Document.h` の設定の並びと `Drawing.cpp` の 1 行。全部、意図した衝突の解決で、**行の二重・消えは無し**。
- `PersistentSettings`・`NativeFormat` の新しい 4 設定（地震力・部材の検定・地盤・外構）は、比較・適用・保存・読込・元に戻すを読んで、抜けは見つからなかった。
- 答えの使い回し（`Document::kept`、図面の鍵）は、読んだ範囲で古い答えが残る道は見つからなかった。

## 4. 法令の本文と手計算（2026-12-24 に読んだ）

| 本文 | 突き合わせた物 |
|---|---|
| 令 第82・84〜91・93条（e-Gov 法令 API https://laws.e-gov.go.jp/api/2/law_file/xml/325CO0000000338 ） | 組合せ、重さの行、積載、積雪、地震力、木材・鉄筋・コンクリート・地盤の値 |
| 昭55建告1793号 https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf | Z の地方、Rt |
| 平13国交告1113号 第2（関東地方整備局の資料の抜粋） https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf 28〜30 頁 | 6 つの式、支持力係数、N' |
| 平13国交告1024号 第三 表一（新旧対照条文） https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf 20・21 頁 | E105-F300 の Fb：積層方向 30.0・幅方向 21.6。寸法調整係数は積層方向の欄だけにある |
| 平12建告1459号 https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006503.pdf | たわみ |

- 平12建告1454号（風力係数）は、一次の頁でなく研究機関の報告書に載る写し（ https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf ）で見ただけ。
- 手計算：7.28×5.46 m・2 階建ての家で、天井・床・床ばり・積載・壁・屋根を手で足した重さ、α 0.372、Ai 1.327、1 階 Q＝0.2×168.17＝33.63 kN が答えと一致。

## 5. 確認

- **計算テスト済み（Linux）**：`sbr_core_tests` の全件を 4 つに分けて実行。落ちたのは `Robust1.AProgramKilledWhileSavingLeavesAWholeFile` の 1 件だけ（図の正本 golden の照合は変更なしで通った）。
  - この 1 件は運で落ちる：単独で 3 回のうち 1 回。落ちるのは「保存の途中で止められた回が 1 回以上ある」という試し方の条件で、ファイルが壊れない事の確認は毎回通る。保存の処理は今回触っていない。
  - SketchUp SDK や外の見本ファイルが要るテストは、この環境では飛ばされた。
- **GUI 自動確認済み**：関係する 7 本（seismic1・wind1・member1・beamcheck・ground2・loads・lw1）を Linux の Xvfb で実行し、全部成功。GUI の全件は回していない。
- **Windows 実機確認**：していない（Windows のビルドも、CI の結果も見ていない）。

細かく読んでいない物：`RoofParts.cpp`・`PartialDetails.cpp`・`InteriorDetailSheets.cpp` の図の中身、外構の図、JWW・DXF・Collada の読み書き、画面の入力欄、`RoofPlan`。ここに傷が無いとは言えない。
