# 430 レーン sillwall・modeler-c（第 1・2 段）・smallfix4 のマージ、例題E の外壁を土台まで

日付：2026-12-05　任せ方：docs/406 その 5

## マージした物

| レーン | マージ | 中身 |
|---|---|---|
| `lane/sillwall`（3a2a8f5 まで） | 918e0c1 | 1 階の外壁の外側の層（面材・胴縁・仕上げ）を、土台の外側を通して基礎天端まで下ろし、水切りを付ける（`fit_walls_to_sill`・`release_walls_from_sill`・`wall_sill_fits`、建築 › 木造 の「外壁を土台まで下ろす（水切り）」）。下りていない外壁は `check_drawing_set` の `model` に `wall_above_sill`。docs/406 その 6 の 4。詳しくは docs/lanes/sillwall.md |
| `lane/modeler-c`（0b7b1ec まで、第 1・2 段） | 9adc5dd | 壁の角（C2-2）と壁の編集の残り（C2-1：開口のある壁の厚さ、壁でなくなった時の知らせ G-10、壁に掛かる梁、動かす途中の先読み）。詳しくは docs/lanes/modeler-c.md |
| `lane/smallfix4`（1ded9f0 まで） | b57022f | 申請図に効く小さい直しのまとめ（住宅用防災機器の免除の欄、表「外壁・軒裏・開口部の延焼確認」ほか）と、実行ファイルの GPU の印（NvOptimusEnablement・AmdPowerXpressRequestHighPerformance）。詳しくは docs/lanes/smallfix4.md |

- ぶつかりは無かった。
- modeler-c の第 3 段（C1-1 の残り、屋根を上の階の形で切る）は、この確かめの後に届いたので次の回に入れる。屋根ツールの既定オンはオーナーが決めた（docs/406 その 8）。
- 外壁の角を留めにする標準（`create_wall` の既定）は、sillwall の記録どおり次のレーンに分けた（今あるテスト約 20 本の書き直しが要る）。

## まとめ役で確かめた事

- ビルドが通った。golden はそのまま通った。コア全件：パス 1279、スキップ 8。
- GUI 全部：パス 275、失敗 8。6 本は手元の 175% 表示でだけ落ちる前からの物。残り 2 本（`chatGptConnectionDialogControlsBridge`・`helpWindowAndCrashLog`）はクリップボードを使うテストで、この時この PC のクリップボードが使えなかった（PowerShell で書いて読んでも空）。コードの誤りではない。
- 別の実行ファイルの GUI テスト 38 本：`sbr_region2_gui_tests` が 1 回目に落ち、流し直して通った（重い時間の揺れ）。ほかは全部パス。
- 配布 ZIP：SketchBRep-windows-x64-b57022f-local.zip。verify：pads・mat とも ok。記録は docs/validation/2026-12-05-portable-b57022f.json と -mat.json。
- 例題 F・G（docs/429 と比べて）：段階の行の状態・図面の点検 0（`model` も 0）・「見る事」4 行・枚数（84・91）が同じ。変わったのは smallfix4 の予告どおりの 2 か所：段階3 の住宅用防災機器の文（免除の入れ方と横浜市火災予防条例 第35条の5 の案内）、段階10 の文と表の名前（「外壁開口部の延焼確認」→「外壁・軒裏・開口部の延焼確認」）。
- 例題E：
  - マージしたまま流すと、上の 2 か所に加えて、図面の点検の `model` に `wall_above_sill` が 1 件（外壁 4 枚が土台まで下りていない。sillwall の記録の予告どおり）。
  - まとめ役が MCP で配布の例題E を開き、`fit_walls_to_sill`（引数なし）を当てて保存した（前の物は `…_裾前.sbr`）。1 階の外壁 4 枚が `fitted`（180 mm 下ろした）、2 階の 4 枚は `no_sill`（下に土台が無い。正しい）。
  - その命令の返事に `walls_edited_directly`（G-10）は出なかった。裾を付けた壁を「壁でなくなった」と間違えて言わない。
  - 当てた後：図面の点検 0（`model` も 0）、段階の行の状態・「見る事」4 行・枚数（77）が同じ。

## Linux CI

- run 47480531648（4fa8d10）：成功。
