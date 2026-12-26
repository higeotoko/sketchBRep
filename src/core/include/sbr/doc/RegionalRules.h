#pragma once

// docs/lanes/rules-fire.md: rules whose places or values change with the city, checked against the region's data
// (assets/regions, Region.h). Read on 2026-12-02 (the record):
//
// A2-4 住宅用防災機器 (stage 3's row): the national places (消防法施行令 第5条の7 第1項第1号 イ 就寝の用に供する居室,
//   ロ that storey (not the 避難階) down to the storey below: the stair's 上端 (総務省令第138号 第7条第1号); 省令 第4条
//   第2号: bedrooms only on the 避難階 → the stair's 上端 from the top storey with a 居室 two or more up) are in the
//   code, and so are where they go (省令 第7条 第2号・第3号: 0.6 m from a wall or beam on a ceiling, 0.15–0.5 m below
//   the ceiling on a wall, 1.5 m from an air outlet). The region adds places (横浜市火災予防条例 第35条の3第1項第6号:
//   台所). Where the region has no data the row says its ordinance is unread (要確認), never a pass. 省令 第4条第1号
//   (3 storeys and up) and 第3号 (5 rooms of 7 m2 on a storey without one) are only flagged.
//   Decided here (the texts give no distance): a stair's 上端 is the stair's plan, 900 mm round it, on its top storey.
//
// A4-4 法52条5項 (the region's own 地盤面 for 法52条3項): the region's ordinance (横浜市建築基準条例 第4条の5) and whether
//   it applies (its zones and its uses: not to a detached house, 第4項第1号). The 地盤面 by the ordinance is not
//   worked out (how its "最も低い位置から 3 m の高さまでの平均" is averaged is not settled by the text): 要確認.

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Document;
struct SlopedCeiling;

inline constexpr const char* kHomeFireAlarmItem = "住宅用防災機器";

// docs/lanes/smallfix4.md (A2-4): the exemption a person gives on a room or a stair (the ordinance's 有効範囲 of a
// sprinkler or an automatic fire alarm system: 横浜市火災予防条例 第35条の5, 東京都 第55条の5の4第2項). Object
// attributes: the equipment's code and the document it was read from. Never a pass: the effective range is read
// from the equipment's drawings, which the model does not hold.
inline constexpr const char* kHomeAlarmExemptionKey = "home_alarm_exemption";
inline constexpr const char* kHomeAlarmExemptionSourceKey = "home_alarm_exemption_source";
// The codes and words a person may choose (the region's own words replace them where its data names the equipment).
const std::vector<std::pair<std::string, std::string>>& homeFireAlarmExemptionCodes();
// The words for a code in this document's region (its ordinance's words where named, else the general ones).
std::string homeFireAlarmExemptionLabel(const Document& document, const std::string& code);
// The ordinance's exemption in words for the row and the screens ("" when the region has no fire ordinance data).
std::string homeFireAlarmExemptionRule(const Document& document);

// One place an alarm is needed and what was found there.
struct HomeFireAlarmPlace {
  std::string what;     // 「2FL 寝室1」「2FL 階段の上端（階段1）」「1FL LDK（台所）」
  std::string basis;    // 令第5条の7第1項第1号イ, 横浜市火災予防条例 第35条の3第1項第6号 ...
  ObjectId target;      // the room or the stair
  int smoke = 0, heat = 0;
  std::string state;    // 参考値内 / 要確認 / 免除（入力）
  std::string note;
  std::string exemption;  // docs/lanes/smallfix4.md: the equipment code given on the room or stair ("" none)
};
struct HomeFireAlarms {
  std::vector<HomeFireAlarmPlace> places;
  std::vector<std::string> notes;     // what was not looked at, the 避難階 taken, the region
  std::vector<ObjectId> misplaced;    // alarms whose position is to be looked at
  // docs/lanes/smallrules.md: alarms in a room with no ceiling (read against the roof's underside): never a pass.
  std::vector<ObjectId> underRoof;
  int smoke = 0, heat = 0;
};
HomeFireAlarms homeFireAlarms(const Document& document);
PermitCheck homeFireAlarmCheck(const Document& document);

// docs/lanes/gfix.md (例題G 1): the rooms' ceilings (closed rooms with a 天井高さ: the storey's FL + the floor's offset
// + 天井高さ), and the ceiling over a point (the room on the point's storey whose plan holds it; none: nullopt). The
// plan leaves out a device above its room's ceiling (in the space over it); stage 3 asks about a detector there.
struct RoomCeiling {
  std::vector<gp_Pnt> outline;
  double floorZ = 0, nextFloorZ = 0, ceilingZ = 0;
  std::shared_ptr<const SlopedCeiling> sloped;  // lane houses6a: a 勾配天井 (ceilingZ is its mean)
  double ceilingAt(double x, double y) const;   // its underside there (ceilingZ of a flat one)
};
std::vector<RoomCeiling> roomCeilings(const Document& document);
std::optional<double> ceilingOver(const std::vector<RoomCeiling>& ceilings, const gp_Pnt& at);
// Lane houses5: whether it hangs in a room whose storey ends under a plan cut at cutZ: that storey's plan draws it, not this one.
bool deviceOfStoreyBelow(const std::vector<RoomCeiling>& ceilings, const gp_Pnt& at, double cutZ);
// Lane houses6a: the height that tells a device's storey: its own, but just under the next floor level for one that hangs
// under a room's 勾配天井 higher than that level (a detector over a one-storey kitchen was on the upper floor's plan, over
// the roof, and on none of the kitchen's).
double deviceStoreyZ(const std::vector<RoomCeiling>& ceilings, const gp_Pnt& at);

// A4-4: the words on the region's 法52条5項 ordinance for the basement's row and dialog; attention when it applies.
struct BasementOrdinance {
  std::string text;
  bool applies = false;
  bool attention = false;
};
BasementOrdinance basementOrdinance(const Document& document);

}  // namespace sbr::doc
