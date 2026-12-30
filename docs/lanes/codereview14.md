# codereview14：base495〜base513 で足した物の点検

日付：2026-12-30　見た範囲：`git diff d9ffc7c3..af36bbdd`（240 ファイル、src は +7,529/−706 行）　枝：`lane/codereview14`（`af36bbdd` から）

進め方：領域ごとに差分を読み、疑った物は小さい模型の試験を先に書いて、**直す前のコードで落ちる事を確かめてから**直した。落ちなかった物・再現していない物は直さず、3 節に「疑い」として書いた。

見つけて直した物は 26 件。**構造の 1・2・3 は危険側**（足りない物を「以内」と読む・数えている筋かいを消す）。

同じ番号を持つ柱が何本かある時、1 本に入れ直す（外す）と、番号で覚えていた前の入力は消える。残りの柱にも要る時は、1 か所ずつ入れる。

試験は `tests/test_codereview14.cpp`（計算、21 本）と `tests/test_codereview14_gui.cpp`（画面、5 本）。下の表の「試験」はその名前。

## 1. 見つけて直した不具合

### 構造

| # | 起きる事 | 原因 | 直し | 試験 |
|---|---|---|---|---|
| 1 | **1 つの受け金物に梁が 2 本載る時、1 本ずつ許容耐力の全部と比べていた。** 8.28 ＋ 8.28 kN が、許容 12.42 kN で両方「以内」 | `BeamCheck.cpp`：力を梁ごとに出し、同じ柱に載るほかの梁を足していない | 同じ柱の金物に載る梁の力を全部足して比べる。文にも「この金物に載る梁 2 本の計」と書く。1 本でも力が出せなければ未評価 | `TheHardwareCarriesBothBeamsOverIt` |
| 2 | **受け金物を入れた柱を写すと、写した柱にも金物がある事になる。** 誰も入れていない支えで、梁の支えの間が 3,640 → 1,820 になる | `FrameJoints.cpp`：金物を柱の番号（`frame_key`）だけで覚え、写しは同じ番号を持つ | 番号が 1 本だけを指す時は今までどおり。2 本以上ある時は、どの柱の物か決められないので**どれも支えに数えず**、「要確認」で知らせる。入れ直すと柱 1 本ずつの id で覚え、後で写しを消しても残る。今までのファイルはそのまま読める | `TheHardwareOfOneColumnIsNotItsCopys` |
| 3 | **「耐力壁を壁に合わせる」が、数えている耐力壁の筋かいを消す。** 例題 H の 2 階、壁 25 の高い所に 300×300 の窓を開けると、外れるのは準耐力壁 s42 だけ。直すと耐力壁 w41 の筋かいも消える（筋かい 37 → 36 本） | `BearingWall.cpp` の `within`：持ち主の書かれていない筋かいを、区間が重なるだけで外す壁の物と読む | 準耐力壁等を外す・移す時は、名前の付いた物だけを扱う | `TakingASemiBearingWallOutLeavesTheBraceBesideIt` |
| 4 | 画面の印（橙と「⚠ 耐力壁を壁に合わせる」）が、壁量で数えている筋かいの壁まで「外れている」と言う | `ConstructionWall.cpp`：画面用の近道は、窓が区間にあるだけで外れと読む。壁量は、筋かいが窓の中を通るかを見る | 画面用も同じ問い（`membersThroughOpenings`）にし、文も同じにする | `TheScreenMarksTheWallsTheCalculationLeavesOut` |
| 5 | 受け金物と梁の両方が超えている時、直し方が「受け金物を替える」だけ。金物を替えても梁は超えたまま | `BeamCheck.cpp`：金物が超えると、梁の直し方を書く所を飛ばす | 両方の直し方を書く | `ABeamOverItselfIsToldBesideItsHardware` |

### 設備

