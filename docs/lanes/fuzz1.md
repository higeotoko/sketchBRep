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
