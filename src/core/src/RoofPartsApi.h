#pragma once

// docs/lanes/roofparts1.md: the MCP side of the parts on a roof (kept out of CommandApi.cpp, which only names the commands).
#include <nlohmann/json.hpp>

namespace sbr::doc {
class Document;
class Modeler;
}

namespace sbr::api::roofparts {
// roof_parts: the parts as they stand and the lines of each roof they can be along.
nlohmann::json list(const doc::Document& document, const nlohmann::json& args);
// add_roof_part / change_roof_part / remove_roof_part. They throw std::runtime_error with the reason.
nlohmann::json add(doc::Modeler& modeler, const nlohmann::json& args);
nlohmann::json change(doc::Modeler& modeler, const nlohmann::json& args);
nlohmann::json remove(doc::Modeler& modeler, const nlohmann::json& args);
}  // namespace sbr::api::roofparts
