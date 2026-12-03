# 省エネの Web プログラムに入れる値・渡す形の一覧（A3-2 段3 の下調べ）

位置づけ：調べ物の記録（レーン research-energy2、ブランチ `lane/research-energy2`）。読んだ日は全部 **2026-12-03**。コードは書いていない・ビルドしていない。
前の調べ物 `docs/research/energy_performance_route.md`（以下「前の調べ物」）の §5 の未確認のうち、入力の全項目・XML の値・入力シートの列を埋める。

**やっていない事**：国の API を一度も呼んでいない。Web プログラム・登録システムの**使用許諾条件に同意していない**（画面の文字を読んだだけ）。ファイルのアップロード・入力はしていない。設計の情報は外へ何も送っていない。

## 1. まず知っておく事（段3 の案が変わる点）

| # | 分かった事 | 根拠 |
|---|---|---|
| 1 | **外皮の Web プログラム（Ver.3.11.0）の画面が受け取るのは「計算条件入力シート」の Excel だけ**。XML のアップロードは画面に出ていない。シートのホームにも「Ver.3.4.0 より XML ファイルのアップロードから Excel ファイルアップロードに変更」とある。前の調べ物 §4 段3 の「XML を書き出して人が Web で読み込む」は**外皮ではできない** | `https://envelope.app.lowenergy.mlit.go.jp/` の画面の文字（同意の窓の後ろ）、入力シートのホーム |
| 2 | 外皮の XML を使えるのは **API**（`envelope/1/eval`）。XML 仕様書は「プログラムが採用している電子データ」の仕様 | XML 仕様書 §1、API 仕様書 §3 |
| 3 | **一次エネ（住宅版）の Web プログラムは、入力を XML で「保存」し「取込」で読み戻せる**（国交省の講習テキスト、Ver.3.0.0 の画面）。→ アプリが一次エネの XML を書けば、**API を使わず人が読み込む**道がある。**現行 3.11.0 の画面では未確認**（同意が要るので開いていない） | `https://www.mlit.go.jp/common/001627043.pdf` の「WEB プログラムの使い方」 |
| 4 | 適判の登録システムに上げるのは **住宅版（一次エネ）の計算結果 PDF**。戸建の流れに外皮プログラムの PDF の登録は出てこない（UA・ηAC は住宅版に手で入れる値） | `https://www.mlit.go.jp/common/001998944.pdf`、登録システムの API 仕様 |
| 5 | Web プログラム（外皮・住宅版）と登録システムの使用許諾条件には、**入力した建材・設備の仕様、アップロードしたファイル、計算結果が、国交省・所管行政庁・国総研・建研・判定機関の施策・研究・審査のために収集・利用される**とある | 各画面の使用許諾条件 |
| 6 | 床面積の区分は**壁心間**（所管行政庁が壁心によらない場合はそれに従う）。前の調べ物 §5・レーン energy1 の「一次エネの床面積は壁芯か内法か」は壁芯でよい | 入力ガイド「基本情報」 |
| 7 | 公式の入力シートの**記入例では、土間床等の外周を「外気に面する部分」（H 1.0）と「外気に面さない部分」（隣接空間＝外気に通じていない空間又は外気に通じる床裏、H 0.7）の 2 行**で入れている。今のアプリ（energy1／energy2b）は外壁に沿う辺しか数えていないので、**床裏側の辺が抜けている可能性が高い（UA が小さめに出る側）**。§10-1 | `EnvelopeInputSheet_Ver.3.11.0_sample_20261001.xlsx` の ⑦基礎 |
| 8 | 2027年2月中旬に登録システムの入力項目と API が変わる（事業者規模が必須、太陽光の設置形態など） | `https://regist.lowenergy.mlit.go.jp/history/2026-11-12-notice-202702-changes` |

## 2. 読んだ資料

建研・国総研の Web プログラムの公開サイト（以下 `H` ＝ `https://house.lowenergy.mlit.go.jp`）。

| 資料 | URL | 版・日付 | 読んだ所 |
|---|---|---|---|
| 入力ガイド（基本情報・外皮・暖房・冷房・換気・熱交換・給湯・照明・太陽光・太陽熱・コージェネ・用語解説） | `H/dictionary/basic` ほか | Ver.3.11.0 の時点の公開ページ | 本文の文字。**図（フロー図・画像の表）は読んでいない**。頁がスクリプトで描くので、公開ページのスクリプトファイルの中の文章も取り出して読んだ。用語解説は要る所だけ |
| 入力ガイド変更履歴 | `H/static/file/guide/履歴リスト_202610.pdf` | 2026年10月 | 頭の部分 |
| 外皮の XML 仕様書 | `H/static/file/XML_envelope_Ver.3.11.0.pdf` | Ver.3.11.0（39 頁） | 全部 |
| 一次エネの XML 仕様書 | `H/static/file/XML_energy_house_Ver.3.11.0.pdf` | Ver.3.11.0（79 頁） | 本文の要素の章と後方互換（変更履歴は頭と終わり） |
| 外皮の API 仕様書 | `H/static/file/API_envelope_Ver.3.11.0.pdf` | Ver.3.11.0 | 目次、変更履歴、§1〜3、計算結果の要素の目次。結果の属性の本文は読んでいない |
| 一次エネの API 仕様書 | `H/static/file/API_energy_house_Ver.3.11.0.pdf` | Ver.3.11.0 | §1〜3（eval・report） |
| 日よけ効果係数算出ツールの API 仕様書 | `H/static/file/API_shading_Ver.3.11.0.pdf` | Ver.3.11.0 | §1〜3.1 の要求 |
| API 利用規約 | `H/static/file/API_kiyaku_20210401.pdf` | 2021.04 | 全部 |
| API の頁・プログラム一覧・国交省からのお知らせ | `H/jutaku_api`、`H/program`、`H/mlit_notices` | 2026-12-03 の表示 | 文字とリンク |
| 外皮の計算条件入力シート／記入例 | `H/static/documents/EnvelopeInputSheet_Ver.3.11.0_20261001.xlsx`／`…_sample_20261001.xlsx` | Ver.3.11.0（2026-10-01） | 全シートの見出し・入力欄の範囲・選択肢（`data` シート）。記入例の数行。マクロは動かしていない |
| 住宅の省エネ適判における計算フロー、データ登録の流れ | `https://www.mlit.go.jp/common/001998944.pdf` | 国交省からのお知らせの現行リンク | 全部 |
| 基礎の線熱貫流率の評価方法について | `https://www.mlit.go.jp/common/002027734.pdf` | 2026-10-27 掲載 | 全部（文字の取り出し） |
| 日射制御を目的とした付属部材の QA | `https://www.mlit.go.jp/common/002017252.pdf` | 2026-08-19 公開 | No.1〜5 |
| 省エネ計算結果登録システム（頁）・API の頁 | `https://regist.lowenergy.mlit.go.jp/`、`/api`、`/form`（同意の窓まで） | 2026-12-03 の表示 | 文字 |
| 登録システムの API 仕様（現行／2027年2月予告版） | `https://regist.lowenergy.mlit.go.jp/file/API_regist_20261201.pdf`、`…/API_regist_202702_予告版.pdf` | 2026-12-01 適用／予告版 | 現行は要求パラメータと例、予告版は差分 |
| 講習テキスト「住宅版 Ver.3.0.0」 | `https://www.mlit.go.jp/common/001627043.pdf` | 令和3年度 第2版（**古い版**） | 保存・取込、計算結果の画面の頁だけ |
| 建研 技術情報 第三章第二節・第三節 | `https://www.kenken.go.jp/becc/documents/house/3-2_260401_v13.pdf`、`3-3_261116_v28.pdf` | Ver.13／Ver.28 | 付録A.3、§6.2 の頭、付録D の頭 |

