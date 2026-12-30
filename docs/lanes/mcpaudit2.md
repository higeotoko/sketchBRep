# レーン mcpaudit2：画面と MCP の突き合わせ（全部の窓）、足りない側を足す、MCP の答えの見直し

日付：2026-12-30　ブランチ：`lane/mcpaudit2`（base513 `af36bbdd` から）。図の描き方・golden・`examples/*.sbr`・`docs/361` は変えていない。

この文書の「MCP でできる」は、名前のある命令で直接できる事。どれも無い時でも、同じ PC の AI は `ui_*`（画面の部品を読む・押す）で画面を動かせるが、それは「できる」と数えない。

## 1. 洗い出し

### 1.1 窓・メニューと命令の対応

| 画面 | 対応する命令 | 残る差 |
|---|---|---|
| 編集（取り消し・コピー・削除・隠す） | `undo` `redo` `copy_to_clipboard` `paste` `delete` `hide` `set_visible` `set_locked` ほか | なし |
| グループ・コンポーネント | `group` `ungroup` `explode` `make_component` `make_unique` `mirror_placement` `set_component_axes` | 中に入って描くのは画面だけ |
| 立体・面の加工 | `boolean` `fillet_*` `chamfer_edges` `shell` `loft` `revolve` `sweep` `patch` `follow_me` ほか | なし |
| 作図・変形 | `create_*` `push_pull` `move` `rotate` `scale` `offset` `trim` `extend` `stretch` `split_face` ほか | なし |
| 作業グリッド・スナップ・太陽 | `set_work_grid` `set_snap_settings` `set_sun` | なし |
| 壁・床・屋根 | `create_wall` `set_wall_type` `create_slab` `create_roof` `change_roof` ほか | 屋根の外形・穴・棟の引き直しは MCP だけ |
| 階段・庇・バルコニー・部材 | `create_stair` `change_stair` `make_canopy` `create_balcony` `create_member` `change_member` ほか | 階段の蹴込み板・親柱の寸法、部材の回転・固定端の後からの変更は MCP だけ |
| 開口・建具 | `place_openings` `set_opening_*` `define_fitting_type` ほか | 排煙の割合・型の登録を外す：**画面に足した** |
| 室・仕上げ・換気 | `create_room` `set_room_finish` `set_room_ventilation` `make_ceilings` ほか | なし |
| 設備・家具・フェンス | `place_device` `place_fixture` `place_furnishing` `set_pipe_run` `apply_pipe_routes` ほか | 排水の基準：**画面に足した** |
| 型・タグ・レベル・通り芯 | `define_type` `set_tag` `set_levels` `set_grid` `place_members_on_grid` ほか | なし |
| マテリアル | `create_material` `update_material` `paint_faces` `set_material_texture` ほか | 定番の素材：**MCP に足した**。面の塗りを外す：**画面に足した** |
| 断面・シーン | `set_section` `change_section` `go_to_scene` `change_scene` `set_view` | 好きな向きの視点：**MCP に足した** |
| 敷地・道路・地盤・排水・地区計画 | `set_site_*` `set_district_plan` `set_building_agreement` `set_site_ordinance` ほか | 緑化率・形態意匠の欄：**画面に足した** |
| 高さ・日影・防火 | `set_height_study` `road_zones` `compare_*` `set_shadow_conditions` `set_fire_*` ほか | 4 つの制限をまとめた照合：**MCP に足した**。根拠図は §3 |
| 概要・省エネ・設備の概要 | `set_project_outline` `set_energy_route` `set_insulation` `set_energy_house` ほか | なし |
| 架構・基礎・壁量・荷重 | `generate_frame` `check_frame` `generate_foundation` `set_wall_calculation` `set_load_inputs` ほか | 架構チェックの CSV：**MCP に足した**。偏心率などの欄は MCP だけ（窓で OK しても消えないようにした） |
| 申請図の工程・Word 様式 | `permit_checks` `confirm_permit_stage` `export_permit_form` ほか | 確認した人・メモ・日：**画面に足した**。転記表：**MCP に足した** |
| 図面一式 | `render_drawing_set` `export_drawing_set` `set_sheet_scales` `set_label_position` `check_drawing_set` | 用紙・工事名：**MCP に足した** |
| 1 枚ずつの図面・表 | `export_drawing` `export_schedule` | PDF と DWG は画面だけ（§3） |

### 1.2 画面だけだった物 → 足した命令・引数

| 画面 | 足した物 |
|---|---|
| マテリアルの「定番」 | `preset_materials`（読む）、`add_preset_material`（入れる。同名があればそのまま。`picture_for` で今ある素材に画像だけ） |
| 自由に回した視点をシーンに | `set_view` の `eye` `target` `up` `perspective`（→ `go_to_scene {save: true}`） |
| 図面一式の用紙・工事名 | `render_drawing_set` の `paper` `project`。答えの `used` が実際に使った物を言う |
| 高さ制限の合成 › 照合 | `compare_combined_height`（部材ごとの超過 mm と、それを決めた制限。`include_csv`） |
| Word 様式の窓の転記表 | `permit_form_transfer`（項目・値・出どころ・状態。案の行には、確定させる呼び方 `confirm` が付く） |
| 架構チェック › 結果を CSV に保存 | `check_frame` の `include_csv` |

