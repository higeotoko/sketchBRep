# Windows の CI を緑に戻す（winci1、2027-01-02）

もと：`lane/base521`。ブランチ `lane/winci1`。変えたのは CI と、試験・見張り・ZIP の道具だけ。アプリのコードは変えていない。

Windows の CI（`.github/workflows/ci.yml` の `windows`）は 2026-11-19 の後、1 度も成功していなかった。組み立て・試験・ZIP・インストーラーまで通し、公開のたびに人の手なしで ZIP が残る形にした。

## 結果

（3 回目の実行の後に書く：RESULT）

## 落ちていた所

動かす前に、古い記録（実行 51718952089・51713121269）を読み、全部の C++ 1,057 ファイルを手元で Windows 用に読んだ（MinGW の GCC と、CI と同じ Windows のヘッダー）。

| # | 段 | 落ちた訳 | 見つけ方 | 直し |
|---|---|---|---|---|
| 1 | ビルド | `QCOMPARE` で json を比べる画面の試験 10 本（古い記録に出ていたのは `test_gui.cpp` だけ。最初の 1 本で止まっていた）。下の「元の訳」 | 古い記録と手元の読み取り | `tests/JsonCompare.h` |
| 2 | ビルドの後ろ全部 | 11 月から 1 度も動いていない。1 段落ちると、後ろが全部見えなくなる | ci.yml を読んで | どの段も、前が落ちても続けて見る（ジョブは赤のまま） |
| 3 | 試験 `screen_commands` | 画面の入口「壁」が命令の表に無い。Windows とは関係がない | 1 回目の実行 | base521 で直っていた。取り込んだ |
| 4 | 試験 `OuterDefault.AnEndInsideThePlanIsNotCut` | 試験の書き方。消えた json を読んで落ちた（0xc0000005） | 2 回目の実行。場所は手元のメモリの検査（ASan） | 同じ書き方の 7 か所を直し、見張りを広げた |
| 5 | 試験 `gui_kanabakari` | 本物の不具合。室がまだ無い側に接する間仕切りを外壁と読み、「この壁で矩計図を描く」が出た。Linux でも落ちる | 2 回目の実行。手元で 7 回中 7 回再現 | base521 の 231152ed で直っていた。取り込んで、手元で 3 回中 3 回合格 |
| 6 | 画面の試験の記録 | 落ちても訳が 1 字も残らない。Qt Test は Windows で、出す先が画面でないとデバッガーにだけ話す | 2 回目の実行 | `QT_FORCE_STDERR_LOGGING=1` |

**1 の元の訳**：Qt Test は、比べる物を `QDebug` に書けるかをコンパイラに聞く。json は何の型にでもなるので、`QDebug` が書ける型を全部試し、Windows の `MSG` に当たる。`MSG` は名前だけで中身が無く、新しい MSVC（14.52）はそれを断る（C2139）。前の直し（`<windows.h>` を足す）が効かなかったのは、OCCT のヘッダーが `NOUSER` を決めていて、`<windows.h>` を入れても `MSG` の中身が来ないから。json の書き方を先に教え、聞かれないようにした。MSVC では `tests/QtTestJson.cmake` が、Qt Test を使う全部の試験に自動で入れる（新しい試験は何も書かなくてよい）。

**4 の書き方**：`for (const auto& r : ok("check_frame").at("results"))`。`ok` の返す json は、繰り返しが始まる前に消える。Linux と 1 回目の Windows では、跡に値が残っていて通っていた。`tools/lint/portable_cpp.py` の `json-temporary` が、この形も断る（ビルドの前の 1 分で分かる）。広げた後に取り込んだ `test_frameends1.cpp` の 1 か所も、これで見つかった。

直した 1 か所で、隠れていた事が分かった：`FrameEnds1.TheUpperColumnStandsOnTheBeamThatTakesUpTheFloorBeams` は「屋根の荷重が無い間は未評価」を見る試験だが、荷重を入れる繰り返しが何も読めず、ほかの荷重も入らないまま通っていた（`lane/check` でも合格）。正しく読むと屋根の荷重まで入り、答えが「以内」になって落ちた。試験が言うとおり、構成の入っていない屋根だけ荷重を入れない形にした。期待する答えは変えていない。12 件合格。

## 今の Windows の CI

順に：ZIP の道具の試験 → ビルド → ZIP → ZIP から取り出した CLI・MCP → ZIP の `SketchBRep.exe` → インストーラー（入れる・動かす・消す）→ 窓を使わない試験（4 並列）→ 画面の試験（1 本ずつ）。動かし方と残る場所は docs/09。

