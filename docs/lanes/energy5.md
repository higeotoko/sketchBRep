# レーン energy5：一次エネ（住宅版）の設備を Web プログラムの選択肢で持ち、XML の書き出しと API で送る

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/energy5`。日付 2026-12-04。main（0bdb14e、energy4 のマージ入り）から始めた。
もとにした物：`docs/lanes/energy4.md` の「残り」（一次エネの XML・API）、調べ物 `docs/research/energy_web_inputs.md` §3（一次エネの入力の全項目）・§6.3・§7・§9、
オーナーの決定（docs/406 その 3 の 6）と、寝ている間の任せ方（docs/406 その 4）。オーナー：「直感的にわかりやすいように」。

## 根拠（一次資料）

調べ物のレーン research-energy2 が 2026-12-03 に建研・国総研の公開サイトから取った PDF の文字（そのレーンのスクラッチ。このレーンのスクラッチに写して読んだ）を、要素ごとに読み直した。

| 使った所 | 資料 |
|---|---|
| 要素・属性・値（House の Name・Type・EvaluationMethod・TotalArea、Environment の Region・AnnualSolarLevel、Zones/Zone の Type・Area・NaturalWind、Envelope の EvaluationMethod Real／SpecStandard と TotalEnvelopeArea・UAValue・WinterHAValue・SummerHAValue、Heating・Cooling の Type と子要素 RoomAirConditioningHeating／Cooling（Zone・Efficiency・Compressor）・FFHeating・ElectricFloorHeating・ElectricRoomHeaterWithThermalStorage・OtherHeating／CoolingDevice、Ventilation、Hotwater と WaterHeater・Bath・Pipe・Tap、Lighting/LightingZone、Photovoltaic・PhotovoltaicPanel）、どれが必須か・どの時に要るか・桁 | エネルギー消費性能計算プログラム（住宅版）XML フォーマット仕様書 **Ver.3.11.0**（`https://house.lowenergy.mlit.go.jp/static/file/XML_energy_house_Ver.3.11.0.pdf`）§2.1・2.2・3.1〜3.3・3.5・3.6・3.10・3.11・3.14・3.17・3.19・3.20・4.1・5.1・5.2・5.9〜5.11・6.1・7.1・7.2 |
| 送り方（`<request><model>` で包む、application/xml、UTF-8）、連続実行の禁止、答えの要素（E_T_gn_du、E_H…E_M、E_SH…、*_GJ、*_GJ_WO、STATUS_*、BEI_*、ProgramVersion、OutputDate）、400 の `<error><Message>` | 住宅版の API 仕様書 **Ver.3.11.0** §2.1・2.3・3.1（`…/API_energy_house_Ver.3.11.0.pdf`） |
| 送り先 `https://api.lowenergy.mlit.go.jp/house/1/v3110/eval` | API 仕様書の現行 `…/house/1/eval` と、外皮の版を固定した口（energy4 で通った `…/envelope/1/v3110/eval`）からの形。**実際に送って 200 が返った**（下）ので通る |

**答えの要素と意味の対**：仕様書の応答パラメータの表は文字の取り出しで段組みが崩れていたので、名前と説明を**並びの順で**対にし、仕様書の例の値（BEI_gn_du 0.85 ＝ E_T_gn_du_GJ_WO 28.9 ÷ E_ST_gn_du_GJ_WO 34.4）と、例題F の実際の答え（下）の足し算で筋を確かめた。画面に出すのは筋の確かめられた物だけ（BEI・適合・設計／基準一次エネ・用途ごと）。

鍵は要らなかった（外皮と同じ）。

## 作った物

### 1. コア（新しいファイル `src/core/include/sbr/doc/EnergyHouse.h`・`src/core/src/EnergyHouse.cpp`、`src/core/src/EnergyWebText.h`）

