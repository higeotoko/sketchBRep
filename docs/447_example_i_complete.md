# 447 例題I（庄原 刈屋口 A タイプ）でも申請図一式がそろった

2026-12-09。まとめ役。

## 結論

例題I（庄原市「刈屋口公営住宅改築工事（2工区）」A タイプ ⑦区画、木造平屋 43.68 m²・小口径鋼管杭・2 道路）でも、申請で困る差は 0 件になった（共有ノート example-i-compare2.md、記録 docs/lanes/exi2.md）。例題H（docs/444）に続く 2 件目。

- 1 回目の比べ（docs/445）：申請で困る 4 件・誤り 5 件・抜け 9 件 → ifix・frameinputs・porch2（docs/446）で直した。
- 2 回目：申請で困る 0 件。紙 96 枚、図面の点検 17 件（字の干渉、F6 へ）。
- 建築面積 45.57 → 49.28 m²（原図の寸法の掛け直しと同じ）。土台天端 530（原図どおり）。

## 取り込んだ物

- **lane/exi2**（CI 48243714117 成功）：例題I の台本 `tools/examples/example_i.py`・`example_i_calls.json`（197 手）に、porch2 §4・frameinputs §3 の手を入れた。書き出しは台本と一致。

## 配布ファイル

- `files-pasted-by-the-user-codex/outputs/example-shobara-2026-12-09/例題I_庄原_刈屋口Aタイプ.sbr`（91b9bfd の配布の写しで台本から作った。紙 96 枚、点検 17 件）。
- 原本の PDF は repo にも配布にも入れていない（DotHandoff の物）。

## 次

- 登り梁を機能として組み込む（docs/406 その 22）：レーン nobori1 から。
- 防火地域は 3 階建てと一緒に（その 21 の 3）。
- オーナーの実機の確かめ（docs/417 C）。

## Linux CI

- run 48324570822 success a5f87c6。
