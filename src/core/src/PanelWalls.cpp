#include "sbr/PanelWalls.h"

#include <cmath>
#include <sstream>

#include "sbr/BearingWall.h"

namespace sbr::construction {
namespace {
using json = nlohmann::json;
std::string num(double v) {
  std::ostringstream s;
  s << std::round(v * 10) / 10;
  return s.str();
}
const char* kanji(const std::string& item) {
  static const char* names[] = {"", "(一)", "(二)", "(三)", "(四)", "(五)"};
  const int n = item.size() == 1 && item[0] >= '1' && item[0] <= '5' ? item[0] - '0' : 0;
  return names[n];
}
// The words a layer's name uses for each material (the wall types name it 構造用合板).
std::string materialOfLayer(const std::string& name) {
  if (name.find("化粧ばり構造用合板") != std::string::npos) return "decorative_structural_plywood";
  if (name.find("構造用合板") != std::string::npos) return "structural_plywood";
  if (name.find("構造用パネル") != std::string::npos || name.find("OSB") != std::string::npos) return "structural_panel";
  if (name.find("構造用パーティクルボード") != std::string::npos) return "structural_particleboard";
  if (name.find("構造用MDF") != std::string::npos || name.find("構造用ＭＤＦ") != std::string::npos) return "structural_mdf";
  if (name.find("パーティクルボード") != std::string::npos) return "particleboard";
  return "";
}
}  // namespace

const nlohmann::json& panelData() { return bearingWallKinds().at("panels"); }

std::string panelItemOf(const nlohmann::json& entry, const std::string& spec) {
  const auto& items = panelData().at("items");
  if (entry.is_object() && entry.contains("table2_item") && entry.at("table2_item").is_string()) {
    const std::string item = entry.at("table2_item");
    return items.contains(item) ? item : "";
  }
  for (const auto& [item, row] : items.items())
    if (row.value("row", std::string()) == spec) return item;
  return "";
}

nlohmann::json completePanel(const std::string& item, const nlohmann::json& given, const nlohmann::json& layers,
                             bool exterior) {
  const auto& data = panelData();
  const json& row = data.at("items").at(item);
  const json& layout = data.at("layout");
  json p = given.is_object() ? given : json::object();
  json defaults = json::array();
  p["item"] = item;
  p["row"] = row.at("row");
  // The host wall's 面材 layer (the wall type's 構造用合板 9 mm): its material and thickness, unless given.
  if (layers.is_array())
    for (std::size_t i = 0; i < layers.size(); ++i) {
      const json& l = layers[i];
      const std::string name = l.value("name", std::string()), material = materialOfLayer(name);
      if (material.empty()) continue;
      p["layer"] = {{"index", i}, {"name", name}, {"thickness_mm", l.value("thickness", 0.0)}};
      if (!p.contains("material")) {
        p["material"] = material;
        defaults.push_back("material（壁の型の層「" + name + "」）");
      }
      if (!p.contains("thickness_mm") && l.contains("thickness")) {
        p["thickness_mm"] = l.at("thickness");
        defaults.push_back("thickness_mm（壁の型の層「" + name + "」）");
      }
      break;
    }
  const json& first = row.at("materials").at(0);
  if (!p.contains("material")) {
    p["material"] = first.at("id");
    defaults.push_back("material（表の行の最初の材料）");
  }
  json material = nullptr;
  for (const auto& m : row.at("materials"))
    if (m.at("id") == p.at("material")) material = m;
  if (!p.contains("exterior")) p["exterior"] = exterior;
  if (!p.contains("thickness_mm")) {
    double t = 9;
    if (material.is_object()) {
      t = std::max(t, material.value("min_thickness_mm", 0.0));
      if (p.at("exterior").get<bool>()) t = std::max(t, material.value("min_thickness_exterior_mm", 0.0));
    }
    p["thickness_mm"] = t;
    defaults.push_back("thickness_mm（表の行の下限以上の 9 mm）");
  }
  if (!p.contains("grade") && material.is_object() && material.contains("exterior_grade") && p.at("exterior").get<bool>()) {
    p["grade"] = material.at("exterior_grade");
    defaults.push_back("grade（屋外壁等なので表の行の等級）");
  }
  if (!p.contains("nail")) {
    p["nail"] = row.at("nails").at(0);
    defaults.push_back("nail（表の行の最初のくぎ）");
  }
  if (!p.contains("edge_spacing_mm")) {
    p["edge_spacing_mm"] = row.at("edge_spacing_max_mm");
    defaults.push_back("edge_spacing_mm（表の行の上限）");
  }
  if (!p.contains("field_spacing_mm")) {
    p["field_spacing_mm"] = row.at("field_spacing_max_mm");
    defaults.push_back("field_spacing_mm（表の行の上限）");
  }
  if (!p.contains("sheet_width_mm")) p["sheet_width_mm"] = layout.at("sheet_width_mm");
  if (!p.contains("sheet_height_mm")) p["sheet_height_mm"] = layout.at("sheet_height_mm");
  if (!p.contains("side")) p["side"] = "outside";
  if (material.is_object()) p["material_name"] = material.at("name");
  p["ratio"] = row.at("ratio");
  if (!defaults.empty()) p["defaults"] = defaults;
  return p;
}

std::vector<std::string> panelProblems(const std::string& item, const nlohmann::json& panel) {
  std::vector<std::string> out;
  const auto& items = panelData().at("items");
  if (!items.contains(item)) {
    out.push_back("面材の行が告示1100号 別表第二の (一)〜(五) のどれか分かりません（table2_item）");
    return out;
  }
  const json& row = items.at(item);
  const std::string where = std::string("告示1100号 別表第二") + kanji(item);
  if (!panel.is_object()) {
    out.push_back("面材の仕様（材料・厚さ・くぎ・間隔）がありません（" + where + "）");
    return out;
  }
  json material = nullptr;
  const std::string id = panel.value("material", std::string());
  std::string names;
  for (const auto& m : row.at("materials")) {
    names += (names.empty() ? "" : "・") + m.at("name").get<std::string>();
    if (m.at("id") == id) material = m;
  }
  if (!material.is_object())
    out.push_back("材料「" + id + "」は" + where + "(い)欄の材料（" + names + "）ではありません");
  const bool exterior = panel.value("exterior", false);
  if (!panel.contains("thickness_mm") || !panel.at("thickness_mm").is_number())
    out.push_back("面材の厚さが分かりません（" + where + "(い)欄）");
  else if (material.is_object()) {
    const double t = panel.at("thickness_mm").get<double>();
    const double least = material.value("min_thickness_mm", 0.0);
    const double outside = exterior ? material.value("min_thickness_exterior_mm", 0.0) : 0.0;
    if (t < least - 1e-9)
      out.push_back("厚さ " + num(t) + " mm は" + where + "(い)欄の " + num(least) + " mm 以上に足りません");
    else if (t < outside - 1e-9)
      out.push_back("屋外壁等の厚さ " + num(t) + " mm は" + where + "(い)欄の " + num(outside) +
                    " mm 以上に足りません（表面単板の耐候措置の例外は判定していません）");
  }
  if (material.is_object() && exterior && material.contains("exterior_grade")) {
    const std::string grade = panel.value("grade", std::string());
    if (grade.empty())
      out.push_back("屋外壁等の" + material.at("name").get<std::string>() + "は" + material.at("exterior_grade").get<std::string>() +
                    "に限ります。等級（grade）が分かりません（" + where + "(い)欄）");
    else if (grade != material.at("exterior_grade").get<std::string>())
      out.push_back("屋外壁等の" + material.at("name").get<std::string>() + "は" + material.at("exterior_grade").get<std::string>() +
                    "に限ります（等級「" + grade + "」。" + where + "(い)欄）");
  }
  const std::string nail = panel.value("nail", std::string());
  std::string nails;
  bool nailOk = false;
  for (const auto& n : row.at("nails")) {
    nails += (nails.empty() ? "" : "・") + n.get<std::string>();
    nailOk |= n.get<std::string>() == nail;
  }
  if (!nailOk)
    out.push_back("くぎ「" + (nail.empty() ? std::string("（なし）") : nail) + "」は" + where + "(ろ)欄の " + nails + " ではありません");
  const auto spacing = [&](const char* key, const char* max, const char* what) {
    if (!panel.contains(key) || !panel.at(key).is_number()) {
      out.push_back(std::string(what) + "のくぎの間隔が分かりません（" + where + "(ろ)欄）");
      return;
    }
    const double v = panel.at(key).get<double>(), limit = row.at(max).get<double>();
    if (v <= 0 || v > limit + 1e-9)
      out.push_back(std::string(what) + "のくぎの間隔 " + num(v) + " mm は" + where + "(ろ)欄の " + num(limit) + " mm 以下ではありません");
  };
  spacing("edge_spacing_mm", "edge_spacing_max_mm", "外周");
  spacing("field_spacing_mm", "field_spacing_max_mm", "その他の部分");
  return out;
}

nlohmann::json panelChoices(const std::string& item) {
  const auto& items = panelData().at("items");
  if (!items.contains(item)) return nullptr;
  const json& row = items.at(item);
  return {{"item", item},
          {"materials", row.at("materials")},
          {"nails", row.at("nails")},
          {"edge_spacing_max_mm", row.at("edge_spacing_max_mm")},
          {"field_spacing_max_mm", row.at("field_spacing_max_mm")},
          {"ratio", row.at("ratio")}};
}
}  // namespace sbr::construction
