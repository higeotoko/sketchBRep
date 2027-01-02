# lane calls1：例題H を何もない所から作る MCP の呼びの数を減らす

本線（lane/check-8decb7e = 8decb7e5、layout1・loads1・forms1・beams2・fix1・look1 を含む）から切った。オーナーは不在（2026-12-21 朝まで）。選び方は、まとめ役の頼みに沿って、私がおすすめで決めた（§3）。

## 0. 結果

| 台本 | 呼びの数 |
|---|---|
| 元の台本（本線 `example_h_calls.json`） | **270** |
| layout1 のあと（まとめ役の数え） | 163 |
| ① 画面の窓を手で操作していた 7 手をやめ、換気を間取りの呼びに入れた | 149 |
| ② 機器・水回り・採光補正係数・段階の検査を、一覧で 1 呼びずつに | **90** |

- 数は台本の呼びの数。終わりのアプリを閉じる呼び（`ui_trigger` ファイル/終了）を 1 つ含む。アプリで流す時の呼びは 89。
- SumiCAD は 78 手。差は 11（SumiCAD の数も、探りの失敗約 15 を含む）。
- 3 つの台本（元・①・②）を同じ頭の 1 台のアプリ（headless の `sbr_cli --mcp`）で流した。流せない呼び（`ui_*`・`select`・`render_drawing_set`）以外はすべて ok（§5）。

## 1. 呼びを種類ごとに数えた（元の台本 270）と、大きな 3 つ

| 種類 | 元 | ① | ② | 
|---|---|---|---|
| 間取り：壁 24・開口 32・建具なし 2・室 17・仕上げ 17・採光の区分 17・換気 8（計 116） | 116 | 2 | 2 |
| **機器**（感知器・給気口・換気扇・床下点検口・設備の点など）：`place_device` 36 ＋ `change_device` 2 | 38 | 38 | **1** |
| 検査・読み出し（`permit_checks` 12 を含む） | 29 | 29 | 18 |
| 構造・基礎・省エネ・設備の入力（`set_*`） | 22 | 22 | 22 |
| 架構・基礎・屋根・階段などを作る | 27 | 27 | 27 |
| 敷地・法の入力（`set_site_*`・地区計画ほか） | 16 | 16 | 16 |
| 開口の採光補正係数（`set_opening_daylight`） | 7 | 7 | **1** |
| 水回り器具（`place_fixture`） | 6 | 6 | **1** |
| 画面の操作（`ui_*`・`select`。接地外周と建物を結ぶ窓の操作 7 手） | 9 | 2 | 2 |
| 計 | 270 | 149 | 90 |

大きな 3 つ（元の台本の数）：

1. **間取り 116**（壁・開口・室を 1 つずつ）。layout1 の `layout_storey` が 2 呼びにした（このレーンの前に済み。この台本に入れたのが、このレーンの §2-1）。
2. **機器 38**（`place_device` を 1 つずつ）。→ 一覧で 1 呼び（§2-2）。
3. **検査 `permit_checks` 12 ＋ 採光補正係数 7 ＋ 水回り 6 ＋ 画面の窓の操作 7**。どれも「同じ道具を値だけ変えて何回も」。→ 一覧で 1 呼びずつ（§2-2・§2-3）。

残る 90 の中身：生成 27（通り芯・架構・基礎・屋根・階段・ポーチなど）、入力 22、検査 18、敷地・法 16。これは、1 つずつ別の物を決める呼びで、まとめられる所はこれ以上は「別の物の入力を 1 つにする」ことになる（§6）。

## 2. 直した事

### 2-1 台本を今の道具に合わせた（コードを変えずに 163 → 149）

- 間取りは `layout_storey` 2 呼び（1 階・2 階。外周 1 階は `split_at` で主部と張り出しの 2 枚）。室ごとの換気（浴室の換気扇・第3種換気の室・キッチンの全般換気）も、`layout_storey` の室の `ventilation` に入れた（前は `set_room_ventilation` を 7 呼び）。
- 接地外周と建物を結ぶ所は、画面の窓を手で操作する 7 手（`ui_trigger`・`ui_set`×2・`ui_click` ほか）だった。`set_site_ground` に `building` と `confirm_building_placement` がもう有った（確かめの文言どおり、外周と測点を見た上で渡す）ので、同じ呼びに入れた。**コードは変えていない。AI からは前から 1 手でできた物を、台本が知らなかっただけ**。
- 作業の復旧の窓（`ui_windows`・`ui_click`）は、アプリで流す時だけの手なので、台本から外した。

