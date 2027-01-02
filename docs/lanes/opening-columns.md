# レーン opening-columns：開口の両側の柱、通り芯に揃える案、窓の中で省いた通し柱の 2 階の部分（A1-11・A1-15 の残り）

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/opening-columns`（作業ブランチ 52eb84d から）。日付 2026-12-02。

もとにした決定：

- docs/406 §2（A1-11）案 A（オーナー、2026-12-02）：幅 910 を超える開口の両側に柱を足す事を、生成の設定で選べる。既定は「足さない」。開口の位置を通り芯に揃える提案はステータスに出す。
- docs/406「決まった事・その 2」の 5（オーナー、2026-12-02）：1 階の窓の中で省いた通し柱の 2 階の部分は、2 階の管柱として残す。
  支えの無い時の扱いは、まとめ役の判断（2026-12-02、案 B）：胴差の上の柱として残し、黙らずに知らせる。

## 作った物

### 1. 開口の両側の柱（入力 `opening_side_columns`：`none` 既定 / `auto`）

`generate_frame`（recipe `post_beam_2storey`）の入力。`openingConflicts()`（開口の中の柱を省く、docs/343）の後、`beamSupports()`（struct3）の前に動く
（`ConstructionFrame.cpp` の `openingSideColumns()`）。

- **対象**：`opening_hosts` の開口で、幅がモジュールを超える物（ふつうの 910 の通り芯で「910 を超える」。メーターモジュール 1,000 なら 1,000）。X か Y に沿う壁だけ。
- **どこに**：壁の線の上で、半モジュールの刻み（910 なら 455。最初の通り芯から数える）のうち、柱の断面（105）が開口に掛からない一番近い所。両側に 1 本ずつ。
  例：幅 1,650 の窓が 1,450〜3,100 → 柱は 1,365 と 3,185（「X2+455・Y1」「X4+455・Y1」）。
- **足さない時**（どれかに当たれば足さない）：
  - 開口の端からその点までに、もう柱が立っている（その開口の脇の柱がある）。
  - その点が別の開口に当たる。
  - 1 階：その点に土台が無い。2 階：その点で 2 階の床梁（胴差）が下から支えられていない（下に柱・梁が無い）。struct3 の `beam_supports` と同じ決まり。
  - その点の上に柱の頭を受ける横架材（胴差・床梁・桁）が無い。
  - 足さなかった側は warnings に「開口の脇の柱を足せませんでした：（壁）開口n の始め／終わりの側（位置）。（理由）」と出す。
- **高さ**：1 階は土台の上から、上の一番低い横架材（2 階建てなら胴差）の下まで。2 階は胴差の上から桁の下まで。柱頭・柱脚の金物（`column_connection`）も付ける。
- **間柱**：柱の立つ所の間柱は外す（柱が代わる）。
- **キー**：`opening/<n>/side/<0|1>/<階>`、金物は 1 階 `opening/<n>/side/<k>/foot|head`、2 階 `.../side/<k>/2/foot|head`（N 値の表が金物を探す決まり、docs/360 と同じ形）。
- **知らせる**：結果 `added_side_columns`（キー・位置・階・壁・開口の番号・どちら側・幅）、部材の属性 `opening_side`（壁と開口）。
- 新しい構造の値は決めていない。刻みは架構のモジュール、柱の断面は手引きの断面。

### 2. 通り芯に揃える案（結果 `opening_alignment`、開口は動かさない）

`openingAlignment()`。設定に関係なく、`opening_hosts` の開口のうち、通り芯の上の壁にある物を見る。

- その開口が収まる一番狭い「通り芯の柱の組」（柱の断面が掛からない）を探す。今その組の間に収まっていなければ、組の真ん中に動かす量のうち一番小さい物を案にする
  （同じ壁・同じ階の別の開口に重なる案は出さない。同じ量の時は始めの側の組）。
- 例：1 階 Y1 の 1,650 の窓（中心 2,275）→「X 方向に -455 mm 動かすと、通り芯 X2・X4 の柱の間に収まります」。
- 結果に `opening_alignment`（壁・開口・階・通り・向き・`shift_mm`・`between`・`text`）。
- 画面：架構のプレビューの時、ステータスに「開口を通り芯に揃える案 n 件（ほかはプレビューの文のツールチップ）：（1 件目）」。ツールチップに全部。

### 3. 1 階の窓の中で省いた通し柱の 2 階の部分（入力 `through_column_upper_in_openings`：`keep` 既定 / `drop`）

`omit_columns_in_openings`（docs/343）で、1 階の開口に当たって省いた通し柱は、今までは 2 階の部分も一緒に消えていた（struct3 の「残り」の 2）。
`keepUpperColumns()` で、2 階の部分を管柱 `column/i/j/2`（柱頭・柱脚の金物つき）として残す。2 階の部分も 2 階の開口の中なら、今までどおり省く。

- 下で支えられている時（その点の胴差・床梁の下に柱・梁がある）は、ふつうの管柱として立てる。
- **支えが無い時**（ふつうはこちら。下の 1 階の柱が、省いた柱そのもののため）も、胴差（床梁）の上の柱として残す（まとめ役の案 B）。黙って残さない：
  - warnings：「1階の開口の中で省いた通し柱 X8Y1 の2階の部分を、管柱 column/7/0/2 として残しました。胴差が開口の上で2階の柱を受けます（梁の大きさは未評価）。…」
  - 部材の属性：柱に `beam_over_opening`（同じ文）と `kept_from_through_column`、受ける胴差・床梁に `carries_column`（柱のキー）。
  - `check_frame` の TMB-01 に「要確認」（`status: not_evaluated`、`reason_code: column_on_beam_over_opening`）。`targets` に柱と受ける胴差・床梁の ID を入れる
    （結果の行から、その柱と胴差へ跳べる）。今までの TMB-01 は胴差を「受け梁あり」として pass にしていた所。
  - 結果 `kept_upper_columns`（キー・位置・`kept`・`held`・受ける梁）。
- 受ける横架材が 1 本も無い時は残さず、warnings と `kept_upper_columns`（`kept: false`, `why: no_beam`）で知らせる。
- 梁の大きさ（胴差が柱を受けて足りるか）は評価しない（docs/52：スパンから梁せいを決めない）。合格にはしない（「未評価」）。

### 4. 画面と AI（同じ入力、B-09）

- **木造架構を作成**（`TimberFrameDialog.cpp`）に「幅がモジュール（910）を超える開口の両側に、柱を足す」のチェック（既定は外れ）。保存した入力を開き直すと出す。
- プレビューの文に「開口の脇に柱を n 本足しました。」、ツールチップに 1 本ずつ（位置・キー・壁と開口）と揃える案。
- `propose` の結果に `added_side_columns`・`opening_alignment`（`MainWindow.cpp` の数行）。
- AI：`generate_frame` の説明に `opening_side_columns`・`through_column_upper_in_openings` を 1 行ずつ（`CommandApi.cpp`）。
- `through_column_upper_in_openings` は画面に欄を作っていない（既定の keep で直感どおりに動くため。`omit_columns_in_openings` も画面に無い）。

## 例題F の数（前後）

`tools/examples/example_f_calls.json`（台本が書く呼び出し）のうち、架構・壁・開口の所を、コアのテストでそのまま流し直した
（`SideColumns.ExampleFEaveJointWarningGoes`。台本は変えていない）。数は `generate_frame` の counts と、COM-01（部材の重なり）の行の数。

| | 柱（管柱） | 柱頭・柱脚の金物 | 間柱 | 架構の継手の warnings | COM-01 |
|---|---|---|---|---|---|
| このレーンの前（`drop`・`none`） | 22 | 86 | 83 | 1（桁） | 574 |
| 既定（`keep`・`none`）＝台本のまま | 26（+4） | 94（+8） | 83 | 1（桁） | 590 |
| `keep`・`opening_side_columns: auto` | 33（+7） | 108（+14） | 77（−6） | **0** | 594 |

- **残った 2 階の管柱（既定で増える 4 本）**：X1Y7（洗面 西の窓）・X8Y1（LDK 南2 の掃き出し）・X9Y3（LDK-和室の引戸）・X9Y6（ホール-玄関の扉）。どれも下で支えられていないので、
  胴差（床梁）の上の柱。warnings 4 行と check_frame TMB-01 の「要確認」4 行が増える。
- **COM-01 の増え（574→590）の中身**：新しい重なりの組は 8 組。X8Y1 の 2 階の柱と 2 階の筋かい 2 本（筋かいを柱の芯まで描く簡略形。今まで柱が無かった所に柱が戻った）、
  X9Y3・X9Y6 の 2 階の柱と下屋の母屋・母屋の束・垂木（6 組）。下屋の母屋と X9 の柱の重なりは、隣の X9 の通し柱（Y1・Y2・Y4・Y5・Y7〜Y9）にも前から同じ物がある
  （このレーンでは直していない。下の「残り」）。
- **開口の脇の柱（auto で足す 7 本）**：1 階 X2+455・Y1、X4+455・Y1（LDK 南1）、X7Y1（LDK 南2 の西の脇）、X13Y2+455・X13Y4+455（和室 東）、
  2 階 X2+455・Y1、X4+455・Y1（主寝室 南）。子供室 南の両脇（X5+455・X7+455）は、下に 1 階の柱が無い（LDK 南2 の中・間柱の所）ので足さず、warnings に 2 行。
  増える COM-01 は 4。
- **桁の継手（struct3 の残り）**：`auto` で南の軒げたの継手の warnings が消える（主寝室 南の東の脇の柱 3,185 から持ち出した所で、梁を受けない柱の間に継げる）。
  既定（`none`）では残る（X8Y1 の 2 階の管柱が戻っても、4,000 の中に梁を受けない柱の間が無い）。
- **揃える案**：例題F で 12 件（1 階 7・2 階 5）。例「1階・Y1 通り・幅 1650：X 方向に -455 mm 動かすと、通り芯 X2・X4 の柱の間に収まります」。

## 確かめ

### 計算テスト済み

- 新しいファイル `tests/test_frame_opening_side_columns.cpp`（6 件、`SideColumns.*`）。コマンド `generate_frame`（MCP と同じ経路）で作る。
  - `WideOpeningsGetAColumnEachSide`：8×4・2 階建て、1・2 階の Y1 に 1,650 の窓（2,275）。`auto` で柱 4 本（1,365・3,185 の 1・2 階）、位置の名前「X2+455・Y1」、
    1 階は 2FL より下・2 階は胴差の上、属性 `opening_side`、金物のキー、1,365 の間柱が無くなる、COM-01 が増えない、作り直しても入力が残る。
  - `NoneAddsNothing`：既定・`none` では何も足さず、柱の並びが同じ、間柱も残る。
  - `SecondStoreyNeedsAColumnUnderAndNarrowOnesGetNone`：2 階だけの窓は、下に柱が無いので足さず warnings。780 の窓は対象外。
  - `AlignmentIsProposedNotMade`：2,275 の窓に ±455 の案、2 階の 5,460 の窓（X5〜X7 の間に収まる）には案なし、開口は動いていない。
  - `UpperPartOfAThroughColumnInAWindowStaysOnTheRimBeam`：1 階の窓（2,730）の中の通し柱 X4Y1 の 2 階の部分が `column/3/0/2` として胴差の上に残る（柱脚＝胴差の天端）、
    `kept_upper_columns`（held: false）、warnings、属性、check_frame TMB-01 の要確認（targets に柱と胴差）。`drop` では今までどおり消える。
  - `ExampleFEaveJointWarningGoes`：上の例題F の表（`drop`／既定／`auto` の 3 つ）。残る 2 階の管柱 4 本の位置、`auto` で継手の warnings 0。
- `test core` 全件：実行 1116・パス 1108・スキップ 8（失敗 0）。`GoldenSheets.TheDrawingSetSaysWhatItSaidBefore` も通った（golden の模型に架構が無いので、既定の変更は golden に出ない）。
  既定（足さない）で今のテスト（struct3・rim-eave-runs・through-columns・lshape・frames）は全部そのまま通った。

### GUI 自動確認済み（Windows の実表示）

- 新しい実行ファイル `sbr_frame_opening_side_columns_gui_tests`（`tests/test_frame_opening_side_columns_gui.cpp`、ctest 名 `gui_frame_opening_side_columns`）：
  単独で 2 回流して 2 回ともパス（3 件）。
  - 架構を選んで「木造架構を作成」→ チェックは外れている → 付けてプレビュー → 文に「開口の脇に柱を 4 本足しました」、ツールチップに「開口の脇の柱: X2+455・Y1」、
    ステータスに「開口を通り芯に揃える案」「455 mm 動かすと」→ 適用で入力 `auto` が保存され、柱 4 本。
  - 開き直すとチェックが付いている → 外して適用 → 柱が無くなる。
- 既存：`sbr_frame_beam_supports_gui_tests`（3 件パス）、`sbr_gui_tests` の `--match 'timber|propos|frame|Frame'`（10 件パス）。GUI 全件は流していない（CI を正とする、docs/71 §4）。

### Windows 実機（人の操作）

- まだ。例題F をアプリ（MCP）で流してはいない（コアのテストで同じ呼び出しを流した）。

### Linux CI

- run 46906939644（コミット e57f87f）：成功。1147 件中 1147 件パス（GUI を含む、Xvfb）。Windows のジョブは通常の push では動かない（skipped、docs/09）。

## 残り

1. **下屋の母屋・束と X9 の柱の重なり**（COM-01）：例題F の X9 の柱は全部、下屋の母屋 `roof/lower/0/purlin/0` とその束・垂木に重なる（前からある。今回残した X9Y3・X9Y6 の 2 階の管柱も同じ形）。
   下屋の母屋を 2 階の壁の外に出すか、柱に取り付く形にするかは別の直し。
2. **胴差が 2 階の柱を受ける所の梁の大きさ**：評価していない（要確認で知らせるだけ）。梁せいの照査は docs/52 の対象外。
3. **開口の脇の柱とまぐさ**：まぐさ（`lintel`）は今までどおり開口の幅のまま。脇の柱の間まで延ばすかは決めていない。
4. **子供室 南の両脇**：下に 1 階の柱が無いので足せない（1 階の LDK 南2 の中・間柱の所）。1 階の窓と 2 階の窓の位置を揃える（揃える案）か、受け梁を入れるかは設計で。
5. 揃える案は「通り芯の柱の組の真ん中」に寄せる案だけ。開口の幅を変える案・壁の端に寄せる案は出していない。
6. `through_column_upper_in_openings` の画面の欄は作っていない（既定で動くため）。要るならダイアログに 1 つ足す。

## マージの注意

- ぶつかりやすいファイル：
  - `src/core/src/ConstructionFrame.cpp`：`Plan` に関数 4 つ（`openingSideColumns`・`openingAlignment`・`keepUpperColumns`・`axisPlace`／`beamOver`／`hostLabel`）、
    `openingConflicts()` の最後に 1 行、`generateFrame` に 2 行（呼び出し）と結果のキー 3 行、`#include <cstdio>`。
    レーン owner-small も通し柱の所を触る（`throughColumns()`・`verticals()`）。このレーンは `throughColumns()`・`verticals()` を変えていない。
  - `src/core/src/ConstructionCheck.cpp`：TMB-01 の枝に 1 つ（`beam_over_opening` の柱）。
  - `src/app/TimberFrameDialog.cpp`：チェック 1 つと入力 1 行、プレビューの文とステータス。
  - `src/app/MainWindow.cpp`：`propose` の結果に 2 つのキーを集める数行とツールチップの数行。
  - `src/core/src/CommandApi.cpp`：`generate_frame` の説明に 2 行。
  - `tests/CMakeLists.txt`：コアのテストに 1 行、そのファイルの `SBR_SOURCE_DIR` の定義 1 行、GUI の実行ファイルに 5 行のまとまり。
