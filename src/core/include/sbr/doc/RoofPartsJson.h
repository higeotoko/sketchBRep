// The JSON of a roof part. Apart from RoofParts.h: Modeler.h reaches that one, and is used where nlohmann is not.
#pragma once

#include <nlohmann/json.hpp>

#include "sbr/doc/RoofParts.h"

namespace sbr::doc {

nlohmann::json roofPartJson(const RoofPartSpec& spec);
// The keys given change `base`; a key that is not of its kind, or a size that cannot be used, is refused with the reason.
Result<RoofPartSpec> roofPartFrom(const nlohmann::json& given, const RoofPartSpec& base);

}  // namespace sbr::doc
