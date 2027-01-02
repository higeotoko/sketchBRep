# レーン smallfix4：下屋の重さの行・架構を作り直した後の基礎・延焼の表を一つに・住宅用防災機器の免除・高性能 GPU

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/smallfix4`（main d0c6de0 から）。日付 2026-12-04。
コミット：75426e3（4 つの直し）・301c32d（延焼の表の欄を短く）・6830e12（延焼の表の外壁を階ごと・GPU の目印）・dbc9da3（延焼の表の仕様の欄を短い語に・免除の条文の名前）・dd156cc（免除の資料の欄）・34103f8（GUI テストのタイマー）。

## 1. 下屋の重さをモデルから出す（docs/361 A1 表 9 行目）

### 見た事

- **モデルからの積み上げは、もう済んでいた**（レーン loads、docs/422）：`leanToLoad()` が下屋の屋根（上の階の平面に 2% より多く掛からない屋根）の屋根面・もや・天井・壁の上半分を令84条の表の値（屋根の構成の既定の行か人が入れた値）で積み、段階7 の四分割の下屋の Lw に自動で入る。人が入れた `lean_to_weight_kn` が先、`lean_to_cm_m2`（平屋としての値を直に）はさらに先。下屋の範囲（`plan`）と床面積は「構造の手掛かり」（structure_assist）でモデルから出る。
- docs/361 の行 9 は「残り：下屋の平屋の値をモデルから出す」のまま（docs/422 で「まとめ役が直す」となっていた所）。
- 足りなかった所：**`lean_to_cm_m2` を入れた時**は、積み上げをせず、段階7「下屋の重さ」の行も出なかった。どの値を使ったかは四分割の行の `lw_basis` にしか無かった。

### 直した事

- `lean_to_cm_m2` がある時も、上の階が全体に載らない階ではモデルから積み上げて `lean_to_load` に並べる（使わない。参考）。
- 段階7「下屋の重さ」の行の頭に、どの値を使うかを書く：
  - `lean_to_cm_m2` あり：「平屋としての必要壁量 12.0 cm/m² が入っています（lean_to_cm_m2。これを一番先に使い、下屋の重さからの計算は使いません。重さから出すには…空にします）」、重さ・積み上げは「（参考）」。
  - `lean_to_weight_kn` あり：「入力の値 … kN（人が入れた値を先に使います）」、積み上げは「（参考）」。
  - どちらも無し：「モデルからの積み上げ … kN（必要壁量に使います）」（前と同じ）。
- 状態：`lean_to_cm_m2` だけでも「入力済み」（前は積み上げが未評価だと「未入力」になり得た）。
- 新しい法令の値は使っていない。

### docs/361 への提案（まとめ役）

行 9 を「済（docs/422 loads・このレーン）。残り：各階の重さ（weight_kn）の積み上げ、横架材・建具・雪」に。

## 2. 架構を作り直した後の基礎の入口

### 見た事

- `generate_frame` の replace は架構のグループの id を変えないが、土台は新しい物になる。基礎計画の `source_signature` が変わり、`check_foundation` が `needs_regeneration`、段階8 が「土台が変わりました。基礎を作り直します。」の要確認になる（docs/427）。
- `generate_foundation {replace: 基礎の id}`（inputs 無し）で、保存した入力（`frame`）のまま作り直せる。土台を 1 本ずつ選んだ基礎（`sources`）・束石（`pads`）は、土台・床束の id が消えるので同じ入力では作れない。

### 直した事

- コア：`construction::foundationsOnFrame(doc, frame)`（その架構の土台・床束から作った基礎計画：`by` frame / sources / pads、状態、作り直せるか、`generate_foundation` の引数、作れない時のわけ）と `foundationsNow`。
- AI：`generate_frame`（replace。プレビューでも適用でも）の答えに `foundations` と警告「基礎「布基礎計画」は作り直す前の土台から作られています（申請図の工程の段階8 が…要確認になります）。同じ入力で作り直すには generate_foundation {"replace":"…"}（プレビューしてから expected_revision で適用。画面では段階8 の行の「基礎を同じ入力で作り直す」）。基礎は自動では作り直していません。」。**勝手には作り直さない。** 命令の説明にも書いた。
- 画面：
  - 架構の作成ダイアログ（「選択した架構を作り直す」の下）：「基礎（布基礎計画）も同じ入力で作り直す」。**既定は外す**（人が選ぶ）。選ぶと、架構と基礎を一つのプレビューにし（「木造架構と基礎（同じ入力で作り直し 1 件）のプレビュー」）、「適用」も元に戻すも 1 回。ツールチップにわけ。土台を選んで作った基礎は「基礎の画面で選び直して作り直します」と文で出す。
  - 申請図の工程 › 8 基礎：「土台が変わりました」の行のボタン「基礎を同じ入力で作り直す」（プレビュー → 適用）。元の土台が無い行は「基礎の画面で作り直す」（その基礎を選んで画面を開く）。
  - プレビューの題（布基礎・べた基礎・束石）は、inputs が空でも計画の種類から。

## 3. 延焼の照合を一つの表に（docs/361 A8 表 7 行目）

- 図面一式の表を「外壁開口部の延焼確認」→ **「外壁・軒裏・開口部の延焼確認」**（`fireSpreadSheetTable`）：
  - 外壁：**階ごとに 1 行**（掛かる枚数・一番近い外壁の名前と距離・「3 m 以内／5 m 以内」・仕様の欄は「防火構造」「準防火構造」「大臣認定 番号」・段階10「外壁の防火」と同じ状態・確認事項に告示の号）。
  - 軒裏：1 行（「防火構造」か「小屋裏と遮る」・状態・告示の号か「告示1359号 第2 の除外」）。
  - 続けて今までの開口部の行。見出しは「部位・符号｜階｜壁｜仕様・品番｜距離 (m)｜基準線｜状態｜確認事項」。
  - 表の下に「外壁の仕様　（選んだ仕様の名前）」「軒裏の仕様　…」と照らし方の注。
  - 外壁・軒裏を照らさない時（防火の指定なし、掛かる外壁なし）は、今までの表のまま（題も同じ）。
- 段階10「延焼ライン・外壁開口部」の行に「図面一式の表「外壁・軒裏・開口部の延焼確認」に…一つに並べます」。
- **決めた事**：外壁を 1 枚 1 行・仕様の名前を欄に入れると、例題E・F で列が 2 枚に割れ（確認事項の列が 2 枚目へ）、例題G で行が 2 枚に割れた。仕様の名前は表の下に 1 回だけ、欄は短い語、外壁は階ごとに 1 行にして、E・F・G とも 1 枚に収めた。どの壁かは段階10「外壁の防火」の行で選べる（前のとおり）。
- 延焼ラインの画面（ドック）の表は開口部だけのまま（行と開口の選択が結び付いているため）。→ 残り。

## 4. 住宅用防災機器の残り（docs/361 A2 表 4 行目）

### 免除

- 条件は**地域データの条例の本文に書かれている物だけ**：
  - 横浜市（jp-14100）：横浜市火災予防条例 第35条の5（スプリンクラー設備（所定の閉鎖型ヘッド）・自動火災報知設備・それらに代わる防火安全性能の設備・総務大臣の認定を受けた特殊消防用設備等の有効範囲）。本文の言い換えは docs/research/yokohama_home_fire_alarms.md §2.3（2026-12-02 に例規集で読んだ）。
  - 東京都（jp-13-fire）：東京都火災予防条例 第55条の5の4第2項（スプリンクラー設備（標示温度 75 度以下・1 種の閉鎖型ヘッド）・自動火災報知設備など）。docs/research/setagaya_rules.md §5.2。
  - 地域データに `home_fire_alarms.exemption`（article・text・equipment）を足した。ほかの 6 市（宇都宮・前橋・さいたま・千葉・川崎・相模原）は本文を読んでいないので入れていない。そこでは「免除の本文は地域のデータにありません。免除を入れても、条件は条例の本文で確かめます」と言う。
- 入力：室（室の名前）か階段に、設備（`sprinkler`・`auto_fire_alarm`・`alternative`・`special`・`other`）と資料（1 行、任意）。属性 `home_alarm_exemption`・`home_alarm_exemption_source`。1 回で元に戻る。
  - 画面：室・階段のプロパティ「警報器の免除」（地域の条例の言葉で並ぶ。ツールチップに条例の免除の文）と「免除の資料」。
  - AI：`set_home_fire_alarm_exemption {ids, equipment, source}`（書く。readBacks に `home_fire_alarms`）、`home_fire_alarms`（読む：要る所ごとの数・状態・免除・資料、設備の一覧、条例の免除の文、段階3 の行）。
- 段階3「住宅用防災機器」：免除した所は「免除（入力）」として数え、足りない所に選ばない。**行は要確認のまま**（有効範囲は設備の図で確かめる。モデルからは分からない）。文に「免除を入れた所 N か所…」と条例の文。条例に名前の無い設備（`other` など）は「条例の本文で確かめます」。免除が無い時は「室か階段を選んで、プロパティの『警報器の免除』で…（AI は set_home_fire_alarm_exemption）」と入口を書く（前は「免除は見ていません」）。
- 感知器が 1 つも無く全部の所を免除した時は「未入力」でなく「要確認」。

### 平面図の凡例

- 感知器の行に条例の名前：「住宅用防災機器（煙式感知器）（横浜市火災予防条例 第35条の3）」。地域データの `citation`。地域のデータが無い時は今までどおり。

## 5. 高性能の GPU を選ばせる目印（まとめ役から追加、オーナー「次の直しに入れといて」）

- `src/app/main.cpp`（Windows のビルドだけ、`#ifdef _WIN32`）：`extern "C" __declspec(dllexport) unsigned long NvOptimusEnablement = 1;`・`int AmdPowerXpressRequestHighPerformance = 1;`。SketchBRep.exe だけ（テストの実行ファイルは別の main）。Linux は変わらない。
- 3D の描画の GPU を見える所に：`Viewport::graphicsDevice()`（OCCT の `V3d_View::DiagnosticInformation` の GLvendor・GLdevice・GLversion）を、ヘルプ › バージョン情報の「3D の描画：…」と、起動時のログ「SketchBRep: 3D view on …」に。
- **確かめ**（このPC、レーンのビルド 6830e12、2026-12-04）：アプリを起動して 20 秒後に
  - ログ：`SketchBRep: 3D view on NVIDIA Corporation / NVIDIA GeForce RTX 5060 Laptop GPU/PCIe/SSE2 / 4.6.0 NVIDIA 616.92`
  - `nvidia-smi`：プロセスに `…\build\src\app\SketchBRep.exe`（C+G）が出た。
  - 目印の無い前のビルドで内蔵 GPU だったかは、ここでは測っていない（インストール版を起動すると作業の復旧に触れるので避けた）。