ダウンロードした物はスクラッチに置いた。commit していない。

## 3. 住宅版（一次エネ）の入力の全項目と XML

XML の根は `<House>`、文字コードは UTF-8（`<?xml version="1.0" encoding="UTF-8"?>`）、名前空間なし。子要素は各 1 つまで。
ここの「Web の項目」は入力ガイド、「XML」は XML 仕様書 Ver.3.11.0。

### 3.1 基本情報（House・Environment・Zones）

| Web の項目 | XML | 値 |
|---|---|---|
| 住宅タイプの名称 | `House@Name`（必須） | 文字 |
| 入力責任者 | `House@PersonInCharge` | 文字 |
| プログラムの種類・住宅の建て方（戸建住宅／共同住宅） | `House@Type`（必須、カンマ区切り） | `Standard` 住宅版／`Independent` 戸建て／`Apartment` 集合住宅。戸建は `Standard,Independent`。`Traditional`・`Jigyonushi` は 3.7.0 で廃止 |
| 評価方法（住戸全体／増改築部分） | `House@EvaluationMethod` | `EntireDwellingUnit`（既定）／`RenovationPart` |
| 床面積の合計 | `House@TotalArea`（住戸全体の時必須） | m²、小数 2 桁 |
| 作成日時 | `House@CreateDate` | ISO 8601 |
| 居室の構成 | （Zones の面積で表す） | 「主たる居室とその他の居室、非居室で構成される」／「それ以外の構成」。XML の属性は仕様書に見当たらない |
| 主たる居室・その他の居室の床面積 | `Zones/Zone@Type`＝`LDK`／`Other`、`@Area` | 非居室は自動（合計との差） |
| 通風の利用（室の区分ごと） | `Zone@NaturalWind` | `0` 利用しない／`5`／`20`（回/h 相当以上）。全館冷房なら 0。複数室は低い方を選ぶ |
| 地域の区分 | `Environment@Region`（必須） | 1〜8 |
| 年間の日射地域区分 | `Environment@AnnualSolarLevel`（太陽光・太陽熱の時必須） | `A1`〜`A5` |

床面積の数え方（ガイド）：熱的境界の内側、壁心間。台所（こんろ等のある室）はキッチン＝主たる居室。付随する収納は居室に含めてもよい。風除室・サンルーム（境界の外とする時）、突出 500 mm 未満かつ下端が床から 300 mm 以上の腰出窓、延べ面積に入らない小屋裏収納・床下収納、熱的境界の外の物置・車庫は入れない。天井高 4.2 m 以上は 2.1 m ごとに仮想床を足す。階段の上部は上階に床があるとみなす。空間的に連続する室は、主たる居室＞その他の居室＞非居室の順に寄せる。床面積の端数は行政庁の建築基準法の扱いに従う。

### 3.2 外皮（House/Envelope。UA などは「計算した結果の値」を入れる）

| Web の項目 | XML `Envelope@…` | 値 |
|---|---|---|
| 外皮性能の評価方法 | `EvaluationMethod` | `Real`（外皮面積を用いて評価、既定）／`SpecStandard`／`IndcSpecStandard`／`IndcSpecStandardForRenovationPart`（仕様書の改行で切れた綴り。要確認） |
| 外皮面積の合計 | `TotalEnvelopeArea`（Real で必須） | m²、小数 2 桁 |
| 外皮平均熱貫流率 | `UAValue` | 小数 2 桁（切り上げ） |
| 暖房期／冷房期の平均日射熱取得率 | `WinterHAValue`／`SummerHAValue` | 小数 1 桁（暖房は切り下げ、冷房は切り上げ） |
| 蓄熱の利用 | `HeatStorage` | `HeatStorage`／`None`（既定）。熱容量 170 kJ/(m²K)（床面積当たり）以上の増加が要件。地域と暖房期の日射地域区分で可否 |
| 床下空間を経由して外気を導入する換気方式 | `UnderFloorVentilation` | `AlwaysOn`／`None`（既定） |
| 外気が経由する床下の面積の割合 | `UnderFloorVentilationAreaRate` | 1〜100 の整数 |
| 床下空間の断熱 | `UnderFloorInsulation` | `None` 断熱区画外／`Insulated` 区画内 |

### 3.3 暖房（Heating）

`Heating@Type`：`Central` 住戸全体（ダクト式セントラル空調機）／`Individual` 居室のみ／`NotInstalled` 設置しない。
居室のみは、`Zone="LDK"|"Other"` を持つ子要素を置く。

| 機器（Web） | XML の要素 | 属性と値 |
|---|---|---|
| ダクト式セントラル空調機（ヒートポンプ式） | `ElectricHeatPumpCentralHeating` | `VAV`＝`NotInstalled`/`Installed`、`Duct`＝`NotAllInsulatedCompartment`/`AllInsulatedCompartment`、`GeneralVentilation`＝`NotInstalled`/`Installed`、`InputSpec`＝`NotInput`/`InputRatedOnly`/`InputRatedAndMiddle`、`RatedCapacity`(W 1000〜30000)、`RatedPower`(W 100〜15000)、`RatedAirVolume`(m³/h、小数1)、`RatedFanPower`(W)、`Middle…` の同じ 4 つ、`InputDesignAirVolume`＝`NotInput`/`Input`、`DesignAirVolume` |
| ルームエアコンディショナー | `RoomAirConditioningHeating` | `Efficiency`＝`I`(い)/`RO`(ろ)/`HA`(は)（任意。無し＝規定値）、`Compressor`（必須）＝`Single` 小能力時高効率型でない/`Variable` 搭載 |
| FF 暖房機 | `FFHeating` | `Efficiency` ％（小数1、任意） |
| パネルラジエーター | `PanelRadiator` | Zone のみ |
| 温水床暖房 | `HotWaterFloorHeatingRadiator` | `AreaRate` 敷設率％、`InputOpenCeilingSpace`＝`NotInput`/`Input`（LDK のみ）、`AreaRateWithoutOpenCeilingSpace`、`UpwardHeatFlowRate` 上面放熱率％ |
| ファンコンベクター | `FanConvectorRadiator` | Zone のみ |
| 電気ヒーター床暖房 | `ElectricFloorHeating` | 敷設率・仮想床・上面放熱率の同じ属性、`LowPowerMode`＝`Evaluate`/`NotEvaluate` |
| 電気蓄熱暖房器 | `ElectricRoomHeaterWithThermalStorage` | Zone のみ |
| ルームエアコン付温水床暖房機 | `FloorHeatingWithRAC` | 敷設率・仮想床・上面放熱率、`Pipe`＝`Normal`/`Insulated` |
| ペレットストーブ | `PelletStove` | `Capacity` kW、`Efficiency` ％、`IgnitionEnergy` Wh、`SteadyPower` W（全部必須。分からない時の規定値は 12.5／63.7／155／134） |
| その他の暖房設備機器 | `OtherHeatingDevice` | `Name`（必須） |
| （増改築の基準設定仕様） | `StandardSettingSpecHeating` | Zone のみ |
| 温水暖房機（温水の放熱器がある時） | `HotwaterHeatSource` | `Type`＝`OilClassic`/`OilLatentHeatRecovery`/`GasClassic`/`GasLatentHeatRecovery`/`ElectricHeatPump`/`ElectricHeater`/`GeothermalHeatPump`/`Cogeneration`/`Integrated` 給湯一体型/`Other`/`StandardSettingSpec`/`NotUsed`、`Efficiency` ％、`HeatExchanger` 地中熱（`Type1`〜`Type5`。**ガイドは タイプ1〜6**）、`Pipe`＝`Normal`/`Insulated`［,`AllInsulatedCompartment`/`NotAllInsulatedCompartment`］、`LowPowerMode` |

