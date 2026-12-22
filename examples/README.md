# 例題のファイル

テストと見直しに使う家。建築主・設計者・地番はどれも架空。

| ファイル | 家 | 元 |
|---|---|---|
| `example_e.sbr` | 横浜の木造 2 階建て | 配布の例題 E（2026-12-13）。台本では作り直せない |
| `example_f.sbr` | 準防火の 2 階建て | `tools/examples/example_f_calls.json`、f2b68ca で作り直し |
| `example_g.sbr` | 併用の壁がある 2 階建て | `tools/examples/example_g_calls.json`、f2b68ca |
| `example_h.sbr` | 熊本県の作成例の建物を横浜の架空の敷地に | `tools/examples/example_h_calls.json`、f2b68ca |
| `example_n.sbr` | 登り梁の家 | `tools/examples/example_n_calls.json` |

- 開く時は写しを使い、上書きで保存しない。`sbr_cli --open examples/example_h.sbr --mcp` など。
- 更新するのは、保存の形が変わった時か、例題の入力を変えた時だけ（1 つ 2〜5 MB あり、変えるたびに履歴が増える）。
- 例題 I は入れない。実在の市営住宅を、ほかの設計者の図面から起こした物のため。
- 実在の建築主・敷地・図面から作ったファイルは入れない（このリポジトリは公開）。
