# レーン energy4：省エネの段3（国の Web プログラムへ値を渡す：XML の書き出しと API で送る）

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/energy4`。日付 2026-12-03〜04。main（7d8c02d、energy3 入り）から始めた。
もとにした物：オーナーの決定（docs/406 その 3 の 6）「省エネのAPIに送るほうが楽でいいね。組み込もう。ただし、書き出し対応も出来るようにしておいて」、
調べ物 `docs/research/energy_web_inputs.md`（§4 外皮の XML、§7 API、§7の2 XML の道、§8 対応表）、`docs/research/energy_performance_route.md` §4 段3、
`docs/lanes/energy1.md`・`energy2b.md`・`energy3.md`。オーナー：「直感的にわかりやすいように」。

## 根拠（一次資料。調べ物のレーン research-energy2 が 2026-12-03 に読んだ物。このレーンは仕様の読み直しはしていない）

| 使った所 | 資料 |
|---|---|
| 外皮の XML の要素・属性・桁（`Envelope Version="3" Region`、`Wall`／`Window`・`WindowPart`／`Door`・`DoorPart`／`Foundation`、`Method` Simple・Direct、`ConstructionMethod`・`InsulationPlace`、`GeneralPart`・`HeatBridge` の `SolidLayer`（厚さ m 4 桁・λ 3 桁）、`GammaH/C`、`SashSpec`・`FrameRef`・`FcMethod`・y1 y2 z、`OuterLength`・`PsiF`） | 外皮の XML 仕様書 Ver.3.11.0（`https://house.lowenergy.mlit.go.jp/static/file/XML_envelope_Ver.3.11.0.pdf`）。調べ物 §4 |
| 送り先 `POST https://api.lowenergy.mlit.go.jp/envelope/1/v3110/eval`、本文は XML そのもの（宣言なし）、答えは `<CalcResult UA UAStandard EaterAC EaterACStandard EaterAH TotalArea>` と `ComponentResult`（`Name`・`U`・`Psi`） | 外皮の API 仕様書 Ver.3.11.0 §3・§4。調べ物 §7.1・7.2・7.5・7.6 |
| 連続実行の禁止・大量アクセスの禁止、クレジットの文 | API 利用規約（2021.04）、API の頁。調べ物 §7.3・7.4 |

**鍵（API キー）は要らなかった**（調べ物の読みどおり。実際に送って確かめた。下の「送った回数と中身」）。資格情報はコードにも記録にも無い。

## 作った物

### 1. コア（新しいファイル `src/core/include/sbr/doc/EnergyWeb.h`・`src/core/src/EnergyWeb.cpp`）

- `envelopeXml(document)`：外皮の入力表（段1）と参考計算（段2）の行から、外皮の XML（Ver.3.11.0）を作る。ファイル用（XML 宣言つき）と API 用（宣言なし）、行ごとの「送る値」（人の言葉）、未入力、注記、ハッシュ（結果が今のモデルの物かを見る）。
  - 外壁・床・天井・屋根：工法が面積比率法の行なら `Method="Simple"`（構法・断熱の位置、断熱材の層と、軸組部分は断熱材と同じ厚さの天然木材の層。段2 と同じ仮定）。R だけ入れた断熱材は λ ＝ 厚さ ÷ R（`MaterialInfo` に「R と厚さから」）。外張断熱・基礎壁・その他は `Method="Direct"` で**参考計算の U をそのまま**（`UValueInfo` に「SketchBRep 参考計算：…」、注記にも出す）。外気側の種別（`Outside`）は通気層・小屋裏・床裏なら No。
  - 窓：`SashSpec`（枠の種類）・U・η（建具の η は `FrameRef="No"`、ガラスの η は `Yes`）・ひさし（y1・y2・z は mm の整数、日よけ無しは `HasShade="No"`、形から取れない窓は `FcMethod="No"`）・和障子（`AttachmentForUValue="Shoji"`）。
  - ドア：U、日よけの指定「無し」、付属部材「無し」。土間床等：外周・Ψ・面積（床裏側の行は面積 0、Adjacent は Close）。
  - **名前（Name）は「行の番号・部位・階・方位」だけ**（例「05 窓 1FL・南」）。室名・物件名・所在地は書かない。
  - 未入力（送れない）：地域の区分、隣接空間、外気に面する部位の方位、枠の種類（XML の建具仕様に要る）、外気に面する窓の η、U、断熱の厚さと λ、段2 の未評価の理由。未入力の行は XML に書かない。
