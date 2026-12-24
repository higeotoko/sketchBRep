# レーン reviewfix1：review10 §2 と excheck1 §4 の不具合の直し

日付：2026-12-25。基点：origin/lane/review10（994520b8）。origin/lane/codereview3（a2ce84a7、土台の赤の直し）と origin/lane/base481（23f95fac）を merge 済み。
**手元では組んでいない**（決まり）。テストは CI だけが頼り。CI の結果は §6。

## 1. 直した物

| 元 | 直した事 | 場所 | テスト |
|---|---|---|---|
| review10 1 採光の H・D | 開口の面より後ろの部分（棟、下屋の奥の 2 階）も測り、一番小さい比を使う | `Schedules.cpp` | `SheetFix2.DaylightCountsTheUpperStoreySetBack` |
| 2 勝手口ドア | ガラスの面積の入力（`set_opening_daylight` の `glass_m2`、プロパティの「ガラス」）。入れたらその面積で数える。無い開き戸は今まで通り全面だが、それで足りている室は**要確認**と言う | `Schedules`・`Modeler`・`CommandApi`・`PropertiesPanel` | `ADoorsGlassIsCountedForDaylight` |
| 5 高さの起点 | 高さの検討の地盤面と平均地盤面（区域分けの時はどれか）が 5 mm を超えて違う時、`height_ground_differs` | `InputDiffers.cpp` | `TheHeightStudysGroundIsHeldToTheAverageGround` |
| 6 基礎壁の行 | 「未入力」なのに「適」→「どちらの部分の基準でも満たす」。土間が有り立上りの断熱が無い時は「該当部位なし」でなく「未入力」 | `EnergyDesignStatement.cpp` | `EnergyFix.TheFoundationsInsulation…`（前半だけ。後半の土間の行は無し） |
| 7 庇 | 立面図・配置図には前から出ていた。無かった平面図（その階は破線、上の階は見える線）と外部仕上表に足した | `Drawing.cpp`・`Schedules.cpp`・`SheetNotes.cpp`・`SpecSheet.cpp` | `ACanopyIsOnThePlansAndTheFinishes` |
| 8 天井高（K） | 矩計図の表が、吹抜けの高さ 5,300 を LDK の「天井高」と書いていた →「吹抜けの天井まで 5,300」と「仕上げ表の天井高 2,400」 | `SectionDetails.cpp` | `Kanabakari.UnderAVoidTheRoomGoesUpToItsCeiling` |
| 9・excheck1 5 無い紙への参照 | 提出用から外した紙を「詳しくは」から除く。「構造詳細図（…）」は「（添付を要しない図書）」 | `SubmissionSet.cpp`・`Schedules.cpp`・`DrawingSetCheck.cpp` | `test_submitset.cpp` 2 件 |
| 10・14 画面の言葉 | 提出用で「（設備 ▸ …）」も除く（「›」だけ見ていた） | `SubmissionSet.cpp` | `test_readfix.cpp` |
| 12 符号の数 4 と 12（N） | **火打梁**。3 枚の伏図に 4 本ずつ有るのに、一式の部材符号表は 1 枚目の数だけだった。建物全体の数にした | `PrecutTables.cpp`・`Schedules.cpp` | `Precut1.MarksTableCountsTheWholeModel` |
| 13 表の丸め | 壁量計算表の地震の係数を、要る時は 2 桁に（30.3 → 30.29）。書いた値の掛け算と合わない時は、そう注に書く | `Schedules.cpp` | 無し |
| 14 表題欄 | 2 行の字を 3.0 mm までに（枠まで 0.25 → 0.5 mm） | `DrawingSheet.cpp` | 無し |
| excheck1 1 最短の壁の名前 | 0.5 mm 以内は、モデルで先の壁 | `Zoning.cpp` | `OfWallsAsNearTheFirstIsNamed` |
| excheck1 2 H の「面 1,300」 | 下 | `Zoning.cpp`・`DistrictPlanSheets.cpp` | `TheNearestPointOfAWallAlongTheBoundaryDoesNotJump` |
| excheck1 4 「1/250 ＞ 1/250」 | 限度を超えた時だけ、違いが見える桁まで書く | `BeamCheck.cpp` `sagDenominatorText` | `ReviewFix1.ADeflectionJustOverTheLimitReadsSo` |

### H の配置図が開き直しで変わる原因

