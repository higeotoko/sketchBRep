# lawaudit2：前回（lawaudit1）の後に足した・変えた法令の値を本文と照らす

- 枝：`lane/lawaudit2`（土台 `origin/lane/base515` ca4fb2ce）。行の番号もこの時点。
- 範囲：lawaudit1 の後に足した・変えた行のうち法・令・規則・告示を引く 288 行（全部に目を通した）と、壁・柱・N値の差分。前回照らして変わっていない行は、もう一度は読んでいない。
- 根拠：e-Gov 法令 API v2 と国交省の告示の PDF だけ。版は建築基準法 `325AC0000000201_20261124_508AC0000000023`、令 `325CO0000000338_20261124_508CO0000000355`、規則 `325M50004000040_20261124_508M60000800088`、基準省令 `428M60000C00001_20260401_506M60000C00002`。
- 注意：201703 の告示データベースの PDF は平成 29 年までの版。273・1347・1597・1460 号は、その後の改正が無い事までは確かめていない（1460 号の表の「別表第一」は今は「別表第二」。コードは今の番号）。

## 1. 結果

- まとめて 50 行。**違い 0、読み方が分かれる物 1（§3）、確かめられない物 5（§4）**。
- アプリのコード・データ・図は変えていない。試験も build も走らせていない（変えたのはこの文書だけ）。

## 2. 照らした表

1 行に同じ条を引く複数の行をまとめた。

