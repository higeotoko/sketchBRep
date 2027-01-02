# guiloop：押しながら一覧を読むテストのループ（2026-12-22）

## 原因

`groupEditModeAndLooseFaceDelete` は `findChildren<QAction*>()` の一覧を読みながら「削除」を押していた。押すとメニューが作り直され、
一覧の後ろの項目が消える。ループは消えた項目の `text()` を読み、時々 SegFault になった。アプリの不具合ではない。

## 直した事

- 本命の 1 か所は `f885f16c`（lane/check に入っていた）。先に見つけてから 1 回だけ押す。このレーンでは変えていない。
- 同じ型の残り 7 か所を同じ形に：`test_gui`（`rightClickMenuFollowsTheSelection` の「赤」）、`test_envelope_inputs_gui`（5 か所。`press()`）、
  `test_sway1_gui`（「不適合・未評価だけ表示」）。この 7 か所で落ちた記録は無く、予防。
- 変えていない：`QApplication::topLevelWidgets()` を読みながらダイアログを閉じるループ。閉じても、窓が消えるのは `exec()` が戻った後
  （ループの後）なので、この型には当たらない。

## 確かめた事

- GUI 自動確認済み（Linux、Xvfb 1600x1000x24）：
  - 直前の 5 本と合わせた 6 本を続けて 50 回：50 回とも成功。
  - `MALLOC_PERTURB_=165`（返したメモリをすぐ別の値で埋める設定）：前のループに戻した物は 4 回とも `QAction::text()` で SegFault、
    今の物は 4 回とも成功。
  - `rightClickMenuFollowsTheSelection`、`sbr_sway1_gui_tests` と `sbr_envelope_inputs_gui_tests` の全部が成功。
- `sbr_gui_tests` の全件はローカルでは流していない（CI で見る。結果は PR に）。
- Windows 実機確認（人の操作）：していない。