- `parseEnvelopeWebResult`：API の答えを読む。200 と `CalcResult` → UA・基準値・ηAC・基準値・ηAH・外皮面積・部位ごとの U／Ψ。エラーは人の言葉で（届かない／HTTP 400 と `<Message>` の文／5xx・429 は相手の都合かも／答えに UA が無い）、**どれも「XML を書き出す…」の道を案内する**。
- `compareEnergyWebParts`：答えの部位（Name）を入力表の行に戻し、参考計算の U・Ψ と並べる。
- 結果の記録 `recordEnvelopeWebResult`：計画概要（`settings.projectOutline`）に、構造の記録（キー `energy_web`：送った日時・送り先・版・ハッシュ・UA 等・その時の参考計算）と、1 行の欄 `energy_web_result`（「外皮 UA 0.58（基準 0.87）・ηAC 2.0（基準 2.8）・ηAH 2.4／Ver.3.11.0／2026-12-04 00:04」）を **1 回の元に戻す**で入れる（Modeler に `setEnergyWebRecord` を足した）。UA の無い答えは残さない。
- 計画概要の項目に 2 つ足した（どちらも任意＝未入力に数えない）：`energy_web_result`「省エネ計算の結果（外皮・Web プログラム）」（送った時に入る。手で直してもよい）、`energy_report`「省エネ計算書（PDF）の在りか」（人が入れる。Web の結果 PDF・適判用 PDF の場所や整理番号）。計画概要の表（10）には**入れた時だけ**行が出る（golden は変わらない）。
- 段階9 の行「国の Web プログラム（外皮）」（`energyWebChecks`、`permitEnergyChecks` から）：**仕様基準なら出ない**。状態は 未送信（送れるか・未入力の数）／結果あり（Web の値と今の参考計算）／古い結果（送った後にモデルが変わった）／要確認（Web の値が基準値を超える）。計算書の在りかも出す。

### 2. アプリ（新しいファイル `src/app/EnergyWebClient.h/.cpp`・`src/app/EnergyWebDialog.cpp`）

- 通信は `EnergyWebClient` の 1 か所だけ（`QNetworkAccessManager` の POST、`Content-Type: application/xml; charset=utf-8`、60 秒で打ち切り）。**1 件ずつ**（答えを待っている間は次を出さない）、ネットワークでは**前の送信から 10 秒は送らない**（連続実行の禁止）。自動の再試行はしない。テストは `setEnergyWebTransport` で通信を偽物に差し替える（CI と自動テストからは送らない）。送り先は環境変数 `SBR_ENERGY_API_URL` で差し替えられる（手元の偽のサーバー用）。
- **窓「省エネの Web プログラム（外皮性能の計算）」**（`showEnergyWebDialog`）：
  - 上に太字で「送れます：外皮の部位 35 行（6 地域）…」か「未入力 n 件：このままでは送れません（XML の書き出しは…できます）」。送り先（URL・版）。
  - **すぐ下に 2 つのボタン**「Web プログラムで計算する（送る）…」「XML を書き出す…」（未入力があると送るボタンは押せず、ツールチップで理由）。
  - 送る値の表（送る名前・XML の要素・送る値・未入力・送った後の「Web の U・Ψ（参考計算）」）、未入力（赤）、注記（XML が決めた事）、「送る XML を見る」（中身をそのまま）。
  - 結果の表（UA・ηAC・ηAH・外皮面積 × Web プログラム・基準値・参考計算）、送った日時と版、「今のモデルの値で送った結果です」か「古い結果」。計算書の在りかの欄（「選ぶ…」「在りかを入れる」→ 計画概要へ）。
  - 下にクレジットの文（API の頁の文）と、何が送られ何が送られないか・規約に送った値の扱いが書かれていない事。
- **送る流れ**：「送る」→ 確かめの窓（送り先・行の数・地域・送る物と送らない物・クレジット。既定のボタンは「やめる」）→「送る」の時だけ 1 回送る → 結果が窓の表と計画概要・段階9 に入る。通信ができない・エラーの時は、文の窓に「XML を書き出す…」のボタン。
- **XML を書き出す**：未入力があれば「未入力 n 件の行は書かずに書き出します」と確かめてから、保存の窓（`外皮.xml`、UTF-8・宣言つき）。何も送らない。
- **置き場（直感で分かる所）**：
  - 表の窓の「外皮の入力」（表 17）と「外皮の参考計算」（表 19）のタブの上、UA の太字のすぐ下に「Web プログラムで計算する（送る）…」「XML を書き出す…」。
  - 申請図の工程の段階9 の行「国の Web プログラム（外皮）」のボタン「Web プログラムで計算する…」。
  - メニュー「敷地 › 省エネの Web プログラムで計算（送る・XML）...」（「外皮の入力表...」の下）。
  - AI の `capture_window` に `energy_web`。

