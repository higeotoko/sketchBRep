# 401 レーン vent2・energy2・struct2 のマージ

日付：2026-12-02　オーナー：「マージして」（2026-12-02）

3 本のレーンを作業ブランチへ `git merge --no-ff` で取り込んだ。

| レーン | マージ | レーンの記録 | 中身 |
|---|---|---|---|
| `lane/vent2`（30c2736 まで） | ef0a4b6 | docs/lanes/vent2.md | A2-1 の残り：令20条の3 第1項二号・三号の対象外の自動判定、換気扇・給気口の高さの照合。A2-3 の残り：告示273号 第1〜第3 の扱いと、令129条の2の5 第2項の行 |
| `lane/energy2`（1b9f429 まで） | 52847e5 | docs/lanes/energy2.md | A3-3 の残り：ひさし・軒等を形から照らす（窓ごとの D・H）。A3-5：室の種類（浴室・台所・洗面所・非居室） |
| `lane/struct2`（08583bc まで） | ad1eb01 | docs/lanes/struct2.md | A1-3：柱頭・柱脚の表一・表二の道。A1-9：側端図に床面積の根拠。A7-2：基礎伏図に換気孔の印 |

- ぶつかったのは `tests/CMakeLists.txt` の 1 行だけ。コアのテストの一覧で、vent2 の `test_ventilation_vent2.cpp` と energy2 の `test_energy_shading_rooms.cpp` の両方を残した。
- 中身の細かい所・読んだ本文・未確認の事は、それぞれのレーンの記録のとおり（この docs/401 が番号）。
- ロードマップ docs/361 の A1-3・A1-9・A2-1・A2-3・A3-3・A3-5・A7-2 と、作業順序の 9 を直した。

## まとめ役で確かめた事

### 計算テスト済み

- マージ後の本体でビルドが通った（3 本のレーンの GUI テストの実行ファイルも）。
- コア全件 1003 本（パス 995、スキップ 8）。golden は energy2 で取り直した物のまま通った。

### GUI 自動確認済み

- GUI 全部（`sbr_gui_tests`）：パス 271、失敗 8。
  - 6 本は、手元の 175% 表示でだけ落ちる前からの物（topEdgesCopiedDownDivideTheSides、offsetToolOnSolidFace、selectionDotsKeepTheMaterialColour、selectionOutlineOnOnePlacementOnly、paintedFaceFollowsItsMaterial、movedObjectsPickWhereTheyAre）。
  - 2 本（chatGptConnectionDialogControlsBridge、helpWindowAndCrashLog）は、クリップボードに写した字が読めない事で落ちた。この時、Windows のクリップボードそのものが手元で使えなかった（PowerShell の Set-Clipboard も失敗）。マージした変更はクリップボードに触れていない。CI で確かめる。
- レーンの GUI テストの実行ファイル（`sbr_energy_shading_rooms_gui_tests`・`sbr_ventilation_vent2_gui_tests`・`sbr_ventilation_basis_gui_tests`）と、前からの `sbr_stl_gui_tests`・`sbr_geometry_exchange_gui_tests`：全部パス。

### 配布 ZIP と例題

- 配布 ZIP：SketchBRep-windows-x64-ad1eb01-local.zip。verify は ok。記録は docs/validation/2026-12-02-portable-ad1eb01.json・-mat.json。
- この ZIP で例題 E・F を、前の ZIP の結果と比べた。
  - 例題F：高度地区・受付の照合・図面一式・図面の点検が全く同じ（77 枚、全部 A3、点検 0）。
  - 例題E：図面一式が 70 枚から 71 枚になった。
    - 柱頭柱脚金物算定表が 2 枚から 3 枚になった（A-25〜A-27）。レーン struct2 で「表の道」の列を足したため。後ろの図面は番号が 1 つずつずれただけ。
    - 全部 A3、点検 0。
- **直し（2026-12-02、docs/403 の時）**：上の比べでは段階の行を見ていなかった。例題の台本が `permit_checks` を呼ばないため。前の版に「段階の行は変わらない」と書いたのは誤り。後から 69315b8 と ad1eb01 の ZIP で、段階 1〜12 の行を例題 E・F の両方で比べ直した。違いは次のとおりで、どれもレーンで足した物。
  - 段階3「機械換気設備の構造（令第129条の2の5第2項）」の行が増えた（参考）。
  - 段階3「機械換気の方式」「火を使用する設備器具」は、注記の字だけ変わった（状態は同じ）。
  - 段階7「柱頭・柱脚の接合（N値計算）」は、表の道の字が増えた（状態は同じ）。
- 例題の台本の出力は UTF-8 で書くこと（`PYTHONUTF8=1`）。cp932 のままだと、途中の BOM の字で台本が止まる（今回 1 回踏んだ。止まったアプリは「ファイル／終了」で閉じた）。

## Windows 実機

- まだ。次の操作を手で確かめてほしい。
  - 台所の室のプロパティで「火を使用する室」を選び、こんろの発熱量と窓の換気の面積を入れて、段階3 の行が「対象外」になるか。
  - 庇の下の窓の性能のダイアログに「ひさし・軒等で満たす」が出るか。
  - 表の窓の「柱頭柱脚金物」のタブの「表の道」の列。

## Linux CI

- run 46757937581（0b5e31f。3 本のレーンを入れた後）：1019 本全部パス。手元でクリップボードのせいで落ちた 2 本も、ここでは通った。
