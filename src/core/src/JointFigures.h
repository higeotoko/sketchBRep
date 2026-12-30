// Lane jointdraw1 (docs/lanes/jointdraw1.md): the figures of the 構造詳細図 of the columns' ends, one for each way of joining, cut
// at the wall's middle (A) and seen from the hardware's side (B), with the hardware at its real size (HardwareShapes.h).
#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
struct JointFigureInput {
  double sillW = 120, sillD = 120, columnW = 120, beamW = 120, beamD = 240;
  bool sillKnown = false, columnKnown = false, beamKnown = false;
  nlohmann::json foundation;     // the inputs of the first strip or mat plan; null: none
  double packing = 20;
  std::string packingName = "基礎パッキン";
};
struct JointUse {
  std::string mark, name, abbreviation;  // 「(ち)」, 「20kN 引き寄せ金物」, 「HD-B20」
  std::vector<std::string> places;       // the columns joined so
};
inline constexpr double kJointScale = 10.0, kHeadScale = 5.0;
int holdDownBolts(const std::string& mark);  // (へ)…(ぬ): the M12 bolts of one; 0: not a hold-down
bool strapMark(const std::string& mark);     // (に)(ほ)
// The foot with a hold-down; the head with a strap bolt. `number`: the figure's.
draw::View holdDownFootFigure(const JointFigureInput& in, const JointUse& use, int number);
draw::View strapHeadFigure(const JointFigureInput& in, const JointUse& use, int number);
}  // namespace sbr::doc
