# レーン pointref：AI が「モデルの物」で点を言う・測る（G-A）

日付：2026-12-11　ブランチ：`lane/pointref`（ローカル main 5bf39a1c から）

元：調べ `modelgap.md`（自由モデリングの抜け）の 1 位「MCP で物の点を指して動かす・測る」（1・1b・1c・13）。
オーナー 2026-12-11「AI にやらせるうえでも、自分で操作する上でも、その操作があるだけでモデリングのしやすさが向上するようなやつ」。
**AI（MCP）の操作だけ**。GUI・図面・形の演算は変えていない。どのモデルにも効く作り（例題の名前・id・座標での分かれ道は無い）。

## 1. できること

### 1.1 点の参照（点を受ける全命令で）

`[x, y, z]` の代わりに、次のどれかを書ける。今の座標の書き方はそのまま使える（後方互換）。

| 書き方 | 点 |
|---|---|
| `{"id", "corner": "min" \| "max" \| "center"}` | 物の外接箱の角・中心 |
| `{"id", "corner": ["center", "center", "max"]}` | 軸ごと（この例は上面の真ん中） |
| `{"id", "vertex": n}` | 角（`get_object.corners` の番号） |
| `{"id", "face": n か {"normal", "near"}}`（`"at": "center"` は省略可） | 面の中心（`get_object.faces` の centroid と同じ） |
| `{"id", "edge": n か {"near"}, "at": "start" \| "mid" \| "end"}` / `"t": 0〜1` | 辺の上（長さの割合。既定 mid） |
| `{"grid": "X1/Y2"}` | 通り芯の交点 |
| `{"from": 点, "to": 点, "t": 0.5}` | 2 点の間（点は参照でもよい） |

どれにも足せる：`"level": "2FL"`（z をそのレベルの高さに。`z` を一緒に書くとその上）、`"z"`（絶対の高さ）、`"offset": [dx, dy, dz]`。
面・辺の選び方（番号・`normal`・`near`）は、push_pull・fillet_edges などと同じ関数（`selectFace` / `selectEdge`）を使う。番号の付け方も同じ。

- 入口は `CommandApi.cpp` の `xyz()` 1 か所。点・ベクトルを読む命令はほぼ全部ここを通るので、**全命令が一度に参照を受ける**（create_* の点、move・rotate・scale・copy_array・revolve の点、dimension・guide、near の点など）。
- 平面の点（壁・屋根・階段・室の `points` / `outline` / `path` / `at`、通り芯名も受ける所）は `GridLookup::point` で、参照の x, y を取り、高さは今まで通り `base`。
- その外で `[x, y]` を自前で読んでいた 6 か所（バルコニーの at、開口のコピー先 at、建具の向き point、ポーチ・勝手口の at 2 か所、真北の from/to）も参照を受けるようにした（`planAt`）。
- 命令の schema（`describe` / MCP の inputSchema）は自動で広げる：点の名前（point, start, end, center, origin, position, axis_origin, at, target, near, from, to）・点の列（points, outline, path の items）・ベクトルの名前（vector, delta, by, direction, axis_direction, x_axis, y_axis, offset, normal …）で型が配列の所を `anyOf: [元, 参照]` に。厳しいクライアントでも参照を送れる。

### 1.2 ベクトル・方向の参照

`{"from": 点, "to": 点}`（to − from）、`{"id", "edge"}`（辺の始点→終点）、`{"id", "face"}`（平らな面の外向き法線、長さ 1）。`"length"` でその長さに、`"reverse": true` で逆向き。

### 1.3 命令ごとの足し算

- `move` / `copy_array` / `move_vertices`：`vector`・`delta` の代わりに `from` と `to`（その点をこの点へ）。両方書くと断る。`move` と `move_vertices` の required から vector / delta を外した。
- `move_vertices`：`vertices`（corners の番号）でも角を指せる。
- `rotate`：`angle` の代わりに `from_direction` と `to_direction`（軸の方向から見て、前者を後者に重ねる角度。結果に `angle`）。軸に沿った方向は断る。
- `get_object`：`edges`（index, start, end, mid, length、曲線は straight: false）と `corners`（index, point）。数は 0.001 mm に丸め。400 個まで（越えた数を `edges_more` / `corners_more`）。`elements: false` で省く。
- `measure {a, b}`（新規・読むだけ）：a, b は点（座標か参照）、物の id、`{id, face}`、`{id, edge}`。最短距離・両側の点・delta・touching（触れている／重なっている）・まっすぐな辺／平らな面どうしなら angle（鋭角）・parallel・perpendicular。
- MCP の instructions（`McpServer.cpp`）に参照・from/to・measure の使い方を足した。docs/06 の一覧も。

