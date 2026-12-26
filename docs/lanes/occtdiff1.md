# occtdiff1：OCCT の版の違いで、オーナーの PC だけ違う所

CI の Linux は OCCT 7.6.3・Qt 6.4.2、オーナーの PC（Windows）は OCCT 8.0.1・Qt 6.12。CI が緑でも、ここが違うと PC だけで起きる。

## コードを読んで

| 疑い | 見た所 | 結果 |
|---|---|---|
| 拾う順（7.6.3 は辺・線が面より先、8.0.1 は手前が先） | `Viewport::pickElement` | Alt と X 線は trialwalk2 で直した |
| 〃 | `pickFace` | 面どうしの比べだけ。版で変わらない見込み |
| 〃 | `pickObject` の平面 | 種類（器具・床の上の物・床下）で選び、同じ種類の中だけ順に頼る。Windows の試験で見る |
| 面・辺・頂点の番号 | `FaceRef`・`Modeler` の `FindIndex` | 保存するのは面の重心・向き・範囲で、番号ではない。番号はその場の形の中だけで使う |
| 面をまとめる時の違い | `Operations.cpp` の `UnifySameDomain` | 曲面は前から OCCT 8 向けの手当てがある |
| 境界の誤差 | `BRepBndLib::Add` | 図の寸法は `AddOptimal`。`Add` は当たりの絞り込みが主 |

読んだだけの見立てで、証明ではない。Windows で流した結果を下に足す。

## テスト

- クリップボードを使う 3 本（`test_uxwalk1_gui` の貼り付け、`test_gui` の不具合報告と遠隔接続）は、他のアプリが使っていると落ちるので、入るまで取り直す（3 秒まで）。