ガイドの決まり（アプリで値をまとめる時に要る）：同じ区分に機器が複数ある時は**優先順位**（電気蓄熱＞電気床＞ファンコンベクター＞RAC付温水床＞温水床＞FF＞パネル＞RAC。ペレットストーブがあればそれ）で一つにし、同じ種類なら効率の悪い方。エアコンの区分は は＞ろ＞い の順に悪い方。敷設率は小さい方（小数 1 桁、切り下げ）。Ver.3.11.0 から、完了検査の時に付けないなら「設置しない」。ただし、スリーブ等で将来付くと確かめられ規定値の方が不利な時は「エアコン・入力しない」を選べる。

### 3.4 冷房（Cooling）

`Cooling@Type`：`Central`／`Individual`／`NotInstalled`。
子要素：`ElectricHeatPumpCentralCooling`（暖房と同じ属性の冷房の値）、`RoomAirConditioningCooling`（`Efficiency`＝`I`/`RO`/`HA`、`Compressor`＝`Single`/`Variable`）、`OtherCoolingDevice`（`Name`）、`StandardSettingSpecCooling`。
全部 `Zone="LDK"|"Other"`。

### 3.5 換気・熱交換（Ventilation。24 時間換気だけ。局所換気は入れない）

| Web の項目 | XML | 値 |
|---|---|---|
| 換気設備の方式 | `Type`（必須） | `DuctVentilation1` ダクト一種／`DuctVentilation2or3`／`WallMount1`／`WallMount2or3`／`StandardSettingSpec` |
| 比消費電力の入力（ダクト：省エネ手法） | `Saving`（`SFP` が無い時） | `ThickDuctOnly` 内径 75 mm 以上／`ThickDuctAndDCMotor` |
| 比消費電力 | `SFP` | W/(m³/h)、小数 2 桁。＝消費電力の合計÷設計風量の合計 |
| 換気回数 | `Frequency` | `HalfPerHour`／`ZeroPointSavenPerHour`（仕様書の綴りのまま。0.7 回/h）／`Zero` |
| 有効換気量率（一種） | `Efficiency` | 小数 2 桁。熱交換なし・混入なしは 1 |
| 熱交換型換気の有無 | `HeatExchanger` | `HeatExchanger`／`None`。8 地域・温度交換効率 40 % 未満・値が不明などは「設置しない」 |
| 温度交換効率 | `HeatExchangerEfficiency` | 整数 ％（95 超は 95） |
| 給気と排気の比率による補正係数 | `HeatExchangerBal` | 小数 2 桁（入力しない時 0.90） |
| 排気過多時の漏気による補正係数 | `HeatExchangerLeak` | 小数 2 桁（Bal が 0.90 の時は 1.00） |

数値を入れない時の比消費電力（ガイドの表、W/(m³/h)）：ダクト一種熱交換 0.700／0.490（径太）／0.319（径太＋DC）、ダクト一種 0.500／0.350／0.228、ダクト二・三種 0.400／0.240／0.144、壁付け一種熱交換 0.700、壁付け一種 0.400、壁付け二・三種 0.300。

### 3.6 給湯（Hotwater。給湯が無ければ要素ごと省く）

子要素：`WaterHeater`（最大 1）、`SolarWaterHeater`（最大 1）、`Bath`（1）、`Pipe`（1）、`Tap`（最大 3。浴室なしは 2）。

**WaterHeater**：`Install`＝`TapAndBath`（既定）/`TapOnly`。`Type`（必須）：
`GasClassic`、`GasLatentHeatRecovery`、`OilClassic`、`OilLatentHeatRecovery`、`ElectricHeater`、`ElectricHeatPump`（CO2・R32、太陽熱なし）、`Hybrid`（電気ヒートポンプ・ガス併用）、`IntegratedGasClassic`、`IntegratedGasLatentHeatRecovery`、`IntegratedOil`、`IntegratedOilLatentHeatRecovery`、`IntegratedElectricHeater`、`Hybrid_Gas`、`Hybrid_Gas_TankLess`、`Hybrid_Hybrid`、`Gas_Hybrid`、`Cogeneration`、`Other`（`Name` 必須）、`StandardSettingSpec`、`NotUsed`。
（長い値は仕様書の本文で改行や綴りの乱れがあるので、書き出す前に実際の保存ファイルで確かめる。）

| 属性 | 内容 |
|---|---|
| `EfficiencyType` | `Mode` モード熱効率／`Other` 熱効率・JIS・エネルギー消費効率 |
| `JISEfficiency` | ガス・石油は ％（小数1）、電気ヒートポンプは無次元（小数1。JIS C 9220:2018、ふろ熱回収なしの値） |
| `HeatingJISEfficiency` | 給湯温水暖房機の暖房部 |
| `DaytimeHeating` | `Evaluate`/`NotEvaluate`（ヒートポンプで JIS 効率の時必須） |
| `InputDaytimeHeatingSpec`／`DaytimeHeatingControl`／`DaytimePowerRate` | `Input`/`NotInput`／`StartTimeControl`・`CenterTimeControl`・`EndTimeControl`／％。入力しない時は終了時刻制御・50 % |
| `SystemNumber`／`HeatPumpUnit`／`TankUnit`／`BackupBoiler` | 品番を指定する時。併用型で指定しない時 `HeatPumpUnit`＝`HFC`/`Propane` |
| `TankPlace`／`TankCapacity` | `Inside`/`Outside`、`Small`/`Large` |

子要素 `ElectricHeatPumpParameters`（`P_HP_{imd,sum,win}_std_test`、`q_HP_…`、`e_HP_def_high_test`、`e_HP_frst_high_test`、`theta_bw_…`、`A_p`、`B_p`、`P_aux_HP_on_test`、`P_aux_HP_off_test`、`Q_loss_test`、`R_tnk_test`、`theta_hat_bw_win_cm_test_first/second`）、`HybridParameters`（`a_HP`、`b_HP`、`a_TU`、`b_TU`、`e_HPstd_m7/2/7/25`、`Q_HP_max`、`eta_loss_TU`、`theta_ex_min_HP`、`e_BB_jis`、`R_day`）。ガイド：品番を指定せず計算した結果を届出に使う時は「規定値」か「JIS 効率」（併用型は「仕様を選択」）。

**Bath**：`Function`＝`SingleFunction`/`BathNoReheating`/`BathReheating`、`Insulation`＝`HighInsulation`/`Normal`（`TapAndBath` の時必須。JIS A 5532 の高断熱浴槽）。
**Pipe**：`Type`＝`Branch` 先分岐/`Header`、`Saving`＝`Saving`（分岐後すべて 13A 以下）/`Normal`。
**Tap**：`Type`＝`BathShower`/`Kitchen`/`WashBowl`、`Saving`＝`TwoValve`/`SavingA` 手元止水/`SavingB` 小流量吐水/`SavingC` 水優先吐水（カンマ区切り）。1 か所でも 2 バルブなら「2 バルブ」、機能は**全部の水栓にある時だけ**採用。
**SolarWaterHeater**（液体集熱式）：`Type`＝`OpenSolarWaterHeater`/`EnclosedSolarWaterHeater`/`SolarSystem`、`HotWaterConnectionType`＝`DirectToBathtub`/`ConnectionUnit`/`ThreeWayValve`/`PreHeat`、`SolarWaterTap`＝`ShowerAndBathtubTap`/`BathtubTap`、`Area`、`Direction`（§3.8 の方位角）、`Angle`（0〜90、10 度刻み）、`TankCapacity`、`SystemNumber`・`HeatCollector`・`HeatStorageTank`。仕様を直接入れる子要素 3 種（`b_0`、`b_1`、`g_htm`、`eta_r_tank`、`UA_tank` ほか）。

### 3.7 照明（Lighting/LightingZone）

