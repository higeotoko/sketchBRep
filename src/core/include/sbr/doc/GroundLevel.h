#pragma once

// docs/288: 地盤面 (Building Standards Act Enforcement Order art. 2 (2), read on e-Gov 2026-11-26, again on
// 2026-12-01 for A4-1): the horizontal plane at the average height where the building meets the surrounding
// ground; where that height differs by more than 3 m, the average within each 3 m. Worked out from the measured
// contact perimeter (set_site_ground), each edge's height taken as a straight line between its points.
// A4-1 (docs/lanes/ground-zones.md): the parts within 3 m are the designer's: spans of the contact perimeter
// (SiteGround::zones), each part's level the average along its own spans.

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

#include <optional>
#include <string>
#include <vector>

namespace sbr::doc {

inline constexpr const char* kGroundLevelLaw = "建築基準法施行令 第2条第2項（e-Gov で 2026-12-01 に確認）";

// One straight piece of a part's spans: from and to as point labels (P3, P2+3000), the horizontal length and the
// heights at its ends (from the datum, each edge a straight line between its measured points).
struct GroundZoneSegment {
  std::string from, to;
  double lengthMm = 0.0, startMm = 0.0, endMm = 0.0;
};

struct GroundZoneResult {
  std::string name;
  std::string state;               // 算出 / 区分の高低差が 3 m を超える
  std::vector<std::string> spans;  // "P4+3000–P2+3000"
  std::vector<GroundZoneSegment> segments;
  double lengthMm = 0.0, weightedSumMm2 = 0.0, lowMm = 0.0, highMm = 0.0;
  std::optional<double> levelZ;  // in the model's heights, when the datum's Z is given and the part is 算出
  double levelMm() const { return weightedSumMm2 / lengthMm; }
  double rangeMm() const { return highMm - lowMm; }
};

struct GroundLevelStudy {
  // 未入力: no contact perimeter; 要確認: the perimeter, its points or the building's placement do not hold;
  // 算出: one ground level (height difference 3 m or less); 区分が必要: more than 3 m and no parts given.
  // A4-1, more than 3 m with the designer's parts: 区分ごとに算出 (every part within 3 m), 区分の高低差が 3 m を
  // 超える (one part or more is not), 区分を確認 (the parts no longer fit the perimeter: 'problem').
  std::string state = "未入力";
  std::string problem;
  std::optional<SiteGroundReport> report;
  std::string datum, source;
  double lowMm = 0.0, highMm = 0.0;  // lowest and highest point, from the datum
  double levelMm = 0.0;              // the average (the 地盤面 when state is 算出; a reference otherwise)
  // docs/293: in the model's heights, when the datum's Z is given; and the level named GL, when there is one.
  std::optional<double> levelZ;
  std::optional<double> glZ;
  std::vector<GroundZoneResult> zones;  // A4-1: each part, when the state is 区分ごとに算出 or 区分の高低差が…
  bool zonesUnused = false;             // parts given, but the whole is within 3 m: one level, the parts not used
  double rangeMm() const { return highMm - lowMm; }
  bool zoned() const { return !zones.empty(); }
};

GroundLevelStudy groundLevelStudy(const Document& document);

// 地盤面算出表: per edge the horizontal length, the heights at its ends, their average and length x average; the
// total, the result and the basis in the notes. With parts, each part's pieces and total follow, and its level.
draw::Table groundLevelTable(const GroundLevelStudy& study);

// A4-1: a point of the contact perimeter from the designer's words: "P3" (a measured point), "P2+3000" (3000 mm
// from P2 towards the next point) or "(X, Y)" / "X, Y" (world mm, within 1 mm of the perimeter). 'vertices' in
// the measured points' order.
Result<std::array<double, 2>> groundZonePoint(const std::vector<gp_Pnt>& vertices, const std::string& text);
// The label of a point on the perimeter ("P3", "P2+3000"); empty when it is not on it.
std::string groundZonePointLabel(const std::vector<gp_Pnt>& vertices, double x, double y);
// The parts against the perimeter: each part's pieces and level. Fails unless the parts' names are given and
// differ, there are two or more, each end lies on the perimeter, and together they cover it once.
Result<std::vector<GroundZoneResult>> groundZones(const SiteGroundReport& report, const std::vector<SiteGroundZone>& zones);
// The dialog's words, one part a line: "南: P4+3000 > P2+3000; P1 > P2". Blank lines are skipped.
Result<std::vector<SiteGroundZone>> parseGroundZones(const std::vector<gp_Pnt>& vertices, const std::string& text);
std::string groundZonesText(const std::vector<gp_Pnt>& vertices, const std::vector<SiteGroundZone>& zones);

}  // namespace sbr::doc
