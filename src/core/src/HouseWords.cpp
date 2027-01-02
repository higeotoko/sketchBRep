#include "sbr/doc/HouseWords.h"

#include <cmath>

#include <nlohmann/json.hpp>

namespace sbr::doc {
bool roofHasVerge(const Object& roof) {
  const auto it = roof.attributes.find("roof_spec");
  if (it == roof.attributes.end()) return true;
  const nlohmann::json spec = nlohmann::json::parse(it->second, nullptr, false);
  return !spec.is_object() || spec.value("kind", std::string()) != "hip";
}

std::string compassWord(const Document& document, double x, double y) {
  if (!document.settings().siteNorth) return {};
  double bearing = std::atan2(x, y) * 180.0 / std::acos(-1.0) - document.settings().siteNorth->angle;
  bearing = std::fmod(std::fmod(bearing, 360.0) + 360.0, 360.0);
  static const char* const kSides[] = {"北", "北東", "東", "南東", "南", "南西", "西", "北西"};
  return kSides[static_cast<int>(std::lround(bearing / 45.0)) % 8];
}

std::string stripSideWord(const Document& document, const std::string& direction, const std::string& side) {
  if (side != "low" && side != "high") return side;
  const double sign = side == "low" ? -1.0 : 1.0;
  const bool across = direction == "X";  // walls along X: the strips are at the ends of Y
  const std::string word = compassWord(document, across ? 0.0 : sign, across ? sign : 0.0);
  if (!word.empty()) return word + "側";
  return std::string("図の") + (across ? (sign < 0 ? "下側" : "上側") : (sign < 0 ? "左側" : "右側"));
}
}  // namespace sbr::doc
