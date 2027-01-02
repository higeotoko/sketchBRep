// Lane topublic: the public papers that show the ways of working out which no law's text has (the ways only; their numbers are not used).
#pragma once

namespace sbr::doc {
// 文部科学省「JIS A 3301 を用いた木造校舎に関する技術資料」（平成27年3月）別冊 構造計算書: 設計例１・２, read 2027-01-02.
inline constexpr const char* kSchoolCalc1 =
    "JIS A 3301 を用いた木造校舎に関する技術資料（平成27年3月）別冊 構造計算書（国立教育政策研究所が載せる https://www.nier.go.jp/shisetsu/pdf/gijyutsu_sub.pdf 、2027-01-02 に読んだ。式の形だけを見て、例の数字は使っていません）";
inline constexpr const char* kSchoolCalc2 =
    "JIS A 3301 を用いた木造校舎に関する技術資料 別冊 構造計算書 設計例２（文部科学省が載せる https://www.mext.go.jp/b_menu/shingi/chousa/shisetu/019/shiryo/__icsFiles/afieldfile/2015/04/03/1356324_06.pdf 、2027-01-02 に読んだ。式の形だけを見て、例の数字は使っていません）";
// 北海道立総合研究機構 林産試験場「林産試だより」2018年4月号.
inline constexpr const char* kNotchedEnd =
    "林産試だより 2018年4月号 13頁（道総研 林産試験場 https://www.hro.or.jp/upload/8609/1804-4.pdf 、2027-01-02 に読んだ）";
// 大阪府, the cases its reviewers often point out: 4.2.6 and 4.2.7 write the beam's formula.
inline constexpr const char* kConcreteBeam =
    "大阪府が載せる構造の「よくある指摘事例」4.2.6（梁の許容せん断力の式）・4.2.7（α ＝ 4/(M/(Q·d)＋1)、1〜2、j ＝ 7/8·d） https://www.pref.osaka.lg.jp/documents/35034/06_a42kakushukouzounosekkei_1.pdf （2027-01-02 に読んだ）";
}  // namespace sbr::doc