### 2-2 一覧で 1 呼び（コード：`CommandApi.cpp`）

| コマンド | 新しい形 | 1 つずつの形は |
|---|---|---|
| `place_device` | `devices: [{kind, position, airflow?, note?, mount?, fuel?, heat?, sealed?, hood?, flow_m3h?, flow_source?}]` → `{ids, count}` | そのまま使える |
| `place_fixture` | `fixtures: [{product, position, front?, mirrored?}]` → `{fixtures: [...]}` | そのまま使える |
| `set_opening_daylight` | `items: [{host, openings?, factor?, basis?, ventilation_m2?}]` → `{items: [...]}` | そのまま使える |
| `permit_checks` | `stages: [1, 2, …]` → `{stages: [一段階ごとの答え]}` | `stage: n` のまま |

- 1 つの呼びは **1 つの元に戻す**。1 つでも断られたら全部取り消し、断られた物は「devices 2: …」のように番号を言う（batch の中でも同じ）。
- `place_device` は `change_device` の鍵（`fuel`・`heat`・`sealed`・`hood`・`flow_m3h`・`flow_source`）を、置く時に渡せる。こんろと換気扇のフードは、置いてから変える 2 呼びだった（前の台本に 2 組）。1 つだけ置く形でも同じ。
- 本体は、これまで各コマンドの中に書いてあった処理を関数にして、一覧と 1 つの形が同じ関数を通る（`changeDeviceOne`・`placeDeviceOne`・`placeFixtureOne`・`setOpeningDaylightOne`・`permitChecksOne`）。中身は変えていない。
- 一覧は **見える所に出る**（値の裏の既定は無い）：渡した物だけ。省いた鍵の既定は、1 つずつの形と同じ。

### 2-3 台本

- `tools/examples/example_h.py`：間取りは `layout_storey`、機器・水回り・採光補正係数・検査は一覧。`--no-lists` で 1 つずつの形（①、149 手）。
- `example_h_calls.json` は作り直していない（元の台本のまま。使う前に `python tools/examples/example_h.py` で書き出す）。

## 3. 決めた事（おすすめで）

| 問い | 決め | わけ |
|---|---|---|
| 一覧は新しいコマンドか、今のコマンドの鍵か | **今のコマンドの鍵**（`devices`・`fixtures`・`items`・`stages`） | MCP の道具の数を増やさない。1 つずつの形も壊さない。覚える名前が増えない |
| 1 つ断られたら | **全部戻す**・番号を言う | layout_storey・batch と同じ。半分だけ入った図を残さない |
| 既定の値 | **作らない** | 頼まれた事（隠れた法の値は入れない）。一覧は渡した値だけ。省くと 1 つずつの形と同じ |
| `permit_checks` を一覧にしてよいか | 一覧にした（読み出しだけ） | 12 段階を 1 呼びで読む。段階の確認の印（`confirmation`）は各段階の答えに今までどおり入る |
| 接地外周の結び付き | `building` を渡す（コード変更なし） | 画面の窓の操作が AI にとって余計だった |
| 敷地・法の `set_site_*` 14 呼びを 1 つにするか | **しない** | 別の物（境界・道路・高さ・条例…）ごとに値の形が違う。1 つにすると入力の形が大きな 1 つの塊になり、断られた時にどれかを探しにくい。まとめ役の判断を待つ |

## 4. テスト（先に書いた。本線の CommandApi では 6 本とも落ちた。7 本目は batch の中の確かめで、あとから足した）

`tests/test_calls1.cpp`（`Calls1`）：

