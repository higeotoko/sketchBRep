#pragma once

// docs/310: 構造詳細図（柱の小径・有効細長比）. The timber columns of the model (take_off roles column and
// through_column), grouped by section and the vertical distance between the horizontal members they meet
// (横架材の相互間の垂直距離: a column's length; a through column's longest part between two storeys' floor
// levels), with the ratio of the smaller side to that distance and the effective slenderness ratio
// (座屈長さ / 最小二次率半径, the distance taken as the buckling length) against 令第43条第6項 (150 以下).
// docs/323: 令第43条第1項 by 平成12年建設省告示第1349号 as amended (令和7年4月施行), as 国住指第147号 gives it:
// de / l = 0.027 + 22.5·Wd / l² (de the column's smaller side, l the distance, both mm; Wd the storey's burden of
// fixed and live load per unit area, N/m², without snow), Wd from the wall calculation's inputs (each storey's
// weight_kn, cumulative, over its area_m2) — the person's figures; 未入力 without them.

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// Lane lawaudit3 (docs/406 その 41): the live load a column carries is 令第85条第1項の表 （ろ） (大ばり・柱・基礎), not the （は） (地震力)
// the wall quantity's Σwi has. What the rooms of a storey are in that table: one entry a row of it, its rooms' floor area with it.
struct ColumnLiveUse {
  std::string row;      // "（一）住宅の居室など"
  double column = 0;    // （ろ） N/m2
  double m2 = 0;        // the closed rooms of it (壁芯); 0: not known
  std::string rooms;    // their names
};
struct ColumnLive {
  std::vector<ColumnLiveUse> uses;  // empty: no room there, read as a dwelling's （一）
  std::string missing;              // a room whose use is not one of the table's: no Wd
};
// What a room is by its name and use: the row (empty with `unread` false: nothing to count, a 吹抜け).
struct ColumnLiveRead {
  int row = 1;  // 1..6; 7: 廊下・玄関・階段, 8: 屋上広場・バルコニー (each by the building's other rooms); 0: not counted; -1: not in the table
  bool fixedSeats = false;
};
ColumnLiveRead columnLiveRead(const std::string& name, const std::string& use, const std::string& kind);
// Of each storey above ground, from the lowest up.
std::vector<ColumnLive> columnLives(const Document& document);
// （ろ） − `seismicNm2` over a floor of `floorM2` (kN), and how it was made. A part of the floor in no room is taken as the heaviest.
double columnLiveMoreKn(const ColumnLive& live, double seismicNm2, double floorM2, std::string* words = nullptr);

struct ColumnRow {
  int storey = 0;        // docs/323: 1 = the lowest storey (by the …FL levels); 0: not known
  std::string role;      // 柱 / 通し柱
  double widthMm = 0, depthMm = 0;
  double distanceMm = 0;  // 横架材間の垂直距離 (taken as the buckling length)
  int count = 0;
  double slenderness = 0;  // distance / (min side / sqrt 12)
  std::optional<double> wdNm2;       // docs/323: the storey's Wd from the wall calculation
  std::string wdSource;              // lane hfinish: where the Wd given as it is is from (empty: worked out)
  // Lane lawaudit3 (docs/406 その 41): how a Wd worked out from weight_kn was made (the seismic weight, with the floors' live load
  // put to the columns' column of 令第85条), and why there is none (未評価) though the weight is given.
  std::string wdBasis, wdMissing;
  std::optional<double> requiredMm;  // 0.027 l + 22.5 Wd / l (第1項) or the buckling formula (第2項)
  // Lane colsize (docs/406 その 19): which way the 柱の小径 is worked out: "notice" (第1項) or "actual_load" (第2項, the
  // buckling formula of 国住指第147号 with Ae and Fc); with "actual_load" its range: 1 (de/l ≥ 1/8.66), 2, 3 (de/l < 1/28.87).
  std::string route = "notice";
  int bucklingRange = 0;
  std::vector<std::string> ids;  // lane visual1: the members of the row (take_off's part ids), for the screen's colours
};
std::vector<ColumnRow> columnRows(const Document& document);
// Lane drawreview7: the 横架材間の垂直距離 of each storey's columns alone (the storey as ColumnRow::storey). columnRows reads the
// Wd, which may be the wall quantity's own: the wall quantity asks this one.
std::map<int, std::set<double>> columnClearHeights(const Document& document);