- **ZIP を先に、試験を後に**した。ZIP までなら約 2 時間で残り、試験が落ちても手元で見られる。ZIP の中の `CI_BUILD.md` に「試験の結果は実行のページ」と書いた。
- **`SketchBRep.exe` の起動**（`tools/ci/check_windows_app.py`）：ZIP を展開し、PATH を Windows だけにして例題H を開く。窓の題、`sbr_mcp` からの問い合わせ（部材の数・3D の絵）、読み込まれた DLL が ZIP か Windows の物だけか、閉じて終了コード 0 かを見る。画面の写しが `windows-app-started` に残る。
- 3D の表示には Mesa（ソフトで描く OpenGL）を試験の時だけ横に置く。CI の機械に画面の部品が無いため。**ZIP には入れない**。

## ZIP の違い

| | CI の ZIP | `tools/package_windows_local.py` を手元で流した ZIP |
|---|---|---|
| 作る道具 | 同じ（`--ci-run` を付ける） | 同じ |
| SketchUp（`.skp`）・LayOut | **読み書きできない**。SDK の DLL を入れない（公開の場所に置けない） | `--sketchup-sdk` を付ければ入る |
| 中の説明 | `00_START_HERE.md` に「この版は SketchUp（.skp）を読み書きしません」。`THIRD_PARTY_NOTICES.md` から SketchUp の行を外す | DLL を入れれば今までどおり。入れなければ CI と同じ文が入る |
| DLL・権利書きの出どころ | conda-forge の決まった版（OCCT 8.0.2・Qt 6.12.1）から毎回作る（`tools/ci/windows_runtime.py`）。足りない DLL・権利書きがあれば止まる | 前に認めた手元のフォルダ |
| 組み立ての記録 | `CI_BUILD.md`（実行のページへのリンク） | `LOCAL_BUILD.md` |
| 前の版からの残り | 無い | 手元のフォルダに残っていれば入る（古い名前の manual、`examples/stl` など） |
| サッシ・設備の一覧（`sash`・`fixtures`） | 入る | 入る |

SDK なしで作れる事は、CI そのものが確かめている。

## 決めた事と訳

1. **公開の枝（`claude/sketchbrep-modeler-spec-4wnp0b`）への push で Windows だけを回す。** 中身は `lane/check` の Linux を通った物なので、Linux は回し直さない。lane の枝・`lane/check` では Windows は回らない。`lane/check` のする事は変えていない。リポジトリが公開なので、Actions の分に料金は掛からない。日ごとの予定（schedule）は、既定の枝 `main` に ci.yml が無いので使えない。
2. **次の公開が早く来ると、前の実行は取り消される**（今までと同じ決まり）。約 2 時間より後なら、前の ZIP は残っている。
3. **版を固定**（OCCT・Qt・json・gtest）。知らない間に変わって落ちるのを防ぐ。上げる時は ci.yml の 1 行と、見張りの表（`tools/lint`）を直す。OCCT は使っていない VTK 抜きの組。
4. **ccache を Windows にも。** 落ちた時・時間切れの時も残す。2 回目は 1,297 本中 341 本が当たった（取り込みで共通のヘッダーが変わったため、残りは作り直し）。
5. **インストーラーを CI で作る**（頼まれた範囲）。止めていた `if: false` を外した。配る物を ZIP からインストーラーに替える話ではない。
6. **サッシ・設備の一覧は手元の ZIP と同じく入れた。** 同じ JSON が公開のリポジトリにもうある。人に配る時は消す、という説明もそのまま。

## 動かない試験

消した試験・印を付けて飛ばすようにした試験は**無い**。もとから飛ばす 27 件は Windows だからではない：測定用・手元のファイルが要る物 20 件（環境変数で動かす）、SketchUp の SDK が要る物 7 件（SDK は置けない。訳は試験の出す文にある）。

（3 回目の実行の後に書く：RUNS）

## 確かめた段階

（3 回目の実行の後に書く：STAGES）

## 残り

- **CLAUDE.md の 2 か所が古い**（まとめ役へ）：「インストーラーは今は作らない（CI でも `if: false`）」と「作業ブランチへの通常 push では Linux CI が起動する」。今は、作業ブランチの push では Windows だけが回る。
- 公開の時、PR #1 の方で Linux の CI がもう 1 つ起きて、毎回すぐ止められている（53134632020 など）。起きないようにするのは 1 行だが、Linux の CI のする事を変えるので、していない。
- 起動の画面で、右の「申請図の工程」の選んだ行が、白っぽい地に白い字で読みにくい。直していない。
- CI で使う SDK 無しの版では、SketchUp の読み書きは 1 度も確かめられない。手元の版で見る。
