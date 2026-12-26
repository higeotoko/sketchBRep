#pragma once

// docs/lanes/height2.md (A4-3 の (2)): the road slant of a site on two or more front roads (令132条, 令134条).
// The site is cut in plan into the zones of 令132条 (docs/research/road_slant_two_roads.md,
// height_two_roads_sky_shadow.md §2): which roads count there and at which width. Each zone runs the one-road slant
// (法56条1項1号・2項) of each of its roads; the lowest wins (heightLimitPreview). The cut is by straight lines parallel
// to the roads' boundaries (distances measured square to each road's boundary line), so each piece is a list of
// half-planes the height study clips by.

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/Types.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

class Document;
struct SiteRoad;

inline constexpr const char* kRoadZonesCheckItem = "2以上の前面道路の道路斜線（令132条）";
inline constexpr const char* kRoadZonesLawSource = "https://laws.e-gov.go.jp/law/325CO0000000338";
inline constexpr const char* kRoadZonesLawCheckedOn = "2026-12-02";

struct RoadZoneRoad {
  std::size_t index = 0;  // 0: the first road (SiteBoundary::road), 1..: SiteBoundary::otherRoads[index - 1]
  std::string name;       // 「道路1（南）」
  std::string kind;
  std::array<gp_Pnt, 2> edge;  // the site-side boundary (world)
  gp_Pnt origin;
  gp_Dir inward;  // horizontal, into the site
  double widthMm = 0, parkMm = 0;
  double roadZMm = 0;  // the road's centre as adopted (令135条の2), model Z
  bool roadZGiven = false;
  double setbackMm = 0;  // 法56条2項
  // Signed horizontal distance into the site, square to the boundary's line.
  double station(const gp_Pnt& p) const;
};
// A road that counts in a zone, at the width (and park, 令134条) the zone gives it.
struct RoadZoneUse {
  std::size_t road = 0;
  double widthMm = 0, parkMm = 0;
};
// One side of a line parallel to a road's boundary: `within` keeps station <= atMm, else station >= atMm.
struct RoadZoneHalf {
  std::size_t road = 0;
  double atMm = 0;
  bool within = true;
};
struct RoadZonePiece {
  int article = 1;  // 1: 令132条1項 (令134条2項 when the zoning uses it), 2: 同2項, 3: 同3項
  std::vector<RoadZoneHalf> halves;
  std::vector<RoadZoneUse> uses;
  std::vector<gp_Pnt> plan;  // at the site's height
  double areaMm2 = 0;
};
// The zones merged for the person: pieces with the same article and roads, with the words and a point for the label.
struct RoadZoneArea {
  int article = 1;
  std::string name;  // 「区域A（令132条1項）」
  std::string uses;  // 「道路1 6.0 m・道路2 6.0 m とみなす」
  std::vector<std::vector<gp_Pnt>> plans;
  gp_Pnt label;
  double areaMm2 = 0;
};
struct RoadZoning {
  std::vector<RoadZoneRoad> roads;
  std::vector<RoadZonePiece> pieces;
  std::vector<RoadZoneArea> areas;
  std::vector<std::string> reviews;  // what the text does not settle, or a figure taken by default (要確認)
  bool park134 = false;              // 令134条2項 used
  std::size_t reference = 0;         // the widest road (or the park's road under 令134条2項)
  double slope = 0, applicationMm = 0;
  double siteZ = 0;
  // The lines the zones are cut by (for the drawings): pairs of world points across the site.
  std::vector<std::array<gp_Pnt, 2>> lines;
};
// Whether the site is on two or more roads (SiteBoundary::otherRoads not empty).
bool siteHasTwoRoads(const Document& document);
// The zoning for the study (its road slant's slope, application distance, the first road's datum and setback, the
// per-road figures of HeightLimitStudy::roads). Fails (with what is missing) when the site is on one road, the study
// has no road slant, a road's width is not given or a road is no longer on the outline.
Result<RoadZoning> roadZoning(const Document& document, const HeightLimitStudy& study);
// The road slant of one road at the width a zone gives it: the plane's height at a point and the band it applies in
// (station from -(width + park + setback) to the application distance past that).
double roadZoneLimitZ(const RoadZoning& zoning, const RoadZoneUse& use, const gp_Pnt& p);
std::array<double, 2> roadZoneBand(const RoadZoning& zoning, const RoadZoneUse& use);
// The stage 10 row (kRoadZonesCheckItem): the zones and their roads, the parts over the combined limit (with the road
// slant controlling) from `comparison` when given, what is to be confirmed.
PermitCheck roadZonesPermitCheck(const Document& document, const std::optional<HeightLimitStudy>& study,
                                 const CombinedHeightComparison* comparison);
// The colour of the i-th zone (RoadZoning::areas), the same in the picture of the zones and the 3D view (sRGB 0-255).
std::array<int, 3> roadZoneColor(std::size_t index);
// Lane auditfix1 (審査 A-3; 規則1条の3 表一(い) 配置図「敷地と敷地の接する道の境界部分との高低差」, 表二(二十八) 二面以上の断面図
// 「前面道路の路面の中心の高さ」): a road's surface at its centre, model Z. The height entered with the road; else the height the
// stored study's slant starts at, while the site is not more than 1 m over it (over 1 m, 令135条の2 lifts the start off the
// surface, and which of the two was entered is not known: zMm empty, startZMm kept).
struct RoadSurface {
  std::optional<double> zMm;
  bool fromStudy = false;          // zMm read from the height study, not entered with the road
  std::optional<double> startZMm;  // the height the study's slant starts at
};
RoadSurface roadSurfaceOf(const Document& document, const SiteRoad& road);
// What is missing or does not agree, in one sentence ("" when the height is known and agrees with the study).
std::string roadSurfaceIssue(const Document& document, const SiteRoad& road);

// The zones of the stored study, for the site plan ("" lines when there are none).
std::optional<RoadZoning> savedRoadZoning(const Document& document);

}  // namespace sbr::doc
