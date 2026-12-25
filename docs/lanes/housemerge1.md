# レーン housemerge1：housefix1・housefix2・reviewfix1・houses3 を取り込める形に合わせる

日付：2026-12-25　ブランチ：`lane/housemerge1`（`lane/codereview3` の a2ce84a7 から）

`origin/lane/housefix1`（a7ba900b）と `origin/lane/housefix2`（9319e200）を順に merge した。直した中身は [housefix1](houses2.md)（§6 の 1・2・3・5・11・12）と [housefix2.md](housefix2.md)。点検のノート（mergereview_1225）の指摘を確かめて直した。

## 1. ぶつかりの解き方

| 所 | 解き方 |
|---|---|
| `Drawing.cpp` 断面の断熱の印 | 両方。床の充填は大引などの間（housefix1）、屋根は軒に出さない（drawpolish1） |
| `Schedules.cpp` 機器表 | 両方。レンジフードの行（housefix2）の後に、換気の外の口の行（drawpolish1） |
| `Schedules.cpp`・`PrecutTables.cpp` アンカーボルト | 注の字は drawpolish1 の「印（凡例のアンカーボルト）」。実施図では「○（凡例のアンカーボルト M12）」。引き寄せ金物の M16 の行は housefix2 |
| `SheetAgreement.cpp`・`tests/CMakeLists.txt` | 両方を並べる |
| `tests/test_codereview3.cpp` | codereview3 の方（中身は同じ） |

## 2. 天井の穴（housefix1、`makeCeilings`）：黒。直した

作りかけの天井板は、名前を付けるまで種類が「床」なので、`holeWithoutCeiling` が「上の階の床」と数えていた。

- **ノートの寸法（階高 2,900・天井高 2,500、曲がる階段）だけでは起きなかった。** 穴が壁ぎわだと、板が壁の内側で止まる。残った細い帯が「開いている」と読まれ、「両側が開いていれば間も開ける」決まりで、たまたま正しくなる。
- 穴が壁から離れていると起きた。角に天井が残り、関係の無い壁を 1 本足すと天井が作り直される（番号が変わる）。
- 直し：穴を、板を作る前に調べる。
- テスト：`Housefix1.ACeilingBeingMadeIsNotTheFloorOverTheHole`。直す前に落ちる事を確かめた。

## 3. housefix2 の疑い 3 つ

| 疑い | 判定 | 理由 |
|---|---|---|
| 電気のこんろだけの台所を「対象外」 | **黒。直した** | 令の本文に決まりが無く、自分の文に「申請先に確かめる」と書きながら、確かめる印が付いていなかった。Web 検索の要約でも扱いは分かれていた（当たらないとする自治体の資料と、火気使用室として同じ扱いとする記事。**どちらも本文は開いていない**）。「要確認」にし、火と電気の台所が両方ある家でも注を出す。仕上げ表に「準不燃」の欄は作らない |
| 四分割の「南側」などの向き（`compassWord`） | 白 | `siteNorth->angle` は「+Y から時計回り」。`EnvelopeInputs.cpp`・`RoadZones.cpp` と同じ引き算 |
| 配置図の外構で `loop[1]`（`addSitePlanExterior`） | 白 | 線の外構は 2 点以上だけを受ける。ファイルから読む時も同じ検査を通る |

**値の変化**：最上階より下の階に電気のこんろだけの台所がある住宅は、内装制限の行が「対象外」から「要確認」になる。

## 4. ほかに入れた物

- `Surfaces.cpp`・`test_surfaces.cpp`：中空化の厚さの断り。作業ブランチにある 023a1bdb と同じ中身（`Fuzz1.TheShapeSomethingIsMadeFromStaysAsItWas` の赤のため）。
- include の抜け 4 件（`portable_cpp.py`）。

## 5. base483 と reviewfix1 を合わせた分

土台を `origin/lane/base483`（8a55bc0f）に上げ、続けて `origin/lane/reviewfix1`（ec042708、review10 を含む）を merge した。

