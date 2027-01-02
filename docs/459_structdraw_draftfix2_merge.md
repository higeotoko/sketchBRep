# 459 構造の図（structdraw）と製図の中・低（draftfix2）の取り込み（2026-12-17）

製図レビュー 2（構造の図、高 11・中 7・低 3）の高と、製図レビュー 1（配置・平面・立面・求積・表）の中・低を本線に入れた記録。中身は `docs/lanes/structdraw.md`・`docs/lanes/draftfix2.md`。レビューの本文は共有ノートの `draftreview.md`・`draftreview2.md`。

## 1. 取り込み

| 順 | レーン | 先端 | 本線の合流 |
|---|---|---|---|
| 1 | lane/structdraw | b556b6b6 | c20c268b |
| 2 | lane/draftfix2 | 22bd254f → 52af9cbe（structdraw を merge 済み） | c20c268b → bc6bf000 |
| 3 | （まとめ役） | b9c0de36 | 例題 F・G・N の台本：床下地合板の等級から厚さ t28 を外す（1 階 12・2 階 28 の両方に掛かる行） |
| 4 | （まとめ役） | 本記録の commit | 図面一式の縮尺の窓：配置図の既定の説明を 1:200 → 「1:100、入らなければ縮める」に（draftfix2 の変更に画面の文が追いついていなかった）。`HfinishGui::sheetScalesFromTheFileMenu` の期待値も同じ |

CI（Linux）：structdraw b556b6b6 成功。draftfix2 52af9cbe は golden と `HfinishGui::sheetScalesFromTheFileMenu`（上の 4 で直した）。

途中の確かめで出て、レーンに戻して直した物：
- `GuiPhase1::timberQuantitiesAndFramingExport`（合板の符号 P02 を伏図に探していた。合板は注記と部材符号表で読む決まりに合わせた、structdraw b556b6b6）。
- `GuiPhase1::schedulesAreReadFromTheModelAndTheirMarksShowOnThePlan`（仕上げ表の列が増えた。列を名前で読む、draftfix2 3cda2afd）。
- 例題 E の 1FL 平面図で図の題と凡例が重なる（字の高さ 2.5 mm と凡例の行の追加が重なった。凡例が伸びたら図と題を上へ逃がす、draftfix2 5e0a0daf）。

## 2. オーナーの決定（任された物は慣習で決めた）

- structdraw：継手の印・受け梁の太線・◎ の位置・外壁軒先の断面は今のまま。**床伏図の合板は割付を描かず仕様の注記だけ**（くぎと間隔の入力 `set_structural_specs.floor_nailing` を新しく足した）。
- draftfix2：**配置図は紙に入るいちばん大きい縮尺**（docs/406 の「初めは 1:200」を置き換え）。**立面図の開口の高さは階ごとの代表の窓高・内法高だけ**。**表の空きは「―」（該当なし）と「未入力」を書き分け**。図番 A-01-1・A-01-2 のまま。表紙に縮小図は入れない。

## 3. 確かめ（bc6bf000）

- ビルド ok。golden を作り直して PASS。コア **1744 PASS**（16 SKIP）。
- GUI：GuiPhase1 は画面の環境の 6 件だけ失敗（docs/455 §3）。クリップボードの 2 件は今回は通った。`sbr_hfinish_gui_tests` は直したあと 3 件とも通る。
- ポータブル版の照合：pads ok、mat ok。

## 4. 例題（8c73c80 → bc6bf000）

| 例題 | 紙 | 図面の点検 |
|---|---|---|
| E | 96 → 94 | 0 → 0 |
| F・FB | 104 → 102 | 0 → 0 |
| G・GB | 117 → 114 | 0 → 0 |
| H | 118 → 116 | 0 → 0 |

紙が減ったのは図面リストの 2 段組（G 4 → 2 枚）、基礎・土台伏図と 1 階床伏図の枚数（構造の図の線の整理）など。

## 5. 次（このあと入る物・残り）

- structdraw の続き：レビュー 2 の中・低と、公開の作成例に合わせた記号（合板は平行線、ホールダウンのアンカーは △（M16）・○（M12）、塗りつぶしをやめる、柱の □・×・二重 □、発泡系の断熱材は格子）。根拠は共有ノートの `research_drawing_examples.md`。
- gui3（開口を画面で直接つかむ・属性パネル・壁量の入力をモデルから埋める）と bugfix1（今週の取り込みのコードレビューの 6 件・実機確認の架構チェックの落ちる所など）。
- 調べ物の結果（共有ノート）：新 2 号の申請図書（伏図・軸組図は仕様規定なら提出に要らず保存用。設備図が無い）、壁量・柱の値（違う物 4・無い物 11）、他の木造 CAD との比較。
