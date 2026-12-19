# レーン bugfix3：コードレビュー（6036f972..8ad3f01e）の 8 件の直し

位置づけ：並行のレーン（docs/374）の記録。番号はマージの時にまとめ役が付ける。
ブランチ `lane/bugfix3`（作業ブランチの a81f7b20 から）。日付 2026-12-20。
元：共有ノートのコードレビュー `codereview_1220.md`（28 件）のうち、この担当の 2・11・14・18・20・21・27・28。ほかの番号は別のセッションの仕事で、触っていない。

方針：どれも、まず落ちるテストを書いて、落ちるのを見てから直した（直しを入れる前のコード＝a81f7b20 のソースに戻して流した結果は §2）。直しは例題合わせでなく、どの家でも効く決まりにした。

## 1. 直した物

| # | レビューの指摘 | 読み | 今 |
|---|---|---|---|
| 2 | `WallQuantityDialog::reject()` が `inputs()` を呼び、読めない数値（高さに「2730a」）で `std::runtime_error` が出て、キャンセル・Esc・× でアプリが落ちる | **合っていた**（直す前のテストで、本当に例外のまま終了した） | `inputs()` を try で囲み、読めない表は「変えた入力あり」として今までと同じ確認（「保存して閉じる」「保存しないで閉じる」「戻る」）を出す。「保存して閉じる」は、読めない所の理由を状態の行に出して閉じない（`applyInputs` が止める）。「保存しないで閉じる」で閉じられる |
| 11 | `tools/handson/scenarios.json` が「Wall 1」・`"name":"Wall"` を期待している（新しい壁の名前は「壁 n」） | **合っていた**。名前の絞り込みは部分一致なので、レビューの 2 か所（5055・6091）のほかに同じ形の 3 か所（4745・5580・5616・5645）も同じ原因で空になる | 5 か所の `"name": "Wall"` を `"壁"`、期待の文字「Wall 1」を「壁 1」に。台本を実際に流してはいない（アプリを起動できない決まり）。テストは JSON の中身を読んで、英語の名前が残っていない事と「壁」で絞る行がある事を見る |
| 14 | `FireEnvelope.cpp` の部位ごとの要求の照合：外壁を準防火構造の認定（`w_cert_quasi`）にすると、準耐火構造や防火構造が要る所で「規定外」にならず「要確認」になる | **合っていた**（`c->certified` なら常に「認定の内容で確かめる」にしていた） | 認定の区分が要る区分より下なら「規定外」にする。区分の順は 準防火構造 < 防火構造 < 準耐火構造。防火構造の認定で防火構造が要る所は今まで通り「参考値内」（区分が足りる）、区分が決められない物（耐火構造が要る所・屋根）は今まで通り「要確認」。**既存のテストを 1 行直した**：`FireLane.QuasiFireproofTakes…` の「防火構造の認定（`w_cert_fire`）で準耐火構造が要る所」は、前は「要確認」と期待していたが、防火構造（`w_ho_siding`）で同じ所が「規定外」なのと合わせて「規定外」にした（認定の紙の内容で準耐火になる事は無い。直すのが筋と読んだ）。もう 1 本、`FireLane.OuterWallsEavesAndRoofByTheFireZone`（27 の直しで号が決まらなくなる）は、延べ面積が出る閉じた 9 m² の壁を足して、元の趣旨（延焼のおそれのある部分の行）を保った |
| 18 | `Schedules.cpp` の床の無い室の除外が「吹抜」だけで、「吹き抜け」と名付けた室が法の床面積・延べ面積に入る | **合っていた** | 「吹抜」「吹き抜」「吹きぬ」「ふきぬけ」「フキヌケ」を含む名前の室を、床の無い囲みの中の室としては数えない |
| 20 | 「Wall 1〜5」のある古いファイルに壁を足すと「壁 1」から振り直される（番号が重なる） | **合っていた**（`Modeler::uniqueName` は同じ前置きの名前しか見ない） | `uniqueName` が、日本語の種類名（壁・屋根・階段・床・柱・梁・バルコニー・ポーチ・庇・室・天井・開口）に対応する英語名（Wall・Roof…）の番号も使った物として数える。「Wall 1〜5」の後は「壁 6」。表示（`readerWords`）は触っていない |
| 21 | `NumberSpinBox::validate` が特別な表示の文字（`setSpecialValueText`：「未入力」「自動」「なし」）を読めない文として扱い、Enter で赤枠と「…は数値として読めません」が出る | **合っていた** | 入力が特別な表示と同じなら `Acceptable`（値は最小値のまま）。本当に読めない文字は今まで通り断る |
| 27 | `fireDistrictClause`／防火の行：延べ面積が出せない（0）時、100 m² 以下とみなして黙って第二号になる（準防火は第三号・第四号） | **合っていた**（`total` が 0 のまま比べていた） | 延べ面積が出せず、階数だけでは号が決まらない時（防火地域で 3 階未満・準防火地域で 4 階未満）は、号を決めない（`clause` = 0）。理由は「延べ面積が出せない（床のスラブ・室が無い）ので…号を決められません」。外壁・軒裏の行は「未評価」でその理由を書き、規模の字は「延べ 未算定」。階数だけで決まる物（防火地域の 3 階以上・準防火地域の 4 階以上＝第一号）は今まで通り |
| 28 | `normalizedNumberText` が「,」を消すので、小数点が「,」の地域設定（ドイツなど）では欄の表示「1690,000 mm」が 1690000 と読まれる | **合っていた**（ただし日本の設定では起きない） | 地域設定の小数点が「,」の時は「,」を「.」に読み替える（「1,5」は 1.5）。小数点が「.」の地域（日本・C）は今まで通り千の位の区切りとして消す（「1,690」）。`QLocale` の固定はしていない（画面の表示は地域設定のまま） |

