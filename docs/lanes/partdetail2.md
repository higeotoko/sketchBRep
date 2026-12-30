# partdetail2：階段・上がり框・バルコニーと屋上の納まり

実施図の「部分詳細図」の続き（`detailrest2`・`detailrest3` の後）。レーン `lane/partdetail2`（`lane/base514` の 6466ae5a から）。提出用の図は変えない。

## 1. 作った物

| 図（A3） | 縮尺 | 描く物 |
|---|---|---|
| 部分詳細図（階段）：今までの名前のまま、図を置き換え | 1:10 | a 上がり始め、b 上がりきり。踏板・蹴込み板（踏板の裏の溝に差す）・側板かささら桁、床の下の受け材、上りきりの框、床・梁との取り合い、手すりと受け |
| 部分詳細図（階段の側板と手すり）：新しい | 1:10（d は紙に入れば 1:5） | c 段の横断（側板への差し込み・くさび・壁の下地・手すりの受け）、d 側板の内側の溝かささら桁の姿 |
| 部分詳細図（上がり框・土間）：新しい | 1:5 | 框、框の下の板、土間コンクリート・下地モルタル・仕上げ、配筋（入れた時だけ）、床・土台、式台（置いた時だけ） |
| 部分詳細図（バルコニーまわり）：今までの名前のまま、図を置き換え | 1:10 | 防水と下地・勾配・溝、建具の下と先の立上り、水切り、笠木、手すりの柱とボルト、先の桁、軒天、下の階の壁 |
| 部分詳細図（屋上まわり）：新しい | 1:10 | パラペットに囲まれた床。奥行きが 1,650 を超える時は途中を省く |

**入力**（材・厚さ・留め方）

- 画面：階段・土間のある室・バルコニー・屋上の床を選ぶ › プロパティの「納まり」›「材・厚さ・留め方...（未入力 n）」。1 つの窓で入れて 1 回の Undo。
- MCP：`detail_inputs {id?}`（欄・範囲・今の値・未入力・モデルから決まっている値）、`set_detail_inputs {id, values}`（渡した欄だけ変わる。`null`・`""` で消す）。
- 保存は属性 `detail_inputs` 1 つ。無い古いファイルはそのまま開き、全部「未入力」。
- 階段を「板」で作った時の踏板の厚さのように、モデルが持つ値はここで二度聞かない。

**式台**：造作の種類に足した（`place_furnishing` の `entrance_platform`）。近い上がり框の前に付き、高さは段差の半分を仮に入れる。近くに框が無い時はその場に置き、理由を言う。

コード：`DetailInputs`（欄）、`EntrancePlatform`（式台）、`DetailSheet`（描く道具）、`StairDetails`・`StepDetails`・`DeckDetails`（図）、`DetailInputsDialog`（窓）。`PartialDetails.cpp` は最後で呼ぶだけ。

約束（docs/90）：B-01（モデルの形から描く）・B-05（直すと図も変わる）・B-07（足りない物を言う）・B-09（MCP で同じ事ができる）。

## 2. 決めた事

- **入れない寸法は数字にしない**。部品は標準的な組み方で描き、名前に「未入力」、注に「大きさは読み取りません」と書く。
- **側板がモデルに無い階段**は、階段の幅の内側に標準の例で描き、注で断る。モデルの形は変えない。
- 二つの階段が隣り合う折り返しでは、板どうしが重なる側を避け、反対側の側板を描く。
- **先の桁が床より高い家**（例題 H・K）は、モデルのまま描いて、防水を桁の上まで巻き、柱を桁の上に立てる。「桁が床より 64 高い：モデルのまま」と書く。
- **屋上**と見るのは、床の縁に沿って 600 mm 以上続く、床より上に立つ低い壁がある床。上に屋根のある床や隣の部屋の床は数えない。
- 勾配・立上りは、住宅瑕疵担保責任保険の設計施工基準 第 8 条（1/50 以上、開口部の下 120 以上、それ以外 250 以上）を**参考**として表の注に書き、足りない時は「要確認」。保険の基準で、法令の合否ではない。建具の下に入れた立上りが入らない時も「要確認」。
- **建具の金物**（仕事の 4）は触っていない。建具の姿図・建具表に、入力の無い「材質・仕上げ・金物・引手の高さ・錠・枠まわり」をまとめて「未入力」と言う仕組みが既にある（`JoineryElevations.cpp` の `item(...)`、入力は `set_joinery_spec`）。
- レベル名「木造架構 1 2FL」はモデルの名前のまま出す。

## 3. 見た公開資料（読んだ日 2026-12-30。図・文は写していない）

