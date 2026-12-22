#pragma once

// A4-4 (docs/lanes/basement.md): basements (地階) and the basement dwelling's share left out of the floor area for
// the ratio (容積率), as read on e-Gov (法令 API) on 2026-12-02:
//  - 建築基準法施行令 第1条第2号: 地階 = a storey whose floor is under the ground (地盤面), the height from its floor up
//    to the ground 1/3 or more of its ceiling height.
//  - 建築基準法 第52条第3項: the part of a basement whose ceiling is 1 m or less above the ground used as 住宅 or
//    老人ホーム、福祉ホームその他これらに類するもの (老人ホーム等), less the parts of 第6項各号, is not counted, up to
//    1/3 of the floor area of the building's parts used as 住宅 and 老人ホーム等. 第4項: that ground is the average
//    height where the building meets the ground, within each 3 m where it differs by more than 3 m.
//  - 施行令 第2条第2項 (the same words) for the building area's ground.
// The ground: the designer's parts (SiteGround::zones, A4-1) where the ground level table works them out with the
// datum's model height; else (lane tablefix 6) the one 地盤面 that table calculated, with that height; else the level
// named GL (docs/166).

#include "sbr/doc/Document.h"
#include "sbr/Types.h"

#include <optional>
#include <string>
#include <vector>

namespace sbr::doc {

class Modeler;
struct RoomRow;

inline constexpr const char* kBasementLaw =
    "建築基準法施行令 第1条第2号・建築基準法 第52条第3項・第4項（e-Gov 法令検索 で 2026-12-02 に確認）";

// One ground a storey can be judged against: the level GL, or a designer's part of the ground.
struct BasementGround {
  std::string name;  // "GL" or the part's name
  double z = 0.0;    // model height
};

struct BasementGrounds {
  std::vector<BasementGround> grounds;  // empty: not known
  bool zoned = false;                   // the parts of the ground (A4-1)
  bool calculated = false;              // the one 地盤面 of the 地盤面算出表 (lane tablefix 6)
  std::string source;                   // what they are, in Japanese
  std::string problem;                  // why the parts are not used, when they are given but not usable
};
BasementGrounds basementGrounds(const Document& document);

// The numbers of one storey against one ground.
struct BasementAgainst {
  std::string ground;
  double groundZ = 0.0;
  double depth = 0.0;         // from the floor up to the ground (negative: the floor above the ground)
  double ceilingAbove = 0.0;  // the ceiling over the ground (法52条3項: 1 m or less)
  bool basement = false;      // 令1条2号
  bool lowCeiling = false;    // 法52条3項
  std::optional<double> topAbove;  // the top (the next level) over the ground (令2条1項2号: 1 m or less)
};

struct BasementJudgement {
  // 地階 / 地階でない / 未評価 / 要確認 (a word from the designer or the parts that does not hold).
  std::string state = "未評価";
  bool basement = false;    // 令1条2号, as taken
  bool lowCeiling = false;  // the storey's ceiling 1 m or less over the ground (法52条3項)
  bool lowTop = false;      // its top 1 m or less over the ground (令2条1項2号: not in the building area)
  std::optional<BasementAgainst> used;   // the ground taken (the lowest where there is a choice)
  std::vector<BasementAgainst> against;  // every ground looked at
  std::string designation, zone;         // the level's word (FloorLevel::basement / groundZone)
  std::vector<std::string> reasons;      // why 要確認 / 未評価
  bool attention() const { return state == "要確認"; }
};
// `ceiling`: the storey's ceiling height (0: not known); `top`: the next level up, when there is one.
BasementJudgement judgeBasement(const BasementGrounds& grounds, const FloorLevel& level, double ceiling,
                                std::optional<double> top);
// The words on a storey's numbers: "B1FL：天井高 2400、地盤面（GL）まで 1800（1/3 = 800 以上 → 地階）、…".
std::string basementNumbers(const std::string& level, double ceiling, const BasementJudgement& j);

// 法52条3項's 住宅 / 老人ホーム等 by a use's name: 住宅, 老人ホーム等, 類する (a use the words 「その他これらに類する
// もの」 may take in: 要確認, taken as not), 以外, or "" (no name).
std::string dwellingUseKind(const std::string& use);

// The floor area of the parts used as 住宅 and 老人ホーム等, for 法52条3項's limit (1/3 of it).
struct DwellingShare {
  std::string state = "未評価";  // 算出 / 未評価 (no main use and no room's use)
  std::string mainUse, mainKind;
  double area = 0.0;   // mm2
  double limit = 0.0;  // mm2, area / 3
  std::vector<std::string> notes;
  std::vector<std::string> similar;  // uses taken as not 住宅等 that the words may take in
};
DwellingShare dwellingShare(const Document& document, const std::vector<RoomRow>& rooms, double legalTotal);

// Stage 3's row 「地階（令1条2号・法52条3項）」 when a storey's floor is under a ground, a level has the designer's
// word or a room is marked 地階の住宅等: per storey the numbers, the limit, and 要確認 where a word or a part does not
// hold, or where a dwelling's room in a basement with its ceiling 1 m or less over the ground is not marked (its
// rooms the targets). Nothing otherwise.
struct PermitCheck;
void addPermitBasementCheck(const Document& document, std::vector<PermitCheck>& out);
inline constexpr const char* kBasementCheckItem = "地階（令1条2号・法52条3項）";
// The dwelling's rooms in basements whose ceiling is 1 m or less over the ground, not marked 地階の住宅等.
std::vector<ObjectId> unmarkedBasementDwellings(const Document& document);

// The designer's word on a level (FloorLevel::basement "" / yes / no, groundZone a part's name or ""): one undo step.
Status setLevelBasement(Modeler& modeler, const std::string& level, const std::string& basement, const std::string& groundZone);

}  // namespace sbr::doc
