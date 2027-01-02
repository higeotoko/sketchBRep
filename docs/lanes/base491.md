# base491（まとめ役、2026-12-26）

もと：048982a2（base490、公開済み）。合流した枝：beamgap3 6d214bc6、refbuild3 00344b7e、slopewin1 cb0489ee、drawreview6 35b39c78（ぶつかった所なし）。

## 本体での仕上げ

- 例題 H・K は、べた基礎を同じ入力で作り直して保存した（`tools/examples/example_{h,k}_base491_calls.json`）。外周の根入れ部が、外形の折れる所で一部抜けていた（drawreview6）。
- `lawsafe1_examples.json`：E の横架材、F・N の上の階の柱を受ける梁、K の両方が「参考値内 → 未評価」。バルコニーの重さなど、数えていなかった荷重の入力が無いため（beamgap3）。値は作らない。
- `examples_expected.json`：警告は増えず、10 種類の行が減った。F を台本から作り直した家だけ「参考値を外れる」が 1 → 2（もともと梁が足りない組み方。横架材の検討と同じ荷重に揃ったため。配布の F は違う）。
- `golden_sheets.json`：配置図（検討用）の注 2 だけ。

## 確かめた事

- **計算テスト済み（Windows）**：保存と記録の更新の前に本体テスト全部。落ちたのは `LawSafe1Examples` の E・F・K・N と `GoldenSheets` の 5 本だけで、更新した後に流し直して合格。
- 例題 8 軒の点検（配布の物と台本から）：落ちた物 0（I は前からの error 1）。
- 実機で人が触る確認：していない。
