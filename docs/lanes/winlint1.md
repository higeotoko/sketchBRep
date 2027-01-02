# レーン winlint1：出す前に、落ちる書き方を見つける道具（2026-12-24）

ブランチ `lane/winlint1`（`origin/lane/base479` の 5d75be2c から。途中で f4eeb94c を merge）。
建築の機能・画面・図には触っていない（docs/90 の約束の表は変えない）。

## 0. まとめ

- **`tools/lint/portable_cpp.py`**：Windows（MSVC・OCCT 8）と Linux（GCC・OCCT 7.6）の片方だけで落ちる書き方を、
  ビルドせずに見つける。全部（987 ファイル・約 39 万行）で**約 12 秒**。Python だけで動く。
- 履歴でビルドや起動が壊れた **21 件の直しの、直す前のコードで 21 件とも見つかる**（1 件は「注」として。§3）。
- 今のコード全部で **0 件**。直す前に出た 32 件は、本当にビルドの落ちる物 1・足りない include 30・マクロの名前 1 で、全部直した（§4）。
- CI のいちばん先に `lint` の job を入れた。落ちたらビルドは始まらない。
- `tools/lint/syntax_changed.py`：変えたファイルだけを GCC の `-fsyntax-only` で読む（Linux 用）。
- 使い方は skill（`sketchbrep-dev` の「出す前の点検」）。

## 1. 見つける物

| 規則 | 何を | 決め方 |
|---|---|---|
| `win-macro` | `near`・`far`・`small`・`hyper`・`interface` という名前 | `windows.h` が**届くファイルだけ**。OCCT 8 のどのヘッダーから届くかは実物から作った表で見る（例：`AIS_InteractiveContext.hxx`）。ヘッダーは、それを include するファイルの側も見る |
| 〃 | `min(`・`max(` | CMake の `NOMINMAX` が消えた時だけ（今は付いているので害が無い） |
| `raw-in-macro` | `EXPECT_*`・`QVERIFY` など、引数を文字に直すマクロの中の生文字列 | §2 |
| `macro-in-expression` | `told = true, EXPECT_EQ(…)` | マクロは文なので、式の途中に置けない（両方で落ちる） |
| `cpp20-lib`・`cpp20-lang` | C++20 以後の標準ライブラリ・書き方、GNU だけの書き方 | `contains()` は、その名前の宣言が全部 `std::` の入れ物の時だけ（nlohmann・Qt・自前の同名と間違えない） |
| `missing-include` | OCCT の型 | そのヘッダーが **7.6 と 8 の両方で**届くか。届くなら直接書いていなくても言わない |
| 〃 | nlohmann、`<algorithm>` など標準ヘッダー 30 種ほど | 自分のファイルか自分のヘッダーが頼んでいるか。Qt・OCCT・gtest 経由は「たまたま」と見る |
| `json-reach` | `Modeler.h` から nlohmann が見える並び、nlohmann を読むのにリンクしていない CMake の target | include と `target_link_libraries` をたどる |
| `result-ternary` | `c ? f() : std::nullopt` で `f()` が `Result<T>` かポインタ | 関数の宣言を全部読んで戻り値を見る |
| `json-brace` | `json a = {x}`（中身が json 1 つ） | GCC は配列、MSVC は x そのもの |
| `json-temporary` | `for (… : j.value("k", …).items())` | 一時の json が先に消える（ビルドは通り、動かすと落ちる。履歴に 3 回あるので入れた） |
| `long-literal`・`occt8-api`・`posix-only` | 16380 バイトを超える文字列、例外の `DynamicType()`、`unistd.h` など | `#ifdef _WIN32` の内と外を見分ける |

間違いだと分かった行は、終わりに `// portable-ok: 理由`。

## 2. 依頼と変えた所：生文字列は 2 段に

依頼は「`"` を含む生文字列」全部。そのまま入れると今のコードで 93 か所出るが、その大半は Windows のビルドを通ってきた行だった
（`90c0c7d7` は `test_robust1.cpp` の 1 行だけを直していて、同じファイルの、マクロの中の生文字列 10 行はそのまま残っている）。

違いは中身で、本当に落ちた行には `\"` があり、`"` の数が奇数だった。そこで：

- **落とす**：中に `\` があるか、`"` の数が奇数。
- **注（落とさない）**：ほかの、`"` を含む生文字列。`--changed` では新しく書いた行だけ、全部見る時は `--notes`。

MSVC の実物で試した線引きではなく、履歴と残っている行からの推定。`dd97e188` の `test_mcpwalk1.cpp` の行は、この線引きでは「注」になる
（取り込みの 33 秒後の commit なので、ビルドで落ちたのではなく決まりに合わせた直しと見た）。
落とす側に広げたい時は、`raw_in_macro` の `note=True` を消せばよい。その時は 93 か所の直しが先に要る。

