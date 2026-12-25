# レーン mcpaudit1：画面の操作と MCP の命令の突き合わせ

日付：2026-12-25　ブランチ：`lane/mcpaudit1`（`lane/check` から）
**ビルド未確認。コードもテストも手元では一度もコンパイルしていない（ほかのレーンがビルド中のため）。CI の結果も待っていない。**

`ui_*`（画面のボタンを押す命令）でしかできない事は「できない」と数えた。

## 1. 調べ方と、その限り

- `python tools/survey/gui_mcp_gap.py .`：`src/app` が呼ぶ `Modeler` の関数 313 のうち、命令の側に名前が出ない 40 を候補にし、大きい物を読んだ。
- ダイアログの欄と命令の引数：命令ごとに、説明（schema）に無いのに処理が読むキーを機械で探した。直に読む分は 0 件。別の関数へ渡す分は 3 件出て、`place_furnishing`・`change_furnishing` はわざと断るためのキー、`take_off` は隣の `list_wall_bays` のキーの取り違え（誤検出）だった。
- `Modeler` を通らない物（Word 様式、CSV、シーン）は、保存の窓とメニューから拾った。
- **限り**：全部のダイアログの全部の欄を人の目で 1 つずつ比べた表ではない。§4 の「残り」は grep とコード読みによる。

## 2. 画面だけだった物 → 足した命令

どれも画面と同じ関数を呼ぶ。モデルを変える物は 1 回で 1 つの取り消し（シーンの 1 行だけ例外）。

| 画面の操作 | 足した命令 | 読み返し |
|---|---|---|
| 保存済み断面の名前・位置・向きの反転・平面の表示・この断面でカット | `change_section` | `get_section` |
| 断面の削除、断面をすべて削除 | `remove_section` | `get_section` |
| 断面平面・カット・塗りつぶしの表示 | `set_section_display` | `get_section` `display` |
| 画像の下敷き | `add_image_underlay`（ファイル系） | `list_objects` |
| 分解（コンポーネント → 個別） | `explode` | `list_objects` |
| コンポーネントの定義の名前 | `rename_definition` | `placement_parameters` `definition_name` |
| コピー・貼り付け（モデル間も） | `copy_to_clipboard` → `paste` | `list_objects` |
| 描いた曲線の点の直し | `set_curve_points` | `get_object` `curve_points` |
| 描いた曲線で面を分ける | `split_face` の `curve` | `get_object` |
| 1 つだけ表示・非表示 | `set_visible` | `get_object` |
| 新規 | `new_document`（ファイル系。未保存があれば断る） | — |
| シーンの名前・今のビューで更新・削除 | `change_scene`（アプリ起動中のみ。画面と同じく取り消しに入らない） | `list_scenes` |
| 確認申請の Word 様式 3 種 | `export_permit_form`（アプリ起動中のみ。既にあるファイルは `overwrite` が無ければ断る） | — |

決めた事と理由：
- AI のコピーは、人の Ctrl+C とは別に持つ。人がコピーした物を AI が消さないため。別の `.sbr` を `open` した後も残る。
- 別のファイルに貼ると、マテリアルと画像は付いて来ない（画面と同じ）。`paste` は足りない物を返事に並べる。定義が無いコンポーネントは断る。
- `add_image_underlay` は画像の頭（寸法）だけを見る。画面は絵を開いて確かめるので、壊れた画像は画面だけが断る。
- ファイル系は、ほかのファイルの命令と同じ許可（「この PC の AI にファイル操作と画面操作を許す」）が要る。ChatGPT の経路では使えない。

名前は違うが、前からできた物：色 `paint`、位置 `move`、開口の貼り付け `copy_opening`、素材の直し `update_material`、文字の位置 `set_label_position`、線から面 `face_from_loop`、壁量の入力 `set_wall_calculation`、Word 様式の案の確定 `set_project_outline`、敷地境界・道路・接地外周の解除（`set_site_boundary` の `outline: null`、`set_site_road`・`set_site_ground` の `clear`）、用途地域を未入力に戻す（`set_site_zone` の空の `zone`）。