| テスト | 確かめる事 |
|---|---|
| `ManyDevicesAreOneCallAndOneUndoStep` | 3 つの機器が 1 呼び・元に戻す 1 回 |
| `ARefusedDeviceTakesBackTheOthersAndIsNamedByItsNumber` | 2 つ目が断られると 1 つ目も戻り、「devices 2」と言う |
| `ADeviceTakesChangeDevicesKeysWhenPlaced` | こんろの燃料と発熱量、フードの形と有効換気量が、置く時に入る。1 つだけの形でも |
| `ManyFixturesAreOneCall` | 水回り 2 つが 1 呼び。断られると何も置かない（「fixtures 2」） |
| `OpeningDaylightForManyWallsIsOneCall` | 採光補正係数が 2 つの開口に 1 呼び。壁が無いと「items 2」 |
| `SeveralPermitStagesAreOneCall` | 段階 1〜3 が 1 呼び、`stage` の形はそのまま、13 は断る |
| `AListInsideABatchIsTakenBackWithTheBatch` | batch の中の一覧は、あとの手が断られると、一覧の前の手ごと全部戻る |

- 落ちる所を先に見た：本線の `CommandApi.cpp` に戻して `Calls1*` を流すと 6 本とも失敗（kind が無い・鍵を知らない）。直したあとは 7 本とも通る（`Layout1*` 11 本も通る）。

## 5. 確かめ（3 段階）

- **計算テスト済み**：`Calls1*` 7 本、`Layout1*` 11 本が通る。コアの全件は §7。
- **例題H をこのレーンの sbr_cli（headless）で流して比べた**（元・①・②。保存先は作業用の写しだけ）：
  - 流せない呼びは `ui_*`・`select`（アプリの画面の呼び）と `render_drawing_set`（画面の描画）。元は 10、①と②は 3（`select`・`render_drawing_set`・終了）。ほかの呼びは全部 ok。
  - `check_drawing_set`：3 つとも **error 0**、紙 126 枚、紙の並び同じ。
  - warning：元 11・① 11・② 10。減った 1 件は「2FL 給排水衛生・電気設備図（A-65）に線が文字を通る」で、機器を置く順が変わって文字の置き場所が変わったため（layout1 の §4-2 と同じ種類。図の内容は同じ）。残りは見付面積の入力の違い（`wind_area_differs` 4）で、元と同じ。
  - 横架材（2 階の柱を受ける梁）：17 本・内 16・超 1 で 3 つとも同じ。壁量・面積の表・外皮の面積の合計も同じ（違うのは id と並びだけ）。
- 例題 E・F・G・H・I・N の写し（`sbr_cli` で開くだけ・保存しない）に `check_drawing_set`：**error 0**（warning E 18・F 9・G 10・H 11・I 2・N 12）。このレーンは図面を描くコードに触っていない。
- **Windows 実機確認（人の操作）**：していない。アプリの MCP の道具の一覧に新しい鍵が出ること、AI が一覧の形を使うことは、実機の AI では確かめていない。

## 6. 残した事（次の大きな物）

1. **敷地・法の入力 16 呼び**（`set_site_*`・地区計画ほか）。値の形が別々なので 1 つにはしなかった（§3）。`set_site` のような 1 つの入口で `boundary`・`road`・`height`・`ordinance` を渡す形にするなら別レーン。
2. **構造・基礎・省エネ・設備の入力 22 呼び**。同じ事情。
3. **生成 27 呼び**：`generate_frame` と `generate_foundation` は、確かめ（preview）と適用（`expected_revision`）の 2 呼びずつ（計 8）。確かめを飛ばして適用だけにする近道は、安全のために作っていない。
4. 検査 18 呼び：台本に入れた読み出し（`area_table`・`earth_floors` など）。作る呼びではないので、数には入れたまま。AI は選んで読めばよい。
5. SumiCAD の 78 手との差 11 は、2 と 3 のあたり。

## 7. コアの全件・golden・CI

- コアの全件（このレーンのビルド、4 つに分けて流した）：**1,957 本通り、失敗 0**、飛ばし 46（配った例題の .sbr が要る物など、本線でも飛ぶ物）。そのあとで足した `Calls1` の 1 本（batch の中）は、`Calls1*`・`Layout1*` 18 本として別に流して通った。
- golden はコミットしていない（図面を描くコードに触っていない）。CI は待っていない。
