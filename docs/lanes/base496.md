# base496（まとめ役、2026-12-27、作業中）

もと：33e84108（base495、公開済み）。

## 合流した枝

| 枝 | 中身 |
|---|---|
| stepcrawl1（digdetail1 を含む） | 段差の壁を通る人通口、掘り下げの配筋・数量 |
| roofmat1 | 野地板・鼻隠しの材料の欄 |
| uifuzz1 | でたらめに触って見つけた、落ちる・固まる所の直し |
| ownertrial3 | 「はじめての 15 分」を base495 に合わせる |
| framefix1（houses7・upperfloor1 を含む） | 2 階の床を下げる、縁の梁を 1 本に、階段の上の開口、土間の根太 |
| detailfix1（detailrest1・fittings1 を含む） | 部分詳細図・高さの表・共通の注、シャッターなどの建具 |
| uifix3・uilayout1 | 画面の直し 10 件（docs/406 その 34） |
| gable1 | 壁の荷重の形、梁の床の 2 度数え、片筋かいの向きの知らせ |

待ち：framefix2、lowerfix1、panelfix1、gable2、examplefix4。見直し：codereview11（重い 0・中 5）、codereview12。

## 合流で直した事

- 工程のパネル：uifuzz1（開くのを裏で読む）と uilayout1（工程の数を裏で数える）を合わせた。読んでいる間に別のタブへ移ると「読んでいます」のまま止まる道を塞ぎ、数えた工程は開く時に読み直さない。
- 右の列：Qt 6.12（Windows）は、すでにタブに入っている窓を `tabifyDockWidget` で動かさない。工程だけ別の列に残り、3D が狭くなっていた。先に置き場所から外してから並べる。**クラウドの Qt は古く、この違いは Windows で流さないと分からない。**
- MSVC：`findChild` は Q_OBJECT のある型だけ。
- テスト：開いたままの IFC を消そうとしていた（Windows）。設定を覚えるテストは、名前（organization）を付けないと Windows では何も残らない。属性の欄は閉じられない決まりで、Qt 6.12 は `close()` でも閉じない。弧と角のテストは、画面の大きさで結果が変わらない寸法に。
