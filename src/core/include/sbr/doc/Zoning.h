#pragma once
// Lane sitedraw (docs/lanes/sitedraw.md, 例題H の抜け 1・2): the zoning rows of the 計画概要 (as 熊本県 作成例 0-1 has
// them) and the 外壁の後退距離 of 建築基準法 第54条, read on e-Gov on 2026-12-06 (法：令和8年11月24日施行の版、令：令和8年11月1日
// 施行の版):
// - 法第54条第1項: 第一種低層住居専用地域・第二種低層住居専用地域・田園住居地域内で、都市計画に外壁の後退距離の限度が定められた
//   時、建築物の外壁又はこれに代わる柱の面から敷地境界線までの距離は、政令で定める場合を除き、その限度以上。第2項: 限度は 1.5 m 又は
//   1 m。
// - 令第135条の22: 限度に満たない距離にある建築物又はその部分が、一 外壁又はこれに代わる柱の中心線の長さの合計が 3 m 以下、二 物置
//   その他これに類する用途で軒の高さ 2.3 m 以下かつ床面積の合計 5 ㎡ 以内、のいずれかなら除く。
// - 規則第1条の3 表二（二十六）配置図：都市計画において定められた外壁の後退距離の限度の線、建築物の外壁又はこれに代わる柱の面の位置、
//   令135条の22 の部分の用途・高さ・床面積、外壁又はこれに代わる柱の中心線及びその長さ。
// The limit is the person's (計画概要の項目「外壁の後退距離の限度（法第54条）」: 1.0 / 1.5 / none): never guessed from the
// zone. A comparison of the model's walls with the limit, never a pass.
#include <array>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Document;

// The zones of 法第54条・第55条 (第一種・第二種低層住居専用地域、田園住居地域).
bool lowRiseResidentialZone(const std::string& zone);

struct WallSetbackPart {
  ObjectId id;
  std::string name, kind;          // kind: wall / column / baywindow / balcony / porch
  double distanceMm = 0.0;         // from its outer face (plan) to the nearest boundary line
  std::array<gp_Pnt, 2> nearest{};  // the part's point and the boundary's point (world, z of the boundary)
  // Lane district: the boundary line it falls shortest of its limit (a limit per side: road or neighbour), the distance
  // to it and that limit. With one limit on every side these are the nearest line's (againstMm == distanceMm).
  double againstMm = 0.0, limitMm = 0.0;
  bool road = false;
  std::array<gp_Pnt, 2> against{};
  // Lane district2: the nearest road line and the nearest other line (-1: none), with their points (the part's, the
  // line's): the site plan's 外壁又は柱の面の位置 on each side (細則 別表第1 (65)).
  double roadMm = -1.0, neighborMm = -1.0;
  std::array<gp_Pnt, 2> roadAt{}, neighborAt{};
};
struct WallSetbackResult {
  // 対象外 / 未評価 / 未入力 / 参考値内 / 要確認 / 規定外
  std::string state;
  bool applies = false;     // the zone is one of 法54条's and a limit is given
  double limitMm = 0.0;
  std::string zoneName, limitText;  // 「第一種低層住居専用地域」、「1.0 m（計画概要の項目）」
  std::optional<WallSetbackPart> closest;  // the walls' and columns' nearest
  std::vector<WallSetbackPart> under;      // parts nearer than the limit (walls, columns, bay windows, balconies, porches)
  std::vector<WallSetbackPart> hiddenUnder;  // lane lawsafe1: hidden walls nearer than the limit: not in `under`, but said
  double underLengthMm = 0.0;  // 令135条の22 第一号: the walls' centre lines nearer than the limit, in plan, all storeys
  std::string summary;         // one line
  std::vector<std::string> lines;
  // The boundary lines measured from (a 法42条2項 road narrower than 4 m: its setback line), and the limit's line inside
  // the site (closed, world plan points at the boundary's z): drawn on the site plan.
  std::vector<std::array<gp_Pnt, 2>> boundaryLines;
  std::vector<gp_Pnt> limitLine;
  // Lane blankwalk4: in two 用途地域 each part has its own limit: the line in pieces (open), with the limit of each; else empty.
  std::vector<std::pair<std::vector<gp_Pnt>, double>> limitPieces;
  // Lane district2: of the walls and columns, the nearest a road line and the nearest another line (roadMm / neighborMm).
  std::optional<WallSetbackPart> closestRoad, closestNeighbor;
};
WallSetbackResult wallSetbackCheck(const Document& document);
// Lane district: the measuring of wallSetbackCheck with a limit for the road's sides and one for the other sides (地区計画の
// 壁面の位置): closest, under (parts whose face is nearer a line than that line's limit, the worst first), underLengthMm
// (令135条の22 第一号 / 条例の除外の 3 m の形), boundaryLines and limitLine. `highFences`: 門・塀 over 2 m high (the site's
// fences, kind "fence", no id) are measured too. state "" when measured, else 未評価 with the summary saying why.
WallSetbackResult measureWallPosition(const Document& document, double roadLimitMm, double neighborLimitMm,
                                      bool highFences);