## 例題（写しで流した。配布ファイルは保存していない）

流し方：レーンの `build` → `SBR_AI_BRIDGE_NAME=sbr-lane-smallfix4` でレーンのアプリを `--ai` で起動 → `tools/handson/mcpcall.py`（stage は `build/tools/mcp`）。
例題E は配布の `例題E_通し確認_2026-11-28.sbr`（12-04 15:25 の物）を scratchpad に写して、`tools/examples/example_e_smallfix3_calls.json` をその写しに流した。F・G は台本で一から作って scratchpad に保存。

最後のビルド（コミット 4 つ目の後）で、保存した写しを開いて段階・図面一式・点検をもう一度流した。

| | 台本 | 段階 1〜12 の残り（attention の行） | 図面一式 | 図面の点検 | このレーンで変わる所 |
|---|---|---|---|---|---|
| 例題E（配布ファイルの写し） | 28 手のうち 27 成功（空振り 1 手は前からの「作業の復旧」） | 段階8「鋼製束の耐力」未評価・段階10「延焼ライン・外壁開口部」・段階11/12 の要約 — 状態は前と同じ | **76 枚**（docs/427 と同じ） | 0（`model` も 0） | 延焼の表が「外壁・軒裏・開口部の延焼確認」（外壁 1FL・2FL・軒裏の 3 行＋開口部 10 行）、段階3・10 の文、平面図の凡例 |
| 例題F（台本で一から） | 182 手のうち 181 成功（同上） | 段階10 の 1 行と段階11/12 の要約 — 同じ | **83 枚**（同じ） | 0 | 同上（外壁 2 行・軒裏・開口部 15 行）。段階7「下屋の重さ」は人の値 31.8 kN が先・積み上げ 25.8 kN 参考（前と同じ文） |
| 例題G（台本で一から） | 188 手のうち 187 成功（同上） | 同じ | **87 枚**（同じ） | 0 | 同上。段階7「下屋の重さ」は積み上げ 44.1 kN を使う（前と同じ） |