### base483 とのぶつかり

展開図のレンジフード：refcompare3 も印（○に×）を描く。空気の向きが入っている物は refcompare3 の印、入っていない物だけ housefix2 の＋にした。字は「レンジフード H…」にそろえた。

### review10・reviewfix1 と重なる物（片方だけ残した）

| 物 | 残した方 | 消した物 |
|---|---|---|
| 引き寄せ金物の M16 の行 | housefix2 `holdDownBoltRows` | `holdDownBoltRow`。行が 1 つだけな事を `Precut1ExampleF` で見る |
| 四分割の側の言い方 | housefix2 `stripSideWord`（真北から。無ければ「図の下側」） | `quarterSideWords` とそのテスト |
| 内部の戸の内開き・外開き | housefix2（使う室から見た向き） | 名前から消す処理と、その注 |
| 寄棟のけらば | housefix2「―（けらば無し）」 | 「—」 |
| 平屋の 5 m の延焼線 | housefix2（`FireSpread.cpp`） | `Drawing.cpp` の条件 |
| N値計算の対象外の柱の注 | housefix2 `otherColumnNote`（留め方も書く） | review10 の本数だけの注 |
| 一式の部材符号表の本数 | housefix1 `completeMemberMarks`（長さの内訳も） | `countMarksInModel` |
| その他の区域 | sheeteyes1 `permitOtherZones`（base483） | `otherZonesOf` |
| 立上りの地盤の高い所 | base483。判定は同じ | reviewfix1 の同じ物 |
| たわみの「1/250 ＞ 1/250」 | reviewfix1 `sagDenominatorText` | `sagDenominator` |
| 隅柱の数の言い方と注意 | review10 `cornerColumnWords` | 前の式（下屋の隅を通し柱と同じに数えて注意が消える） |
| 換気の道 | 両方（`reaches`・`cutOff` と housefix2 の電気こんろ） | 無し |

**ノートの表と違えた所**：種類の表の、値ごとの行は review10 を勧めていたが、housefix1 にも同じ物があった（物の名前・断熱・登録した種類でも分ける）。こちらを残し、「寄棟はけらばを比べない」だけ review10 から入れた。

### houses3 を合わせた分

`origin/lane/houses3`（4d4baaed、wallsafe1 を含む）を merge した。その CI（51705167019）は、計算テストの赤が golden の 1 本だけ、GUI 116 本は全部緑。

| ぶつかった所 | 解き方 |
|---|---|
| 面積の表の容積率の限度（`DraftTables.cpp`） | houses3 の方。中身は sheeteyes1 と同じで、建蔽率の緩和後の値も見る |
| 日影規制の「対象外」（`ShadowRegulation.cpp`） | 両方。都道府県の条例だけの時の断りと、片流れの高い側の断りを、それぞれ見る（両方当たれば両方書く） |
| 四分割の表 | 側の言い方は `stripSideWord`、充足率・壁率比の書き方は wallsafe1 |
| 断面の測点の地面（`Drawing.cpp`）、include、`tests/CMakeLists.txt` | 両方 |

`tests/data/wallsafe1_examples.json`：例題 E・F・G・N の 1 階 Y の必要壁量が控えと違い、4 本が赤になった。base483 で例題の見付面積の入力を保存し直した後も、控えが前の値だったため（例：E 27.455 → 28.03 m）。base485 の e9f1c5cd と同じ中身にした。

## 6. golden で変わる紙（commit していない）

base483 の golden と比べて 6 枚。どれも元の枝の狙った変化で、ほかの差は無い。

