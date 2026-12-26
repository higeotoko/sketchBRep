# レーン uifuzz1：画面をでたらめに触っても、落ちない・固まらない・戻れる事

土台は `lane/base495w`（802eb9fd）。Linux（Qt 6.4.2／OCCT 7.6／GCC 13／Release、Xvfb、OpenGL は CPU で描く Mesa）で行った。**Windows の実機では確かめていない。**

## やった事

人のように画面を触る道具（`tools/fuzz/UiFuzz.cpp`、`run_ui.py`）を作り、見つかった物を縮めて直した。

- 手は別のスレッドから、マウスとキーを「機械から来た物」として入れる。答えを待つ窓（保存しますか、など）が出ていても、人と同じように触れる。
- 手の種類：道具・メニュー・右クリックのメニュー、3D と平面での押す・2 度押し・ドラッグ・ホイール、Esc・Enter・Delete・Ctrl+Z／Y、数字の打ち込み、窓の欄へ値を入れて OK／取消、窓を開いたまま別の操作、例題を開く・保存・閉じる、窓の大きさ。
- 外へ送る物（SumiCAD・AI・地図・住所など）は除き、通信も切ってある。書き出し・設定・自動保存は作業フォルダーの中だけ。

毎手の後に見る事と札：

| 見る事 | 札 |
|---|---|
| 落ちない・10 秒より長く固まらない | CRASH・HANG・SLOW |
| 中で例外が起きていない、道具の内部エラーが出ない | EXCEPTION・TOOL_FAILED |
| 消せない窓が残らない | STUCK・ESC_WINDOW |
| Esc 2 回で選択の道具に戻る（1 点ずつ戻る道具は、点が無くなってから） | ESC・ESC_MANY |
| 取り消しで前、やり直しで後のモデルに戻る。黙って変わらない | UNDO・REDO・SILENT |
| 保存せずに閉じる・別の物を開く時に必ず聞く | LOST・CLOSE |
| 英語の中の名前、エラーの生の文が出ない | WORDS |

## 使い方

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSBR_BUILD_FUZZ=ON && ninja -C build sbr_ui_fuzz
```

```bash
python3 tools/fuzz/run_ui.py run build/tools/fuzz/sbr_ui_fuzz <空の置き場> 2 120 examples/example_e.sbr:1:2 empty:1:20
```

```bash
python3 tools/fuzz/run_ui.py shrink build/tools/fuzz/sbr_ui_fuzz <家.sbr|empty> <steps.jsonl> "<FIND の行の言葉>"
```

- 数字は順に、同時に走らせる数、1 回の手数。`<家>:<最初の種>:<回数>`。縮める時の言葉は `CRASH`・`HANG` でもよい。
- Xvfb は道具が立てる。同時に流しすぎると遅さの札が増えるので、SLOW は空いた機械で計り直す。
- 同じ種でも、時間が関わる所（描き直し・裏の計算）は毎回まったく同じにはならない。残った `steps.jsonl` を `replay` で流し直す。