- **設備の欄（`houseFields()`）**：Web プログラムの選択肢をそのまま欄にした（値は XML の言葉）。区分：基本・外皮（通風 2、外皮の評価方法）、暖房・冷房（主たる居室・その他の居室ごとに機器、エアコンの効率の区分・コンプレッサー、FF の効率、床暖房の敷設率・上面放熱率、その他の名前）、換気（方式・比消費電力・省エネ手法・換気回数・熱交換・温度交換効率・有効換気量率）、給湯（熱源機・浴室等の有無・効率の種類・効率・昼間沸上げ・名前・ふろ機能・高断熱浴槽・配管方式・13A・水栓 3 か所の節湯）、照明（3 区分の器具・多灯分散・調光・人感センサー）、太陽光（あり・評価・パワコン効率・日射地域区分・パネル 4 面の容量・種類・設置・方位・傾斜）。
  - 選べる機器は仕様書の属性が読み切れた物だけ：暖房はエアコン・FF 暖房機・電気ヒーター床暖房・電気蓄熱暖房器・その他、冷房はエアコン・その他。**ダクト式セントラル空調機・温水暖房（熱源機が要る）・太陽熱・コージェネ・空気集熱はまだ選べない**（窓と XML の注記に出す）。給湯はガス・石油の従来型と潜熱回収型・電気ヒーター・電気ヒートポンプ・その他・無し。
- 入れ方：`setEnergyHouseSpec`（欄 → 値、"" で消す）。欄でない・選択肢でない・数の範囲外は**全部断る**。**1 回の元に戻す**。持つ所は計画概要（`settings.projectOutline`）の中の `energy_house`（欄ではないので計画概要の窓には出ない。ファイルの形は変わらない）。Modeler に `setProjectOutlineData`（計画概要の中の JSON と 1 行の欄を 1 回の元に戻すで）を足した。
- **XML（`energyHouseXml`）**：House（Name は「住宅」だけ。物件名・入力責任者・作成日は書かない）、Environment（地域、太陽光の時は日射地域区分）、Zones（**床面積は室の種類から**：energy1 の床面積の区分の主たる居室・その他の居室・合計）、Envelope（**外皮の Web プログラムの結果**＝energy4 の記録の UA・ηAH・ηAC・外皮面積。参考計算の値は使わない。仕様基準なら `SpecStandard`）、Heating・Cooling（機器が無ければ NotInstalled、あれば Individual）、Ventilation、Hotwater（無しなら要素ごと省く。浴室なしなら水栓 2 つ）、Lighting（無い区分は要素を置かない）、Photovoltaic。ファイル用（宣言つき）・API 用（`<request><model>` で包む）・ハッシュ。
- **未入力**：欄ごと（どの欄かを持つ）と、欄の外の物（室の種類の無い室、主たる居室が無い、地域、**外皮の Web の結果が無い／古い**）。条件つきの欄（エアコンならコンプレッサー、ガス・石油なら効率の種類と効率、ヒートポンプなら効率と昼間沸上げ、ヘッダー方式なら 13A、浴室等ありなら高断熱浴槽、LED・白熱灯以外の主たる居室なら多灯分散、熱交換なら効率、太陽光なら日射地域区分とパネル）。
  - **「未確認」で止めた所**：節湯の機能が 1 つも無い水栓の書き方は仕様書に無い（Saving は「必須」「任意の数選択」）→ 1 つ以上を選ぶまで未入力。方位「東へ 135〜165 度」は表のまま `Est165`（綴りは未確認、注記に出す）。
