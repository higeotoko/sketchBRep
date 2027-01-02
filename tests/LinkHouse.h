// Lane link1 (docs/lanes/structurecalc.md): a two-storey timber house made up here (8 x 6 bays of 910 mm, a gable roof, 構造用合板 walls on
// the four sides, a べた基礎) for the tests of the chapters joined (core and screen). Not a real building; every value that is no
// law's is a made-up one, told so in its source.
#pragma once

#include <functional>
#include <initializer_list>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>

#include "sbr/doc/Modeler.h"

namespace sbr::test {
inline constexpr const char* kLinkSource = "計算テストの仮の値（実建物ではない）";
using LinkCall = std::function<nlohmann::json(const std::string&, nlohmann::json)>;

// The model and the wall calculation; none of the inputs the chapters ask for. `strong` (lane struct1): one more line of columns inside, deeper
// rafters, thicker foundation bars and longer walls downstairs, so that with every input given no ratio is over 1.
inline void linkHouse(doc::Modeler& m, const LinkCall& call, bool strong = false) {
  using nlohmann::json;
  constexpr double M = 910;
  const auto revision = [&] { return m.history().revision(); };
  json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2},
                       {"interior_sills", json::array({{{"from", {4, 0}}, {"to", {4, 6}}}, {{"from", {0, 3}}, {"to", {4, 3}}}})}};
  if (strong) {
    inputs["interior_sills"].push_back({{"from", {4, 3}}, {"to", {8, 3}}});
    inputs["sections"] = {{"rafter", "TIMBER-45x105"}};
  }
  const json first = call("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", revision()}});
  const auto level = [&](const char* key) {
    for (const auto& l : m.levels())
      if (l.id == first.at("levels").at(key).get<std::string>()) return l.elevation;
    return 0.0;
  };
  const double fl1 = level("first_fl"), fl2 = level("second_fl"), eave = level("eave_top");
  const json outline = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}}), ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
  const std::string roof = call("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
  call("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  call("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
  call("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
  const json frame = call("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", revision()}});
  const json bars = strong ? json{{"bar", "D16"}, {"count", 3}} : json{{"bar", "D13"}, {"count", 2}};  // (docs/406 その 41: one span between the crossing foundation beams)
  const json rebar = {{"top", bars}, {"bottom", bars}, {"vertical", {{"bar", "D10"}, {"pitch", 200}, {"hook", true}}},
                      {"slab", {{"bar", "D13"}, {"pitch", 200}}}, {"grade", "SD295A"}, {"concrete_fc", 21}, {"cover_stem", 40}, {"cover_base", 60}};
  call("generate_foundation", {{"inputs", {{"frame", frame.at("frame")}, {"type", "mat"}, {"rebar", rebar}}}, {"preview", false}, {"expected_revision", revision()}});
  const auto floor = [](const char* id) {
    return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 39.74}, {"weight_kn", 60}, {"wind_x_m2", 20}, {"wind_y_m2", 25},
                {"walls_complete", true}, {"plan", {{"x", {0, 8 * M}}, {"y", {0, 6 * M}}}}};
  };
  json walls = json::array();
  const auto wall = [&](const std::string& id, const char* storey, const char* direction, json start, json end, double height) {
    walls.push_back({{"id", id}, {"floor", storey}, {"direction", direction}, {"spec", "plywood_n50_150"}, {"start", start}, {"end", end}, {"height_mm", height}, {"verified", true}});
  };
  for (const char* storey : {"1", "2"}) {
    const std::string s = storey;
    const double h = s == "1" ? 2944 : 2740, north = (strong && s == "1" ? 3 : 4) * M;
    wall("S" + s, storey, "X", {0, 0}, {2 * M, 0}, h), wall("T" + s, storey, "X", {6 * M, 0}, {8 * M, 0}, h);
    wall("N" + s, storey, "X", {0, 6 * M}, {2 * M, 6 * M}, h), wall("M" + s, storey, "X", {6 * M, 6 * M}, {8 * M, 6 * M}, h);
    wall("W" + s, storey, "Y", {0, 0}, {0, 2 * M}, h), wall("V" + s, storey, "Y", {0, north}, {0, 6 * M}, h);
    wall("E" + s, storey, "Y", {8 * M, 0}, {8 * M, 2 * M}, h), wall("F" + s, storey, "Y", {8 * M, north}, {8 * M, 6 * M}, h);
  }
  call("set_wall_calculation", {{"inputs", {{"height_m", 7.4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kLinkSource},
                                            {"floors", {floor("1"), floor("2")}}, {"walls", walls}}}});
}

// The wall lines' inputs (the command takes them whole); `storeys`: the person's own values by floor.
inline nlohmann::json linkWallInputs(nlohmann::json storeys = nlohmann::json::object()) {
  nlohmann::json all = {{"drift", {{"board_brace", 100}, {"source", kLinkSource}}}, {"upper_on_posts", {{"checked", true}, {"basis", kLinkSource}}}};
  if (!storeys.empty()) all["storeys"] = std::move(storeys);
  return all;
}

