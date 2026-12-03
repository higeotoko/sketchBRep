# レーン intake：受付票・手数料算定表の記入と突き合わせ（A5-3）、付近見取図の直し（A6-4）、採光の区分の推し（A3-5 の残り）

日付：2026-12-03。ブランチ `lane/intake`。
もとにした物：ロードマップ docs/361 の A5-3・A6-4・A3-5 の △ の行、docs/285〜287（横浜市の受付書式）、docs/233〜235（付近見取図）、docs/lanes/energy2.md（室の種類）、docs/lanes/region-layers.md（地域のデータ）。
オーナー：「直感的にわかりやすいように」。突き合わせの表の行から、食い違う所（入れる画面）へ飛べる事。画面と AI（MCP）で同じ事ができる事。

「受付票」は、横浜市の受付書式のうち設計者が記入する受付チェックシート（様式1-2 意匠・設備、様式2 構造）の事として扱った（市の書式の一覧に「受付票」という名前の様式は無い。docs/285 の表）。本市使用欄（受付者・チェック者名）は記入しない。

## 1. 人がどう見て、どう直すか

| 場面 | 見え方 | 直し方 |
|---|---|---|
| 敷地 › 横浜市の提出図書を照合（申請工程1 の「提出図書」）の新しいタブ「受付票・手数料算定表の記入と突き合わせ」 | 上に `<書式の版>。食い違い n・未記入 n・要確認 n`。表の列：様式／欄（様式の言葉のまま）／記入する値／突き合わせ（申請書の欄・図面）／状態／直す所・注。食い違いは赤、未記入は黄、要確認は橙。欄の字に触れると様式の本文の行（`0086〜0087` など）、値に触れると「どこから」 | 行をダブルクリックか「直す所を開く」。計画概要の項目なら計画概要がその項目のタブで開き、閉じるとこの表に戻る（同じタブ）。面積なら面積の根拠図。「申請部分に全床面積を含める」は同じ窓のチェックが入る。図書の種類は隣のタブへ |
| 敷地 › 付近見取図の位置 | 「地図に合わせる」の行：「地図を見る」で地図（この PC に取ってあればそれ、無ければ国土地理院から取る）と敷地（赤）。目標物の欄は、道路名なら道の上の 2 点（`名前, 緯度, 経度, 緯度2, 経度2`） | 敷地をつかんで地図の上の正しい場所へ動かす（東へ・北へ m の箱に入る。箱に直接入れても良い）→ OK で位置を直す（1 回の元に戻す） |
| 図面一式の付近見取図 | 目標物の名前は、ほかの名前・丸・「敷地」に重ならない所（右→左→上→下→斜め→もう少し外）に。道路名は道に沿って（下か右から読める向き）、重なる時は道に沿ってずらす。避けられなかった数は注に | ― |
| 付近見取図の DXF・JWW | 地図の絵は図面の横の BMP（`<図面の名前>_付近見取図.bmp`）。図面の地図の枠の左下に「地図の絵：〜.bmp（この枠の左下に、紙で幅 … × 高さ … mm の画像として挿入）」 | CAD で画像を挿入（下の「残り」：ファイルの中に入れる事） |
| 室のプロパティ「居室の区分」 | 入れていない時の先頭が `室の種類から：住宅の居住のための居室`（推し）。推せない時は今まで通り「未入力」 | 下から選ぶと入れた物が勝つ。先頭を選ぶと推しに戻る |

AI（MCP）から同じ事：