台本から組んだ H と、保存して開き直した H の配置図を、前からある CLI（housemerge1 の版）で書き出して比べ、再現した。境界と平行な壁は、
どの点も境界から同じ距離で、`<` だけで選ぶので、丸めの差で測る点が壁の端から端へ移っていた（図の上で Y 25,564 と 21,829）。
excheck1 の「測る点も同じ」は、ここについては違った。0.01 mm 以内は同じ距離と見て、位置（X、次に Y の小さい方）で決める。
**直した後の H での確認はしていない**（ビルドが無いため）。確かめたら `check_examples.py` の `KNOWN_AFTER_REOPENING` を消せる。

### 根拠と決め

- 採光：建築基準法施行令 第20条第2項第1号（e-Gov 法令 API、2026-12-25 取得、施行日 2026-11-24 の版）「開口部の直上垂直面から後退し、又は突出する部分がある場合においては、その部分を含み」。係数は下がる側にだけ動く。同じ敷地の別の建物や、向かい合う部分までの距離は見ていない。
- ドアのガラスは、推し量らず入力にした。未入力を 0 とすると、今までの例題の答えが理由なく変わるので、全面のまま「要確認」にした。
- 起点の違いは error でなく警告。北側斜線などで起点を別に取る場合があり、アプリは決めない。
- 部材符号表の本数は、図の横に付く 1 枚ごとの表では、その図の数のまま。

## 2. 調べて、直さなかった物

- 11 N の 2 階の天井線：housemerge1 の版で書き出した A-A 断面には、子供室の天井線（FL+2,400）が有った。直す物は無い。
- 14 耐力壁の符号と金物の記号：同じ版の J・K・N の 10 枚で、字どうし・字と ○ の重なりを寸法から計算して 0 件。絵では見ていない。
- 10 都市計画区域の未入力：申請書は四角を全部空けて「未入力」と書く。誤りとは言えないので、そのまま。
- 13 見付面積の 25 mm の刻み：残した。`WindLoad.cpp` は `lane/sheeteyes1` が直している途中で、重なる。軒の下の空気の扱いも同じ。
- 4 N 値の L：**要確認**のまま。
- 6 の「床断熱」の印：housefix1 が同じ所を変えたので触っていない。
- excheck1 6 `generate_foundation` が杭で遅い：手を付けていない。
- N の仕様表の「床下地合板 910×12 mm … t28」のように寸法の並びが材ごとに違う所を見かけた。確かめていない。

## 3. 他の枝で済んでいる・途中の物

- `housefix2`：耐力壁の付かない柱の留め方（3）、吹抜けの気積（8 の一部）、土間の仕上げ・小屋裏換気（11 の一部）、電気こんろの内装制限（excheck1 3）。
- `drawpolish2`（途中）：下屋伏図の高さの注（11）、行頭の「。」、引出線の誤検知（14）。
- `sheeteyes1`（途中）：けらば側の軒先断面（11）、見付面積の抜け、引出線の先のずれ、耐力壁の記号の位置。

## 4. 組み合わせる人へ

- `drawpolish2` の `sagDenominator` と、ここの `sagDenominatorText` は同じ直し。**片方だけ残す**。
- golden が動く見込み：庇の有る家の平面図、外部仕上表、仕様表の「詳しくは」、採光表、設計内容説明書、壁量計算表、部材符号表、矩計図の表、表題欄が 2 行の紙。golden と例題は commit していない。
- 採光の係数が下がる窓では、例題の入力の係数と違うと `daylight_factor_differs` が出る。例題の合否が変わるかは確かめていない。

## 5. 土台の review10 から来た赤（CI 51619609282、3e05941a）

