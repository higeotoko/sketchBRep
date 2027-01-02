#include "sbr/doc/WallLevel.h"

#include <cmath>

#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
std::string wallLevel(const Document& document, const Object& wall) {
  const auto attribute = [&](const char* key) {
    const auto it = wall.attributes.find(key);
    return it == wall.attributes.end() ? std::string() : it->second;
  };
  if (const std::string own = attribute("base_level"); !own.empty()) return own;
  if (attribute("kind") != "wall") return {};
  const auto foot = Modeler::wallFootZ(document, wall);
  if (!foot) return {};
  std::string found;
  for (const FloorLevel& l : document.settings().levels) {
    if (std::abs(l.elevation - *foot) > 1.0) continue;
    if (floorLevelStorey(l.name) != 0) return l.id;  // a storey's own level before another one of that height
    if (found.empty()) found = l.id;
  }
  return found;
}
}  // namespace sbr::doc
