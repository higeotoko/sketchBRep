#pragma once
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/WallTypes.h"

namespace sbr::construction {
// docs/lanes/rooflayers.md (A8-6): roof build-ups to choose from, as the wall types (WallTypes.h): the layers from the
// top down (the roofing, the underlay, the sheathing, the rafters), and how the roofing is fixed. The thicknesses are
// usual values to draw with (目安), not a product's or a specification's; the person corrects them on the registered
// type (define_type). How the roofing is fixed is from 令第39条第2項 and 昭和46年建設省告示第109号 第1 (as amended by
// 令和2年国土交通省告示第1435号, in force 令和4年1月1日), read 2026-12-02 (docs/lanes/rooflayers.md): never a value
// the notice does not give.
struct RoofType {
  std::string id;       // e.g. "metal_standing_seam"
  std::string name;     // shown to the user and the registered type's name (Japanese)
  std::string roofing;  // 屋根ふき材の種別
  std::vector<WallLayer> layers;  // top -> bottom; role finish (the roofing) / core (the rafters) / other
  std::vector<std::string> fixing;  // 屋根ふき材の取付け: one short line each (a table's cell), with the notice's article
  std::vector<std::string> notes;   // the same in full, with the conditions (a table's notes, wrapped)
  double thickness() const;
};

const std::vector<RoofType>& roofTypes();
// One of roofTypes() by id; nullptr when there is none.
const RoofType* roofType(const std::string& id);
// Where the fixing is read from (one line, for a table's notes).
std::string roofFixingBasis();
// roofTypes() as JSON (for the AI): {"types": [{id, name, roofing, thickness, layers [{name, thickness, role}], fixing}],
// "basis"}.
std::string roofTypesJson();
}  // namespace sbr::construction