同じ理由で `{"commands", {step(…)}}`（一覧の中の、中身 1 つの波かっこ）も言わない。28 か所が最初の Windows ビルドから通っている。

## 3. 確かめ

### 3-1. 履歴（`tools/lint/check_history.py`、約 1 分）

直しの commit ごとに、直す前で見つかり、直した後に減る事を見る。**21 件中 21 件**。
9a727381・6ea2af2a・72aa32e9・3f3719f5・1a11d810・dec86993・d3be34e9・7a49eb77・7d34a7b1・ab04cc4e・abc7d950・2079a16b・96cc225e・
2ec79edd・d530ceb3・90c0c7d7・dd97e188（注）・906b3e26・7cac34ad・0c6e13d0・f4eeb94c。

規則はこの履歴を見ながら作ったので、これだけでは甘い点になる。そこで 3-2。

### 3-2. 抜き打ち（くじで壊して、本物のコンパイラと比べる）

「Linux の GCC＋OCCT 7.6」と「Windows 向けの GCC（mingw）＋ conda-forge の Windows 用 OCCT 8.0.2・Qt 6.12 のヘッダー」の
どちらかが断るかを正解とした。

| くじ | 断られた物のうち、道具が見つけた | 断られない物への指摘 |
|---|---|---|
| OCCT の include を 1 行消す（40 件） | 17 / 17 | 0 / 23 |
| 〃 別のくじ（40 件） | 17 / 17 | 0 / 23（1 回目と重なるくじは 7 件。数が同じなのは偶然） |
| nlohmann の include を消す（12 件） | 7 / 7 | 0 / 5 |
| `near` という変数を足す（16 件） | 4 / 4 | 0 / 12 |

- 初めの回で `BRepBndLib::` のような、下線の無い OCCT の名前を取り逃していたのを見つけて直した（上の数は直した後）。
- 標準ヘッダー（`<algorithm>` など）を消した場合は、道具は言うが 2 つのコンパイラとも通る事が多い。GCC の標準ライブラリでは
  たまたま届くため。MSVC の標準ライブラリで届くかは確かめられていないので、依頼のとおり「直接書く」決まりとして落とす。

### 3-3. 今のコード

- 道具：0 件。
- 上の「Windows 向けの GCC」で全部の .cpp（コア 218・道具 5・テスト 401・画面 102）を読んだ：断られたのは `test_codereview3.cpp` の 1 本だけ（§4 で直した）。
  道具の答えと合っている。
- 直した .cpp・.h と、直したヘッダーを使うファイルを Linux の GCC で読んだ：全部通る。

## 4. 直した物

- `tests/test_codereview3.cpp:237`：`told = true, EXPECT_EQ(…)`。**土台 5d75be2c は、このためテストが Linux でも Windows でも組めなかった**。
  同じ直しが `lane/base479` にも入った（f4eeb94c）ので merge した。
- 標準ヘッダーを直接書いていない所 30 か所（29 ファイル）に include を足した。
- `Freeform.h`・`Freeform.cpp` の引数 `near` → `startsBy`。

どれも動きは変えない。

## 5. CI

- `lint`（道具のテスト → 全部の点検）を先頭に置き、`linux` と `windows` はその後（`needs: lint`）。何も入れないので短い。
  1 回目（run 51604443291、8f43add6）で `lint` は成功、21 秒。`linux` は書いた時点で実行中（結果は未確認）。
- 文書だけの push で CI が走らないのは今までどおり。

## 6. 確かめの段階

- **計算テスト済み**：道具のテスト 12 本、履歴 21 件、抜き打ち、全ファイルの構文の読み（ビルドとリンクはしていない）。
- **していない**：コアと画面のテストの実行（include と名前だけの変更なので、CI に任せる）。MSVC の実物での確かめ。
- **Windows 実機確認（人の操作）**：無し。

## 7. 残り・範囲の外

- 文字を読む道具なので、型の間違い（引数の数や型、消えた関数）は見ない。それは `syntax_changed.py` かビルド。
- `syntax_changed.py` は Windows を見ない。3-2 の「Windows 用のヘッダーで読む」やり方は、Linux の上で OCCT 8 との差まで見つかる。
  ヘッダーの取り寄せ（conda-forge から約 120 MB）が要るので今回は repo に入れていない。CI に足す価値はあると思う。
- OCCT・Qt の版を上げたら `make_occt_graph.py` で表を作り直す。`OCCT 7.6 / 8` のほかの版（Windows の手元の 8.0.1 など）との差は見ていない。
- 注の 93 か所は、範囲を広げないため直していない。
- `-Wmissing-field-initializers` の警告が `CurveJunctions.cpp`・`SelectedFace.cpp` などに残っている（落ちはしない）。
