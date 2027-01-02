# 許容応力度計算（令第82条各号・第82条の4）：何を、どの根拠で計算しているか

コードの頭の `Lane beam2` などの印は、この計算を章ごとに作った時の名前。章の説明・根拠・人の入力を、ここに 1 枚でまとめる。
**どの答えも参考値**。足りない物が 1 つでもあれば「未評価」で、合格・適合とは言わない。「以内」は比が 1 以下というだけ。

## 章と命令

| 章（印） | 見る物 | 読む命令 | 入れる命令 | 主なファイル |
|---|---|---|---|---|
| 確かめ方（route1） | 規模から見た計算の要否、計算で外せる規定・残る規定 | `structural_route` | `set_structural_route` | StructuralRoute |
| 鉛直構面（wallasd1） | 通りごとの許容せん断耐力・剛性・偏心率・比 | `check_wall_lines` | `set_wall_line_inputs` | WallLineCheck |
| 水平構面（floor1） | 床・屋根の区間のせん断、縁の横架材の引張力 | `floor_diaphragm` | `set_floor_diaphragm` | FloorDiaphragm |
| 接合部（joint1） | 柱頭・柱脚の引抜き、筋かいの端 | `column_joint_checks` | `set_column_joint_check` | JointCheck |
| 横架材（member1・beam2・windbeam1） | 曲げ・せん断・たわみ、欠き取り、梁に載る耐力壁、仕口、面外の風、軸力 | `member_checks`・`beam_detail_checks`・`wind_beam_checks` | `set_member_check`・`set_beam_detail`・`set_wind_beam` | MemberCheck・BeamDetailCheck・WindBeamCheck |
| 柱（post2） | 軸力の流れ、座屈、面外の風、めり込み | `column_post_checks` | `set_column_post_check` | PostAxial・PostCheck |
| 土台（sill1） | 土台の曲げ・せん断、アンカーボルト、座金 | `sill_checks` | `set_sill_check` | SillCheck |
| 軒先・屋根ふき材（eave1） | 吹上げ、垂木・母屋・棟木、留め付け | `eave_checks` | `set_eave_check` | EaveCheck |
| 接地圧（ground3・structcalc1） | 区画ごとの長期、地震・風の転倒と短期 | `foundation_pressure` | `set_foundation_pressure` | FoundationPressure |
| 基礎梁・底盤（fbeam1） | 長期・短期の曲げとせん断、人通口 | `foundation_beam_checks` | `set_foundation_beams` | FoundationBeam |
| つなぎ（link1・struct1） | 前の章の答えを次の章へ渡す。同じ力・材料が章ごとに違わないかの照合 | `structural_checks` | ― | StructuralChain |
| 計算書（report1・structfig1） | A4 の 1 冊と、断面検定比図・応力図・基礎反力図 | `structural_report`・`structural_figures` | ― | StructuralReport・StructuralFigures |
| 画面（structview1・2、structgui3、structwalk1） | 部材ごとの色と比、入れる順、直し案、まとめて足す案 | `member_results`・`structural_steps`・`propose_structure_fixes` | `apply_structure_fixes` | MemberResults・StructuralSteps・MemberFixes・WallPlan |

章の順は、荷重 → 壁 → 床 → 接合部 → 梁 → 柱 → 土台 → 屋根ふき材 → 地盤 → 基礎（力が流れる順に、自分で決めた）。規則 第1条の3 表三（四）項の図書との対応は、計算書の終わりの表。

## 根拠

1. **法令の値**（令・告示）は、条と URL と読んだ日を、答えの `basis` と計算書に書く。
2. **法令の本文に無い式**は、力の釣り合いと材料力学で説明できる物だけ。公の計算例・公の資料に同じ形があるかを 2027-01-02 に見た：

| 式・見方 | 公の資料 |
|---|---|
| 引抜き T ＝ 壁の耐力の差 × 高さ × 押さえの係数 ＋ 上の階の分 × 検定比の割合 − 軸力 | JIS A 3301 を用いた木造校舎に関する技術資料 別冊 構造計算書 設計例２ 6.5（文部科学省） |
| 押さえの係数 0.8・0.5、筋かいの補正値 | 国土交通省 審査マニュアル 第3版 |
| 床を耐力壁の通りで支えた単純梁と見る、縁の引張力 ＝ 曲げ ÷ 奥行 | 同 別冊 構造計算書 6.4・6.6（国立教育政策研究所） |
| 圧縮の比 ＋ 曲げの比 ≦ 1（面外の風を受ける柱） | 同 7.4 |
| 基礎梁：長期は中央をピン・端を固定、短期は耐力壁の脚の押し引き | 同 9.3 |
| 鉄筋コンクリートの梁の許容せん断力、α、j ＝ 7/8·d | 大阪府「よくある指摘事例」4.2.6・4.2.7 |
| 端の下側の欠き取り Ae ＝ A0²÷A | 林産試だより 2018年4月号（道総研 林産試験場） |
| 床倍率・接合部倍率 | 評価方法基準（平成13年国交告第1347号） |
| 梁の欠き取りの割合の候補（押した時だけ入る） | 群馬県産横架材スパン表 第2版 |

3. **法令にも公の資料にも値が無い物は、コードに入れない。** 人が値と出典を入れる。無ければ未評価：
   剛性を決める変形角 1/n、筋かいの長さによる低減、金物の許容耐力、摩擦係数、アンカーボルト 1 本のせん断耐力、
   コーン状破壊の係数 k（Ta ＝ k·Ac·√Fc の形。ほかの形の式の値は、この形に直して入れる）、1/250 以外のたわみの限度、底盤の曲げの係数の表（空欄なら板の計算）。

## 見ていない物・設計者に聞く物

- 杭、独立基礎の曲げ、ねじれた屋根、斜めの壁線の細かい分け方、床のたわみによる壁ごとの変形の違い。各章の `not_included`・`assumptions` に書いてある。
- 梁が梁に掛かる所の真上の荷重をどちらの仕口が持つか、布基礎の接地圧を区画の平均で見てよいか、布基礎の転倒を 1 つの硬い底で見てよいか、は構造の設計者の判断。