- **答え（`parseHouseWebResult`）**：`<response>` の下の要素を読む。BEI・STATUS が無ければ・400・届かない・5xx は人の言葉で、XML の書き出しへ案内（energy4 と同じ形）。
- **記録（`recordHouseWebResult`）**：計画概要の `energy_house_web`（日時・送り先・版・出力日時・ハッシュ・値）と、1 行の欄 `energy_house_result`「一次エネ BEI 0.85（達成）・設計 50.1／基準 59 GJ（その他を除く）／Ver.3.11.0／2026-12-04 03:15」を 1 回の元に戻すで。計画概要の項目に `energy_house_result`（任意）を足し、計画概要の表（10）には**入れた時だけ**行が出る（golden は変わらない）。
- 段階9 の行「**国の Web プログラム（一次エネ）**」（性能基準の時だけ）：未入力（件数と最初の 6 件）／未送信／結果あり／古い結果（モデルか設備の入力が変わった）／要確認（非達成）。計算書の在りか（energy4 の欄）も出す。
- energy4 の外皮の文字の道具（エスケープ・ハッシュ・属性の読み・エラーの文）を `EnergyWebText.h` に出して共有した（外皮の動きは変わらない。energy4 のテストはそのまま通る）。

### 2. 画面（新しいファイル `src/app/EnergyHouseDialog.cpp`）

- **窓「一次エネの設備と計算（Web プログラム・住宅版）」**：
  - 上に太字「送れます…」か「未入力 n 件…」、送り先、**3 つのボタン「入れる」「Web プログラムで計算する（送る）…」「XML を書き出す…」**。
  - **未入力の一覧（赤）：ダブルクリックでその欄のタブへ移って欄に入る**。欄の外の物は、その画面へ（外皮 → 外皮の Web プログラムの窓、床面積 → 表の「床面積の区分」、地域 → 省エネの適用ルート・地域）。
  - 欄は区分ごとのタブ（基本・外皮／暖房／冷房／換気／給湯／照明／太陽光）。選択肢は Web プログラムの言葉（例「ルームエアコンディショナー」「区分（ろ）」「ダクト式第二種又は第三種換気設備」）。ツールチップに「空なら入力しない（規定値）」など。
  - 下に注記、床面積（室の種類から）と外皮の値（外皮の Web の結果の 1 行、仕様基準なら「外皮の値は送らない」）、「送る XML を見る」、結果の表（BEI・適合・設計／基準一次エネ・用途ごとの設計と基準・誘導基準の BEI は参考）、日時と版・古い結果か、クレジットと送る物・送らない物。
  - 「入れる」で 1 回の元に戻す。送る・書き出す時と、窓を閉じる時も、選んだ物を先に入れる。
- **送る流れ**（energy4 と同じ）：確かめの窓（送り先・送る物・送らない物・クレジット、「詳しく」に XML。既定は「やめる」）→「送る」の時だけ 1 回 → 結果が窓・計画概要・段階9 に。エラーは文の窓に「XML を書き出す…」。1 件ずつ、ネットワークでは前の送信から 10 秒あける（外皮と一次エネで共通）。
- **置き場**：
  - メニュー「敷地 › 一次エネの設備と計算（Web プログラム）...」（外皮の Web の下）。
  - **設備の機器の窓（敷地 › 設備の機器...）にボタン「一次エネの設備（Web プログラムの選択肢）と計算…」**。
  - **外皮の Web プログラムの窓に「次へ：一次エネの設備と計算…」**（外皮を送った後の次の一歩）。
  - 段階9 の行「国の Web プログラム（一次エネ）」のボタン「一次エネの設備と計算…」。AI の `capture_window` に `energy_house`。
- 設備の機器の表（機器表、図面の紙）は今まで通り。一次エネの欄はそれと別に持つ（機器表の文字から推す事はしていない）。

### 3. AI（MCP）

- `energy_house_info`（読む）：欄（キー・区分・名前・種類・選択肢・値）、未入力（欄と言葉）、`can_send`、注記、床面積、XML（`xml: false` で外す）、送り先・クレジット、`last_result`（値・版・日時・`current`）。
- `set_energy_house`（書く）：`items` {欄: 値}、"" で消す、1 回の元に戻す、合わなければ全部断る。
- `export_house_xml {path}`（ファイル）：XML をファイルに（アプリの中の AI ではファイルの命令は止まっている。`energy_house_info` の xml を読める）。
- `send_house_xml`（アプリの命令）：**`confirm: true` が無ければ送らない**（下見を返す）。送ると BEI・適合・値（意味つき）・`last_result` を返す。
- `readBacks()` に `{"set_energy_house", "energy_house_info"}`・`{"send_house_xml", "energy_house_info"}` を足した。