### 3. AI（MCP）

- `energy_web_info`（読む）：XML（`xml: false` で外す）、送り先・版・クレジット・送る物の説明、行ごとの要素・名前・送る値・`u_direct`・未入力、`can_send`、注記、今の参考計算、`last_result`（Web の値・基準値・日時・版・`current`）、計算書の在りか。
- `export_envelope_xml {path}`（ファイル、external_io）：XML をファイルに。未入力の行は書かずに `missing` で返す。**アプリの中の AI ではファイルの命令は止まっている**（今までの export_* と同じ。AI は `energy_web_info` の xml を読める）。
- `send_envelope_xml`（アプリの命令、model_write）：**`confirm: true` が無ければ送らない**（送り先・行・値・クレジット・XML の下見を返す）。`confirm: true` で 1 回送り、結果を記録して、Web の値・基準値・部位ごとの U／Ψ と参考計算の値（`parts`）・`last_result` を返す。未入力・送信中・10 秒以内は断る。エラーは人の言葉で返り、XML の道を案内する。
- `readBacks()` に `{"send_envelope_xml", "energy_web_info"}` を足した（`McpThick.EveryWritingCommandHasAReadBack` が通る）。計算書の在りかは今の `set_project_outline`（`energy_report`）で入れる（読み返しは `project_outline`／`energy_web_info`）。

## 確かめ

### 計算テスト（新しいファイル `tests/test_energy_web.cpp`、コア 5 本）

- `TheBoxAsTheProgramsXml`：energy2b の手計算の箱（6 地域）から XML。枠の種類が無い窓は書かず未入力。入れた後は 7 要素、宣言・根の形、室名（玄関・LDK）が出ない事、外壁（Outside No・FrameWall・PillarInterval・0.1050 m・λ 0.038・Wood の熱橋）、床（Close・方位なし・剛床で InsulationPlace なし・γ なし）、天井（Open・RoofBeamInterval・構法なし）、窓（WoodenOrResin・U 2.330・η 0.400 両季節・FrameRef No・日よけ無し）、土間（外周 4.00・Ψ 0.99）、ハッシュが値に付いて変わる事。
- `WhatIsMissingAndWhatTheXmlDecides`：地域なし、R と厚さ → λ 0.042、外張断熱 → Direct（参考計算の U と注記）、ひさし（y1 459.6 → 460、z 504.4 → 504）、ガラスの η → FrameRef Yes、和障子、η の無い窓は未入力、ドア（U・HasShade No・Attachment No）、U の無いドアは未入力。
- `TheAnswerRead`：仕様書の形の作った答え（UA 0.52 ほか、部位 2 つ、`&amp;` の名前）、400 と `<Message>` 2 つ、503 のページ、届かない、CalcResult が無い、UA が無い。どのエラーも「XML を書き出す」を言う。
- `EnergyWebModel.FromTheModelToTheRecordAndStageNine`：モデルから。枠の無い間は `can_send` false・段階9「未送信」（まだ送れません）。枠を入れて送れる、XML に室名なし、要素の数が行と同じ、`export_envelope_xml` のファイルが宣言＋同じ XML、`.txt` は断る。答えの部位が Name で行に戻る。記録 → 計画概要の 1 行・段階9「結果あり」・`last_result.current`、計画概要の表（10）に 2 行、計画概要の窓の保存で記録が消えない、断熱を変えると「古い結果」、基準値を超えると「要確認」、元に戻すで前の記録、UA の無い答えは残さない、仕様基準で行が消える。
- `EnergyWebModel.TheCommandsAsTheAiSeesThem`：`energy_web_info` read、`export_envelope_xml` external_io、`send_envelope_xml` model_write・read_back `energy_web_info`・`confirm` の引数。
- 前からのテスト：`McpServer.AppCommandSpecsAreValidSchemas` のアプリの命令の数 24 → 25 に直した。

### GUI 自動確認（`sbr_envelope_inputs_gui_tests` に 2 本、通信は偽物）