## 2. 落ちるテスト（直す前）と直したあと

直す前のコード（a81f7b20 のソースに、上の 5 つのファイルだけ戻して）で流した結果：

| テスト | 直す前 | 直したあと |
|---|---|---|
| `BugFix3.NoFloorAreaMeansNoClauseAndTheReasonIsWritten`（27） | 号が 2（第二号）になる | 通る |
| `BugFix3.ACertifiedWallOfALowerClassThanAskedIsShort`（14） | 4 つの組み合わせが「要確認」 | 通る |
| `BugFix3Rooms.ARoomNamedFukinukeIsNotFloorArea`（18） | 「吹き抜け」などで 57 m² が 48 m² にならない | 通る |
| `BugFix3.ANewWallTakesTheNumberAfterTheEnglishNamedOnes`（20） | 壁 1・壁 2 が付く | 通る |
| `BugFix3Scenarios.TheHandsOnScenariosAskForTheWallsByTheirJapaneseNames`（11） | （台本を先に直したので落ちる所を見ていない。JSON の中身を読むだけのテスト） | 通る |
| `BugFix3Gui::aTableThatCannotBeReadIsAChangedTableNotACrash`（2） | 例外でテストの実行が止まった（0xe06d7363） | 通る |
| `BugFix3Gui::aFieldShowingItsSpecialTextIsLeftAloneByEnter`（21） | `validate` が `Intermediate` | 通る |
| `BugFix3Gui::aCommaDecimalPointIsNotAThousandsComma`（28） | 1690,000 mm が 1690000 | 通る |

## 3. 確かめ

（結果は下の「5. 結果」に書く）

## 4. 変えたファイル

- 画面：`src/app/WallQuantityDialog.cpp`（2）、`src/app/NumberFields.cpp`（21・28）
- コア：`src/core/src/FireEnvelope.cpp`（14・27）、`src/core/src/Schedules.cpp`（18）、`src/core/src/Modeler.cpp`（20）
- 台本：`tools/handson/scenarios.json`（11）
- テスト：`tests/test_bugfix3.cpp`（新。コア 5 本）、`tests/test_bugfix3_gui.cpp`（新。GUI 4 本）、`tests/test_fire_lane.cpp`（14 の期待を 1 行）、`tests/CMakeLists.txt`

## 5. 結果

（下に書く）