## 確かめ

### 計算テスト（新しいファイル `tests/test_energy_house.cpp`、コア 5 本）

- `WhatIsMissingAndWhereToGiveIt`：何も入れない時に通風・外皮の評価方法・暖房・冷房・換気・給湯・照明・太陽光の欄が未入力に出る、床面積（LDK 36・寝室 12）。段階9「未入力」。外皮の Web の結果だけが足りない時は欄の外の 1 件、結果を入れると送れる（段階9「未送信」）、モデルが変わると「結果が古い」で送れない、仕様基準なら結果が要らない、ヒートポンプの効率・昼間沸上げ・ヘッダーの 13A が条件で出る。
- `TheXmlAsTheSpecificationHasIt`：House・Environment（日射地域区分）・Zones（36.00／12.00、通風）・Envelope（外皮の結果の 4 つの値と桁）・Heating Individual（エアコン ろ・Variable、FF 86.0）・Cooling・Ventilation（SFP 0.30）・WaterHeater（潜熱回収・Other・94.5）・Bath・Pipe・Tap・LightingZone（多灯分散は主たる居室だけ）・Photovoltaic（95.50・パネル）、request で包む形、宣言。全部「無し」なら NotInstalled・Hotwater なし・`<Lighting/>`・太陽光なし。浴室なしなら水栓 2 つ・Insulation なし。
- `InputsCheckedAndOneUndoStep`：1 回の元に戻す、欄でない・選択肢でない・数でない・範囲外・節湯の言葉違い・一部だけ違う、は全部断って何も変わらない、"" で消える、元に戻す、計画概要の窓の保存で消えない。
- `TheAnswerAndTheRecord`：仕様書の形の答え（BEI 0.85・達成・版・空要素）、400 の Message、届かない、BEI の無い答え。記録 → 計画概要の 1 行・段階9「結果あり」・`last_result`・計画概要の表、入力を変えると「古い結果」、非達成は「要確認」、ファイル、仕様基準で行が消える。
- `TheCommandsAsTheAiSeesThem`：read／model_write／external_io、read_back、選択肢。
- 前からのテスト：`McpServer.AppCommandSpecsAreValidSchemas` のアプリの命令の数 25 → 26。energy4 の `EnergyWeb.*` はそのまま通る。

### GUI 自動確認（`sbr_envelope_inputs_gui_tests` に 1 本、通信は偽物）

- `energyHouseFromTheEquipmentWindow`：設備の機器の窓のボタン → 一次エネの窓。未入力の最初の行（主たる居室の照明）をダブルクリック → 「照明」のタブに移って欄に入る。LED・多灯分散・調光を選んで「入れる」でモデルに入る。「送る」→「送る」で **1 回だけ**、送り先は `house/1/v3110/eval`、本文は `<request><model>` から。結果の表の先頭が BEI 0.85。記録と計画概要の 1 行。
- `sbr_envelope_inputs_gui_tests` 10 本すべてパス。`test gui --match 'Schedule|Permit|Performance|Energy|Equipment|Outline'`：24 本中 23 パス、落ちた `selectionOutlineOnOnePlacementOnly` は 175% 表示の絵の判定（energy4 でも同じ。`--scale1x` でパス）。

### まとめ（Windows ローカル）

- コア全件：**1216 本（パス 1208、スキップ 8、落ち 0）**。golden は変わらない。

### 例題 E・F（レーンのビルドのアプリを `SBR_AI_BRIDGE_NAME=sbr-lane-energy5` で `--ai` 起動、`run_handson.Mcp`。`PYTHONUTF8=1 PYTHONIOENCODING=utf-8`）