- `webProgramFromTheTableAfterAYes`：床の工法が無い間はメニューの窓で送るボタンが押せず、未入力に「工法」。工法を入れて、表の窓（表 17）の「Web プログラムで計算する（送る）…」→ 窓に「送れます」・送り先（v3110）・クレジット・行。「送る」→ 確かめの窓で**「やめる」→ 送られない（0 回）**。もう一度「送る」→「送る」→ **1 回だけ**送られ、送り先は v3110 の eval、本文は `<Envelope Version="3" Region="6">` から。結果の表に Web の UA 0.52 と参考計算、「今のモデルの値で送った結果」、行の表に Web の U と参考計算の U。元に戻すが 1 回増え、計画概要に `energy_web_result`。
- `noNetworkPointsToTheXmlFile`：届かない（偽物が「Host … not found」）→ 文の窓に「届きませんでした」と「XML を書き出す」、ボタン「XML を書き出す…」。記録は残らない。
- `sbr_envelope_inputs_gui_tests` 9 本すべてパス。`test gui --match 'Schedule|Permit|Insulation|Performance|Energy|RoomKind|Properties|Outline'`：25 本中 24 パス、落ちた `selectionOutlineOnOnePlacementOnly` は 175% 表示の絵の判定（`--scale1x` でパス。このレーンと関係なし）。

### まとめ（Windows ローカル）

- コア全件：**1197 本（パス 1189、スキップ 8、落ち 0）**。golden は変わらない（golden の例題は仕様基準。計画概要の表の新しい行は入れた時だけ）。

### 例題 E・F（レーンのビルドのアプリを `SBR_AI_BRIDGE_NAME=sbr-lane-energy4` で `--ai` 起動、`run_handson.Mcp` で命令。`PYTHONUTF8=1 PYTHONIOENCODING=utf-8`）

- 例題E：配布フォルダの `例題E_通し確認_2026-11-28.sbr` を**スクラッチに写して**開いた（オーナーのファイルは触っていない）。例題F：`tools/examples/example_f.py --save-to <スクラッチ>` の台本（174 手、`ok=False` は「作業の復旧」の空振り 1 手だけ）。終わりはファイル/終了 →「破棄」。
- **仕様基準のまま（元の形）**：段階9 の行は前と同じ 8 行（新しい行は出ない）、段階11「9 省エネ・設備」は**残りなし**。図面一式 例題E **76 枚**・例題F **83 枚**、**図面の点検 0 件**。
- **XML と入力表が合うか**（`energy_web_info` の XML を `envelope_inputs` の行と突き合わせる台本：面積・隣接空間・方位・U・η・ひさしの z・外周・断熱の厚さ）：
  - 例題E（仕様基準のまま）：書ける 11 要素で**ずれ 0**（枠の種類 9 窓と土間の高さが未入力）。性能基準にして架空の枠（木製・樹脂製）と浴室の床の高さ 0 を入れた写し：**22 要素すべて書けて、ずれ 0**、送れる（送っていない）。参考計算 UA 0.56・ηAC 2.2。
  - 例題F（性能基準にして、架空の枠・土間の高さ −400・1 階の床（床ツール、押出法 3 種 65 mm λ 0.028、剛床）を入れた写し）：**35 要素すべて書けて、ずれ 0**。
- **性能基準の写しの段階9**：「国の Web プログラム（外皮）」が「未送信」で出る（E・F）。送った後は「結果あり」。図面一式 例題F 92 枚・**点検 0 件**（計画概要の表に結果の行が入っても）。
- 窓の絵：スクラッチの `energy4_web_dialog_exF.png`（送った後）・`energy4_web_dialog_exE.png`（直した後、送る前）。コミットしない。注記が赤で未入力と紛らわしかった・結果の表の見出しが切れていた → 直した。

### 送った回数と中身（実際の国の API。架空の例題F だけ）

| 回 | 日時 | 送り先 | 中身 | 答え |
|---|---|---|---|---|
| 1 | 2026-12-04 00:04 | `https://api.lowenergy.mlit.go.jp/envelope/1/v3110/eval` | 例題F の性能基準の写し（上の架空の値）の外皮 35 要素と 6 地域。名前は「行の番号・部位・階・方位」だけ。物件名・住所・人の名前・室名なし | 200。**UA 0.58（基準 0.87）・ηAC 2.0（基準 2.8）・ηAH 2.4・外皮面積 367.98 m²** ＝ 参考計算と同じ |
| 2 | 2026-12-04 00:10 | 同じ | 同じ（部位ごとの U を並べる作りを足した後に、その確かめ） | 200。同じ値。**部位 35 すべて Name で行に戻り**、外壁 U 0.43348・床 0.50247・屋根 0.30280（面積比率法、Web が層から計算した U）、窓・ドア 2.33、土間 Ψ 0.99 が参考計算と一致。基礎壁だけ 4.103 対 4.1026（Direct で U を 3 桁にして送るため） |