- `intake_sheets`（読む）：`whole_floor_for_fee`・`scale` は `permit_intake_review` と同じ。`entries` の各行 `{form, field, line, value, from, against, state, note, fix:{screen, key, command, label}}`、`mismatches`・`missing`・`to_check`。直す時は `fix.command`（`set_project_outline` の `fix.key`、`set_site_region`、面積は `area_table` で見る、図書の種類は `permit_intake_review`）。
- `set_project_outline` に `review_exception`（審査の特例の適用、第四面 11 イ：`yes`／`no`）を足した（様式3 の ②・様式1-2 の「ルート２」）。
- `set_vicinity_map`：`marks` に `lat2`・`lon2`（道路名）、`move_site_m: [東 m, 北 m]`（敷地を地図に合わせて動かす。ほかの値は今のまま）。読み返しは今まで通り `site_info`（`marks` に `lat2`・`lon2`）。
- `room_schedule`・`room_opening_inputs`：`daylight_kind`（入れた物か推し）と `daylight_kind_given`。`set_room_daylight` の `kind` を空にすると推しに戻る（今までと同じ書き方）。
- 書く命令を新しく足していないので、`readBacks()` は変えていない（`set_vicinity_map → site_info`・`set_project_outline → project_outline`・`set_room_daylight → room_opening_inputs` は前からある）。

## 2. 作った物

### A5-3 受付票・手数料算定表の記入と突き合わせ

- **様式の欄は地域のデータ**：`assets/regions/jp-14100.json` の `intake_forms.fields`（15 欄）。様式3（手数料算定表）の 工事種別・申請部分の床面積（第三面11欄イ）・手数料算定基準床面積・合計・区分・①・②（ルート２の加算。様式に印刷された表 156,000〜587,000 円）・①＋②、様式1-2 の 設計者又は代理人氏名・「11.建築物全体の延べ面積」と様式３の照合・ルート２・図書の種類、様式2 の 設計者又は代理人氏名・正本に設計者の氏名・図書の種類。値と行番号は 2026-11-26 に取った市の Word 本文（docs/285 の `fees.txt`・`design.txt`・`structure.txt`）から。`Region.h` に `RegionIntakeField`・`Region::intakeFields`、`Region.cpp` で読む（数行）。
- **記入と突き合わせ**：`src/core/include/sbr/doc/IntakeSheets.h`・`src/core/src/IntakeSheets.cpp`（新しいファイル）。手数料・図書の種類の行は `intakeReview`（今の計算、region-layers の地域の表）をそのまま使う。突き合わせ先：
  - 工事種別 → 申請書 第三面 9（Word 様式に同じ値を転記）。
  - 申請部分の床面積 → 申請書の延べ面積（Word 様式の転記と同じ計算）と、**各階の床面積求積図**（`<階> 床面積求積図` の「床面積 合計」が面積の表の各階の値（3 桁）と同じか）。
  - 区分・① → 地域の手数料表。丸めで区分が変わる時は要確認。
  - ② → 計画概要の `review_exception`（無 → 0 円・一致、有 → 様式の表の額（構造上の棟数 1）・要確認）。
  - 設計者又は代理人氏名 → 代理者がいれば申請書第二面 2 の代理者、いなければ図面の表題欄の設計者。
  - 正本に設計者の氏名 → 図面一式の全部の紙の字（表題欄）に氏名があるか。無い紙は番号を出す（食い違い）。
  - 図書の種類 → 「受付チェックシートの図書の種類」の行（図面あり・要確認・図面一式にない の数）。
  - 様式のデータが無い地域（世田谷区）：先頭に「受付票・手数料算定表の様式：地域のデータに受付書式の欄がありません（未確認）」の要確認の行、そのあと地域の手数料の表から 工事種別・申請部分の床面積・区分・手数料 を「（様式未確認）」として記入。地域が無い時は地域を選ぶ行だけ。
- **計画概要の項目** `review_exception`（`Schedules.cpp` の `projectOutlineFields()` に 1 項目。第二号様式 第四面 11 イ の本文：second.txt 0340）。
- **画面**：`src/app/PermitSubmission.cpp` のタブ（上の表）。`showPermitSubmissionReview` に「行の画面を開く」コールバックを足し、`MainWindow::showPermitSubmission` は、開いた画面が閉じたら同じタブで照合の窓を開き直す。
- **MCP**：`intake_sheets`（読むだけの一覧にも足した）。

### A6-4 付近見取図