- 3 つとも段階の行の**状態**は変わらない（文だけ）。段階3「住宅用防災機器」は参考値内のまま（免除の入力は台本に無い）。
- 延焼の表は途中のビルドで E が列で 2 枚・F が列で 2 枚・G が行で 2 枚に割れた。外壁を階ごとに 1 行、仕様の欄を短い語（防火構造など）、告示の号を確認事項へ、仕様の名前を表の下に、と直して 3 つとも 1 枚（枚数は前と同じ）。絵で見て字の重なりなし（E・F・G の延焼の表、E の 1 階平面図の凡例）。
- **架構の作り直し（例題E の写し）**：保存した写しを開き、`generate_frame {replace: 架構, on_modified: preserve, preview: true}` → 答えの `foundations` に「布基礎計画」1 件（by frame・needs_regeneration・regenerable・args `{"replace": 基礎の id}`）と警告。プレビューなので模型は変わらない。`home_fire_alarms` は横浜市の免除の文と設備 5 つを返した。

## 確かめ（3 段階）

- **計算テスト済み**：新 `tests/test_smallfix4.cpp`（5 件）
  - `Smallfix4.FrameMadeAgainTellsItsFoundationAndHowToMakeItAgain`：架構から作った基礎と土台を選んだ基礎。replace のプレビューで模型は変わらず、`foundations` 2 件（frame：needs_regeneration・作り直せる・引数 {replace}／sources：作れない・わけ）と警告。適用でも基礎は needs_regeneration のまま、段階8 の文、`generate_foundation {replace}` で current。replace 無しの架構には `foundations` が無い。
  - `Smallfix4.TheWallsEavesAndOpeningsOfTheFireSpreadAreOneTable`：準防火地域。仕様を選ぶ前の外壁行（未入力）、選んだ後（参考値内・告示の号・注に仕様の名前）、準防火構造で規定外、段階10 の行の文、防火の指定なしで前の表に戻る。
  - `Alarms.TheExemptionIsGivenOnRoomsAndStairsAndNeverAPass`：横浜市。断る 3 通り（知らない設備・室でも階段でもない物・資料だけ）で模型は変わらない、階段と台所に 1 回で入る、要確認のまま・選ぶ所が無くなる・条例の言葉と資料、`home_fire_alarms` の読み返し、条例に名前の無い設備、千葉市（本文なし）の文、外す。
  - `Alarms.EveryPlaceExemptedWithoutDetectorsIsAskedAbout`、`Alarms.ThePlansLegendNamesTheOrdinance`（地域なしは前の凡例、横浜市は条例名つき）。
  - `Loads.TheStageRowSaysWhichValueTheSidePartUses`（test_loads.cpp に足した）：積み上げ／人の重さ／lean_to_cm_m2 の 3 通りの行の頭。
  - McpThick（書く命令に読み返し）も通る。コア全件：1,261 件のうち 1,253 通過・8 スキップ・失敗 0（75426e3 の時と dd156cc の時）。
  - **CI**：34103f8 の Linux CI は成功（run 47466218097、ctest 1,309 件すべて通過。Windows のジョブは節目のタグの時だけなのでスキップ）。
    その前の dbc9da3（run 47309013694）・dd156cc（run 47462136963）は `gui_smallfix4` の 2 つ目のテストが Linux で「mremap_chunk(): invalid pointer」で落ちた（手元の Windows では通る）。
    直した 2 つ：プロパティの資料の欄の「入力の終わり」の合図が、作り直しで消えた設備の欄を読まないように（dd156cc、アプリの直し）／テストの「問いの窓を閉じる」タイマーを窓に持たせ、次のテストに残らないように（34103f8、テストの直し）。2 つ目の後で通ったので、落ちたのは残ったタイマーの方と見ているが、Linux で再現して確かめてはいない。
