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
// Lane wallrates: (一)〜(十四) (別表第二 to (十四), 447号 pp.14-18).
const char* kanji(const std::string& item) {
  static const char* names[] = {"",       "(一)",   "(二)",   "(三)", "(四)", "(五)",   "(六)",   "(七)",
                                "(八)",   "(九)",   "(十)",   "(十一)", "(十二)", "(十三)", "(十四)"};
  int n = 0;
  try {
    n = item.empty() ? 0 : std::stoi(item);
  } catch (...) {
    n = 0;
  }
  return names[n >= 1 && n <= 14 ? n : 0];
}
// The words a layer's name uses for each material (the wall types name it 構造用合板, 石膏ボード).
std::string materialOfLayer(std::string name) {
  for (std::size_t at; (at = name.find("石膏")) != std::string::npos;) name.replace(at, std::string("石膏").size(), "せっこう");
  // Lane wallrates (別表第二 (六)〜(十四)): the specific names before the general ones (構造用せっこうボードA種 before せっこうボード).
  if (name.find("構造用せっこうボード") != std::string::npos) {
    if (name.find("A種") != std::string::npos || name.find("Ａ種") != std::string::npos) return "structural_gypsum_a";
    if (name.find("B種") != std::string::npos || name.find("Ｂ種") != std::string::npos) return "structural_gypsum_b";
    return "";  // A種 or B種 not said: not taken from the layer
  }
  if (name.find("強化せっこうボード") != std::string::npos) return "reinforced_gypsum_board";
  if (name.find("せっこうボード") != std::string::npos) return "gypsum_board";
  if (name.find("ハードボード") != std::string::npos) return "hardboard";
  if (name.find("硬質木片セメント板") != std::string::npos) return "cement_wood_board";
  if (name.find("炭酸マグネシウム板") != std::string::npos) return "magnesium_carbonate_board";
  if (name.find("パルプセメント板") != std::string::npos) return "pulp_cement_board";
  if (name.find("シージングボード") != std::string::npos) return "sheathing_board";
  if (name.find("ラスシート") != std::string::npos) return "lath_sheet";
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

bool pairedBoards(const nlohmann::json& a, const std::string& specA, const nlohmann::json& b, const std::string& specB) {
  const auto board = [](const json& e, const std::string& spec) {
    if (!e.is_object() || e.value("brace", false) || e.contains("combined")) return false;
    return !panelItemOf(e, spec).empty();
  };
  return board(a, specA) && board(b, specB);
}

nlohmann::json completePanel(const std::string& item, const nlohmann::json& given, const nlohmann::json& layers,
                             bool exterior) {
  const auto& data = panelData();
  const json& row = data.at("items").at(item);
  const json& layout = data.at("layout");
  json p = given.is_object() ? given : json::object();
  json defaults = json::array();
  // Lane refbuild1: a material given by its name (構造用合板) is the row's material of that name.
  if (p.contains("material") && p.at("material").is_string())
    if (const std::string id = materialOfLayer(p.at("material").get<std::string>()); !id.empty()) p["material"] = id;
  p["item"] = item;
  p["row"] = row.at("row");
  const auto rowTakes = [&](const std::string& id) {
    for (const auto& m : row.at("materials"))
      if (m.at("id") == id) return true;
    return false;
  };
  // The host wall's 面材 layer (the wall type's 構造用合板 9 mm, 石膏ボード 12.5 mm): the first layer of a material the
  // row takes (lane wallrates: a 石膏ボード layer is not the plywood row's), its material and thickness, unless given.
  if (layers.is_array())
    for (std::size_t i = 0; i < layers.size(); ++i) {
      const json& l = layers[i];
      const std::string name = l.value("name", std::string()), material = materialOfLayer(name);
      if (material.empty() || !rowTakes(material)) continue;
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
  // Lane wallrates: the side. A row only for walls other than the 屋外壁等 (別表第二 (十)〜(十二)) on an outer wall goes
  // on its inside face; the 屋外壁等's face is the outside one (the inside face of an outer wall is not taken as the
  // 屋外壁等: docs/lanes/wallrates.md §9).
  const bool interiorOnly = material.is_object() && material.value("interior_only", false);
  if (!p.contains("side")) {
    p["side"] = exterior && interiorOnly ? "inside" : "outside";
    if (exterior && interiorOnly) defaults.push_back("side（屋外壁等以外に限る材料なので外壁の室内側）");
  }
  if (!p.contains("exterior")) p["exterior"] = exterior && p.value("side", std::string()) != "inside";
  if (!p.contains("thickness_mm")) {
    if (material.is_object() && material.contains("default_thickness_mm")) {
      p["thickness_mm"] = material.at("default_thickness_mm");
      defaults.push_back("thickness_mm（表の行の下限）");
    } else {
      double t = 9;
      if (material.is_object()) {
        t = std::max(t, material.value("min_thickness_mm", 0.0));
        if (p.at("exterior").get<bool>()) t = std::max(t, material.value("min_thickness_exterior_mm", 0.0));
      }
      p["thickness_mm"] = t;
      defaults.push_back("thickness_mm（表の行の下限以上の 9 mm）");
    }
  }
  if (material.is_object() && material.contains("classes") && !p.contains("class")) {
    p["class"] = material.at("classes").at(0);
    defaults.push_back("class（表の行の最初の区分）");
  }
  if (material.is_object())
    for (const auto& also : material.value("also", json::array()))
      if (!p.contains(also.at("key").get<std::string>())) {
        p[also.at("key").get<std::string>()] = also.at("min_mm");
        defaults.push_back(also.at("key").get<std::string>() + "（表の行の下限）");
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
  if (material.is_object()) p["material_name"] = material.at("name");
  p["ratio"] = row.at("ratio");
  if (!defaults.empty()) p["defaults"] = defaults;
  return p;
}

std::vector<std::string> panelProblems(const std::string& item, const nlohmann::json& panel) {
  std::vector<std::string> out;
  const auto& items = panelData().at("items");
  if (!items.contains(item)) {
    out.push_back("面材の行が告示1100号 別表第二の (一)〜(十四) のどれか分かりません（table2_item）");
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
  const std::string thicknessName = material.is_object() ? material.value("thickness_name", std::string("厚さ")) : std::string("厚さ");
  if (!panel.contains("thickness_mm") || !panel.at("thickness_mm").is_number())
    out.push_back("面材の" + thicknessName + "が分かりません（" + where + "(い)欄）");
  else if (material.is_object()) {
    const double t = panel.at("thickness_mm").get<double>();
    const double least = material.value("min_thickness_mm", 0.0);
    const double outside = exterior ? material.value("min_thickness_exterior_mm", 0.0) : 0.0;
    if (t < least - 1e-9)
      out.push_back(thicknessName + " " + num(t) + " mm は" + where + "(い)欄の " + num(least) + " mm 以上に足りません");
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
  // Lane wallrates: 別表第二 (十)〜(十二) 「屋外壁等以外に用いる場合に限る」; the JIS 区分 of (六)(七); a second
  // thickness ((十四) のメタルラス 0.6 mm 以上).
  if (material.is_object() && material.value("interior_only", false) && exterior)
    out.push_back(material.at("name").get<std::string>() + "は屋外壁等以外に用いる場合に限ります（屋外壁等の面に張っています。" + where + "(い)欄）");
  if (material.is_object() && material.contains("classes")) {
    const std::string cls = panel.value("class", std::string());
    std::string classes;
    bool classOk = false;
    for (const auto& c : material.at("classes")) {
      classes += (classes.empty() ? "" : "・") + c.get<std::string>();
      classOk |= c.get<std::string>() == cls;
    }
    if (!classOk)
      out.push_back(material.value("class_name", std::string("区分")) + "「" + (cls.empty() ? std::string("（なし）") : cls) + "」は" + where +
                    "(い)欄の " + classes + " ではありません");
  }
  if (material.is_object())
    for (const auto& also : material.value("also", json::array())) {
      const std::string key = also.at("key"), what = also.at("name");
      const double least = also.at("min_mm").get<double>();
      if (!panel.contains(key) || !panel.at(key).is_number())
        out.push_back(what + "が分かりません（" + where + "(い)欄）");
      else if (panel.at(key).get<double>() < least - 1e-9)
        out.push_back(what + " " + num(panel.at(key).get<double>()) + " mm は" + where + "(い)欄の " + num(least) + " mm 以上に足りません");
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