- **字の重なり**・**道路名を道に沿って**：`VicinityMap.cpp` の `drawVicinityMarks`（`Schedules.cpp` の `vicinityView` の目標物の繰り返しを、この呼び出し 1 つに置き換えた）。丸を先に全部置いてから名前を置く。候補の場所を順に試し、「敷地」の字・丸・ほかの名前・地図の枠の外に掛からない最初の所。道路は 2 点を結ぶ線のうち地図の枠の中の部分の真ん中に、線の向きで（上下逆にならない向き）。重なる時は線に沿って 15〜42% ずらす。
- **DXF・JWW に地図の絵**：`DrawingPicture.cpp`（新しいファイル）。アプリの DXF は R12（IMAGE の部品が無い版）、JWW は 6.00 のデータ（画像を中に持たない版）なので、絵は横の 24 ビット BMP にして、図面の上に置き場の注を書く。`writeDxf`・`writeJww` の繰り返しが `detail::withPictureNotes` を回すようにした（各 1 行）。
- **敷地の位置を地図に合わせて直す**：`vicinityMoved`（`vicinityOffset` の逆）、`vicinitySiteOutline`、画面の `VicinityMapPreview`（新しいファイル。地図と敷地の形、つかんで動かす）、`set_vicinity_map` の `move_site_m`。配置図の注の字を「地図と合わない時は「付近見取図の位置」で地図の上の敷地を動かして直す」に変えた。
- 道路名の印（`VicinityMark::road`・`lat2`・`lon2`）は保存・読み返し・`site_info` に入る。

### A3-5 の残り：採光の区分の既定を室の種類から推す

- `guessDaylightKind(室の種類, 主要用途)`（`DaylightKindGuess.cpp`、新しいファイル）：居室でない種類（浴室・洗面所・便所・玄関・廊下・収納・その他の室）は「居室でない」、居室の種類（居間・食堂、寝室・個室、台所、その他の居室）は主要用途が住宅・長屋（`dwellingUseKind` が「住宅」）なら「住宅の居住のための居室」。それ以外（主要用途が空、事務所、寄宿舎など令第19条のほかの行・「類する」）は推さない（今まで通り「区分を入力」）。台所を居室として推すのは、室の種類の一覧（energy2）で台所が居室（`habitable`）だから。違う時は人が選ぶ。
- `roomSchedule` の各室（`makeRoomRow`）で、入れていない時だけ推しを入れる。`RoomRow::daylightKindGiven`。採光・換気・シックハウス・照合の表はこの値を使うので、推しが効く。

## 3. 確かめ

コードのコミット `b292b82`（レーンのビルド、`-j 3`）。

**計算テスト済み**：`test core` 全件 **1157 成功・8 スキップ・失敗 0**（求積図の直しの前のビルド。直しの後は `IntakeLane*`・`McpThick.*`・`PermitIntake.*`・`RegionLayers.*` の 28 件を流し直して全部成功）。新しい `tests/test_intake_lane.cpp` 7 件：

- `YokohamaFormsAreFilledAndComparedWithWhereToFix`：地域無し → 1 行（`set_site_region`）。横浜市：工事種別 未記入（直す所 `outline`・`work_kind`・`set_project_outline`、様式の行番号あり）→ 新築で一致。申請部分は「全床面積を含める」まで要確認（`fee_scope`）→ 96.00 ㎡・一致（各階の求積図 `2FL 48.000㎡`）。区分 `□30㎡を超え100㎡以下 にレ`、① 28,000 円（`permit_intake_review` と同じ値）、② は `review_exception` まで未記入 → 無で 0 円・①＋② 28,000 円・一致 → 有で 156,000 円（要確認）・184,000 円。正本の設計者 未記入 → 入れると全部の紙で一致。図書の種類は `intake_rows` へ。数の照合。
- `ASheetWithoutTheDesignerIsAMismatch`：設計者の名前の無い紙（A-02）があると食い違い、注に A-02（A-01 は出さない）。
- `ARegionWithoutTheFormsSaysSo`：世田谷区 → 先頭が要確認（未確認）、手数料は地域の表（`permit_intake_review` と同じ額）。
- `VicinityNamesDoNotTouchAndRoadsRunAlong`：ほぼ同じ所の目標物 5 個と東西・南北の道路 2 本。`site_info` に `lat2`・`lon2`。名前 5 個とも描かれ、東西の道路名は角度 0、南北は 90 度、図の点検（`checkSheet`）に字と字の重なり無し。2 点目が同じ点の道路は断る。
- `TheSiteMovedOntoTheMap`：`vicinityMoved` が `vicinityOffset` の逆（東 100 m・南 50 m → 元の位置が西 100 m・北 50 m、誤差 5 cm 以内）。`move_site_m` は位置が無い時は断り、ある時は層・目標物を残して位置だけ動かす。元に戻す 1 回。
- `DxfAndJwwWriteTheMapBesideThem`：絵のある紙の DXF・JWW の横に `<名前>_付近見取図.bmp`（54＋行 12 バイト×2、下の行から・BGR）、DXF に `.bmp` の注。
- `DaylightKindIsGuessedFromTheRoomKind`：推しの表（寝室・台所＝住宅の居室、便所・収納＝居室でない、主要用途が空・事務所・寄宿舎は推さない）。`room_schedule`・`room_opening_inputs` の `daylight_kind`・`daylight_kind_given`。入れると勝ち、空で推しに戻る。

