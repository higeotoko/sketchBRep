# lawaudit1：法令の値を全部、今の本文と照らす

- 枝：`lane/lawaudit1`（土台 `origin/lane/base473`）。指示：`docs/lanes/wave_1224c.md` の 5。
- 読んだ日：**どの行も 2026-12-24**。本文は e-Gov 法令 API v2（34 の法律・政令・省令）と、国交省・建築研究所・消防庁・自治体が自分で載せている告示・通知だけ。二次資料と記憶の値は使っていない。
- 使った版：建築基準法 `325AC0000000201_20261124_508AC0000000023`、同施行令 `325CO0000000338_20261124_508CO0000000355`、同施行規則 `325M50004000040_20261124_508M60000800088`、建築物省エネ法 `427AC0000000053_20260731_508AC0000000075`。ほかは表の「開く」から。
- 計算の答えは全部「参考値」で、適合の判定ではない。令84条の読み替えの部分は決まりどおり触っていない（未評価のまま）。

## 1. 結果

| 分野 | 全部 | 合う | 違う→直した | 2 通り | 開けなかった |
|---|---|---|---|---|---|
| 1. 壁量・四分割・N値・柱の小径 | 95 | 89 | 4 | 2 | 0 |
| 2. 基礎・地盤・地震力・風圧力・部材の検定 | 118 | 109 | 6 | 1 | 2 |
| 3. 採光・換気・シックハウス・排煙の無窓・天井と床・階段・浄化槽・配管 | 62 | 56 | 6 | 0 | 0 |
| 4. 防火・内装・警報器・避難 | 78 | 68 | 7 | 1 | 2 |
| 5. 高さ・斜線・日影・容積・建蔽・道路・申請の図書 | 99 | 90 | 7 | 1 | 1 |
| 6. 省エネ | 75 | 65 | 7 | 3 | 0 |
| **計** | **527** | 477 | 37 | 8 | 5 |

照合は 2 段。(1) 本文を読んで値・条件・以上／超える・かつ／又は・ただし書・条の番号を比べる。(2) 表に写した「コードの字」がそのファイルのその行に有るか、「本文の字」が取った本文に有るかを、道具で機械的に確かめる（全部の行で外れ 0）。「絵・表で読んだ」の行は、本文が絵や崩れた表で字の突き合わせができず、目で読んだ物。

**行の番号は `origin/lane/base473` の時点**（直した後は動いている）。

## 2. 直した物で、答えが変わる物

危ない側（甘く出ていた）：

1. **地震地域係数 Z**：大分県の 10 市町と宮崎県の全 26 市町村が 0.8 → **0.9**、日田市は旧日田市だけ 0.8 でほかは 0.9（合併前の町村ごと）。地震力が 11% 小さく出ていた。もとは、告示の表の（二）の中に有る「（三）に掲げる…を除く」を、道具が次の行の見出しと読み違えた事。`tools/regions/national/build_values.py` も直した。
2. **基準風速 V0・Z の八雲町（北海道）**：旧八雲町は山越郡なので V0 30 → **36**、Z 1.0 → **0.9**。合併前の郡の取り違え。
3. **土塗壁（告示1100号 第一第七号）＋筋かい**：倍率の和を数えていた → 別表第十一に無い組なので未評価。
4. **準耐力壁等 別表第二 (四)(五)**：倍率に何でも入れられた → 2.5 でなければ理由を出して数えない。
5. **道路幅による容積率の限度**：整数の % に四捨五入していた（218.8 → 219） → 小数 2 位で切り捨て。画面・工程 10・申請書の第三面 7 ハ・計画概要とも。
6. **北海道の日影の時間・時刻**：ほかの地域の値を出していた → 道の値（別表第四（に）の括弧書き、9〜15 時）。
7. **省エネの設備（照明・給湯・換気）**：機器のどれか 1 つが当たれば「適」だった → 全部の機器が当たる時だけ「適」。
8. **壁以外の内張り断熱**：告示266号の「内張断熱」は壁だけ → 屋根・天井・床は未評価。
9. **法25条（木造 1,000 m² 超）**：同じ敷地の木造の合計で比べる事を書いていなかった → 他の建築物が有る時は要確認。

厳しすぎた側・条件の漏れ：

10. **階数の数え方**：「…FL」のレベルを全部数えていたので、架構が作るレベル（木造架構 1 1FL）・RFL・ロフトFL まで階になっていた。1 つの関数 `buildingStoreys`（`Schedules.h`）にまとめ、令117条・排煙（告示1436号）・防火地域（令136条の2）・建築士の資格・布基礎の幅・隅柱（令43条5項）・日影・条例の階数・表紙の「地上 N 階」が同じ数を使う。
11. **準防火地域の階数**：地階を除く。防火地域は地階も数える。
12. **杭の有る布基礎**：底盤の幅の表は当たらない（告示1347号 第1第4項2号ただし書） → 対象外。
13. **警報器の階段**（省令138号4条2号）：居室の有る最上階が避難階の 2 つ以上上の時だけ。
14. **新 3 号＋建築士の設計**：省エネ適判と確認の省エネ図書は要らない（建築物省エネ法10条2項ただし書・11条1項、規則 表二（八十五の二））。基準に合わせる義務は残ると書く。
15. **耐火構造の外壁**：防火・準防火・準耐火の構造方法に入る事が告示の順（1362→1359→1358→令元195号）で分かる → 要確認を外す。
16. **浄化槽の処理対象人員の参考値**：JIS A 3302 の 1988 年版の式 → 2000 年版（130 m² 以下 5 人・超えて 7 人）。

字だけ（答えは同じ）：条・表の番号（告示1100号 第二第十三号、規則 表二（六十五）・（十）、規則2条1項1号イ、第4項 表一（三））、告示1362号・1347号の改正の名、壁量の注意書き「積雪は含めない」、第一種低層の日影の文に「階数 2 以下で」、大腸菌数の単位 CFU/mL、各部詳細図の縮尺の行、架構チェックの N値の説明。

テスト：`tests/test_lawaudit1.cpp`（新規）と、答えが変わった既存の 5 本。

## 3. 例題の紙がどう変わるか

直す前（`base473`）と後の道具で例題 E〜I・N を開き、図面一式の全部の紙の字・線の数と、工程 1〜12 の全部の行を機械で比べた（例題のファイルは保存していない）。

| 例題 | 変わる紙 | 中身 |
|---|---|---|
| E・F・G・H・N | 無し | 字も線の数も同じ |
| I（平屋・新 3 号・建築士の設計） | A-01-1・A-01-2 図面リスト | 省エネの紙 8 枚（A-38 省エネ仕様の表、A-39 適否チェックリスト、A-40・A-41 設計内容説明書、A-45・A-48・A-49 断熱範囲図、A-46 断熱仕様表）が「提出」→「保存のみ」。「添付を要しない図面」の番号の並びにも入る |

- 工程の行：どの例題も**状態（参考値内・要確認など）は 1 つも変わらない**。変わるのは根拠の字だけ（工程 1「配置図の排水・擁壁」の規則の表の番号、工程 10 の防火の行の告示1362号の改正の名）。
- golden（`tests/data/golden_sheets.json`）の家の紙も同じ。作り直しは要らない。
- 大分県・宮崎県・日田市・八雲町の敷地の例題は無いので、Z・V0 の直しは例題には出ない。**その地域で作った計画は、地震力と風圧力を出し直す事。**

## 4. 判断が要る物（本文が 2 通りに読める。変えていない）

| # | 項目 | ファイルと行 | 条・号 | コードの値 | 本文の値 | 判定 | 本文 | 備考 |
|---|---|---|---|---|---|---|---|---|
| A19 | 四分割 側端部分に足す小屋裏面積 | AtticStorage.cpp:196<br>src/app/RebarLoftDialogs.cpp:446 | 昭56建告1100号 第四一号 | 既定は側端部分に掛かる分だけの小屋裏面積。whole で階全体の a | 側端部分の床面積（小屋裏物置等がある時は「当該階の床面積に第三第二項の小屋裏面積を加えた面積」） | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.11-12。字のままなら各側端部分に a 全体（階の床面積まで）を足す。既定の読みは側端の必要壁量が小さくなり、物置のある側と無い側の壁率比・充足率が変わる。コードに持ち主の決定（2026-12-05）と切替がある。確認検査機関に合わせる旨を図に出すのがよい |
| A89 | (い)の接合の字 | ConstructionNValue.cpp:47 | 平12建告1460号 表三(い) | 短ほぞ差し及びかすがい打ち（両方） | 短ほぞ差し、かすがい打ち「又は」同等以上 | 2 通り（変えない） | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf) | 審査マニュアルの使用金物一覧は「短ほぞ差し及びかすがい打ち」。告示の字は並べて挙げる形で、どちらか一方でもよいと読める。コードはマニュアルの字＝厳しい側。N値と記号の答えは変わらず、図に出る名だけ |
| B28 | 地盤の許容応力度 | GroundStress.cpp:444 | 平13国交告1113号 第2 ただし書 | 液状化のおそれがある地盤でも、自沈層が無ければ沈下の検討は「該当なし」 | 「液状化するおそれのある地盤の場合又は(3)項の式を用いる場合において、…自沈する層が存在する場合にあっては」 | 2 通り（変えない） | [開く](https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf) | 「液状化のおそれのある地盤の場合」に自沈層の条件が掛かる（コードの読み）か、液状化のおそれだけで沈下等の検討が要るか。文の上ではコードの読みが素直。別の読みでは、液状化のおそれ「あり」・自沈層なしで沈下の検討の行が「該当なし」でなく検討要になる。液状化の行は別に「要確認」を出すので影響は小さい |
| D18 | 第二号に耐火（第一号イ）の構造を選んだ時 | FireEnvelope.cpp:716 | 令136条の2第2号イ・令107条の2・平12建告1358号・令元国交告195号 | 本文に無いとして「要確認」 | 令136条の2第2号イの字には無い。だが準耐火構造の告示1358号は壁・柱・床・はりに1時間準耐火の構造を、屋根・階段に耐火構造を挙げ、195号がその1時間準耐火に耐火構造を挙げる | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001294797.pdf) | (1)令136条の2の字だけなら本文に無い（コードの読み）。(2)全部の主要構造部が令107条の耐火構造（告示1399号）なら、1358号と195号により準耐火構造でもあり、第二号イの「令107条の2各号」に適合する。b_107 は(2)で足りると読める。b_108_4（耐火性能検証法）は告示の道が無いので要確認のままでよい。効果：準防火3階などで耐火建築物を選ぶといつも「要確認」 |
| E14 | 反対側の公園（二以上の道路） | RoadZones.cpp:217 | 令134条2項 | (幅員＋公園の幅)×2、35 m 以内 | 公園の反対側の境界線から前面道路の境界線までの 2 倍・35 m | 2 通り（変えない） | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 「当該前面道路の境界線」が敷地側か公園側かの2通り。コードは敷地側と読み、画面に「要確認」と出す |
| F41 | 小さい窓の除外（熱貫流率） | Schedules.cpp:2491 | 告示266号1(3)イ | 全部の窓の合計が床面積の 2％を超えると、どの窓も除けないと書く | 除く窓の面積（二以上なら除く窓の合計）が 2％以下となるものを除ける | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 本文は「…以下となるものを除くことができる」なので、除く窓を選びその合計が 2％以下なら除けると読む方が自然（国交省の解説 002015540 も「2％以下のものは除外可」だけで、全窓の合計とは書いていない）。影響：ふつうの家は窓の合計が 2％を超えるので、小窓 1 つだけ U が足りない時も「除くことはできません」と注記に出る。窓の適否の列は変わらない。直しの案：「全部の窓の合計は 2％を超える。一部の窓を除く時は、除く窓の合計が 2％（○ m²）以下」と書く |
| F42 | 小さい窓の除外（日射遮蔽） | Schedules.cpp:2493 | 告示266号1(3)ロ | 全部の窓の合計が 4％を超えると除けないと書く | 除く開口部の合計が 4％以下となるものを除ける（天窓以外） | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 2％の行と同じ。直しも同じ |
| F43 | 外張りの 1 階の床 | Schedules.cpp:2675<br>SheetNotes.cpp:924<br>EnergyDesignStatement.cpp:75 | 告示266号1(2)ロ(イ) | 床（その他の部分）の外張は基準値なし→断熱仕様表「対象外」→チェックリスト・設計内容説明書は「適」 | 外張断熱の床は「外気に接する床」だけ。その他の部分の外張の欄は空欄 | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 空欄は「基準が無いので照らさない」とも「この工法では仕様基準で確かめられない」とも読める（国交省の解説 002015540 p.10 も空欄）。影響：1〜7 地域で床下に面する床の断熱を「外張り」と入れると、R がどんなに小さくても設計内容説明書で「適」（SheetNotes.cpp の checklistVerdict・EnergyDesignStatement.cpp の verdictOf が「対象外」を適に数える）。直しの案：対象外だけなら「要確認」か「該当なし」（8 地域の壁・床も「該当なし」） |

ほかに、判断が要る物：

- **床（その他の部分）の外張り**が「適」に数えられる（上の表の「外張りの 1 階の床」）。告示の欄が空なので、「対象外」を適に数えるか要確認にするかを決める。
- **変更の比べ（`PermitChanges.cpp`）の階数**は古い数え方のまま残した。直すと、前に固定した計画と比べた時に、建物が同じでも階数が変わったと出るため。
- **BIM で確認を出す時の誓約書**（施行規則1条の3第1項3号の2）は、図書の一覧に行が無い。足すかどうか。

## 5. 開けなかった物

