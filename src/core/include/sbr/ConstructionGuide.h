#pragma once
// Embedded construction tables and project overrides (docs/52, stages 1–2).
// JSON crosses this boundary as text, like CommandApi. Invalid data throws
// std::runtime_error; callers validate before changing the document.
#include <nlohmann/json.hpp>
#include <string>
#include "sbr/geom/Section.h"

namespace sbr::construction {
std::string guideData(const std::string& system, const std::string& overrides = "{}");
std::string guideMarkdown(const std::string& system, const std::string& overrides = "{}");
// Lane persona1b (F-04): the same tables for the help: the roles' and sections' names, notes without the makers' words
// (records' places, lanes, ids, the AI's tools) and without the AI's instructions.
std::string guideMarkdownForPeople(const std::string& system, const std::string& overrides = "{}");
// Overrides are a merge patch of the sections / roles / presets tables;
// each table's entries are keyed by stable ids. Source metadata is required.
void validateOverrides(const std::string& system, const std::string& overrides);
// Lane smallfix10 (frameinputs 聞く事 3): a section's normative (its own when the entry has one, else the table's) and
// the name to show when choosing it (a specification size, not checked in the market's stock, says so).
// `sections`: the guide data's "sections" table.
std::string sectionNormative(const nlohmann::json& sections, const std::string& id);
std::string sectionLabel(const nlohmann::json& sections, const std::string& id);
geom::Section section(const std::string& id, const std::string& overrides = "{}");
const geom::CatalogSection* findSection(const std::string& id);
}  // namespace sbr::construction