`McpThick.*`（書く命令の読み返し・読む命令の印）も成功（書く命令は足していない。`intake_sheets` は読む命令）。

**GUI 自動確認済み**（このPC、175%）：新しい `sbr_intake_lane_gui_tests` 3 条件：

- `aRowOpensWhereItsValueIsPutRight`：提出図書の照合の窓のタブ「受付票・手数料算定表の記入と突き合わせ」で、様式3 の工事種別の行が未記入（上の一言にも未記入の数）→「直す所を開く」→ 計画概要が工事種別の所で開く → 新築 → OK → 照合の窓が同じタブで開き直し、その行が一致。
- `theSiteIsDraggedOntoTheMap`：キャッシュに置いた地図タイル（通信なし）で「地図を見る」→ 絵が出る。敷地を右上へドラッグ → 東・北の箱が増える → OK で位置が `vicinityMoved` のとおり（元に戻す 1 回）。目標物の欄の 5 つの数の行が道路名（`road`・`lon2`）になる。
- `theDaylightKindShowsItsGuess`：主要用途 一戸建ての住宅・「主寝室」の居室の区分の先頭が `室の種類から：住宅の居住のための居室`。「その他の居室」を選ぶとそれが入り、先頭は「未入力」に。先頭を選ぶと推し（住宅の居室）に戻る。

関係する GUI：`sbr_gui_tests --match 'vicinity|permitSubmission|permitWordForms|projectOutline|regionRow|daylight|Daylight|roomDaylight|room|Room'` 10 成功・1 スキップ、`sbr_energy_shading_rooms_gui_tests` 4・`sbr_ventilation_basis_gui_tests` 3・`sbr_ventilation_calc_gui_tests` 3・`sbr_ventilation_vent2_gui_tests` 3・`sbr_region_layers_gui_tests` 3・`sbr_smallfix_gui_tests` 4、全部成功。GUI 全件は CI を正とする。

**例題 E・F・G**（レーンのアプリを `SBR_AI_BRIDGE_NAME=sbr-lane-intake` で `--ai` 起動して `mcpcall.py`、`PYTHONUTF8=1 PYTHONIOENCODING=utf-8`。保存先は scratch。アプリは台本の最後の「ファイル/終了」で閉じた。比べは、保存した .sbr を本体のチェックアウトのビルド（変更前）とレーンのビルドの `sbr_cli --open`（ヘッドレス、ASCII の名前に写して）で `permit_checks` 1〜12・`check_drawing_set` を流して）：

