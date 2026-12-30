#pragma once

// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): commands that change some of an input's values. What is not given stays as
// it was: each of these started from an empty input, and a value the person had given was gone without a word.
#include <string>

#include <nlohmann/json.hpp>

namespace sbr::doc {
class Modeler;
}

namespace sbr::api::kept {

// All throw std::runtime_error with what to do next. One undo step each.
void setRoomDaylight(doc::Modeler& m, const nlohmann::json& args);
void setEnergyRoute(doc::Modeler& m, const nlohmann::json& args);
// With 'material' the whole insulation is given (as before); without it, the values given change the one there is.
void setInsulation(doc::Modeler& m, const nlohmann::json& args);
void setHeightStudy(doc::Modeler& m, const nlohmann::json& args);
// 'bytes' the picture, 'pixels' its size (0: not a picture). The size not given: in the picture's proportions.
nlohmann::json setMaterialTexture(doc::Modeler& m, const std::string& material, const std::string& bytes, const std::string& name,
                                  int pixelsWide, int pixelsHigh, const nlohmann::json& args);

}  // namespace sbr::api::kept
