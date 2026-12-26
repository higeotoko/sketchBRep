#pragma once
// Lane lowerfix1 (docs/lanes/lowerfix1.md): where a flat ceiling's underside is, worked out in one place. A room's ceiling height
// is from the room's own floor: its storey's FL and the room's 床の高さ (floor_offset: an entrance, a floor let down). The boards of
// the 3D view (Modeler::makeCeilings and what makes them follow), the finish table, the 展開図, the sections and the 天井伏図 all
// take it from here; the boards left the 床の高さ out, so a floor let down with its ceiling kept sent the board up.

#include <optional>

namespace sbr::doc {
inline double ceilingUndersideZ(double storeyFloorZ, const std::optional<double>& floorOffset, double ceilingHeight) {
  return storeyFloorZ + floorOffset.value_or(0.0) + ceilingHeight;
}
}  // namespace sbr::doc