| 場所 | 条 | 本文の値 | アプリの値 | 結果 | 読んだ日・URL |
|---|---|---|---|---|---|
| **防火・避難** | | | | | |
| SitePassage.cpp:219-380 | 令127・128 | 法35条の建築物が対象。1.5 m 以上、階数 3 以下で延べ 200 m² 未満は 90 cm 以上 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| SitePassage・SmokeWindowless.cpp:91 | 令116の2①一・二 | 採光 1/20、排煙 1/50（天井から 80 cm 以内） | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| SmokeWindowless・Schedules | 令128の3の2・126の2 | 50 m² 超、天井の高さ 6 m 超を除く | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| SmokeWindowless・Schedules | 告示1436号（998号で改正、令和7年11月1日施行） | 旧三号を削り、旧四号が三号。階数 2 以下・延べ 200 m² 以下の住宅等で 1/20 以上 | 同じ（「第三号イ」と引く） | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/jutakukentiku/build/content/001970723.pdf) |
| FireEnvelope.cpp:406-837 | 法22・23・25・61・62、令109の9・109の10・136の2・136の2の2 | 木造 1,000 m² 超（法25）、地域ごとの性能の区分 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC0000000201) |
| FireEnvelope・PermitApplication | 令128の4①二・④、128の5①二・②⑥⑦ | 階数 2 以上の住宅の最上階以外の階の火気使用室など | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| FireSpread.cpp:250-259 | 法2六 | 1 階 3 m 以下、2 階以上 5 m 以下 | 同じ。ただし書は使っていないと書いてある | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC0000000201) |
| PermitApplication.cpp:829-952 | 法21①②・27、令108の4①一・109の5一 | 地階を除く階数 4 以上、高さ 16 m 超、3,000 m² 超 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC0000000201) |
| PermitApplication.cpp:932 | 告示771号 第二 第二号 | 高さ 6 m 超の天井の部分で水平投影面積 200 m² を超える物を含む | 同じ（200 m² 以下なら「無」） | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/common/001009484.pdf) |
| **高さ・面積・道路** | | | | | |
| Zoning.cpp:632-828・Schedules | 法52①②⑦⑧⑨⑫、53①②③⑤⑥、54、55 | 容積・建蔽・後退・絶対高さの値と条件 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC0000000201) |
| RoadZones.cpp:426・509、InputDiffers.cpp:55・95 | 法56①〜④⑦、令130の12・132・135の13 | 道路・隣地・北側斜線と緩和 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC0000000201) |
| ShadowRegulation.cpp:232-530 | 法56の2④⑤、令2①七・135の13 | 軒の高さの測り方、対象区域外の 10 m 超 | 同じ。片流れの高い側は「確かめます」 | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC0000000201) |
| Schedules | 法43①・44①、令135の22・115の3 | 接道 2 m、後退の緩和 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC0000000201) |
| BalconyArea.cpp:71、Porch.cpp:1186・1218 | 令2①二 | 中心線から 1 m 以上突き出た軒等は端から 1 m 後退 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| Porch.cpp（slopeLawChecks） | 令26①②・23①ただし書・③、25①④ | 1/8 を超えない、屋外の幅 60 cm 以上、手すり等 10 cm、高さ 1 m 以下は手すり不要 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| **居室・階段・換気** | | | | | |
| Schedules・LoweredFloor.cpp:1114-1156・SlopedCeiling.cpp:181 | 令21①②・22・23①ただし書 | 天井 2.1 m（平均の高さ）、住宅の蹴上げ 23 cm・踏面 15 cm | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| Stair.cpp:26・159・689-697 | 令23②・24・25① | 狭い端から 30 cm、踊場 4 m 以内ごと、手すり | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| FitoutMarks.cpp:175 | 令126① | 1.1 m 以上（2 階以上の階のバルコニー等） | 同じ。合否は未評価 | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| VentilationBasis.cpp:31-44・56-140 | 告示273号 第1・第2・第3・第4（第4 三号は扱わない） | 天井 2.7 m 以上 n 0.6〜0.1、2.9 m 以上 0.4〜0.1、開放 15/10,000 以上 | 区切りの高さも n も同じ | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006532.pdf) |
| Schedules・VentilationBasis | 令20の2一ロ(1)・20の3・20の7・20の8 | V＝20Af/N、2.8／1.2／0.20／0.50 等 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| **設備** | | | | | |
| Mep（1597号の行） | 告示1597号 第2第三号ニ・第三 | 封水 5〜10 cm、阻集器兼用 5 cm 以上、階数 2 以下・500 m² 以下の特例 | 同じ | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006620.pdf) |
| SheetNotes・VentOutlets.cpp:100・SepticTank | 法31、令32・33・35・39・129の2の3二・129の2の4・129の2の5 | 各条の値と引き方 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| **構造** | | | | | |
| ConstructionFrame.cpp:9661・ConstructionWall | 告示1100号 第一第四・六号 | 受け材 厚 3 cm・幅 4 cm（一部 6 cm）以上、くぎ 12・20・30 cm 以下 | 同じ | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/common/001746169.pdf) |
| assets/construction/timber/bearing_walls.json floor_receiver | 同 別表第四 | 4.3・3.7・3.7・2.5・2.5・1.6・1.0・0.9 | 同じ | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/common/001746169.pdf) |
| PanelWalls.cpp:68・ConstructionWall.cpp:640 | 同 別表第十一(一)、第二第十三号 | 第二〜六号の壁どうしは併用できる。和、上限 7 | 同じ（両面張り。上限 7） | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/common/001746169.pdf) |
| LoweredFloor・ConstructionCheck.cpp:1244 | 令46③・告示691号 | 火打ち、根太等の間隔 500 mm 以下・面材厚さ | 同じ | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/jutakukentiku/build/content/001598636.pdf) |
| ConstructionCheck.cpp:1205-1220 | 評価方法基準 1-1(3) 屋根面の表 (11)〜(14) | 0.5・0.7・0.1・0.2 | 同じ（参考と断ってある） | 一致 | 2026-12-31 [本文](https://www1.mlit.go.jp/jutakukentiku/house/content/001753323.pdf) |
| ConstructionCheck.cpp:1274、checks.json | 令47①・告示1460号 三号 | ボルト締、かすがい打、込み栓打その他で存在応力を伝える | 同じ（方法の入力が無ければ未評価） | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf) |
| ConstructionNValue.cpp:210・721 | 告示1460号 二号 表一〜三 | 平家・最上階は表一、ほかは表二 | 同じ | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006504.pdf) |
| FoundationGround.cpp:51・674-750、DrawingSetModel.cpp:118 | 告示1347号 第一 | 立上り 30 cm・12 cm、底盤 12／15 cm、根入れ 12／24 cm、布基礎の幅の表 | 同じ | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006441.pdf) |
| ColumnCheck.cpp:485 | 令43①②⑤⑥、国住指147号 | 細長比 150 以下、座屈の式 | 同じ（Wd の出し方は §3） | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/common/001752270.pdf) |
| Loads.cpp:423-1246 | 令84・85・86② | 表の各行、1,800／1,300／600 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| BeamCheck・MemberCheck.cpp:152-400 | 令82二の表・89 | 長期・短期の組合せ、1.1F/3 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| RoofTypes.cpp:57-75・Roofing.cpp（tileFastening） | 告示109号 第1三号イ〜ニ（令和4年1月1日施行） | くぎ 3 本以上、V0 38 以上、32 以上で F 形（2 本以上のくぎ等を除く） | 同じ | 一致 | 2026-12-31 [本文](https://www.mlit.go.jp/jutakukentiku/build/content/001377013.pdf) |
| SiteFence.cpp:443・456 | 令61・62の8 | 組積 1.2 m 以下、補強 CB 2.2 m 以下、控壁 3.4 m 以内 等 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325CO0000000338) |
| **申請・省エネ・ほかの法令** | | | | | |
| PermitApplication.cpp:768・EnergyDesignStatement.cpp:109 | 省エネ法施行規則2①一イ、基準省令1①二イ(2)・ロ(2) | 仕様基準 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/428M60000800005) |
| EnvelopePerformance.cpp:251-261・553 | 基準省令1①二イ(1)の表（2026-04-01 施行の版） | UA 0.46・0.46・0.56・0.75・0.87・0.87・0.87・―、ηAC 3.0・2.8・2.7・6.7。増改築は (2) | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/428M60000C00001) |
| Schedules・ArchitectCheck | 建築士法3・3の2・3の3・20⑤ | 資格の区分 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC1000000202) |
| Schedules.cpp:6562 | 建築士法施行規則17の35① | 建築設備士の登録番号の欄 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325M50004000038) |
| SheetNotes.cpp:202・645、SitePassage.cpp:380、FireEnvelope.cpp:1539、SitePlanMarks.cpp:190・655 | 施行規則1の3 表一・表二（十）（十六）、令第五章第六節の行 | 床の高さ・防湿方法、有効換気量の算出、通路の幅員、延焼部分の外壁の構造 | 同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325M50004000040) |
| OtherLaws | 令9各号、都市計画法43、農地法、道路法24、道路交通法77（URL は都市計画法。ほかは e-Gov の各法） | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/343AC0000000100) |
| OtherLaws | 水道法16 | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/332AC0000000177) |
| OtherLaws | 下水道法10①③ | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/333AC0000000079) |
| OtherLaws | 浄化槽法3の2・5 | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/358AC1000000043) |
| OtherLaws | 特定都市河川法10 | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/415AC0000000077) |
| OtherLaws | 建設リサイクル法10・同令2 | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/412AC0000000104) |
| OtherLaws | 大気汚染防止法18の15 | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/343AC0000000097) |
| OtherLaws | 文化財保護法93 | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/325AC0100000214) |
| OtherLaws | 森林法10の8 | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/326AC1000000249) |
| OtherLaws | 盛土規制法12・27・30 | 届出・許可の対象 | 引き方が同じ | 一致 | 2026-12-31 [本文](https://laws.e-gov.go.jp/law/336AC0000000191) |

## 3. 読み方が分かれる物（直していない）

**柱の小径の Wd（ColumnCheck.cpp:298-300）**：Wd を直に入れない時、壁量計算の `weight_kn` ÷ 床面積で出す。`weight_kn` は地震用で、積載は令85条の表の（は）600 N/m²。告示1349号・国住指147号は「固定荷重と積載荷重の和」とだけ書き、どの欄かを書かない。令85条の表で柱の構造計算に使うのは（ろ）1,300。

- 影響：2 階建ての 1 階の Wd が最大 700 N/m²（×2 階の床面積÷1 階の床面積）小さく、必要な小径が約 5〜6 mm 小さく出る（**危険側**）。
- A 今のまま：地震用の重さを使う。
- B 1 階に 700 N/m² × 2 階の床面積を足す：CommandHelp.cpp:601 の案内と同じ式。小径の答えが変わる。
- C `weight_kn` から出した 1 階は「要確認」と断る：数は変えない。
- 勧め：B。すぐ決めないなら C。`docs/lanes/houses4.md` の「`wd_n_m2` を自動では入れない」に触れるので、オーナーが決める。

## 4. 確かめられない物

| 場所 | 値 | 理由 |
|---|---|---|
| FireEnvelope.cpp:837、RoofMembers.cpp（eaveBoardsFireLines） | 告示1358号 第5第2号ニ の面戸板 45 mm | 令6告示221号の対照表には、この号の本文が見つからない（75 分・90 分の別の号だけ）。野地板 30 mm とたるき欠きは似た号で同じ言い方。元の告示の PDF は番号の推測で開けなかった |
| FireEnvelope.cpp:935 | 告示225号の「特定不燃材料」の号 | 二次資料による、とコードに断ってある。lawaudit1 D49 のまま |
| SmokeWindowless | 告示992号 | 今回は本文を読んでいない（lawaudit1 に有り） |
| BeamCheck | 告示1024号 の集成材の表 | 今回は開いていない（lawaudit1 の扱いのまま） |
| DistrictPlan ほか | 地区計画・条例・県市の取扱基準の値 | 国の法令でないので、今回の範囲の外 |

## 5. 気付いた物（違いではない）

- Porch.cpp のスロープは、幅 3 m を超える時の中間の手すり（令25条3項）と、高さ 4 m を超える時の踊場（令24条）を書いていない。住宅ではまず起きない。
- 都市計画法43条などのただし書は、文に出していない。
