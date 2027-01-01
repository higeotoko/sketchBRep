#pragma once

// docs/lanes/height2.md (A4-3 の (1)): whether the building is under the 日影規制 (法56条の2・別表第四) at all.
// The region's ordinance (assets/regions: "shadow_regulation", a municipality's "shadow_regulation_exceptions") gives
// the 対象区域 and its 号・測定面 by zone x 容積率 x 高度地区; the law gives the buildings (別表第四(ろ): 軒の高さ 7 m 超
// 又は地階を除く階数 3 以上 / 高さ 10 m 超) and the hours ((に)), kept here. The building's 軒の高さ (令2条1項7号),
// 高さ and 階数 are measured from the model. The result is 対象外, 対象 (its 等時間日影図 is not made yet: 未評価) or 要確認
// with what is missing; never a pass of the shadow itself.

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Object.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {

class Document;
class Modeler;
struct Region;

// Lane decided1: a region's own input in the words of the screen: what is asked, and the answers (value, words). An input with none
// here is asked by its name alone.
struct ShadowInputWords {
  std::string ask;
  std::vector<std::pair<std::string, std::string>> answers;
};
ShadowInputWords shadowInputWords(const std::string& key);

inline constexpr const char* kShadowCheckItem = "日影規制（法56条の2）";
inline constexpr const char* kShadowLawSource = "https://laws.e-gov.go.jp/law/325AC0000000201";
inline constexpr const char* kShadowLawCheckedOn = "2026-12-02";

// The person's answers the table needs besides the zone and the height district (高さ制限の条件), kept on the site
// boundary ("shadow_conditions"): the 容積率 of the city plan (%), whether the site is in an area the ordinance takes
// out of the 対象区域 ("" not answered: taken as not, said), per exception of the region (its article) whether the site
// is in its area ("yes"/"no"/""), the region's own inputs (川崎市: tokyu_toyoko_side), and the source.
struct ShadowConditions {
  int farPercent = 0;  // 0: not given
  std::string excluded;
  std::map<std::string, std::string> areas;
  std::map<std::string, std::string> inputs;
  std::string source;
  bool operator==(const ShadowConditions& o) const {
    return farPercent == o.farPercent && excluded == o.excluded && areas == o.areas && inputs == o.inputs && source == o.source;
  }
};
ShadowConditions shadowConditions(const Document& document);
// One undo step. An answer is "", "yes" or "no"; an area must be one of the site region's exceptions (its article).
Status setShadowConditions(Modeler& modeler, const ShadowConditions& conditions);

// The heights the 別表第四(ろ) buildings are told by, from the model: from the 地盤面 (the ground level study's when
// worked out, else the level named GL), the 軒の高さ (the highest wall top where a roof bears on it, or an eave beam's
// top), the 高さ (the highest wall / roof / slab / balcony / canopy) and the storeys above the ground (levels named
// …FL, not R…, not marked 地階).
struct ShadowMeasure {
  bool known = false;
  double groundZ = 0;
  std::string groundName;
  std::optional<double> eaveMm, heightMm;  // above the ground
  // lawsafe1: what may make them larger; a 対象外 is not said over it (shadowRegulationCheck).
  bool groundUnknown = false;          // no 地盤面 and no GL: measured from z = 0
  std::optional<double> groundLowZ;    // the 地盤面 not settled: as low as this
  std::optional<double> eaveHighMm;    // where the highest roof bears, a 片流れ on its high side
  std::optional<double> hiddenTopMm;   // hidden walls, roofs, slabs higher than what was measured
  bool noRoof = false;                 // walls with no roof nor slab over them
  // The 高さ at the most by these (from the lowest ground, the hidden parts with it): what a limit is held against.
  std::optional<double> mostHeightMm() const {
    if (!heightMm) return std::nullopt;
    const double top = hiddenTopMm && *hiddenTopMm > *heightMm ? *hiddenTopMm : *heightMm;
    return top + (groundLowZ ? groundZ - *groundLowZ : 0.0);
  }
  int storeys = 0;
  ObjectId eavePart, heightPart;
  std::optional<double> highWallMm;  // lane houses3: the high side's wall top of a 片流れ, well over the 軒桁 (highWallTopZ)
  std::vector<std::string> notes;
};
ShadowMeasure shadowMeasure(const Document& document);
// Lane nobori6 (令2条1項7号「小屋組又はこれに代わる横架材を支持する壁、敷桁又は柱の上端」): the top of the highest eave beam
// (敷桁・軒桁, role eave_beam) of the visible frame, the one 軒の高さ of the rows, the sections and the elevations. None: no
// frame with one (the walls' tops where a roof bears on them are taken then). A 登り梁 roof raised over the 桁 is not it.
std::optional<double> eaveBeamTopZ(const Document& document, ObjectId* part = nullptr);
// Lane houses3 (家 A-4): the highest level wall top (900 mm or more of it: a high side's, not a 妻's peak) under a roof that is
// more than 300 mm over `eaveZ`: the high side of a 片流れ, whose frame has only a 母屋 there and no 軒桁. Whether the 軒の高さ is
// measured there is not in 令2条1項7号's words: told beside the 軒桁's, never put in its place.
std::optional<double> highWallTopZ(const Document& document, double eaveZ, ObjectId* part = nullptr);

// An exception of the region the site may be in (東京都 別表第三〜第五: 丁目の各地内の区域), with the person's answer.
struct ShadowCandidate {
  std::string kind, article, area, answer;
  int item = 0;
  double planeM = 0;
};
struct ShadowRegulationResult {
  std::string result;  // 対象外 / 対象 / 要確認
  std::string state;   // the stage 10 row's state: 対象外 / 対象（日影図は未評価） / 要確認
  std::string summary;  // one line, the reason with its numbers
  std::string regionName, ordinance;  // the ordinance as cited (empty: no data)
  std::string zone, zoneName;
  bool inArea = false, inAreaKnown = false;  // the site in an 対象区域
  std::string rowText;   // the ordinance's row that matched
  std::string building;  // 別表第四(ろ): "i" (軒の高さ 7 m 超 又は 3 階以上) / "ro" (高さ 10 m 超) / "" unknown
  int item = 0;          // 別表第四(に)の号
  double planeM = 0;     // 測定面 (m above the 平均地盤面)
  std::string hours;     // 「敷地境界線から 5 m 超 10 m 以内 3 時間、10 m 超 2 時間」
  ShadowMeasure measure;
  std::vector<ShadowCandidate> candidates;
  std::vector<std::string> missing;  // in words: what to give
  std::string fix;  // where to give it: "height_conditions" (高さ制限の条件), "shadow_conditions" (日影規制の条件), "levels", ""
  std::vector<std::string> lines;   // the details, one per line
  std::vector<ObjectId> targets;    // the parts that decide (the eave's wall, the highest part)
};
ShadowRegulationResult shadowRegulationCheck(const Document& document);
// Lane twozones1: of one of the two 用途地域 a site may be in (0: the site's own, 1: 計画概要 「もう一つの用途地域」), alone.
ShadowRegulationResult shadowRegulationCheckIn(const Document& document, int part);
// The stage 10 row (kShadowCheckItem).
PermitCheck shadowRegulationPermitCheck(const Document& document);
// The hours of 別表第四(に) for a zone (its 項) and a 号, in words ("" when none).
std::string shadowHoursText(const std::string& zone, int item, bool hokkaido = false);

}  // namespace sbr::doc