| # | 起きる事 | 原因 | 直し | 試験 |
|---|---|---|---|---|
| 6 | 1 階の便器の排水管を引くと、真上の 2 階の便器につながり、端が 2 階へ飛ぶ。写した管も同じ | `MepRun.cpp` の `nearestEnd`：平面の距離だけで、重なる時は後の物 | 端の高さと同じ階の物を先に選ぶ。ますや屋外の点は階を問わない | `APipeJoinsTheFixtureOfItsOwnStorey` |
| 7 | 排水の位置を入れた器具へ管を引くと、描いた高さ（壁排水 450 など）が床の高さに変わる | 排水の位置は平面だけの値なのに、高さも合わせる印を渡していた | 高さは、給水の側で高さが入っている時だけ合わせる | `ADrainsEndKeepsTheHeightDrawn` |
| 8 | 器具を動かしても縦だけの管は残る。短くなって無くなる管も残る。どちらも、離れた器具につながったまま、何も言わない | `moveRunEnd` が、できない時に黙って戻る | 縦だけの管は丸ごと動かす。ついて行けない管は、つながりを外して本数を知らせる。元に戻すは 1 回のまま | `NoPipeIsLeftJoinedToAFixtureThatWentAway` |
| 9 | 器具と管を選んで鏡にすると、断られる（管だけでも） | `mirrorObjectForLane` の「できる物」の表に管が無い | 管は線なので、点を写す。写した管は、写した器具につながる | `AFixtureAndItsPipeAreMirrored` |
| 10 | 器具と管をコンポーネントにして分解すると、管が、もう無い id につながったまま | `renameParts` が管のつなぎ先を新しい id にしない | つなぎ先も新しい id にする | `AnExplodedComponentsPipeIsJoinedToItsFixture` |
| 11 | 給水と給湯が並んで下から来る所で、2 本目に、もう 1 つの ○ と「下の階から立上り」が付く | `MepDrawing.cpp`：(ア) 2 本目を「言った事」にする時に「描いた」の印を付け忘れ、(イ) 1 本目の字の箱に 2 本目が隠れて飛ばされる。片方ずつ外して、両方とも要る事を確かめた | どちらも「1 本目と一緒に言った」とする | `TwoRisersAtOneTapAreDrawnOnce`、`TwoRisersSideBySideAreToldOnce` |

### 外構

| # | 起きる事 | 原因 | 直し | 試験 |
|---|---|---|---|---|
| 12 | 擁壁の上と下に高さの点を置くと、外構図に勾配「1/0」と書く | `ExteriorWorks.cpp`：水平 ÷ 高低差 を丸める | 高低差が水平の距離を超える組は、勾配と読まない | `AStepOfTheGroundIsNoSlope` |
| 13 | ブロック＋フェンスの塀で、フェンスの高さが未入力の時、断面図に「フェンス 0」 | `ExteriorSections.cpp`：0 と未入力の取り違え | フェンスを描かず、「未入力：フェンスの高さ」と書く | `AFenceWithoutItsHeightIsToldAsNotGiven` |
| 14 | 塀の窓で組積造の塀のほかの値を直すと、入れてあった「基礎の丈」が消える | `SiteFenceDialog.cpp`：組積造で「基礎の丈」の欄を使えなくし、使えない欄は保存しない | 組積造でも使えるようにする（照合が要る値） | 画面 `aMasonryWallKeepsItsFootingDepth` |

### 図面・表