// Stage 10's row 「外壁の後退距離（法54条）」.
PermitCheck wallSetbackPermitCheck(const Document& document);
// The site's boundary lines as the distances are measured from: a 法42条2項 road narrower than 4 m by its setback line
// (2 m from the road's centre line, docs/304); world points at the boundary's z, in the outline's order.
std::vector<std::array<gp_Pnt, 2>> measuredBoundaryLines(const Document& document);
// MCP wall_setback (read): the result as JSON.
std::string wallSetbackJson(const Document& document);

// The 計画概要's rows (項目・内容・根拠) for the zoning as 熊本 0-1 lists them: 用途地域、指定建蔽率・容積率、高さの限度、
// 高度地区、日影規制、外壁の後退距離、風致地区、法の高さ（最高の高さ・最高の軒の高さ）and the 設備概要 given. The site's
// coverage and floor area ratio (%, as the sheet works them out; none when unknown) are compared with the 指定 values
// (参考: 緩和は見ていない).
std::vector<std::vector<std::string>> zoningOutlineRows(const Document& document, std::optional<double> coveragePercent,
                                                         std::optional<double> floorAreaRatioPercent);

// Lane persona4 (ペルソナ再点検 G-08 の残り): 建築基準法 第52条第2項 (e-Gov 法令検索、令和8年法律第23号の改正 2026-11-24 施行の版、
// 2026-12-20 に本文を取得): a 前面道路 (the widest when two or more) under 12 m limits the 容積率 to its width in metres times
// 第一号 4/10 (第一種・第二種低層住居専用地域・田園住居地域), 第二号 4/10 (第一種・第二種中高層住居専用地域・第一種・第二種住居地域・
// 準住居地域; 特定行政庁が指定する区域は 6/10), 第三号 6/10 (その他; 指定する区域は 4/10 又は 8/10). A road of 法第42条第2項
// narrower than 4 m is counted 4 m (its line 2 m from the centre is the road's boundary, 同項). The 特定行政庁's designated
// areas and the 高層住居誘導地区 are not known to the app: said, not assumed.
struct RoadFloorAreaRatio {
  bool known = false;    // the 用途地域 and the roads' widths given
  bool applies = false;  // known and the 前面道路 under 12 m
  double widthM = 0, coefficient = 0, percent = 0;
  int item = 0;          // 第2項の号 (1, 2, 3)
  std::string zone;      // the 用途地域's code it was read by
  std::string note;      // the reading, the source, what is not looked at; why not known
  // Lane codereview3: a wider road touches the site by less than 2 m. The paragraph does not say whether it is a 前面道路 (the 第三面's
  // note counts 2 m or more only): the smaller limit is given, and the other reading's with 要確認.
  std::string otherReading;                // empty: there is one reading
  bool straddleOpen = false;               // lane wronganswer1: in two 用途地域, and not all of it given (note)
  bool lengthOpen = false;                 // lane lawsafe1: the widest road's 接する長さ not given beside another road: the answer may turn on it
  std::optional<double> otherPercent;      // its limit (none: 12 m or more, the paragraph is not applied)
};
RoadFloorAreaRatio roadFloorAreaRatio(const Document& document);

