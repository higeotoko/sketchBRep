# 例題のファイル

**家を 1 棟、初めから作る手順は [手引き](../docs/guide/README.md) にあります。** ここのファイルは、出来上がりを見るための物です。

テストと見直しに使う家。E・F・G・H・J・K・N の建築主・設計者・地番は架空。I は実在の公営住宅。

| ファイル | 家 | 元 |
|---|---|---|
| `example_e.sbr` | 横浜の木造 2 階建て | 配布の例題 E（2026-12-13）。台本では作り直せない |
| `example_f.sbr` | 準防火の 2 階建て | `tools/examples/example_f_calls.json`、f2b68ca で作り直し |
| `example_g.sbr` | 併用の壁がある 2 階建て | `tools/examples/example_g_calls.json`、f2b68ca |
| `example_h.sbr` | 熊本県の作成例の建物を横浜の架空の敷地に | `tools/examples/example_h_calls.json`、f2b68ca |
| `example_i.sbr` | 庄原市の公営住宅（平屋）。市が公開した工事の発注図の寸法から作り直したモデル。原図は入れていない | `tools/examples/example_i_calls.json`、2026-12-10 |
| `example_j.sbr` | 平屋・寄棟・瓦（86.12 m²）。設計者が見て成り立つ家として作った（docs/lanes/houses2.md）。敷地・人は架空 | `tools/examples/example_j.py` → `example_j_calls.json`、2026-12-24 |
| `example_k.sbr` | L 字の 2 階建て（1 階 71.21 m²。下屋・吹抜け・バルコニー・和室）。同上 | `tools/examples/example_k.py` → `example_k_calls.json`、2026-12-24 |
| `example_n.sbr` | 登り梁の家 | `tools/examples/example_n_calls.json` |

- 開く時は写しを使い、上書きで保存しない。`sbr_cli --open examples/example_h.sbr --mcp` など。
- 更新するのは、保存の形が変わった時か、例題の入力を変えた時だけ（1 つ 2〜5 MB あり、変えるたびに履歴が増える）。
- 公開されていない建築主・敷地・図面から作ったファイルは入れない（このリポジトリは公開）。例題 I を入れたのはオーナーの判断（2026-12-22、公開されているデータ）。
