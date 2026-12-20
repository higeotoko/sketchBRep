// Lane persona4 (docs/lanes/persona4.md): the persona re-check's remainder (N2-01・U-05, N2-02, F-07, N4-01, 法第52条第2項).
#include <gtest/gtest.h>

#include <filesystem>
#include <gp_Dir.hxx>
#include <fstream>
#include <functional>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Overlays.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/Zoning.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
json lookup(const json& saved, const std::string& path) {
  std::stringstream in(path);
  std::string part;
  std::getline(in, part, '.');
  json v = saved.at(part);
  while (std::getline(in, part, '.')) v = v.is_array() ? json(v.at(std::stoul(part))) : json(v.at(part));
  return v;
}
json substitute(const json& v, const json& saved) {
  if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') return lookup(saved, v.get<std::string>().substr(1));
  if (v.is_array()) {
    json out = json::array();
    for (const auto& x : v) out.push_back(substitute(x, saved));
    return out;
  }
  if (v.is_object()) {
    json out = json::object();
    for (const auto& [k, x] : v.items()) out[k] = substitute(x, saved);
    return out;
  }
  return v;
}
// An example house as its script makes it (tools/examples/example_*_calls.json through the command API; the drawing,
// export and check steps skipped), as test_bugfix1_examples.cpp makes it.
void example(doc::Modeler& m, const std::string& name) {
  static const std::set<std::string> skippedNames = {"save", "save_copy", "open", "select", "set_view", "preview", "permit_checks",
                                                     "check_drawing_set", "check_frame", "check_structure", "check_foundation",
                                                     "check_wall_quantity", "column_n_values", "take_off", "area_table"};
  const std::filesystem::path path = std::filesystem::path(SBR_SOURCE_DIR) / "tools" / "examples" / ("example_" + name + "_calls.json");
  std::ifstream file(path, std::ios::binary);
  ASSERT_TRUE(file) << path.string();
  const json calls = json::parse(file);
  api::CommandApi api(m);
  json saved = json::object();
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    bool skip = skippedNames.count(tool) > 0;
    for (const char* p : {"ui_", "export_", "capture_", "render_", "send_"}) skip = skip || tool.rfind(p, 0) == 0;
    if (skip) continue;
    json args;
    try {
      args = substitute(c.value("args", json::object()), saved);
    } catch (const std::exception&) {
      continue;
    }
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
    if (!r.value("ok", false)) continue;
    if (c.contains("save")) saved[c.at("save").get<std::string>()] = r.value("result", json());
  }
}

// What a person reading the papers or the screen should not meet (U-05): the AI's tool names, JSON, the repository's files.
struct Leaks {
  std::set<std::string> tools;
  explicit Leaks(doc::Modeler& m) {
    const json schema = json::parse(api::CommandApi(m).schemaJson(), nullptr, false);
    std::function<void(const json&)> walk = [&](const json& v) {
      if (v.is_object()) {
        for (const auto& [k, x] : v.items()) {
          if ((k == "name" || k == "command") && x.is_string() && x.get<std::string>().find('_') != std::string::npos) tools.insert(x.get<std::string>());
          walk(x);
        }
      } else if (v.is_array()) {
        for (const auto& x : v) walk(x);
      }
    };
    walk(schema);
  }
  // "" when clean; else what it is and the words round it.
  std::string of(const std::string& text) const {
    const auto around = [&](std::size_t at) {
      const std::size_t from = at > 90 ? at - 90 : 0;
      return "…" + text.substr(from, 200) + "…";
    };
    static const std::regex path(R"((^|[^A-Za-z0-9])(docs|tools|assets|src|tests)/|[A-Za-z0-9_]\.(md|cpp|py|sbr)\b)");
    static const std::regex jsonText(R"(\{"|":\s*[\[\{"0-9tfn])");
    std::smatch m;
    if (std::regex_search(text, m, path)) return "a file: " + around(static_cast<std::size_t>(m.position()));
    if (std::regex_search(text, m, jsonText)) return "JSON: " + around(static_cast<std::size_t>(m.position()));
    static const std::regex word(R"([a-z][a-z0-9]*(_[a-z0-9]+)+)");
    for (std::sregex_iterator it(text.begin(), text.end(), word), end; it != end; ++it) {
      const auto at = static_cast<std::size_t>(it->position());
      const bool inWord = (at > 0 && (std::isalnum(static_cast<unsigned char>(text[at - 1])) || text[at - 1] == '/' || text[at - 1] == '.'));
      if (!inWord && tools.count(it->str())) return "the tool " + it->str() + ": " + around(at);
    }
    return std::string();
  }
};

