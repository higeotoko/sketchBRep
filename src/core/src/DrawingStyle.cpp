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
  if (hex.size() != 6) return Result<int>::failure("色は #RRGGBB（例：#0000FF）で指定します");
  int value = 0;
  for (const char c : hex) {
    int d;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    else return Result<int>::failure("色は #RRGGBB（例：#0000FF）で指定します");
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
      {"dimension", "寸法の値"}, {"note", "図の上の注・凡例"},
      {"mark", "符号・記号の名前（開口の符号・桝・範囲の名前）"}};
  return kinds;
}

double textHeightOf(const TextHeights& h, const std::string& key) {
  if (key == "room") return h.room;
  if (key == "level") return h.level;
  if (key == "level_value") return h.levelValue;
  if (key == "dimension") return h.dimension;
  if (key == "note") return h.note;
  if (key == "mark") return h.mark;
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

const std::vector<DrawingChoiceKind>& drawingChoiceKinds() {  // lane layout (docs/406 その 14)
  static const std::vector<DrawingChoiceKind> kinds = {
      {"site_outline_dims", "配置図の建物の外形寸法",
       {{"chain", "境界〜壁〜壁〜境界のつながった寸法"}, {"overall", "全体の幅・奥行きの 2 本だけ"}}},
      {"level_datum", "立面図・断面図の高さの ±0",
       {{"site", "配置図の基準点にそろえる"}, {"building_gl", "建物の周りの GL を ±0"}}},
      {"area_rounding", "申請の紙の面積の端数",  // lane hlast (docs/406 その 15 の 2)
       {{"floor", "小数第3位以下を切り捨て"}, {"round", "小数第3位を四捨五入"}}},
      {"daylight_height", "採光の垂直距離の測り先",  // lane ifix (例題I 誤-7, 令20条2項1号)
       {{"top", "直上の部分の上端（屋根の上面。安全側）"}, {"underside", "直上の部分（屋根・軒・ひさし）の下端"}}},
      {"roof_framing_sheets", "登り梁の小屋伏図",  // lane nobori3 (docs/406 その 22)
       {{"one", "1 枚（桁と登り梁を一緒に）"}, {"split", "桁の高さと登り梁の 2 枚に分ける"}}},
      {"drawing_set_purpose", "図面一式の出す範囲",  // lane submitset (F-20)
       {{"all", "全部"}, {"submit", "提出用（確認申請に添付する図面）"}, {"keep", "保存用（全部。提出か保存のみかを図面リストに）"},
        {"construction", "実施図（工事に使う図面の一式）"}}}  /* lane ceiling1 */,
      {"elevation_levels", "立面図に書くレベル",  // lane draw4 (docs/406 その 12 の 2 ④)
       {{"standard", "GL・各階の FL・軒の高さ・最高の高さ（基礎天端・土台天端は断面図・矩計図だけ）"}, {"all", "モデルのレベルを全部"}}},
      {"electrical_plans", "電灯・コンセント図",  // lane light1 (docs/428 P4): until the construction set has a purpose of its own
       {{"off", "図面一式に入れない"}, {"on", "図面一式（全部）の最後に入れる（提出用・保存用には入れない）"}}},
  };
  return kinds;
}

std::string drawingChoiceOf(const DrawingChoices& c, const std::string& key) {
  if (key == "site_outline_dims") return c.siteOutlineDims;
  if (key == "level_datum") return c.levelDatum;
  if (key == "area_rounding") return c.areaRounding;
  if (key == "daylight_height") return c.daylightHeight;
  if (key == "roof_framing_sheets") return c.roofFramingSheets;
  if (key == "drawing_set_purpose") return c.drawingSetPurpose;
  if (key == "elevation_levels") return c.elevationLevels;
  if (key == "electrical_plans") return c.electricalPlans;  // lane light1
  return {};
}

DrawingChoices drawingChoices(const Document& document) {
  DrawingChoices c;
  const auto j = nlohmann::json::parse(document.settings().drawingStyle, nullptr, false);
  if (!j.is_object()) return c;
  for (const DrawingChoiceKind& kind : drawingChoiceKinds()) {
    if (!j.contains(kind.key) || !j.at(kind.key).is_string()) continue;
    const std::string v = j.at(kind.key).get<std::string>();
    for (const auto& [value, label] : kind.values)
      if (v == value) {
        if (kind.key == "site_outline_dims") c.siteOutlineDims = v;
        else if (kind.key == "level_datum") c.levelDatum = v;
        else if (kind.key == "area_rounding") c.areaRounding = v;
        else if (kind.key == "daylight_height") c.daylightHeight = v;
        else if (kind.key == "roof_framing_sheets") c.roofFramingSheets = v;
        else if (kind.key == "drawing_set_purpose") c.drawingSetPurpose = v;
        else if (kind.key == "elevation_levels") c.elevationLevels = v;
        else if (kind.key == "electrical_plans") c.electricalPlans = v;  // lane light1
      }
  }
  return c;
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
    else if (key == "mark") h.mark = v;
  }
  return h;
}

}  // namespace sbr::doc
