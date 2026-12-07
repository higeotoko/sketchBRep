// A6-2 (docs/lanes/drawsmall.md): the project's drawing style (the pens the person sets for the drawings).
#include "sbr/doc/DrawingStyle.h"

#include <cmath>
#include <cstdio>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"

namespace sbr::doc {

std::string rgbText(int rgb) {
  char b[16];
  std::snprintf(b, sizeof b, "#%06X", static_cast<unsigned>(rgb) & 0xFFFFFFu);
  return b;
}

Result<int> rgbFromText(const std::string& text) {
  std::string hex = text;
  if (!hex.empty() && hex.front() == '#') hex.erase(0, 1);
  if (hex.size() != 6) return Result<int>::failure("色は #RRGGBB（例：#0000FF）で指定してください");
  int value = 0;
  for (const char c : hex) {
    int d;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    else return Result<int>::failure("色は #RRGGBB（例：#0000FF）で指定してください");
    value = value * 16 + d;
  }
  return value;
}

LinePen insulationLinePen(const Document& document) {
  LinePen pen{kInsulationLineRgb, kInsulationLineWidth};
  const auto j = nlohmann::json::parse(document.settings().drawingStyle, nullptr, false);
  if (!j.is_object() || !j.contains("insulation_line") || !j.at("insulation_line").is_object()) return pen;
  const auto& line = j.at("insulation_line");
  if (line.contains("color") && line.at("color").is_string())
    if (const auto rgb = rgbFromText(line.at("color").get<std::string>())) pen.rgb = *rgb;
  if (line.contains("width") && line.at("width").is_number()) {
    const double w = line.at("width").get<double>();
    if (std::isfinite(w) && w >= kLinePenMinWidth && w <= kLinePenMaxWidth) pen.width = w;
  }
  return pen;
}

const std::vector<std::pair<std::string, std::string>>& textHeightKinds() {
  static const std::vector<std::pair<std::string, std::string>> kinds = {
      {"room", "室名（平面図）"}, {"level", "レベルの名前（立面図・断面図）"}, {"level_value", "レベルの高さの値"},
      {"dimension", "寸法の値"}, {"note", "図の上の注"}};
  return kinds;
}

double textHeightOf(const TextHeights& h, const std::string& key) {
  if (key == "room") return h.room;
  if (key == "level") return h.level;
  if (key == "level_value") return h.levelValue;
  if (key == "dimension") return h.dimension;
  if (key == "note") return h.note;
  return std::nan("");
}

const std::vector<int>& leaderAngles() {
  static const std::vector<int> angles = {15, 30, 45, 60, 75};
  return angles;
}

int leaderAngle(const Document& document) {
  const auto j = nlohmann::json::parse(document.settings().drawingStyle, nullptr, false);
  if (j.is_object() && j.contains("leader_angle") && j.at("leader_angle").is_number_integer()) {
    const int a = j.at("leader_angle").get<int>();
    for (const int allowed : leaderAngles())
      if (a == allowed) return a;
  }
  return kDefaultLeaderAngle;
}

TextHeights textHeights(const Document& document) {
  TextHeights h;
  const auto j = nlohmann::json::parse(document.settings().drawingStyle, nullptr, false);
  if (!j.is_object() || !j.contains("text_heights") || !j.at("text_heights").is_object()) return h;
  for (const auto& [key, value] : j.at("text_heights").items()) {
    if (!value.is_number()) continue;
    const double v = value.get<double>();
    if (!std::isfinite(v) || v < kTextMinHeight || v > kTextMaxHeight) continue;
    if (key == "room") h.room = v;
    else if (key == "level") h.level = v;
    else if (key == "level_value") h.levelValue = v;
    else if (key == "dimension") h.dimension = v;
    else if (key == "note") h.note = v;
  }
  return h;
}

}  // namespace sbr::doc