std::string strings(const json& v, const Leaks& leaks) {
  std::string out;
  if (v.is_string()) {
    if (const auto why = leaks.of(v.get<std::string>()); !why.empty()) out += why + "\n";
  } else if (v.is_object()) {
    for (const auto& [k, x] : v.items()) out += strings(x, leaks);
  } else if (v.is_array()) {
    for (const auto& x : v) out += strings(x, leaks);
  }
  return out;
}

class Persona4Examples : public testing::TestWithParam<const char*> {};
}  // namespace

// N2-01・U-05: every word of every sheet, the 工程 rows (permit_checks) and the set's check (the screens show them) is
// free of the AI's tool names, JSON and the repository's file places; on two 準防火 example houses (F, N).
TEST_P(Persona4Examples, NoToolNamesJsonOrFilesOnThePapersOrTheScreens) {
  doc::Modeler m;
  example(m, GetParam());
  const Leaks leaks(m);
  ASSERT_GT(leaks.tools.size(), 100u);
  std::string found;
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  for (std::size_t i = 0; i < set->sheets.size(); ++i) {
    for (const auto& item : set->sheets[i].items)
      if (const auto why = leaks.of(item.text); !why.empty()) found += set->names[i] + "：" + why + "\n";
    for (const auto& n : set->sheets[i].notes)
      if (const auto why = leaks.of(n); !why.empty()) found += set->names[i] + "（注）：" + why + "\n";
  }
  // the stages' rows as the 工程 panel shows them
  for (int stage = 1; stage <= 12; ++stage)
    for (const doc::PermitCheck& c : doc::permitChecks(m.document(), stage))
      for (const std::string& words : {c.item, c.state, c.details})
        if (const auto why = leaks.of(words); !why.empty()) found += "工程 " + std::to_string(stage) + "：" + why + "\n";
  // the set's check (the drawing hub lists its findings)
  api::CommandApi api(m);
  const json r = json::parse(api.execute(json{{"command", "check_drawing_set"}, {"args", json::object()}}.dump()));
  EXPECT_TRUE(r.value("ok", false));
  json words = json::array();
  for (const auto& s : r.value("result", json::object()).value("sheets", json::array()))
    for (const auto& f : s.value("findings", json::array())) words.push_back(f.value("text", ""));
  for (const auto& f : r.value("result", json::object()).value("model", json::array())) words.push_back(f.value("text", ""));
  found += strings(words, leaks);
  EXPECT_TRUE(found.empty()) << found;
}

INSTANTIATE_TEST_SUITE_P(Persona4, Persona4Examples, testing::Values("f", "n"));