- 住宅瑕疵担保責任保険 設計施工基準：https://www.mlit.go.jp/jutakukentiku/jutaku-kentiku.files/kashitanpocorner/dl_files/sekkei-kijun-pdf.pdf
- 国土技術政策総合研究所 資料 975 第Ⅳ章（バルコニーと外壁の取合い）：https://www.nilim.go.jp/lab/bcg/siryou/tnn/tnn0975pdf/ks097515.pdf
- 住宅保証機構「防水層の立ち上がり高さが 250 mm 未満となる場合の仕様集」：https://filebox.mamoris.jp/
- 階段（LIXIL の施工説明書）：https://assets.lixil.com/content/dam/lixil-assets/manual/oldmpi/2008/MDD_870701.pdf ・ https://assets.lixil.com/content/dam/lixil-assets/manual/oldmpi/2015/MDD_870699.pdf
- 上がり框：https://cdn.shopify.com/s/files/1/0674/4647/2998/files/kamachi.pdf （榎本金属）・ https://assets.lixil.com/content/dam/lixil-assets/manual/201704/MAN-433C.pdf （LIXIL、上り框・付け框・式台）
- 日本住宅・木材技術センターの木造住宅用標準納まり図（https://www.howtec.or.jp/files/libs/1844/201712141843309314.pdf）も見たが、構造の取合いだけで、階段・框・バルコニーは無かった。国交省の木造の標準詳細図で上がり框の納まりが載った物は見つけられず、框はメーカーの公開図 2 つで決めた。

## 4. 絵（値は架空）

- ![階段（例題 K の写し）](partdetail2_stair.png)
- ![バルコニー（例題 K の写し）](partdetail2_balcony.png)
- ![上がり框（例題 E の写し）](partdetail2_step.png)

## 5. 変わる紙

例題 E・H・K の写し（新しい欄は空）で、前の版と図の線・字を 1 つずつ比べた。前の版は、変えた既存のコードだけ 6466ae5a に戻して組み立てた物。

- **提出用**（E 115 枚・H 111 枚・K 108 枚）と**保存用**（E 105 枚・H 124 枚・K 127 枚）：差なし。`GoldenSheets` も差なし（作り直していない）。
- **実施図**は K だけ比べた：146 → 149 枚。
  - 新しい紙：上がり框・土間、階段の側板と手すり。
  - 中身が変わる紙：バルコニーまわり、階段、部分詳細図の仕様。
  - 「着工前に確かめる事」が 5 → 6 枚。未入力の欄が増えた分。ほかは表紙と図面リストの番号・枚数だけ。
  - 部分詳細図で紙からはみ出す物は 0。
- 屋上まわりは、例題 E・H・K には無い。小さな家を作って見た。

## 6. 試験（Linux の容器。OCCT 7.6.3・Qt 6.4）

- **計算**：`sbr_core_tests` 全 3,568 件を 4 つに分けて流した。合格 3,532・飛ばし 27・失敗 9。
  - 1 件（`McpThick.EveryWritingCommandHasAReadBack`）はこのレーンの誤り。`detail_inputs` に「読むだけ」の印が無かった。直して、`McpThick` と `PartDetail2` を流し直して合格。全件は流し直していない。
  - 残り 8 件は前の版のコードでも同じく落ちる：`LawSafe1Examples` の e・f・g・j・k・n、`LowerFix2.TheFiguresAreTheSameWithTheFrameAndTheFoundationHidden`、`RefCompare3.TheFoundationUnderTheGroundIsOnTheConstructionSheetsOnly`。
    `lane/base514` に後から入った codereview15 の直しが関係しそうだが、取り込んで確かめてはいない。
- **core の外**（CLI・MCP など）9 件：合格。
- **画面**（Xvfb、`tools/ci/run_gui_tests.sh`）：147 組すべて合格。新しい `test_partdetail2_gui.cpp` を含む。
- `python3 tools/lint/portable_cpp.py`：0 件。
- **していない事**：CI の確かめ、Windows での組み立てと、人が触る確かめ。

## 7. 合流する人へ

- `HardwareShapes.h/.cpp` は `lane/jointdraw1` の途中の版の写し（一字も変えていない）。両方で足した形になるので、**jointdraw1 側を取る**。その後の変更は追加だけで、ここで使う部品は変わっていない。
- 試しの合流で、`lane/base514` の最新とは重ならない。`lane/stdspec1` とは `CMakeLists`・`MainWindow`・`CommandApi`・docs などで重なる（枝の元の違いによる物も含む）。
- 材料の印の共通部品（marks1）が入ったら、`DetailSheet` の `concrete`・`mortar`・`timberEnd` をそれに替えられる。

## 8. 残り

- 標準の仕様（stdspec1）で、ここの欄の未入力を埋める事。欄の一覧は `detailFields` にある。
- 引出しの線が寸法の字の所で途切れる（字を読ませるため）。引出しの多いバルコニーの右側は少し混む。
- 屋上は、パラペットの無い床・手すりだけの屋上を見分けない。
- 踏面が 500 mm 近い階段は、上がり始めと上がりきりが A3 に並ばない事がある。