// What the first chapters ask for: the weights, the site's Z and V0, the ground's 粗度区分, the walls' drift.
inline void linkLoads(const LinkCall& call) {
  using nlohmann::json;
  call("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}, {"floor_upper", {{"row", "floor_board"}}}, {"purlin", {{"row", "purlin_2m"}}},
                                      {"floor_beam_upper", {{"row", "floor_beam_4m"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kLinkSource}}}}}});
  const std::string site = call("create_polygon", {{"points", {{-9000, -9000, 0}, {20000, -9000, 0}, {20000, 20000, 0}, {-9000, 20000, 0}}}}).at("id");
  call("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
  call("set_project_outline", {{"items", {{"address", "横浜市青葉区架空町8番1"}}}});
  call("set_site_region", {{"accept", {"seismic_z", "wind_v0"}}});
  call("set_seismic_inputs", {{"soft_ground", false}, {"soil", {{"type", 2}, {"source", kLinkSource}}}, {"heavy_snow", {{"is", false}, {"source", kLinkSource}}}, {"others", {{"roof_frame", {{"value", 5000}, {"source", kLinkSource}}}}}});
  call("set_wind_load", {{"roughness", "III"}, {"source", kLinkSource}});
  call("set_wall_line_inputs", {{"inputs", linkWallInputs()}});
  call("set_column_post_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", kLinkSource}}}, {"column_timber", {{"row", "ungraded/sugi"}}}});
}