| 例題 | 台本 | 段階 1〜12 の行 | 図面一式・点検 | 受付票・算定表（`intake_sheets`、全床面積を申請部分に） |
|---|---|---|---|---|
| E（配布フォルダの `例題E_通し確認_2026-11-28.sbr` の写し、読むだけ） | ― | **全部同じ** | 76 枚・0 → 0 | 食い違い 0・未記入 3（②・①＋②・ルート２：新しい項目の審査の特例が .sbr に無いため）・要確認 1。写しに `review_exception: no` を入れると **食い違い 0・未記入 0**、① 43,000 円・② 0 円・①＋② 43,000 円（132.50 ㎡、各階の求積図 66.248㎡×2） |
| F（台本に `review_exception: no` を足した） | 168 手のうち 167 成功（`ok=False` は 2 手目の「作業の復旧」の空振りだけ。いつもどおり） | 段階1「計画概要の項目」の中身に「審査の特例の適用（法第6条の3第1項ただし書等）：無」の 1 行が増えただけ（状態は入力済みのまま）。ほかは全部同じ | 83 枚・0 → 0 | 食い違い 0・未記入 0・要確認 1 |
| G（同） | 179 手のうち 178 成功（同じ空振り 1 手） | F と同じく段階1 の計画概要の 1 行だけ | 87 枚・0 → 0 | 食い違い 0・未記入 0・要確認 1 |

- 要確認の 1 行はどれも 様式2「図書の種類がそろっている」：構造受付チェックシートの図書のうち図面一式にない物が 1（アプリ外の構造の図書）。人がそろえる物なので要確認のまま。
- 例題 E・F・G の室は、どれも居室の区分が入れてあったので、推し（A3-5）で変わった室は無い（段階の行が変わらないのはそのため）。推しは新しいテストと GUI で確かめた。
- 例題E で 1 回目に流した時、申請部分の床面積が「食い違い」になった：求積図は階ごと（`1FL 床面積求積図` に 66.248）なのに、1 枚目の求積図に合計 132.50 を探していた。突き合わせを「各階の求積図にその階の床面積（3 桁）があるか」に直した（コードの直し。例題だけの直しではない）。

**例題の比べの元を main に合わせて流し直した（まとめ役の知らせ、2026-12-03）**：作業ブランチの fd79d7e（例題 E・F の換気・こんろ・床下の換気・排水（E）の入力）をレーンに取り込んだ（`bc0f9b7`、`git merge --no-ff`。src・tests・assets の変更は無く、レーンのビルドはそのまま）。比べの元（本体のチェックアウトのビルド）のコードもレーンの元（2379639）と同じ。

- 例題E：配布フォルダの .sbr は、上で使った写しと同じ物（バイト一致。main の入力が入った後の版）。結果は上と同じ（段階 1〜12 全部同じ、76 枚・点検 0、受付票は審査の特例＝無で食い違い 0・未記入 0・要確認 1）。
- 例題F：main の台本（`example_f_calls.json`、fd79d7e と `review_exception` の 1 行。`example_f.py --out` と同じ事を確かめた）で流し直した。174 手のうち 173 成功（いつもの「作業の復旧」の空振り 1 手）。段階の行は段階1「計画概要の項目」に審査の特例の 1 行が増えただけ、ほかは全部同じ。83 枚・点検 0 → 0。受付票は食い違い 0・未記入 0・要確認 1。推しで変わった室は無い。
- 例題G：main で台本は変わっていないので、上の結果のまま。

**Windows 実機確認（人の操作）**：していない。次を手で見てほしい：①提出図書の照合の新しいタブの見え方と、行から計画概要・面積の根拠図へ飛んで戻る流れ、②付近見取図の位置の「地図を見る」（本物の地理院タイル）と敷地のドラッグ、③図面一式の付近見取図の目標物・道路名の置き場、④DXF・JWW の横の BMP を Jw_cad・CAD で挿入した時に枠に合うか。

**CI**：b292b82 の Linux CI（run 47063315665、push）は **1202 件全部成功**。Windows CI（`ci-*` タグ）は流していない（まとめ役の節目で）。

## 4. 残り