- 例題E：配布フォルダの `例題E_通し確認_2026-11-28.sbr` を**スクラッチに写して**開いた。例題F：main の `tools/examples/example_f.py --save-to <スクラッチ>` の台本（175 手、`ok=False` は「作業の復旧」の空振り 1 手だけ）。終わりはファイル/終了 →「破棄」。
- **仕様基準のまま（元の形）**：段階9 の行は前と同じ 8 行、段階11「9 省エネ・設備」は残りなし、図面一式 例題E **76 枚**・例題F **83 枚**、**図面の点検 0 件**。例題E に一次エネの欄を入れても（仕様基準のまま）段階9 は同じ 8 行、図面一式 76 枚・点検 0 件。
- 例題E（仕様基準）：架空の設備（下の F と同じ）と外皮の評価方法「仕様基準」を入れて、**送れる形**（未入力 0）。XML の床面積 **LDK 39.75・Other 76.18・合計 132.49 ＝ 床面積の区分の表と一致**、`<Envelope EvaluationMethod="SpecStandard"/>`。**送っていない**（`send_house_xml` の確かめ無しは `sent: false`）。
- 例題F（性能基準の写し、架空の値）：energy4 と同じ架空の外皮の入力（枠・土間の高さ −400・1 階の床）に、架空の設備（暖冷房 エアコン 両区画・コンプレッサー Single、壁付け第二・三種 0.5 回/h 熱交換なし、ガス潜熱回収 効率 94.5（Other）・追い焚きあり・高断熱浴槽なし・先分岐・水栓 2 バルブ、照明 LED 多灯分散なし・調光なし・人感なし、太陽光なし）。設備を入れる前は未入力 13、入れた後は「外皮の Web の結果が無い」1 件だけ（段階9「未入力」）→ 外皮を送る → 送れる → 一次エネを送る。段階9 は外皮・一次エネとも「結果あり」、計画概要に 2 行、図面一式 92 枚・**点検 0 件**。
- 窓の絵：スクラッチの `energy5_house_dialog_exF.png`（送った後）・`energy5_house_dialog_exE.png`（直した後）。コミットしない。初めの形は注記が未入力の一覧を占めて欄が 2 行しか見えなかった → 注記を一覧の外に出し、欄に場所を回した。仕様基準の時に「外皮：まだ無い」と出ていた → 「仕様基準により評価（外皮の値は送らない）」に直した。

### 送った回数と中身（実際の国の API。架空の例題F だけ）

| 回 | 日時 | 送り先 | 中身 | 答え |
|---|---|---|---|---|
| 1 | 2026-12-04 03:15 | `…/envelope/1/v3110/eval` | 例題F の写しの外皮 35 要素（energy4 と同じ形） | 200。UA 0.58・ηAC 2.0・ηAH 2.4・外皮面積 367.98（energy4 と同じ） |
| 2 | 2026-12-04 03:15 | `…/house/1/v3110/eval` | 例題F の写しの一次エネ：床面積（主たる居室 26.50・その他の居室 39.75・合計 132.50）、6 地域、外皮（1 回目の答え）、上の架空の設備。Name は「住宅」だけ | 200、ProgramVersion 3.11.0。**BEI 0.85（省エネ基準 達成）**、設計 71.3 GJ（その他を除く 50.1）、基準 80.2 GJ（その他を除く 59）、暖房 12,154／13,671・冷房 5,268／5,050・換気 5,004／4,952・照明 5,015／10,136・給湯 22,590／25,091 MJ（設計／基準）、その他 21,241 MJ、誘導基準は非達成（参考） |