| 属性 | 値 |
|---|---|
| `Zone`（必須） | `MainZone`／`OtherZone`／`NonLivingZone` |
| `Efficiency`（必須） | `LED` 全部 LED／`HighEfficiency` 全部白熱灯以外／`LowEfficiency` 白熱灯がある／`StandardSettingSpec` |
| `Multi`（主たる居室で白熱灯以外・LED の時必須） | `Multi`／`Single` |
| `Dimming`（主・その他で必須） | `Dimming`／`None` |
| `Sensor`（非居室で必須） | `Sensor`／`None` |

区分に照明を 1 つも付けない時は要素を置かない（ガイドの「設置する／しない」）。玄関ポーチは非居室。レンジフードの手元灯は当面対象外。

### 3.8 太陽光（Photovoltaic）

`Photovoltaic@GenerationEvaluation`＝`Evaluate`（既定）/`NotEvaluate`（全量売電）、`@PowerConditionerEfficiency` ％（小数。力率 0.95 の値、複数なら最低）。
子要素 `PhotovoltaicPanel`（4 面まで、容量の大きい順）：

| 属性 | 値 |
|---|---|
| `Capacity` | kW、小数 2 桁（JIS C 8952 の標準出力） |
| `Cell` | `Silicon` 結晶系／`Other` |
| `Setup` | `Frame` 架台設置／`RoofMount` 屋根置き／`Other`（屋根材一体など） |
| `Direction` | 真南から：`EastWest15`、`East45`、`East75`、`East105`、`East135`、`East165`、`EastWest180`、`West165`、`West135`、`West105`、`West75`、`West45`。**PhotovoltaicPanel と空気集熱の章は `Est165`、液体集熱の章は `East165`**（どちらを受けるかは要確認） |
| `Angle` | 0〜90、10 度刻み（4 寸勾配 21.8 度は 20） |

### 3.9 空気集熱・コージェネ

- `AirBasedSolarSystem`：`Direction`、`FanPhotovoltaicType`＝`Photovoltaic`/`None`、`FanType`＝`DC`/`AC`、`HotwaterHeating`＝`HotwaterHeating`/`None`、`PumpPhotovoltaicType`、`TankCapacity`、`FanAirVolume`、`AirSupplyTarget`＝`UnderFloor`/`Room`、`UnderFloorAreaRate`、`UnderFloorInsulation`＝`None`/`Insulated`。子 `AirBasedSolarPanel`（4 まで）：`Area`、`Angle`、`Intercept`、`Slope`、`MassFlowRate`。
- `CogenerationUnit`：`PowerUnit`（品番、または `PEFC`/`SOFC`/`GEC`、旧 `PEFC1`〜`6`・`SOFC1`・`2`・`GEC1`・`2`）、`TankUnit`、`BackupBoiler`、`ReversePowerFlow`＝`ReversePowerFlow`/`None`。子 `CogenerationUnitParameters`（係数の直接入力）。

### 3.10 「その他（家電・調理）」

入力は無い（前の調べ物のとおり。XML にも要素が無い）。

## 4. 外皮の XML（XML 仕様書 Ver.3.11.0）の要素と属性

根 `<Envelope Version="3"（固定） Region="1〜8" Name="" Description="所在地">`。UTF-8 か Shift_JIS（API は UTF-8、XML 宣言は不要）。子：`Wall`、`Window`、`Door`、`Foundation`、`LinearHeatBridge`。

共通の値：
- `Adjacent`（必須）：`Outside` 外気／`Open` 外気に通じる空間／`Close` 外気に通じていない空間又は外気に通じる床裏／`Separator` 住戸等・外気に通じていない床裏／`SeparatorZero`。
- `Direction`（`Outside` の時必須）：`Top` 屋根上面、`N` `NE` `E` `SE` `S` `SW` `W` `NW`、`Bottom` 下面。

### 4.1 Wall（屋根・天井・壁・床）

| 属性 | 必須の時 | 値 |
|---|---|---|
| `Name` | 任意 | |
| `Area` | 必須 | m²、小数 2 桁 |
| `Method` | 必須 | `Direct` U を直接／`Simple` 簡略計算法（面積比率法）／`Accurate` 詳細計算法／`RC`／`Steel` |
| `Type` | `Direct` 以外 | `Roof` `Ceiling` `ExternalWall` `Floor` `BoundaryWall` `BoundaryFloor` `BoundaryCeiling` |
| `Outside` | `Simple`・`Accurate`（界壁等は任意） | 室外側の外気の有無：`Yes` 外気・外気に通じる空間／`No` それ以外（通気層、小屋裏、床裏等） |
| `ConstructionMethod` | `Simple`（`Roof`・`Ceiling` は不要） | `FrameFloorBeam` 床梁／`FrameSleeper` 束立大引／`FrameRigidFloor` 剛床／`FrameSameLevel` 床梁土台同面／`FrameWall` 軸組の外壁／`WallFloor` 枠組の床／`WallWall` 枠組の外壁 |
| `InsulationPlace` | `Simple`（剛床は任意） | `FloorJoistInterval` 根太間／`FloorBeamInterval` 大引間／`FloorJoistBeamInterval`／`PillarInterval` 柱・間柱間／`StudInterval` たて枠間／`RoofBeamInterval` 桁・梁間／`RafterInterval` たるき間 |
| `GammaH`／`GammaC` | `Outside` かつ下面以外（H は 8 地域を除く） | 日よけ効果係数、小数 3 桁 |
| `UValue`／`UValueInfo` | `Direct`／任意 | 小数 3 桁 |
| `SolarAbsorptance` | 任意 | 小数 2 桁 |
| `ExteriorThermalResistance` | `Steel` | `Over1.7`〜`Under0.1` |

子要素：`GeneralPart`（一般部。`Area` は `Accurate` の時必須）、`HeatBridge`（`Type`＝`JoistAndBeam`/`PillarAndHeatBridge`/`LintelAndHeatBridge`）、`MixPart`（`Type`＝`JoistIntervalAndBeam`/`JoistAndBeamInterval`）。それぞれの中に層：
- `SolidLayer`：`Thickness`（**m**、小数 4 桁、必須）、`Material` か `LambdaValue`（小数 3 桁）のどちらか必須、`MaterialInfo`（λ の根拠）、`ExternalReduction`＝`Yes`/`No`（R に低減率）。
- `AirLayer`：`Type`＝`AirTight` 面材で密閉／`OnSiteNonConnected`／`OnSiteConnected`。

層を並べる順（外が先か）は XML 仕様書に書いていない（入力シートは「上が外気側」）。→ §11。

### 4.2 Window／WindowPart

`Window`：`Name`、`Adjacent`、`Direction`。中に `WindowPart`：