### 1.4 読めない参照

何も変えずに失敗し、何が無いかを言う（例）：
`no object with id 'nope'` / `object W has no corner 99 (it has 8; see get_object.corners)` / `'corner' takes "min", "max" or "center" …` /
`'at' on an edge is "start", "mid" or "end" …` / `'t' is a share of the edge's length, 0 (start) to 1 (end)` / `no level '9FL' (levels: GL, 2FL)` /
`no grid line named 'X1'` / `with 'id' give one of 'corner', 'vertex', 'face' or 'edge' …` / `give 'vector' or 'from' and 'to', not both`。

## 2. 決めたこと

- 参照の書き方はまとめ役の決め（corner / face / edge / grid ＋ z・level）に、`vertex`・`from/to/t`（間の点）・`offset` を足した。どれも「座標を足し引きしなくて済む」ため。
- 点の文脈の `{"from","to"}` は「間の点」（t 既定 0.5）、ベクトルの文脈では「to − from」。どちらの文脈かは引数の名前で決まる（`pointref::isVectorKey`）。
- 辺の start / end は辺の曲線の向き（`get_object.edges` に出る向き）。面の向きや辺の向き付けでは変えない（一覧と同じなら AI は迷わない）。
- 参照を読むモデルは、命令を実行している間だけ `thread_local` で持つ（`RefModelerScope`。batch・preview の入れ子でも外側に戻る）。拡張命令（HeightTwoApi など、文字列で受ける物）には通していない。

## 3. 確かめ

- コアのテスト `tests/test_pointref.cpp`（`PointRef.*`）：各参照（corner 語・軸ごと、vertex、face、edge の start/mid/end/t/near、間の点、level・z・offset）、from/to の move・copy_array・move_vertices、辺のベクトル・reverse、batch の `$1.id` 入り参照、rotate の方向から角度、measure（距離・delta・面の直角／平行・重なり・辺の角度）、get_object の edges / corners と elements: false、schema の anyOf・required、measure が read、通り芯の交点・平面の点、読めない参照の言葉と「何も変わらない」。
  ローカル：`PointRef.*` 7 件成功（例題の 1 件は変数が無いと飛ばす）、**コア全件 1537 件中 1528 成功・9 飛ばし・失敗 0**（コミット 141b59a4 の内容）。GUI テストは流していない（schema・MCP を見る GUI テストは無い。CI が正）。
- 例題H の写し（scratchpad、**保存していない**。配布ファイルとバイト一致のまま）：`SBR_POINTREF_MODEL=<写し> sbr_core_tests --gtest_filter=PointRef.ExampleModelSteps` で、座標を一つも計算せずに 3 手：
  1. 300 角の箱を、1 枚目の壁の上の角 `{"id": 壁, "corner": ["min", "min", "max"]}` に置く → measure で距離 0。
  2. 箱の角 `{"corner": "min"}` から、2 枚目の壁の角 `{"vertex": 1}` へ move（from / to）→ measure で距離 0。
  3. 2 枚目の壁の一番長い辺（7511.0 mm）を `{"id": 壁, "edge": n}` のベクトルにして、copy_array で 3 つ（divide）→ 最後の写しまで measure で 7511.000 mm。
  通った（3.8 秒）。

## 4. 残り・マージの注意

- golden は変わらないはず（図面・形の演算に触っていない）。
- `CommandApi.cpp` の足し算は入口（`xyz` / `GridLookup::point` / `run`）と、move・rotate・move_vertices・copy_array・get_object・measure の所だけ。中身は新しい `src/core/src/PointRef.{h,cpp}`。
- GUI には何も足していない（推論の追加は別レーン G-B）。
