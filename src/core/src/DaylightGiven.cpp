#include "sbr/doc/DaylightGiven.h"

#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
std::string fixed(double v, int digits) {
  char out[40];
  std::snprintf(out, sizeof out, "%.*f", digits, v);
  return out;
}
}  // namespace

std::string givenDaylightFactorNote(const Document& document) {
  const RoomOpeningInputs inputs = roomOpeningsAlone(document);
  std::map<std::string, const OpeningRow*> given;
  for (const RoomOpeningInput& room : inputs.rooms) {
    if (room.room.daylightKind.empty() || room.room.daylightKind == "none") continue;
    for (const std::size_t i : room.openingIndices) {
      const OpeningRow& o = inputs.openings[i];
      if (o.daylightFactor >= 0 && o.noDaylight.empty() && o.daylightBasis.rfind("令 20 条 2 項 ", 0) != 0) given[o.openingId] = &o;
    }
  }
  if (given.empty()) return {};
  std::string list;
  std::set<std::string> said;
  for (const DaylightFactorEstimate& e : daylightFactorEstimates(document)) {
    const auto it = given.find(e.openingId);
    if (it == given.end() || !e.problem.empty() || e.factor < 0 || it->second->daylightFactor > e.factor + 0.01) continue;
    // (rounded down: the working may not read better than it is)
    const std::string one = it->second->mark + " " + fixed(it->second->daylightFactor, 2) + "（D " + fixed(e.horizontal, 0) + "÷H " +
                            fixed(e.vertical, 0) + " → " + fixed(std::floor(e.factor * 100 + 1e-7) / 100, 2) + "）";
    if (said.insert(one).second) list += (list.empty() ? "" : "、") + one;
  }
  if (list.empty()) return {};
  return "入れた採光補正係数は、モデルの寸法（採光・換気計算表の水平距離 D、立面図の★垂直距離 H）から施行令 第 20 条 2 項の式で出る値以下（安全側）：" + list + "。";
}

}  // namespace sbr::doc
