# rebarcorner1：基礎の配筋の詳細（隅・T 字・十字、底盤の隅、人通口・スリーブ、土間）と鉄筋の一覧

`lane/rebarcorner1`（`lane/base514` の 6466ae5a から）。実施図の構造詳細図だけに足す。確認申請の図（提出用）は変わらない。

## 作った物

| 図 | 何を描くか | 元のデータ |
|---|---|---|
| 立上りの隅（L）・T 字・十字（平面） | 主筋の折り曲げと重ね・定着、隅の補強筋、縦筋、かぶり | 基礎の立体から立上りの線を読み、当てはまる通り芯の交点を全部書く |
| 底盤の隅（布）・耐圧盤の隅（べた） | 両端の筋の折り曲げ、底盤筋の通し方、根入れ部 | `inputs.rebar` と底盤の寸法 |
| 耐圧盤の鉄筋の重ね | 隣どうしで位置をずらす形。寸法は入力がある時だけ | `lap`・`lap_shift`・`lap_place` |
| 人通口の縦の断面 | 切られる縦筋、開口の横筋、残るコンクリート | 人通口の `reinforcement`（横から見た図は前からの「人通口まわりの補強」） |
| スリーブの補強 | 斜め・縦・横の筋、当たる主筋・腹筋 | 配管の `sleeve`・`sleeve_bars`（「斜め 4-D13・縦 2-D13・横 2-D10」の字を読む） |
| 土間・ポーチの配筋（断面） | 網の筋、立上りからの差し筋、テラス基礎 | 土間・ポーチの部材と、新しい入力 |
| 鉄筋の一覧（表） | 鉄筋・径と間隔・使う所・形・端と重ね | 同じ入力。最初の紙の脇に付く |

コード：`RebarDetails.h`（公開の口）、`RebarPanels`（1 図ずつの部品と A3 への割付）、`RebarJoints`・`RebarOpenings`・`RebarEarthFloors`・`RebarList`。紙に入れる所は `Schedules.cpp`。`FoundationSection*`・`FoundationDeep*`・`FoundationStepPassage`・`FoundationOutdoor`・`SectionInk` は変えていない（呼ぶだけ）。

絵（例題の写しに**架空の長さ**を入れた物。保存していない）：`rebarcorner1_e_joints.png`（E・布）、`rebarcorner1_h_openings.png`（H・べた）、`rebarcorner1_i_porch.png`（I・ポーチと独立柱のある家）。

## 新しい入力

`generate_foundation` の `inputs.rebar`（MCP）と、窓「配筋・人通口」の新しいページ「隅・重ね・土間」。

- `corner {bar, count, leg}`：隅の補強筋（leg は片足 mm）
- `lap_shift`（mm）・`lap_place`（言葉）：耐圧盤の重ねのずらしと位置
- `earth_floor {bar, pitch, cover}`・`earth_dowel {bar, pitch}`・`porch_floor {bar, pitch, cover}`：cover は上端からの mm
- 前からあって窓に無かった `anchorage`・`bend`・`hook_tail` の欄も足した。前は窓で「適用」しても触れなかった値が、これからは欄を空にすると消える。

## 決めた事

- 入力の無い長さ・本数は「未入力」。鉄筋そのものが無い時は破線で位置だけ示す。破線・仮の長さに数字は付けない。
- 告示や標準図の数値は既定値にも注にも入れない。強さに足りるかは「未評価」と紙に書く。
- 同じ形の所は 1 図にまとめ、向きは回して・裏返して使うと注に書く。立上りの幅が違えば別の図。
- 折り曲げの重ねは曲げの外面から、T 字の定着は通る立上りの面から鉄筋に沿って測る形で描く（**設計者の決めが違えば直す**）。
- 入らない筋は描かずに「要確認」。主筋が入らない幅の立上りも、図を黙って省かず注に書く。
- スリーブは「コンクリートに入るか」「どの筋に当たるか」が同じ物だけを 1 図にする。当たる横の筋は切って描いて要確認、縦の筋は脇へ寄せる。
- スリーブの径が無い時は管の字の数字で描き、そう書く（16A などの呼び径は実際の外径ではない）。
- 補強の字が読めない時（既製品の名前など）は、字をそのまま書いて形は描かない。
- 斜め筋が 45° で納まらない時は、かぶりの所で水平に折る（前からの人通口の図と同じ）。