| 赤 | 原因 | した事 |
|---|---|---|
| `Forms1H.TheFormsAreFilled…`、`Forms2H.CheckTellsMissing…`、`OtherLaw1H.*` 2 件、`OtherLaw2H.ThreeStoreys…`、`ReadfixExampleH…` 2 件 | review10 の `outside_rule` が、例題 H の根入れ 50 mm（GL−400 の側。告示1347号 第1 第3項四号の 120 mm 未満）を error と言うようになった。テストは「error 0」を待っていた | **アプリが正しい**。H の入力の不足（review10 §3）なので H は直さない。テストは、その 1 件が**ちょうど 1 回**言われ、他の error が無い事を見る（`ExampleHouse` の `otherErrorsOfHouseH`）。error を数えない事にはしていない |
| `Schedules.TheTypesOfFloorsAndRoofsAreListed` | review10 が、同じ種類名で厚さが違う物を行に分けた（前は 1 行で、1 つ目の値だけ） | **アプリが正しい**。テストを 3 行（150 と 200 が 1 行ずつ）に。厚さをそろえた後は 1 行・数 2 も見る |
| `Struct2.SidePartsShowTheirFloorAreaGround` | review10 が「下側」を「南側」にした | **アプリが正しい**。テストの言葉を直した |
| `Fuzz1.ShortRunOnTheEmptyModel` | `set_site_boundary` の `points` で、核の断りがそのまま出た | アプリを直した。同じ位置の点は、何番目と何番目かを言って先に断る。それ以外で核が断った時も、日本語で断る。テスト `ASiteWithOnePointTwiceIsRefusedByItsCorners` |
| `GoldenSheets` | 下 | 下 |
| `gui_phase1_2`・`gui_phase1_6`（一覧の外） | 行の数 10 → 11、手数料の面積の単位 | codereview3 の merge で入った直しで済むはず。CI で見る |

- **Fuzz1 の元の点の並びは、突き止めていない。** 前の版の CLI で点を約 1 万通り試したが、続いて同じ点は前から英語の
  「Polygon has coincident consecutive points」で断られ、核の断りは出なかった。同じ事がまた起きた時に分かるよう、テストは
  見つけた手の引数も書くようにした。
- **golden は commit していない**（取り込みの時にまとめ役が一度だけ作り直す）。CI では `GoldenSheets` の 1 件が赤のまま。差は次の 3 枚で、どれも意図した物（CI 51619609282）：

| 紙 | 差 | 理由（review10、994520b8） |
|---|---|---|
| A-00 表紙 | 「構造は仕様規定（…）」→「構造は壁量・柱の小径・N値・四分割の値（構造の確かめ方は未入力）」 | 構造の確かめ方を入れていないのに、仕様規定と言い切っていた |
| A-02 計画概要 | 「防火の規定との照合はしていません」→「外壁・軒裏・開口部の照合は延焼確認の表」 | 照合は延焼確認の表でしているので、そこを指す |
| A-12 室の表 | 「天井高 (mm)」の列（2400・未入力）と、その縦線 1 本 | 室ごとの天井高の列を足した |

### 取り込み前の点検（mergereview_1225）で出た物

| 物 | 原因 | 直し | テスト |
|---|---|---|---|
| 仕様表の「土台と基礎の緊結」に M16 が載る | review10 が金物の一覧に足した M16（引き寄せ金物用）の行を、最後の「アンカーボルト」として拾っていた | M16 の行を飛ばす（`SubmissionSet.cpp`） | `Precut1ExampleF.TheStemTheHoldDowns…` |
| こんろのある居室で、排気への道の切れを見落とす | `reaches` を、こんろの注の後の else if の中だけで決めていた | 注より前に決め、注にも経路の事を足す（`ventilationPaths`） | `Review10.AWayThatDoesNotReachTheExhaust…` |
| 開口を小さくすると、入れたガラスが開口より大きいまま採光に数えられる（この枝で足した物） | 開口以下かを、入れた時しか見ていなかった | 開口の面積までにし、採光表に「要確認」と書く（`Schedules.h`・`Schedules.cpp`） | `SheetFix2.ADoorsGlassIsCountedForDaylight` |

点検の「後でよい物」は直していない。

## 6. 確認

- `tools/lint/portable_cpp.py`：変えたファイルで 0 件。
- CI 51650876744（7436650c、Linux）：計算テスト 2,601 本のうち赤は 2 本、GUI 116 本は全部通過。赤の 1 本は `GoldenSheets`（上の表の 3 枚と同じ差で、
  ほかの紙に差は無い）。もう 1 本の `SubmitSet.AClassThreeHouse…` はアプリの間違い：図面リストの「外しました（…）」の注は紙に収まるよう
  行に折られ、2 行目からは目印の言葉が無いので「無い紙への参照」と言っていた。提出用の図面リストの紙では、構造詳細図の名前を参照と
  見ないようにした（`DrawingSetCheck.cpp`）。直した後の CI は、この commit の run で見る。
- GUI 自動確認は CI の中だけ。Windows 実機確認・直した紙を絵で見る事は、していない。