- 合わせて **2 回**（外皮 1・一次エネ 1）。energy4 の 2 回と合わせると、このセッションで 4 回。例題E とオーナーのデータは送っていない。CI・自動テストは偽の通信。
- **答えの筋の確かめ**：71.3 − 21.24（その他）＝ 50.1、80.2 − 21.24 ＝ 59.0、BEI ＝ 50.1 ÷ 59 ＝ 0.849 → 0.85。用途の設計の和 12,154＋5,268＋5,004＋5,015＋22,590 ＝ 50,031 MJ ＝ 50.0 GJ。照明の設計が基準の約半分（LED）、給湯が潜熱回収で基準より小さい、と入れた設備の向きにも合う。
- 版を固定した口 `house/1/v3110/eval` が通る事（調べ物では「形から」の推し）を、この送信で確かめた。

### Windows 実機（人の操作）

- まだ。ZIP と実機はマージの後にメインで（オーナーの「確かめは最後に一度」）。一次エネの窓の欄の多さ（タブ 7 つ）が直感的か、人の目で見てほしい。

### レーンの CI

- run 47173570497（コード 44e2dc3、lane/energy5 の push）：linux **success**、**1256 本すべてパス**（新しいコア 5 本と `gui_envelope_inputs` の新 1 本を含む）。windows は `ci-*` タグだけなので走らない。前の run 47170911015 は次の push で取り消されただけ。

## 残り

- 選べない機器：ダクト式セントラル空調機、温水暖房（パネルラジエーター・温水床暖房・ファンコンベクター・RAC 付温水床暖房と熱源機）、ペレットストーブ、太陽熱給湯、コージェネ、空気集熱、給湯の品番指定・併用型（ハイブリッド）・給湯温水暖房機。仕様書の属性はあるので、使う家が出たら足せる（給湯温水暖房機は暖房の熱源機と組で）。
- 蓄熱・床下換気（Envelope の HeatStorage・UnderFloorVentilation）、通風の室ごとの確かめ、増改築（RenovationPart）。
- 節湯の機能が無い水栓の書き方（未確認、上）。方位 `Est165` の綴り（未確認。その方位のパネルで送れば分かる）。
- 様式の PDF（`…/house/1/report`、Base64）：仕様書の `format` が未確認なので作っていない。正式な計算書は人が Web で出し、在りかを計画概要の欄に。
- 機器表（文字）から一次エネの欄を推す事、逆に一次エネの欄から機器表の行を作る事はしていない（2 つは別に入れる）。
- 住宅版の Web 画面の「取込」で、書き出した XML が読めるかは見ていない（同意が要る。調べ物 §12-1 のオーナーの確認のまま）。

## マージの注意（まとめ役へ）

- 新しいファイル：`src/core/include/sbr/doc/EnergyHouse.h`、`src/core/src/EnergyHouse.cpp`、`src/core/src/EnergyWebText.h`、`src/app/EnergyHouseDialog.cpp`、`tests/test_energy_house.cpp`。
- 触った所：`EnergyWeb.cpp`（道具を `EnergyWebText.h` へ）、`CommandApi.cpp`（3 命令・アプリの命令 `send_house_xml`・`readBacks()`・読む命令の一覧・`isFileCommand`・`capture_window` の説明）、`Schedules.cpp`（計画概要の項目 1 つと表、段階9 に `energyHouseChecks`）、`Modeler.h/.cpp`（`setProjectOutlineData`）、`MainWindow.h/.cpp`（メニュー・設備の機器の窓のボタン・段階9・AI の命令・capture_window）、`EnergyWebClient.h/.cpp`（`energyHouseUrl`・`HouseWebSend`）、`EnergyWebDialog.cpp`（「次へ」のボタン）、`PermitWorkflowPanel.h/.cpp`（`Action::EnergyHouse`）、`tests/test_api.cpp`（アプリの命令の数 26）、`tests/test_envelope_inputs_gui.cpp`。
- ほかのレーンがアプリの命令や `readBacks()` を足していると数・行が重なる（足し算で直す）。
- 段階9 の行は性能基準の時だけ増える。例題 E・F（仕様基準）の段階・図面一式・golden は変わらない。