// Lane wronganswer1 (docs/406 その 46, B): a site in two 用途地域 (計画概要 「用途地域のまたがり」): 法第53条第2項 and 法第52条第7項 take
// each zone's limit by its part of the site. Zone 0 is the 用途地域 and the 指定 given as ever, zone 1 the other one with its area.
struct StraddledZones {
  bool two = false;     // said to be in two
  bool asked = false;   // one or two: it was answered
  std::string open;     // two, and what is not given yet; "" when the limits are worked out
  std::array<std::string, 2> zone;
  std::array<double, 2> areaM2{}, coverage{}, designatedFar{};  // the 指定, %
  std::array<double, 2> far{};                                  // the smaller of the 指定 and 法第52条第2項's for that zone
  double coveragePercent = 0, farPercent = 0;                   // the sums by the areas, cut (never over the law's)
  std::string coverageText, farText;                            // how they come
};
StraddledZones straddledZones(const Document& document);
// Lane twozones1 (docs/lanes/twozones1.md): where the line between the two 用途地域 runs, for what the law asks by the part of the
// building in each (法第56条第5項・別表第三 備考一・法第55条第1項). Given in the 計画概要: a distance from one of the site's edges, or two
// points; and which zone is on the near side.
struct ZoneBorder {
  bool two = false;     // the site is said to be in two
  std::string open;     // two, and what is not given yet (or why the line cannot be used); "" when `side` can be used
  std::string doubt;    // the line can be used, but the areas it cuts are not the ones given
  std::string text;     // the line in words
  std::array<double, 3> at{}, toward{};  // a point of the line; the unit vector into the other zone's part (zone 1)
  std::vector<std::array<gp_Pnt, 2>> lines;  // where it crosses the site (world, the boundary's z)
  std::array<double, 2> areaM2{};
  double side(const gp_Pnt& p) const { return (p.X() - at[0]) * toward[0] + (p.Y() - at[1]) * toward[1]; }  // over 0: zone 1
};
ZoneBorder zoneBorder(const Document& document);
// Lane blankwalk4: where the 高度地区's own border runs (規則第1条の3 表二), from the 計画概要's answer, or, when the two 用途地域 have
// different ones, the line between them. state "" : not known (the words say what to give), "none": the site is all in one,
// "zone": the line between the two 用途地域.
struct HeightDistrictBorder { std::string state, words; };
HeightDistrictBorder heightDistrictBorder(const Document& document);
// The other zone's 高度地区 (計画概要; 「同じ」 is the site's): "none" or its code; "" not given.
std::string otherHeightDistrict(const Document& document);
// In two 用途地域, what the heights by part still lack; "" in one, or when all is given.
std::string heightZonesOpen(const Document& document);
std::string useZoneName(const std::string& zone);  // 「第一種低層住居専用地域」
// The 防火地域 the building is looked at by: the stricter one when the site is in two (法第65条第1項・第2項、法第24条).
std::string strictFireZone(const Document& document);
// The rows said only when the site is in two: 防火地域 (法第65条・第24条), 用途の制限 (法第48条・第91条).
std::vector<PermitCheck> twoZoneChecks(const Document& document);
// The highest visible (hidden: not visible) wall, roof and the like in zone `part`'s side of the line, world Z (Schedules.cpp); none there:
// nothing. Its failure: the parts cannot be cut.
Result<std::optional<double>> highestInZone(const Document& document, const ZoneBorder& border, int part, bool hidden);

// The 容積率 the plan's is compared with before the road's: the 指定 (計画概要, else the 日影規制's conditions), or the sum of two zones'. 0: none.
double designatedFarPercent(const Document& document);
// What a row within its limit says when nobody said whether the site is in one zone; "" when it was.
std::string oneZoneWords(const Document& document);
// Lane houses3 (家 C-4): the 建蔽率 the plan's is compared with: the 緩和などの後の限度 of the 申請書 when given (relieved), else the
// designated one. percent 0: neither given.
struct CoverageLimit {
  double percent = 0;
  bool relieved = false;
  std::string open;      // lane wronganswer1: in two 用途地域, and not worked out yet: no 「以内」 and no 「超える」
  std::string straddle;  // how it comes by the areas of two zones (法第53条第2項)
};
CoverageLimit coverageLimit(const Document& document);
// The plan's 建蔽率 over that limit, in words with what to do; empty when within it or not known.
std::string coverageExceeded(const Document& document);
// Lane ruleedge1: the same row when the comparison cannot be made (the limit, the site's or the building's area missing), and (docs/406
// その 46, E) when it was made and is within; nothing when it is over (coverageExceeded) or there is no site.
std::optional<PermitCheck> coverageOpen(const Document& document);
// 法第55条第1項 (10 m / 12 m in the low-rise zones): over it, within it, or not told whether; nothing when it does not apply.
std::optional<PermitCheck> lowRiseHeightCheck(const Document& document);
// A limit of the ratios in %, to 2 decimals without trailing zeros (218.8, 160): 法第52条第2項 has no rounding (lane lawaudit1).
std::string ratioLimitText(double percent);

// The 設備概要 given (給水・給湯・排水・ガス) as one line for the 計画概要's notes (a row would widen the table past
// the sheet); empty when none is given.
std::string supplyOutlineText(const Document& document);

}  // namespace sbr::doc