- **GUI 自動確認済み**：新 `tests/test_smallfix4_gui.cpp`（`sbr_smallfix4_gui_tests`、ctest 名 `gui_smallfix4`）
  - 架構のダイアログ：チェックが出ていて既定は外れ → 付けてプレビュー → 題に「基礎（同じ入力で作り直し 1 件）」→ 適用で元に戻すが 1 回・基礎 current。付けずに作り直す → 段階8 の行が要確認・ボタン「基礎を同じ入力で作り直す」→ プレビュー → 適用で current。問いの窓は出ない。
  - 室のプロパティ「警報器の免除」：条例の言葉・ツールチップ・資料の欄の有効／無効、選ぶと属性・元に戻す 1 回。
  - 前からの GUI：`sbr_gui_tests` の permit・timber・foundation・properties・room に当たる 23 件、`sbr_smallfix`・`rules_fire`・`fire_lane`・`loads`・`frame_beam_supports` の GUI テストが通る。
- **Windows 実機確認（人の操作）**：まだ。見てほしい所：架構の作成ダイアログのチェックの文、段階8 のボタン、室のプロパティ「警報器の免除」、図面一式の「外壁・軒裏・開口部の延焼確認」、平面図の凡例、ヘルプ › バージョン情報の「3D の描画」。