// Lane struct1: everything the other chapters ask for (made-up strengths of metals and nails, told so in their source), after linkLoads.
inline void linkEverything(const LinkCall& call) {
  using nlohmann::json;
  const auto src = [](json j) {
    j["source"] = kLinkSource;
    return j;
  };
  call("other_laws", {{"set", {{"scope", {{"use", "detached"}, {"method", "timber_frame"}, {"hazard", "none"}}}}}});
  call("set_beam_timber", {{"roles", {{"default", {{"row", "machine/beimatsu/E110"}}}}}});
  // For its 構造計算書: what the 計算書's first chapters and its 使用構造材料一覧表 tell (made up, as the address is; the timbers those of the inputs).
  call("set_project_outline", {{"items", {{"project_name", "確認用の家（架空）"}, {"main_use", "一戸建ての住宅"}, {"work_kind", "new"}, {"structure", "木造（軸組工法）"}, {"structural_method", "calculation"},
                                          {"form_designer_name", "架空 太郎"}}}});
  json timbers = json::array({{{"role", "default"}, {"material", "スギ"}, {"grade", "無等級材"}, {"source", kLinkSource}}, {{"role", "sill"}, {"material", "ヒノキ"}, {"grade", "機械等級区分 E90"}, {"source", kLinkSource}}});
  for (const char* role : {"rim_beam", "floor_beam", "eave_beam", "roof_beam", "purlin", "ridge", "rafter"}) timbers.push_back({{"role", role}, {"material", "ベイマツ"}, {"grade", "機械等級区分 E110"}, {"source", kLinkSource}});
  timbers.push_back({{"role", "floor_sheathing"}, {"material", "構造用合板"}, {"grade", "JAS 特類2級"}, {"source", kLinkSource}});
  call("set_structural_materials", {{"items", timbers}});
  call("set_structural_specs", {{"underfloor_vent", "packing"}, {"source", kLinkSource}});
  json surfaces = json::object();
  const json planes = call("floor_diaphragm", json::object()), columns = call("column_n_values", json::object());
  for (const auto& s : planes.at("storeys"))
    for (const auto& one : s.at("surfaces")) surfaces[one.at("key").get<std::string>()] = one.at("kind") == "floor" ? json{{"row", "f5"}} : src({{"kn_m", 2.35}});
  call("set_floor_diaphragm", {{"surfaces", surfaces}, {"joints", {{"splice", src({{"ta_kn", 15}})}, {"end", src({{"ta_kn", 15}})}}}});
  json marks = json::array();
  for (const auto& c : columns.at("columns"))
    for (const char* end : {"head_key", "foot_key"})
      if (c.contains(end) && c.at(end).is_string()) marks.push_back({{"key", c.at(end)}, {"mark", "(ち)"}});
  call("set_column_joints", {{"items", marks}});
  json capacity = json::object(), bolts = json::object(), feet = json::object();
  for (const auto& [mark, kn] : std::initializer_list<std::pair<const char*, double>>{{"(い)", 0}, {"(ろ)", 3.4}, {"(は)", 5.1}, {"(に)", 7.5}, {"(ほ)", 8.5}, {"(へ)", 10}, {"(と)", 15}, {"(ち)", 20}, {"(り)", 25}, {"(ぬ)", 30}}) {
    capacity[mark] = src({{"ta_kn", kn}});
    if (kn > 0) feet[mark] = src({{"kn", kn}});
  }
  call("set_column_joint_check", {{"capacity", capacity}});
  for (const auto& [size, kn] : std::initializer_list<std::pair<const char*, double>>{{"M12", 9}, {"M16", 15}})
    bolts[size] = {{"steel", "ss400"}, {"embed_mm", 360}, {"hook", true}, {"shear_kn", kn}, {"shear_source", kLinkSource}, {"washer", {{"shape", "square"}, {"size_mm", 60}}}};
  call("set_sill_check", {{"sill", {{"timber", {{"row", "machine/hinoki/E90"}}}, {"counterbore", 1}, {"counterbore_source", kLinkSource}, {"hole_mm", {{"M12", 15}, {"M16", 19}}}}},
                          {"cone", src({{"per_root_fc", 0.19}})}, {"bolts", bolts}, {"joints", feet}});
  call("set_column_post_check", {{"tenon", src({{"area_mm2", 2700}})}});  // the sill's and the beams' Fcv: from their own timbers
  json forces = json::object(), sections = json::object(), hardware = json::object();
  const json none = {{"m_knm", 0}, {"q_kn", 0}};
  for (const char* role : {"rim_beam", "floor_beam", "eave_beam", "roof_beam", "beam", "girder", "purlin", "ridge"}) forces["role:" + std::string(role)] = src({{"w", none}, {"k", none}});
  call("set_member_check", {{"forces", forces}});
  for (const char* part : {"rafter", "purlin", "ridge", "eave_beam"}) sections[part] = src({{"factor", 0.8}});
  call("set_eave_check", {{"rafter_timber", {{"row", "machine/beimatsu/E110"}}}, {"joints", {{"all", src({{"n", 6000}, {"name", "仮の金物"}})}}}, {"roofing", {{"all", src({{"n_m2", 6000}})}}}, {"sections", sections}});
  for (const char* joint : {"beam", "through_column", "splice", "corner"}) hardware[joint] = src({{"hardware_kn", 25}});
  const json rests = src({{"down_mm", 0}});  // lane structmerge1: what windbeam1 asks for: the 根太・垂木・渡る梁 only rest on the beams, no bolts
  call("set_beam_detail", {{"notches", {{"beam_side", {{"across_mm", 15}, {"down_mm", 150}}}, {"post_top", {{"across_mm", 30}, {"down_mm", 90}}}, {"joist", rests}, {"rafter", rests}, {"crossing", rests}, {"bolt", src({{"diameter_mm", 0}})}}}, {"joints", hardware},
                           {"sag_section", src({{"other", 0.8}, {"both_and_post", {{"shallow", 0.7}, {"deep", 0.8}, {"depth_mm", 240}}}})}});
  call("set_wind_beam", {{"sag", {{"beam", src({{"value", 120}})}, {"column", src({{"value", 120}})}}}, {"strength", {{"beam_e", src({{"value", 9800}})}, {"column_e", src({{"value", 7000}})}}}});
  call("set_foundation_ground", {{"allowable_kn_m2", 50}, {"survey_method", "スクリューウエイト貫入試験"}, {"survey_date", "2026-12-01"}, {"soil", "粘性土（架空）"}, {"improvement", "なし"}, {"frost_depth_mm", 0}, {"source", kLinkSource}});
  call("set_ground_stress", {{"ground", {{"use", "given"}, {"given_short", src({{"kn_m2", 100}})}}}, {"loads", src({{"building_short_kn", 330}})}});
  call("set_foundation_pressure", {{"concrete_unit", src({{"kn_m3", 24}})}});  // the ground's short-term value: 地盤と材料's
  json openings = json::object();
  const json footing = call("foundation_beam_checks", json::object());
  for (const auto& b : footing.at("beams"))
    for (const auto& o : b.value("openings", json::array()))
      openings[o.at("key").get<std::string>()] = src({{"width_mm", 500}, {"depth_mm", 600}, {"top", {{"bar", "D16"}, {"count", 4}}}, {"bottom", {{"bar", "D16"}, {"count", 4}}}, {"top_face_mm", 80}, {"bottom_face_mm", 80}});
  call("set_foundation_beams", {{"openings", openings}});
  // Lane structaudit3: a column with no wall that the wind on the roof lifts needs its joints too.
  json lifted = json::array();
  const json pulled = call("column_joint_checks", json::object());
  for (const auto& c : pulled.at("columns"))
    for (const char* end : {"head", "foot"})
      if (const json& e = c.at("ends").at(end); e.contains("key") && !e.value("mark", json()).is_string()) lifted.push_back({{"key", e.at("key")}, {"mark", "(ち)"}});
  if (!lifted.empty()) call("set_column_joints", {{"items", lifted}});
}
}  // namespace sbr::test