| 紙 | 変わる所 | 元 |
|---|---|---|
| A-00 表紙 | 「構造は仕様規定（…）」→「構造は…の値（構造の確かめ方は未入力）」 | review10 |
| A-02 計画概要 | 「防火の規定との照合はしていません」→「外壁・軒裏・開口部の照合は延焼確認の表」 | review10 |
| A-11 建具表 | 「内開き・外開きは、その戸を使う室から見た向き…」の注が増える | housefix2 |
| A-12 室の表 | 「天井高 (mm)」の列（2400・未入力） | review10 |
| A-13 面積の表 | 「壁（壁ツールの壁）の中心線」が「壁の中心線」に | housefix2 |
| A-19 断熱範囲図（1FL） | 凡例に「床断熱の範囲（×印）」が増える | housefix2 |

## 7. 確認の段階

- 計算テスト（Windows、全件）：
  - base483＋housefix1・2（37f77aee）：2,623 本。赤は golden と、注の数え方が base483 と合わない `Housefix2.TheRangeHoodIsOnItsWall` の 2 本。後の方はテストを直し、次の版で緑。
  - reviewfix1 も合わせた版（c332d496）：2,642 本。緑 2,620・飛ばし 21・赤 1（golden、§6 の 6 枚）。
  - houses3 も合わせた版（9a2fb1b3）：2,684 本。緑 2,658・飛ばし 21・赤 5（golden と、上の控えの 4 本）。控えを直した後に `WallSafe1` の全部と golden を回し、赤は golden だけ。その後の全件は回していない。
- CI（Linux、4e44c413 ＝ base483＋housefix1・2）：赤は golden だけ。GUI 117 本は全部緑。最後の版の CI は待っていない。
- GUI 自動確認（c332d496 と 9a2fb1b3 の両方）：関係する 14 個の GUI テストの実行ファイルが緑。`sbr_gui_tests` は図面・構造・室・申請などの名前の物だけ回して緑。
- Windows 実機確認（人の操作）・直した紙を絵で見る事：していない。
- `portable_cpp.py`：a2ce84a7 から変えたファイルで 0 件。

## 8. base487 と houses4 を合わせた分

`origin/lane/base487`（4136f95e）と `origin/lane/houses4`（886c73cc）を順に merge した。houses4 はぶつからなかった。base487 は 13 ファイルぶつかった。

| 所 | 解き方 |
|---|---|
| `BeamCheck.cpp`（2 か所） | `sagDenominatorText`（reviewfix1） |
| `ColumnCheck.cpp` 隅柱 | 数え方は review10（2 階の部分の隅）。階は codereview4 の「地階を除く」で取る |
| `Drawing.cpp` 記号の無い柱の注 | `otherColumnNote`（housefix2）。drawpolish3 の本数の注は外した。両方残すと、留め方を入れた家でも「未入力」と言う |
| `Drawing.cpp` 部材符号の「@」 | 両方の条件をかける（隣に同じ材が見えない大引・間柱はまとめない、間に別の符号があればまとめない） |
| `DrawingStructMarks.cpp` 引き寄せ金物の柱 | 1 階かどうかは houses3 の `storey`。N値が決まっていない柱を「未評価」で残すのは codereview4 |
| `PrecutTables.cpp` M16 の行 | `holdDownBoltRows` 1 つ。codereview4 の「未評価」の行もそこへ移したので、提出用の表にも出る |
| `InteriorDetailSheets.cpp` 注 | drawpolish4 の「その紙にある物だけ」。レンジフードの＋の注（housefix2）も同じ決まりに入れた |
| `JointDetails.cpp` 平屋の梁 | drawpolish4（どちらも同じ不具合の直し） |
| `RoofPlan.cpp` けらばの注 | 屋根の線で見る方（housefix2）。言葉は同じ |
| `Schedules.cpp` 種類の表 | 値ごとに行を分ける方（housefix1）。drawpolish4 の「4.0・1.5 寸」は外し、そのテストは「どの勾配も表にある」を見る形に |
| `Schedules.cpp` 部材符号表 | 全部の組で `completeMemberMarks`。短い小屋束の注は housefix1（材の幅より短い物）で、drawpolish3 の 100 mm の注は外した |
| `SpecSheet.cpp` | 両方 |
| `WorkSetWords.cpp` | houses3。納まらない事は、断面詳細図の短い言葉（「床の厚さ」など）だけを外して行にする |

