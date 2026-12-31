#include "sbr/doc/WallCore.h"

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>

namespace sbr::doc {

std::optional<double> wallCore(const Document& document, const ObjectId& id) {
  const Object* o = document.find(id);
  if (!o) return std::nullopt;
  const auto stored = o->attributes.find("wall_layers");
  if (stored == o->attributes.end()) return std::nullopt;
  const nlohmann::json layers = nlohmann::json::parse(stored->second, nullptr, false);
  if (!layers.is_array()) return std::nullopt;
  for (const auto& layer : layers)
    if (layer.is_object() && layer.value("role", std::string()) == "core" && layer.contains("thickness") && layer["thickness"].is_number())
      return layer["thickness"].get<double>();
  return std::nullopt;
}

Result<std::vector<ObjectId>> setWallTypeOnPosts(Modeler& modeler, const std::vector<ObjectId>& ids, const std::string& type,
                                                 std::optional<double> core, double plain, const std::string& outside) {
  std::map<double, std::vector<ObjectId>> byCore;
  for (const ObjectId& id : ids) byCore[core ? *core : wallCore(modeler.document(), id).value_or(plain)].push_back(id);
  if (byCore.size() < 2) return modeler.setWallType(ids, type, byCore.empty() ? plain : byCore.begin()->first, outside);
  modeler.history().beginGroup("Wall Type");
  std::vector<ObjectId> changed;
  for (const auto& [width, walls] : byCore) {
    const auto one = modeler.setWallType(walls, type, width, outside);
    if (!one) {
      modeler.history().abortGroup();
      return one;
    }
    for (const ObjectId& id : *one)
      if (std::find(changed.begin(), changed.end(), id) == changed.end()) changed.push_back(id);
  }
  modeler.history().endGroup();
  return changed;
}

}  // namespace sbr::doc