| # | 項目 | ファイルと行 | 条・号 | コードの値 | 本文の値 | 判定 | 本文 | 備考 |
|---|---|---|---|---|---|---|---|---|
| B80 | 部材の検定（令82・86・89条） | MemberCheck.cpp:256 | 平13国交告1024号 第一（座屈） | λ≦30 1、30＜λ≦100 1.3−0.01λ、λ＞100 3000/λ² | 読めた新旧対照表ではこの表が（略） | 開けなかった | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf)（絵・表で読んだ） | 同じ条文を書いた農林水産大臣・国土交通大臣の指定書（令和4年4月1日、maff chikusya-53.pdf 2頁）の表とは一致（長期 1.1/3・短期 2/3、100 超 3,000/λ²）。1024号そのものの本文は国交省の告示データベース・検索で見当たらなかった。コードも同じ断りを出している |
| B100 | 集成材・LVL（告示1024号） | BeamCheck.cpp:555 | 平13国交告1024号 第一 第二号イ | 集成材等の繊維方向の許容応力度 長期 1.1F/3（令89条と同じ式） | 読めた新旧対照表ではこの表が（略） | 開けなかった | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf)（絵・表で読んだ） | コードも同じ断りを文に出している。指定書（maff chikusya-53.pdf）の式とは合う |
| D16 | 様式 第四面7（延焼防止・準延焼防止建築物） | PermitApplication.cpp:111<br>PermitApplication.cpp:110<br>Schedules.cpp:5786 | 令136条の2第1号ロ・第2号ロ | 1号ロ＝延焼防止建築物、2号ロ＝準延焼防止建築物 | 様式の注意の本文は手元の施行規則の字に入っていない（別記様式は字で無い） | 開けなかった | [開く]()（絵・表で読んだ） | 号と名の対応は様式の注意 4⑧ による。読めていないので合う・違うを言わない。号そのものは令136条の2の本文と同じ |
| D49 | 告示225号の特定不燃材料の号 | FireEnvelope.cpp:452 | 平21国交告225号第1第1号（令4国交告599号附則2条） | 1400号 第1〜8・10・12・13・15〜18号 | 令2告示1593号の版は「第一号から第八号まで、第十号及び第十二号から第十七号まで」。令4告示599号の附則2条の本文は国交省の新旧対照表に無い（附則は施行日だけ） | 開けなかった | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001381500.pdf) | コードの字は二次資料で読んだと文に書いて有る。今の本文を官報で読む要が有る。判定には使わない（区分は人の入力） |
| E76 | 申請書の様式（今の版） | PermitApplication.cpp:819 | 規則 別記第二号様式（令和8年11月24日施行の版） | 令和8年11月1日施行の版の欄 | e-Gov の今の版の第二号様式は図のファイル名が空 | 開けなかった | [開く](https://laws.e-gov.go.jp/law/325M50004000040)（絵・表で読んだ） | 開けたのは 1 つ前の版（11月1日施行）だけ。11月24日施行の版（令和8年国交省令第88号）で欄や注意が変わったかは見ていない。図が出たら突き合わせる |

- 取れなかった PDF：`https://www.mlit.go.jp/common/001855615.pdf`、`https://www.mlit.go.jp/jutakukentiku/build/content/001390961.pdf`（別の一次の本文で照らした）。JIS A 3302-2000 の本文（静岡県の通知の引用で読んだ）。八雲町例規の「沿革」（町史で確かめた）。

## 6. 見切れなかった所

- 壁量・基礎の大きなファイルは、数字と条の番号を検索で拾って照らした。全部の行を読んではいない。告示1100号 第五・第六、令和元年691号 第二・第三、1460号 一の金物の中身、令49条は、コードに値が無いか一部だけ。
- 木材の Fcv・LVL の一部の等級、断熱材の λ の全部は、代表の行だけ。
- 防火：1432号、令和7年988〜991号・996・997号は、コードに値が無いので存在だけ。申請書 第四面 5・6 の選択肢は様式の図が開けず未確認。
- 省エネ：住宅版 Web プログラムの XML の一部の欄。10 m²・300 m² の線引きの判定はコードに無い。
- **判定そのものがコードに無い**：用途地域の用途の制限（法48条）、接道 2 m（法43条）、中間検査・完了検査の期限、既存の建物の緩和（法86条の7）、令144条の4（位置指定道路）、民法234条、景観法。値の間違いではなく、無い機能。
- 対象外（指示どおり）：県・市の条例、市町村の積雪の表。

## 7. 確かめた範囲

- **計算テスト済み**：`ctest -LE gui` 全 2,444 件、失敗 0（飛ばした 27 件は、前からある計測用・外のファイルが要る物）。例題 6 軒の前後の比べ（3 章）。Linux の手元だけで、CI は見ていない。
- **GUI 自動確認**：実行中（終わったら書き直す）。
- **Windows 実機確認（人の操作）**：していない。Windows（MSVC）でのビルドもしていない。

## 8. 満たす約束（docs/90）

- **B-05**（どこから見ても同じ物）：階数を 1 つの関数にまとめたので、工程の行・図面の字・申請書・条例の行が同じ階数を言う。
- **B-06**（階で考えられる）：架構のレベル・RFL・ロフトFL を階に数えない。
- **B-09**（人と AI が同じ言葉）：画面と AI の命令は同じ関数の答えを出す。命令の名前・引数は変えていない。


## 9. 全部の表

### 1. 壁量・四分割・N値・柱の小径

| # | 項目 | ファイルと行 | 条・号 | コードの値 | 本文の値 | 判定 | 本文 | 備考 |
|---|---|---|---|---|---|---|---|---|
| A1 | 壁量 分母 | assets/construction/timber/wall_tables.json:15<br>ConstructionWall.cpp:1382 | 昭56建告1100号 第三第1項一号 | Lw＝Ai·Co·Σwi/(0.0196·Afi) | Lw＝（Ai・Co・Σwi）/（0.0196・Afi） | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.9（告示の本文の式は絵）。国住指第147号 p.5 の式も同じ |
| A2 | 壁量 Co | assets/construction/timber/wall_tables.json:15<br>ConstructionWall.cpp:93 | 昭56建告1100号 第三第1項一号 | 通常0.2、指定区域0.3 | 0.2、令88条2項の指定区域は0.3 | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 告示の本文は 447号 p.9-10 |
| A3 | 壁量 固有周期 | assets/construction/timber/wall_tables.json:15<br>ConstructionWall.cpp:1374 | 昭55建告1793号 第二 | T＝0.03h（α＝1） | T＝h(0.02＋0.01α)。αは木造・鉄骨造の階の高さの比 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | 全階木造なのでα＝1。地階・1階RC等の混構造では過大側（対象外の範囲） |
| A4 | 壁量 Ai | ConstructionWall.cpp:1364 | 昭55建告1793号 第三 | Ai＝1+(1/√αi−αi)·2T/(1+3T) | 同じ式 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | 式は絵。手元の補足資料・マニュアルの式とも照らした |
| A5 | 壁量 積雪を足さない | ConstructionWall.cpp:1479<br>src/app/WallQuantityDialog.cpp:305 | 昭56建告1100号 第三第1項一号（令7国交告215号） | 既定で積雪を入れない。足すのは「法ではない」の選択 | Σwiは地震時に負担する固定荷重と積載荷重の和 | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001879919.pdf)（絵・表で読んだ） | 令7国交告215号の1100号改正の表で読んだ。147号 p.5 も「積雪荷重は含まない」 |
| A6 | 壁量 注意書き（積雪） | assets/construction/timber/wall_tables.json:68<br>ConstructionGuide.cpp:452 | 昭56建告1100号 第三第1項一号（令7国交告215号） | 案内の文：Σwi に多雪区域の積雪を含める | Σwiは固定荷重と積載荷重の和。積雪は含まない | **違う→直した** | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 計算は積雪を入れず正しい。get_construction_guide の壁量の節に出る文だけが逆。多雪区域でこの文のとおり weight_kn に積雪を入れると Lw が大きく出る（安全側だが法の値でない）。画面の説明（WallQuantityDialog の「積雪荷重も Σwi に足す」）とも食い違う。直し：「積雪は含めない」に |
| A7 | 風の係数 | assets/construction/timber/wall_tables.json:16<br>ConstructionWall.cpp:1505<br>src/app/WallQuantityDialog.cpp:276 | 昭56建告1100号 第三第1項二号の表 | 50、指定区域は50超75以下 | 指定区域 五〇を超え七五以下、その他 五〇 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.10 |
| A8 | 見付面積の控除 | ConstructionAssist.cpp:207<br>SheetNotes.cpp:736<br>SheetNotes.cpp:849<br>ほか 1 か所 | 昭56建告1100号 第三第1項二号 | 床面から1.35m以下を除く | 当該階の床面からの高さが一・三五メートル以下の部分を減じる | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.10 |
| A9 | 壁量の比較（≧） | ConstructionWall.cpp:1517 | 昭56建告1100号 第三第1項 | 存在≧max(地震,風) | 必要壁量以上 | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) |  |
| A10 | 準耐力壁等以外で1/2 | ConstructionWall.cpp:1523<br>Schedules.cpp:8565 | 昭56建告1100号 第三第1項一号 | 耐力壁だけで地震の必要壁量の1/2以上（脆性破壊なしを確かめた時は除く） | 準耐力壁等の割合は1/2以下 | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 告示の本文（447号 p.9）は地震の一号の「必要壁量」なので風の値とは比べない。コードも地震だけ |
| A11 | 床面積に小屋裏面積を足す | AtticStorage.cpp:415<br>src/app/help/05_architecture.md:296 | 昭56建告1100号 第三第2項 | a＝h/2.1×A、hは同じ階の最大の平均高さ | a＝(h/2.1)A。複数個の時hは最大の値 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.10（絵で式を確認） |
| A12 | 小屋裏面積を零にできる | AtticStorage.cpp:413 | 昭56建告1100号 第三第2項ただし書 | その階の物置等の合計が床面積の1/8以下なら0 | 水平投影面積がその存する階の床面積の八分の一以下なら零とできる | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.10。「以下」は同じ。複数個は合計で比べるので安全側 |
| A13 | 旧1351号の廃止 | AtticStorage.cpp:36 | 令6国交告447号 附則2条 | 1351号は廃止、1100号へ | 1351号・1352号を廃止し1100号へ | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) |  |
| A14 | 四分割 側端部分 | ConstructionWall.cpp:219 | 昭56建告1100号 第四一号 | 両端から1/4 | 両端からそれぞれ四分の一の部分 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.11 |
| A15 | 四分割 壁率比 | ConstructionWall.cpp:415 | 昭56建告1100号 第四三号 | 壁率比0.5以上 | いずれも〇・五以上 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.11 |
| A16 | 四分割 充足率1超の除外 | ConstructionWall.cpp:412 | 昭56建告1100号 第四三号ただし書 | 両方が1を超える時は比を見ない | 壁量充足率がいずれも一を超える場合はこの限りでない | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.11。「超える」でコードも > |
| A17 | 四分割 偏心率のただし書 | ConstructionWall.cpp:178 | 昭56建告1100号 第四ただし書 | 各階両方向の偏心率0.3以下で除外 | 令82条の6第二号ロ、偏心率が〇・三以下 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.11。偏心率は人の計算の入力 |
| A18 | 四分割 1352号から移行 | ConstructionWall.cpp:816<br>ConstructionWall.cpp:1624 | 令6国交告447号 | 今は1100号第四 | 1352号は廃止、1100号へ | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) |  |
| A19 | 四分割 側端部分に足す小屋裏面積 | AtticStorage.cpp:196<br>src/app/RebarLoftDialogs.cpp:446 | 昭56建告1100号 第四一号 | 既定は側端部分に掛かる分だけの小屋裏面積。whole で階全体の a | 側端部分の床面積（小屋裏物置等がある時は「当該階の床面積に第三第二項の小屋裏面積を加えた面積」） | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.11-12。字のままなら各側端部分に a 全体（階の床面積まで）を足す。既定の読みは側端の必要壁量が小さくなり、物置のある側と無い側の壁率比・充足率が変わる。コードに持ち主の決定（2026-12-05）と切替がある。確認検査機関に合わせる旨を図に出すのがよい |
| A20 | 倍率 土塗壁・木ずり片面 | assets/construction/timber/wall_tables.json:31<br>assets/construction/timber/wall_tables.json:32 | 昭56建告1100号 別表第一(一) | 0.5 | 〇・五 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.12 |
| A21 | 倍率 木ずり両面・1.5×9筋かい・径9鉄筋 | assets/construction/timber/wall_tables.json:27<br>assets/construction/timber/wall_tables.json:33<br>assets/construction/timber/wall_tables.json:43 | 昭56建告1100号 別表第一(二) | 1.0 | 一 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.13 |
| A22 | 倍率 3×9筋かい | assets/construction/timber/wall_tables.json:18 | 昭56建告1100号 別表第一(三) | 1.5 | 一・五 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.13 |
| A23 | 倍率 4.5×9筋かい | assets/construction/timber/wall_tables.json:19 | 昭56建告1100号 別表第一(四) | 2.0 | 二 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.13 |
| A24 | 倍率 9cm角筋かい | assets/construction/timber/wall_tables.json:20 | 昭56建告1100号 別表第一(五) | 3.0 | 三 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.13 |
| A25 | 倍率 たすき掛け | assets/construction/timber/wall_tables.json:21<br>assets/construction/timber/wall_tables.json:28<br>assets/construction/timber/wall_tables.json:29<br>ほか 2 か所 | 昭56建告1100号 別表第一(六) | それぞれ2倍（4、2、3、2）、9cm角は5 | 二倍。(五)項は五 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.13 |
| A26 | 面材の倍率・材料・くぎ (一) | assets/construction/timber/wall_tables.json:26<br>assets/construction/timber/bearing_walls.json:198 | 昭56建告1100号 別表第二(一) | 構造用パーティクルボード・構造用MDF・N50/NZ50・外周75mm以下 倍率 4.3 | 倍率 4.3。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A27 | 面材の倍率・材料・くぎ (二) | assets/construction/timber/wall_tables.json:24<br>assets/construction/timber/bearing_walls.json:219 | 昭56建告1100号 別表第二(二) | 構造用合板 9mm以上・CN50/CNZ50・外周75mm以下 倍率 3.7 | 倍率 3.7。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A28 | 面材の倍率・材料・くぎ (三) | assets/construction/timber/wall_tables.json:25<br>assets/construction/timber/bearing_walls.json:244 | 昭56建告1100号 別表第二(三) | 構造用パネル 9mm以上・N50/NZ50・外周75mm以下 倍率 3.7 | 倍率 3.7。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A29 | 面材の倍率・材料・くぎ (四) | assets/construction/timber/wall_tables.json:22<br>assets/construction/timber/bearing_walls.json:262 | 昭56建告1100号 別表第二(四) | 構造用合板・N50/NZ50・150mm以下 倍率 2.5 | 倍率 2.5。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A30 | 面材の倍率・材料・くぎ (五) | assets/construction/timber/wall_tables.json:23<br>assets/construction/timber/bearing_walls.json:290 | 昭56建告1100号 別表第二(五) | パーティクルボード・構造用パネル等・N50/NZ50・150mm以下 倍率 2.5 | 倍率 2.5。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A31 | 面材の倍率・材料・くぎ (六) | assets/construction/timber/wall_tables.json:34<br>assets/construction/timber/bearing_walls.json:321 | 昭56建告1100号 別表第二(六) | ハードボード 5mm以上・N50/NZ50・150mm以下 倍率 2 | 倍率 2。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A32 | 面材の倍率・材料・くぎ (七) | assets/construction/timber/wall_tables.json:35<br>assets/construction/timber/bearing_walls.json:346 | 昭56建告1100号 別表第二(七) | 硬質木片セメント板 12mm以上・N50/NZ50・150mm以下 倍率 2 | 倍率 2。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A33 | 面材の倍率・材料・くぎ (八) | assets/construction/timber/wall_tables.json:36<br>assets/construction/timber/bearing_walls.json:370 | 昭56建告1100号 別表第二(八) | 炭酸マグネシウム板 12mm以上・GNF40/GNC40・150mm以下 倍率 2 | 倍率 2。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A34 | 面材の倍率・材料・くぎ (九) | assets/construction/timber/wall_tables.json:37<br>assets/construction/timber/bearing_walls.json:390 | 昭56建告1100号 別表第二(九) | パルプセメント板 8mm以上・GNF40/GNC40・150mm以下 倍率 1.5 | 倍率 1.5。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A35 | 面材の倍率・材料・くぎ (十) | assets/construction/timber/wall_tables.json:38<br>assets/construction/timber/bearing_walls.json:410 | 昭56建告1100号 別表第二(十) | 構造用せっこうボードA種 12mm以上・GNF40/GNC40/WSN/DTSN・150mm以下 倍率 1.7 | 倍率 1.7。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A36 | 面材の倍率・材料・くぎ (十一) | assets/construction/timber/wall_tables.json:39<br>assets/construction/timber/bearing_walls.json:433 | 昭56建告1100号 別表第二(十一) | 構造用せっこうボードB種 12mm以上・GNF40/GNC40/WSN/DTSN・150mm以下 倍率 1.2 | 倍率 1.2。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A37 | 面材の倍率・材料・くぎ (十二) | assets/construction/timber/wall_tables.json:40<br>assets/construction/timber/bearing_walls.json:456 | 昭56建告1100号 別表第二(十二) | せっこうボード・強化せっこうボード 12mm以上・GNF40/GNC40/WSN/DTSN・150mm以下 倍率 0.9 | 倍率 0.9。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A38 | 面材の倍率・材料・くぎ (十三) | assets/construction/timber/wall_tables.json:41<br>assets/construction/timber/bearing_walls.json:486 | 昭56建告1100号 別表第二(十三) | シージングボード 12mm以上・SN40・外周100mm以下 倍率 1.0 | 倍率 1.0。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A39 | 面材の倍率・材料・くぎ (十四) | assets/construction/timber/wall_tables.json:42<br>assets/construction/timber/bearing_walls.json:505 | 昭56建告1100号 別表第二(十四) | ラスシート・N38/NZ38・150mm以下 倍率 1.0 | 倍率 1.0。材料・厚さ・くぎ・間隔も同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.14-19。bearing_walls.json の材料・厚さ・くぎ・間隔の上限（panelProblems が使う）も照らした |
| A40 | 倍率 胴縁 | assets/construction/timber/wall_tables.json:45 | 昭56建告1100号 第一第三号・第二第三号 | 0.5（胴縁1.5×4.5cm、31cm以下、N32/NZ32 15cm以下） | 〇・五、同じ寸法 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.3・p.7 |
| A41 | 真壁 受け材 shinkabe_pb_mdf_n50_75 | assets/construction/timber/wall_tables.json:46 | 昭56建告1100号 別表第三(一)項 は欄 | 倍率 4.0 | 倍率 4.0 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A42 | 真壁 受け材 shinkabe_plywood_cn50_75_9 | assets/construction/timber/wall_tables.json:47 | 昭56建告1100号 別表第三(二)項 は欄 | 倍率 3.3 | 倍率 3.3 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A43 | 真壁 受け材 shinkabe_osb_n50_75_9 | assets/construction/timber/wall_tables.json:48 | 昭56建告1100号 別表第三(三)項 は欄 | 倍率 3.3 | 倍率 3.3 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A44 | 真壁 受け材 shinkabe_plywood_n50_150 | assets/construction/timber/wall_tables.json:49 | 昭56建告1100号 別表第三(四)項 は欄 | 倍率 2.5 | 倍率 2.5 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A45 | 真壁 受け材 shinkabe_particleboard_n50_150 | assets/construction/timber/wall_tables.json:50 | 昭56建告1100号 別表第三(五)項 は欄 | 倍率 2.5 | 倍率 2.5 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A46 | 真壁 受け材 shinkabe_pb_mdf_n50_150 | assets/construction/timber/wall_tables.json:51 | 昭56建告1100号 別表第三(六)項 は欄 | 倍率 2.5 | 倍率 2.5 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A47 | 真壁 受け材 shinkabe_lath_board_gnf32_150 | assets/construction/timber/wall_tables.json:52 | 昭56建告1100号 別表第三(七)項 は欄 | 倍率 1.5 | 倍率 1.5 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A48 | 真壁 受け材 shinkabe_gypsum_a_150 | assets/construction/timber/wall_tables.json:53 | 昭56建告1100号 別表第三(八)項 は欄 | 倍率 1.5 | 倍率 1.5 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A49 | 真壁 受け材 shinkabe_gypsum_b_150 | assets/construction/timber/wall_tables.json:54 | 昭56建告1100号 別表第三(九)項 は欄 | 倍率 1.3 | 倍率 1.3 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A50 | 真壁 受け材 shinkabe_gypsum_board_150 | assets/construction/timber/wall_tables.json:55 | 昭56建告1100号 別表第三(十)項 は欄 | 倍率 1.0 | 倍率 1.0 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A51 | 真壁 貫 nuki_plywood_n50_150 | assets/construction/timber/wall_tables.json:56 | 昭56建告1100号 別表第三(四)項 に欄 | 倍率 1.5 | 倍率 1.5 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A52 | 真壁 貫 nuki_particleboard_n50_150 | assets/construction/timber/wall_tables.json:57 | 昭56建告1100号 別表第三(五)項 に欄 | 倍率 1.5 | 倍率 1.5 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A53 | 真壁 貫 nuki_lath_board_gnf32_150 | assets/construction/timber/wall_tables.json:58 | 昭56建告1100号 別表第三(七)項 に欄 | 倍率 1.0 | 倍率 1.0 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A54 | 真壁 貫 nuki_gypsum_a_150 | assets/construction/timber/wall_tables.json:59 | 昭56建告1100号 別表第三(八)項 に欄 | 倍率 0.8 | 倍率 0.8 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A55 | 真壁 貫 nuki_gypsum_b_150 | assets/construction/timber/wall_tables.json:60 | 昭56建告1100号 別表第三(九)項 に欄 | 倍率 0.7 | 倍率 0.7 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A56 | 真壁 貫 nuki_gypsum_board_150 | assets/construction/timber/wall_tables.json:61 | 昭56建告1100号 別表第三(十)項 に欄 | 倍率 0.5 | 倍率 0.5 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.19-24（倍率は絵で確認） |
| A57 | 倍率 土塗壁 第七号 | assets/construction/timber/wall_tables.json:62<br>assets/construction/timber/wall_tables.json:63<br>assets/construction/timber/wall_tables.json:64 | 昭56建告1100号 第一第七号・別表第五 | 両面7cm以上1.5、両面5.5cm以上1.0、片面5.5cm以上1.0 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。別表第五は447号で略＝改正前の別表第四。その表は 201703/00006627.pdf で読んだ |
| A58 | 床勝ちの受け材（別表第四） | assets/construction/timber/bearing_walls.json:552<br>ConstructionWall.cpp:1089 | 昭56建告1100号 第一第六号・別表第四 | 受け材3×4cm（(一)〜(三)6cm）、くぎ12/20/30cm、倍率4.3・3.7・3.7・2.5・2.5・1.6・1.0・0.9 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.5、pp.24-27（(六)1.6・(七)1.0は絵で確認） |
| A59 | 筋かい高さ3.2m超の低減 | ConstructionWall.cpp:968<br>ConstructionWall.cpp:959 | 昭56建告1100号 別表第一 注二 | 3.2m超は min(1,3.5·Ld/Ho)、柱間の距離 | αh＝3.5×Ld／Ho、1を超える時は1 | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 447号 p.13（絵で式を確認） |
| A60 | 併用の上限7 | ConstructionWall.cpp:988<br>assets/construction/timber/bearing_walls.json:195 | 昭56建告1100号 第二第十三号 | 和、7を超える時は7 | 和が7を超える時は7 | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 447号 p.8。高さの低減は筋かいの分だけに掛ける |
| A61 | 併用の条項の番号 | src/app/WallQuantityDialog.cpp:390<br>src/app/help/05_architecture.md:414<br>BearingWall.cpp:465 | 昭56建告1100号 第二第十三号 | 画面・案内・断りの文が「告示1100号 第三」 | 倍率の和と上限7は第二第十三号、併用できる組は第一第十三号・別表第十一。第三は必要壁量 | **違う→直した** | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.7-8、30。値は合う、番号だけ違う。bearing_walls.json と CommandApi の kind2 の説明は「第二第十三号」で、所によって食い違う。直し：「告示1100号 第二第十三号」（組の断りは「第一第十三号・別表第十一」） |
| A62 | 併用できる組（第七号の土塗壁＋筋かい） | ConstructionWall.cpp:930<br>BearingWall.cpp:464 | 昭56建告1100号 第一第十三号・別表第十一 | 筋かい1つ＋面材等1つなら何でも併用と認める | 別表第十一(二)：第七号・第十号の壁と組めるのは第二号・第三号の壁、別表第一(一)の木ずり、(二)の両面木ずりだけ。(一)(三)(四)にも第七号＋筋かいの組は無い | **違う→直した** | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.30-32（別表第十二・十三にも筋かいと第七号だけの組は無い）。入力 spec=brace_45x90・spec2=mud_wall_both_70 で 2.0+1.5=3.5、mud_wall_both_55 で 3.0 と数え、存在壁量が過大（危険側）。別表第一(一)の土塗壁0.5＋筋かい（mud_wall）は(四)で認められるので合う。直し：notice_item 7 の行と筋かいの組は未評価にし理由を出す |
| A63 | 併用 面材どうし | ConstructionWall.cpp:932 | 昭56建告1100号 別表第十一(一) | 面材＋面材、3つ以上の併用は受けない | 第二〜六号の壁どうし、3つ・4つの組も認める | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。pp.30-33。数えない側＝安全側。docs/lanes/smallfix3.md に「今は断る」と書いて有る |
| A64 | 準耐力壁等 面材0.6 | ConstructionWall.cpp:900<br>src/app/WallQuantityDialog.cpp:104 | 昭56建告1100号 別表第十(一) | 0.6×(は)欄×高さ/横架材間内法 | 0.6×基準倍率×高さの合計/内法 | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 447号 p.28-29 |
| A65 | 準耐力壁等 木ずり0.5・両面2倍・和 | ConstructionWall.cpp:901<br>Schedules.cpp:8503 | 昭56建告1100号 別表第十(二)(三)(四) | 0.5×高さ/内法、両面2倍、和 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.29-30 |
| A66 | 準耐力壁等 高さ36cm | ConstructionWall.cpp:904 | 昭56建告1100号 別表第十(一)(二) | 上下に離した時もそれぞれ36cm以上 | 高さ三十六センチメートル以上。上下に離して同じ壁を設けた場合は高さの和 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.28-30。一つずつ36cmを求めるので、和で足りる読みより安全側 |
| A67 | 準耐力壁等 8/10と2m | ConstructionWall.cpp:906<br>ConstructionWall.cpp:909 | 昭56建告1100号 別表第十(一) | 内法の8/10未満は柱間2m以下、両側に8/10以上の壁の連続 | 十分の八未満は柱の距離二メートル以下、両端の柱に連続した同じ壁 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.29。木ずり(二)にも同じ条件（㈡項において同じ） |
| A68 | 準耐力壁等 使える面材 | ConstructionWall.cpp:896<br>src/app/WallQuantityDialog.cpp:145 | 昭56建告1100号 別表第十(一) | 別表第二(四)(五)(十二)だけ、(十二)は0.9 | 別表第二㈣項、㈤項又は十二項 | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.28 |
| A69 | 準耐力壁等 (四)(五)の基準倍率 | ConstructionWall.cpp:897<br>ConstructionWall.cpp:740 | 昭56建告1100号 別表第十(一)・別表第二(四)(五) | (十二)だけ0.9と照らす。(四)(五)は入れた値（7以下）をそのまま使う | (四)(五)の(は)欄はどちらも二・五だけ | **違う→直した** | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.15-16・28。入力 table2_item=4 で base_ratio 3.7（(二)項の値）と入れると 0.6×3.7＝2.22（内法いっぱい）になり、正しい1.5を超えて数える（危険側）。2.5 と入れれば合う。直し：(四)(五)も2.5と違えば理由を出すか、値を項から自動で入れる |
| A70 | 準耐力壁等 幅90cm | ConstructionWall.cpp:919<br>src/app/WallQuantityDialog.cpp:107 | 国住指第147号 第4 2(1) | 90cm未満は注意だけ | 幅90cm以上（垂れ壁・腰壁は2m以下） | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 告示の本文に90cmは無い（447号 p.28-30）事も合う |
| A71 | 柱の小径の式 | ColumnCheck.cpp:291<br>src/app/WallQuantityDialog.cpp:444 | 平12建告1349号 第一第1項 | de/l＝0.027＋22.5Wd/l²（Wd N/㎡） | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 告示の本文は447号 p.36（絵） |
| A72 | 座屈の理論式 | ColumnCheck.cpp:185<br>ColumnCheck.cpp:187<br>ColumnCheck.cpp:189 | 国住指第147号 第2 2(1) | 3つの範囲の式、境 1/8.66・1/28.87 | 同じ式。3つ目の範囲の字は 1/28.77 | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf)（絵・表で読んだ） | p.2-3 を絵で確認。境の字の違い（28.87と28.77）はコードが表の注で断っている |
| A73 | 柱 13.5cm | ColumnCheck.cpp:522<br>ColumnCheck.cpp:509 | 令43条2項 | 地階を除く階数が2を超える時1階の柱13.5cm未満は規定外 | 2を超える、13.5cmを下回らない | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | ただし書（緊結＋計算）は人の判断 |
| A74 | 柱の欠き取り | ColumnCheck.cpp:540<br>SubmissionSet.cpp:377 | 令43条4項 | 所要断面積の1/3 | 1/3以上は補強 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 実際の欠き取りは形に無く人の確かめ |
| A75 | 隅柱は通し柱 | SubmissionSet.cpp:380<br>ConstructionFrame.cpp:1451<br>src/app/TimberFrameDialog.cpp:365 | 令43条5項 | 2階以上の隅柱は通し柱か同等以上の補強 | 同じ、ただし書で同等以上の補強 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 「準ずる柱」は未評価と書いて有る |
| A76 | 有効細長比 | ColumnCheck.cpp:321<br>SubmissionSet.cpp:387 | 令43条6項 | 150以下 | 150以下 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| A77 | 土台の規定の番号 | SubmissionSet.cpp:338<br>SubmissionSet.cpp:343 | 令42条1項・2項 | 1項 土台、2項 緊結 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 平家50㎡以内の除外・足固めは出さない（要確認の側） |
| A78 | 横架材の欠込み | SubmissionSet.cpp:395 | 令44条 | 人の入力の行 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| A79 | 筋かいの断面・欠込みの番号 | SubmissionSet.cpp:400<br>SubmissionSet.cpp:402<br>assets/construction/timber/checks.json:288 | 令45条1・2・4項 | 条項の番号 | 1項 引張、2項 圧縮、4項 欠込み・たすき掛けのただし書 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| A80 | 筋かいの端の緊結 | ConstructionCheck.cpp:1667<br>SubmissionSet.cpp:408<br>assets/construction/timber/checks.json:89 | 令45条3項 | 両端を柱か横架材に緊結、一方は柱と横架材の仕口 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| A81 | 筋かいの端 1460号一号 | ConstructionCheck.cpp:1678 | 平12建告1460号 一号 | 片端に柱が無ければ不合格 | ロ・ハ・ニは柱と横架材の両方に留める | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf) | イ・ホ（鉄筋、9cm角）は「柱又は横架材」。ホの筋かいでも一方だけ柱が無い時に不合格となるのは字より厳しい側（一号の「同等以上」も見ない）。別表第一 注一は両端とも仕口か周辺を求めるので、倍率を取る耐力壁としては合う |
| A82 | 水平構面 691号一 | ConstructionCheck.cpp:1153<br>ConstructionFrame.cpp:3024 | 平28国交告691号 一 | 隅角に火打ち材 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006586.pdf) | 令5・令6・令7の改正でも一号は（略） |
| A83 | 水平構面 691号二 | ConstructionCheck.cpp:1118<br>ConstructionCheck.cpp:1119 | 平28国交告691号 二 | 根太等500以下、厚30・幅180以上、N90 60以下 | 同じ | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001598636.pdf) | 判定はせず未評価の文。二号イ（階数二以下）・ハの耐力壁線の間隔は触れていないが、同等以上は照らせないと書いて有る |
| A84 | 振れ止め | ConstructionCheck.cpp:1197<br>SubmissionSet.cpp:416 | 令46条3項 | 小屋組に振れ止め（寸法の決まり無し） | 同じ、構造計算のただし書 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| A85 | 691号三号ホ 600mm | ConstructionCheck.cpp:1298<br>ConstructionCheck.cpp:1308<br>ConstructionFrame.cpp:5172<br>ほか 2 か所 | 平28国交告691号 三号ホ（令5国交告229号） | 600を超える時 小屋貫27×105か桁行筋かい15×90・N50 2本以上 | 600mmを超える場合、厚27・幅105以上／厚15・幅90以上・N50二本以上 | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001598636.pdf) | 三号のほかの条件（はり8m以下、たるきN75、切妻、壁量の割合など）はこの検査で見ず、三号で作ると人が選んだ時だけホを判定 |
| A86 | N値 表3-14 | ConstructionNValue.cpp:28<br>ConstructionNValue.cpp:31<br>ConstructionNValue.cpp:37 | 審査マニュアル第3版 表3-14（1460号 二号ただし書ロの計算法） | 筋かいの補正値 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001845811.pdf)（絵・表で読んだ） | 印刷 p.102（PDF 108頁）を絵で全セル照らした |
| A87 | N値の式の係数 | ConstructionNValue.cpp:639<br>ConstructionNValue.cpp:649<br>ConstructionNValue.cpp:144 | 審査マニュアル第3版 pp.100-102 | B 0.8/0.5、L 0.4/0.6（1.0/1.6）、H/2.7（3.2m以下は2.7） | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001845811.pdf)（絵・表で読んだ） | 印刷 pp.100-102（8585〜8800行）で読んだ |
| A88 | 接合のN値の上限 | ConstructionNValue.cpp:48<br>ConstructionNValue.cpp:56 | 審査マニュアル第3版 使用金物一覧 10-11 | 0・0.65・1.0・1.4・1.6・1.8・2.8・3.7・4.7・5.6 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001845811.pdf) |  |
| A89 | (い)の接合の字 | ConstructionNValue.cpp:47 | 平12建告1460号 表三(い) | 短ほぞ差し及びかすがい打ち（両方） | 短ほぞ差し、かすがい打ち「又は」同等以上 | 2 通り（変えない） | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf) | 審査マニュアルの使用金物一覧は「短ほぞ差し及びかすがい打ち」。告示の字は並べて挙げる形で、どちらか一方でもよいと読める。コードはマニュアルの字＝厳しい側。N値と記号の答えは変わらず、図に出る名だけ |
| A90 | 柱頭柱脚 表一・表二の道 | ConstructionNValue.cpp:730<br>ConstructionJointTable.cpp:157 | 平12建告1460号 二号イ | 横架材の上端間3.2m以下の時だけ表一・表二 | 3.2m超は表によれずN値計算 | 合う | [開く](https://www.mlit.go.jp/common/001752270.pdf) | 告示の本文は447号 p.38-39。表の全セルは201703/00006504.pdf と照らして合う |
| A91 | 表一・表二の「構造用合板等」 | ConstructionJointTable.cpp:115 | 平12建告1460号 二号イ 表一・表二 | 別表第二(四)(五)項の面材だけが行に当たる | 別表第二㈣項（又は㈤項） | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001754982.pdf) | 令6国交告1005号の改正後の字と同じ番号。(五)項は平30国交告490号の表（字は略の所が有り、(四)の改正だけを1005号で確認） |
| A92 | その他の継手仕口 | ConstructionCheck.cpp:1223<br>assets/construction/timber/checks.json:269 | 令47条1項・平12建告1460号 三号 | 緊結の方法の入力が要る | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf) |  |
| A93 | 面材の継手の位置 | ConstructionCheck.cpp:1865<br>assets/construction/timber/checks.json:101 | 昭56建告1100号 第一第二号 | 継手は柱・間柱・横架材・胴つなぎ等の上 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。p.3 |
| A94 | 令46条4項・令47条の番号 | SubmissionSet.cpp:429<br>SubmissionSet.cpp:431<br>DrawingSetCheck.cpp:1408 | 令46条4項 | 条項の番号、見付面積は告示1100号第三第1項二号 | 同じ（表一〜三は廃止、告示へ） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 階数1かつ50㎡以下は4項が掛からない。アプリはその時も比べる（安全側） |
| A95 | 有効倍率の端数 | src/app/WallQuantityDialog.cpp:289 | 令46条4項・昭56建告1100号 | 切り捨て（既定）か四捨五入。決まりは無いと書く | 端数の決まりは本文に無い | 合う | [開く](https://www.mlit.go.jp/common/001746169.pdf)（絵・表で読んだ） | 447号 新旧対照表を絵・取り出した文字で読んだ。第二・第三（pp.7-10）に端数の字が無い事を見た。四捨五入を選ぶと最大0.005倍だけ多く数える |

### 2. 基礎・地盤・地震力・風圧力・部材の検定

| # | 項目 | ファイルと行 | 条・号 | コードの値 | 本文の値 | 判定 | 本文 | 備考 |
|---|---|---|---|---|---|---|---|---|
| B1 | 基礎（告示1347号） | FoundationGround.cpp:617 | 平12建告1347号 第一 第1項 | 20 未満は基礎ぐい、20 以上 30 未満は基礎ぐい・べた基礎、30 以上は布基礎も可（≧20・≧30 で判定） | 20 未満／20 以上 30 未満／30 以上の 3 区分 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) | 第1項の適用除外（あずまや・10㎡以内の物置など）は令和7年告示215号で第5項へ移った。コードは除外を判定していない（規定外側に出る安全側。別棟の物置などは人が読む） |
| B2 | 基礎（告示1347号） | FoundationGround.cpp:623 | 平12建告1347号 第一 第3項三号 | 立上りの厚さ 120 mm 以上 | 12 cm 以上 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B3 | 基礎（告示1347号） | FoundationGround.cpp:626<br>ConstructionFrame.cpp:277<br>src/app/WallFrameUi.cpp:102 | 平12建告1347号 第一 第3項三号（布は第4項一号） | 立上りの地上部分の高さ 300 mm 以上 | 30 cm 以上 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B4 | 基礎（告示1347号） | FoundationGround.cpp:630 | 平12建告1347号 第一 第3項三号・第4項一号 | 底盤の厚さ べた 120 mm・布 150 mm 以上 | べた 12 cm・布 15 cm 以上 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B5 | 基礎（告示1347号） | FoundationGround.cpp:633 | 平12建告1347号 第一 第3項四号・第4項一号 | 根入れ べた 120 mm・布 240 mm 以上、凍結深度より深く（良好な地盤に達する場合を除く） | べた 12 cm・布 24 cm 以上 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) | 「密実で良好な地盤に達したもの」の除外は文で断っている |
| B6 | 基礎（告示1347号） | FoundationGround.cpp:659<br>FoundationGround.cpp:660<br>FoundationGround.cpp:661 | 平12建告1347号 第一 第4項二号の表 | 木造等：70 以上 18/24 cm、50 以上 70 未満 24/36、30 以上 50 未満 30/45（平家／二階建て） | 同じ（18・24／24・36／30・45 cm） | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B7 | 基礎（告示1347号） | FoundationGround.cpp:651<br>FoundationGround.cpp:666<br>FoundationGround.cpp:549 | 平12建告1347号 第一 第4項二号 ただし書 | 布基礎なら、杭（基礎ぐい）のある計画でも底盤の幅を表と比べ、足りなければ規定外。30 kN/m² 未満は「布基礎にできません・規定外」 | 基礎ぐいを用いた構造なら底盤の幅の表は当たらない | **違う→直した** | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) | 基礎の計画に杭（foundation_piles）が付き、布基礎で、(1) 長期許容応力度が 30 kN/m² 未満、又は (2) 底盤の幅が表に足りない時に、「底盤の幅」の行が「規定外」と誤って出る（同じ表の「種類」の行は杭を見て「規定内」なので食い違う）。厳しい側の誤り。直し：この if の中で piles（549 行）がある時は「第4項二号ただし書：基礎ぐいを用いた構造は対象外」とする |
| B8 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:35<br>FoundationRebar.cpp:36<br>FoundationRebar.cpp:321 | 平12建告1347号 第一 第3項五号（令6国交告1005号で旧五号イ） | 主筋 径12 mm 以上の異形鉄筋を上端・下部の底盤に各1本以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001754982.pdf) |  |
| B9 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:37 | 平12建告1347号 第一 第3項六号（旧五号ロ） | 縦筋 径9 mm 以上 @30 cm 以下 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B10 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:38 | 平12建告1347号 第一 第3項七号（旧五号ハ） | 底盤の補強筋 径9 mm 以上 縦横 @30 cm 以下 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B11 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:40 | 平12建告1347号 第一 第3項八号（旧五号ニ） | 換気口の周辺に径9 mm 以上の補強筋 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B12 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:39<br>FoundationRebar.cpp:345 | 平12建告1347号 第一 第4項三号 | 底盤の幅が 24 cm を超える時、径9 mm 以上 @30 cm 以下＋両端の径9 mm 以上と緊結 | 同じ（「超える」） | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B13 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:395 | 令79条1項 | かぶり 立上り 4 cm・基礎 6 cm 以上（参考の行） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 捨コンクリートを除く、はコードの文に無いが、入力は底盤のかぶりなので値に影響しない |
| B14 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:378<br>GroundStress.cpp:534 | 令74条1項一号 | 四週圧縮強度 12 N/mm² 以上（参考） | 12（軽量骨材 9）以上 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B15 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:400 | 令73条2項 | 重ね長さ 25 倍・その他 40 倍以上（参考） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B16 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:405 | 令73条3項 | はりの引張鉄筋の定着 40 倍以上（参考） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B17 | 基礎の配筋（告示1347号・令） | FoundationRebar.cpp:44 | 令6国交告1005号 第四条 | 旧五号イ〜ニ → 五〜八号（令和7年4月1日施行） | 五号〜八号に分かれた | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001754982.pdf) |  |
| B18 | 基礎ぐい | FoundationPiles.cpp:296 | 平12建告1347号 第一 第2項三号ニ | 鋼管ぐいの肉厚 6 mm 以上かつ径の 1/100 以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B19 | 基礎ぐい | FoundationPiles.cpp:284 | 平12建告1347号 第一 第2項二号 | 木造の土台の下に一体の鉄筋コンクリート造の基礎ばり（平家で延べ 50 ㎡以下を除く） | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |  |
| B20 | 基礎ぐい | FoundationPiles.cpp:373 | 令38条5項 | 打撃・圧力・振動で設ける基礎ぐいに当たる／回転貫入は要確認 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 回転貫入を「圧力」と見るかは断って要確認にしている |
| B21 | 基礎ぐい | FoundationPiles.cpp:394 | 令38条2項 | 異なる構造方法の基礎の併用は要確認 | 併用の禁止（4項の構造計算なら適用しない） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 4項の除外はこの行の文に無いが「要確認」で止めている |
| B22 | 基礎ぐい | FoundationPiles.cpp:400 | 法6条の4第1項三号・規則1条の3第5項二号 | 新3号で建築士の設計なら杭の図書の添付を要しない | 同じ（表二は令10条三号・四号の規定に係る図書） | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| B23 | 基礎ぐい | FoundationPiles.cpp:413 | 規則1条の3第1項一号イ(2) | 仕様規定の木造では基礎伏図は添えない | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| B24 | 基礎ぐい | FoundationPiles.cpp:215 | 平12建告1347号 改正 | 出典の文：令和6年の改正の告示本文は未確認 | 令6国交告1005号 第四条の新旧対照表（001754982）で第一の第3項・第4項だけが変わり、第2項（杭）は変わらない | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001754982.pdf) | 値は合う。「未確認」「1113号の本文は未読」は、同じアプリの FoundationGround・GroundStress が本文を読んだ今は古い断り。直すなら 001754982 と ktr 000710706 を出典に入れる |
| B25 | 地盤の許容応力度 | FoundationGround.cpp:397<br>GroundStress.cpp:368 | 平13国交告1113号 第2(3)項 | 長期 qa＝30＋0.6Nsw | 同じ | 合う | [開く](https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf) |  |
| B26 | 地盤の許容応力度 | FoundationGround.cpp:385 | 平13国交告1113号 Nsw の定め | Nsw は 150 を上限に、底から下方 2 m 以内の平均 | 150 を超える場合は 150、2 m 以内の平均 | 合う | [開く](https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf) |  |
| B27 | 地盤の許容応力度 | FoundationGround.cpp:350<br>FoundationGround.cpp:351<br>src/app/StructureInputsDialog.cpp:227 | 平13国交告1113号 第2 ただし書 | 底から 2 m 以内 1 kN 以下、2 m を超え 5 m 以内 500 N 以下の自沈 | 同じ（1 kN 以下・500 N 以下） | 合う | [開く](https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf) | 試験の名は令6告示1005号 第八条で「スクリューウエイト貫入試験」。コードの名は新しい方 |
| B28 | 地盤の許容応力度 | GroundStress.cpp:444 | 平13国交告1113号 第2 ただし書 | 液状化のおそれがある地盤でも、自沈層が無ければ沈下の検討は「該当なし」 | 「液状化するおそれのある地盤の場合又は(3)項の式を用いる場合において、…自沈する層が存在する場合にあっては」 | 2 通り（変えない） | [開く](https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf) | 「液状化のおそれのある地盤の場合」に自沈層の条件が掛かる（コードの読み）か、液状化のおそれだけで沈下等の検討が要るか。文の上ではコードの読みが素直。別の読みでは、液状化のおそれ「あり」・自沈層なしで沈下の検討の行が「該当なし」でなく検討要になる。液状化の行は別に「要確認」を出すので影響は小さい |
| B29 | 地盤の許容応力度 | GroundStress.cpp:40<br>GroundStress.cpp:41<br>GroundStress.cpp:42 | 令93条の表 | 岩盤1000・固結した砂500・土丹盤300・密実な礫層300・密実な砂質200・砂質（液状化なし）50・堅い粘土質100・粘土質20・堅いローム100・ローム50、短期 2 倍 | 10 行とも同じ・短期は 2 倍 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B30 | 地盤の許容応力度 | GroundStress.cpp:47 | 平13国交告1113号 第2(1)項の表 | 支持力係数 Nc・Nγ・Nq（φ 0〜40° の 10 点、間は直線補間、40° 以上は 40° の値） | Nc 5.1〜75.3、Nγ 0〜93.7、Nq 1.0〜64.2 で同じ | 合う | [開く](https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf) |  |
| B31 | 地盤の許容応力度 | GroundStress.cpp:319 | 平13国交告1113号 第2(1)項 | α 円 1.2・その他 1.0＋0.2B/L、β 円 0.3・その他 0.5−0.2B/L、長期 1/3・短期 2/3、θ＞φ は φ | 同じ | 合う | [開く](https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf)（絵・表で読んだ） | 本文は 000710706.pdf の 28〜30 頁（式の表は字が崩れるので絵で見た） |
| B32 | 地盤の許容応力度 | GroundStress.cpp:354<br>GroundStress.cpp:54 | 平13国交告1113号 第2(2)項 | qt は降伏の 1/2 と極限の 1/3 の小さい方。長期 qt＋1/3N′γ2Df、短期 2qt＋1/3N′γ2Df、N′ 12/6/3 | 同じ | 合う | [開く](https://www.ktr.mlit.go.jp/ktr_content/content/000710706.pdf)（絵・表で読んだ） | 000710706.pdf 28〜30 頁の絵 |
| B33 | 鉄筋・コンクリートの許容応力度 | GroundStress.cpp:61 | 平12建告2464号 第1 | SR235・SRR235 235、SR295 295、SDR235 235、SD295A/B 295、SD345 345、SD390 390、溶接金網 295 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006510.pdf) | 「SD295」の名（今の JIS）は本文の表に無く、コードは未評価と断る |
| B34 | 鉄筋・コンクリートの許容応力度 | GroundStress.cpp:66 | 令90条 表二 | 丸鋼 F/1.5（上限 155）・せん断補強 195、異形 F/1.5（上限 28 mm 以下 215・超 195）、短期 F（せん断補強 295・390） | 155/195、215（28 mm 超 195）/195、短期 295/390、溶接金網 F/1.5・せん断 195 ／ F・295 で同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B35 | 鉄筋・コンクリートの許容応力度 | GroundStress.cpp:540 | 令91条1項・平12建告1450号 第2 | 圧縮 F/3、引張り・せん断 F/30（21 を超える時 0.49＋F/100）、短期 2 倍 | 同じ（21 を超える時は大臣の定めた数値＝1450号 第2） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B36 | 鉄筋・コンクリートの許容応力度 | GroundStress.cpp:541 | 平12建告1450号 第1 | 付着（異形）はりの上端 F/15（22.5 超 0.9＋2F/75）、その他 F/10（22.5 超 1.35＋F/25）、丸鋼 0.7（軽量 0.6） | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006498.pdf) |  |
| B37 | 地震力 | SeismicLoad.cpp:556 | 昭55建告1793号 第二 | T＝h(0.02＋0.01α)、木造は α＝1 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | 地上が全部木造と見る（文に断りあり） |
| B38 | 地震力 | SeismicLoad.cpp:549 | 昭55建告1793号 第二の表 | Tc 第一種 0.4・第二種 0.6・第三種 0.8 秒 | 0.4／0.6／0.8 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) |  |
| B39 | 地震力 | SeismicLoad.cpp:552 | 昭55建告1793号 第二の表 | T＜Tc 1、Tc≦T＜2Tc 1−0.2(T/Tc−1)²、2Tc≦T 1.6Tc/T | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | ただし書（特別の調査）の減らし方は使っていない（安全側） |
| B40 | 地震力 | SeismicLoad.cpp:555<br>ConstructionWall.cpp:1378 | 昭55建告1793号 第三 | Ai＝1＋(1/√αi−αi)·2T/(1＋3T)、αi＝その階から上の重さ／全体の重さ | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) |  |
| B41 | 地震力 | SeismicLoad.cpp:322 | 令88条2項 | C0 0.2、軟弱な区域内の木造 0.3 | 同じ（令46条2項一号に適合する木造は 0.3 から除く） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 46条2項一号の除外を見分けず 0.3 とする（安全側、文に明記） |
| B42 | 地震力 | SeismicLoad.cpp:456 | 令88条1項 | 固定荷重＋積載荷重。多雪区域だけ積雪荷重を足す | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B43 | 地震力 | SeismicLoad.cpp:325 | 昭55建告1793号 第四 | 区域の基準は第三種地盤 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) |  |
| B44 | 地震力 | SeismicLoad.cpp:401 | 令85条1項の表（八） | バルコニーの地震用の積載 600 N/㎡（（一）の（は）） | （一）の数値による（学校・百貨店は（四）） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B45 | Z（地震地域係数） | assets/national/jp-municipal-values.json:1867<br>assets/national/jp-municipal-values.json:1868<br>assets/national/jp-municipal-values.json:1871<br>ほか 7 か所 | 昭55建告1793号 第一の表（二） | 大分県のうち 大分市・別府市・佐伯市・臼杵市・津久見市・竹田市・豊後大野市・由布市・九重町・玖珠町 の Z＝0.8 | （二）＝0.9。（三）0.8 は中津市・日田市・豊後高田市・杵築市・宇佐市・西国東郡・東国東郡・速見郡・下毛郡・宇佐郡だけ | **違う→直した** | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | この 10 市町で Z を確定すると、地震力 Qi＝Z·Rt·Ai·C0·ΣW が 0.8/0.9（11% 小さい。危険側）になる。原因は tools/regions/national/build_values.py の z_value_groups が「（（三）に掲げる…」の（三）を表の行の見出しと読んで、その後の大分県・宮崎県を 0.8 にした事。直し：表と道具の両方を 0.9 に。大分市（旧佐賀関町・野津原町も）0.9 |
| B46 | Z（地震地域係数） | assets/national/jp-municipal-values.json:1885<br>assets/national/jp-municipal-values.json:1886<br>assets/national/jp-municipal-values.json:1887<br>ほか 23 か所 | 昭55建告1793号 第一の表（二） | 宮崎県の 26 市町村すべて Z＝0.8 | 宮崎県は全部（二）＝0.9（国交省の PDF 2頁の絵でも確かめた） | **違う→直した** | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | 宮崎県の全部の家で地震力が 0.8/0.9（11% 小さい。危険側）。原因と直しは大分市の行と同じ |
| B47 | Z（地震地域係数） | assets/national/jp-municipal-values.json:1870 | 昭55建告1793号 第一の表（二）・（三） | 日田市 全域 0.8 | 旧日田市は（三）0.8。旧前津江村・中津江村・上津江村・大山町・天瀬町（日田郡）は（三）に名が無く（二）0.9 | **違う→直した** | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | 旧日田郡の区域の家で地震力が 11% 小さい（危険側）。直し：split で [日田市,0.8]・ほかの 5 町村 0.9 |
| B48 | Z（地震地域係数） | assets/national/jp-municipal-values.json:248 | 昭55建告1793号 第一の表 | 全国 1,747 市区町村の Z（違った 38（宮崎県 26・大分県ほかと八雲町）を除く 1,703 が一致。北方領土の 6 村は値なし） | （一）1.0・（二）0.9・（三）0.8・（四）0.7 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | 告示の本文を自分の読み取りで 1980-11-27 の市町村・郡に当て、e-Stat の廃置分合で今の市町村へ送って機械で照らした（合併で値が割れる高松市・熊本市・八代市・宇城市の split も一致）。北海道の町村の郡は廃置分合の表と北海道庁の所在地の一覧で読んだ |
| B49 | Z（地震地域係数） | assets/regions/jp-34.json:83 | 昭55建告1793号 第一の表（二） | 広島県 0.9 | （二）0.9 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) |  |
| B50 | 風圧力 | WindLoad.cpp:236<br>WindLoad.cpp:237<br>WindLoad.cpp:241<br>ほか 1 か所 | 平12建告1454号 第一 第2項の表（令2国交告1437号）・第3項の表 | Ⅰ Zb5・ZG250・α0.10、Ⅱ 5・350・0.15、Ⅲ 5・450・0.20、Ⅳ 10・550・0.27 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001381085.pdf) |  |
| B51 | 風圧力 | WindLoad.cpp:239 | 平12建告1454号 第一 第2項の表 Ⅱ（今の文） | Ⅱ：Ⅰ・Ⅳ以外で海岸・湖岸（対岸 1,500 m 以上）から 500 m 以内（高さ 13 m 以下、又は 200 m を超えかつ 31 m 以下を除く）、又は規則で定める区域 | 令和4年1月1日からの文と同じ（都市計画区域の内外を分けない） | 合う | [開く](https://www.mlit.go.jp/common/001381085.pdf)（絵・表で読んだ） | 001381085.pdf の 3〜4 頁の左の欄（改正後）。文字は 2 欄が混ざるので絵・欄ごとに読んだ |
| B52 | 風圧力 | WindLoad.cpp:248<br>WindLoad.cpp:323 | 平12建告1454号 第一 第2項 | Er＝1.7(max(H,Zb)/ZG)^α、H は高さと軒の高さの平均 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B53 | 風圧力 | WindLoad.cpp:250 | 平12建告1454号 第一 第3項 | Gf H≦10 2.0/2.2/2.5/3.1、H≧40 1.8/2.0/2.1/2.3、間は直線補間 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B54 | 風圧力 | WindLoad.cpp:255 | 令87条2項 | q＝0.6·E·V0² | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 3項の遮る物の 1/2 までの低減は使っていない（安全側） |
| B55 | 風圧力 | WindLoad.cpp:252 | 平12建告1454号 第三 kz の表 | H≦Zb 1.0、Z≦Zb (Zb/H)^2α、Z＞Zb (Z/H)^2α | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf)（絵・表で読んだ） | chapter6e.pdf 174 頁の絵 |
| B56 | 風圧力 | WindLoad.cpp:429<br>WindLoad.cpp:431 | 平12建告1454号 第三 表一・表三 | 風上の壁 0.8kz、風下の壁 -0.4、風下の屋根 -0.5 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) | 側壁（-0.7・-0.4）は風の向きの力に入らないので使っていない |
| B57 | 風圧力 | WindLoad.cpp:256<br>WindLoad.cpp:260 | 平12建告1454号 第三 表三 | 正の係数 10°0・30°0.2・45°0.4・90°0.8（10° 未満なし）、負の係数 10° 以下 -1.0・30° -0.3・45° 0（45° 超なし）、間は直線補間 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B58 | 風圧力 | WindLoad.cpp:203<br>WindLoad.cpp:205 | 平12建告1454号 第三 表二・a | 陸屋根・けた行方向 風上端から 0.5a は -1.0、ほか -0.5、a＝min(B,2H) | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B59 | 風圧力 | WindLoad.cpp:190 | 平12建告1454号 第三 表五 | 閉鎖型の Cpi 0 と -0.2、Cf＝Cpe−Cpi | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B60 | V0（基準風速） | assets/national/jp-municipal-values.json:248 | 平12建告1454号 第二の表 | 全国 1,747 市区町村の V0（1,741 が一致。北方領土の 6 村は「未確認」のまま） | (一)30〜(九)46 | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) | 告示の本文（建研の写し）を自分の読み取りで 2000-05-31 の市町村・郡に当て、e-Stat の廃置分合で今へ送って機械で照らした。合併で割れる 72 の split も一致。写しの誤字（小博市・営崎県・野市市・朝霧市 など）は地名として直して読んだ。対馬市は下県郡・上県郡（(三) 34）を手で照らした。国交省の告示案 n041 は字が無く、ここでは突き合わせていない |
| B61 | V0（基準風速） | assets/regions/jp-08201.json:35 | 平12建告1454号 第二 | 水戸市 32 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B62 | V0（基準風速） | assets/regions/jp-12100.json:348 | 平12建告1454号 第二 | 千葉市 36 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B63 | V0（基準風速） | assets/regions/jp-14100.json:260 | 平12建告1454号 第二 | 横浜市 34 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B64 | V0（基準風速） | assets/regions/jp-14130.json:155 | 平12建告1454号 第二 | 川崎市 34 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B65 | V0（基準風速） | assets/regions/jp-09201.json:254 | 平12建告1454号 第二 (一) | 宇都宮市 30 | 表に名が無いので (一) 30 | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B66 | V0（基準風速） | assets/regions/jp-10201.json:304 | 平12建告1454号 第二 (一) | 前橋市 30 | 表に名が無いので (一) 30 | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B67 | V0（基準風速） | assets/regions/jp-34210.json:24 | 平12建告1454号 第二 (一) | 庄原市 30 | 表に名が無いので (一) 30 | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B68 | V0（基準風速） | RoofTypes.cpp:68<br>Roofing.cpp:91<br>RegionOrdinances.cpp:1300<br>ほか 1 か所 | 平12建告1454号 第二 | 基準風速は第2の表 | 同じ | 合う | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) |  |
| B69 | 荷重（令84・85条） | Loads.cpp:249<br>Loads.cpp:252<br>Loads.cpp:254 | 令84条の表 | 屋根 瓦（ふき土なし）640・（あり）980・波形鉄板 50・薄鉄板 200・ガラス 290・厚形スレート 440 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B70 | 荷重（令84・85条） | Loads.cpp:255<br>Loads.cpp:485<br>Loads.cpp:822<br>ほか 4 か所 | 令84条の表 | もや 2 m 以下 50・4 m 以下 100 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 1 mm の余裕は形の丸めの分 |
| B71 | 荷重（令84・85条） | Loads.cpp:257<br>Loads.cpp:262 | 令84条の表 | 天井 さお縁 100・板張 150・木毛セメント板 200・格縁 290・しっくい 390・モルタル 590 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B72 | 荷重（令84・85条） | Loads.cpp:263<br>Loads.cpp:264<br>Loads.cpp:267<br>ほか 3 か所 | 令84条の表 | 木造の床 板張 150・畳敷 340・床ばり 4 m 以下 100・6 m 以下 170・8 m 以下 250 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B73 | 荷重（令84・85条） | Loads.cpp:268<br>Loads.cpp:271<br>src/app/StructureInputsDialog.cpp:600 | 令84条の表 | 壁 軸組 150・下見板 100・木ずりしっくい 340・鉄網モルタル 640・小舞壁 830 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B74 | 荷重（令84・85条） | Loads.cpp:273<br>Loads.cpp:276 | 令85条1項の表（一） | 住宅の居室 床 1,800・地震力 600（大ばり・柱・基礎用（ろ）1,300） | 1,800／1,300／600 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B75 | 部材の検定（令82・86・89条） | MemberCheck.cpp:219<br>MemberCheck.cpp:216<br>MemberCheck.cpp:223 | 令82条二号の表 | 多雪区域：G+P、G+P+0.7S、G+P+S、G+P+W、G+P+0.35S+W、G+P+0.35S+K | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B76 | 部材の検定（令82・86・89条） | MemberCheck.cpp:254<br>BeamCheck.cpp:1195<br>BeamCheck.cpp:1791 | 令89条1項・3項 | 長期 1.1F/3・短期 2F/3、積雪時 長期 ×1.3・短期 ×0.8、常時湿潤 ×0.7 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B77 | 部材の検定（令82・86・89条） | MemberCheck.cpp:144<br>MemberCheck.cpp:309 | 令86条2項 | 積雪の単位荷重 20 N/㎡/cm 以上（多雪区域は規則の値） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B78 | 部材の検定（令82・86・89条） | BeamCheck.cpp:1592 | 令86条4項 | 雪止めが無い時だけ μb＝√cos(1.5β)、60° を超えると 0 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B79 | 部材の検定（令82・86・89条） | MemberCheck.cpp:432 | 令43条6項 | 柱の有効細長比 150 以下 | 150 以下 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B80 | 部材の検定（令82・86・89条） | MemberCheck.cpp:256 | 平13国交告1024号 第一（座屈） | λ≦30 1、30＜λ≦100 1.3−0.01λ、λ＞100 3000/λ² | 読めた新旧対照表ではこの表が（略） | 開けなかった | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf)（絵・表で読んだ） | 同じ条文を書いた農林水産大臣・国土交通大臣の指定書（令和4年4月1日、maff chikusya-53.pdf 2頁）の表とは一致（長期 1.1/3・短期 2/3、100 超 3,000/λ²）。1024号そのものの本文は国交省の告示データベース・検索で見当たらなかった。コードも同じ断りを出している |
| B81 | たわみ（告示1459号） | BeamCheck.cpp:1209<br>BeamCheck.cpp:1794 | 平12建告1459号 第一 | 木造のはり（床面に用いる）D/l＞1/12 なら確かめは要らない | 同じ（「超える」） | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006503.pdf) |  |
| B82 | たわみ（告示1459号） | BeamCheck.cpp:1219 | 平12建告1459号 第二 | たわみ×変形増大係数 2 ÷ 有効長さ ≦ 1/250 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006503.pdf) |  |
| B83 | たわみ（告示1459号） | BeamCheck.cpp:1035 | 平12建告1459号 第二 一号 | たわみの積載は（は）600 N/㎡ | 令85条の表（は）欄の数値によることができる | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006503.pdf)（絵・表で読んだ） | 1459号 第二 一号を読んだ |
| B84 | 木材の基準強度（告示1452号） | BeamCheck.cpp:179<br>BeamCheck.cpp:174<br>BeamCheck.cpp:182 | 平12建告1452号 第一号の表 | 目視等級区分 9 樹種 × 甲乙各 3 等級の Fc・Ft・Fb・Fs（171 値） | 全部同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf) | 本文の漢数字の表を機械で読んで 171 値を照らした |
| B85 | 木材の基準強度（告示1452号） | BeamCheck.cpp:193<br>BeamCheck.cpp:195<br>BeamCheck.cpp:197 | 平12建告1452号 第二号の表 | 機械等級区分 E50〜E150 の Fb・Fc・Ft（51 値） | 全部同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf) | 機械で照らした |
| B86 | 木材の基準強度（告示1452号） | BeamCheck.cpp:383<br>BeamCheck.cpp:389<br>BeamCheck.cpp:393 | 平12建告1452号 第五号の表 | 無等級材 6 行（べいまつ 28.2/22.2/17.7/2.4、ひのき・べいひば 26.7/20.7/16.2/2.1、すぎ 22.2/17.7/13.5/1.8 など） | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf) |  |
| B87 | 木材の基準強度（告示1452号） | BeamCheck.cpp:424<br>BeamCheck.cpp:432 | 平12建告1452号 第三号 表一 | 枠組壁工法構造用製材 樹種群 × 8 等級（225 値） | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf) | 機械で照らした |
| B88 | 木材の基準強度（告示1452号） | BeamCheck.cpp:433<br>BeamCheck.cpp:434 | 平12建告1452号 第三号 表一（令8国交告336号） | JS A・JS T の Fc・Ft・Fb・Fs | 同じ（JS A 2.4・JS T 1.8 ほか） | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001984784.pdf) |  |
| B89 | 木材の基準強度（告示1452号） | BeamCheck.cpp:445 | 平12建告1452号 第四号（令8国交告336号） | MSR は Fb 等級 900〜3300Fb の 17 行（51 値） | 同じ | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001984784.pdf)（絵・表で読んだ） | 001984784.pdf 5 頁の新旧対照表と、改正前の本文（00006531）の MSR 等級ごとの値で機械で照らした |
| B90 | 木材の基準強度（告示1452号） | BeamCheck.cpp:464<br>BeamCheck.cpp:467<br>BeamCheck.cpp:469 | 平12建告1452号 第三号 表二 | 寸法調整 106〜406 0.96/0.84/0.84、208・408 0.93/0.75/0.75、210 0.91/0.68/0.68、212 0.89/0.63/0.63 | 同じ（405 は令2告示821号で加わった） | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001381081.pdf)（絵・表で読んだ） | 405 は 001381081.pdf 3 枚目（官報 176 頁）の絵。値は 00006531.pdf 7 頁 |
| B91 | 木材の基準強度（告示1452号） | BeamCheck.cpp:549 | 令8国交告336号 第一条 | 製材の第一・二・五号は変わらない、の文 | 第三号・第四号（枠組壁工法）だけの改正 | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001984784.pdf) |  |
| B92 | 集成材・LVL（告示1024号） | BeamCheck.cpp:275 | 平13国交告1024号 第三 第二号イ 表一〜三 | 異等級構成集成材（対称・特定対称・非対称）26 行の Fc・Ft・Fb | 全部同じ | 合う | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf)（絵・表で読んだ） | 02.pdf の表は字の間が空くので数の並びで機械で照らした。平20以降の改正（平30・令2・令7・令8）は「（略）」で変わらない |
| B93 | 集成材・LVL（告示1024号） | BeamCheck.cpp:302 | 平13国交告1024号 第三 第二号イ 表四 | 同一等級構成集成材 33 行 | 全部同じ | 合う | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf)（絵・表で読んだ） | 同上 |
| B94 | 集成材・LVL（告示1024号） | BeamCheck.cpp:484 | 平13国交告1024号 第三 第二号イ 表五 | 化粧ばり構造用集成柱 6 行の Fc・Ft・Fb | 同じ | 合う | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf) | 02.pdf 12 頁 |
| B95 | 集成材・LVL（告示1024号） | BeamCheck.cpp:146<br>BeamCheck.cpp:149 | 平13国交告1024号 第三 第二号イ 集成材のせん断の表 | Fs 積層/幅方向 4.8/4.2・4.2/3.6・3.6/3.0・3.3/2.7・3.0/2.4・2.7/2.1、幅はぎ未評価ラミナは ×0.6 | 同じ | 合う | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf) | 02.pdf 26〜27 頁の絵 |
| B96 | 集成材・LVL（告示1024号） | BeamCheck.cpp:353<br>BeamCheck.cpp:363 | 平13国交告1024号 第三 第二号イ 表六（令2国交告821号） | A種LVL 50E〜180E の 11 区分 特級・一級・二級の Fc・Ft・Fb | 全部同じ | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001381081.pdf)（絵・表で読んだ） | 001381081.pdf（官報 180〜185 頁）の絵で読んだ |
| B97 | 集成材・LVL（告示1024号） | BeamCheck.cpp:503<br>BeamCheck.cpp:505 | 平13国交告1024号 第三 第二号ロ（めりこみ） | 集成材の Fcv 10.8・9.0・7.8・6.0 | 同じ | 合う | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf)（絵・表で読んだ） | 02.pdf 13〜14 頁の絵 |
| B98 | 集成材・LVL（告示1024号） | BeamCheck.cpp:511<br>BeamCheck.cpp:512 | 平13国交告1024号 第三 第一号ロ 表二（令8国交告336号） | JSⅢ 7.8・JS A 9.0・JS T 6.0 | 同じ | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001984784.pdf) |  |
| B99 | 集成材・LVL（告示1024号） | BeamCheck.cpp:523<br>BeamCheck.cpp:522 | 平13国交告1024号 第一（めりこみの許容応力度） | 土台など 1.5/1.5/2/2、その他 1.43/1.1/1.6/2（各 ×Fcv/3：長期積雪・長期・短期積雪・短期） | 同じ | 合う | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf)（絵・表で読んだ） | 02.pdf 15〜18 頁の絵 |
| B100 | 集成材・LVL（告示1024号） | BeamCheck.cpp:555 | 平13国交告1024号 第一 第二号イ | 集成材等の繊維方向の許容応力度 長期 1.1F/3（令89条と同じ式） | 読めた新旧対照表ではこの表が（略） | 開けなかった | [開く](https://www.mlit.go.jp/pubcom/07/kekka/pubcomk132/02.pdf)（絵・表で読んだ） | コードも同じ断りを文に出している。指定書（maff chikusya-53.pdf）の式とは合う |
| B101 | 集成材・LVL（告示1024号） | BeamCheck.cpp:132<br>BeamCheck.cpp:134 | JAS 1152:2026 表19 | 寸法調整係数 100 以下 1.13 … 1800 超 0.80 | 16 段とも同じ | 合う | [開く](https://www.maff.go.jp/j/jas/jas_standard/attach/pdf/index-484.pdf) | 表28（1.00・0.96・0.93・0.90・0.89・0.85）も同じ |
| B102 | 集成材・LVL（告示1024号） | BeamCheck.cpp:378 | JAS 0701:2026 表8 | A種LVL の曲げヤング係数 平均・下限（180E 18.0/15.5 … 50E 5.0/4.2） | 11 区分とも同じ | 合う | [開く](https://www.maff.go.jp/j/jas/jas_standard/attach/pdf/index-507.pdf) |  |
| B103 | 集成材・LVL（告示1024号） | BeamCheck.cpp:210 | 製材JAS（農水告1083号）第6条の表 | 機械等級 E50〜E150 の下限 3.9・5.9・7.8・9.8・11.8・13.7 GPa | 同じ | 合う | [開く](https://www.maff.go.jp/j/jas/jas_kikaku/pdf/kikaku_40.pdf) |  |
| B104 | 塀（令62条の8・61条） | SiteFence.cpp:19 | 令62条の8 一号 | 高さ 2.2 m 以下 | 2.2 m 以下 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B105 | 塀（令62条の8・61条） | SiteFence.cpp:21 | 令62条の8 二号 | 厚さ 15 cm（高さ 2 m 以下は 10 cm）以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B106 | 塀（令62条の8・61条） | SiteFence.cpp:23 | 令62条の8 三号・四号・五号 | 鉄筋 径 9 mm 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B107 | 塀（令62条の8・61条） | SiteFence.cpp:24 | 令62条の8 四号 | 縦横 80 cm 以下 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B108 | 塀（令62条の8・61条） | SiteFence.cpp:25 | 令62条の8 五号 | 控壁 3.4 m 以下ごと・突出は高さの 1/5 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B109 | 塀（令62条の8・61条） | SiteFence.cpp:26 | 令62条の8 七号 | 基礎の丈 35 cm・根入れ 30 cm 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B110 | 塀（令62条の8・61条） | SiteFence.cpp:22 | 令62条の8 柱書 | 高さ 1.2 m 以下は五号・七号を除く | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B111 | 塀（令62条の8・61条） | SiteFence.cpp:350 | 令62条の8 六号 | 末端はかぎ掛け。縦筋は径の 40 倍以上の定着でも可 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B112 | 塀（令62条の8・61条） | SiteFence.cpp:27 | 令61条 一号 | 組積造 高さ 1.2 m 以下 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B113 | 塀（令62条の8・61条） | SiteFence.cpp:363 | 令61条 二号 | 厚さは壁頂までの垂直距離の 1/10 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B114 | 塀（令62条の8・61条） | SiteFence.cpp:364<br>SiteFence.cpp:28 | 令61条 三号 | 控壁 4 m 以下ごと・壁の厚さの 1.5 倍以上突出（木造不可）。厚さが二号の 1.5 倍以上なら不要 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B115 | 塀（令62条の8・61条） | SiteFence.cpp:29 | 令61条 四号 | 根入れ 20 cm 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B116 | 地盤面 | GroundZones.cpp:221 | 令2条2項 | 高低差が 3 m を超える時は 3 m 以内ごとの平均の高さ | 同じ（「超える」） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| B117 | Z（地震地域係数）八雲町 | assets/national/jp-municipal-values.json:292 | 昭55建告1793号 第一の表（二） | 旧八雲町 1.0・旧熊石町 0.9（split） | 山越郡も爾志郡も（二）0.9 | **違う→直した** | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006623.pdf) | 原因：旧八雲町（1957 年に山越郡八雲町）の郡を取り違えた。八雲町公式の町史で「山越郡」と確かめた https://www.town.yakumo.lg.jp/soshiki/kyoudo/content0968.html 。直した：全域 0.9／36（風は危険側、地震は安全側の誤り） |
| B118 | V0（基準風速）八雲町 | assets/national/jp-municipal-values.json:292 | 平12建告1454号 第2（四） | 旧八雲町 30・旧熊石町 36（split） | 山越郡も爾志郡も 36 m/s | **違う→直した** | [開く](https://www.kenken.go.jp/japanese/research/prd/list/topics/WF/chapter6e.pdf) | 原因：旧八雲町（1957 年に山越郡八雲町）の郡を取り違えた。八雲町公式の町史で「山越郡」と確かめた https://www.town.yakumo.lg.jp/soshiki/kyoudo/content0968.html 。直した：全域 0.9／36（風は危険側、地震は安全側の誤り） |

### 3. 採光・換気・シックハウス・排煙の無窓・天井と床・階段・浄化槽・配管

| # | 項目 | ファイルと行 | 条・号 | コードの値 | 本文の値 | 判定 | 本文 | 備考 |
|---|---|---|---|---|---|---|---|---|
| C1 | 居室の採光 1/7 | Schedules.cpp:871 | 法28条1項・令19条3項 表（三） | 住宅の居住のための居室 1/7 以上 | （三）1/7 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| C2 | 採光 ほかの居室 | Schedules.cpp:859 | 法28条1項・令19条3項 | 住宅以外の居室は割合が違うので未評価 | 1/5〜1/10 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 値を出さず未評価 |
| C3 | 一続きの二室 | Schedules.cpp:829 | 法28条4項 | ふすま等で仕切る二室は一室 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| C4 | 居室の換気 1/20 | Schedules.cpp:893 | 法28条2項 | 床面積の 1/20 以上 | 1/20 以上 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| C5 | 採光補正係数 A | Schedules.cpp:1128 | 令20条2項各号 | 住居系 6・工業系 8・商業系と指定なし 10 | 6.0−1.4／8.0−1.0／10−1.0 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C6 | 採光補正係数 B | Schedules.cpp:1129 | 令20条2項各号 | 引く数 1.4／1.0 | 1.4／1.0／1.0 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C7 | 採光補正係数 水平距離 | Schedules.cpp:1130 | 令20条2項各号ロ | 7 m／5 m／4 m 以上なら 1.0 | 7／5／4 m 以上 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C8 | 採光補正係数 道に面する | Schedules.cpp:1134 | 令20条2項各号イ | 道に面し 1.0 未満は 1.0 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C9 | 採光補正係数 負の時 | Schedules.cpp:1140 | 令20条2項各号ハ | 道に面さず距離未満で負なら 0 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C10 | 採光補正係数 縁側 | Schedules.cpp:1146 | 令20条2項 | 幅 90 cm 以上の縁側の外は 0.7 倍 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C11 | 採光補正係数 上限 | Schedules.cpp:1149 | 令20条2項ただし書 | 上限 3.0（縁側の 0.7 の後） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C12 | 天窓の係数 | Schedules.cpp:8719 | 令20条2項 | 3.0 倍、上限 3.0 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C13 | 天井の高さ | Schedules.cpp:6051 | 令21条 | 居室 2.1 m 以上、違う高さは平均 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C14 | 床の高さ | Schedules.cpp:6200 | 令22条1号 | 直下の地面から 45 cm 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | ただし書（床下をコンクリート等で覆う）はべた基礎で対象外にする |
| C15 | 床下の換気孔の間隔 | Schedules.cpp:6208 | 令22条2号 | 5 m 以下ごと | 5 m 以下ごと | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C16 | 床下の換気孔の面積 | Schedules.cpp:6209 | 令22条2号 | 300 cm² 以上 | 300 cm² 以上 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 基礎パッキンの 60 cm²/m は読み替えで、本文に無いと紙に書いてある |
| C17 | 便所の窓 | Fixtures.cpp:704 | 令28条 | 直接外気に接する窓、水洗で代わる設備なら除外 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C18 | 火気使用室 小さい住宅の調理室 | VentilationBasis.cpp:176 | 令20条の3第1項2号 | 延べ 100 m² 以内 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C19 | 火気使用室 12 kW | VentilationBasis.cpp:179 | 令20条の3第1項2号 | 12 kW 以下 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 煙突を設けた器具の発熱量も足す（条文は除く）ので安全側 |
| C20 | 火気使用室 開口 | VentilationBasis.cpp:164 | 令20条の3第1項2号 | 床の 1/10、0.8 m² 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C21 | 火気使用室 6 kW | VentilationBasis.cpp:193 | 令20条の3第1項3号 | 調理室以外 6 kW 以下 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C22 | 火気使用室 煙突 | VentilationBasis.cpp:259 | 令20条の3第2項1号イ(5) | 12 kW 超の器具は煙突か排気フード | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C23 | 理論廃ガス量 K | Schedules.cpp:7571 | 昭45建告1826号 別表 | 都市ガス・LP 0.93 m³/kWh、灯油 12.1 m³/kg | 0.93／0.93／12.1 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006606.pdf) |  |
| C24 | 灯油の発熱量 | Schedules.cpp:7573 | 昭45建告1826号 別表 | 43.1 MJ/kg | 43.1 MJ/kg | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006606.pdf) |  |
| C25 | 有効換気量 フードなし | Schedules.cpp:7604 | 昭45建告1826号 第三2号イ | V＝40KQ | 40KQ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006606.pdf) | 令和5年告示207号の改正後も同じ（新旧対照表） |
| C26 | 有効換気量 フード | Schedules.cpp:7607 | 昭45建告1826号 第三4号イ | イ形 30・ロ形 20 | 30／20 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006606.pdf) |  |
| C27 | 全般換気の回数 | Schedules.cpp:723 | 令20条の8第1項1号イ(1) | 住宅等の居室 0.5、その他 0.3 回/h | Vr＝nAh、n は住宅等の居室 0.5・その他 0.3 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338)（絵・表で読んだ） |  |
| C28 | 告示273号 第1の天井高 | VentilationBasis.cpp:30 | 平15国交告273号 第1 | 2.7 m 以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006532.pdf) |  |
| C29 | 告示273号 第1の n | VentilationBasis.cpp:31 | 平15国交告273号 第1の表 | 0.6〜0.1 の 6 段 | 3.3／4.1／5.4／8.1／16.1 m で 0.6〜0.1 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006532.pdf) |  |
| C30 | 告示273号 第2一の天井高 | VentilationBasis.cpp:34 | 平15国交告273号 第2一 | 2.9 m 以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006532.pdf) |  |
| C31 | 告示273号 第2一の n | VentilationBasis.cpp:35 | 平15国交告273号 第2一の表 | 0.4〜0.1 の 4 段 | 3.9／5.8／11.5 m で 0.4〜0.1 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006532.pdf) |  |
| C32 | 告示273号 開口部 | VentilationBasis.cpp:88 | 平15国交告273号 第2二・三 | 床の 15/10000 以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006532.pdf) |  |
| C33 | 全圧力損失・空気圧 | VentilationBasis.cpp:411 | 平15国交告274号 第1三 | 居室の空気圧を天井裏などより低くしない | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006533.pdf) |  |
| C34 | 第二種・第三種 住宅の居室 | Schedules.cpp:12212 | 令20条の7第1項2号の表 | 1.2／2.8 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C35 | 第三種 住宅の居室 | Schedules.cpp:12213 | 令20条の7第1項2号の表 | 0.20／0.50 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C36 | 第二種 その他の居室 | Schedules.cpp:12217 | 令20条の7第1項2号の表 | 0.88／1.4／3.0 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C37 | 第三種 その他の居室 | Schedules.cpp:12218 | 令20条の7第1項2号の表 | 0.15／0.25／0.50 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C38 | 階段の蹴上げ | Stair.cpp:614 | 令23条1項ただし書 | 住宅 23 cm 以下 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C39 | 階段の踏面 | Stair.cpp:615 | 令23条1項ただし書 | 住宅 15 cm 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C40 | 回り段の踏面 | Stair.cpp:616 | 令23条2項 | 狭い端から 30 cm の位置で 15 cm 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C41 | 階段の幅 | Stair.cpp:617 | 令23条1項の表（四） | 75 cm 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C42 | 踊場 | Stair.cpp:618 | 令24条1項 | 高さ 4 m を超えると 4 m 以内ごと | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 学校等の 3 m は住宅だけなので見ない |
| C43 | 階段の手すり | Schedules.cpp:6551 | 令25条1項・4項 | 手すりを設ける、高さ 1 m 以下は除く | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C44 | 屋外階段の幅 | Porch.cpp:1310 | 令23条1項ただし書 | 避難階段以外の屋外の階段 60 cm 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C45 | 避難施設の適用 延べ面積 | Schedules.cpp:6120 | 令117条1項 | 1,000 m² 超 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C46 | バルコニーの手すり | Schedules.cpp:6155 | 令126条1項 | 2 階以上 1.1 m 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C47 | 無窓（排煙） 1/50 | SmokeWindowless.cpp:135 | 令116条の2第1項2号 | 床の 1/50 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C48 | 無窓（排煙） 数える高さ | SmokeWindowless.cpp:38 | 令7国交告992号 | 天井 2.6 m 以下は下 80 cm、超えると床から 1.8 m 以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001967177.pdf) |  |
| C49 | 排煙の除外 階数 | SmokeWindowless.cpp:107 | 平12建告1436号 第三号イ | …FL のレベルの数が 2 以下 | 建物の階数が 2 以下 | **違う→直した** | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006488.pdf) | 架構の 1FL・2FL や RFL が有る 2 階建てで「階数 4」になり、除外に当たるのに「排煙設備が要る（規定外）」と出た。直した（buildingStoreys） |
| C50 | 排煙の除外 200 m² | SmokeWindowless.cpp:219 | 平12建告1436号 第三号イ | 200 m² 以下 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006488.pdf) | 第四号→第三号の番号は令和7年の改正（001970723.pdf「第四号ロ」を「第三号ロ」に） |
| C51 | 排煙の除外 1/20 | SmokeWindowless.cpp:231 | 平12建告1436号 第三号イ | 床の 1/20 以上の換気上有効な開口 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006488.pdf) |  |
| C52 | 無窓居室の内装 | SmokeWindowless.cpp:276 | 令128条の3の2 | 50 m² 超、天井 6 m 超は除く | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C53 | 浄化槽の性能 特に支障がある区域 | SepticTank.cpp:128 | 令32条1項1号の表 | 50 人以下 65%・90、500 人以下 70%・60、超 85%・30 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C54 | 浄化槽の性能 支障がない区域 | SepticTank.cpp:122 | 令32条1項1号の表 | 55%・120 mg/L | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C55 | 浄化槽の性能 その他の区域 | SepticTank.cpp:132 | 令32条1項1号の表 | 500 人以下 65%・90、2,000 人以下 70%・60、超 85%・30 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| C56 | 浄化槽の大腸菌数 | SepticTank.cpp:82 | 令32条1項2号 | 800 個/mL 以下 | 800 コロニー形成単位（CFU）/mL 以下 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 数は同じ、単位の字が違う。直した：画面・仕様書・点検の字を CFU/mL に |
| C57 | 浄化槽の処理対象人員 | SepticTank.cpp:147 | 令32条1項の表の注一・昭44建告3184号（JIS A 3302） | 1988 年版の式（100 m² 以下 5 人〜220 m² 超 10 人） | 2000 年版の表 2-イ 住宅：130 m² 以下 5 人、超えて 7 人 | **違う→直した** | [開く](https://www.city.shimada.shizuoka.jp/fs/8/7/3/7/2/7/_/_145tuuti.pdf) | 告示3184号は版の年を書かず JIS A 3302 とだけ言う。特定行政庁は 2000 年版で運用。直した。JIS の本文そのものは開けていない（静岡県の通知の引用で読んだ） |
| C58 | 排水トラップの深さ | MepRun.cpp:479 | 昭50建告1597号 第2第3号ニ | 5〜10 cm | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006620.pdf) |  |
| C59 | 配管の告示の特例 | MepRun.cpp:481 | 昭50建告1597号 第三 | 階数 2 以下・500 m² 以下は一部を適用しない | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006620.pdf) |  |
| C60 | 建築士の資格 階数 | ArchitectCheck.cpp:71 | 建築士法3条〜3条の3 | …FL のレベルの高さの数（RFL・ロフトFL も 1 階に数えた） | 建物の階数が 3 以上 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325AC1000000202) | RFL を持つ 2 階建てが階数 3 になり得た。直した（buildingStoreys） |
| C61 | 布基礎の底盤の幅 階数 | FoundationGround.cpp:533 | 平12建告1347号 第1第4項2号の表 | …FL のレベルの高さの数 | 平家建て・二階建ての別 | **違う→直した** | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) | RFL・ロフトFL や架構の別の高さのレベルが有ると階数が 3 以上になり、「未入力」になって幅を比べなかった。直した |
| C62 | 隅柱 階数 | ColumnCheck.cpp:90 | 令43条5項 | …FL のレベルの高さの数が 2 以上 | 建物の階数が 2 以上 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 平屋で RFL が有ると隅柱の規定を当てた。直した |