| 属性 | 必須の時 | 値 |
|---|---|---|
| `IsSetWindow` | 必須 | 二重窓 `Yes`/`No` |
| `Area` | 必須 | m² |
| `SashSpec` | 必須 | `WoodenOrResin`／`Mix`／`Metallic`（金属・その他。`MetallicInsulated` は 3.9.0 で廃止） |
| `UValue`／`UValueInfo` | | 小数 3 桁 |
| `FrameRef` | `Outside` かつ下面以外 | 枠の影響がある場合 `Yes`／無い場合 `No` |
| `SolarHeatGainCoefficientHeating`／`…Cooling`／`…Info` | 任意（両方入れるか、両方入れず `GlassType`） | **ガラスの**垂直面日射熱取得率、小数 3 桁 |
| `GlassType` | 上の 2 つが無い時 | `3PairDoubleLowEG`・`…ES`（Low-E 2 面以上の三層、取得型・遮蔽型）、`3PairLowEG`・`ES`、`3PairClear`、`2PairLowEG`・`ES`、`2PairClear`（二層・真空・単板 2 枚）、`SingleClear`（`2PairSingleClear` は 3.11.0 で廃止） |
| `GlassSpecForCategory` | `FcMethod="Accurate"` | `Single`/`2Pair`/`3Pair` |
| `AttachmentForUValue` | 任意 | `No`/`Shutter` シャッター・雨戸/`Shoji`/`WindbreakSpace` |
| `AttachmentForEaterValueHeating`／`…Cooling` | 任意（`GlassType` がある時だけ使える） | `No` 設置しない・評価しない/`Shoji`/`InteriorShade`/`ExteriorShade`（3.11.0 で季節ごとに分かれ、外付けブラインドの値は廃止） |
| `FcMethod` | 任意 | `No` 計算しない/`Simple` 簡易法/`Accurate` 詳細法 |
| `HasShade` | `Simple` | 上方の日よけ `Yes`/`No` |
| `WindowTopToEaveHeight`（y1）／`WindowHeight`（y2）／`EaveDepth`（z） | `Simple` かつ `Yes` | mm の整数 |
| `WindowBottomToEaveHeight`（y'2） | 任意（3.11.0 で追加） | 日よけの先端が窓の見付けにかかる時。y2 より小さい。入れると y1 は任意 |
| `GammaH`／`GammaC` | `Accurate` | 小数 3 桁 |
| 二重窓：`OuterHeatTransferOpeningArea`、`InternalHeatTransferOpeningArea`、`SashSpecForInnerWindow`、`UValueForInnerWindow`、`…InfoForInnerWindow`、`SolarHeatGainCoefficient{Heating,Cooling}ForInnerWindow`、`GlassTypeForInnerWindow` | `Yes` | |

### 4.3 Door／DoorPart、Foundation、LinearHeatBridge

- `Door`：`Name`、`Adjacent`、`Direction`、（例では `Area`）。`DoorPart`：`Area`（必須）、`HasShade`＝日よけ効果係数の指定 `Yes`/`No`（`Outside` かつ下面以外で必須）、`GammaH`/`GammaC`、`UValue`、`UValueInfo`、`Attachment`＝`No`/`Shutter`/`Shoji`/`WindbreakSpace`、`SolarAbsorptance`。大部分がガラスのドア（勝手口など）は窓にする（ガイド）。
- `Foundation`：`Name`、`Area`（任意）、`OuterLength`（必須、小数 2 桁）、`PsiF`（必須、小数 2 桁）、`Adjacent`（必須）。
- `LinearHeatBridge`：`Name`、`StructureType`＝`Wood`/`RC`/`Steel`、`Adjacent`、`Direction`（2 つまでカンマ区切り）、`Length`、`LinearThermalTransmittance`（Wood・RC）、鉄骨の `ExteriorThermalResistance`・`Type`（`Column`/`Beam`）・`ColumnInterval`・`BeamInterval`、`GammaH`/`GammaC`、`SolarAbsorptance`。木造軸組は書かなくてよい（Ψ＝0、前の調べ物）。

### 4.4 `Material` の値（λ は入力シート Ver.3.11.0 の `data` シートの値、W/(m·K)）

| Material | 名前 | λ |
|---|---|---|
| `Steel`/`Aluminum`/`Copper`/`StainlessSteel` | 鋼・アルミ・銅・ステンレス | 55／210／370／15 |
| `Rock`/`Mud`/`Concrete`/`LC1`/`LC2` | 岩石・土壌・コンクリート・軽量 1 種・2 種 | 3.1／1／1.6／0.8／0.5 |
| `CBheavy`/`CBlight`/`Mortar`/`ECP` | CB 重・軽、モルタル、押出成型セメント板 | 1.1／0.53／1.5／0.4 |
| `GypsumPlaster`/`CementPlaster`/`MudWall`/`Glass`/`Tile`/`Brick`/`RoofTile` | せっこうプラスター・しっくい・土壁・ガラス・タイル・れんが・かわら | 0.6／0.74／0.69／1／1.3／0.64／1 |
| `DressedRockwoolBoard`/`Vsboard`/`Wood`/`PlywoodBoard` | ロックウール化粧吸音板・火山性ガラス質複層板・天然木材・合板 | 0.064／0.13／0.12／0.16 |
| `CementWoodWool`/`CementWoodFlake`/`HardFiberBoard`/`MDF`/`CLT` | 木毛・木片セメント板・ハードボード・MDF・CLT | 0.13／0.15／0.17／0.12／0.12 |
| `VinylFloor`/`FRP`/`Asphart`（綴りのまま）/`Tatami`/`Carpet` | ビニル床・FRP・アスファルト・畳・カーペット | 0.19／0.26／0.11／0.15／0.08 |
| `GW10K`/`16K`/`20K`/`24K`/`32K` | グラスウール | 0.05／0.045／0.042／0.038／0.036 |
| `HGW16K`/`24K`/`32K`/`40K`/`48K` | 高性能グラスウール | 0.038／0.036／0.035／0.034／0.033 |
| `BlowingGW13K`/`18K`/`30K`/`35K` | 吹込み用 GW | 0.052／0.052／0.04／0.04 |
| `SprayedRockWool`/`RockWoolMat`/`RockWoolFelt`/`RockWoolBoard` | ロックウール | 0.064／0.038／0.038／0.036 |
| `BlowingRockWool25K`/`65K` | 吹込み用ロックウール | 0.047／0.039 |
| `BlowingCelluloseFiber25K`/`45K`/`55K` | セルローズファイバー | 0.04／0.04／0.04 |
| `XPSPlate1`/`2`/`3` | 押出法ポリスチレン 1〜3 種 | 0.04／0.034／0.028 |
| `PolyethyleneFoam1`/`2` | A 種ポリエチレン 1種2号・2種 | 0.042／0.038 |
| `EPSPlateSP`/`1`/`2`/`3`/`4` | ビーズ法ポリスチレン 特号〜4号 | 0.034／0.036／0.037／0.04／0.043 |
| `PUFPlate1`/`2` | 硬質ウレタン 2種1号・2号 | 0.023／0.024 |
| `PhenolicFoamPlate1`/`2` | フェノール 1種1号・2号 | 0.022／0.022 |

名前と XML の値の対は XML 仕様書、λ はシート。製品の値（JIS 表示など）は `LambdaValue`＋`MaterialInfo` で入れる。

## 5. 「住宅・住戸の外皮性能 計算条件入力シート」Ver.3.11.0 の列の並び

シート：`ホーム`（建物名称・地域区分・住所）、`①壁等-木造`、`②壁等-RC造`、`③壁等-鉄骨造`、`④壁等-直接入力`、`⑤窓`、`⑥ドア`、`⑦基礎`、`⑧熱橋`、`①計算`〜`③計算`（部位の仕様の層）、`data`（選択肢）。入力欄の外は保護されている。選択肢は日本語の文字（XML の英字ではない）。

