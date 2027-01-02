# 374 並行のレーン（複数セッションで同時に開発する）

日付：2026-12-01　オーナーの了承：案B（「案Bで準備」2026-12-01）

## なぜ、この形か

調べた事（2026-12-01）：

- 直近 3 日のコミット 117 本のうち、DrawingSheet.cpp 30 回・Schedules.cpp 21 回・ロードマップ docs/361 15 回。図面と表の仕事は、ほぼ全部ここを通る。
- 図面一式を変えると、どの仕事でも tests/data/golden_sheets.json が変わる。
- docs の番号は 1 本の列（370、371…）。
- 例題を流すと sbr_mcp が 1 つのアプリにつながる（無ければ立ち上げる）。GUI テストはクリップボード・画面で落ちる事がある。アプリと GUI は 1 つずつしか回せない。
- ビルドは 1.7 GB。sbr.py のログとテスト用一時フォルダは 1 か所だった。
- CI は main と作業ブランチでしか走らなかった。

なので、コードを書くレーンはたくさん並べず、次の 3 種類にした（案B）。

| 種類 | 数 | する事 | しない事 |
|---|---|---|---|
| 本体（まとめ役） | 1 | 作業ブランチ、マージ、golden、ロードマップ、ZIP・検証・記録、例題（アプリ） | ― |
| コードのレーン | 1（多くて 2） | 中心のファイルと重ならない仕事。ビルド・コアのテスト・CI | docs/361・golden のコミット、ZIP・検証・記録・例題、作業ブランチへのマージ |
| 調べ物のレーン | 何本でも | e-Gov などの本文を読み、条文の場所・値・読んだ日を docs/research/ に書く | コード |

案C（コードのレーンを 3 本以上）は、中心のファイル・golden・アプリの取り合いで、マージの手間が得を消すので選ばない。

## 作った物

- **sbr.py**
  - `lane new <名前>`：本体から使う。`work/sketchBRep-lanes/<名前>` に worktree と `lane/<名前>` のブランチを作る。
    - ビルドの設定は、本体の CMakeCache から写す（Release、依存の場所、SketchUp SDK の場所、openNURBS の有無）。
    - openNURBS は本体のビルドの取ってきたソースを使う（ネットから取り直さない）。
  - `lane list`：レーンごとに、作業ブランチより先・後ろのコミット数と、未コミットの有無。
  - `lane remove <名前>`：作業ブランチへマージ済みで、未コミットが無い時だけ worktree を消す。ブランチは残す。
  - レーンで使った時は、ログ（`%TEMP%\sbr-logs-<名前>`）とテスト用一時フォルダ（`work\test-temp-<名前>`）を分ける。本体は今までの場所のまま。
  - レーンでは `package`・`verify`・`record`・`install` を断る。
- **CI**：`lane/**` のブランチの push でも Linux CI が走る。同じブランチの新しい実行だけが古い実行を取り消す（ブランチごと）。
- **決まり**：CLAUDE.md（ブランチの節）と、スキル sketchbrep-dev の SKILL.md（「並行のレーン」の節）。

## 回し方

1. 本体が `lane new <名前>` を作り、仕事を 1 つ渡す（別のセッションで、そのフォルダを作業場所にする）。
2. レーンは、渡された仕事だけをして `lane/<名前>` に push する。記録は `docs/lanes/<名前>.md`。
3. レーンの CI が緑なら、本体が `git merge --no-ff lane/<名前>`。golden を本体で作り直す。そのあと ZIP・検証・例題・docs の番号・ロードマップ。
4. 終わったレーンは `lane remove`。

## 試した事（2026-12-01）

- `lane new frame-joints`（a8f7180 から）：worktree とブランチ `lane/frame-joints` ができ、ビルドの設定は 19 秒で通った（openNURBS は取り直していない）。
- レーンで `build`（全部）：4 分 23 秒。
- レーンで `test core --filter "Quantities.*"`：28 本パス。ログは `%TEMP%\sbr-logs-frame-joints` に分かれた。
- レーンで `package`：断った（「レーンでは使わない」）。
- 最初のコードのレーンの仕事は A1-15（通し柱などに継手を置かない）。

