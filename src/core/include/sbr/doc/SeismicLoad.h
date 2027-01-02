// Lane seismic1 (docs/lanes/seismic1.md): the building's weight by storey and the 地震力 of 建築基準法施行令 第88条第1項・
// 第2項 with 昭和55年建設省告示第1793号 (第二 Rt・T・Tc, 第三 Ai): Qi = Ci·ΣWi, Ci = Z·Rt·Ai·C0. A reference value (参考値), never a
// verdict.
//
// W of a storey: what sbr/doc/Loads.h seismicStoreyLoads takes from the model (roof, もや, ceiling, floor, 床ばり, live
// load, walls: the rows of 令第84条・第85条 or the person's value), plus the parts the model has that no row of the table
// covers (the roof's 横架材, insulation, balconies, canopies, bay windows, a 小屋裏物置's floor and what is kept on it, solar
// panels), each measured from the model and weighed by the person's value with its source. A part the model has with no
// value is named and the storey has no W; then neither ΣW, αi, Ai nor Qi of the building are given.
//
// Z is the site's value of RegionValues.h (confirmed by the person). The wall quantity's inputs (set_wall_calculation:
// height_m, co_designated, floors[].extra_kn / snow_kn) are used where they are given, so a value is typed once; the
// same thing typed here with another value is told, not chosen.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
struct Object;

// The answer for the later checks of the members and the ground (bottom to top). Empty where it could not be worked out.
struct SeismicForceStorey {
  std::string levelId, name;
  double elevation = 0.0;             // mm, the storey's floor level
  std::optional<double> w, sumW;      // kN: the storey's own weight, with the storeys above
  std::optional<double> alpha, ai, ci;
  std::optional<double> qi;           // kN: the storey shear (地震層せん断力)
  std::optional<double> pi;           // kN: Qi less the Q of the storey above (the force at the storey's top)
};
struct SeismicForce {
  bool ok = false;                    // every storey has its Qi
  std::optional<double> z, heightM, t, tc, rt, c0;
  int soilType = 0;                   // 1..3, 0: not given
  std::vector<SeismicForceStorey> storeys;
  std::vector<std::string> missing;   // what is missing, in words (once each)
};
SeismicForce seismicForce(const Document& document);

// The levels that look like a storey and cannot be read as one (no legal floor area, or walls that do not close), each in
// words: a weight summed over the storeys that are read would leave them out (lane structaudit1).
std::vector<std::string> unreadStoreys(const Document& document);
// Lane wallsafe1: the storeys of the model that are not among `elevations` (mm, the storeys a sum of weights is made of), each with why,
// in words: walls stand on it and its floor area is not read, or it is read and was not asked for. Its weight is on every storey below it.
std::vector<std::string> storeysLeftOut(const Document& document, const std::vector<double>& elevations);

// The same with its working, as JSON text: {"status": ok | not_evaluated, "storeys": [{floor, name, elevation_mm, status,
// w_kn, sum_kn, alpha, ai, ci, qi_kn, pi_kn, parts: [{part, name, amount, amount_unit, unit_weight, unit_weight_unit, kn,
// basis}], missing: [text], lines: [text]}], "factors": {z, height, t, soil, rt, c0, heavy_snow: each {value, text,
// missing?}}, "others": [{key, label, unit, amount, amount_unit, value, source, text, storeys}], "inputs", "missing",
// "notes", "how", "not_included", "reading", "basis", "notice"}.
std::string seismicForceReport(const Document& document);

// Rt of 告示第1793号 第二's table. Ai of its 第三. T = h(0.02 + 0.01α) with α = 1 (timber storeys).
double seismicRt(double t, double tc);
double seismicAi(double alpha, double t);
double seismicPeriodTimber(double heightM);
// Tc (s) of 第一種・第二種・第三種地盤 (1..3); 0 for another number.
double seismicTc(int soilType);

// The parts no row of 令第84条 covers, by key: what the person's value is for ("N/㎥", "N/㎡", "N/か所", "kN").
struct SeismicOtherPart {
  std::string key, label, unit, amountUnit;
};
const std::vector<SeismicOtherPart>& seismicOtherParts();

// Lane struct1: the person's weight of the roof's frame (桁・小屋梁・登り梁・小屋束・隅木・谷木, "others" roof_frame, N/m3): the beams' and the
// columns' checks put the same on. Empty when not given.
// The plan of a バルコニー or a 庇 as made, m2: what the person's N/m2 of it is multiplied by.
double overhangAreaM2(const Document& document, const Object& object);
std::optional<double> roofFrameUnitWeight(const Document& document);
bool roofFrameKind(const std::string& kind);

// The setting's text after `change` (JSON object text) is put on `current`: only the keys named change, null takes one
// away. {"soil": {"type": 1 | 2 | 3, "source"}, "soft_ground": bool, "height_m", "heavy_snow": {"is": bool, "source"},
// "others": {key: {"value", "source"}}, "storeys": {level name: {"extra_kn", "extra_source", "snow_kn", "snow_source"}}}.
// A weight without its source, or an unknown key, is refused in words.
Result<std::string> seismicInputsText(const std::string& current, const std::string& change);

}  // namespace sbr::doc
