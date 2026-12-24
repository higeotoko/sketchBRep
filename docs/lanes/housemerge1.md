# レーン housemerge1：housefix1 と housefix2 を取り込める形に合わせる

日付：2026-12-25　ブランチ：`lane/housemerge1`（`lane/codereview3` の a2ce84a7 から）

`origin/lane/housefix1`（a7ba900b）と `origin/lane/housefix2`（9319e200）を順に merge した。直した中身は [housefix1](houses2.md)（§6 の 1・2・3・5・11・12）と [housefix2.md](housefix2.md)。点検のノート（mergereview_1225）の指摘を確かめて直した。

## 1. ぶつかりの解き方

| 所 | 解き方 |
|---|---|
| `Drawing.cpp` 断面の断熱の印 | 両方。床の充填は大引などの間（housefix1）、屋根は軒に出さない（drawpolish1） |
| `Schedules.cpp` 機器表 | 両方。レンジフードの行（housefix2）の後に、換気の外の口の行（drawpolish1） |
| `Schedules.cpp`・`PrecutTables.cpp` アンカーボルト | 注の字は drawpolish1 の「印（凡例のアンカーボルト）」。実施図では「○（凡例のアンカーボルト M12）」。引き寄せ金物の M16 の行は housefix2 |
| `SheetAgreement.cpp`・`tests/CMakeLists.txt` | 両方を並べる |
| `tests/test_codereview3.cpp` | codereview3 の方（中身は同じ） |

## 2. 天井の穴（housefix1、`makeCeilings`）：黒。直した

作りかけの天井板は、名前を付けるまで種類が「床」なので、`holeWithoutCeiling` が「上の階の床」と数えていた。

- **ノートの寸法（階高 2,900・天井高 2,500、曲がる階段）だけでは起きなかった。** 穴が壁ぎわだと、板が壁の内側で止まる。残った細い帯が「開いている」と読まれ、「両側が開いていれば間も開ける」決まりで、たまたま正しくなる。
- 穴が壁から離れていると起きた。角に天井が残り、関係の無い壁を 1 本足すと天井が作り直される（番号が変わる）。
- 直し：穴を、板を作る前に調べる。
- テスト：`Housefix1.ACeilingBeingMadeIsNotTheFloorOverTheHole`。直す前に落ちる事を確かめた。

## 3. housefix2 の疑い 3 つ

| 疑い | 判定 | 理由 |
|---|---|---|
| 電気のこんろだけの台所を「対象外」 | **黒。直した** | 令の本文に決まりが無く、自分の文に「申請先に確かめる」と書きながら、確かめる印が付いていなかった。Web 検索の要約でも扱いは分かれていた（当たらないとする自治体の資料と、火気使用室として同じ扱いとする記事。**どちらも本文は開いていない**）。「要確認」にし、火と電気の台所が両方ある家でも注を出す。仕上げ表に「準不燃」の欄は作らない |
| 四分割の「南側」などの向き（`compassWord`） | 白 | `siteNorth->angle` は「+Y から時計回り」。`EnvelopeInputs.cpp`・`RoadZones.cpp` と同じ引き算 |
| 配置図の外構で `loop[1]`（`addSitePlanExterior`） | 白 | 線の外構は 2 点以上だけを受ける。ファイルから読む時も同じ検査を通る |

**値の変化**：最上階より下の階に電気のこんろだけの台所がある住宅は、内装制限の行が「対象外」から「要確認」になる。

## 4. ほかに入れた物

- `Surfaces.cpp`・`test_surfaces.cpp`：中空化の厚さの断り。作業ブランチにある 023a1bdb と同じ中身（`Fuzz1.TheShapeSomethingIsMadeFromStaysAsItWas` の赤のため）。
- include の抜け 4 件（`portable_cpp.py`）。

## 5. golden で変わる紙（commit していない）

`lane/check` の golden と比べて 3 枚。どれも housefix2 の狙った変化。

| 紙 | 変わる所 |
|---|---|
| A-11 建具表 | 「内開き・外開きは、その戸を使う室から見た向き…」の注が増える |
| A-13 面積の表 | 「壁（壁ツールの壁）の中心線」が「壁の中心線」に |
| A-19 断熱範囲図（1FL） | 凡例に「床断熱の範囲（×印）」が増える |

## 6. 確認の段階

- 計算テスト：`sbr_core_tests` 全件 2,590 本（c290979a）を Windows で実行。緑 2,567・飛ばし 21・赤 2。赤は golden（§5 の 3 枚）と `Fuzz1.TheShapeSomethingIsMadeFromStaysAsItWas`。Fuzz1 は §4 の直しを入れた後に `Fuzz1.*`・`Surfaces.*`・`LawAudit.*` の 34 本を回して緑。その直しの後の全件は回していない。
- GUI 自動確認：関係する 14 個の GUI テストの実行ファイルが緑。`sbr_gui_tests` は開口・図面・構造・室・階段・申請などの名前の物だけ回して緑（全件は CI）。
- Windows 実機確認（人の操作）：していない。
- `portable_cpp.py`：a2ce84a7 から変えたファイルで 0 件。
- `origin/lane/base482`（c4950476）とは、試しの merge でぶつからなかった。

## 7. 残り（直していない）

- 上の階の床（スラブ）を足した・消した時は、次に壁・室・階段などを触るまで、階段の角の天井が古いまま（`followCeilings` が見る物に床が無い）。
- `Housefix1.JoinedMembersHaveNoShortPieces` は 600 mm 以上しか見ていない（決まりは 910）。
- 平屋の 5 m の延焼ラインを省く判定は、登録したレベルだけで決まる。2 階建てで 2FL が未登録の家は線が抜ける。
- review10 と housefix2 は同じ物を別々に作っている（M16 の行、四分割の言い方、内部の戸の開き、寄棟のけらば）。review10 を後で入れる時は、ノートの勧めは housefix2 の方を残す事。