| シート | 列（B から順） | 入力の行 |
|---|---|---|
| ①壁等-木造 | B 名前／C 部位の種類／D 隣接空間の種類／E 方位／F 面積 m²／G 仕様（①計算の番号 W01〜W20）／H 暖房期の日よけ効果係数／I 冷房期／J 日射吸収率の指定の有無／K 値 | 9〜48（40 行） |
| ④壁等-直接入力 | B 名前／C 隣接／D 方位／E 面積／F U／G U の根拠資料／H γH／I γC／J α の指定／K α | 9〜48 |
| ⑤窓 | B 名前／C 隣接／D 方位／E 面積／F 二重窓／G 建具仕様／H 建具仕様（内窓）／I 外気側の伝熱開口面積／J 室内側／K U／L U の根拠／M U（内窓）／N 根拠（内窓）／O 付属部材（U）／P 枠の影響の有無／Q ガラスの仕様／R 内窓のガラス／S 付属部材 暖房期／T 冷房期／U η 暖房期／V η 冷房期／W 備考／X・Y η（内窓）／Z 備考／AA 算定方法（計算しない・簡易法・詳細法）／AB 上方の日よけの有無／AC y1／AD y2／AE z／AF y'2（mm）／AG γH／AH γC／AI ガラス仕様の区分 | 9〜48（40 行） |
| ⑥ドア | B 名前／C 隣接／D 方位／E 面積／F U／G U の根拠／H 付属部材／I 日よけ効果係数の指定／J γH／K γC／L α の指定／M α | 9〜16（**8 行**） |
| ⑦基礎 | B 名前／C 隣接／D 外周長さ m／E 土間床等面積 m²／F 線熱貫流率 | 9〜16（**8 行**） |
| ⑧熱橋 | B 名前／C 構造の種別／D 隣接／E 方位①／F 方位②／G 長さ／H Ψ／I 外装材＋断熱補強材の R／J 部位／K 柱見付／L 梁見付／M γH／N γC／O α の指定／P α | 9〜29 |
| ②RC造・③鉄骨造 | ①に「外気側空気の種別」（F）が入る。③は「熱橋の入力」の R（I） | |

`①計算`（木造の仕様 W01〜W20 を横に並べる。1 仕様の中）：部位の種類／計算方法（詳細・簡略）／断熱工法／構法の種別（軸組・枠組）／工法の種類／断熱箇所／外気側の種別。その下に**断面 6 つ × 層 10**、列は「面積（詳細計算法）／層 No.／層の種類（固体層・空気層）／厚み **m**／外張断熱材の熱抵抗低減／入力方法（素材名を選択・数値を入力）／素材名／熱伝導率／根拠／空気層の種類」。層は**上が外気側**。2 つ目の仕様は B 列から 26 列右の AB 列から始まる。
`②計算`・`③計算`：層 No.／層の種類／厚み／入力方法／素材名／λ／根拠／空気層の種類。

`data` の主な選択肢：断熱工法＝充填断熱工法／充填＋付加／土壁の外張断熱工法／土壁以外の外張断熱工法／桁間断熱工法／充填＋外張／外張断熱工法。工法の種類＝軸組構法（床梁・束立大引・剛床・床梁土台同面・外壁）／枠組構法（床・外壁）／無し（天井・屋根）。断熱箇所＝根太間・大引間・根太間＋大引間・柱・間柱間・たて枠間・桁・梁間・たるき間。外気側＝「外気・外気に通じる空間」／「外気以外（通気層、小屋裏、床裏等）」。

シートの著作権は（株）ユーワークスと（一社）日本サステナブル建築協会。ホームに、著作権表示・条件・免責を残せば再配布と使用を認める旨の条件がある（BSD 型）。名前を宣伝に使うには書面の許可が要る。

## 6. 結果の出力と、適判までの流れ（人がする所）

### 6.1 流れ（戸建住宅）

| 順 | する事 | 誰 | SketchBRep が手伝える事 |
|---|---|---|---|
| 1 | 外皮プログラムに同意し、入力シート（Excel）をアップロードして UA・ηAH・ηAC・外皮面積を得る（協会の Excel 計算書などで出してもよい） | 人 | シートに入れる値をそろえる |
| 2 | 住宅版（一次エネ）に同意し、基本情報〜設備を入れる（または XML を取り込む）→ 計算 → 「PDF を出力する」 | 人 | XML／入力値の一覧 |
| 3 | 登録システムに同意し、計算結果 PDF をアップロード、物件の情報を入れる | 人 | 入れる情報の一覧（§6.2） |
| 4 | 「適判用」と刻印された PDF をダウンロード | 人 | 保管場所・日付・整理番号を記録 |
| 5 | 計画書（第四面・第五面ほか）と図書、適判用の PDF を判定機関へ | 人 | 図書・計画書の欄 |

差し替えは前の「整理番号」を入れる。2027年1月中旬からは**直近の番号**かを確かめる（出力した PDF を残す）。

### 6.2 登録システムで入れる物件の情報（API の要求パラメータから。Web の画面の欄は同意の後ろで見ていない）

計算結果 PDF／計算プログラム区分（住宅版）／住宅種別（建売戸建 1・注文戸建 2・賃貸アパート 3・分譲マンション 4・その他 9）／建築主／代理者／設計者（省エネ計算をした事務所名か氏名）／延べ面積／工事種別（新築・増築・改築）／構造（木造 1・鉄骨 2・RC 3・混構造 90・その他 99）と混構造の詳細／都道府県／市区町村／着工予定年月／差し替えの整理番号／気候風土適応住宅か／太陽光（設置する・しない、できない理由、その他の詳細）。
2027年2月中旬の予告：事業者規模（戸建：5 戸未満〜300 戸以上の 5 区分）が必須、太陽光の設置形態（自己保有・PPA/リース・その他）、住宅種別の条件の変更。

### 6.3 計算結果の中身

- 住宅版の画面（Ver.3.0.0 のテキスト）：用途ごとの設計・基準一次エネ、合計、達成・未達成（合計で判定）、BEI（その他を除く）、二次エネ換算の参考値、発電量・売電量、「PDF を出力する」。
- 住宅版の API の `eval` の答え：`E_H` `E_C` `E_V` `E_L` `E_W` `E_M` ほか用途ごとの設計値と `E_S…` 基準値（MJ/年）、`E_T_gn_du_GJ`・`E_ST_gn_du_p_GJ`（省エネ基準の設計・基準、GJ/年）、`STATUS_gn_p`（達成・非達成）、`BEI_gn_du`、`U_A`・`ETA_AC`・`ETA_AH`、`ProgramName`・`ProgramVersion`・`OutputDate`、`error`。
- 外皮の API の答え（`CalcResult`）：`UA`・`UAStandard`・`EaterAC`・`EaterACStandard`・`EaterAH`・`q`・`mC`・`mH`・`TotalArea`・`TotalArea_Ai`・`TotalArea_AEF`・`TotalOuterLength` ほかと、部位ごと（U、層、方位係数、日射の y1・y2・y'2・z・f）。
- **Ver.3.11.0 の計算結果 PDF の紙面（外皮・住宅版）は読んでいない**（出すには同意と入力が要る）。

## 7. API の仕様と利用条件（読んだだけ。送っていない）

| API | エンドポイント | 要求／応答 |
|---|---|---|
| 外皮 | `POST https://api.lowenergy.mlit.go.jp/envelope/1/eval`（版指定 `…/1/v3110/eval`） | 外皮の XML（`application/xml`）→ `CalcResult` XML。PDF を出す口は仕様書に無い。仕様書の §2.3 は「JSON」と書くが例は XML |
| 住宅版 | `…/house/1/eval` | `<request><model><House …/></model></request>`（形は例のとおり）→ `<response>`。誤りは 400 と `error/Message`（日本語） |
| 住宅版の様式 | `…/house/1/report` | 同じ要求 → `<content>` に PDF（Base64） |
| 日よけ効果係数 | `…/shading/1/compute`・`report` | JSON。仕様書に「認証は不要」 |
| 適判の登録 | `POST https://regist.lowenergy.mlit.go.jp/api/v1/register` | multipart（PDF＋§6.2 の情報。**建築主の氏名を含む**）→ 適判用の PDF。連続実行の禁止、過度な要求は 429 |

利用条件（外皮・住宅版の API 利用規約 2021.04）：予告なく停止・劣化・仕様変更／アクセス制限あり／**クレジットの表示の義務**（「本サービスは、住宅・住戸の省エネルギー性能の判定プログラム API 機能を使用しています。ただし、本サービスの内容は国立研究開発法人建築研究所又は国土技術政策総合研究所によって保証されたものではありません。」）／**連続実行の禁止**・短時間の大量アクセスの禁止／利用状況の聴取あり／無保証・免責／不適切な利用の損害の補償／日本法・東京の裁判所。
API の頁：「計算結果は、届出等に利用できます」「サポートは行っていない」。旧 URL（`api.lowenergy.jp`、`regist.lowenergy.jp`）は 2027-11-30 まで。
外皮・住宅版の現行の仕様書に鍵・認証の手順は書かれていない（住宅版の変更履歴の 2020 年に「認証機能追加」の一行があるが、中身の説明は見当たらない）。