### 1.3 MCP だけだった物 → 足した画面

| 命令 | 足した画面 |
|---|---|
| `set_opening_smoke` | 建具の性能の窓に「排煙で開く割合」と根拠（根拠が無いと OK が押せない） |
| `set_drain_basis` | 設備のメニューに「排水管の太さと勾配の基準...」 |
| `confirm_permit_stage` の `by` `note` `on` | 申請図の工程に「記録を書く...」（今までの「確認済みにする」はそのまま） |
| `remove_fitting_type` | 開口のプロパティ、建具の型の隣に「登録を外す」 |
| `clear_face_materials` | 右クリックに「面ごとに塗った素材を外す」（塗りがある時だけ出る） |
| `set_district_plan` の緑化率・形態意匠 | 地区計画の窓に 2 欄 |
| `change_balcony` の柱 5・6 本 | プロパティの柱の数の範囲 |

どれも取り消し 1 回。

## 2. 見つけて直した不具合

**値が黙って消える**（窓に欄の無い値、命令で渡さなかった値）
- 地区計画：緑化率・意匠・垣さくの `open_required` などが、窓で「適用」すると消えた。またぎの線の座標が 6 桁に丸まった。読めない点は黙って捨てていた → エラーを出す。
- 壁量計算：偏心率・柱の欠き取り・壁ごとの `bearing_wall` `panel` が、窓で保存すると消えた。
- 架構の生成：床の穴・1 階の間仕切り土台・筋かい・L 形の 2 階の、表に出ない値が消えた。
- 基礎の人通口の寸法、配筋の `wall_floor` も同じ。
- 命令の側：`set_room_daylight` `set_energy_route` `set_insulation` `set_height_study` は、渡さない値を消していた → 今の値が残る。消す時は、今までどおり空の値を渡す（`set_height_study` の部分は `null`）。
- `set_material_texture`：縦横を渡さないと 1000×1000 に伸びた → 画像の比のまま。画像でないファイルは断る。

**1 回の操作が何回もの取り消しになる → 1 回に**：断熱ラインのペン、図面の選び方、外皮の入力、構造の入力、辺の線を隠す、グループ解除、分解、配置の独立・鏡像、建具の性能、`mirror_placement`。途中で失敗したら全部が元に戻る（`src/app/UndoStep.h`）。

**ほか**
- **別の家の工事名が図面に載る**：最後に打った工事名がパソコンに残り、物件の「計画概要」の工事名より優先されていた。物件の名前を先にした（1 枚ずつの図面・図面一式・表・根拠図）。表題欄の字だけの話で、図の描き方は同じ。
- 建具の性能：熱貫流率が未入力だと枠だけを直せなかった。
- 道路高さの表・擁壁の高さに数でない字を入れると黙って捨てていた。
- `render_drawing_set`：実際に使った用紙と工事名が、答えから分からなかった → `used` で返す。
- 知らない建具の種類を断る時に、使える種類を並べる。
- `set_opening_performance`：`u_value` を消すのと一緒に η などを渡すと、渡した方も消えていた → 断って言う。
- `change_porch` の `canopy` に字以外を渡した時の内部エラー。
- 日影の条件：政令市などの条例の区分の引き方が、ほかの所と違っていた（`ordinanceRegionOf` にそろえた）。

## 3. わざと足さなかった物と訳

| 物 | 訳 |
|---|---|
| 1 枚の図・表・求積図の PDF、DWG、高さの根拠図と計算表 | 図面を描く側の仕事で、ほかのセッションが触っている。PDF を書く部品は画面側（Qt）だけにある。一式の PDF は `render_drawing_set`、1 枚は DXF・JWW で出せる |
| 屋根の外形、階段の細かい寸法、部材の回転・固定端、偏心率、書き出しの細かさ | 画面に出すと欄が増えて普段の操作が見えにくくなる。値が消えない事だけを守った |
| `query_objects` `aggregate` `batch` `edit_each` `get_changes` | AI が一度に扱うための物。人は選択とプロパティでする |
| グループの中に入って描く、作業面、X 線、印刷、アプリの設定 | 画面の状態か、その PC の設定。モデルは変わらない |
| 違う形の引数・無い id を、断る | 前から通っていた呼び方が止まる。答えはそのまま返し、使われなかった事を横に言う |
| 長い答えを、初めから短くする | 前からの答えの形が変わる。`brief: true` を足し、長い時は短い形がある事を横に言う |

## 4. MCP の答えの見直し