- **既定で数が変わる所**（`through_column_upper_in_openings: keep` が既定のため）：例題 E・F のように `omit_columns_in_openings` で通し柱を省いている架構は、
  2 階の管柱が戻る（例題F は +4 本・金物 +8・warnings +4・TMB-01 要確認 +4・COM-01 +16）。軸組図・伏図・N 値の表・接合金物の一覧（A-48）・継手仕口金物の図（A-47）の数が変わる。
  例題E の数はこのレーンでは見ていない（まとめ役が例題を作り直して確かめる）。
- `opening_side_columns` は既定 `none` なので、例題の台本に入れない限り数は変わらない。入れるかはまとめ役とオーナーが決める（入れると例題F の継手の warnings が 0 になる）。
- テストの小さな注意：`json::parse(...).at("results")` を range-for で回すと一時物が先に消える（struct3 のテストの `collisions()` にも同じ形がある。今のところ通っているが、たまたま）。
  このレーンの新しいテストでは変数に受けてから回した。
- docs/90 の約束：B-03（架構の画面の設定と、作り直しで同じ名前の入力）、B-07（足した柱・残した管柱は部材表・金物の数に入る）、
  B-08（黙って変えない：足した物・残した物を結果・画面・属性・チェックで知らせる）、B-09（画面と AI が同じ入力 `opening_side_columns`）。docs/90 §3 の表はまとめ役が直す。
- ロードマップ（docs/361）の直し案（まとめ役が直す）：A1-11 済（案 A）。A1-15 の残り「例題F の桁 1 か所」は、`opening_side_columns: auto` で消える（既定では残る）。
  A1-16 の続き（窓の中の通し柱の 2 階の部分）済。