## 8. 今の外皮の入力表（energy1／energy2b）と、シート・XML の対応表

| アプリの値（`EnvelopePart` ほか） | 入力シート | 外皮の XML | 足りる？ |
|---|---|---|---|
| 地域の区分 `energy_region` | ホーム 地域区分 | `Envelope@Region` | ○ |
| 建物名称・所在地（計画概要） | ホーム 建物名称・住所 | `@Name`・`@Description` | ○（API で送るなら入れないでよい。任意） |
| 部位の名前（階・方位） | 各 B 列 | `Name` | ○（API で送る時は室名などを出さない選択を） |
| 部位の種類 roof／ceiling／wall／floor | ① C | `Wall@Type`＝`Roof`/`Ceiling`/`ExternalWall`/`Floor` | ○ |
| `adjacent` outside／open／close／separator／separator_zero | D | `Adjacent`（今の `xml` の値のまま） | ○ |
| `direction` N…NW／top／bottom | E 方位（日本語、top＝屋根上面） | `Direction`（`Top`/`Bottom`） | ○（変換だけ） |
| `areaM2` | F | `Area` | ○（壁の高さの基準の注意は energy1 のまま） |
| `method` floor_beam_joist | 軸組・床梁・根太間 | `FrameFloorBeam`＋`FloorJoistInterval` | ○ |
| 〃 sleeper_joist／sleeper_between | 束立大引・根太間／大引間 | `FrameSleeper`＋`FloorJoistInterval`／`FloorBeamInterval` | ○。根太間＋大引間の両方は今の選択肢に無い |
| 〃 rigid／flush_joist | 剛床／床梁土台同面 | `FrameRigidFloor`／`FrameSameLevel`＋`FloorJoistInterval` | ○ |
| 〃 pillar | 軸組（外壁）・柱・間柱間 | `FrameWall`＋`PillarInterval` | ○ |
| 〃 beam／rafter | 無し（天井・屋根）・桁・梁間／たるき間 | `Type`＋`RoofBeamInterval`／`RafterInterval` | ○ |
| 〃 outside（外張断熱） | 断熱工法＝外張断熱工法ほか | 対応する属性が `Wall` に無い（層の `ExternalReduction` と構成で表すと読める） | △ 表し方は未確認 |
| 〃 other | ④直接入力 か 詳細計算法 | `Direct` か `Accurate` | △ |
| （無い）構法が枠組（2×4） | 枠組構法 | `WallFloor`/`WallWall`＋`StudInterval` | ×（木造軸組だけなら不要） |
| `ventilated`（層の名前に「通気」） | 外気側の種別 | `Outside`＝`Yes`/`No` | △ 名前からの推し。天井（小屋裏）・床裏は `No`。入力の欄にして確かめられるとよい |
| 断熱材 `material`（自由な文字）・`thickness`・`conductivity`・`resistance` | ①計算の層（素材名か λ＋根拠、厚み m） | `SolidLayer`（`Material` か `LambdaValue`＋`MaterialInfo`、`Thickness` m） | △ **R だけの入力は書けない**（厚さと λ が要る）。素材の区分（§4.4）を選ぶ欄が無い |
| （無い）断熱材以外の層（せっこうボード・合板など）と空気層 | 層 2〜10 | `SolidLayer`・`AirLayer` | × 無くても出せるが U は大きめ。今の壁の層は名前と厚さだけ |
| （無い）熱橋部（柱・梁・たるき）の層・木材の厚さ | 断面 2 以降 | `HeatBridge`／`MixPart` | × 断熱材の厚さの天然木材を自動で作る（energy2b の仮定）か、厚さの欄を足す |
| 外張の低減 | 外張断熱材の熱抵抗低減 | `ExternalReduction` | ○（energy2b は常に掛ける。外せる欄が無い） |
| （無い）日射吸収率 α、壁の日よけ効果係数 | J・K、H・I | `SolarAbsorptance`、`GammaH`/`GammaC` | γ は 1 を書けばよい。α は任意 |
| 窓の面積 | ⑤ E | `WindowPart@Area` | ○ |
| `frame` wood_resin／composite／metal | G 建具仕様 | `SashSpec`＝`WoodenOrResin`/`Mix`/`Metallic` | ○ |
| `uValue`・性能の資料 `source` | K・L | `UValue`・`UValueInfo` | ○ |
| `solarGain`（窓の η） | U・V（暖冷同じ値）、P＝無し | `SolarHeatGainCoefficient…`＋`FrameRef="No"` | △ XML の属性は「**ガラスの** η」。建具の η を入れる時の `FrameRef` は読みなので、一度 Web の結果で確かめる |
| `glassSolarGain` | U・V、P＝有り | 同＋`FrameRef="Yes"` | △ 同上 |
| `glass`（自由な文字） | Q ガラスの仕様（η を入れない時） | `GlassType` | × 9 区分の選択の欄が無い |
| `shading` shoji／blind／other | O（U）・S・T（η 暖冷） | `AttachmentForUValue`、`AttachmentForEaterValue{Heating,Cooling}` | × **シャッター・雨戸・風除室が無い**。U 用と日射用が分かれていない。3.11.0 の「内付けの日射遮蔽部材／外付けの日射遮蔽部材」と季節ごとが無い。日射の付属部材は `GlassType` がある時だけ |
| `shade`・y1・y2・z | AA・AB・AC・AD・AE | `FcMethod="Simple"`・`HasShade`・`WindowTopToEaveHeight`・`WindowHeight`・`EaveDepth` | ○。日よけ無しは `HasShade="No"`。形から分からない窓は `FcMethod="No"` が一律の値（0.51／0.93）に当たると読むが未確認 |
| 日よけが窓の一部／先端が見付けにかかる | AF | `WindowBottomToEaveHeight`（y'2） | × y'2 を出していない |
| （無い）二重窓（内窓） | F・H〜J・M・N・R・X・Y | `IsSetWindow` ほか | ×（`No` 固定なら出せる） |
| ドアの面積・U | ⑥ E・F・G | `Door`・`DoorPart` | ○。付属部材・日よけ指定は「なし」「指定しない」固定で出せる |
| 土間床等の外周 `perimeterM` | ⑦ D | `Foundation@OuterLength` | △ **床裏に面する辺が抜けている可能性**（§10-1） |
| 土間床等の面積 | ⑦ E | `Area` | ○。2 行に分ける時は面積を片方に（記入例は片方 0） |
| Ψ（表13・14） | ⑦ F | `PsiF` | ○（energy2b の値）。早見表・任意評定の値を入れる欄は無い |
| 土間床等の隣接空間 | ⑦ C | `Adjacent` | △ 外気側／床裏側を分ける |
| （無い）基礎壁（立上り）の U | ① か ④（外壁等として） | `Wall` | × 入れていない（energy2b の注記のとおり） |
| 熱橋 | ⑧ | `LinearHeatBridge` | 木造は不要 |

## 9. 一次エネ：今の入力との対応と足りない欄