- 合わせて **2 回**。鍵・登録は要らなかった。例題E とオーナーのデータは送っていない。CI・自動テストは偽の通信。
- 分かった事：Web プログラムは、このアプリの面積比率法の XML（断熱材の層＋同じ厚さの木材の熱橋）・Direct・窓（FrameRef No、FcMethod Simple）・土間（PsiF）を受け付け、段2 の参考計算と同じ値を返した（**段2 の計算式と係数が Web と一致**した、energy2b の残りの「突き合わせ」の一部）。ただし層を断熱材だけにしているので、せっこうボード・面材を足した時の値は確かめていない。

### Windows 実機（人の操作）

- まだ。ZIP と実機はマージの後にメインで。オーナーの「確かめは最後に一度」（docs/406 その 3）に合わせ、送る窓の見た目・確かめの窓の文・XML の保存の窓は、まとめての実機確認でお願いしたい。

### レーンの CI

- run 47138393809（コード a72fb53、lane/energy4 の push）：linux **success**、**1235 本すべてパス**（新しいコア 5 本と `gui_envelope_inputs` の新 2 本を含む）。windows は `ci-*` タグだけなので走らない。前の run 47135165469 は次の push で取り消されただけ。

## 残り

- **一次エネ（住宅版）の XML・API**：設備がまだ文字だけ（構造化されていない）なので作っていない（調べ物 §9・§10-2 の 3d・3e）。外皮の結果（UA・ηAC・ηAH・外皮面積）は記録にあるので、住宅版の `Envelope` に写す所から始められる。
- 外皮の「入力シートに貼る表」（Excel の列の順。API が止まった時に人が外皮の Web 画面で使う道、§10-2 の 3g）。今の XML は外皮の Web 画面には読み込めない（画面は Excel だけ）ので、API が使えない時の正式な道は、まだ人が入力シートに手で入れる事になる。
- 層：せっこうボード・面材・空気層、付加断熱、熱橋部の木材の厚さを断熱材と別に入れる欄（今は段2 と同じ仮定）。`GlassType`（9 区分）と日射の付属部材（3.11.0 の季節ごと）。二重窓。
- 窓のひさしの y1 が大きい行（例題E の 1 階西の窓 y1 5,056 mm：2 階の軒を 1 階の窓のひさしに見ている）。段1 の取り方の問題で、このレーンでは触っていない（Web も受け付けた）。まとめ役へ。
- 送った結果の PDF：外皮の API には PDF の口が無い（調べ物 §7.1）。正式な計算書（住宅版の結果 PDF・適判用 PDF）は人が作り、在りかを計画概要の欄に入れる。
- 版は年 2 回（4 月・10 月）変わる。送り先と XML は Ver.3.11.0 に固定（`kEnergyWebVersion`・`kEnvelopeEvalUrl`）。版が上がったら両方を直す。
- 利用規約に送った値の扱いが書かれていない事（調べ物 §12-3）は、窓にそのまま出した。オーナーの確認は調べ物の §12 のまま。

## マージの注意（まとめ役へ）

- 新しいファイル：`src/core/include/sbr/doc/EnergyWeb.h`、`src/core/src/EnergyWeb.cpp`、`src/app/EnergyWebClient.h/.cpp`、`src/app/EnergyWebDialog.cpp`、`tests/test_energy_web.cpp`（CMake の一覧に足した）。
- 触った所：`CommandApi.cpp`（`energy_web_info`・`export_envelope_xml`・アプリの命令 `send_envelope_xml`、`readBacks()`、読む命令の一覧、`isFileCommand`、`capture_window` の説明）、`Schedules.cpp`（計画概要の項目 2 つ、計画概要の表、段階9 に `energyWebChecks`）、`Modeler.h/.cpp`（`setEnergyWebRecord`）、`MainWindow.h/.cpp`（メニュー・表の窓のボタン・段階9 の動き・AI の命令・capture_window）、`PermitWorkflowPanel.h/.cpp`（`Action::EnergyWeb`）、`tests/test_api.cpp`（アプリの命令の数 25）、`tests/test_envelope_inputs_gui.cpp`。
- ほかのレーンがアプリの命令（`appCommandSpecs`）を足していると、`test_api.cpp` の数が重なる（足し算で直す）。`readBacks()` も同じ。
- 段階9 の行は性能基準の時だけ増える。例題 E・F（仕様基準）の段階・図面一式・golden は変わらない。
