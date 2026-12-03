#pragma once

// docs/lanes/height2.md: the MCP side of the zones of 令132条 and the 日影規制 check (kept out of CommandApi.cpp,
// which only names the commands).
#include <nlohmann/json.hpp>

#include "sbr/doc/Schedules.h"

namespace sbr::doc {
class Modeler;
}

namespace sbr::api::height2 {

// road_zones: the zoning of the stored height study (roads, areas with their polygons, the cut lines, what is to be
// confirmed) and the stage 10 row.
nlohmann::json roadZones(const doc::Document& document);
// set_height_study's 'roads' / 'park_134' into the study; when not given, the stored study's are kept (the person's
// figures per road are not lost by setting the other limits again). Throws std::runtime_error on a bad value.
void readStudyRoads(const doc::Document& document, const nlohmann::json& args, doc::HeightLimitStudy& study);
// shadow_regulation: the 日影規制 check with its inputs.
nlohmann::json shadowRegulation(const doc::Document& document);
// set_shadow_conditions: the keys given change, the rest stay. Throws std::runtime_error.
void setShadowConditions(doc::Modeler& modeler, const nlohmann::json& args);

}  // namespace sbr::api::height2