## 形を決める時に見た公開資料（2026-12-30 UTC に読む。図・文は写していない）

1. 三重県伊賀市が公開する工事図「鉄筋コンクリート構造配筋標準図」：https://www.city.iga.lg.jp/cmsfiles/contents/0000004/4704/zumen9.pdf （継手の位置、土間の接合、開口・貫通孔の補強、直交する壁の隅）
2. 国土交通省 住宅・建築物技術高度化事業「住宅用基礎梁の接合部補強構造」：https://www.mlit.go.jp/common/001247161.pdf （L 形の隅。研究段階の提案なので形の参考だけ）
3. 鹿児島市「布基礎やべた基礎の…補強筋には原則フックが必要」：https://www.city.kagoshima.lg.jp/kensetu/kenchiku/kenshido/documents/kisonohokyoukin.pdf （配筋の例）

## 変わる紙

実施図の「構造詳細図（立上り・底盤の隅の配筋）」「構造詳細図（開口・土間の配筋）」が、配筋の入力がある家に合わせて 2〜6 枚ほど（見た例題では H が一番多く 6 枚）増える（多いと「その2」…）。後ろの紙の番号がずれる。**golden（tests/data/golden_sheets.json）は触っていない**ので、取り込む時に本体で見直す。

## 確認

| 段階 | 結果（Linux、2026-12-30） |
|---|---|
| 計算テスト済み | 新しい 10 本（`RebarCorner1*`・`RebarSleeve*`）は合格。関係する既存の試験と合わせて 553 本を流し、545 本合格・**8 本不合格**。8 本は元の版（6466ae5a）を組んで流しても同じ字で落ちるので、このレーンの変更が原因ではない（直していない） |
| GUI 自動確認済み | `gui_rebarloft`（新しい頁の入力・保存・読み直し・空にして消す、を足した）・`gui_detailrest2`・`gui_codereview14` が合格 |
| Windows 実機確認 | していない |
| 絵 | 例題 E・H・I の写しと F・G・J・K・N（そのまま）で、紙の検査と鉄筋の当たりの検査に指摘なし。目で見たのは E・H・I と試験の家 |
| 全件・CI | core 全件と GUI 全件は流していない。CI の結果は見ていない |

元の版から落ちている 8 本：`LawSafe1Examples.TheRowsAreAsWritten` の E・F・G・J・K・N（保存した控えとの比べ）、`LowerFix2.TheFiguresAreTheSameWithTheFrameAndTheFoundationHidden`、`RefCompare3.TheFoundationUnderTheGroundIsOnTheConstructionSheetsOnly`。

`python3 tools/lint/portable_cpp.py`（全体と `--changed origin/lane/base514`）は 0 件。

## 残り

- `lane/base514` はこのレーンの後に進んでいる（codereview15・mcpaudit2 など）。他の枝を取り込まない決まりなので、合わせた版は試していない。codereview15 は基礎のスリーブの表を直しているので、取り込みの後に `RebarCorner1*` を流す。
- 直角でない取合い（斜めの立上り）、段差のある所の隅は描かない。段差の断面は前からの図。
- ポーチの段の鉄筋・独立柱の基礎の隅は入力の欄が無い（段は注で言う）。
- 土間の縁を厚くする形（増し打ち）は、部材に無いので描かない。
- 複数の基礎計画がある家では、スリーブ・土間・ポーチは最初の計画の配筋で描く。
- コンクリートの印は `lane/marks1` を取り込むとそちらの形に変わる。取り込み後に絵をもう一度見る。