### 4. 防火・内装・警報器・避難

| # | 項目 | ファイルと行 | 条・号 | コードの値 | 本文の値 | 判定 | 本文 | 備考 |
|---|---|---|---|---|---|---|---|---|
| D1 | 延焼のおそれのある部分 | FireSpread.cpp:239<br>FireSpread.cpp:164<br>FireSpread.cpp:387<br>ほか 4 か所 | 法2条6号 | 1階 3 m以下・2階以上 5 m以下 | 1階 3 m以下、2階以上 5 m以下 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | ちょうど 3 m／5 m は部分に入る（以下）で同じ。同一敷地内の別棟（延べ合計 500 m²以内は一の建築物）・水路等・角度の除外は FireSpread.cpp:388 に「個別確認」と書いて有る |
| D2 | 延焼のおそれのある部分の階 | FireSpread.cpp:164 | 法2条6号 | 1階 3 m、2階以上 5 m（地階は表に入れない） | 1階 3 m以下 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 地階は法に距離が無い |
| D3 | 角度による緩和を使わない | FireEnvelope.cpp:687 | 法2条6号ロ・令2国交告197号 | 従前の 3 m・5 m のままでも可 | 従前の部分をそのまま適用することも可能 | 合う | [開く](https://www.mlit.go.jp/common/001339936.pdf) | 告示197号の計算はしない事が文に書いて有る（広く取る＝安全側） |
| D4 | 出窓の延焼 | BayWindow.cpp:824 | 法2条6号 | 出窓の外面で測る | 建築物の部分 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 外面で測るのはコードの読みと書いて有る（近い側＝安全側） |
| D5 | 防火設備の要否 | FireEnvelope.cpp:1146<br>CommandApi.cpp:10327<br>FireSpread.cpp:248 | 法61条1項 | 防火・準防火地域の外壁の開口部で延焼のおそれのある部分に防火設備 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 未入力だけを警告し、適合とは言わない |
| D6 | 法22条区域の開口部 | FireEnvelope.cpp:1148 | 法23条 | 外壁だけ。木造建築物等だけ | 木造建築物等の外壁で延焼のおそれのある部分を準防火性能 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| D7 | 令136条の2 第一号（防火地域） | FireEnvelope.cpp:554<br>FireEnvelope.cpp:540 | 令136条の2第1号 | 防火地域：階数3以上 又は 延べ100 m²超 → 一号、ほかは二号 | 階数3以上 又は 100 m²超 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | ちょうど 100 m² は二号で同じ。防火地域の「階数」は地階も入り、コードも B1FL を数えるので同じ |
| D8 | 令136条の2 第一号（準防火地域） | FireEnvelope.cpp:556<br>FireEnvelope.cpp:603 | 令136条の2第1号 | 地階を除く階数4以上 又は 1,500 m²超 | 地階を除く階数4以上 又は 1,500 m²超 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 数と以上・超えるは同じ。階数の数え方（地階）は次の「違う」の行 |
| D9 | 令136条の2 第二号（準防火地域） | FireEnvelope.cpp:557<br>FireEnvelope.cpp:606 | 令136条の2第2号 | 階数3で1,500 m²以下、2以下で500超1,500 m²以下 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | ちょうど 500 m² は三号・四号で同じ |
| D10 | 準防火地域の階数に地階を数えている | FireEnvelope.cpp:571<br>FireEnvelope.cpp:532<br>FireEnvelope.cpp:556<br>ほか 4 か所 | 令136条の2第1号〜第4号 | 階のレベル（B1FL も含む）の数をそのまま「地上 N 階」とし、4以上・3・2以下と比べる | 準防火地域は「地階を除く階数」 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 流れ：storeys()（59行）は isFloorLevelName で拾い、floorLevelStorey は「B1FL」「地下1階」も 0 でない値を返すので地階も数に入る。例：準防火・木造・地下1階＋地上2階・延べ300 m² → floors=3 → 第二号（外壁・軒裏は「未評価」、建築物の防火上の構造を求める、様式 第四面7の案も二号）。正しくは第三号（外壁・軒裏を防火構造と照合）。地上3階＋地下1階は第一号（正しくは第二号）。画面と図の字も「地上 3 階」と出て誤り。543行のコードの注に「地階は分けていない」と有るが画面・資料の文には無い。直す案：準防火の時は floorLevelStorey&lt;0 か FloorLevel.basement=="yes" を除いて数え、防火地域は全部を数える。字は「地上N階・地下M階」 |
| D11 | 令136条の2 第三号・第四号 | FireEnvelope.cpp:559<br>FireEnvelope.cpp:609 | 令136条の2第3号・第4号 | 2以下・500 m²以下：木造建築物等は三号、ほかは四号 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 木造かは構造の字の「木」で見る（一部木造も木造等の側＝安全側） |
| D12 | 第三号イの外壁・軒裏 | FireEnvelope.cpp:611 | 令136条の2第3号イ | 外壁と軒裏の延焼のおそれのある部分が令108条 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D13 | 第一号イの言葉 | FireEnvelope.cpp:696 | 令136条の2第1号イ | 令107条各号 又は 令108条の4第1項1号イ・ロ＋令109条の2 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D14 | 第二号イの言葉 | FireEnvelope.cpp:698 | 令136条の2第2号イ | 同じ | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D15 | 各号ロの延焼防止時間 | FireEnvelope.cpp:151<br>FireEnvelope.cpp:709 | 令136条の2 各号ロ・令元国交告194号 | イに適合すると仮定した時の延焼防止時間以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 必ず「要確認」。710行は「計算書で確かめる」とだけ書くが、告示194号には計算せずに使える仕様（準防火地域の3階・500 m²以下など）も有る。言い足すとよい |
| D16 | 様式 第四面7（延焼防止・準延焼防止建築物） | PermitApplication.cpp:111<br>PermitApplication.cpp:110<br>Schedules.cpp:5786 | 令136条の2第1号ロ・第2号ロ | 1号ロ＝延焼防止建築物、2号ロ＝準延焼防止建築物 | 様式の注意の本文は手元の施行規則の字に入っていない（別記様式は字で無い） | 開けなかった | [開く]()（絵・表で読んだ） | 号と名の対応は様式の注意 4⑧ による。読めていないので合う・違うを言わない。号そのものは令136条の2の本文と同じ |
| D17 | 耐火構造の外壁を防火構造・準防火構造として扱えるか | FireEnvelope.cpp:679<br>FireEnvelope.cpp:661<br>FireEnvelope.cpp:680<br>ほか 2 か所 | 平12建告1362号第1第1号→1359号第1第1号イ→1358号第1第3号イ→令元国交告195号第1第3号イ | 本文に書かれていないとして、いつも「要確認」 | 告示195号は1時間準耐火基準に適合する外壁の構造方法の一つに「耐火構造とすること」を挙げる | **違う→直した** | [開く](https://www.mlit.go.jp/common/001294797.pdf) | 告示が順につながる：1362号第1第1号「防火構造とすること」→1359号第1第1号イ「準耐火構造とすること」→1358号第1第3号イ「一時間準耐火基準に適合する構造とすること」→195号第1第3号イ「耐火構造とすること」。非耐力の外壁で延焼のおそれのある部分以外は1358号第1第5号イに「耐火構造とすること」と直に有る。よって本文に書いて有る。効果：法22条区域・準防火第三号の木造で外壁に w_fr を選ぶ、又は b_107_2／b_109_3_2 の建物で外壁に w_fr を選ぶと、足りるのに「要確認」と出て、誤った理由（本文に無い・審査機関に確かめる）が画面・図に出る。直す案：level "fr" を fire・quasi・qfr を満たす物として扱い、根拠に上の順を書く。判定は安全側なので危なくはない |
| D18 | 第二号に耐火（第一号イ）の構造を選んだ時 | FireEnvelope.cpp:716 | 令136条の2第2号イ・令107条の2・平12建告1358号・令元国交告195号 | 本文に無いとして「要確認」 | 令136条の2第2号イの字には無い。だが準耐火構造の告示1358号は壁・柱・床・はりに1時間準耐火の構造を、屋根・階段に耐火構造を挙げ、195号がその1時間準耐火に耐火構造を挙げる | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001294797.pdf) | (1)令136条の2の字だけなら本文に無い（コードの読み）。(2)全部の主要構造部が令107条の耐火構造（告示1399号）なら、1358号と195号により準耐火構造でもあり、第二号イの「令107条の2各号」に適合する。b_107 は(2)で足りると読める。b_108_4（耐火性能検証法）は告示の道が無いので要確認のままでよい。効果：準防火3階などで耐火建築物を選ぶといつも「要確認」 |
| D19 | 準耐火性能の時間 | FireEnvelope.cpp:218<br>FireEnvelope.cpp:136<br>FireEnvelope.cpp:225<br>ほか 4 か所 | 令107条の2第1号 | 耐力壁・柱・床・はり45分、屋根・階段30分 | 同じ（表：壁・柱・床・はり45分、屋根・階段30分） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D20 | 準耐火の軒裏・非耐力の外壁 | FireEnvelope.cpp:220<br>FireEnvelope.cpp:223<br>FireEnvelope.cpp:224 | 令107条の2第2号・第3号 | 45分／30分 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D21 | 耐火性能の時間 | FireEnvelope.cpp:200<br>FireEnvelope.cpp:126<br>FireEnvelope.cpp:206<br>ほか 4 か所 | 令107条第1号の表 | 壁 1／1.5／2時間、柱・はり 1／1.5／2／2.5／3時間、床 1／1.5／2時間、屋根・階段30分 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D22 | 耐火性能 第二号・第三号 | FireEnvelope.cpp:203<br>FireEnvelope.cpp:127<br>FireEnvelope.cpp:108 | 令107条第2号・第3号 | 1時間／30分、屋根の遮炎30分 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D23 | 耐火構造の告示の号（外壁） | FireEnvelope.cpp:109<br>FireEnvelope.cpp:202<br>FireEnvelope.cpp:204 | 平12建告1399号第1 | 1時間の耐力外壁＝7号、非耐力の外壁＝8号・9号 | 令5告示207号で新6号（1.5時間の外壁）が入り、旧5→7、旧6・7→8・9 | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001598635.pdf) | 新旧対照表の「八・九（略）六・七（略）」で確かめた |
| D24 | 耐火構造の告示の号（間仕切・柱・床・はり） | FireEnvelope.cpp:207<br>FireEnvelope.cpp:209<br>FireEnvelope.cpp:211<br>ほか 1 か所 | 平12建告1399号第1〜第4 | 1.5時間：壁2号・柱3号・床2号・はり3号、1時間：壁3号・柱4号・床3号・はり4号 | 新設の1.5時間の号は、間仕切壁2号・柱3号・床2号・はり3号 | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001598635.pdf) |  |
| D25 | 準耐火構造の告示の号 | FireEnvelope.cpp:218<br>FireEnvelope.cpp:166<br>FireEnvelope.cpp:167<br>ほか 2 か所 | 平12建告1358号第1〜第6 | 外壁3・4・5号、間仕切1・2号、軒裏第5第2号、屋根第5第1号、階段第6 | 令6告示221号の後も号は同じ（特定主要構造部の字に直しただけ） | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001733885.pdf) | 令7告示771号の後の版は号の並びだけを見た |
| D26 | 令109条の3第一号 | FireEnvelope.cpp:236<br>FireEnvelope.cpp:141<br>FireEnvelope.cpp:234 | 令109条の3第1号 | 外壁耐火構造、屋根は法22条1項の構造、延焼のおそれのある部分は20分 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D27 | 令109条の3第二号ハ | FireEnvelope.cpp:248<br>FireEnvelope.cpp:145<br>FireEnvelope.cpp:244<br>ほか 1 か所 | 令109条の3第2号 | 柱・はり不燃、その他準不燃、外壁の延焼部分は防火構造、3階以上の床30分 | 30分間 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D28 | 令109条の3第一号の屋根の告示 | FireEnvelope.cpp:237 | 平12建告1367号第1 | 瓦又は4 mm以上の繊維強化版 など | 厚さ4 mm以上 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006455.pdf) |  |
| D29 | 令108条の4 | FireEnvelope.cpp:131<br>FireEnvelope.cpp:132 | 令108条の4第1項1号イ・ロ | 外壁の周囲の火災1時間（延焼部分以外30分） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D30 | 防火構造 木材下地（モルタル） | FireEnvelope.cpp:85<br>FireEnvelope.cpp:982 | 平12建告1359号第1第1号ロ(1)（令3告示513号の改正後） | GW・RW 50、せっこうボード12、鉄網軽量モルタル15、有機物8%以下 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001418282.pdf) |  |
| D31 | 防火構造 木材下地（サイディング） | FireEnvelope.cpp:87<br>FireEnvelope.cpp:984 | 平12建告1359号第1第1号ロ(2) | GW50・RW55（0.03）、せっこうボード9、サイディング15（中空18・除き7） | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001418282.pdf) |  |
| D32 | 防火構造 サイディングの厚さ | FireEnvelope.cpp:95<br>FireEnvelope.cpp:990 | 平12建告1359号第1第1号ホ(3)(ii)(ト) | ホ(3)(ii)(ト)＝ロ(2)(ii) | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001418282.pdf) | 改正後の(ト)は「ロ(2)(ii)又はニ(2)(v)から(viii)まで」 |
| D33 | 防火構造 屋内側 | FireEnvelope.cpp:90<br>FireEnvelope.cpp:92<br>FireEnvelope.cpp:986<br>ほか 3 か所 | 平12建告1359号第1第1号ホ(3)(i)(ロ)＝ニ(1)(ii)(iii) | 9.5 mm、75 mm＋合板等4 mm | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001418282.pdf) | 屋外の数（モルタル20・木毛15・木片12・土塗20）は改正で略。平28版（201703/00006450）で同じ数を読んだ |
| D34 | 軒裏の防火構造の号 | FireEnvelope.cpp:112<br>FireEnvelope.cpp:113<br>FireEnvelope.cpp:114<br>ほか 2 か所 | 平12建告1359号第2第3号 | ニ(2)(v)〜(viii) 又は ホ(3)(ii)(ロ)〜(ニ) | ニ(2)(v)から(viii)まで又はホ(3)(ii)(ロ)から(ニ)まで | 合う | [開く](https://www.mlit.go.jp/common/001418282.pdf) |  |
| D35 | 1359号の版 | FireEnvelope.cpp:46 | 平12建告1359号 | 令3告示513号の改正後 | 令3.6.7 告示513号 | 合う | [開く](https://www.mlit.go.jp/common/001418282.pdf) | 国交省の一覧と令和6・7年の改正の新旧対照表では、この後の1359号の改正は見当たらない |
| D36 | 1362号の版の書き方 | FireEnvelope.cpp:46 | 平12建告1362号 | 平27告示181号までの版 | 令元告示200号第14条・令6告示221号第6条でも改正（令109条の7→109条の9→109条の10 の引用の直し。構造方法の一〜三は略＝変わらず） | **違う→直した** | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001733885.pdf) | 効果：外壁・軒裏・屋根の3行の根拠の文に、今の版でない版の名が出る。判定の数は変わらない（中身の変更は無い）。直す案：「令和6年国交省告示第221号の改正後」と書く。1361号も同じ告示で改正（令109条の8→109条の9） |
| D37 | 準防火構造の仕様 | FireEnvelope.cpp:101<br>FireEnvelope.cpp:102 | 平12建告1362号第1第3号 | 屋内 9.5／75＋4 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006453.pdf) |  |
| D38 | 法23条の条 | FireEnvelope.cpp:623 | 法23条・令109条の10 | 令109条の10 | 令109条の10 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D39 | 屋根の条 | FireEnvelope.cpp:617<br>FireEnvelope.cpp:587 | 法22条・令109条の9、法62条・令136条の2の2 | 令109条の9／令136条の2の2 | 令109条の9 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D40 | 屋根の構造方法 | FireEnvelope.cpp:120 | 平12建告1365号第1第1号 | 不燃材料で造るか、ふく | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006454.pdf) |  |
| D41 | 屋根の構造方法（準耐火） | FireEnvelope.cpp:121 | 平12建告1365号第1第2号 | 同じ | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006454.pdf) | 第3号（断熱材50 mm以下・勾配30度以内の防水）は選択肢に無い |
| D42 | 1361号が指す先 | FireEnvelope.cpp:795 | 平12建告1361号第1 | 法62条の屋根の構造 | 法62条に規定する屋根の構造（令136条の2の2各号に適合するものに限る） | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001733885.pdf) |  |
| D43 | 法25条 | FireEnvelope.cpp:632<br>FireEnvelope.cpp:635 | 法25条 | 1,000 m²を超える木造建築物等：外壁・軒裏は防火構造、屋根は法22条1項の構造 | 同じ（1,000 m²超） | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | ちょうど 1,000 m² は掛からず同じ |
| D44 | 法25条の延べ面積の合計 | FireEnvelope.cpp:635 | 法25条 | この建物の延べ面積だけで比べ、同じ敷地の木造の合計を言わない | 同一敷地内に二以上の木造建築物等がある時は延べ面積の合計 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 流れ：574行 total＝このモデルの延べ面積だけ。計画概要の「同一敷地の他の建築物の数」（form_building_other）も見ない。例：指定なしの区域で 700 m² と 400 m² の木造2棟 → 「対象外」（正しくは防火構造）。住宅ではまれ。直す案：他の建築物が1以上の時は「同じ敷地の木造の合計を確かめる」と書き要確認にする。基の文にも「同一敷地内の合計」を足す |
| D45 | 内装制限の対象（住宅） | FireEnvelope.cpp:386<br>FireEnvelope.cpp:368<br>FireEnvelope.cpp:445<br>ほか 1 か所 | 令128条の4第4項 | 階数2以上の住宅の、最上階以外の階の火を使う室 | 階数が2以上の住宅の最上階以外の階 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 特定主要構造部を耐火構造とした物の除外は見ないと 457 行に書いて有る（安全側） |
| D46 | 内装制限の仕上げ | FireEnvelope.cpp:446<br>FireEnvelope.cpp:417<br>SheetNotes.cpp:388<br>ほか 2 か所 | 令128条の5第6項・第1項第2号イ | 壁・天井を準不燃材料 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D47 | 告示251号の第五号 | FireEnvelope.cpp:459<br>FireEnvelope.cpp:399<br>src/app/StructureInputsDialog.cpp:465 | 令2国交告251号第5号 | 旧四号→五号。スプリンクラー設備等又は消火上有効な措置＋令126条の3の排煙設備 | 同じ（令6告示221号で五号に移った） | 合う | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001733885.pdf) |  |
| D48 | 告示225号のこんろ | FireEnvelope.cpp:451<br>FireEnvelope.cpp:452<br>FireEnvelope.cpp:455<br>ほか 1 か所 | 平21国交告225号第1第1号 | 4.2 kW以下、水平25・上80 cm、水平80・上235 cm、せっこうボード12.5 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006430.pdf) | 平28版で読んだ。令2告示1593号の新旧対照表では、この数の所は「略」か同じ |
| D49 | 告示225号の特定不燃材料の号 | FireEnvelope.cpp:452 | 平21国交告225号第1第1号（令4国交告599号附則2条） | 1400号 第1〜8・10・12・13・15〜18号 | 令2告示1593号の版は「第一号から第八号まで、第十号及び第十二号から第十七号まで」。令4告示599号の附則2条の本文は国交省の新旧対照表に無い（附則は施行日だけ） | 開けなかった | [開く](https://www.mlit.go.jp/jutakukentiku/build/content/001381500.pdf) | コードの字は二次資料で読んだと文に書いて有る。今の本文を官報で読む要が有る。判定には使わない（区分は人の入力） |
| D50 | 準不燃・不燃・難燃材料の告示 | src/app/StructureInputsDialog.cpp:157 | 平12建告1400・1401・1402号 | 不燃1400・準不燃1401・難燃1402 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006465.pdf) |  |
| D51 | 立面図に書く軒裏 | FireEnvelope.cpp:819<br>DrawingSetCheck.cpp:47 | 規則1条の3第1項 表一（ろ） | 2面以上の立面図に明示 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| D52 | 住宅用防災機器の表 | DrawingSetCheck.cpp:55 | 規則1条の3 表二（六十五） | 表二（六十五） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| D53 | 住宅用防災機器の表の名（工程3の行） | RegionalRules.cpp:679 | 規則1条の3第1項 表二（六十五） | 表1 | 表二の（六十五）項。表一には無い | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325M50004000040) | 感知器を1つも置いていない時、工程3「住宅用防災機器」の文に「規則第1条の3 表1」と出る。DrawingSetCheck.cpp:55 は表二（六十五）と書いていて、2つの文が食い違う。判定は変わらない。直す案：「規則第1条の3 第1項 表二（六十五）」 |
| D54 | 警報器：就寝の居室 | RegionalRules.cpp:215 | 消防法施行令5条の7第1項1号イ | 寝室ごと | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/336CO0000000037) |  |
| D55 | 警報器：寝室の階の階段の上端 | RegionalRules.cpp:262 | 消防法施行令5条の7第1項1号ロ・省令138号7条1号 | 避難階を除く寝室の階から直下階への階段の上端 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/336CO0000000037) | 上端に置く事は省令7条1号 |
| D56 | 警報器：3階以上の寝室 | RegionalRules.cpp:310<br>RegionalRules.cpp:311 | 省令138号4条1号 | 避難階を数えず上へ2以上（1階が避難階なら3階以上）→ 2つ下の階の階段の下端 | 同じ（消防安第220号の例：3階のみ寝室→2階から1階への階段の下端） | 合う | [開く](https://laws.e-gov.go.jp/law/416M60000008138) | 上端に有れば要らない括弧書きも見ている |
| D57 | 警報器：寝室が避難階だけの時の最上階 | RegionalRules.cpp:268<br>RegionalRules.cpp:263 | 省令138号4条2号 | 居室のある最上階が避難階の1つ上（2階）でも、階段の上端を求める | 「避難階から上方に数えた階数が二以上である階」に限る＝1階が避難階なら3階以上 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/416M60000008138) | 同じ言葉を、同じ条の1号ではコードも +2（3階以上）と読むのに、2号だけ +1。消防庁 防火安全室長 通知 消防安第220号（平16.11.26、https://www.fdma.go.jp/laws/tutatsu/assets/161126an220.pdf 1〜2頁、絵で読んだ）の例も「3階建ての住宅で、1階のみに就寝の室が有り、3階にも居室がある時、3階から2階に通ずる階段の上端」。docs/research/home_fire_alarm_ord138_art4_art7.md 37・41・43行も3階以上と書く。効果：2階建てで寝室が1階だけ、2階に居室が有る家で、国の基準では要らない2階の階段の上端を「省令第4条第2号」として求め、無ければ「要確認」。余分に求める側で危なくはないが根拠の条が誤り。条例で階段を求める市町村では別の根拠で要る事が有る。直す案：evacuation + 2 にする（試験 RulesFire.BedroomsOnlyOnTheGroundFloorNeedTheStairFromTheTopStorey も2階で期待しているので直す） |
| D58 | 警報器：7 m²以上の居室が5以上 | RegionalRules.cpp:323<br>RegionalRules.cpp:321<br>RegionalRules.cpp:329 | 省令138号4条3号 | 7 m²以上の居室が5以上ある階の廊下 等 | 同じ（イ廊下、ロ直下階への階段の上端、ハ直上階からの階段の下端） | 合う | [開く](https://laws.e-gov.go.jp/law/416M60000008138) | ちょうど 7 m²・5室は入る。床面積は壁の中心線で測る |
| D59 | 警報器：天井付けの離れ | RegionalRules.cpp:29<br>src/app/PropertiesPanel.cpp:2734 | 省令138号7条2号イ | 壁・はりから0.6 m以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/416M60000008138) | ちょうど 0.6 m は可（d &lt; 0.6 だけを外す）で同じ |
| D60 | 警報器：壁付けの高さ | RegionalRules.cpp:30<br>src/app/PropertiesPanel.cpp:2735 | 省令138号7条2号ロ | 天井から下へ0.15 m以上0.5 m以内 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/416M60000008138) | 両端を含み同じ。感知器の中心で測る事はコードが決めた（画面に書いて有る） |
| D61 | 警報器：吹出し口からの離れ | RegionalRules.cpp:31 | 省令138号7条3号 | 1.5 m以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/416M60000008138) | 給気口（supply_vent）だけを見る。エアコンの吹出し口は見ていない（文は「給気口から」） |
| D62 | 警報器：種別 | RegionalRules.cpp:219<br>RegionalRules.cpp:253<br>RegionalRules.cpp:295<br>ほか 1 か所 | 省令138号7条4号の表 | 寝室・階段は光電式、廊下はイオン化式か光電式 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/416M60000008138) |  |
| D63 | 警報器：天井の無い室 | RegionalRules.cpp:477 | 省令138号7条2号 | 屋根の下面を天井とみなし要確認 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/416M60000008138) |  |
| D64 | 警報器：免除の設備 | RegionalRules.cpp:576 | 消防法施行令5条の7第1項3号・省令138号6条 | スプリンクラー設備・自動火災報知設備など | 有効範囲内は設置しないことができる | 合う | [開く](https://laws.e-gov.go.jp/law/336CO0000000037) | 免除を入れても要確認のまま |
| D65 | 令117条の階数 | Schedules.cpp:6119<br>Schedules.cpp:6075<br>Schedules.cpp:6126 | 令117条1項 | 階数3以上（階のレベルの数） | 階数が三以上である建築物 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 数（3以上）は同じだが数え方が違う。floorLevels（6022行）は階のレベルを全部数え、架構が足した「木造架構 1 1FL」「木造架構 1 2FL」を 1FL・2FL と別の階に数える。同じ字のレベルを FireEnvelope.cpp:64-74 は「2階建てが4階と数えられた」として1つにまとめているが、ここは直っていない。今の架構は普通は 1FL に合わせて別のレベルを作らない（ConstructionFrame.cpp:1213-1240）が、前の版のファイル・土台と床が GL の上で組めない時・架構が2つ以上の時は今も両方残る。効果：1FL・2FL と架構のレベルが両方有る2階建て住宅で「階数 4」となり、避難施設の規定が「要確認」（正しくは「対象外」）、令126条の行も余分に出る。文の「階数」も誤る。直す案：floorLevelStorey の値ごとに1つにまとめて数える（FireEnvelope の storeys と同じ関数を使う）。試験は走らせていない（コードを読んだ結果） |
| D66 | 令117条の延べ面積 | Schedules.cpp:6120 | 令117条1項 | 1,000 m²超 | 1,000 m²をこえる | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D67 | 令116条の2の採光 | Schedules.cpp:6112 | 令116条の2第1項1号 | 床面積の1/20以上なら無窓でない | 1/20以上 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 令117条の適用は、その居室を「有する階」だけ。文は「当たるかもしれません」止まり |
| D68 | 令126条の手すり | Schedules.cpp:6155<br>Schedules.cpp:6137<br>Schedules.cpp:6163 | 令126条1項 | 2階以上のバルコニー 1.1 m以上 | 1.1 m以上 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | ちょうど 1,100 mm は可で同じ |
| D69 | 第2号・第3号の規模 | AttachmentExemption.cpp:141<br>AttachmentExemption.cpp:168 | 法6条1項2号 | 2以上の階数 又は 200 m²超 → 第2号 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| D70 | 令10条3号の住宅 | AttachmentExemption.cpp:192<br>AttachmentExemption.cpp:190 | 令10条3号 | 1/2以上 又は 50 m²超は除く、防火・準防火地域の外 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D71 | 令10条3号イの法の条 | AttachmentExemption.cpp:93<br>AttachmentExemption.cpp:49<br>AttachmentExemption.cpp:90 | 令10条3号イ・ロ | 法21〜25・27条、35条の2 など | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D72 | 令10条4号イの法の条 | AttachmentExemption.cpp:94<br>AttachmentExemption.cpp:81<br>AttachmentExemption.cpp:86<br>ほか 2 か所 | 令10条4号イ・ロ | 4号は法21・28条1項2項・29・30・31条1項・32・33・37条だけ | 同じ（22〜25条・27条・35条の2・令20条の3・5章の2 は入らない） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| D73 | 明示を要しない事項 | AttachmentExemption.cpp:197<br>AttachmentExemption.cpp:54 | 規則1条の3第5項2号 表二（に） | 3号は3つ、4号は筋かい・通し柱の2つ | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| D74 | 表二の番号 | AttachmentExemption.cpp:88<br>AttachmentExemption.cpp:57<br>AttachmentExemption.cpp:61<br>ほか 3 か所 | 規則1条の3第1項 表二 | (四)法23、(九)法28、(十)法28の2、(十七)法37、(二十三)法52、(二十七)法55、(二十八)法56 | 同じ（7つとも本文の項で見た） | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| D75 | 消防の同意 | PermitIntake.cpp:133<br>PermitIntake.cpp:130<br>PermitIntake.cpp:139 | 法93条1項・令147条の3 | 防火・準防火地域内の一戸建て、長屋 | 防火・準防火の外の一戸建ては同意が要らない。長屋・共同住宅は要る | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 受付書式の条件の写し。令147条の3：外の区域でも住宅以外が1/2以上か 50 m²超の兼用住宅は同意が要る。一戸建ての兼用住宅は「該当しない（候補）」と出るが「該当時に確認」と付く |
| D76 | 軽微な変更 第十五号 | PermitChanges.cpp:242 | 規則3条の2第1項15号 | イ・ロを除く | イの(1)歩行距離が長くなる物・(2)避難階段の開口部、ロは令126条の7の値の範囲を超える物だけ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) | コードの短い言い方は除く範囲が本文より広い（安全側、「当たらないか確かめる」と書く） |
| D77 | ガス漏れ警報設備 | Mep.cpp:778 | 令129条の2の4第1項8号 | 3階以上の共同住宅等 | 3階以上の階を共同住宅に使う建築物 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 昭56建告1099号の本文は開いていない。目安の文だけで判定は無い |
| D78 | 防火区画の記録 | FireCompartments.cpp:259 | 令112条19項 | 区画の要否は判定せず、常時閉鎖・自動閉鎖・遮煙を記録 | 常時閉鎖か随時閉鎖 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 令112条の改正（令8告示1354号の区画不要の建築物など）は使っていない。値が無いので古くなる所も無い |