空のモデルに、全部の命令を「引数なし・無い id・違う形」で呼んだ（約 2250 回）。前 → 後：

| 見た事 | 前 | 後 |
|---|---|---|
| 「type must be …」だけで、どの引数か言わない | 187 | 1（`find_commands` の `query`） |
| 「Object not found」だけで、どの id か言わない | 203 | 0 |
| 違う形の引数が黙って通る | 53 | 6（通す事は同じ。残り 47 は、使われていないかもしれない事を横に言う） |

- 命令の名前の打ち間違いには、近い名前と `find_commands` を返す。引数の名前も同じ。
- 名前を id の所に入れた時は、その名前の物の id を返す。
- MCP では、断る答えに横の注意（知らない引数など）が付いていなかった → 付けた。
- 単位：名前で分からない数の引数 144 個に、説明として単位を付けた（mm・度・W/(m K) など。`src/core/src/CommandUnits.cpp`）。
- 同じ事を聞く道具が 2 つ：`yokohama_height_district_at` と `compare_yokohama_height_district` は、`height_district_at`・`compare_height_district` の前の名前。残したまま、説明を 1 行にした。
- 説明に無いのに受けていた引数を書いた：出窓の `sides_given`、準耐力壁の `semi`・`semi_brittle_checked`・`semi_brittle_basis`。`generate_frame` の `second_floor` は説明の中で食い違っていた。

長い答えの `brief: true`（例題 E、KB）：

| 命令 | 全部 | brief |
|---|---|---|
| `drawing_labels` | 2361 | 9 |
| `check_frame` | 1570 | 11 |
| `member_checks` | 722 | 13 |
| `take_off` | 411 | 23 |
| `beam_timber` | 211 | 12 |
| `check_beams` | 125 | 11 |
| `check_foundation_supports` | 91 | 0.5 未満 |
| `list_wall_bays` | 73 | 17 |
| `column_n_values` | 51 | 8 |

## 5. 書いた所

- core：`CommandHints`（断る時の次の一手）、`CommandBriefs`（短い答え）、`CommandUnits`（単位）、`KeptInputs`（渡さない値を残す）、`AuditReads`（画面だけだった読み取り）。`CommandApi.cpp` は呼ぶだけ。
- app：`ScreenInputs`（新しい窓と、定番の素材・視点）、`KeptAnswers`（窓に無い値を残す）、`UndoStep.h`。
- docs/90 の約束：B-09（人と AI が同じ言葉・同じ事）と、取り消し 1 回の約束。

## 6. 試験

手元の Linux（この枝を組み立てた物）で流した。CI の結果は見ていない。

- **計算テスト済み**：core 全件 3449 件。落ちたのは、命令の数を 33 と決めていた 1 件だけ（2 つ足したので 35 に直し、流し直して合格）。27 件は前からの条件で飛ばされる物。新しい試験は `tests/test_mcpaudit2.cpp`。
- **GUI 自動確認済み**：変えた窓に関係する 51 本（`gui_mcpaudit1`・`gui_mcpaudit2`・`sbr_gui_tests` を含む）。落ちたのは `structureInputsFromTheScreen` の 1 項目だけ。構造の入力は「3 つの頁を変えると取り消し 3 回」という前の決まりを確かめていた。1 回の操作は取り消し 1 回にしたので、試験をそちらに直し、流し直して合格。
- **最後の直しの後の流し直し**：core 全件は合格 3422・飛ばし 27・失敗 0。GUI は `sbr_gui_tests`（合格 291・飛ばし 9）・`gui_mcpaudit1`・`gui_mcpaudit2`（13）・図面の速さの 2 本が失敗 0。ほかの 46 本は、最後の直し（`render_drawing_set` の答えと、建具の種類の断り文）の前の結果。
- GUI は offscreen だと MainWindow を出した所で落ちるので、CI と同じ Xvfb（xcb）で流した。関係しない GUI 試験は流していない。
- 右クリックの「面ごとに塗った素材を外す」と、設備・工程の新しいボタンは、押す所からの試験は無い（開く窓と中の処理は試験がある）。
- `python3 tools/lint/portable_cpp.py` は 0 件。
- Windows 実機確認（人の操作）：していない。

## 7. 残り

- `export_drawing_set`（DXF・JWW）の一式に、案内図の地図の絵が入らない（画面の一式には入る）。地図の取り寄せが画面側にあり、図の中身の話なので触っていない。
- `set_vicinity_map` は `marks` を渡さないと印が消える（説明には書いてある。前からの意味なので変えていない）。
- 採光係数の根拠だけを消す事ができない。
- 壁の型を画面で替えた時に芯の幅が戻る疑い：コードを読んだだけで、確かめていない。
- `set_site_drainage` `set_site_fences` の中の知らないキーは、断らずに捨てる。
- 省エネの家の送信は取り消し 2 回。条例の窓は、負の標高を「未入力」と読む。
- Windows 実機での確認（人の操作）はしていない。
