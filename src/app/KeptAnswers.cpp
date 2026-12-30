// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): see KeptAnswers.h.
#include "KeptAnswers.h"

#include <string>
#include <algorithm>
#include <cstring>

namespace sbr::app::kept {

using json = nlohmann::json;

json others(json written, const json& before, std::initializer_list<const char*> shown) {
  if (!written.is_object() || !before.is_object()) return written;
  for (const auto& [key, value] : before.items()) {
    const bool field = std::any_of(shown.begin(), shown.end(), [&](const char* k) { return key == k; });
    if (!field && !written.contains(key)) written[key] = value;
  }
  return written;
}

json districtPlan(json written, const json& before, std::size_t northRows) {
  const auto part = [](const json& from, const char* key) {
    return from.is_object() && from.contains(key) ? from.at(key) : json();
  };
  const json had = part(before, "district"), hadItems = part(had, "items");
  json& d = written["district"];
  if (d.contains("items")) {
    json& items = d["items"];
    const auto keep = [&](const char* key, std::initializer_list<const char*> shown) {
      if (items.contains(key)) items[key] = others(items.at(key), part(hadItems, key), shown);
    };
    keep("use", {"text", "verdict"});
    keep("min_site_area", {"m2", "per_unit_m2", "units"});
    keep("wall_position", {"road_m", "neighbor_m", "exceptions"});
    keep("max_height", {"abs_m", "north", "north_ground_relief"});
    keep("fence", {"road_only", "text"});
    // Rows of the 北側 limits past those shown.
    const json north = part(part(hadItems, "max_height"), "north");
    if (items.contains("max_height") && items.at("max_height").is_object() && north.is_array())
      for (std::size_t i = northRows; i < north.size(); ++i) items["max_height"]["north"].push_back(north.at(i));
  }
  if (d.contains("straddle")) d["straddle"] = others(d.at("straddle"), part(had, "straddle"), {"majority", "other", "line"});
  json& a = written["agreement"];
  const json hadAgreement = part(before, "agreement");
  if (a.value("status", std::string("unchecked")) != "unchecked") {
    const json source = part(hadAgreement, "source");
    if (source.is_object()) {
      const json merged = others(a.value("source", json::object()), source, {"title"});
      if (!merged.empty()) a["source"] = merged;
    }
  }
  return written;
}

}  // namespace sbr::app::kept