| XML | 今のアプリ | 足りる？ |
|---|---|---|
| `TotalArea`、`Zone`（LDK・Other の面積） | 床面積の区分（表 18） | ○（仮想床・収納の寄せ・階段の上部の確かめは要る） |
| `Environment@Region` | `energy_region` | ○ |
| `@AnnualSolarLevel` | 無い | ×（太陽光・太陽熱の時） |
| `Envelope`（A_env、UA、ηAH、ηAC） | 参考計算（表 19） | △ **公式の値（外皮プログラムの結果）を入れる欄**が要る。参考値をそのまま書き出さない |
| 蓄熱・床下換気・通風 | 無い | ×（既定は利用しない） |
| `Heating`・`Cooling`（区分ごとの機器、効率の区分、敷設率など） | 設備の機器（種類 heating_cooling、名前・型番・性能値の**文字**） | × 構造化が要る |
| `Ventilation` | 24 時間換気の計算（方式・風量）＋設備の機器 | △ 方式は写せる可能性。比消費電力（消費電力 W）、ダクト径・DC、熱交換の値が無い |
| `Hotwater`（熱源機・浴槽・配管・水栓 3 か所） | 設備の機器 hot_water（文字） | × |
| `Lighting`（区分ごと） | 設備の機器 lighting（文字） | × |
| `Photovoltaic` | 設備の機器 solar（文字） | × 容量・種類・設置方式・方位（真北から出せる）・傾斜（屋根の勾配から出せる）・パワコン効率 |
| 太陽熱・空気集熱・コージェネ | 無い | ×（使う家が出てからでよい） |

## 10. 段3 の案

### 10-1. 先に確かめて直す事（段2 の値に効く）

- **土間床等の外周の床裏側の辺**。記入例は 1 つの土間を「外気に面する部分」（外気、外周 3.18 m、面積 2.48 m²）と「外気に面さない部分」（外気に通じていない空間又は外気に通じる床裏、外周 3.18 m、面積 0）の 2 行で入れている。技術情報の第三節 付録A.3 は「土間床等の外周部の基礎の心の水平方向の長さ」、用語は「土間床の外周部」で、外気側に限る言葉は無い。→ 浴室・玄関の土間が床断熱の床裏と接する辺を、H 0.7 の行として足すのが正しいと思われる。小さい直し（`EnvelopeInputs.cpp` の外周の取り方、`EnvelopePerformance.cpp` の H）。直すと例題の UA が少し上がる。

### 10-2. 作る順（おすすめ順）

| 段 | 中身 | 外へ送る？ | 大きさ |
|---|---|---|---|
| 3a | **入力の欄の追加**：断熱材の区分（§4.4 の選択＋λ）、通気層（外気側の種別）、熱橋部の木材の厚さ、ガラスの仕様（9 区分）、付属部材（U 用／日射の暖房期・冷房期）、土間の外周の外気側／床裏側 | 送らない | 中 |
| 3b | **外皮：入力シートに貼る表**（シートの列の順・日本語の選択肢のまま）を表の窓と CSV で出す。人が公式のシートの緑のセルに貼る。部位 40・ドア 8・基礎 8・仕様 W20 を超えたら知らせる（同じ方位・仕様の面積をまとめる） | 送らない | 小〜中 |
| 3c | **一次エネ：設備の構造化と住宅版の XML の書き出し**。人が住宅版の「取込」で読む。UA などは外皮プログラムの結果を人が入れた値を書く | 送らない（人が Web に入れる） | 大（暖冷房・換気・照明・給湯・太陽光の順に分けられる） |
| 3d | 外皮：入力シート（xlsx）へ直接書き込む。人がダウンロードしたシートを指定し、写しに値を入れる。**未確認の危険**：保護されたシートと数式を壊さず書けるか、アプリで書いた後に Excel で開いて保存し直さないとプログラムが古い計算値を読まないか | 送らない | 中 |
| 3e | 外皮の XML の書き出し（API 用・記録用）。API で送るのは**オーナーの判断の後**。送る時は毎回確かめる・連続実行しない・クレジット表示・名称と所在地を入れない | API は送る | 書き出し中＋送信小 |
| 3f | 結果の記録：公式の UA・ηAC・BEI、プログラムの版、出力日、適判用 PDF の場所と整理番号。計画書 第四面・第五面と工程 9 | 送らない | 小 |

- 3c の最初に、**現行 3.11.0 の住宅版で XML の取込ができるか**をオーナーに一度見てもらう（同意して画面を開く必要がある）。できれば、手で数項目入れて「保存」した XML を 1 つもらうと、仕様書の綴りの乱れ（`Est165`、`ZeroPointSavenPerHour`、長い `Type` の値）をそのファイルで確かめられる。
- 3b の突き合わせ：例題の写し 1 棟を貼って外皮プログラムの UA と段2 の参考値を比べる（energy2b の残りの宿題と同じ手間でできる）。
- 版は年 2 回（4 月・10 月）変わる。書き出しは「どの版の仕様か」を持ち、版が違えば知らせる。3.11.0 では窓の η と付属部材の属性が変わった。
- 適判の登録 API を使う案は作らない（建築主の氏名などを送るうえ、2027年2月に項目が変わる。人が画面でする方が安全）。

## 11. 未確認の事

- 現行 Ver.3.11.0 の住宅版の画面に XML の「保存・取込」があるか（根拠は Ver.3.0.0 のテキスト）。取込が XML 仕様書の全部の属性を受けるか。
- 外皮の XML の層の順（外が先か内が先か）、外張断熱・付加断熱の `Wall` での表し方、`FrameRef` と建具の η の関係、`FcMethod="No"` の時の f の値。
- XML 仕様書の例は `Material="GypsumBoard"` を使うが、`Material` の値の一覧にも入力シートの素材名にもせっこうボードが見当たらない。せっこうボードは `LambdaValue` で入れるか、値が通るかを確かめる。
- 一次エネの XML で、区分に機器を置かない（設置しない）時の書き方、照明を付けない区分の書き方。
- 仕様書の綴り：`Est165`／`East165`、`ZeroPointSavenPerHour`、`IndcSpecStandardForRenovationPart`、`IntegratedGasLatentHeatRecovery` の周り（改行と綴りの乱れ）。地中熱のタイプは XML が 5 つ、ガイドは 6 つ。
- 入力ガイドの**図で示す選択肢の流れ**（給湯の熱源機の選び方など）は読んでいない。選択肢は XML 仕様書で補った。用語解説の全部も読んでいない。
- 外皮の API の計算結果 XML の属性の本文。
- Ver.3.11.0 の計算結果 PDF の紙面。API の `report` の PDF が登録システムで受け付けられるか。
- 登録システムの Web の画面の欄（同意の後ろ）。
- 入力シートの保護を外さずにアプリから書けるか、プログラムがシートの数式の結果を読むのか入力欄だけ読むのか。
- 天井断熱の天井の上の小屋裏の `Adjacent`（`Open` の推しのまま）。記入例の天井は「外気・屋根上面」で入れている（`外気` を使う例）。どれを選ぶかは審査機関に確かめる。
- 開口の U・η にカタログの値を使う時に求められる根拠（`UValueInfo` に書く物）。

## 12. オーナーに確かめてほしい事

1. 住宅版の Web プログラムを一度開き（使用許諾条件に同意）、「保存」で XML が出て「取込」で戻るかを見る。出した XML を 1 つ置いてもらえると書き出しを合わせられる。
2. 使用許諾条件では、Web に入れた建材・設備の仕様と結果が国や審査機関の施策・研究・審査に使われる（手で入れても同じ）。API を使う時はさらに設計の値をアプリから送る事になる。**API を使うか**（使わなくても 3b・3c で申請の道は作れる）。
3. 外皮の渡し方は「貼る表（3b）」から始めてよいか、「シートに直接書く（3d）」まで要るか。

## 13. 確かめ

- 調べ物だけ。コードの変更・ビルド・テストはしていない。
- 上の値は本文の文字の取り出し（`pdftotext`、`openpyxl`、公開ページの文章）から。PDF の紙面を画像で見た確かめはしていないので、表の組みが大事な所（値と意味の対）は raw の並びで確かめた。