## 3. 直した物

説明文：
- `set_section`：「両方省くと断面を消す」→ 実際はカットが止まるだけで、断面は残る。呼ぶたびに 1 つ増える事も書いた。
- `get_section`：返す物を実際に合わせた。`index`・`visible`・`display` を足した。
- `capture_window`：開ける窓の多くと、引数 `id`・`part`・`type` が説明に無かった。
- `placement_parameters`：定義の名前を返す。

見つけて直した不具合：
- AI が `open` した後、シーンのタブが前のファイルのままだった。`open`・`new_document` の後に作り直す。
- `set_material_texture` は日本語のフォルダのパスを UTF-8 として読んでいなかった。

## 4. 残り：まだ画面だけの物

| 画面の操作 | 足さなかった理由 |
|---|---|
| 1 枚の図だけの拾い出し CSV、高さの比較の表の CSV、提出の図面リスト CSV、提出図書の照合 | 図面を読む物で、次に足すならここ。画面の窓の中で組み立てているので、先に計算を窓から出す必要がある |
| ビューの PNG を決めた場所に保存 | `capture_view` は一時ファイルを返す |
| グループ・コンポーネントの中に入って描く | 画面の状態。中の寸法は `set_definition_parameter` で直せるが、中に新しく描く命令は無い |
| 平面・立面モードと作業面 | `ui_plan` だけ。命令は世界座標で描けるので、モデルは作れる |
| 透視投影、X 線、画面の表示だけの物 | モデル・図面は変わらない |
| 印刷 | プリンターの窓が要る |
| DWG の読み込み | 変換ソフトが要る。DXF は `import_dxf` |
| 自動保存、ホイール、DWG 変換ソフトの設定 | アプリの設定 |

## 5. MCP だけの物と、画面の置き場所の案（画面は変えていない）

`src/app` に対応する呼び出しが見当たらない物。置くなら上の行から。

| 命令 | できる事 | 置き場所の案 |
|---|---|---|
| `set_opening_smoke` | 排煙に効く開きの割合と根拠 | 開口のプロパティ、採光の欄の隣。未判定の窓を人が直せないので一番に |
| `daylight_factor_estimates` `apply_daylight_factors` | 採光補正係数をモデルから出して全部の窓に入れる | 室の一覧と面積の窓に「採光補正係数をまとめて入れる...」。値の表を見せてから入れる |
| `set_drain_basis` | 排水管の径と勾配の根拠 | 「配管設備の使用材料表・仕様書・電源の種類...」の窓に 1 節 |
| `change_opening_type` `remove_fitting_type` | 登録した建具の型を直して全部に反映、型を消す | 「登録した建具の型」メニューの各行の右クリック |
| `set_construction_overrides` | 木造の既定の寸法（画面は読むだけ） | 「部材の設定...」に「この物件の既定」 |
| `set_attribute` | 自由な属性 | プロパティの一番下、折りたたみ |
| `query_objects` `aggregate` `edit_each` `get_changes` `batch` | 条件で探す、まとめて直す | 置かない。AI の使い方のための物 |

## 6. テストと確かめ

- 足した：`tests/test_mcpaudit1.cpp`（計算）、`tests/test_mcpaudit1_gui.cpp`（シーン、Word 様式、新規の後のタブ）。**どちらもまだ走っていない。**
- 流した：`lane/winlint1` の `portable_cpp.py`。1 件は `MainWindow.cpp` の自動保存にある前からの行（`std::filesystem` を直に include していない）で、触っていない。
- `new_document` は、乱数で命令を流す道具（`tools/fuzz/Sequence.cpp`）の列から外した。モデルを入れ替えるため（`open` と同じ）。

## 7. マージの注意

- `CommandApi.cpp`（命令の表、`isFileCommand`、`readBacks()`、`appCommandSpecs()`）、`MainWindow.cpp`、`tests/CMakeLists.txt` を触った。ほかのレーンと重なりやすい。
- `split_face` の `required` から `points` を外した（`curve` でもよいため）。
- golden と例題は触っていない。