1. **DXF・JWW の中に地図の絵を入れる事**：今は横の BMP と置き場の注。JWW は文字の `^@BM`（画像のファイル名・大きさ）で絵を参照できると Jw_cad のデータ形式の資料（jwdatafmt.txt、Ver.7.02）にあるが、その文字列の並び（大きさの単位・基点）は資料に書いていない。Jw_cad で絵を挿入して保存した JWW を読めば決められる（実機の 1 手）。DXF は R12 に IMAGE が無いので、R2000 で書く作りが要る。
2. 道路名は人が入れた 2 点の向き。地図の絵の道を読んで合わせてはいない。
3. 台所を居室（住宅の居室）として推している（室の種類の一覧で台所が居室のため）。住宅の台所を居室として扱わない申請先がある時は、人が「居室でない」を選ぶ。オーナーに確かめてほしい。
4. 世田谷区の受付書式（受付票・手数料算定表）のデータは無い（region-layers と同じく未確認）。区の様式の本文を読んだら `intake_forms.fields` に足すだけで動く。
5. ② の構造上の棟数は 1 として出す（要確認のまま）。増築等の申請部分の取り分（様式3 の ×0.5 の欄）は手で（要確認）。
6. 「全床面積を申請部分に含める」の選びは保存しない（今まで通り窓ごと・`whole_floor_for_fee` ごと）。
7. A3-5 の「共同住宅の住戸ごと」はこのレーンでは触っていない。

ロードマップ（docs/361）の案：A5-3 → ○（例題で記入した受付票・算定表と出力一式の突き合わせを記録した。様式のデータの無い地域は未確認）。A6-4 → △ のまま、残りは「DXF・JWW のファイルの中に地図の絵」だけ（字の重なり・道路名・敷地の位置は済み、DXF・JWW は横の BMP）。A3-5 → 採光の区分の推しは済み、残りは「共同住宅の住戸ごと」。

## 5. マージの注意

- `Schedules.cpp`（小さく）：`projectOutlineFields()` に `review_exception` の 1 項目（`energy_plan` の次）、`makeRoomRow` に推しの 6 行と `daylightKindGiven` の 1 行、`vicinityView` の目標物の繰り返しを `drawVicinityMarks` の呼び出しに置き換え（注の字も 1 か所）。permit-gaps・height2・energy2 のレーンが同じ所を触っていなければそのまま。
- `Schedules.h`：`RoomRow::daylightKindGiven`、`guessDaylightKind`・`daylightKindGuessText` の宣言。
- `CommandApi.cpp`：`intake_sheets` の命令（`permit_intake_review` の次）、読む命令の一覧に 1 行（`work_grid` の次）、`set_vicinity_map`（説明・`lat2`/`lon2`・`move_site_m`）、`site_info` の目標物、`room_schedule`・`room_opening_inputs` に `daylight_kind_given`。`readBacks()` は変えていない。
- `Region.h`・`Region.cpp`：`RegionIntakeField`・`intakeFields` と読む 10 行。`assets/regions/jp-14100.json` は `intake_forms` の `rows` の後ろに `fields_note`・`fields`（ほかのキーは変えていない）。
- `MainWindow.cpp`：付近見取図の位置のダイアログ（地図に合わせる行・プレビュー・目標物の道路の書き方）と `showPermitSubmission`（行の画面を開いて戻る繰り返し）。
- `DrawingDxf.cpp`・`DrawingJww.cpp`：繰り返しの 1 行ずつ（`detail::withPictureNotes`）。
- 計画概要の項目が 1 つ増えたので、段階1「計画概要の項目」の中身に「審査の特例の適用」の行が出る（入れた時）。項目の数を数えるテストがほかのレーンにあれば合わせる。
- **golden（`tests/data/golden_sheets.json`）は作り直していない**。付近見取図の目標物の置き場（重なる時にずれる）・敷地境界の注の字、居室の区分を入れていない室が推しで照らされる表（採光・換気）で、図の中身が変わるモデルがある。マージ後に本体で `SBR_UPDATE_GOLDEN=1` で作り直す。
- 例題F・G の台本（`tools/examples/example_f.py`・`example_g.py` と `_calls.json`）に `review_exception: no` を 1 行ずつ。`example_*.py --out` で作り直した物と同じ（改行を除いて）事を確かめた。例題E の .sbr（配布フォルダ）は触っていない。
