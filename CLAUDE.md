# SketchBRep — Claude Code への指示（リポジトリ常設）

Qt 6 + Open CASCADE（OCCT）の B-rep モデラー。SketchUp のような直接操作、正確な B-rep（Rhino 的な形状）、建築機能（通り芯・レベル・部材・木造架構・基礎・図面）。

## 最初に読む

1. 一番新しい引継書：`docs/70_handover_cloud_to_local_2026-11-05.md`（ローカル開発への移行）と `docs/69_handover_codex_to_claude_2026-11-05.md`（直近の実装・手順・SumiCAD MCP）。
2. `git status` と `git log --oneline -15`。完了済みの実装を作り直さない。引継ぎのためだけに再ビルド・全テストをしない。
3. 機能の記録は `docs/NN_*.md`（番号順）。AI のコマンド一覧は docs/06。構造種別の手引きの設計は docs/52。
4. 建築の機能（壁・開口・床・柱・梁・通り芯・レベル・屋根・階段・室）を足す・直す時は、先に `docs/90_bim_operation_framework.md`（BIM としての操作感の枠：約束 B-01〜B-09、足りないもの G-01〜、通しの受け入れ BIM-AC）に照らす。記録の docs に「どの約束を満たすか」を書き、同文書 §3 の表を直す。

## 守ること

- ブランチ `claude/sketchbrep-modeler-spec-4wnp0b`（作業ブランチ）で作業。通常のコミットと push はしてよい（依頼済み）。**main へのマージ、amend、rebase、force-push はしない。** draft PR higeotoko/sketchBRep#1 を勝手にマージしない。
- 並行のレーン（docs/374、2026-12-01 オーナー了承）：`sketchBRep-lanes/<名前>` の worktree と `lane/<名前>` のブランチ。レーンはそのブランチにだけコミット・push する。**作業ブランチへのマージ（merge コミット。rebase しない）は、本体のチェックアウトのまとめ役だけ**がする。レーンでは docs/361（ロードマップ）と tests/data/golden_sheets.json をコミットしない。ZIP・検証・記録・例題（アプリ）も本体だけ。
- 認証値（SumiCAD MCP の Authorization など）、オーナーの非公開 DXF、Jw_cad 付属サンプル（.jww）、**SketchUp SDK**（Trimble の書面許可まで）を Git・配布物・文書に入れない。MCP で取った SumiCAD のプロジェクト情報も Git に入れない（読んだ範囲と採用した考え方だけ docs に書く）。
- 有料 AI API を前提にしない。B-rep が正規データ。GUI も AI も同じ Modeler・Undo の経路を使う。
- 普通のモデリングを構造ルールで止めない。形が合っていることを、耐力・構造の合格に読み替えない。情報が足りない時は「未評価」（合格にしない）。RC の配筋設計は対象外。
- 壁量などの係数表は、いつ時点の基準かの但し書きを結果に必ず出す（docs/52 §7.3）。

## 報告のしかた

- オーナーへは日本語で、専門用語はかみくだく。何をしたか・何を決めたかを必ず書く。口調はオーナーの好み（知的なギャル口調）に合わせる。
- 確認は 3 段階で分けて書く：**計算テスト済み / GUI 自動確認済み / Windows 実機確認（人の操作）**。やっていないことを確認済みと書かない。
- 変更ごとに：コードのコミット → Windows ZIP（`tools/package_windows_local.py`、docs/63）→ 検証 → 配布記録の文書コミット → push → **ZIP の場所（リンク）をオーナーに渡す**。既存の ZIP を上書きしない（ファイル名にコミット番号）。
- 配る物はポータブル ZIP。インストーラーは Windows の CI が作って、入れる・動かす・消すまで試す（配る物を替える話ではない）。

## ビルドとテスト（このPC：Windows）

- MSVC 19.44 / OCCT 8.0.1 / Qt 6.12 / 3DM 有効。vcvars64 を呼んで、DLL の PATH を通してから CMake。手順と補助スクリプトの場所は docs/69「ローカルで再開する手順」。
- GUI テストは Windows の実表示で。Qt Test の `-o` は `path,junitxml` を 1 つの引数に。成功は終了コードと XML/JSON で判断する。
- Linux（CI と同じ）：`cmake -S . -B build -G Ninja && ninja -C build`、GUI テストは `Xvfb :99` と `DISPLAY=:99`（offscreen では止まる）。
- OCCT 7 と 8 の API 差（`DynamicType` なし → `typeid`）、MSVC のマクロ（`near` など）に注意。OCCT の Boolean で共有形状を変えないよう、読取の検査は `SetNonDestructive(true)`、表示用 Compound には `BRepBuilderAPI_Copy` のコピーを入れる。

## CI

- GitHub Actions（`.github/workflows/ci.yml`）。docs だけの変更では走らない。
- PR #1 の試しマージが `5d2a4e1` で固まっていて `pull_request` の CI は起動しない（docs/71）。Linux の CI は `lane/check` で 1 回だけ流す。**作業ブランチへの push（公開）では Windows の CI だけ**が起動し、全試験・ポータブル ZIP・インストーラーまで約 3〜4 時間（docs/09、docs/lanes/winci1.md）。結果は `gh run list` / `gh run view`、PR のページにもコミットのチェックとして出る。
- 同じブランチの新しい実行は古い実行を取り消す（concurrency）。CI の途中で別の push をすると前の結果は出ない。
- `fa9e9a2` で Linux・Windows とも全件成功（docs/71）。CI の結果を見ていない変更を「CI 済み」と書かない。
- オーナーの PC は表示倍率 175%。画素に敏感な GUI テストはローカルでは落ちることがある（docs/71 §4）。GUI 全件は CI を正とする。
