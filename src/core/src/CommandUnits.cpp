// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): the unit of every number argument, in its own description, so that an AI that reads only
// the schema knows it. The model's lengths are mm: that is the rule here, and what is not a length is in the table.
#include <set>

#include "CommandHints.h"

namespace sbr::api::help {
namespace {
using json = nlohmann::json;

bool endsWith(const std::string& s, const std::string& tail) {
  return s.size() > tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

bool nameSaysIt(const std::string& key) {
  for (const char* unit : {"_mm", "_m", "_m2", "_m3", "_m3h", "_mm2", "_cm2", "_kn", "_n", "_kn_m2", "_n_m2", "_percent", "_pct", "_deg", "_w", "_l", "_kg", "_s"})
    if (endsWith(key, unit)) return true;
  return false;
}

// By "command.key", then by key.
const std::map<std::string, std::string>& units() {
  static const std::map<std::string, std::string> table = {
      {"angle", "degrees"}, {"axis_angle", "degrees"}, {"north_angle", "degrees"}, {"roll", "degrees"}, {"sweep", "degrees"},
      {"latitude", "degrees"}, {"longitude", "degrees"}, {"lat", "degrees"}, {"lon", "degrees"}, {"lat2", "degrees"}, {"lon2", "degrees"},
      {"pitch", "寸 (rise per 10 of run)"}, {"set_work_grid.pitch", "mm"},
      {"hour", "hours (13.5 = 13:30)"}, {"time_zone", "hours from UTC (Japan 9)"},
      {"scale", "1:n, give n"}, {"factor", "a ratio"}, {"set_opening_daylight.factor", "採光補正係数, 0 to 3"},
      {"daylight_factor", "採光補正係数, 0 to 3"}, {"ratio", "0 to 1"}, {"t", "0 to 1 along the edge"},
      {"move_vertices.t", "0 to 1"}, {"slope", "rise / run"}, {"span_depth_limit", "span / depth"}, {"low_from", "a ratio (1 = just enough)"},
      {"u_value", "W/(m2 K)"}, {"conductivity", "W/(m K)"}, {"resistance", "m2 K/W"}, {"solar_gain", "0 to 1"}, {"glass_solar_gain", "0 to 1"},
      {"heat", "kW"}, {"opacity", "0 to 1"}, {"metallic", "0 to 1"}, {"roughness", "0 to 1"}, {"reflectance", "0 to 1"},
      {"min_volume", "mm3"}, {"bod_out", "mg/L"}, {"bod_removal", "%"}, {"coliform", "CFU/mL"}, {"people", "persons (人槽)"},
      {"value", "mm; degrees for an angle"}, {"align.value", "mm"}};
  return table;
}

bool isNumber(const json& property) {
  const auto it = property.find("type");
  if (it == property.end()) return false;
  if (it->is_string()) return *it == "number";
  if (it->is_array())
    for (const json& t : *it)
      if (t == "number") return true;
  return false;
}

void addIn(const std::string& command, json& schema, const std::string& path) {
  if (!schema.is_object()) return;
  if (const auto it = schema.find("properties"); it != schema.end() && it->is_object())
    for (auto& [key, property] : it->items()) {
      if (!property.is_object()) continue;
      if (isNumber(property) && !property.contains("description"))
        if (const std::string unit = unitOf(command, path, key); !unit.empty()) property["description"] = unit;
      addIn(command, property, path + key + ".");
    }
  if (const auto it = schema.find("items"); it != schema.end()) addIn(command, *it, path);
}
}  // namespace

std::string unitOf(const std::string& command, const std::string& path, const std::string& key) {
  if (nameSaysIt(key)) return {};
  const auto& table = units();
  for (const std::string& name : {command + "." + path + key, command + "." + key, key})
    if (const auto it = table.find(name); it != table.end()) return it->second;
  return "mm";
}

void addUnits(const std::string& command, json& schema) { addIn(command, schema, ""); }

}  // namespace sbr::api::help