### 5. 高さ・斜線・日影・容積・建蔽・道路・申請の図書

| # | 項目 | ファイルと行 | 条・号 | コードの値 | 本文の値 | 判定 | 本文 | 備考 |
|---|---|---|---|---|---|---|---|---|
| E1 | 外壁の後退距離 | Zoning.cpp:217 | 法54条1項 | 低層1・2種と田園住居だけに掛かる | 低層1・2種、田園住居 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E2 | 外壁の後退距離 | Zoning.cpp:405 | 法54条2項 | 限度は 1.5 m か 1 m | 1.5 m 又は 1 m | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E3 | 外壁の後退距離の緩和 | Zoning.cpp:454 | 令135条の22第1号 | 中心線の長さの合計 3 m 以下は除く候補（要確認） | 3 m 以下 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 階を重ねて平面で1回だけ数える測り方は告示・令に無い（コードの文に「平面で、各階を重ねて」と書いて有る） |
| E4 | 外壁の後退距離の緩和 | Zoning.cpp:443 | 令135条の22第2号 | 物置等：軒高 2.3 m 以下・床面積 5 ㎡ 以内（照らさないと書く） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E5 | 道路の後退（42条2項） | Zoning.cpp:152<br>AreaEvidence.cpp:394 | 法42条2項 | 4 m 未満の2項道路：中心線から 2 m | 中心線から水平距離 2 m（6 m 区域は 3 m、片側が崖地等なら反対側から 4 m） | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 6 m の指定区域（42条1項かっこ書）と崖地・川の片側後退は入力に無く、別の行で「要確認」（AreaEvidence.cpp の注）。 |
| E6 | 容積率（前面道路） | Zoning.cpp:535 | 法52条2項 | 最大の幅員 12 m 以上なら第2項は掛からない | 12 m 未満の時に掛かる | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 12 m ちょうどは掛からない：同じ |
| E7 | 容積率（前面道路） | Zoning.cpp:552 | 法52条2項1〜3号 | 低層・田園・中高層・住居系 4/10、その他 6/10 | 4/10・4/10（指定 6/10）・6/10（指定 4/10・8/10） | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 特定行政庁の指定区域は注で書く |
| E8 | 容積率（前面道路）の端数 | Zoning.cpp:607<br>Zoning.cpp:556 | 法52条2項 | 道路の容積率の限度を整数の % に四捨五入してから計画の値と比べる | 幅員 × 4/10 の値そのまま（丸めの規定なし） | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 幅員に cm の端数があると限度が最大 0.5 ポイント上がる。例：幅員 5.47 m・第一種低層・指定 300 %：限度 218.8 % が 219 % になり、計画 218.90 % が「≦」と出る（本文では超過）。5.42 m（216.8→217）も同じ。直し：四捨五入をやめ小数2位まで（切り捨て）で比べる。文の側（out.note の fixed(out.percent, 0)）も同じ丸め |
| E9 | 建蔽・容積の比べ | Zoning.cpp:621 | 法53条1項・52条1項 | 限度の値以下なら内 | 超えてはならない（以下） | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 角地・防火の緩和（53条3項・6項）は見ていないと文に有る（安全側） |
| E10 | 高さの限度 | Zoning.cpp:654 | 法55条1項 | 高さ ≦ 都市計画の限度 | 10 m 又は 12 m の限度を超えない | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E11 | 二以上の前面道路 | RoadZones.cpp:231 | 令132条1項・134条2項 | 最大幅員の道路から 2 倍以内かつ 35 m 以内 | 2 倍以内・35 m 以内 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E12 | 二以上の前面道路 | RoadZones.cpp:234 | 令132条1項 | その他の道路の中心線から 10 m を超える区域 | 中心線から 10 m を超える | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E13 | 二以上の前面道路 | RoadZones.cpp:233 | 令132条2項 | 2 倍（4 m 未満は 10 m − 幅員/2）以内、35 m 以内 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E14 | 反対側の公園（二以上の道路） | RoadZones.cpp:217 | 令134条2項 | (幅員＋公園の幅)×2、35 m 以内 | 公園の反対側の境界線から前面道路の境界線までの 2 倍・35 m | 2 通り（変えない） | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 「当該前面道路の境界線」が敷地側か公園側かの2通り。コードは敷地側と読み、画面に「要確認」と出す |
| E15 | 道路と敷地の高低差 | RoadZones.cpp:115 | 令135条の2第1項 | 1 m 以上高い時、(差−1 m)/2 だけ道路が高いとみなす | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 差がちょうど 1 m では 0 で境目は影響なし |
| E16 | 日影規制の地域 | ShadowRegulation.cpp:50 | 法別表第四 | 三の項：住居3・近商・準工 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E17 | 日影規制の対象（一の項） | ShadowRegulation.cpp:259 | 法別表第四（ろ）一の項 | 軒 7 m 超 又は 地階を除く階数 3 以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E18 | 日影規制の対象（二・三の項、対象区域外） | ShadowRegulation.cpp:259 | 法別表第四（ろ）・56条の2第4項 | 高さ 10 m 超 | 10 m 超 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 令2条1項6号ロの屋上部分（1/8 以内・5 m まで）の不算入は見ず、高い側（安全側）と文に有る |
| E19 | 日影時間 | ShadowRegulation.cpp:74 | 法別表第四（に） | (一)3/2 (二)4/2.5 (三)5/3 時間 | 道の外は同じ。道（北海道）の区域内は 2/1.5・3/2・4/2.5 時間 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 北海道の値の扱いは次の行 北海道（道の区域）以外の話。道の値は別の行に「違う」で記録 |
| E20 | 日影規制（北海道の時間） | ShadowRegulation.cpp:74<br>ShadowRegulation.cpp:75 | 法別表第四（に） | 北海道の敷地でも 3・2／4・2.5／5・3 時間（三の項は 4・2.5／5・3） | 道の区域内は （一）2・1.5、（二）3・2、（三）4・2.5 時間。三の項は（一）3・2、（二）4・2.5 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | assets/regions/jp-01.json に北海道条例58条の表が有り「規制の時間」に出る。例：北海道・第一種中高層（二）号：コードは 4・2.5 時間、本文は 3・2 時間（緩い側に誤る）。直し：地域が北海道（jp-01 とその市町村）の時は道の値を使う。日影図そのものは未評価なので判定ではなく文の誤り |
| E21 | 日影規制（北海道の時刻） | ShadowRegulation.cpp:78<br>ShadowRegulation.cpp:413 | 法56条の2第1項 | どの地域でも 8〜16 時 | 8〜16 時、道の区域内は 9〜15 時 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 北海道の敷地で時刻が誤り。直しは上の行と一緒に |
| E22 | 日影規制の対象（地域のデータの文） | Region.cpp:522 | 法別表第四（ろ）一の項 | 軒 7 m・高さ 10 m 以下なら対象外（文） | 軒 7 m 超 又は 地階を除く階数 3 以上 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 地域のデータの説明文だけの誤り（階数 3 以上が抜け）。判定（ShadowRegulation.cpp の iOver）は階数も見ていて合う。例：第一種低層・軒 6.9 m・3 階建ては対象。直し：「（地階を除く階数 2 以下で）」を足す |
| E23 | 日影の測定面 | ShadowRegulation.cpp:306 | 法別表第四（は） | 一の項・四の項イは 1.5 m、他は条例・データの値 | 一・四イ 1.5 m、二・三 4 又は 6.5 m、四ロ 4 m | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E24 | 日影の測定面（条例に無い時） | Region.cpp:521 | 平成14年法律第85号 附則2条3項 | 条例に高さの定めが無い道県は 4 m（assets/regions の default_plane_m） | 条例で指定するまでの間 4 m とみなす | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | jp-01 の note は「附則の文は長野県の解説の引用で読んだ」と書くが、e-Gov の法の本文の附則に有り、値は合う |
| E25 | 容積率の限度の端数（申請書・工程の文） | PermitApplication.cpp:864<br>Schedules.cpp:5286 | 法52条2項 | 第三面 7 ハに道路の限度を整数 % に四捨五入して書く | 幅員 × 4/10（6/10）の値そのまま | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 例：幅員 5.47 m の第一種低層・指定 300 %：限度 218.8 % を申請書に 219 % と書く。工程 10 の行（Schedules.cpp）は判定は丸めない値でするが文は丸めるので「218.90 % ＞ 219 %」と出る。同じ計画で Zoning.cpp の計画概要の行は「≦」（別の行に記録）。直し：小数 2 位（切り捨て）で書く |
| E26 | 容積率（工程 10 の比べ） | Schedules.cpp:5284 | 法52条1・2項 | 指定と道路の小さい方と、丸めずに比べる | 12 m 未満は 1 項と 2 項の両方 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E27 | 敷地面積 | AreaEvidence.cpp:427 | 令2条1項1号 | 2項道路の後退部分は敷地面積に入れない | 2・3・5項のみなし線と道の間は算入しない | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 3項・5項は入力から分からないので「要確認」と注記が有る |
| E28 | 建築面積（軒・庇） | Schedules.cpp:7271<br>BalconyArea.cpp:72<br>Porch.cpp:251 | 令2条1項2号 | 1 m 以上突き出た軒等は端から 1 m 後退 | 1 m 以上突き出た物は端から 1 m 後退した線 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 工場・倉庫の特例軒等（1 m 以上 5 m 未満は不算入、5 m 以上は大臣の定める距離。令和5年国交告143号）と高い開放性（平5建告1437号）は「未評価」と注記（Schedules.cpp「特例軒等、高い開放性の指定」）。その時は建築面積が大きめに出る |
| E29 | 地盤面 | GroundLevel.cpp:52 | 令2条2項 | 高低差 3 m を超える時だけ 3 m 以内ごとに区分 | 3 m 超で区分 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 3 m ちょうどは一つの地盤面：同じ |
| E30 | 容積率の不算入（車庫） | Modeler.cpp:14202 | 令2条3項1号 | 1/5 | 1/5 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E31 | 容積率の不算入（備蓄倉庫） | Modeler.cpp:14203 | 令2条3項2号 | 1/50 | 1/50 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E32 | 容積率の不算入（蓄電池） | Modeler.cpp:14204 | 令2条3項3号 | 1/50 | 1/50 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E33 | 容積率の不算入（自家発電） | Modeler.cpp:14205 | 令2条3項4号 | 1/100 | 1/100 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E34 | 容積率の不算入（貯水槽） | Modeler.cpp:14206 | 令2条3項5号 | 1/100 | 1/100 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E35 | 容積率の不算入（宅配ボックス） | Modeler.cpp:14207 | 令2条3項6号 | 1/100 | 1/100 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E36 | 容積率の不算入（昇降路・共用廊下） | Modeler.cpp:14209<br>Modeler.cpp:14208 | 法52条6項 | 限度なしで不算入 | 1号 昇降機の昇降路（令135条の16）、2号 共用の廊下・階段 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 3号（認定機械室等）は「未評価」と注記 |
| E37 | 地階の住宅の不算入 | Basement.cpp:40 | 法52条3項 | 天井が地盤面から 1 m 以下 | 1 m 以下 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E38 | 地階の住宅の不算入の限度 | Basement.cpp:229 | 法52条3項 | 住宅等の床面積の合計（6項各号の部分を除く）の 1/3 | 1/3 を限度 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E39 | 地階 | Basement.cpp:39 | 令1条2号 | 床から地盤面まで天井高の 1/3 以上 | 1/3 以上 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E40 | 出窓 | BayWindow.cpp:25 | 昭61住指発115号 1(10)イ | 30 cm 以上 | 30 cm 以上 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/sgml/100/81000126/81000126.html) |  |
| E41 | 出窓 | BayWindow.cpp:614 | 昭61住指発115号 1(10)ロ | 出 50 cm 未満 | 50 cm 以上突き出ていない（50 cm ちょうどは外れる） | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/sgml/100/81000126/81000126.html) |  |
| E42 | 出窓 | BayWindow.cpp:615 | 昭61住指発115号 1(10)ハ | 見付けの 1/2 以上が窓 | 1/2 以上 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/sgml/100/81000126/81000126.html) |  |
| E43 | ポーチの床面積 | Porch.cpp:1112 | 昭61住指発115号 1(2) | 原則不算入、屋内的用途なら算入 | 同じ | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/sgml/100/81000126/81000126.html) |  |
| E44 | 小屋裏物置（階） | AtticStorage.cpp:129<br>AtticStorage.cpp:126 | 平12住指発682号 第1 5(2) | 内法高 1.4 m 以下かつ存する階の床面積の 1/2 未満なら階にしない | 1.4 m 以下・1/2 未満 | 合う | [開く](https://www.mlit.go.jp/notice/noticedata/sgml/105/81000288/81000288.html) |  |
| E45 | 道路斜線（別表第三 一・三の項） | Schedules.cpp:3268 | 法別表第三 一・三の項 | 200 以下 20 m、300 以下 25、400 以下 30、超 35 m | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E46 | 道路斜線（別表第三 二の項） | Schedules.cpp:3263 | 法別表第三 二の項 | 20〜50 m（5 m 刻み）、1.5 | 400 以下 20、600 以下 25、800 以下 30、1000 以下 35、1100 以下 40、1200 以下 45、超 50 m | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E47 | 道路斜線（勾配） | Schedules.cpp:3277<br>src/app/MainWindow.cpp:10380 | 法別表第三（に） | 住居系 1.25、商業・工業系 1.5 | 1.25／1.5 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 四・五の項（高層住居誘導地区・指定なし）は値を出さず断る。12 m 以上の住居系（56条3・4項の 1.5）は「別に確認」と画面に出し試算しない |
| E48 | 道路斜線（道路より高い敷地） | Schedules.cpp:3247 | 令135条の2第1項 | (高低差−1 m)/2 | 1 m 以上高い時、(差−1)/2 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E49 | 北側斜線の立上り | Schedules.cpp:3937 | 法56条1項3号 | 5 m（低層・田園）か 10 m（中高層）、1.25 | 1.25、5 m／10 m | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | どちらかは人が選ぶ。隣地斜線（20/31 m・1.25/2.5）はコードに値が無く人の入力 |
| E50 | 指定概要の選び（高さの限度） | Schedules.cpp:5702 | 法55条1項 | 10 m か 12 m | 10 m 又は 12 m | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E51 | 建物の区分 | Schedules.cpp:5677<br>AttachmentExemption.cpp:141<br>Schedules.cpp:5677 | 法6条1項 | 1号 特殊建築物 200㎡超、2号 2階以上又は 200㎡超、3号 その他 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E52 | 添付を要しない図書（新3号） | AttachmentExemption.cpp:48 | 規則1条の3第5項2号 表二 | 付近見取図・配置図・各階平面図以外は不要 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E53 | 添付を要しない図書（明示しない事項） | AttachmentExemption.cpp:197 | 規則1条の3第5項2号 表二（に） | 一戸建て（令10条3号）は 3 つ、4号は 2 つ | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E54 | 添付を要しない図書（兼用住宅） | AttachmentExemption.cpp:192 | 令10条3号 | 1/2 以上 又は 50㎡ 超なら 4号 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E55 | 添付を要しない図書（規定の範囲） | AttachmentExemption.cpp:20 | 令10条4号 | 4号イ・ロの条の列 | 同じ（表二の項番号 四・九・十・十七・二十三・二十四・二十七・二十八 も 23・28・28の2・37・52・53・55・56条で合う） | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E56 | 申請図書（表二の項：外壁後退） | Zoning.cpp:478<br>SitePlanMarks.cpp:8 | 規則1条の3 表二 | 表二（二十六）＝法54条 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E57 | 申請図書（表二の項：消防） | DrawingSetCheck.cpp:55 | 規則1条の3 表二 | 表二（六十五） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E58 | 申請図書（表二の項：衛生・階段） | DrawingSetCheck.cpp:49 | 規則1条の3 表二 | 表二（十六） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E59 | 申請図書（付近見取図） | DrawingSetCheck.cpp:63 | 規則1条の3 表一 | 表一（い） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E60 | 申請図書（設計者の氏名） | DrawingSetCheck.cpp:70 | 規則1条の3第1項1号 | 正本の図書に設計者の氏名 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) | 2026年の改正で入った「建築物等情報モデル図書申請」の誓約書（1項3号の2）は、BIM 図面審査を使う時だけの書類で、提出図書の一覧には無い（使う申請者には一覧の不足になる） |
| E61 | 申請図書（排水） | SiteDrainage.cpp:79 | 規則1条の3第4項 表一（三） | 表五（三）＝法31条 | 法31条1項の便所は第4項 表一（三）。第1項の表五（三）は令70条の大臣が定める場合の図書で、法31条ではない | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325M50004000040) | 根拠の条の番号だけの誤り（未入力・不足の判定は同じ）。直し：「規則第1条の3 第1項 表一 配置図・第4項 表一（三）法第31条」。浄化槽は同（四） |
| E62 | 計画の変更（軽微） | PermitChanges.cpp:195 | 規則3条の2第1項2〜6号 | 高さの減少＝3号ほか 2・4・5・6号 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E63 | 計画の変更（開口部） | PermitChanges.cpp:246 | 規則3条の2第1項15号 | 15号 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E64 | 計画の変更（設備・天井・間仕切） | PermitChanges.cpp:333 | 規則3条の2第1項11・12・16号 | 16号（設備）、12号（天井）、11号（間仕切） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E65 | 建築士の資格（一級） | ArchitectCheck.cpp:117 | 士法3条1項3号 | 木造以外 300㎡超・16 m 超・地上4階以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC1000000202) |  |
| E66 | 建築士の資格（特殊用途） | ArchitectCheck.cpp:115 | 士法3条1項1号 | 学校・病院・集会場など 500㎡ 超 | 500㎡ 超。オーディトリアムの無い集会場は除く | 合う | [開く](https://laws.e-gov.go.jp/law/325AC1000000202) | 除く集会場も一級と出る（安全側）。その断りは画面に無いので、注を足すとよい |
| E67 | 建築士の資格（木造） | ArchitectCheck.cpp:116 | 士法3条1項2号 | 16 m 超・地上4階以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC1000000202) |  |
| E68 | 建築士の資格（1,000㎡） | ArchitectCheck.cpp:118 | 士法3条1項4号 | 1,000㎡ 超かつ 2 階以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC1000000202) |  |
| E69 | 建築士の資格（二級） | ArchitectCheck.cpp:120<br>ArchitectCheck.cpp:119 | 士法3条の2第1項2号 | 100㎡（木造 300㎡）超 又は 3 階以上 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC1000000202) |  |
| E70 | 建築士の資格（木造建築士） | ArchitectCheck.cpp:121 | 士法3条の3第1項 | 木造 100㎡ 超 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC1000000202) |  |
| E71 | 図書の保存 | SubmissionSet.cpp:158 | 士法規則21条4・5項 | 15 年、令46条4項・47条1項の図書 | 作成した日から起算して 15 年 | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000038) |  |
| E72 | 申請書の様式（第三面 7） | PermitApplication.cpp:867 | 規則 別記第二号様式 第三面 | 項・条の番号と欄 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/api/2/attachment/325M50004000040_20261101_508M60000800085?src=./pict/2FH00000088447.pdf) | 令和8年11月1日施行の版の図で照合。第二〜第六面の欄の番号・条項号を通して見て同じ（法52条1・2項、53条1項、56条7項、令108条の4・109条の5・109条の7・110条、6条の3・18条5項、6条の4、令10条、令39条3項、令81条、法20条、令137条の2） |
| E73 | 申請書の様式（特例） | PermitApplication.cpp:1023 | 規則 別記第二号様式 第四面 11 | 18条5項ただし書 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/api/2/attachment/325M50004000040_20261101_508M60000800085?src=./pict/2FH00000088447.pdf) | 法18条5項は今の本文でも構造計算適合性判定の項 |
| E74 | 申請書の数（10㎡） | PermitApplication.cpp:359 | 規則 別記第二号様式 注意4 ⑱ | 延べ面積 10㎡ を超える物を数える | 10㎡ を超える | 合う | [開く](https://laws.e-gov.go.jp/api/2/attachment/325M50004000040_20261101_508M60000800085?src=./pict/2FH00000088447.pdf) |  |
| E75 | 概要書の様式 | PermitApplication.cpp:1129 | 規則 別記第三号様式 第二面 | 第二面 18・19（法12条1項・3項） | 同じ（19 は 12条3項） | 合う | [開く](https://laws.e-gov.go.jp/api/2/attachment/325M50004000040_20261101_508M60000800085?src=./pict/2FH00000080849.pdf) |  |
| E76 | 申請書の様式（今の版） | PermitApplication.cpp:819 | 規則 別記第二号様式（令和8年11月24日施行の版） | 令和8年11月1日施行の版の欄 | e-Gov の今の版の第二号様式は図のファイル名が空 | 開けなかった | [開く](https://laws.e-gov.go.jp/law/325M50004000040)（絵・表で読んだ） | 開けたのは 1 つ前の版（11月1日施行）だけ。11月24日施行の版（令和8年国交省令第88号）で欄や注意が変わったかは見ていない。図が出たら突き合わせる |
| E77 | 地区計画の条例 | DistrictPlan.cpp:24<br>DistrictPlan.cpp:475<br>DistrictPlan.cpp:666 | 法68条の2第1項・令136条の2の5 | 条の番号 | 5号 壁面の位置、6号 高さの最高限度、10号 垣又は柵 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 号の番号（5・6・10）も合う |
| E78 | 地区計画の届出 | DistrictPlan.cpp:412<br>DistrictPlan.cpp:1154 | 都市計画法58条の2第1項 | 着手の 30 日前まで | 30 日前まで | 合う | [開く](https://laws.e-gov.go.jp/law/343AC0000000100) |  |
| E79 | 地区計画の内外にわたる敷地 | DistrictPlan.cpp:807 | 法68条の8 | 按分 | 条例の限度を 52条・53条の限度とみなし、52条7項・53条2項（按分）を適用 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E80 | 緑化率 | DistrictPlan.cpp:409 | 都市緑地法41条 | 39条・41条 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/348AC0000000072) |  |
| E81 | 地区整備計画が無い区域 | DistrictPlan.cpp:767 | 都市計画法12条の5第8項・58条の2第1項 | 制限・届出なし | 地区整備計画が定められている区域に限り届出 | 合う | [開く](https://laws.e-gov.go.jp/law/343AC0000000100) | 例外：再開発等促進区・開発整備促進区で施設の配置・規模が定められた所は地区整備計画が無くても届出が要る（58条の2第1項かっこ書）。文には無い（住宅の敷地では稀） |
| E82 | 道路の種別 | src/app/SiteInputDialogs.cpp:97 | 法42条 | 42条1項1〜5号・2項の要点 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) | 3号の要点の言葉も本文の意味と合う。4号の「二年以内にその事業が執行される予定」は書いていない |
| E83 | 塀（補強CB） | SiteFence.cpp:19<br>SiteFence.cpp:25<br>SiteFence.cpp:26 | 令62条の8 | 高さ 2.2 m 以下、厚さ 15（2 m 以下 10）cm、径 9 mm、80 cm、3.4 m・1/5、35・30 cm、1.2 m 以下は 5・7号を除く | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E84 | 塀（組積造） | SiteFence.cpp:27 | 令61条 | 1.2 m 以下、1/10、4 m・1.5 倍、根入れ 20 cm | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E85 | 建築基準関係規定（ほかの法令） | OtherLaws.cpp:28 | 令9条 | 令9条の号（7・8・9・12・15・16） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) | 8 下水道 10-1・3、9 盛土 12・16・30・35、12 都計 29・43、15 浄化槽 3の2、16 特定都市河川 10 も通して合う |
| E86 | 建設リサイクルの届出 | OtherLaws.cpp:48 | 建設リサイクル法10条1項 | 7 日前 | 7 日前 | 合う | [開く](https://laws.e-gov.go.jp/law/412AC0000000104) | 規模（新築 500㎡・解体 80㎡）は同法施行令2条1項の本文で合う |
| E87 | 埋蔵文化財の届出 | OtherLaws.cpp:52 | 文化財保護法93条1項 | 60 日前 | 60 日前 | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0100000214) |  |
| E88 | 農地の転用 | OtherLaws.cpp:42 | 農地法4条1項 | 4条1項・5条1項 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/327AC0000000229) |  |
| E89 | 道路の使用 | OtherLaws.cpp:46 | 道路交通法77条1項 | 77条1項 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/335AC0000000105) |  |
| E90 | 盛土の届出 | OtherLaws.cpp:35 | 盛土規制法27条1項 | 27条1項 | 特定盛土等規制区域の届出（30 日前） | 合う | [開く](https://laws.e-gov.go.jp/law/336AC0000000191) |  |
| E91 | 構造の区分（木造） | OtherLaws.cpp:214<br>OtherLaws.cpp:218 | 法20条1項2・3号 | 2号 4階以上・16 m 超、3号 3階以上・300㎡ 超 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E92 | スロープ | Porch.cpp:1302 | 令26条1項1号 | 1/8 | 1/8 を超えない | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E93 | スロープ（幅・手すり） | Porch.cpp:1310 | 令23条1項ただし書・3項、25条4項 | 60 cm・10 cm・高さ 1 m 以下は手すり不要 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |
| E94 | バリアフリーの傾斜路 | Porch.cpp:1325<br>src/app/PorchDialog.cpp:321 | バリアフリー法施行令19条2項4号 | 19条2項4号：1/12・120/90 cm・75 cm ごと踏幅 150 cm | 同じ（改正後の条番号 19条） | 合う | [開く](https://laws.e-gov.go.jp/law/418CO0000000379) |  |
| E95 | バリアフリーの義務 | Porch.cpp:1325 | バリアフリー法施行令9条 | 特別特定建築物 2,000㎡ 以上 | 2,000㎡（公衆便所 50㎡） | 合う | [開く](https://laws.e-gov.go.jp/law/418CO0000000379) |  |
| E96 | 申請図書（換気の根拠） | Schedules.cpp:1675 | 規則1条の3第1項 表二 | 表1 と書く | 第1項 表二（十） | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/325M50004000040) | 根拠の表の名だけの誤り（未入力の判定は同じ）。直し：「規則第1条の3 第1項 表二（十）」 |
| E97 | 申請図書（配管設備の使用材料表） | DrawingSetCheck.cpp:1424<br>src/app/MepDialog.cpp:41 | 規則1条の3第4項 表一 | 第4項 表一（十） | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| E98 | 道路内の建築制限 | DrawingSetCheck.cpp:486<br>CommandApi.cpp:10220 | 法44条1項 | 道路に突き出せない | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325AC0000000201) |  |
| E99 | 道路斜線の後退距離の算定 | InputDiffers.cpp:56 | 令130条の12 | 令130条の12 | 後退距離の算定で除く部分 | 合う | [開く](https://laws.e-gov.go.jp/law/325CO0000000338) |  |

### 6. 省エネ

| # | 項目 | ファイルと行 | 条・号 | コードの値 | 本文の値 | 判定 | 本文 | 備考 |
|---|---|---|---|---|---|---|---|---|
| F1 | UA の基準値 | EnvelopePerformance.cpp:245 | 基準省令1条1項2号イ(1)の表 | 1〜8地域 0.46・0.46・0.56・0.75・0.87・0.87・0.87・なし | 同じ（表の8行を全部見た） | 合う | [開く](https://laws.e-gov.go.jp/law/428M60001400001) |  |
| F2 | ηAC の基準値 | EnvelopePerformance.cpp:251 | 基準省令1条1項2号イ(1)の表 | 5〜8地域 3.0・2.8・2.7・6.7、1〜4地域なし | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/428M60001400001) |  |
| F3 | 基準値の境目 | EnvelopePerformance.cpp:439 | 基準省令1条1項2号イ(1) | 端数処理した後の値が基準値以下なら満たす | 数値以下 | 合う | [開く](https://laws.e-gov.go.jp/law/428M60001400001) | 等しい時は満たす。丸めた後の値で比べる（3-2 §8 と同じ） |
| F4 | UA の端数 | EnvelopePerformance.cpp:28<br>EnvelopePerformance.cpp:446 | 建研 技術情報（住宅）第三章第二節 Ver.13 §8.1 | UA は 1/100 切上げ | 1/100 未満切上げ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) |  |
| F5 | ηAH・ηAC の端数 | EnvelopePerformance.cpp:29<br>EnvelopePerformance.cpp:447<br>EnvelopePerformance.cpp:448 | 建研 技術情報（住宅）第三章第二節 Ver.13 §8.2 | ηAH は 1/10 切下げ、ηAC は 1/10 切上げ | ηAH 切下げ・ηAC 切上げ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) |  |
| F6 | 外皮の面積の合計 | EnvelopePerformance.cpp:286 | 建研 技術情報（住宅）第三章第二節 Ver.13 §8.3 式(8) | A_env は土間床等の面積も入れて合計 | 土間床等の面積 A_EF を含む | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) | 3-2 §8.3 式(8) |
| F7 | 温度差係数 | EnvelopePerformance.cpp:201<br>EnvelopeInputs.cpp:303 | 建研 技術情報（住宅）第三章第二節 Ver.13 付録B 表1 | 外気・外気に通じる空間 1.0、通じていない空間・通じる床裏 0.7、住戸 0.0、住戸等 0.05（1〜3）・0.15（4〜8） | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) |  |
| F8 | 方位係数（暖房期） | EnvelopePerformance.cpp:210 | 建研 技術情報（住宅）第三章第二節 Ver.13 付録C 表1 | 8方位×1〜7地域、8地域なし、上面 1.0・下面 0 | 全56値が同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) | 56値を機械で照らした |
| F9 | 方位係数（冷房期） | EnvelopePerformance.cpp:215 | 建研 技術情報（住宅）第三章第二節 Ver.13 付録C 表2 | 8方位×1〜8地域 | 全64値が同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) | 64値を機械で照らした |
| F10 | 外気以外の方位係数 | EnvelopePerformance.cpp:327 | 建研 技術情報（住宅）第三章第二節 Ver.13 付録C | 隣接空間が外気以外は 0 | 0 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) |  |
| F11 | 方位の区分 | EnvelopeInputs.cpp:129 | 建研 技術情報（住宅）第三章第二節 Ver.13 付録C | 真北から ±22.5 度の 8 方位。屋根は上面 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) | ちょうど 22.5 度は時計回り側の方位に入る（本文は境目の決まり無し） |
| F12 | 部位の面積の端数 | EnvelopeInputs.cpp:69 | 建研 技術情報（住宅）第三章第二節 Ver.13 付録A | m² で 1/100 未満を四捨五入 | 1/100 未満を四捨五入 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) | 付録A A.1.3 |
| F13 | 壁の高さの基準 | EnvelopeInputs.cpp:573 | 建研 技術情報（住宅）第三章第二節 Ver.13 付録A 表1 | 床断熱は床レベル、基礎断熱は基礎天端から（下は基礎壁の行）、天井断熱は天井高 | 床断熱 床レベル、基礎断熱 土間床上端か地盤面、屋根断熱 軒高、天井断熱 天井高 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf) | 付録A 表1 で読んだ。基礎断熱は壁＋基礎壁の 2 行で土間床上端・地盤面の高い方まで測るので合計は同じ |
| F14 | 面積比率（外壁） | EnvelopePerformance.cpp:36 | 建研 技術情報（住宅）第三章第三節 Ver.28 表3〜6 | 柱・間柱間 0.17/0.83 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) |  |
| F15 | 面積比率（天井） | EnvelopePerformance.cpp:37 | 建研 技術情報（住宅）第三章第三節 Ver.28 表3〜6 | 桁・梁間 0.13/0.87 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) |  |
| F16 | 面積比率（屋根） | EnvelopePerformance.cpp:38 | 建研 技術情報（住宅）第三章第三節 Ver.28 表3〜6 | たるき間 0.14/0.86 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) |  |
| F17 | 面積比率（床） | EnvelopePerformance.cpp:43 | 建研 技術情報（住宅）第三章第三節 Ver.28 表3〜6 | 床梁・束立の根太間 0.20/0.80、大引間・剛床 0.15/0.85、床梁土台同面 0.30/0.70 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) |  |
| F18 | 熱伝導率 | EnvelopePerformance.cpp:51 | 建研 技術情報（住宅）第三章第三節 Ver.28 付録A 表1 | 天然木材 0.12 | 0.12 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) |  |
| F19 | 熱伝導率 | EnvelopePerformance.cpp:52 | 建研 技術情報（住宅）第三章第三節 Ver.28 付録A 表1 | コンクリート 1.6 | 1.6 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) |  |
| F20 | 和障子の熱抵抗 | EnvelopePerformance.cpp:53 | 建研 技術情報（住宅）第三章第三節 Ver.28 表8・式(6)(7) | ΔR 0.18、U＝0.5U＋0.5/(1/U＋0.18) | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) | シャッター・雨戸・風除室の ΔR は使っていない（U は大きめ＝安全側） |
| F21 | 表面熱伝達抵抗 | EnvelopePerformance.cpp:63<br>EnvelopePerformance.cpp:67<br>EnvelopePerformance.cpp:76 | 建研 技術情報（住宅）第三章第三節 Ver.28 付録A 表3.1 | 外壁 0.11/0.04/0.11、屋根 0.09/0.04/0.09、天井 0.09/0.09、床 0.15/0.04/0.15 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) | 付録A 表3.1 |
| F22 | 外張断熱の低減 | EnvelopePerformance.cpp:168 | 建研 技術情報（住宅）第三章第三節 Ver.28（外張断熱） | 下地材が貫く外張断熱は R×0.9 | 下地材が貫通する時 0.9 倍 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) |  |
| F23 | 土間床等の外周部 Ψ（高い） | EnvelopePerformance.cpp:233 | 建研 技術情報（住宅）第三章第三節 Ver.28 §6.2.1 表13 | 高低差 1 m 未満 0.99、1 m 以上 1.58 | 1未満 0.99・1以上 1.58 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) | 旧の基礎と一体の評価（令和8年11月1日廃止、国交省 002027734）は使っていない |
| F24 | 土間床等の外周部 Ψ（低い） | EnvelopePerformance.cpp:235 | 建研 技術情報（住宅）第三章第三節 Ver.28 §6.2.1 表14 | 0.05以下 0.98・0.50以下 1.47・1.00以下 1.70・2.00以下 1.95・5.00以下 2.43・超 3.24 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-3_261116_v28.pdf) |  |
| F25 | 外壁・屋根・ドアの η | EnvelopePerformance.cpp:375 | 建研 技術情報（住宅）第三章第四節 Ver.21 式(1)(2)(9) | η＝0.034×U（fα 1・fsh 1） | 0.034・fα・fsh・U | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-4_261001_v21.pdf) |  |
| F26 | 枠の係数 | EnvelopePerformance.cpp:342 | 建研 技術情報（住宅）第三章第四節 Ver.21 付録C 式(1) | 木製・樹脂製 0.72、ほか 0.8 | 0.72・0.80 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-4_261001_v21.pdf) |  |
| F27 | 日よけが分からない時 | EnvelopePerformance.cpp:362 | 建研 技術情報（住宅）第三章第四節 Ver.21 付録B.3 | fH 0.51・fC 0.93 | 0.51・0.93 | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-4_261001_v21.pdf) |  |
| F28 | 日よけの f（簡易式） | EnvelopePerformance.cpp:261 | 建研 技術情報（住宅）第三章第四節 Ver.21 付録B.4 式(2a)〜(3c) | (2a) 5+20 (2b) 10+15 (3a) 24+9 (3b) 16+24 (3c) 16+19、上限 0.72・0.93、日よけ無し 0.72・0.93 | 5 式と適用の方位・地域が同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/3-4_261001_v21.pdf) | 一部だけの日よけは無しとして扱う（安全側は ηAC。ηAH は基準値が無い） |
| F29 | 断熱材の熱抵抗（屋根） | Schedules.cpp:2672 | 告示266号1(2)ロ(イ) 木造軸組・一戸建て | 充填 6.6/4.6/4.6/0.96、外張 5.7/4.0/4.0/0.78（1・2／3／4〜7／8地域） | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf)（絵・表で読んだ） | PDF 6 頁を絵で見た |
| F30 | 断熱材の熱抵抗（天井） | Schedules.cpp:2673 | 告示266号1(2)ロ(イ) | 充填 5.7/4.0/4.0/0.78、外張は屋根又は天井の値 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf)（絵・表で読んだ） | PDF 6 頁を絵で見た。外張は表の文字と国交省の解説 002015540 p.10 |
| F31 | 断熱材の熱抵抗（壁） | Schedules.cpp:2674 | 告示266号1(2)ロ(イ) | 充填 3.3/2.2/2.2/なし、外張・内張 2.9/1.7/1.7/なし | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf)（絵・表で読んだ） | PDF 6 頁を絵で見た。外張・内張は表の文字と国交省の解説 002015540 p.10 |
| F32 | 断熱材の熱抵抗（床） | Schedules.cpp:2676<br>Schedules.cpp:2675<br>EnergyDesignStatement.cpp:194 | 告示266号1(2)ロ(イ) | 外気に接する 充填 5.2/5.2/3.3・外張 3.8/3.8/2.5、その他 充填 3.3/3.3/2.2 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf)（絵・表で読んだ） | PDF 6 頁を絵で見た。外張は表の文字と国交省の解説 002015540 p.10 |
| F33 | 基礎壁の熱抵抗 | FoundationInsulation.cpp:37<br>SheetNotes.cpp:976<br>EnergyDesignStatement.cpp:218<br>ほか 1 か所 | 告示266号1(2)ロ(イ) | 外気に接する 3.5/1.7、その他 1.2/0.5（1〜3／4〜7地域）、8 地域なし | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf)（絵・表で読んだ） | PDF 6 頁を絵で見た。どちらか未入力の時は高い方で比べる（安全側） |
| F34 | 外気に接する床 5％ | EnergyDesignStatement.cpp:330<br>src/app/MainWindow.cpp:12131 | 告示266号1(2)ロ(イ) 備考6 | 床面積の合計の 5％以下はその他の部分とみなせる | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F35 | 桁上断熱 | Schedules.cpp:2759 | 告示266号1(2)ロ(イ) 備考1 | 屋根たる木・小屋梁・軒桁の室外側の断熱＝外張断熱 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F36 | 開口部の U | Schedules.cpp:2383<br>EnergyDesignStatement.cpp:265 | 告示266号1(3)イ | 1〜3 2.3・4 3.5・5〜7 4.7・8 なし、以下 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F37 | 開口部の η | Schedules.cpp:2384<br>EnergyDesignStatement.cpp:279 | 告示266号1(3)ロ（一戸建て） | 5〜7 0.59・8 0.53 以下、1〜4 なし | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F38 | ガラスの η | Schedules.cpp:2430 | 告示266号1(3)ロ（一戸建て） | 5〜7 0.73・8 0.66 以下、JIS R 3106 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F39 | ひさし・軒等 | Schedules.cpp:1291 | 告示266号1(3)ロ | 出寸法が、日除けの下端〜開口部下端の高さの 0.3 倍以上 | 0.3 倍以上 | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 窓の幅の一部だけの時は要確認 |
| F40 | 付属部材 | Schedules.cpp:2468 | 告示266号1(3)ロ | 紙障子・外付けブラインド・同等以上で建築的に取り付ける物 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F41 | 小さい窓の除外（熱貫流率） | Schedules.cpp:2491 | 告示266号1(3)イ | 全部の窓の合計が床面積の 2％を超えると、どの窓も除けないと書く | 除く窓の面積（二以上なら除く窓の合計）が 2％以下となるものを除ける | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 本文は「…以下となるものを除くことができる」なので、除く窓を選びその合計が 2％以下なら除けると読む方が自然（国交省の解説 002015540 も「2％以下のものは除外可」だけで、全窓の合計とは書いていない）。影響：ふつうの家は窓の合計が 2％を超えるので、小窓 1 つだけ U が足りない時も「除くことはできません」と注記に出る。窓の適否の列は変わらない。直しの案：「全部の窓の合計は 2％を超える。一部の窓を除く時は、除く窓の合計が 2％（○ m²）以下」と書く |
| F42 | 小さい窓の除外（日射遮蔽） | Schedules.cpp:2493 | 告示266号1(3)ロ | 全部の窓の合計が 4％を超えると除けないと書く | 除く開口部の合計が 4％以下となるものを除ける（天窓以外） | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 2％の行と同じ。直しも同じ |
| F43 | 外張りの 1 階の床 | Schedules.cpp:2675<br>SheetNotes.cpp:924<br>EnergyDesignStatement.cpp:75 | 告示266号1(2)ロ(イ) | 床（その他の部分）の外張は基準値なし→断熱仕様表「対象外」→チェックリスト・設計内容説明書は「適」 | 外張断熱の床は「外気に接する床」だけ。その他の部分の外張の欄は空欄 | 2 通り（変えない） | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 空欄は「基準が無いので照らさない」とも「この工法では仕様基準で確かめられない」とも読める（国交省の解説 002015540 p.10 も空欄）。影響：1〜7 地域で床下に面する床の断熱を「外張り」と入れると、R がどんなに小さくても設計内容説明書で「適」（SheetNotes.cpp の checklistVerdict・EnergyDesignStatement.cpp の verdictOf が「対象外」を適に数える）。直しの案：対象外だけなら「要確認」か「該当なし」（8 地域の壁・床も「該当なし」） |
| F44 | 内張りの屋根・天井・床 | Schedules.cpp:2722 | 告示266号1(2)ロ(イ) 備考1 | 内張り（inside）は屋根・天井・床でも外張の値で比べる | 内張断熱は「壁において柱及び間柱の室内側に断熱施工する方法」だけ | **違う→直した** | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 壁の内張りは合う。屋根・天井・外気に接する床の内張りは表に無い工法で、低い外張の値（屋根 1・2 地域 5.7、充填なら 6.6）で「満たす」になる。例：1 地域の屋根を内張り R=6.0 と入れると「適」。直しの案：壁以外の内張りは「要確認」。告示の備考 1 は内張断熱を「壁において」と言い切るので「違う」に数えた。直した：壁以外の内張りは未評価 |
| F45 | 暖房（温水・石油） | Schedules.cpp:2596 | 告示266号 2 | 1〜4 石油 83.0・ガス 78.9、5〜7 石油 87.8・ガス 82.5 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F46 | 暖房（石油ストーブ） | Schedules.cpp:2598 | 告示266号 2 | 1〜4 地域 86.0 以上 | 同じ（1〜4 地域だけ） | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F47 | 暖房（エアコン） | Schedules.cpp:2603 | 告示266号 2 | −0.321×能力＋6.16 以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F48 | 冷房（エアコン） | Schedules.cpp:2606 | 告示266号 2 | −0.504×能力＋5.88 以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F49 | 換気 | Schedules.cpp:2609 | 告示266号 2 | 0.3 以下、内径 75 mm 以上のダクト＋直流の第一種（熱交換なし）、75 mm 以上の第二種・第三種、壁付式第二種・第三種 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F50 | 給湯（1〜4地域） | Schedules.cpp:2631<br>SheetNotes.cpp:1059 | 告示266号 2 | 石油 81.3・ガス 83.7 | 81.3・83.7 | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F51 | 給湯（5〜8地域） | Schedules.cpp:2635<br>SheetNotes.cpp:1060 | 告示266号 2 | 石油 77.8・ガス 78.2 | 77.8・78.2 | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F52 | 給湯（CO2 ヒートポンプ） | Schedules.cpp:2630 | 告示266号 2 | 1〜4 地域 3.5・3.2・3.0・2.9 以上 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F53 | 給湯の適用なし | Schedules.cpp:2648 | 告示266号 2 | 浴室等・台所・洗面所がどれも無い住戸は (5) を適用しない | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) |  |
| F54 | 給湯の適否 | SheetNotes.cpp:1063 | 告示266号 2(5) | 燃料を見ずにガスの下限以上なら適（全機器のうち最低の値で比べる） | 石油の下限はガスより低い | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 石油だけの 81.3〜83.7（1〜4地域）・77.8〜78.2（5〜8地域）は「要確認」になる＝安全側。コードに旨が書いて有る |
| F55 | 照明の適否 | SheetNotes.cpp:1067<br>EnergyDesignStatement.cpp:293 | 告示266号 2(4) | 照明の機器のどれか 1 つに LED・蛍光灯の語が有れば「適」 | 非居室に白熱灯等を採用しないこと（全部の非居室の照明を見る） | **違う→直した** | [開く](https://www.mlit.go.jp/common/001880628.pdf) | named() はその種類の機器を 1 つ見つけた所で true。例：機器表に「LED ダウンライト（居間）」と「白熱灯（廊下）」が有ると、廊下が白熱灯でも省エネ基準適否チェックリストと設計内容説明書が「適」。直しの案：白熱の語が有れば要確認、LED・蛍光灯は照明の全部の機器に有る時だけ適 |
| F56 | 給湯・換気の適否 | SheetNotes.cpp:1061<br>SheetNotes.cpp:1071 | 告示266号 2(3)(5) | エコキュート等・壁付式第二種第三種の語が機器のどれか 1 つに有れば「適」 | 住戸に採用する給湯設備・全般換気設備が当たること | **違う→直した** | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 照明と同じ形。例：5〜7 地域でエコキュート 1 台とモード熱効率 70％のガス給湯機 1 台を入れても給湯が「適」。換気は壁付式第三種 1 台と比消費電力 0.5 のダクト式第一種でも「適」。機器が 1 台ずつの家では答えは変わらない。直しの案：全部の機器に語が有る時だけ適、ほかは要確認 |
| F57 | 告示の版 | Schedules.cpp:2465 | 告示266号 | 最終改正 令和6年告示975号 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf) | 国交省の「最新の法令」の頁の版（001880628） |
| F58 | 仕様基準の根拠 | EnergyDesignStatement.cpp:108 | 建築物省エネ法施行規則2条1項1号イ | イ(2) 外皮・ロ(2) 一次エネの仕様基準 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/428M60000800005) | 告示266号の前文だけ「イ（３）…ロ（３）」のまま（本文は (2)） |
| F59 | 適合させる基準 | EnergyDesignStatement.cpp:107 | 建築物省エネ法施行規則2条1項1号イ | 仕様基準（外皮・設備）は省エネ適判が要らない | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/428M60000800005) |  |
| F60 | 規則2条の条番号 | EnergyDocuments.cpp:402<br>CommandApi.cpp:6267<br>src/core/include/sbr/doc/EnergyDocuments.h:40 | 建築物省エネ法施行規則2条1項1号イ | 「規則第2条第1号イ」 | 2 条は 2 項まで有り、正しくは第2条第1項第1号イ | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/428M60000800005) | 文だけの違い（項の抜け）。答えは変わらない。設計内容説明書（EnergyDesignStatement.cpp）は「第2条第1項第1号イ」と書いていて、書き方も食い違う。直し：「第1項」を足す |
| F61 | 新3号と省エネ適判 | EnergyDocuments.cpp:96<br>src/app/EnergyDocumentDialog.cpp:37 | 建築物省エネ法11条1項 | 仕様基準でなければいつも省エネ適判が要る | 建築基準法6条の4第1項3号の建築物（平屋で延べ 200 ㎡以下など、建築士の設計）は特定建築行為から外れ、適判は要らない | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/427AC0000000053) | 建物の区分 3・建築士の設計で性能基準（または経路が未入力）の家でも、図書の照合が「省エネ適判の確保計画に添える図書」（required=true）・工程9 が「未入力」と出る。直しの案：attachmentExemption の区分 3＋建築士の設計なら required=false とし、「法第11条第1項により適判の対象外（基準には適合させる）」と書く。規則2条1項2号・3号（住宅性能評価・長期優良）の除外も経路に無いので注記に足す |
| F62 | 新3号の省エネの図書 | AttachmentExemption.cpp:99 | 建築物省エネ法10条2項ただし書・建築基準法施行規則1条の3 表二（八十五の二） | 新3号・建築士の設計でも、省エネの図書は「添付が要る」 | 6条の4第1項3号の建築物の確認では省エネ基準を建築基準関係規定とみなさない。表二（八十五の二）も「法第六条の四第一項第三号に掲げる建築物を除く」 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/427AC0000000053) | 例：平屋 100 ㎡・建築士の設計の住宅で、提出図書の照合の「添付を要しない図書」の表が、省エネ・断熱仕様表などを「添付が要る」と出し、図面一覧の「添付を要しない図面」にも入らない。ほかの建築基準関係規定（都市計画法・水道法等）の図書は要るので、直しの案：この行を 2 つに分け、省エネは「添付不要（建築物省エネ法 第10条第2項ただし書。基準への適合の義務は残る）」とする |
| F63 | 図書の一覧（規則3条） | EnergyDocuments.cpp:341 | 建築物省エネ法施行規則3条1項の表（い） | 各部詳細図は 1 行（材料の種別及び寸法）だけ | 「縮尺」と「材料の種別及び寸法」の 2 行 | **違う→直した** | [開く](https://laws.e-gov.go.jp/law/428M60000800005) | 表の「縮尺」が照合の表に無い。ほかの図書の縮尺（配置図・平面図・立面図・断面図）は有る。影響：各部詳細図に縮尺が無くても抜けと言わない。直し：1 行足す |
| F64 | 図書の一覧（規則3条） | EnergyDocuments.cpp:390 | 建築物省エネ法施行規則3条1項の表（い）（は） | 設計内容説明書・付近見取図・配置図・仕様書・各階平面図・床面積求積図・用途別床面積表・立面図・断面図又は矩計図・各種計算書と、（は）機器表 7 行 | 各部詳細図の縮尺のほかは同じ | 合う | [開く](https://laws.e-gov.go.jp/law/428M60000800005) | 出典の版「令和7年4月1日施行」は今も現行（428M60000800005_20250401_506M60000800111） |
| F65 | 機器表の列 | Schedules.cpp:2566 | 建築基準法施行規則1条の3 表二（八十五の二） | 種別・位置・仕様・数・制御方法 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) |  |
| F66 | 設計内容説明書 | EnergyDesignStatement.cpp:323 | 建築基準法施行規則1条の3 表二（八十五の二） | 適判を受けない建築物の確認申請に添える、規則2条1項1号イ・ロの基準に適合することの説明 | 同じ | 合う | [開く](https://laws.e-gov.go.jp/law/325M50004000040) | 法6条の4第1項3号の建築物は表二（八十五の二）の対象外（新3号の行を見る） |
| F67 | 確認申請書 第二面 8 | PermitApplication.cpp:971 | 第二号様式 第二面 | 提出済・未提出・提出不要 | 同じ題 | 合う | [開く](https://www.shoenehou-online.mlit.go.jp/wp-content/themes/shoenehou202210/doc/b13/01.pdf) | 国交省の手引（shoenehou-online）に載る様式の題と照らした |
| F68 | 仮想居住人数 | EnvelopeInputs.cpp:362 | 建研 技術情報（住宅）第二章第一節 Ver.13 付録C 式(1) | A&lt;30 1.0、30≦A&lt;120 A/30、120≦A 4.0 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/2-1_241202_v13.pdf) |  |
| F69 | 主たる居室の区分 | EnvelopeInputs.cpp:1056 | 建研 技術情報（住宅）第二章第一節 Ver.13 付録A | 居間・食堂・台所＝主たる居室、ほかの居室＝その他、居室以外＝非居室 | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/2-1_241202_v13.pdf) |  |
| F70 | 吹抜け等の仮想床 | EnvelopeInputs.cpp:1199 | 建研 技術情報（住宅）第二章第一節 Ver.13 付録A 5) | 4.2 m 以上は仮想床を足す決まり（アプリは入れていないと書く） | 4.2 m 以上で仮想床（2.1 m ごと） | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/2-1_241202_v13.pdf) | 吹抜けの有る家は床面積の合計・仮想居住人数が小さく出る。旨は表の注記に有る。一次エネの XML（TotalArea・Zone の Area）も同じ値を送るが、EnergyHouse.cpp の注記には吹抜けの旨が無いので、足すとよい |
| F71 | 腰出窓の床面積 | BayWindow.cpp:811 | 建研 技術情報（住宅）第二章第一節 Ver.13 付録A 表A.1 | 突出 500 mm 未満かつ下端 300 mm 以上は床面積に入れない | 同じ | 合う | [開く](https://www.kenken.go.jp/becc/documents/house/2-1_241202_v13.pdf) | コードは「（一次資料は読んでいない）」と書くが、表A.1 で確かめられた。注は消してよい |
| F72 | 地域の区分（全市町村） | RegionValues.cpp:280<br>assets/national/jp-municipal-values.json:1 | 告示265号 別表第10 | 全 1741 市町村（分かれる 57 市町は旧市町村ごと）の区分 | 機械で照らして全部同じ | 合う | [開く](https://www.mlit.go.jp/common/001880627.pdf) | 今の告示（最終改正 令6告示975号）の別表第10 の文字と、assets/national/jp-municipal-values.json の energy_zone を全部照らした。違い 0。北方領土の 6 村は値なし（表にも無い）。表の「旧東和村」はデータでは「東和町」（二本松市。同じ所）。旧市町村は平成13年8月1日の区画 |
| F73 | 地域の区分（庄原市） | assets/regions/jp-34210.json:59 | 告示265号 別表第10 | 旧庄原市 5、旧総領・西城・東城・口和・高野・比和町 4 | 同じ | 合う | [開く](https://www.mlit.go.jp/common/001880627.pdf) |  |
| F74 | 一次エネの XML の版 | EnergyHouse.cpp:3 | 住宅版 XML フォーマット仕様書 | Ver.3.11.0 | 同じ | 合う | [開く](https://house.lowenergy.mlit.go.jp/static/file/XML_energy_house_Ver.3.11.0.pdf) | 要素の選択肢の値（熱源・換気・照明・太陽光の方位 15 度ごとの以上／未満、Est165 の綴り）が仕様書に有る事を機械で見た。値の範囲は一部だけ |
| F75 | 開口部比率の区分 | Schedules.cpp:2473 | 告示266号・令4告示1106号 | 開口部比率の区分は使わない | 今の 266 号・1106 号の本文に「開口部比率」の語は無い | 合う | [開く](https://www.mlit.go.jp/common/001880628.pdf)（絵・表で読んだ） | 001880628・001880629 の文字の全文を機械で探して 0 件。誘導仕様基準（1106号）の値を使うコードは無い |