## 残した事

- レーンの中で docs/361・golden をコミットしても、git は止めない（決まりと、まとめ役がマージで見る事で守る）。困ったら、レーンにだけ効く pre-commit を足す。
- 調べ物のレーンは、まだ作っていない。ロードマップで「本文」で止まっている行（18）から選ぶ。

## 同時に回す数（2026-12-02 に見直し）

- オーナー：「４本で始めよう」（2026-12-02）。同時に回すレーンは 4 本まで（2026-12-01 の 3 本から増やした）。
- 機械（2026-12-02 に調べた）：12 コア・24 スレッド、メモリ 31 GB（その時の空き 5.5 GB）、ディスクの空き 165 GB。きついのはメモリ。
- なので、レーンのビルドは 3 並列にした（`sbr.py build` がレーンでは `-j 3`、本体は `-j 4` のまま）。4 本 × 3 ＝ 12 並列。
- GUI テストは本物の窓を開くので、同時に流すと揺れる（クリップボード・全部を流した時だけ落ちる物、docs/401・402）。落ちたら単独で流し直して確かめる。それで通る物は、記録に「単独では通った」と書いて CI で確かめる。

## アプリを動かす時の窓口の名前（2026-12-02、docs/412）

- アプリの AI の窓口（ローカルソケット）の名前は、既定では 1 つしかない。そのため、レーンとまとめ役が同時に例題を流すと、同じ窓口を取り合う。
- 例題やハンズオンの台本を流す時は、環境変数 `SBR_AI_BRIDGE_NAME` を自分用の名前にする（例：レーンは `sbr-lane-<名前>`、まとめ役は `sbr-coordinator-examples`）。`sbr_mcp` が起動するアプリも、同じ名前を使う。
- `sbr_mcp` は、自分と同じフォルダの SketchBRep が動いている時だけ「AI の受付が切れている」と断る（docs/412）。別のフォルダのアプリ（レーンのビルドなど）は数えない。

- 設定・復旧用の控えの置き場も分ける時は、`SBR_PROFILE_DIR` に自分のフォルダを入れる（人の `%LOCALAPPDATA%\SketchBRep` に触らない。lane blankwalk4）。

### レーンのビルドで例題を流す手順（2026-12-03、docs/lanes/smallfix3.md）

レーンの `build` では、`SketchBRep.exe`（`build/src/app`）と `sbr_mcp.exe`（`build/tools/mcp`）が**別のフォルダ**にある。
`sbr_mcp` は自分の隣の SketchBRep しか起こさないので、そのままだと「SketchBRep is not running, and it is not next to sbr_mcp to start it」で止まる。
なので、アプリは自分で起こしてから流す（ステージ・配布のフォルダでは隣にあるので、この手順は要らない）。

1. 窓口の名前を決める：`sbr-lane-<レーン名>`。
2. その名前でアプリを `--ai` で起こす（PowerShell。DLL のフォルダは `sbr.py` の `dll_paths`）：
   ```
   $env:SBR_AI_BRIDGE_NAME = 'sbr-lane-<レーン名>'
   $env:PATH = '<work>\Library\bin;<sbr-build-env>\Library\bin;' + $env:PATH
   Start-Process build\src\app\SketchBRep.exe -ArgumentList '--ai' -WorkingDirectory build\src\app
   ```
3. 同じ名前で台本を流す：`SBR_AI_BRIDGE_NAME=sbr-lane-<レーン名> python tools/handson/mcpcall.py build/tools/mcp <台本.json> --full --var ...`。
   - `PYTHONIOENCODING` は要らない（mcpcall.py が標準出力を UTF-8 にする。smallfix3）。
4. 台本の最後の「ファイル/終了」でアプリが閉じる。次の台本は 2 からやり直す（閉じた後に命令を送らない）。
   途中で止まった時も、`ui_trigger` の「ファイル/終了」だけの台本で閉じる（Stop-Process はしない）。