// N2-01: the 延焼確認 table (A-19) of an opening in the 延焼のおそれのある部分 with no 防火設備 says so in the law's words, not
// with the AI's tool (「…開口の防火設備で入れる、set_opening_fire_equipment」 was printed on the application's sheet).
TEST(Persona4FireSheet, TheMissingEquipmentIsSaidWithoutTheTool) {
  doc::Modeler m;
  api::CommandApi api(m);
  const auto ok = [&](const char* command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", std::move(args)}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 400);
    return r.value("result", json::object());
  };
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(m.setProjectOutline({{"fire_zone", "quasi_fire"}}));
  const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {12000, 0, 0}, {12000, 10000, 0}, {0, 10000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {12000, 0, 0}}, {"width_m", 3}, {"source", "架空の道路台帳"}});
  const std::string host = ok("create_wall", {{"points", {{2000, 1000}, {8000, 1000}}}, {"height", 2700}, {"type", "exterior_siding"},
                                              {"outside", "right"}})["ids"][0];
  ok("place_openings", {{"host", host}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1000}, {"height", 1200}, {"sill", 800}});
  ok("set_opening_fittings", {{"host", host}, {"fitting", {{"type", "window"}}}});
  ok("set_fire_spread_conditions", {{"boundaries", json::array()}, {"parallel_road_confirmed", true}, {"source", "架空の測量図"}});
  const auto study = doc::fireSpreadStudy(m.document(), false, true);
  ASSERT_EQ(study.openings.size(), 1u);
  ASSERT_EQ(study.openings[0].status, doc::FireSpreadStudy::Status::EquipmentMissing);
  const Leaks leaks(m);
  const draw::Table table = doc::fireSpreadSheetTable(m.document(), study);
  std::string found, all;
  for (const auto& r : table.rows)
    for (const auto& cell : r) {
      all += cell + "｜";
      if (const auto why = leaks.of(cell); !why.empty()) found += why + "\n";
    }
  EXPECT_NE(all.find("防火設備が未入力（法第61条"), std::string::npos) << all;
  EXPECT_TRUE(found.empty()) << found;
}

