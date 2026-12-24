# レーン fuzz1：命令をでたらめな順に流しても壊れない事

## やった事

MCP の命令を、種を決めた乱数の順と引数で、例題の家・小さな家・空のモデルに流す道具（`tools/fuzz/`）を作り、見つかった物を縮めて直した。命令は MCP サーバーの入口（`tools/call`）から入れるので、AI が使う時と同じ道を通る。

引数は、別のテストで通った呼び出しを集めたお手本（`corpus.jsonl`）と手書きの 194 件（`extra.jsonl`）を元に、相手を差し替え、4 割は 1〜2 か所をわざと壊す（0・負・とても大きい数、違う型、無い id、キーの抜け）。残りは命令の説明（スキーマ）から作る。`batch`・`preview`・`edit_each`・取り消し・やり直しも混ぜる。

毎回見る事と、見つけた時の札：

| 見る事 | 札 |
|---|---|
| 落ちない・固まらない（1 命令 60 秒まで） | CRASH・HANG・SLOW |
| 断られたら、モデルが 1 バイトも変わらない。取り消し・やり直しの列も同じ | REFUSED_CHANGED・REFUSED_HISTORY |
| 読むだけの命令がモデルを変えない | READ_CHANGED |
| 取り消し 1 回で前と同じ、やり直し 1 回で後と同じ。1 命令は 1 段。空の段を作らない | UNDO・REDO・NO_UNDO・MANY_UNDO・EMPTY_UNDO |
| 保存して開いて、また保存しても同じ。作り方の記録から形を作り直せる | SAVE・RECIPE |
| 点検 25 種と図面一式（全部・実施）が答えを返す | CHECK |
| 断りの言葉に、プログラムの中の言葉が出ない | WORDS |

## 使い方

```bash
cmake -S . -B build-fuzz -G Ninja -DCMAKE_BUILD_TYPE=Release -DSBR_BUILD_FUZZ=ON && ninja -C build-fuzz sbr_fuzz
```

```bash
python3 tools/fuzz/run_seq.py build-fuzz/tools/fuzz/sbr_fuzz <空の置き場> 3 60 40 0 empty:1:20 <家.sbr>:1:5
```

- 数字は順に、同時に走らせる数、1 命令の秒数の上限、1 回の命令数、図面一式を何回に 1 回作るか（0 は作らない）。`<家>:<最初の種>:<回数>`。
- 縮める：`shrink.py <sbr_fuzz> <家|empty> <run_N.jsonl> "<FIND の行の言葉>"`。
- お手本をそのまま流す：`sbr_fuzz replay <家|empty> corpus.jsonl 60 finish`。`SBR_FUZZ_SAY=1` で答えを全部出す。
- 相手の書き方：`"@wall:2"` は 3 つ目の壁（無ければ数を回して数える）、`"@revision"` は今の版の番号。

CI に入る分は `tests/test_fuzz1.cpp`（小さな家 160 命令、空のモデル 300 命令、縮めた手順）。全部で約 12 秒（4 コアの Linux）。長い分は CI に入れていない。

## 見つけて直した物（大きい順）

| # | 見つけた事 | 縮めた手順 | 直し | テスト（`Fuzz1.`） |
|---|---|---|---|---|
| 1 | **取り消しても元に戻らない。読むだけの命令や断られた命令でもモデルが変わる。** 重なりの計算（OCCT の Boolean）が、渡した形そのものに線と許容差を書き込むため。隣に箱や面を作るだけで、元の敷地の面の保存が長くなった | `create_box` か `create_polygon` を 1 回 | 渡した形を変えない計算（`KeptArguments.h`）に、約 30 か所を変えた | `AFaceBesideANewOneStaysAsItWas` |
| 2 | 回転体・ロフトの元の形、断られた中空化の相手の形にも同じ書き込み | `revolve`、`loft`、厚すぎる `shell` | 写しの上で作業する。同じ作りのスイープ・面取り・角丸・オフセット・穴ふさぎ・開いた形の押し引きも直した | `TheShapeSomethingIsMadeFromStaysAsItWas` |
| 3 | 断られた命令が、途中までに刻んだ段を残しうる（やり直しの列も消える） | （直す時に見つけた作りの穴） | 命令ごとに「試し」として始め、断ったら文書・取り消しとやり直しの列・設定をまとめて戻す | `WhatARefusedCommandDidIsTakenBack` |
| 4 | 消した色を取り消すと、一覧の最後に戻る（部品の定義も同じ作り） | `delete_material` | 元の位置に戻す | `WhatIsDeletedComesBackToItsPlaceInTheList` |
| 5 | 開いて保存し直すと、形の中の印（free・checked）が変わる | 開口の多い形の `shell` | 印を、読み戻した時と同じ値にそろえて書く | `TheKernelsMarksAreNotInTheFile` |
| 6 | 何も変えない命令が空の段を残す。1 回分の取り消しが空振りし、やり直しの列も消える | もう一度の `fit_walls_to_roof`、同じ値の `set_site_zone` など | 何も変わらなければ段を残さない | `ACommandThatChangesNothingLeavesNoStep` |
| 7 | 断りの言葉に中の名前が出る（`[json.exception…]`、`gp_Dir() - input vector has zero norm`） | `make_slope`・`make_porch`・`check_structure`・`patch` に違う型や同じ点 | 名前を消し、理由だけ残す | `TheKernelsNamesAreNotInTheAnswer` |

ほかに、土台の `PlanDetails.cpp` は include が 1 行足りず Linux でビルドできなかったので足した。

2 の直しの途中で、開いた形の面を押し引きする向きを逆にする間違いを 1 度入れ、前からあるテスト（`OpenPushPull`）が見つけたので直した。

## 決めた事と理由

- **形の計算で元の形を変えない方を、保存の時にごまかすより先に直した。** 形は取り消しの列・部品・保存で共有しているので、書き込みを止めないと別の所で出る。
- **「何も変えない命令は段にしない」**のは、命令 1 つにつき変わった物が 100 個以下の時だけ調べる。大きい命令を遅くしないため。
- **SAVE の比べ方**：数字の最後の桁（1e-9 まで）の違いは同じと見る。回した向きを 15 桁で書いて読み直すと最後の桁が動くが、2 回目からは動かない。
- 他のソフトのファイルを読む命令と、モデルを丸ごと入れ替える `open` は乱数の流しに入れていない（読込は `sbr_fuzz file` が別に見る）。
