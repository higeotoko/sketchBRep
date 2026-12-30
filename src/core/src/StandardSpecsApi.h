#pragma once

// Lane stdspec1 (docs/lanes/stdspec1.md): the MCP side of the standard specifications (kept out of CommandApi.cpp, which only
// names the commands).
#include <nlohmann/json.hpp>

namespace sbr::doc {
class Document;
class Modeler;
}

namespace sbr::api::standardspecs {
// standard_specs: what the set's sheets say 未入力 of, with the rows that can fill each and what a person decides.
nlohmann::json list(const doc::Document& document, const nlohmann::json& args);
// apply_standard_specs. Throws std::runtime_error with the reason; nothing is changed then.
nlohmann::json apply(doc::Modeler& modeler, const nlohmann::json& args);
}  // namespace sbr::api::standardspecs