namespace {
class Persona4 : public testing::Test {
 protected:
  doc::Modeler modeler;
  api::CommandApi api{modeler};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  static doc::PermitCheck row(const std::vector<doc::PermitCheck>& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.item == item) return r;
    return {};
  }
  // A 2-storey box 8 x 6 m with its floors (as test_persona3a's), and a 下屋 3 x 3 m added later on the east of the first
  // storey with its floor.
  void house() {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "RFL", 6000}}));
    const json rect = {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}};
    ok("create_wall", {{"points", rect}, {"thickness", 120}, {"height", 3000}, {"type", "exterior_siding"}});
    ok("create_wall", {{"points", rect}, {"thickness", 120}, {"height", 3000}, {"base", 3000}, {"type", "exterior_siding"}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 150}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 3000}, {"thickness", 200}});
    ok("create_room", {{"at", {4000, 3000}}, {"name", "居間"}});
    ok("create_room", {{"at", {4000, 3000}}, {"base", 3000}, {"name", "寝室"}});
    ok("create_wall", {{"points", {{8000, 0}, {11000, 0}, {11000, 3000}, {8000, 3000}}}, {"thickness", 120}, {"height", 2500},
                       {"type", "exterior_siding"}});
    ok("create_room", {{"at", {9500, 1500}}, {"name", "書斎"}});
    ok("create_slab", {{"outline", {{8000, 0}, {11000, 0}, {11000, 3000}, {8000, 3000}}}, {"top", 0}, {"thickness", 150}});
  }
  // A site 14 x 12 m round the house with a road on its south edge.
  void site(double roadWidthM, const std::string& kind = "法42条1項1号道路") {
    const std::string outline = ok("create_polygon", {{"points", {{-1500, -3000, 0}, {12500, -3000, 0}, {12500, 9000, 0}, {-1500, 9000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_site_road", {{"start", {-1500, -3000, 0}}, {"end", {12500, -3000, 0}}, {"width_m", roadWidthM}, {"kind", kind}, {"source", "架空の道路台帳"}});
  }
  std::vector<std::string> outlineRow(const std::string& name) {
    for (const auto& r : doc::zoningOutlineRows(modeler.document(), std::nullopt, std::nullopt))
      if (!r.empty() && r[0] == name) return r;
    return {};
  }
};
}  // namespace

// N2-02: a 準耐火建築物 (令第136条の2第二号イ, 主要構造部が令第107条の2) has its 外壁・軒裏 of 準耐火構造 written by the notice of
// 準耐火構造's methods, 告示1358号 (第1第3号 耐力壁の外壁・第4号 非耐力壁の外壁の延焼のおそれのある部分、第5第2号 軒裏), not by
// 1359号 (防火構造's, where 準耐火構造 is one of the ways). Another building (令第109条の3第二号: 外壁は防火構造) keeps 1359号.
TEST_F(Persona4, AQuasiFireproofBuildingsWallsAndEavesAreWrittenByNotice1358) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800},
                     {"type", "exterior_siding"}});
  ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}}}, {"top", 0}, {"thickness", 150}});
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  // the south wall in the 延焼のおそれのある部分 (a 4 m road on the site's south edge)
  const std::string outline = ok("create_polygon", {{"points", {{-1000, -1000, 0}, {7000, -1000, 0}, {7000, 6000, 0}, {-1000, 6000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {-1000, -1000, 0}}, {"end", {7000, -1000, 0}}, {"width_m", 4}, {"source", "架空の道路台帳"}});
  ok("set_fire_spread_conditions", {{"boundaries", json::array()}, {"parallel_road_confirmed", true}, {"source", "架空の測量図"}});
  ok("set_fire_envelope", {{"building", "b_107_2"}, {"wall", "w_qfr"}, {"eave", "e_qfr"}, {"roof", "r_qfr"}, {"source", "仕様書"}});
  // In a 防火地域 the 外壁・軒裏 rows defer to the building's row: its part-by-part comparison names the clauses.
  const auto building = row(doc::fireEnvelopeChecks(modeler.document()), "建築物の防火上の構造（令第136条の2）");
  EXPECT_NE(building.details.find("→ 入力：準耐火構造（告示1358号 第1第3号"), std::string::npos) << building.details;
  EXPECT_NE(building.details.find("→ 入力：準耐火構造（告示1358号 第5第2号）"), std::string::npos) << building.details;
  EXPECT_EQ(building.details.find("1359号 第1第1号イ"), std::string::npos) << building.details;
  EXPECT_EQ(building.details.find("1359号 第2第1号"), std::string::npos) << building.details;
  // the south elevation's words
  std::string words;
  for (const auto& l : doc::fireElevationLabels(modeler.document(), gp_Dir(0, -1, 0))) words += l.text + "｜";
  EXPECT_NE(words.find("延焼のおそれのある部分の外壁：準耐火構造 （告示1358号 第1第3号"), std::string::npos) << words;
  EXPECT_NE(words.find("延焼のおそれのある部分の軒裏：準耐火構造 （告示1358号 第5第2号）"), std::string::npos) << words;
  // another building (令第109条の3第二号: its outer walls 防火構造): 準耐火構造 as one of 防火構造's ways, 1359号
  ok("set_fire_envelope", {{"building", "b_109_3_2"}, {"wall", "w_qfr"}, {"eave", "e_qfr"}, {"roof", "r_noncomb"}, {"source", "仕様書"}});
  words.clear();
  for (const auto& l : doc::fireElevationLabels(modeler.document(), gp_Dir(0, -1, 0))) words += l.text + "｜";
  EXPECT_NE(words.find("告示1359号 第1第1号イ"), std::string::npos) << words;
}

// F-07: the 用途地域 is given in the 計画概要 (use_district, one of the 13 and 指定なし) and written on A-02; the 高さ制限の条件's
// own (the heights are measured by it) comes first, a different one is said.
TEST_F(Persona4, TheUseDistrictIsGivenAndWritten) {
  EXPECT_EQ(outlineRow("用途地域・高度地区・風致").at(1).rfind("未入力", 0), 0u);
  ok("set_project_outline", {{"items", {{"use_district", "low_1"}}}});
  EXPECT_EQ(outlineRow("用途地域・高度地区・風致").at(1).rfind("第一種低層住居専用地域", 0), 0u) << outlineRow("用途地域・高度地区・風致").at(1);
  EXPECT_FALSE(call("set_project_outline", {{"items", {{"use_district", "low_3"}}}}).value("ok", true));
  bool listed = false;
  for (const auto& item : doc::projectOutlineFields())
    if (item.key == "use_district") listed = item.choices.size() == 14;
  EXPECT_TRUE(listed) << "the 計画概要 window lists it with its 14 choices";
  house();
  site(6.0);
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  const auto both = outlineRow("用途地域・高度地区・風致");
  EXPECT_EQ(both.at(1).rfind("第一種住居地域", 0), 0u) << both.at(1);
  EXPECT_NE(both.at(2).find("計画概要の用途地域（第一種低層住居専用地域）と違います"), std::string::npos) << both.at(2);
}

// N4-01: the 重ねて見せる 壁量 of inputs older than the model (input_differs: stage 7 says 要確認) is not graded 余裕あり: grey,
// with the reason.
TEST_F(Persona4, OldWallQuantityInputsAreNotGradedAmple) {
  house();
  const json floors = {{{"id", "1"}, {"name", "1FL"}, {"area_m2", 48.0}, {"weight_kn", 300}},
                       {{"id", "2"}, {"name", "2FL"}, {"area_m2", 48.0}, {"weight_kn", 150}}};
  json inputs = {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                 {"floors", floors}, {"walls", json::array()}};
  ok("set_wall_calculation", {{"inputs", inputs}});
  const auto graded = [&](const char* group, const std::string& floor) {
    std::vector<doc::OverlayItem> out;
    for (const auto& i : doc::overlayOf(modeler.document(), "walls").items)
      if (i.group == group && i.label.rfind(floor + " ", 0) == 0) out.push_back(i);
    return out;
  };
  ASSERT_FALSE(graded("壁量", "1").empty());
  for (const auto& i : graded("壁量", "1")) {
    EXPECT_EQ(i.grading.least, "unknown") << i.label << " " << i.detail;
    EXPECT_FALSE(i.usage) << i.label;
    EXPECT_NE(i.detail.find("入力がモデルと違います"), std::string::npos) << i.detail;
  }
  for (const auto& i : graded("四分割", "1")) EXPECT_EQ(i.grading.least, "unknown") << i.label << " " << i.detail;
  // the second storey's inputs agree with the model: nothing said of them
  for (const auto& i : graded("壁量", "2")) EXPECT_EQ(i.detail.find("入力がモデルと違います"), std::string::npos) << i.label << " " << i.detail;
  // given again as the model is: not said any more
  inputs["floors"][0]["area_m2"] = 57.0;
  ok("set_wall_calculation", {{"inputs", inputs}});
  for (const auto& i : graded("壁量", "1")) EXPECT_EQ(i.detail.find("入力がモデルと違います"), std::string::npos) << i.label << " " << i.detail;
}

// 法第52条第2項 (e-Gov 法令検索 建築基準法、令和8年法律第23号の改正 2026-11-24 施行の版、2026-12-20 取得): a 前面道路 under 12 m
// (the widest when two or more) limits the 容積率 to its width in metres times 4/10 (第一号 低層住居専用・田園住居、第二号 中高層住居
// 専用・住居・準住居) or 6/10 (第三号 その他); the smaller of that and the 指定容積率 is the one compared.
TEST_F(Persona4, TheFrontRoadsWidthLimitsTheFloorAreaRatio) {
  house();
  site(4.0);
  ok("set_project_outline", {{"items", {{"designated_far", "200"}, {"designated_coverage", "60"}}}});
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  auto r = doc::roadFloorAreaRatio(modeler.document());
  ASSERT_TRUE(r.applies) << r.note;
  EXPECT_DOUBLE_EQ(r.widthM, 4.0);
  EXPECT_DOUBLE_EQ(r.coefficient, 0.4);
  EXPECT_DOUBLE_EQ(r.percent, 160.0);
  EXPECT_NE(r.note.find("第52条第2項第一号"), std::string::npos) << r.note;
  // the A-02 row compares against the smaller (160 %, not 200 %) and names it
  auto ratio = outlineRow("建蔽率／容積率（計画と指定）");
  ASSERT_EQ(ratio.size(), 3u);
  EXPECT_NE(ratio[1].find("160 %"), std::string::npos) << ratio[1];
  EXPECT_NE(ratio[2].find("法第52条第2項"), std::string::npos) << ratio[2];
  // and a row of stage 2 (the site's conditions)
  const auto stage = row(doc::permitElevationChecks(modeler.document()), "容積率（前面道路の幅員：法第52条第2項）");
  EXPECT_EQ(stage.state, "参考値内") << stage.details;
  EXPECT_NE(stage.details.find("4.00 m × 4/10 ＝ 160 %"), std::string::npos) << stage.details;
  // 第三号 (近隣商業地域): 6/10
  ok("set_site_height_conditions", {{"zone", "neighborhood_commercial"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  EXPECT_DOUBLE_EQ(doc::roadFloorAreaRatio(modeler.document()).coefficient, 0.6);
  // a road of 12 m or more: the paragraph is not applied
  modeler.undo();
  ok("set_site_road", {{"start", {-1500, -3000, 0}}, {"end", {12500, -3000, 0}}, {"width_m", 12.0}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  EXPECT_FALSE(doc::roadFloorAreaRatio(modeler.document()).applies);
  // a 2項道路 narrower than 4 m: its line 2 m from the centre is the road's boundary (法第42条第2項): 4 m
  ok("set_site_road", {{"start", {-1500, -3000, 0}}, {"end", {12500, -3000, 0}}, {"width_m", 3.0}, {"kind", "法42条2項道路"}, {"source", "架空の道路台帳"}});
  r = doc::roadFloorAreaRatio(modeler.document());
  EXPECT_DOUBLE_EQ(r.widthM, 4.0) << r.note;
  // the width not given: 未入力, not 合格
  ok("set_site_road", {{"start", {-1500, -3000, 0}}, {"end", {12500, -3000, 0}}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  EXPECT_EQ(row(doc::permitElevationChecks(modeler.document()), "容積率（前面道路の幅員：法第52条第2項）").state, "未入力");
}

// U-05: the AI's way taken out of a row's words, the person's way and the sentences kept whole.
TEST(Persona4Words, ToolHintsAreTakenOut) {
  using doc::withoutToolHints;
  EXPECT_EQ(withoutToolHints("窓を選んで入れます（AI では set_opening_daylight）。次の文"), "窓を選んで入れます。次の文");
  EXPECT_EQ(withoutToolHints("（木造の壁量の窓で入れます。AI は set_wall_calculation の floors）"), "（木造の壁量の窓で入れます）");
  EXPECT_EQ(withoutToolHints("（室のプロパティの「能力の計算…」、AI では set_ventilation_calc）。"), "（室のプロパティの「能力の計算…」）。");
  EXPECT_EQ(withoutToolHints("表の窓で出します。AI は export_schedule の ventilation。入力は室で"), "表の窓で出します。入力は室で");
  EXPECT_EQ(withoutToolHints("「換気能力の計算書」、AI では export_schedule の ventilation_capacity。入力は室で"), "「換気能力の計算書」。入力は室で");
  EXPECT_EQ(withoutToolHints("前（AI は list_sections（timber））後"), "前後");
  EXPECT_EQ(withoutToolHints("一行目。AI は set_x\n二行目"), "一行目。\n二行目");
  EXPECT_EQ(withoutToolHints("AI の入力はありません"), "AI の入力はありません") << "not a hint";
}