| # | 起きる事 | 原因 | 直し | 試験 |
|---|---|---|---|---|
| 15 | 階段のための開口に、同じ大きさのふつうの開口の記号（O1）が付く。O1 の幅を変えると、階段の開口も変わる | `Schedules.cpp`：最後に記号を配る所だけ、階段の開口を除いていない | 除く | `AStairsOpeningTakesNoOrdinaryMark` |
| 16 | 枠の見込み・ちりを入れると、枠だけが動き、ガラス・障子・戸が枠の外に残る（3D・断面・部分詳細・IFC） | `OpeningSymbols.cpp`：枠だけが見込みを読み、ほかは壁の厚さの真ん中・面のまま | 枠の中に置く。見込みが未入力なら、今までと同じ位置 | `TheGlassAndTheLeafStandInTheFrame` |
| 17 | 厚さが同じで中身の違う床（1 階：板 12 ＋ 仕上げ 12、2 階：板 24）が、構成表で 1 行になる。2 階も「板 12」と読める | `BuildUps.cpp`：厚さと「未入力かどうか」だけで同じ行にする | 文も同じ時だけ 1 行にする | `TwoFloorsOfOtherBoardsAreTwoRows` |
| 18 | 架構を隠すと、構成表の床が「構成 未入力」に変わる | `floorBoardsOf` が見えている部材だけを読む（codereview13 の 6 節と同じ形） | 図の値と同じく、架構の部材は隠れていても読む（`counted`） | `TheFloorsBoardsAreToldWithTheFrameHidden` |
| 19 | 基礎の立上りの芯の真上で曲がる配管が、貫通の注に出ない（スリーブの抜けを言わない） | `WorkMarks.cpp`：前後の線の両方で「またいでいない」になる | 片側だけを含む比べ方にし、1 回だけ数える | `ThePipesThroughTheStemAreToldByWhereTheyGo` |
| 20 | 基礎の下をくぐる配管を「立上りを貫通」と書く | 高さの上だけを見て、下を見ていない | その場所の基礎の底より下なら書かない | 同上 |

### 開口・建具、MCP、画面

| # | 起きる事 | 原因 | 直し | 試験 |
|---|---|---|---|---|
| 21 | カタログの型の名前と一緒に吊元・開く向きを渡すと、答えは成功なのに、前の勝手のまま | `SashCatalog.cpp`：製品がそのまま当たる道で、渡された勝手を使わない | 先に開口へ入れる。開く向きが決まった製品は、今までどおり製品が先 | `AHandGivenWithATypesNameIsTaken` |
| 22 | まとめて頼む `batch` の短い答えで、省いた物の名前（`left_out`）が消える | `CommandHelp.cpp`：1 回目に省いた名前を捨てて、2 回目の分だけを書く | 両方を書く | `AShortBatchKeepsTheNamesOfWhatAStepLeftOut` |
| 23 | ファイルを開いただけで「さっきの変更で 増えた…」が出る（開く前の空の模型と比べている） | `PermitWorkflowPanel.cpp`：別の模型かどうかを、先頭の物の id だけで見る | 開く・新規・復旧・AI の open で、前の読みを忘れる | 画面 `aFileOpenedIsNotTheLastEdit` |
| 24 | グループの中で壁をドラッグ中に Esc を押すと、グループを出て、壁の移動は続く | `MainWindow.cpp`：グループを出る方を先に見る | ドラッグ中は、先にドラッグをやめる | 画面 `escGivesUpAWallDraggedInAGroup` |
| 25 | 壁から外れた材の橙の印が、見せていない階・隠した架構にも残る | `WallFrameUi.cpp`：平面の切断だけを見て、階の表示・架構の表示を見ない | 見えている時だけ出し、見せる階を変えた時にも描き直す | 画面 `whatIsOffIsNotMarkedWhereItIsHidden` |
| 26 | 掘り下げた所の余掘り・法・配筋の欄が、全角の数字「３００」を断る | `RebarLoftDialogs.cpp`：この欄だけ `toDouble` | ほかの欄と同じ `numberFromText` | 画面 `theDugPlacesTakeFullWidthDigits` |

## 2. 確かめた段階

- **計算テスト済み**：core の全試験 3,467 本で落ちた物 0（27 本は、手元に無い物（SketchUp SDK・.jww など）や計測用のためスキップ）。`golden_sheets.json` は変えていない。`tools/examples/check_examples.py` は E〜K・N で落ちた物 0、台本からの作り直しも「同じ」。`portable_cpp.py` 0 件。
- **GUI 自動確認済み**：画面の試験 140 本（この枝の 5 本を含む）が全部合格。Linux の仮の画面（Xvfb）で実行。
- **Windows 実機確認（人の操作）**：していない。Windows のビルドもしていない（CI の結果も見ていない）。
- 直す前に落ちる事：26 件とも、直す前のコードで試験が落ちるのを見た。

