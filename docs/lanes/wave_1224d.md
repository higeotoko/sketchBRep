# 依頼文（2026-12-24 夜）

SketchBRep は日本の木造住宅の BIM アプリ（C++17・Qt・OpenCASCADE。Windows の MSVC が本番、CI は Linux の GCC と Windows）。目標は「申請図一式が審査で止まる所 0・食い違い 0」と、直感で操作できる画面。

## 共通の決まり

- `CLAUDE.md` と `.claude/skills/sketchbrep-dev` を先に読む。`git fetch origin lane/base479` し、`origin/lane/base479` から自分の枝 `lane/<名>` を切る。
- 法令の値は一次資料（e-Gov の本文など）だけから。読めない時は値を作らず「未確認」と書く。足りない入力を合格に見せない。
- 直しは、例題だけでなくどの家でも成り立つ形で。画面・図・MCP の答えを同じにする。
- `tests/data/golden_sheets.json`・`examples/*.sbr`・`__pycache__` は commit しない（golden が変わる紙の名前は記録に書く）。
- MSVC でも組める C++17 で：変数名 near・far・small・min・max・interface、マクロの引数の中の生文字列、足りない include、`std::erase_if` などの C++20 に注意。
- amend・rebase・force-push・PR 作成はしない。区切りごとに push（CI が自動で走る。待たなくてよい）。
- 記録は `docs/lanes/<名>.md` に日本語で。確かめた段階（計算テスト済み・GUI 自動確認済み・未確認）を分ける。
- 人の好みで決まる事だけ残し、ほかは推奨で決めて理由を書く。範囲の外は直さず記録に。

## uxwalk1：画面だけで 1 軒作る通し

設計事務所の人が初めて使うつもりで、画面の操作だけ（offscreen か xvfb、`ui_*` の命令・画面のテスト。モデルを直接作る命令は使わない）で、2 階建ての小さい家を、敷地 → 通り芯 → 間取り → 建具 → 階段 → 屋根 → 架構 → 耐力壁 → 基礎 → 設備 → 申請の工程 → 図面一式まで作る。区切りごとに画面を撮って絵で見る。`uxreview1`・`uxreview2`・`mcpwalk1`・`guidefix1` の記録を先に読み、同じ指摘を繰り返さない。
見る事：次に何をすればよいか分かるか、押す場所が見つかるか、クリックとドラッグが思った通りか、断られた時に直し方が書いてあるか、入れた値が図に出るか、取り消しが 1 回で戻るか、字が切れていないか。
好みに当たらない不具合は直して画面のテストを書く。並べ方を大きく変える案は書くだけ。最後に、同じ家を自分で作れる短い手順書 `docs/handson_first_house.md` を、撮った画面つきで。

## winlint1：出す前に、落ちる書き方を見つける道具

Linux で通って MSVC で落ちる書き方と、MSVC で通って Linux の C++17 で落ちる書き方を、ビルドせずに 1 分以内に見つける `tools/lint/portable_cpp.py`。
見つける物：1) `windows.h` が届くファイルでの near・far・small・min・max・interface などの名前。2) `EXPECT_*`・`QVERIFY` などの引数の中の、`"` を含む生文字列。3) C++20 の標準ライブラリ（nlohmann::json と Qt の同名の関数は誤検知しない）。4) 使う型の include が直接無い物（OCCT、`<algorithm>`、nlohmann）、`Modeler.h` から nlohmann が見える並び。5) 履歴で「MSVC」「Windows のビルド」「C++17」を直した commit から拾える型（`Result` と `nullopt` の三項など）。
履歴の直しの前のコードで見つかる率と、今のコード全部で誤検知がほぼ無い事を確かめる。本物は直す。CI のいちばん先に別の短い job で入れる。変えたファイルだけを `-fsyntax-only` で見る Linux 用の小さいスクリプトも。使い方を skill に書く。

## excheck1：例題 8 軒の自動点検を CI に

`examples/example_{e,f,g,h,i,j,k,n}.sbr` の写しを `sbr_cli --mcp` で開き、`check_drawing_set`（提出用）・`permit_checks`・壁量・N 値の答えを読む。`error` の数と種類・警告の数・紙の枚数を `tests/data/examples_expected.json` と比べ、`error` が増えたら落とす。警告と枚数の変化は差を見せるだけ。開いて保存して開き直しても同じ事。台本（`tools/examples/example_*_calls.json`）から組み直す確かめも、画面の要る命令を飛ばして流せるなら入れ、断られた命令は必ず落とす。
8 軒を並べて流し、CI の増える時間は 5 分以内。一覧を作り直す命令を 1 つ用意（自動では書き換えない）。8 軒の答えを横に並べて読み、桁違い・数え違いを記録に。I の error 1（付近見取図の位置）は正しい。

## perf6：速さ

`perf4`・`perf5` の記録と `fuzz1` の「残り」を読み、続きを直す。まず測る：例題 E・G・H・N と、壁や部材を増やした大きい家で、開く・壁を 1 枚動かす・建具を動かす・架構の作り直し・`check_drawing_set`・図面一式・保存・画面の描き直しを、段ごとに（測る道具は repo に残す）。
大きい順に直す。人が待つ操作（動かす・つまむ）を、まとめ出しより先に。`freeze_permit_set` が大きいモデルで非常に遅い件も。
答えが変わらない事が条件：例題 8 軒の図面一式と点検を前後で字と線まで比べて違い 0。覚えておく仕組みには、古い答えが残らないテスト（変えた直後・取り消し・開き直し）。前後の時間の表を記録に。
