# レーン mcpaudit1：画面の操作と MCP の命令の突き合わせ（途中）

日付：2026-12-25　ブランチ：`lane/mcpaudit1`（`lane/check` から）
**途中で止めた（使用量の上限）。命令はまだ 1 つも足していない。コードの変更は無く、ビルド・テストもしていない。**

## 1. 調べ方

`python tools/survey/gui_mcp_gap.py .`（リポジトリの根で）：`src/app` が呼ぶ `Modeler` の関数のうち、命令の側（`CommandApi*`・`*Api*`・`CommandHelp.cpp`）に名前が出ない物と、その逆を並べる。

- 画面から呼ばれる `Modeler` の関数は 313、そのうち命令の側に無い物は 40。命令は約 480。
- 名前だけの比べ方なので、別の関数で同じ事ができる命令があるかは、1 つずつ見る必要がある。
- **見えない物**：関数は同じで渡せる値が少ない命令（ダイアログの欄ごとの差）、`Modeler` を通らない画面の機能（表の CSV、Word 様式など）。まだ見ていない。

## 2. 画面だけの候補（モデル・図面の中身を変える物。上から大きい順の見立て）

| 画面の操作 | 関数 | 命令の側の今 |
|---|---|---|
| 保存済み断面の名前・位置・向き・削除・切り替え、断面をすべて削除 | `updateSection` `removeSection` `activateSection` `clearSections` | `set_section`（作る・外す）、`set_section_drawing` だけ |
| 断面平面・カット・塗りつぶしの表示 | `setSectionPlanesVisible` `setSectionVisible` `setSectionFillVisible` | `set_display` の説明には無い |
| 画像の下敷き | `addImageUnderlay` | 命令の側に作る関数は無い |
| 分解（コンポーネント → 個別） | `explode` | `ungroup` は `m.ungroup` だけを呼ぶ |
| コンポーネントの定義の名前 | `renameDefinition` | 無い。`rename` で足りるかは未確認 |
| コピー・貼り付け（モデル間）、開口の貼り付け | `copyToClipboard` `paste` `pasteOpening` | 同じモデルの中は `copy_array`・`copy_opening` がある |
| 描いた線の点の直し | `setCurvePoints` | `move_vertices`・`add_edge_points` で足りるか未確認 |
| 線で面・立体を分ける | `splitWithLine` `splitWithCurve` | `split_face` で足りるか未確認 |
| 物の色・位置・1 つだけ表示 | `setColor` `setPosition` `setVisible` | `paint`・`move`・`hide`／`unhide_all` で足りるか未確認 |
| 新規 | `newDocument` | `open` はあるが、新規に当たる関数は呼ばれていない |

残りの候補：`setLabelPlacement`（`set_label_position` がある。関数の名前が違うだけの見込み）、`transform`・`faceFromSelection`・`updateMaterial`（`move`・`face_from_loop`・`update_material` の見込み）。グループ・コンポーネントの中に入る操作（`setActiveGroup` `beginComponentEdit` ほか）は画面の状態。ほかは画面の下見・判定用に見える。どれも未確認。

## 3. MCP だけの候補（`src/app` に名前が出ない関数）

`balconyNear` `changeElementType` `changeOpeningType` `clearFaceMaterials` `clearLabelPlacements` `deleteFaces` `distribute` `extrude` `followState` `generateFrame` `mirrorAcrossFace` `removeFittingType` `saveCopy` `setInsulationExposure` `setOpeningSmoke` `setSiteGroundZones` `splitAcross`

画面が別の関数で同じ事をしている物が混じる（例：架構の作成は画面にもある）。画面の置き場所の案はまだ書いていない。

## 4. 残り

1. §2 の「未確認」を 1 つずつ確かめる。
2. §2 の上から命令を足す（断面、下敷き、分解、定義の名前の順）。画面と同じ関数を呼び、`readBacks()`・`builtinEffect` にも足し、テストを書く。
3. ダイアログの入力欄と命令の引数を欄ごとに比べる。`Modeler` を通らない機能も見る。
4. 命令の説明文と実際の引数のずれを直す（手つかず）。
5. §3 を絞り、画面の置き場所の案を書く。
