# レーン gui2：MCP だけだった操作に画面の置き場所を作る（docs/453 §2.3・docs/455 §6）

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/gui2`（作業ブランチの d4ce9fb3 から）。日付 2026-12-16。
元の仕事：docs/453 §2.3 の 4 件（耐力壁を外す・面材の耐力壁・壁から作った架構の古さ・no_head と梁の要確認の理由）と、
docs/455 §6 の「波 1 の新しい入力の画面の置き場所」。直感操作が優先 1-1、画面も AI も同じ命令を呼ぶ。

## 0. 先に結論

| # | 前 | 今 |
|---|---|---|
| 1 耐力壁を外す | 画面では Ctrl+Z だけ（`remove_bearing_wall` は MCP だけ） | **壁を 1 クリック**すると属性パネルの頭に「この壁の耐力壁」：耐力壁ごとに区間・種類と「耐力壁 bw1 を外す」。**筋かい・面材の板など耐力壁のために入れた部材を 1 クリック**しても「この部材の知らせ」に「耐力壁 bw1（1 階 X1/Y2〜X1/Y3、木製筋かい…）のために入れた部材です」と「耐力壁を外す」。押すと `remove_bearing_wall` をプレビュー→適用（元に戻す 1 回）。ステータスに「耐力壁 bw1（1 階 X1/Y2〜X1/Y3）を外しました（筋かい・面材・入れた時に足した柱と土台・壁量の壁も）」 |
| 2 面材の耐力壁 | 属性パネルの「耐力壁を入れる」には面材・くぎがあった（lane facepanel）が、**木造 › 耐力壁を入れる... の窓には無かった**（docs/453 の記述は窓について正しい。docs/90 の ○ はパネルの事） | 窓にも「面材」「くぎ」。パネルと窓は同じ部品（`BearingWallKindRows`）で、同じ `add_bearing_wall {kind, panel}` を作る |
| 3 壁から作った架構の古さ | `frame_from_walls` の `stale` を AI が読むだけ | ① **ステータスバーに「⚠ 架構が壁と合っていません（押すと作り直す）」**（編集のあと 0.7 秒で読み直す。壁から作った架構がある時だけ。ツールチップに変わった所：柱・内部の土台・内部の間柱・梁に立つ柱…）。② 壁を選ぶと属性パネルの**頭に「架構」**：「⚠ 壁が、架構を作った時から変わっています（…）」と「壁から架構を作り直す」。③ 架構の部材を選んでも同じ知らせとボタン。どれも押すと前と同じ選び方で `generate_frame {from_walls, replace}`（手で直した部材は残す、元に戻す 1 回） |
| 4 no_head・梁の要確認の理由 | 作った時の結果（`interior_studs.no_head`・`from_walls.beams`）にだけあり、あとから見る所が無い | 部材を 1 クリックすると属性パネルの頭に「**この部材の知らせ**」：間柱なら「［要確認］内部の壁の間柱で、頭に横架材がありません（2 階 X3Y1〜X3Y2。…）。頭つなぎ・梁を設計で確かめてください」、2 階の柱・壁を受ける梁なら「［要確認］2 階の柱・壁を受ける梁の断面は要確認です：（理由）」か「［参考］…表の断面で参考値の範囲内」。AI は `member_info` の `frame_notes` で同じ物 |
| 5 波 1 の入力 | `roof_braces`・`bath_floors`・`floor_beams`・`sections.floor_secondary_beam`・`passages_auto` は AI からだけ | 木造架構の窓に「**小屋組・床組**」の 4 行（小屋の出隅に火打梁を入れる／浴室の床組／2 階の床梁／小梁の断面）。基礎の窓に「**床下の区画が全部つながるまで、内部の立上りに人通口を自動で足す**」。既定は書かない（作り直しで既定に戻すと merge-patch の null で消す）、開き直すと今の値が出る |

- 決まりは「部材が作られた時の知らせを、その部材の frame_key で架構に残し、選んだ時に読む」（no_head は架構の `member_notes`、梁は `from_walls.beams`、耐力壁は部材の `bearing_wall` 属性）。形から推し量り直さない。ほかの知らせも同じ所に足せる。
- `floor_buildup`・人通口の補強・符号・矩計図の縮尺（lane/ownerans1）、柱と通り（lane/posts）には触っていない。架構の窓は**行を足しただけ**（「根太レスの床の合板」の下に 1 まとまり）。並びは変えていない。

## 1. 決まり（入力と結果）

### 画面

| 置き場所 | 中身 | 呼ぶ命令 |
|---|---|---|
| 属性パネル（壁を 1 枚選ぶ）の頭 | 「架構」：架構が今の壁と合っていない時だけ、知らせと「壁から架構を作り直す」 | `generate_frame {from_walls, replace, on_modified: preserve}` |
| 属性パネル（壁を 1 枚選ぶ） | 「この壁の耐力壁」：その壁に入れた耐力壁ごとに 1 行と「耐力壁 bwN を外す」 | `remove_bearing_wall {id}` |
| 属性パネル（架構の部材を選ぶ）の頭 | 「この部材の知らせ」：架構の古さ（＋作り直す）、no_head・梁の理由、耐力壁の部材なら「耐力壁を外す」。同じ文は 1 回（「選んだ N 本」） | 同上 |
| ステータスバー（右） | 「⚠ 架構が壁と合っていません（押すと作り直す）」 | `generate_frame {from_walls, replace}` |
| 木造 › 耐力壁を入れる... | 区間・種類・**面材・くぎ**・確かめた | `add_bearing_wall {…, kind, panel}` |
| 木造 › 木造架構を作成・作り直し... | 「小屋組・床組」：火打梁（✓既定）、浴室の床組（抜く＝auto 既定／抜かない＝false／AI で範囲を入れた時は「入力した範囲のまま」）、2 階の床梁（大梁と小梁＝既定／格子）、小梁の断面（既定＝梁の幅×150／floor_beam の表の断面）。平屋では床梁の 2 行は灰色 | `generate_frame` の `roof_braces`・`bath_floors`・`floor_beams`・`sections.floor_secondary_beam` |
| 基礎の窓（布・べた） | 人通口を自動で足す（✓既定） | `generate_foundation` の `passages_auto` |

### コア（AI と同じ読み）

- `generate_frame`：内部の壁の間柱で頭に横架材の無い物は、`interior_studs.no_head[]` に `key`（間柱の frame_key。部材は開口で切れると `key/0`・`key/1`）を足し、架構の記録に `member_notes {key: [{code: "no_head", status: "要確認", text}]}` を残す。
- `member_info` の結果に `frame_notes {id, frame, key, bearing_wall?, notes: [{code, status, text}]}`（code：`no_head`・`upper_beam`・`bearing_wall`）。
- `construction::frameMemberNotes`・`wallFramesStale`（`frame_from_walls` の stale を Document::kept で覚える。壁から作った架構が無ければ読まない）・`bearingWallsHosted`（壁量の入力だけを読む軽い一覧）。
- `frame_from_walls` は約 30〜100 ms（例の 2 階建て、壁 12 枚）。ステータスバーは編集のあと 0.7 秒の 1 回だけ読む。

## 2. 確かめ

**計算テスト済み**
- コア：`WallFrame2.NoHeadStudsAreToldWhenClicked`（新。no_head の間柱だけが `member_info` で no_head を言う）。コア全件 **1713 PASS**・16 SKIP・失敗 0（波 1 の 1712 ＋新 1。GoldenSheets も通った：図は変えていない）。最後の小さな直し（変わった所の名前を core に移した）のあと `WallFrame*:BearingWall*:FacePanel*:*MemberInfo*` 28 本 PASS。

**GUI 自動確認済み**（このPC、175%）
- 新しい `sbr_gui2_gui_tests`（`tests/test_gui2_gui.cpp`）6 本すべて成功：
  - `aBearingWallIsTakenAwayFromItsWallOrItsBrace`：壁を選ぶと「外す」→ 1 回の Undo で耐力壁 0、ステータス「外しました」。Ctrl+Z で戻し、筋かいを選ぶと「耐力壁 bw1 のために入れた部材」と「耐力壁を外す」→ 筋かいも消える。
  - `aPanelWallFromTheWindowWithItsNail`：窓で筋かいの行は面材が灰色、(二) の行で面材 2・くぎ 2（CN50・CNZ50）、CNZ50 で入れると `bearing_walls` の panel が CNZ50、面材の板あり。
  - `aStaleFrameIsToldAndMadeAgain`：壁から作った直後は何も言わない。内壁を足すと壁のパネルに知らせ、ステータスバーのボタンが出る。柱を選んでも知らせとボタン、押すと 1 回の Undo で作り直し、`frame_from_walls` の stale が false、ボタンが消える。
  - `aMembersNotesAreShownWhenClicked`：no_head の間柱を選ぶと「頭に横架材がありません」（code no_head）、`member_info` も同じ。要確認の梁を選ぶと upper_beam の「要確認」。
  - `theFrameWindowTakesWaveOneInputs`：窓の既定（✓・auto・大梁と小梁・小梁は既定）、平屋で床梁の行が灰色。外す・抜かない・格子で作り直すと inputs に false・false・grid。開き直すと同じ値。既定に戻し小梁 105×180 で作り直すと 3 つのキーは消え、`sections.floor_secondary_beam` だけ残る。
  - `theFoundationWindowTakesPassagesAuto`：べた基礎の窓で外すと `passages_auto: false`、開き直すと外れたまま、入れ直すとキーが消える。
- 関係する GUI テスト：`sbr_bearingwall`・`facepanel`・`wallframe`・`frameinputs`・`owner_small`・`frame_roof_fit`・`frame_lshape`・`frame238` の各 GUI テスト全部成功、`sbr_gui_tests` の基礎・木造・架構・耐力壁・プロパティの 19 本（`--match`）成功。

**実アプリ（レーンのビルド、`SBR_AI_BRIDGE_NAME=sbr-lane-gui2` で起動し、レーンの `sbr_mcp --no-launch` の `ui_*` で操作。175%）**
架空の 2 階建て（1 階 6×4 間・内壁 1、2 階 4×4 間・内壁 2、切妻＋下屋。写しの .sbr、例題ファイルは使っていない）を壁から作り、壁量の仮入力をした。

| 画像 | 見えた事 |
|---|---|
| ![](gui2_member_no_head.png) | 2 階の内壁の間柱を選ぶ：「この部材の知らせ」に no_head の理由 |
| ![](gui2_member_upper_beam.png) | 2 階の壁を受ける床梁を選ぶ：要確認と、決められない理由（天井・屋根・壁の重さの令第84条の行が無い、梁の材…） |
| ![](gui2_wall_bearing_walls.png) | 外壁を選ぶ：「この壁の耐力壁」bw1 と「耐力壁 bw1 を外す」 |
| ![](gui2_brace_remove.png) | 筋かいを選ぶ：「耐力壁 bw1 …のために入れた部材」と「耐力壁を外す」（継手の行より上）。押すとステータス「耐力壁 bw1（1 階 X1/Y2〜X1/Y3）を外しました…」 |
| ![](gui2_window_panel_nail.png) | 木造 › 耐力壁を入れる...：構造用合板 (二)・面材 構造用合板（JAS）・くぎ CNZ50 @外周 75・その他 150。入れると「面材 1 枚（構造用合板（JAS）・CNZ50）」 |
| ![](gui2_stale_wall.png) | 内壁を 1 枚足して壁を選ぶ：パネルの頭に「架構」の知らせと「壁から架構を作り直す」 |
| ![](gui2_stale_chip.png) | ステータスバー右に「⚠ 架構が壁と合っていません（押すと作り直す）」。押すと「壁 12 枚から架構を作り直しました…」、ボタンは消え、`frame_from_walls` の stale は false |
| ![](gui2_foundation_window.png) | べた基礎の窓：人通口の大きさの下に「床下の区画が全部つながるまで…自動で足す」 |

- 架構の窓の 4 行は窓の下の方（スクロールの中）にあり、`ui_list` で 4 行と既定・ツールチップ・小梁の断面の選択肢（既定＋105×105〜120×390）を確かめた（画像は窓の上の方しか写らないので載せていない）。
- 見つけて直した事：① 壁の行で「外す」を区間の文と横並びにしたら 175% の狭いパネルで右に押し出された → 文の行と、その下の幅いっぱいのボタンに分けた。② 古さの知らせを「架構」の行（パネルの下の方）に出したら見えない所だった → 壁の行の頭に移した。③ 筋かいでは継手の行が先で「耐力壁を外す」が見えなかった → 部材の知らせを継手の行より上に移した。
- 気づいた事（このレーンでは直していない）：属性パネルの区画は 175% ではとても低く（ツリーとマテリアルに挟まれて 5〜6 行）、長い行はパネルの幅を超えて横に流れる（前からの事。既存の「区間」のコンボも同じ）。§4 問い 2。

**Windows 実機確認（人の操作）**：していない。

## 3. 本体に直してほしい文書の行（まとめ役へ）

### docs/90 §3

- 「B-01・B-04・B-09 耐力壁を入れる」の行の末に足す：「入れた耐力壁は、その壁を 1 クリックすると「この壁の耐力壁」に並び、「耐力壁 bwN を外す」で筋かい・面材・足した柱と土台・壁量の壁をまとめて外す（元に戻す 1 回）。耐力壁のために入れた部材（筋かい・面材の板）を選んでも「耐力壁を外す」。AI の remove_bearing_wall と同じ。[レーン gui2](lanes/gui2.md)」
- 「面材の耐力壁を入れる」の行：「「耐力壁を入れる」で…」→「属性パネルの「耐力壁を入れる」と 木造 › 耐力壁を入れる... の窓（同じ部品、lane gui2）で…」
- 「壁から架構を作る」の行の末に足す：「壁を変えて架構が壁と合わなくなると、ステータスバーに「⚠ 架構が壁と合っていません」、壁や架構の部材を選ぶと属性パネルの頭に同じ知らせ。押すと前と同じ選び方で作り直す（frame_from_walls の stale と同じ読み）。部材を 1 クリックすると「この部材の知らせ」に、頭に横架材の無い間柱（no_head）・2 階の柱と壁を受ける梁の断面（表から選んだ／要確認と理由）。AI は member_info の frame_notes。[レーン gui2](lanes/gui2.md)」
- 「小屋組・床組・基礎の決まり（docs/453 波 1）」の行：△ → ○。「入力（…）は AI からだけで、画面の置き場所はまだ無い」→「入力は木造架構の窓の「小屋組・床組」（火打梁・浴室の床組・2 階の床梁・小梁の断面）と基礎の窓の「人通口を自動で足す」で選べる（`floor_buildup` は lane ownerans1）。[レーン gui2](lanes/gui2.md)」

### docs/453 §2.3

- 4 行とも「済（lane gui2）」。「面材の耐力壁を入れる」の行は「属性パネルには lane facepanel からあった。窓（木造 › 耐力壁を入れる...）に足した」と書き足す。

### docs/06 に足す行

- 288 行（add_bearing_wall）の「外すのは `remove_bearing_wall {…}`。」のあとに：「画面は壁を選んで「この壁の耐力壁」の「耐力壁 bwN を外す」、または耐力壁の筋かい・面材を選んで「耐力壁を外す」（lane gui2）。」
- 290 行（面材）の「画面は「耐力壁を入れる」で…」→「画面は属性パネルの「耐力壁を入れる」と 木造 › 耐力壁を入れる... の窓で、面材の行を選ぶと…」
- 292 行（from_walls）の末に：「壁が変わって stale になると、画面はステータスバーの「⚠ 架構が壁と合っていません」と、壁・部材を選んだ属性パネルの頭で知らせ、押すと作り直す。作った時の部材の知らせ（内部の壁の頭に横架材の無い間柱 `interior_studs.no_head[].key`、架構の記録 `member_notes`、2 階の柱・壁を受ける梁の `from_walls.beams`）は `member_info {id}` の `frame_notes {frame, key, bearing_wall?, notes:[{code: no_head|upper_beam|bearing_wall, status, text}]}` で読め、画面は部材を選んだ属性パネルの「この部材の知らせ」（lane gui2）。」
- 294 行（小屋組）の「画面の入力はまだ無い（波 2）。」→「画面は木造架構の窓の「小屋の出隅に火打梁を入れる」（lane gui2）。」
- 296 行（床組・基礎）の「画面の入力はまだ無い（波 2）。」→「画面は木造架構の窓の「浴室の床組」「2 階の床梁」「小梁の断面」、基礎の窓の「床下の区画が全部つながるまで、内部の立上りに人通口を自動で足す」（lane gui2。`floor_buildup` は lane ownerans1）。」

## 4. オーナーへの問い

1. **古さの知らせの出し方**：今はステータスバーのボタン（押すとすぐ作り直す。元に戻す 1 回）。押す前に「何が変わるか」をプレビューで見せる方が良いか（今は作り直しの結果をステータスで言うだけ）。おすすめ：今のまま（作り直しは Ctrl+Z 1 回で戻る、壁から作る時も同じ）。
2. **属性パネルの低さ**（175%）：オブジェクトのツリーとマテリアルに挟まれて 5〜6 行しか見えない。新しい行は頭に置いたが、パネルの区画の高さ（ツリーを畳む・マテリアルを別のタブにする）を変えるかは別の仕事。おすすめ：次の GUI の波で「属性を広く」を 1 件にする。
3. **部材の知らせに架構チェックの結果も出すか**：今は「作った時の知らせ」（no_head・梁の要確認・耐力壁）だけ。`check_frame` の不合格・未評価をその部材の所にも出すと便利だが、家 1 軒で数秒かかる事があり、選ぶたびには走らせられない（架構チェックの窓は裏で回している）。おすすめ：架構チェックの窓を開いている時だけ、その結果を部材の知らせに足す（次の波）。

## 5. 変えたファイル

- コア：`src/core/src/FrameMemberNotes.cpp`・`include/sbr/FrameMemberNotes.h`（新）、`ConstructionFrame.cpp`（no_head の key と `member_notes`）、`BearingWall.cpp/.h`（`bearingWallsHosted`）、`CommandApi.cpp`（`member_info` の `frame_notes`）。
- 画面：`src/app/PanelFrameRows.cpp`（新。パネルの行）、`BearingWallKindRows.h`（新。種類・面材・くぎの行をパネルと窓で共有）、`FrameWave1Rows.h`（新。架構の窓の 4 行）、`BearingWallUi.cpp`（窓の面材・くぎ、`removeBearingWall`）、`WallFrameUi.cpp`（ステータスバーの知らせ）、`PropertiesPanel.cpp/.h`・`MainWindow.cpp/.h`（数行ずつ）、`TimberFrameDialog.cpp`・`FoundationDialog.cpp`（行を足しただけ）。
- テスト：`tests/test_gui2_gui.cpp`（新）、`tests/test_wallframe2.cpp`（1 本）、`tests/CMakeLists.txt`。