// Lane colsize (docs/406 その 19): 平成12年建設省告示第1349号 第一第2項 (柱が負担する荷重の実況に応じた計算), as the
// person chooses it in the wall calculation's inputs ("column_size": {route, ae_m2, ae_source, fc_row | fc_n_mm2 +
// fc_source}). Ae and Fc are the person's: Fc from a row of 告示1452号 they choose, their own value with its source, or
// (neither given) the row their 構造材料 (柱 / 全般 の 樹種・等級) names exactly. Missing: 未入力. Whether the load is
// the 実況 is the person's judgement (said in the notes).
struct ColumnSizeRoute {
  std::string route = "notice";  // notice | actual_load
  std::optional<double> aeM2;
  std::string aeSource;
  std::optional<double> fcNmm2;
  std::string fcSource;  // where the Fc is from, as the tables write it
  std::string fcRow;     // the 告示1452号 row (given or found from the 構造材料), "" for an own value
  bool fcFromMaterials = false;
};
ColumnSizeRoute columnSizeRouteOf(const Document& document);
// The row of 告示1452号 that the 構造材料's 樹種 and 等級 name exactly ("" when none, or more than one).
std::string timberRowFromMaterial(const std::string& material, const std::string& grade);
// structaudit1: the row the 構造材料 give the columns of one role (column | through_column): that role's own entry, else 全般.
// Nothing: neither is there. "": it is there but names no row (the Fc is not known: not another entry's instead).
std::optional<std::string> columnMaterialRow(const Document& document, const std::string& role);
// 国住指第147号's buckling formula (de, mm) with Wd (N/m²), Ae (m²), Fc (N/mm²) and l (mm); range as ColumnRow.
double bucklingDiameterMm(double lMm, double wdNm2, double aeM2, double fcNmm2, int* range = nullptr);
// The table with the way chosen (第2項: the formula, Ae, Fc and their sources in the notes).
draw::Table columnTable(const std::vector<ColumnRow>& rows, const ColumnSizeRoute& route);
inline constexpr char kColumnRouteNotice147Page[] = "国住指第147号（令和6年6月27日、最終改正 国住指第501号 令和7年4月1日）別紙 p.2〜3「参考：座屈の理論式（オイラー式）」";
inline constexpr char kTimberStrengthSource[] = "https://www.mlit.go.jp/notice/noticedata/pdf/201703/00006531.pdf";
// docs/329: 令第43条第5項: in a building of two storeys or more, the corner columns are through columns (or their
// joints are made as strong). Corners: the outer corners of the second storey's columns' plan positions (the
// convex hull's corners; lane review10: not a 下屋's, told apart); re-entrant corners and "columns like them" are left to the person.
struct CornerColumns {
  bool applies = false;     // two storeys or more and columns in the model
  int corners = 0;          // corner positions found
  int through = 0;          // of them with a through column
  int oneStorey = 0;        // outer corners of all the columns with no second storey's column over them (下屋); not in `corners`
};
CornerColumns cornerColumns(const Document& document);
std::string cornerColumnWords(const CornerColumns& corners);  // lane review10: one wording on every sheet
// Lane wallrates (docs/lanes/wallrates.md): 令第43条第2項 (地階を除く階数が 2 を超える建築物の 1 階の柱の小径は 13.5 cm
// 以上; ただし書き: ボルト締等で緊結し大臣の基準の構造計算で確かめた場合) and 第4項 (前三項の柱の小径に基づく所要断面積の
// 1/3 以上を欠き取る場合は補強), e-Gov 325CO0000000338 read 2026-12-17. The storeys: the floor levels not marked a
// basement (FloorLevel::basement "yes"). The notches are not in the model: 第4項 is 未評価 with each row's 1/3 of the
// 所要断面積 (the required 小径 squared), or the person's word (column_size.notch_checked + notch_basis).
struct ColumnArticle43 {
  int storeys = 0;              // 地階を除く階数
  int groundStorey = 1;         // ColumnRow::storey of the first storey above ground
  bool secondApplies = false;   // 第2項: storeys > 2
  // lane wallrates3 (review 4): a storey (its number + FL) with levels at two heights or more (the frame's own 「… 1FL」
  // beside the model's): 第2項 is 要確認 then, not 規定外
  bool levelsOverlap = false;
  std::string overlap;  // 「1FL（+500・+520）」
  int groundRows = 0, under135 = 0;
  std::vector<std::string> under;  // the first storey's rows with a side under 135 mm ("1階 柱 105×105（12 本）")
  bool notchChecked = false;
  std::string notchBasis;
  struct NotchRow {
    int storey = 0, count = 0;
    std::string role, section;
    std::optional<double> requiredMm, areaMm2, thirdMm2;  // the required 小径, its square, a third of it
  };
  std::vector<NotchRow> notchRows;
  int through = 0;  // through columns (counted once, by their ground storey part), where the 胴差・床梁 frame into them
};
ColumnArticle43 columnArticle43(const Document& document);
struct PermitCheck;
// The rows of permit_checks stage 7: 第2項 when it applies, 第4項 when there are columns.
void addPermitColumnArticle43Checks(const Document& document, std::vector<PermitCheck>& out);
// docs/315: the longest vertical distance between horizontal members of the columns standing in [z0, z1)
// (a column's part whose middle is in the range; through columns split at the storeys' floor levels), for
// 第五面 ニ (横架材間の垂直距離). Empty when no column stands there.
std::optional<double> clearDistanceIn(const Document& document, double z0, double z1);
// Lane review10: when the smallest 柱の小径 there and the longest 横架材間 are of different columns, which is which in words
// (第五面 3・4 欄 give the one of each); empty when they are one column's.
std::string columnPairWords(const Document& document, double z0, double z1);
draw::Table columnTable(const std::vector<ColumnRow>& rows);

