#pragma once
// Lane auditfix2 (docs/lanes/auditfix2.md, 審査の目 A-2): what each mechanical ventilation unit must move, one figure for the
// 換気経路の表, the 必要換気量の計算, the 採光・換気計算表, the 換気能力の計算書 and the checks.
//
// 建築基準法施行令 第20条の8 第1項第一号イ(1)(2) and 第20条の7 第1項第一号 (e-Gov 325CO0000000338_20261124_508CO0000000355,
// read 2026-12-24): a unit's effective airflow is at least Vr = n·A·h, and a unit of two 居室 or more at least the sum of
// theirs; for that whole 節 a 居室 includes 「常時開放された開口部を通じてこれと相互に通気が確保される廊下その他の建築物の部分」.
// So the rooms on a 居室's way to its exhaust are in the sum of the unit that serves the 居室.
#include <string>
#include <vector>

#include "sbr/doc/Document.h"

namespace sbr::doc {

struct VentilationUnitNeed {
  std::string name;                      // the unit's name (the rooms' fan_unit); empty: a 居室 with a fan of its own
  std::vector<ObjectId> rooms, others;   // its 居室; the rooms counted with them (on their way to the exhaust, or put in)
  std::vector<std::string> roomNames, otherNames;  // the others with their mark: 「廊下（経路）」
  double airflow = 0.0;                  // m3/h; 0: not given, below 0: its rooms were given different ones
  double required = 0.0;                 // Σ Vr of `rooms` and `others` (m3/h)
  double volume = 0.0;                   // Σ A·h of the same (m3)
  std::string problem;                   // why the sum cannot be worked out; empty when it can
  // Rooms on the ways of 居室 of several units: compared with those units together, not put on one of them.
  std::vector<std::string> sharedNames, sharedWith;
  // Lane review10: of `rooms`, those whose way on the plan does not get to a 24-hour exhaust (VentilationPathRow::reaches): the
  // unit's airflow does not air them as drawn, whatever its figure. Empty when no 換気扇 is on the plans (nothing to go by).
  std::vector<ObjectId> cutOff;
  std::vector<std::string> cutOffNames;
  std::string cutOffWords() const;  // 「DK・洋室は、平面図の経路が排気まで届いていない」; empty: none
  double groupAirflow = 0.0, groupRequired = 0.0;  // the units' together, the shared rooms in the need (0: not to compare)

  // Lane codereview2: rooms shared with a unit whose airflow or need is not known: not compared yet, so not 「必要量以上」.
  bool sharedOpen() const { return !sharedNames.empty() && groupAirflow <= 0; }
  bool comparable() const { return airflow > 0 && problem.empty() && required > 0; }
  bool enough() const { return airflow + 1e-9 >= required && (groupAirflow <= 0 || groupAirflow + 1e-9 >= groupRequired); }
  // 「換気設備「1階 第3種換気」」, or 「LDK の換気設備」 with no name.
  std::string label() const;
  // The rooms it serves, 「LDK・和室・廊下（経路）」, `except` left out.
  std::string served(const std::string& except = {}) const;
};

// Every unit that serves a 居室 needing mechanical ventilation, in the order of the rooms. `placed`: the 居室 with no
// airflow given are served by the 換気扇 placed in the room their way ends in (range hoods left out), for the sheet that
// falls back on the devices placed.
std::vector<VentilationUnitNeed> ventilationUnits(const Document& document, bool placed = false);
// Lane codereview2: whether that sheet falls back on them: no room it counts has an airflow of its own given. The set's check asks
// the same, so that it finds the shortage the sheet writes.
bool ventilationFromPlacedFans(const Document& document);
// The unit of a 居室 (or of a room counted with one), else null.
const VentilationUnitNeed* ventilationUnitOf(const std::vector<VentilationUnitNeed>& units, const ObjectId& room);

}  // namespace sbr::doc