確かめた事（75869dac）：

- 計算テスト（Windows、全件）：2,736 本。緑 2,714・飛ばし 21・赤 1（golden。§6 と同じ 6 枚で、増えた紙は無い）。
- GUI 自動確認：関係する 18 個の GUI テストの実行ファイルと、`sbr_gui_tests` の図面・構造・室・申請などの分が緑。
- CI（Linux、51734270457）：計算テスト 2,749 本で赤は golden だけ。GUI 120 本は全部緑。
- Windows 実機確認（人の操作）・直した紙を絵で見る事：していない。

二重のまま残した所：100 mm より短い土台は、実施図の部材符号表に注が 2 つ出る。housefix1 の注は符号、drawpolish4 の注は場所を言うので、片方を消すと情報が減る。

## 9. base489 を合わせた分

`origin/lane/base489`（12cf5bd0。lawsafe1・refcompare5・exchange2・codereview5 入り）を merge した。ぶつかったのは 12 ファイル。

| 所 | 解き方 |
|---|---|
| `Schedules.cpp` 採光（後退した部分） | reviewfix1 と lawsafe1 が同じ誤りを直していた。測り方は lawsafe1 の 1 つにした（斜めの境界線も見る）。根拠の文に、何 mm 後退した所かを残した |
| `Schedules.cpp` シックハウスの換気回数 | 両方。床面積は壁芯（lawsafe1）、気積に上の吹抜けも入れる（housefix2）。気積が大きい方なので、回数は小さく出る（厳しい側） |
| `Schedules.cpp` 断熱の表 | 両方。lawsafe1 の要確認の後に、「層に納まらない」を見る |
| `DraftTables.cpp`・`Zoning.cpp` 建蔽率・容積率 | 限度の選び方は 1 つ。道路の限度の注は 1 回だけ。建蔽率は緩和後の限度（houses3）、定まらない時は「要確認」（lawsafe1） |
| `FireEnvelope.cpp` 内装制限 | 両方。閉じた室の外のこんろは要確認（lawsafe1）。電気のこんろだけの室は「対象外」と言わない（housemerge1） |
| `ShadowRegulation.cpp` 片流れの高い側 | 屋根から見る lawsafe1 の方。それが何も言わない時だけ、壁の上端から見る houses3 の方を言う |
| `EarthFloor`（3 ファイル） | 土間の仕上げの欄は 1 つ。巾木（housefix2）と「仕上げだけ変える」（refcompare5）は両方残し、そのボタンで巾木も変わる |
| `MepDrawing.cpp` | 両方。housefix2 の「管を器具の印まで引く」は、refcompare5 で位置を入れた器具ではその位置へ引く |
| `CommandApi.cpp`・`Schedules.h`・`tests/CMakeLists.txt` | 両方を並べる |

ぶつからずに二重になっていた物：

- 実施図の仕上げ表の土間の行。housefix2 の行がある表では、refcompare5 の「実施図の言葉にする処理」が行の数の違いで丸ごと止まり、部位の記号も出なくなっていた。実施図では refcompare5 の行 1 つにし、名前は「室名（土間）」に揃え、巾木の列を足した。
- 電気の図の「この図に描いていない電源」。使い道（IH・レンジフード・換気・給湯）を入れたコンセントがその階にある時は、その機器を言わない。

### 直した期待（わざと変わった物だけ）

- `lawsafe1_examples.json`：N値計算の行が 8 軒とも「参考」→「要確認」（耐力壁の付かない柱の留め方が未入力。housefix2）。例題 H の仕様基準（屋根の断熱）と K の内装制限（2 階建ての 1 階が電気のこんろだけ）も「要確認」。例題 F・G・K・N に「換気の穴と柱・梁・窓」の行が増えた（sheeteyes2。穴が筋かいに掛かる）。「適」の側に動いた行は無い。
- `test_codereview5.cpp` の隅柱：数え方が review10 の「2 階の部分の隅」なので 4 → 2。下屋の隅は別に 2 と数える。

