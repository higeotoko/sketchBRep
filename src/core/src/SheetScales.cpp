#include "sbr/doc/SheetScales.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

using json = nlohmann::json;

const std::vector<SheetScaleKind>& sheetScaleKinds() {
  // The site plan from 1:100 (lane draftfix2, 製図レビュー A-8, 製図の慣行: a site plan fills about 6 tenths of its paper at
  // 1:100–1:150; it was 1:200 (docs/406 その 11 の 1), a quarter of an A3): the drawing set draws it at the largest of
  // 1:100・1:150・1:200・1:300 it fits its paper at (Schedules.cpp: the steps ×1.5・×2・×3 of the scale asked); the person
  // may choose one; the framing plans and frame elevations 1:50 as before (docs/295, 290: the member marks crowd at 1:100);
  // the rest the set's own scale.
  static const std::vector<SheetScaleKind> kinds{
      {"site", "配置図", 100.0, false},
      {"plan", "平面図", 0.0, false},
      {"elevation", "立面図", 0.0, false},
      {"section", "断面図", 0.0, false},
      {"bracing", "耐力壁配置図", 0.0, false},
      // Lane structdraw (A-8): its own kind now (it was decided as the 耐力壁配置図's), the set's scale by default: 1:50 by
      // default put the examples' sheets at 1:75・1:100・1:150 (the notes and the joints' words do not fit A3 at 1:50).
      {"column_joints", "柱頭柱脚金物算定平面図", 0.0, false},
      {"insulation", "断熱範囲図", 0.0, false},
      {"framing", "伏図", 50.0, true},
      {"frame_elevation", "軸組図", 50.0, true},
      {"ceiling", "天井伏図", 50.0, true},  // lane ceiling1
      {"plan_detail", "平面詳細図", 50.0, true},  // lane plandetail
  };
  return kinds;
}

const std::vector<double>& sheetScaleChoices() {
  static const std::vector<double> choices{1, 2, 5, 10, 20, 30, 50, 60, 100, 150, 200, 250, 300, 400, 500, 600, 1000};
  return choices;
}

namespace {

bool isChoice(double n) {
  const auto& c = sheetScaleChoices();
  return std::any_of(c.begin(), c.end(), [&](double v) { return std::abs(v - n) < 1e-9; });
}

const SheetScaleKind* kindOf(const std::string& key) {
  for (const SheetScaleKind& k : sheetScaleKinds())
    if (k.key == key) return &k;
  return nullptr;
}

std::string ratio(double n) {
  char text[32];
  std::snprintf(text, sizeof text, "1:%g", n);
  return text;
}

}  // namespace

std::map<std::string, double> sheetScalesOf(const Document& document) {
  std::map<std::string, double> out;
  const json j = json::parse(document.settings().sheetScales, nullptr, false);
  if (!j.is_object()) return out;
  for (const auto& [key, value] : j.items())
    if (value.is_number() && isChoice(value.get<double>())) out[key] = value.get<double>();
  return out;
}

double sheetScaleDefault(const std::string& kind, double setScale) {
  const SheetScaleKind* k = kindOf(kind);
  if (!k || k->fallback <= 0) return setScale;
  return k->notCoarserThanSet ? std::min(setScale, k->fallback) : k->fallback;
}

double sheetScaleFor(const std::map<std::string, double>& chosen, const std::string& kind, const std::string& name, double setScale,
                     bool* given) {
  if (given) *given = false;
  for (const std::string* key : {&name, &kind}) {
    if (key->empty()) continue;
    if (const auto it = chosen.find(*key); it != chosen.end()) {
      if (given) *given = true;
      return it->second;
    }
  }
  return sheetScaleDefault(kind, setScale);
}

Result<std::string> sheetScalesText(const Document& document, const std::string& input) {
  using R = Result<std::string>;
  const json in = json::parse(input, nullptr, false);
  if (!in.is_object()) return R::failure("図面一式の縮尺：入力が読めません");
  json now = json::parse(document.settings().sheetScales, nullptr, false);
  if (!now.is_object() || (in.contains("default") && in.at("default") == true)) now = json::object();
  if (in.contains("scales")) {
    const json& scales = in.at("scales");
    if (!scales.is_object()) return R::failure("図面一式の縮尺：'scales' は {種類または紙の名前: 縮尺の分母} で入れます");
    for (const auto& [key, value] : scales.items()) {
      if (key.empty()) return R::failure("図面一式の縮尺：種類または紙の名前が空です");
      if (value.is_null()) {
        now.erase(key);
        continue;
      }
      if (!value.is_number() || !isChoice(value.get<double>())) {
        std::string offered;
        for (double c : sheetScaleChoices()) offered += (offered.empty() ? "" : "・") + ratio(c);
        return R::failure("図面一式の縮尺：" + key + " の縮尺は " + offered + " の分母（例 200）で入れます");
      }
      now[key] = value.get<double>();
    }
  }
  return now.dump();
}

Status setSheetScales(Modeler& modeler, const std::string& input) {
  const auto text = sheetScalesText(modeler.document(), input);
  if (!text) return Status::failure(text.error());
  return modeler.setSheetScalesText(*text);
}

std::string sheetScalesJson(const Document& document, double setScale) {
  const auto chosen = sheetScalesOf(document);
  json kinds = json::array();
  for (const SheetScaleKind& k : sheetScaleKinds()) {
    bool given = false;
    const double s = sheetScaleFor(chosen, k.key, "", setScale, &given);
    kinds.push_back({{"key", k.key}, {"name", k.name}, {"scale", s}, {"default", sheetScaleDefault(k.key, setScale)}, {"given", given}});
  }
  json sheets = json::object();
  for (const auto& [key, s] : chosen)
    if (!kindOf(key)) sheets[key] = s;
  json choices = json::array();
  for (double c : sheetScaleChoices()) choices.push_back(c);
  return json{{"kinds", kinds},
              {"sheets", sheets},
              {"choices", choices},
              {"set_scale", setScale},
              {"note", "字・記号は紙の上の大きさ（mm）で一定です。選んだ縮尺で紙に収まらない図は、次に小さい縮尺で描き、その紙の注に書きます。"}}
      .dump();
}

std::string sheetScaleNote(const std::string& kind, double chosen, double used, const std::string& paper) {
  if (!(used > chosen + 1e-9)) return {};
  const SheetScaleKind* k = kindOf(kind);
  return (k ? k->name : kind) + "：" + ratio(chosen) + " では " + paper + " に収まらないので " + ratio(used) +
         " で描きました（縮尺は ファイル > 図面一式の縮尺 で選べます。紙を大きくする時は ファイル > 図面一式の用紙）";
}

}  // namespace sbr::doc
