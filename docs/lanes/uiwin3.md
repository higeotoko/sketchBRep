# uiwin3：比べ直しで見つかった 3 つ（base509、2026-12-28）

[compare6](compare6.md) の差を直した。

- AI の `open` も、人が開く時と同じ見せ方にする（断面で切らない・はみ出す時は全体。`leaveSectionCut`・`showOpened` を両方で使う）。
- 壁を引いたらその壁を、窓・戸を付けたらその壁を選ぶ（屋根・室・設備と同じ）。右の欄で寸法と仕様がすぐ直せる。
- そのため、上の一覧の「壁の仕様」が選んだ壁を変えるのは「選択」の道具の時だけにした。窓を付けた直後に次の壁の仕様を選んでも、窓の付いた壁は変わらない。
- 注意の文の「。。」。

試験：`UiWin1Gui`（aFileOpensWholeAndAPlanIsNotCut・insideTheHouseItIsAnInnerWall・aWindowAtOnePress）。