## 10. sheeteyes2 を合わせた分

`lane/sheeteyes2`（039ef84d、base489 に合わせた版）を merge した。ぶつかったのは 3 ファイル。

| 所 | 解き方 |
|---|---|
| `SectionDetails.cpp` 矩計図の仕上げの表 | 両方。勾配天井は「平均」、上が吹抜けの室は「吹抜けの天井まで」と仕上げ表の天井高、天井の断熱も書く |
| `SheetNotes.cpp` 外部仕上表のポーチ | どちらも同じ直し。houses3 の方だけ |
| `SitePlanMarks.cpp` | 両方。片流れの凡例の言葉と、軒の下の出窓 |

ぶつからずに二重になっていた物：

- 平面図の下屋の矢印。houses3 と sheeteyes2 がどちらも面ごとに描き、同じ矢印が重なっていた。houses3 の方だけにした。
- 断面図の「線を描いていない高さの限度」の注が 2 行。高さの数字も書く review10 の方にし、sheeteyes2 の方は、道路斜線がこの断面に全く無い時だけ言う。
- 設備図の台所の管。sheeteyes2 が流しへ動かした端から、housefix2 の引き足しの線を引く（元の端から引くと口が 2 つに見える）。

確かめた事（base489 と sheeteyes2 の両方が入った版、bf6ec8dc とその後のテストの表の直し）：

- 計算テスト（Windows、全件 2,896 本）：緑 2,870・飛ばし 21・赤 5。赤のうち 4 本は例題 F・G・K・N の「換気の穴」の行で、期待の表に足した後に流し直して緑。残る赤は golden だけ。
- golden で変わる紙は 7 枚：A-00・A-02・A-11・A-12・A-13・A-19（前と同じ）と、A-09 矩計図（sheeteyes2。サッシを描くようにした分）。commit していない。
- GUI 自動確認（Windows）：関係する 19 個の実行ファイルが全部緑。`sbr_gui_tests` の関係する分は緑 64・飛ばし 1。
- Windows 実機確認（人の操作）・合わせた後の紙を絵で見る事：していない。
- CI（Linux、c98e8155、run 51768479186）：赤は 2 つ。(1) core 2,909 本のうち golden の 1 本。GUI 120 本は全部緑。(2) 例題の自動点検で、例題 H（.sbr）の error が 0 → 1。
- (2) の中身：べた基礎の根入れが GL から 450 mm、地盤の低い所（GL−400）では 50 mm で、告示 1347 号の 120 mm 以上に足りない。review10 が足した点検 `outside_rule` が言う。base489 と sheeteyes2 の紙にも同じ「規定外」の行は出ていて、点検が黙っていただけ。1 つ前の版の CI（run 51734270457）でも出ていたが、前の報告で落としていた。
- `tests/data/examples_expected.json` を今の答えに合わせて緑にする事はしない（規定外を見のがす事になるため）。例題 H の基礎か地盤の入力を、本体で直して保存し直す。

## 11. 残り（直していない）

- 上の階の床（スラブ）を足した・消した時は、次に壁・室・階段などを触るまで、階段の角の天井が古いまま（`followCeilings` が見る物に床が無い）。
- `Housefix1.JoinedMembersHaveNoShortPieces` は 600 mm 以上しか見ていない（決まりは 910）。
- 平屋の 5 m の延焼ラインを省く判定は、登録したレベルだけで決まる。2 階建てで 2FL が未登録の家は線が抜ける。
- 立面図の延焼の範囲：sheeteyes2 は、下の階から続いて上の階の床から 2 m 未満で終わる壁を「下の階の壁」（3 m）と見る。軒の低い 2 階（小屋裏のような 2 階）の壁も 3 m で描かれる。2 階に室がある所だけは 5 m にする直しが要る。延焼の表と点検の行は lawsafe1 の数え方（2 階以上は 5 m）のまま。
