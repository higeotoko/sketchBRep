# レーン frame-joints：継手の印を役割で分ける（ロードマップ A1-15）

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/frame-joints`。日付 2026-12-01。

## 直した事

架構の生成は、定尺（`stock_length`、プリセット 4,000）を超える部材に、役割を問わず継手の印（`hardware("joint")`）を置いていた。
接合金物の一覧（docs/373）で、例題Eの通し柱 25・垂木 46 か所に継手が出ていて見つかった。

- 役割の表（`assets/construction/timber/roles.json`）に `"jointless": true` を足した。付けた役割は「継がない部材」。
  - 架構の生成（`ConstructionFrame.cpp`）は、`jointless` の役割には、定尺を超えても継手の印を置かない。
    直したのは 2 か所：`member()` の中と、床の開口で切った部材の所（`/opening/` の後）。土台（docs/362）は別の処理で、変えていない。
  - 拾い出し（`ConstructionQuantity.cpp`、take_off）は、`jointless` の役割で定尺より長い材を「その長さの長い材 1 本」と数える。
    行の `stock_basis` が `jointless_long_member`、`stock_length_mm` がその材の長さ、`stock_equivalent`・`stock_lower_bound` が本数と同じ、`joint_required` が false。
    定尺以内の柱は今までどおり（定尺で割った値）。
  - 役割の表で決めるので、生成した架構だけでなく、手で描いた部材（kind が通し柱など）にも、`set_construction_overrides` で上書きした表にも同じ決まりが効く。
  - 表の読み込み（`ConstructionGuide.cpp`）で、`jointless` は true / false だけを受ける。
- チェック COM-03（定尺超過、`ConstructionCheck.cpp`）も継がない役割に合わせた（オーナーの依頼、2 回目のコミット）。
  - 継がない役割で定尺より長い物は、継手ではなく一本材として、定尺の選択肢（プリセット `stock_length` の `choices`：3,000・4,000・6,000、docs/52 §4.1 の流通の長さ。法の値ではない）の最長と比べる。
  - 最長以内なら **合格**（`long_member_within_choices`「継がない部材です。定尺の選択肢にある長い一本材で取れます」）。
    最長より長ければ **不合格**（`long_member_required`「定尺の選択肢のどれより長い一本材が要ります。手に入る長さを確かめてください」）。
    結果の `required` に `stock_length`・`longest_choice`・`jointless: true` を出す。
  - 横架材などは今までどおり（定尺を超えれば `joint_required` の不合格。継手の目印だけで合格にしない）。
  - 定尺の選択肢は上書き（`set_construction_overrides`）で変えられ、架構の入力の `stock_length` がそれより長ければ、その長さを最長とする。
  - `checks.json` の COM-03 の説明に、この比べ方を一文足した。
- 法の値は使っていない。

## 役割ごとの決め方と根拠

| 役割 | 継手の印 | 根拠 |
|---|---|---|
| 通し柱 `through_column` | **置かない** | docs/52 §5 手順2（外周の隅と 2 階の外周が乗る所は通し柱＝1 階から 2 階まで通す柱）。コードのチェック TMB-03 も「未編集の一本材が1FLから2FLまで続きます」で、一本材である事を合格の条件にしている。継げば通し柱でなくなる。 |
| 管柱 `column` | **置かない** | docs/52 §5 手順2・3：管柱は階ごとの柱で、生成も 1 階は土台天端から胴差・床梁の下、2 階は床から桁の下までの 1 本（`column/i/j/1`・`/2`）。上下の継ぎ目は横架材が受け持つ形で、柱の途中に継ぎ目を作る物は生成に無い。 |
| 間柱 `stud` | **置かない** | 管柱と同じく、生成では横架材から横架材まで（開口の所は窓台・まぐさまで）の 1 本。 |
| 小屋束 `roof_post` | **置かない** | 生成では小屋梁の上から母屋・棟木の下までの 1 本。 |
| 床束 `floor_post` | **置かない** | 生成では基礎天端から大引の下までの 1 本（鋼製束の時は部品で、継手の対象外）。 |
| 床下地合板 `floor_sheathing` | **置かない** | 定尺で長さを数える材でない板。拾い出しも元から定尺を持たない（`stock_length_mm` が空、単位「枚」）。 |
| 土台 `sill` | 今のまま（別の処理） | docs/362。柱の位置をよけて継ぐ。 |
| 胴差・床梁・桁・小屋梁・大引・母屋・棟木（`rim_beam`・`floor_beam`・`eave_beam`・`roof_beam`・`floor_girder`・`purlin`・`ridge`） | 今のまま（置く） | docs/52 §4.1 の定尺の注（梁は 5,000 以上も）と §5 手順7：横架材は定尺を超えれば継ぐ。**継ぐ位置**（今は始点から定尺ごと。柱からの持ち出しなどの決め）は**決めていない**。 |
| 垂木 `rafter`・根太 `joist` | 今のまま（置く）＝**決めていない** | 継ぐなら母屋・大引・床梁の上で継ぐ、という位置の決めが要るはず。根拠にできる資料をこのレーンでは読んでいないので、変えていない。例題Eの垂木 46 か所は残る。 |
| 筋かい `brace`・火打 `horizontal_brace`・まぐさ `lintel`・窓台 `window_sill` | 今のまま＝**決めていない** | 普通は定尺を超えない長さ。筋かいを継がない事の根拠（一次資料）を見ていないので、変えていない。 |

- 縦の部材を「継がない」としたのは、法の値ではなく、docs/52 の部材の定義と、生成の形（縦の部材は横架材から横架材までの 1 本）による。
  定尺より長い縦の部材は、継手ではなく「長い材が要る」事として拾い出しに出る。

## テスト

（COM-03 の 2 件を足して 7 件。下の 2 件も、直す前に落ちる事を確かめた。）

`tests/test_frame_joints.cpp`（5 件、新規）。直す前に流して 5 件とも落ちる事を確かめた（通し柱に継手 50 か所、拾い出しで通し柱が `joint_required` true など）。直した後は 5 件とも通る。

- `ThroughColumnsOfATwoStoreyFrameHaveNoJoint`：既定の 2 階建て（通し柱 540〜5,960、定尺 4,000 を超える）で、通し柱ほか継がない役割の frame_key の下に `/joint/` が無い。横架材には継手が残る。どの継手も、持ち主の部材がある（土台は列のキー）。
- `ShortStockJointsOnlyHorizontalMembers`：定尺 1,000（3×2 マス）で全部材を定尺超えにして、縦の部材・合板に継手が無く、床梁・大引・小屋梁・棟木・根太・垂木には継手がある（例題に合わせず、どの架構でも）。
- `ClippedFloorPiecesFollowTheSameRule`：1 階・2 階に床の開口（`/opening/` で切れた部材ができる）、定尺 600 でも同じ。
- `TakeOffCountsALongThroughColumnAsOneLongPiece`：拾い出しで通し柱の行は長い材 1 本ずつ（`stock_lower_bound` = 本数、`joint_required` false）。
- `TakeOffRuleHoldsForHandDrawnMembers`：手で描いた 6,000 の通し柱は 1 本、同じ長さの床梁は継手が要る（2 本）。take_off の `stock_length` 3,000 を渡しても同じ。

- `StockCheckTreatsOnePieceRolesAsLongPieces`：手で描いた通し柱 5,500 は合格（最長 6,000）、7,000 は `long_member_required` の不合格、間柱 4,500 は合格、床梁 5,000 は今までどおり `joint_required`、管柱 2,800 は `within_stock`。
- `GeneratedThroughColumnsPassTheStockCheck`：既定の 2 階建ての通し柱 36 本が、COM-03 で全部合格。

## 確かめた事

### 計算テスト済み
- `sbr.py test core`（Windows、レーンのビルド）：921 件中 913 成功・8 スキップ・失敗 0。新しい 5 件を含む。golden_sheets のテストも通った（golden は変わらない）。
- Linux CI：run 46556450683（コミット 243f8b6）成功。ctest 934 件中 934 成功（core・Phase 0 CLI・GUI を Xvfb で）。Windows のジョブは通常の push では動かない（0 秒）。

- COM-03 を直した後の `sbr.py test core`（Windows）：923 件中 915 成功・8 スキップ・失敗 0。golden は変わらない。
- COM-03 を直した後の Linux CI：run 46560755991（コミット 7529473）成功。ctest 936 件中 936 成功。

### GUI 自動確認済み
- なし（GUI の変更は無い）。

### Windows 実機
- なし。例題（アプリを開く）は回していない。まとめ役の例題で、例題Eの接合金物の一覧から通し柱の継手 25 が消え、垂木 46 は残る見込み。

## 残した事・ロードマップへの直し案

- A1-15 を「通し柱・管柱・間柱・束・床合板は継手を置かない（済）。垂木・根太・筋かい・まぐさ・窓台は決めていない。横架材の継ぐ位置は決めていない」に直す案。
- COM-03 は直した（上）。docs/56 の COM-03 の行（「継手の目印だけで合格にはしない」）に、継がない役割の比べ方を足す案。例題Eの check_frame で、通し柱の COM-03 の不合格が消える見込み。
- 垂木・根太の継手：継ぐ位置（母屋・大引・床梁の上）を決める根拠の資料を読んでから、印の位置を直す案。
- golden：変わらない（core の golden テストが通った）。作り直しは要らない。
