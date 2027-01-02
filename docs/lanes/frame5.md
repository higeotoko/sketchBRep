# lane frame5（ペルソナ再点検 2026-12-20：架構まわりの重い 4 件）

本線 a08116a0 から。所見は共有メモ persona2_summary.md・persona2_1_wakate.md（N1-01）・persona2_2_veteran.md（G-09）・persona2_3_koumuten.md（N3-01・N3-02）。問いはまとめ役がおすすめで決めた（docs/406 その 9 と同じ扱い）。

## 1. 直した 4 件

| 番号 | 原因 | 直し | テスト（先に書いた） |
|---|---|---|---|
| **N3-02** 壁から作り直した架構に足した下屋の小屋組が無く、床伏図・基礎伏図が X14 で切れる | 作り直し（`replace`）は前の架構の入力を先に取る。前の架構が通り芯（`grid`）で作られていると、その `grid` が壁から読んだ通り芯（`axes`）に勝ち、平面が古い通り芯の最後の線で止まっていた。下屋は計画の外になり、屋根も載らず、伏図の範囲も X14 まで。ペルソナの写しでは、壁から読んだ通り芯は X17 まであるのに、生成の平面は X14 まで | `wallFrameInputs` が、通り芯を壁から読む時に `grid: null` を足して前の通り芯を外す（merge_patch で消える）。生成側も `grid: null` を「無し」と読む。壁の通り芯は壁から、屋根（下屋）は小屋組が合わせる。範囲＝壁の全部（屋根は壁の上の物に合う） | `Frame5.AFrameMadeOnAGridTakesTheWallsLinesWhenMadeAgainFromTheWalls`（直す前は「grid range is outside the frame」で落ちる＝赤を確認、直して緑） |
| **N3-01** 「壁から架構を作る」が問い・プレビュー無しで全体を作り直す。基礎のことを状態欄で言わない。JSON が状態欄に出る | 作り直しを即適用していた | メニューの作り直しと同じ propose（青いプレビュー→「適用」「却下」）。プレビューに、①手で直した部材の数と名前（残す物と、置き換わる物）、②基礎を作り直す時の言葉、③階段の上の床の開口、④基礎の立上りの不足、⑤警告の一覧（ツールチップ）を出す。状態欄に同じ要点。`defaults_changed` は項目名だけを出し、JSON は出さない。核の結果に `hand_edited`（id・名前・種類）を足した | `Frame5.AFrameMadeAgainTellsTheHandMadePartsItKeeps`、GUI `WallFrameGui::theFrameFromWallsIsPreviewedBeforeItIsApplied`（既存の GUI テストは、クリックの後にプレビューを適用する 1 行を足した） |
| **N1-01** 1FL 500 で架構を作ると基礎天端が GL+276 になり、誰も言わない | 生成の結果の `floor_buildup.notes` に小さく出るだけで、プレビューの警告・工程 8・図面一式のチェックには出なかった | 値は**平成12年建設省告示第1347号 第一 第3項三号**「立上り部分の高さは地上部分で三十センチメートル以上」（布基礎は第4項一号が前項各号による）。国土交通省の告示本文 PDF（https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf）を **2026-12-20 に画像にして読み直して**確かめた（docs/lanes/ownerans1.md §2.1 と同じ本文。e-Gov には載っていない告示）。①架構のプレビューの警告に出す（`foundation_rise`: rise・shortfall・案）、②工程 8 に「基礎の立上りの地上部分の高さ」の行（基礎があれば規定外・無ければ要確認）、③`check_drawing_set` の model に `foundation_rise_short`（warning）。足りない時の案は「1FL を足りない分だけ上げて、基礎天端を GL+300 にして作り直す」。値は 300 mm だけで、推測した値は無い。GL が実際の地面の高さかは確かめる、と文に書いた | `Frame5.AFoundationUnder300OverGlIsToldInThePreviewTheStageAndTheDrawingCheck` |
| **G-09** 階段の上の 2 階の床に穴が無く、2 階平面図に階段が描かれない | 架構の 2 階床は全マス。`floor_openings` は手で入れる物だけだった | 架構を作る時、階段ツールで置いた階段が 2 階の床に着くなら、その階段の頭上 2000 mm が無い範囲（`stairOpening`）の平面の箱を通り芯の升目に切り上げて `floor_openings` の穴にする（`stair_openings: "off"` で止める。手で入れた穴と重なる所は手の物が勝つ＝結果の `stair_openings` が `given`。2 階の床の外にかかる時は `outside` と警告）。工程 5 に「階段の上の床の開口」の行、`check_drawing_set` に `stair_floor_closed`（warning）。範囲は升目に切り上げた概略（L 字・コの字の階段は箱ぶん広い）で、受け梁の断面・有効寸法は未照査（警告に書いた） | `Frame5.TheFloorOverAStairIsOpenedWhenTheFrameIsMadeAndToldWhenItIsNot` |

## 2. 確かめた事（このレーンのビルド、Release）

- コア：`Frame5*` 4 本が緑。関連（`WallFrame*`・`Frame*`・`FrameInputs*`・`Stair*`・`OwnerAns1*`・`GridFrame*`・`RoofFrame*`・`Permit*`・`DrawCheck*`・`FloorFound*`・`Smallfix4*`・`WallRates3*`）212 本が緑。コアの**全件は流していません**（CI の `lane/check-<sha>` が正）。
- GUI：`sbr_wallframe_gui_tests` 7 本（新しい `theFrameFromWallsIsPreviewedBeforeItIsApplied` を含む）、`sbr_gui2_gui_tests` 8 本が緑。
- 例題 E・F・G・H・I・N の写し（配った .sbr は保存せず、scratchpad に写して CLI で開いただけ）：本線 a08116a0 のビルドと、このレーンのビルドで比べた。
  - `check_drawing_set`：全部 error 0、紙の数も同じ（E 105・F 113・G 123・H 127・I 109・N 117）、warning の数も同じ（0・0・1・1・2・0）。新しい `foundation_rise_short`・`stair_floor_closed` は例題では 1 件も出ない。
  - 壁量（`check_wall_quantity`）・N 値（`column_n_values`）の結果は前後で同じ（結果の JSON の MD5 が一致）。
  - 架構を同じ入力で作り直すプレビュー（replace・preserve）の部材数・部品数・警告も前後で同じ（階段の穴は、例題の台本が先に入れた穴が勝つので `given`）。

## 3. 確かめていない事

- 人の操作での Windows 実機の確認（プレビューの見え方・文の長さ・「適用」までの流れ）。
- 2 階平面図に階段が描かれるか：2 階の床の穴は入る。図面側は既存の「床の開口（階段）」の描き方に任せていて、このレーンでは図面を描いて見ていない。
- 下屋が壁で囲まれず屋根だけがある時（壁の無い庇のような物）は、これまでどおり小屋組を作らない。範囲は壁で決まる。
- golden は触っていない。「基礎の立上りの不足」の警告が増える図は、立上りが足りない家の警告欄だけ。