// docs/311: 構造詳細図（仕様）: what 規則第1条の3 表2 asks the 構造詳細図 of a timber building to show, as the
// person gives it (each one line), with the article it answers; the columns' slenderness from columnRows.
struct StructuralSpecs {
  std::string roofing;     // 屋根ふき材の種別 (令39条)
  std::string frameMethod; // 軸組等の構造方法 (令46条)
  std::string joints;      // 継手又は仕口の構造方法 (令47条)
  std::string wallBase;    // 外壁のうち軸組が腐りやすい構造である部分の下地 (令49条1項)
  std::string decay;       // 地面から1m以内の防腐・防蟻措置 (令49条2項)
  std::string source;
  // docs/397 (A7-2, 令第22条): the outer walls' underfloor ventilation: "vents" (換気孔: their spacing, mm, and each one's
  // area, cm2) or "packing" (基礎パッキン: its effective area per metre, cm2/m); with a guard against rats. Empty / 0: not given.
  // Lane sheetnotes: "airtight" (気密パッキン: a foundation insulated on its stems, no underfloor vents).
  std::string underfloorVent;
  double ventSpacingMm = 0, ventAreaCm2 = 0, packingCm2PerM = 0;
  bool rodentGuard = false;
  // Lane sheetnotes (docs/lanes/sheetnotes.md): one line each, as given. rafterTie 垂木と軒桁の留め付け (令第47条, 接合金物の
  // 一覧), waterHeater 給湯設備の転倒防止 (令第129条の2の3第二号), supplyPipe 給水・給湯管 and drainPipe 排水管・排水桝
  // (令第129条の2の4) for the 仕様表.
  std::string rafterTie, waterHeater, supplyPipe, drainPipe;
  // Lane structdraw (the owner's answer: 床伏図 は割付を描かず仕様の注記だけ): the floor sheathing's nails and their spacing
  // (床下地合板のくぎと間隔, e.g. "N75 @150 外周・@150 その他"), for the 床伏図's note (the 床倍率 is read from it).
  std::string floorNailing;
  // Lane submitset (docs/lanes/submitset.md): for the 仕様表 when the framing plans and the 軸組図 are not attached
  // (審査マニュアル 1-8): 横架材の欠き込み (令第44条), 筋かいの欠き込み (令第45条第4項), 床組・小屋ばり組・小屋組の振れ止め
  // (令第46条第3項), each one line as given.
  std::string beamNotch, braceNotch, floorBracing;
  std::string columnNotch;  // 柱の欠き取り（令第43条第4項）, lane submitset
  // Lane housefix2 (docs/lanes/housefix2.md): how the heads and feet of the columns with no bearing wall are joined (令第47条;
  // outside the N value calculation).
  std::string otherColumnJoint;
  // Lane housefix2: the 小屋裏換気 of a roof space over an insulated ceiling, one line as given (its way and area).
  std::string atticVent;
  // Lane jointdraw1: the anchor bolts, as given. 0 / empty: not given (anchorSpecOf then says the usual example, as one).
  double anchorEmbedMm = 0;        // the sills' M12, into the concrete
  std::string anchorWasher;        // its washer, 「W4.5×40」
  double holdDownDiaMm = 0;        // the hold-downs' bolt: 12, 16, 20, 24
  double holdDownEmbedMm = 0;      // into the concrete
  double holdDownOffsetMm = 0;     // from the column's middle
  bool empty() const {
    return roofing.empty() && frameMethod.empty() && joints.empty() && wallBase.empty() && decay.empty() && source.empty() &&
           underfloorVent.empty() && rafterTie.empty() && waterHeater.empty() && supplyPipe.empty() && drainPipe.empty() &&
           floorNailing.empty() && beamNotch.empty() && braceNotch.empty() && floorBracing.empty() &&
           columnNotch.empty() && otherColumnJoint.empty() && atticVent.empty() && anchorWasher.empty() &&
           !(anchorEmbedMm > 0 || holdDownDiaMm > 0 || holdDownEmbedMm > 0 || holdDownOffsetMm > 0);
  }
};
// docs/397: the underfloor ventilation as one line for the tables ("" when not given).
std::string underfloorVentText(const StructuralSpecs& s);
StructuralSpecs structuralSpecsOf(const Document& document);
// Lane jointdraw1: the anchor bolts as every sheet says and draws them (基礎・土台伏図, 接合金物の一覧, the columns' feet): what is given
// first, else the usual example (Zマーク表示金物's published sizes: draw/HardwareShapes.h), said to be one. A size neither gives is 0.
struct AnchorSpec {
  double sillEmbed = 0, washerThick = 0, washerWide = 0;
  double holdDia = 16, holdEmbed = 0, holdOffset = 0;
  std::string washer;
  std::vector<std::pair<double, double>> otherOffsets;  // lane structfix1: the other columns' widths with a hold-down, their offsets
  bool sillEmbedGiven = false, washerGiven = false, holdDiaGiven = false, holdEmbedGiven = false, holdOffsetGiven = false;
  std::string sillWords() const;  // 「埋込み 250・角座金 W4.5×40（未入力のため標準の例）」
  std::string sillEmbedWords() const, washerWords() const;  // the same, one by one
  std::string holdWords() const;  // 「M16・埋込み 360・柱の芯から 92.5（未入力のため標準の例）」
};
// 「W4.5×40」 as its thickness and width; false: not read so.
bool anchorWasherSize(const std::string& text, double* thick, double* wide);
AnchorSpec anchorSpecOf(const StructuralSpecs& specs, double columnWidth);
// The sill's M12 bolt as one rod, for the model's solid and every drawing (lane jointdraw2): `seat` is the sill's top over the
// foundation's top; `over`: how far its end stands over the sill. The shortest length sold that reaches, else what is needed.
struct AnchorRod { double embed = 0, length = 0, over = 0; bool sold = false; };
// Lane anchorseat1: `sunk`: something lies on the sill there (a joist, the floor's boards), so the washer and the nut go into a hole in
// the sill's top (sillAnchorRecess deep) and the rod ends level with it: its embedment is what is left of the length sold, never less
// than the specification's.
AnchorRod sillAnchorRod(const AnchorSpec& spec, double seat, double dia = 12, bool sunk = false);
double sillAnchorRecess(const AnchorSpec& spec, double dia = 12);
inline constexpr char kAnchorSeat[] = "anchor_seat", kAnchorSunk[] = "sunk";  // on the model's bolt
AnchorSpec anchorSpecOf(const Document& document);  // the first storey's columns with a hold-down (none: all), the width most of them have
inline constexpr char kAnchorExample[] = "標準の例は Zマーク表示金物の公開の仕様（M12 埋込み 250、M16 埋込み 360、引き寄せ金物は柱の面から 40）";
draw::Table structuralSpecTable(const Document& document);

inline constexpr char kColumnArticleSource[] = "https://laws.e-gov.go.jp/law/325CO0000000338";
inline constexpr char kColumnArticleCheckedOn[] = "2026-11-27";
inline constexpr char kColumnNoticeSource[] = "https://www.mlit.go.jp/common/001752270.pdf";
// docs/393 (A1-7): 令和6年国土交通省告示第447号 (the 新旧対照表 as MLIT publishes it): 告示1349号 第一 on p.36, read
// on 2026-12-01 (de/l = 0.027 + 22.5·Wd/l²; the proviso for the direction a wall is fixed to).
inline constexpr char kColumnNotice447Source[] = "https://www.mlit.go.jp/common/001746169.pdf";

}  // namespace sbr::doc