## マージの注意

- 足したファイル：`tests/test_smallfix4.cpp`・`tests/test_smallfix4_gui.cpp`・このファイル。
- 中心のファイルへの足し算：`CommandApi.cpp`（include 1・命令 2・reads 1・readBacks 1・generate_frame の処理と説明）、`Schedules.cpp`（段階7 の下屋の行・段階10 の延焼の行・図面一式の表を `fireSpreadSheetTable` に）、`MainWindow.cpp`（免除の接続・段階8 の 2 つの Action・バージョン情報の GPU）、`DrawingSheet.cpp`（凡例）、`Drawing.cpp`（凡例の印）。
- `PermitWorkflowPanel.h` の Action に `RegenerateFoundation`・`FoundationPlan` を末尾に足した。`MainWindow.h` の `previewTimberFrame` に引数 1 つ（既定あり）。`PropertiesPanel` に信号 1 つ。
- `Modeler.h` に `setHomeFireAlarmExemption`（実体は RegionalRules.cpp）。設定の項目は足していない（物の属性）。ファイル形式は変わらない。
- 地域データ：jp-14100・jp-13-fire に `home_fire_alarms.exemption`。
- `tests/CMakeLists.txt`：コアの一覧に 1 行（test_rules_fire の次）、GUI の実行ファイル 5 行（sbr_smallfix_gui_tests の次）。
- GPU：`src/app/main.cpp`（Windows だけの 2 つの書き出し）、`Viewport.h/.cpp`（`graphicsDevice()`・起動時のログ 1 行）、`MainWindow.cpp`（バージョン情報に 1 行）。オーナーの PC での見え方は、まとめ役が ZIP を入れて確かめる（バージョン情報の「3D の描画」に NVIDIA と出るか）。
- **golden**：golden の模型に延焼ライン・感知器が無ければ変わらない見込み（触っていない）。延焼の表の題・列が変わるのは、延焼ラインがあり外壁・軒裏を照らす模型だけ。
- 例題の行の文が変わる所：段階3「住宅用防災機器」の終わりの文（免除の入口と条例の第35条の5）、段階10「延焼ライン・外壁開口部」の終わりの 1 行、図面一式の延焼の表（題・列・外壁と軒裏の行・注）、平面図の凡例の感知器の行。
- docs/06（AI の命令の一覧）に `set_home_fire_alarm_exemption`・`home_fire_alarms` を足すのはまとめ役（レーンでは触っていない）。

## 残り

- 延焼ラインの画面（ドック）の表に外壁・軒裏の行を並べる（今は開口部だけ）。
- 免除の本文：横浜市・東京都のほかの 6 市の火災予防条例の免除の条を読んで地域データへ（調べ物のレーン）。
- 免除は室・階段ごと。「家じゅう」を一度に入れるボタンは無い（AI は ids に全部を並べる）。
- 束石（pads）・土台を選んだ基礎は、架構を作り直した後に人が選び直す（同じ入力が無い）。
- 下屋：各階の重さ（weight_kn）の積み上げは前のまま人の値（loads の残り）。
- GPU：目印の前のビルドで内蔵 GPU だった事を測っていない。AMD 側の目印が効くか（AMD の内蔵だけの PC）は確かめていない。