## 3. 疑いのまま残した物（直していない）

再現の試験で落ちるのを確かめていない物。

- **上階の柱を受ける梁の検討**（`upperColumnBeamChecks`）は、下の梁の受け金物が超えていても「以内」と書くかもしれない。`check_beams` の結果を読む所が、金物の超えを受け取っていない。基礎まで続く模型が要り、再現できていない。`check_beams` の側は「超える」と書く。
- **受け金物のある柱を写した後**は、元の柱の金物も数えなくなる（2 番）。安全の側だが、入れ直しが要る。写しがある間に入れ直した金物は id で覚えるので、その架構を作り直すと外れる見込み（試していない）。元の柱を覚え続けるには、番号の付け方から決める必要がある。
- **通り芯ごと動かす直し**（`fit_bearing_walls` の `move_line`）で、同じ線にあるほかの壁の、計算の座標が残るかもしれない。
- 壁量の手の入力 `hand_levels` を世界の高さで読む所：架構を上げ下げした時にずれるかもしれない。
- **枠の見込みが、引違いの 2 本の溝より浅い時**（40 mm など）は、枠の真ん中に置いても障子が両側へ出る。どう描くかの決まりが無い。
- `SectionDetails.cpp:1160` の床下地の行も、見えている部材だけを読む（18 番と同じ形）。
- 平面の耐力壁の色（`setBearingFaces`）が、隠した壁にも付くかもしれない。
- 属性の「長期の許容耐力」の欄は、筋かい・梁を選ぶたびに、見えない欄が 1 つずつ残る（`PropertiesPanel.cpp`）。害は小さい。
- 断面で切ったまま保存したファイルを開くと、切断を切って見せる（`leaveSectionCut`）。そのまま保存すると、切っていた事は残らない。試験の名前からは、わざとと読める。オーナーの確認が要る。

## 4. 読んだが、誤りが見つからなかった所

配管が付いて行く動きの元に戻す・やり直し、新しい欄（塀・外構・設備）の無い古いファイル、工程の「対象外」の控え、部材の大きさの棒、図面一式の一時的な物の寿命、表の折り返し、日本語の切り詰め（UTF-8 の途中で切らない）、階段の穴の床面積。`.sbr` の読み書きそのものは、この範囲では変わっていない。

## 5. 見ていない範囲

- **差分だけ・検索だけで、まわりを読んでいない**：`FoundationDeepWork`、`Stair`・`StairWork`、`ConstructionRoofParts`、`RoofBoards`、`RoofMembers`、`PrecutTables`、`ConstructionAssist`、`ConstructionDiagnostics`、`ConstructionGuide`、`RegionalRules`、`ShadowRegulation`、`DrawingSetCheck`、`SectionDetails`、`SectionDetailSheets`、`CeilingPlan`、`JoineryKeyPlan`、`InteriorDetailSheets`、`Drawing.cpp`・`DrawingSheet.cpp` の大部分、`Cursors`、`StructureDiagnosticsPanel`。
- **開いていない**：`StructureInputsDialog`、`WallQuantityDialog`、`LoweredFloorDialog`、`OpeningGrips`、`RightColumn`、`FollowGhost`、`WallFrameUi` 以外の `WallFrame*`。
- **読んだが動かしていない**：`SiteFitPlaces` の階段・木材の新しい照合（らせん階段は読んでもいない）、設備図の字の置き場と空調の図、透視・鏡の見え方での面の拾い、外構の窓の「OK」の道。
- 図面の変わった所を、紙 1 枚ずつの見た目では比べていない。新しい欄の、階の複製・鏡は、配管のほかは試していない。
- OS のロケールと、日本語の道のファイルは、読んだだけ（画面の試験 1 本は「一.sbr」を開く）。Windows では動かしていない。
