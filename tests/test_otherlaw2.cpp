// Lane otherlaw2 (docs/lanes/otherlaw2.md): a timber building that needs an allowable-stress calculation (建築基準法 第20条
// 第1項 第三号: 地上 3 階以上・延べ 300 m² 超; 第二号: 地上 4 階以上・高さ 16 m 超) is 「判定の範囲外」, and its structure
// rows (壁量・四分割・N値・柱の小径・横架材) say 参考 only, never OK or NG; a recorded structural calculation (its title,
// who made it, the date) makes them 「構造計算書による（入力どおり）」. One value the checks read: StructureRoute.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>

#include "ExampleHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitApplication.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {
// An example house as its script makes it (made once for the suite, opened by each test: ExampleHouse.h, lane perf4).
void example(doc::Modeler& m, const std::string& name) { test::exampleHouse(m, name); }

json ok(api::CommandApi& api, const std::string& tool, const json& args) {
  const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
  EXPECT_TRUE(r.value("ok", false)) << tool << ": " << r.dump().substr(0, 400);
  return r.value("result", json::object());
}
json scopeRow(const json& laws, const std::string& key) {
  for (const auto& q : laws.at("scope"))
    if (q.value("key", "") == key) return q;
  return json();
}
// The 照合 cells of the 壁量計算表 (scheduleTable 7) and its first note.
std::pair<std::set<std::string>, std::string> wallTableVerdicts(const doc::Document& document) {
  const draw::Table t = doc::scheduleTable(document, 7);
  std::set<std::string> cells;
  for (std::size_t c = 0; c < t.headers.size(); ++c)
    if (t.headers[c] == "照合")
      for (const auto& row : t.rows)
        if (c < row.size() && !row[c].empty()) cells.insert(row[c]);
  return {cells, t.notes.empty() ? std::string() : t.notes.front()};
}
const std::set<std::string> kVerdictStates = {"参考値内", "規定内", "規定外", "参考値を外れる"};

class OtherLaw2H : public testing::Test {
 protected:
  static void SetUpTestSuite() {
    modeler = new doc::Modeler;
    example(*modeler, "h");
  }
  static void TearDownTestSuite() {
    delete modeler;
    modeler = nullptr;
  }
  static doc::Modeler* modeler;
};
doc::Modeler* OtherLaw2H::modeler = nullptr;
}  // namespace

// 例題H (2 storeys, under 300 m²): the 壁量の道 as ever — the app's own words in the rows and the tables.
TEST_F(OtherLaw2H, ASmallHouseKeepsTheWallQuantityRoute) {
  api::CommandApi api(*modeler);
  const json laws = ok(api, "other_laws", json::object());
  ASSERT_TRUE(laws.contains("structure_route")) << laws.dump().substr(0, 300);
  EXPECT_EQ(laws.at("structure_route").value("route", ""), "wall_quantity");
  EXPECT_FALSE(laws.at("structure_route").value("needs_calculation", true));
  EXPECT_EQ(scopeRow(laws, "structure_scale").value("state", ""), "範囲内");
  const json stage7 = ok(api, "permit_checks", {{"stage", 7}});
  for (const auto& r : stage7.at("rows")) EXPECT_NE(r.value("item", ""), "構造の確かめ方（建築基準法 第20条）");
  const auto [cells, note] = wallTableVerdicts(modeler->document());
  EXPECT_FALSE(cells.empty());
  EXPECT_FALSE(cells.count("参考（範囲外）"));
}

// 地上 3 階 (the outline's 地上階数, as the person confirmed it): 法第20条第1項第三号 — 判定の範囲外; the stage 7 rows and the
// 横架材 rows of stage 8 say 参考, the 壁量計算表's 照合 says 参考（範囲外） with 法第20条 in its first note, check_structure's
// verdict is reference, check_drawing_set says check_scope_out (errors stay 0). Then 高さ 16.5 m: 第二号.
TEST_F(OtherLaw2H, ThreeStoreysNeedAnAllowableStressCalculation) {
  api::CommandApi api(*modeler);
  ok(api, "set_project_outline", {{"items", {{"form_building_above", "3"}}}});
  json laws = ok(api, "other_laws", json::object());
  ASSERT_TRUE(laws.contains("structure_route"));
  EXPECT_TRUE(laws.at("structure_route").value("needs_calculation", false));
  EXPECT_EQ(laws.at("structure_route").value("clause", ""), "第三号");
  EXPECT_EQ(scopeRow(laws, "structure_scale").value("state", ""), "判定の範囲外");
  EXPECT_EQ(laws.value("verdict", ""), "判定の範囲外");
  const json stage7 = ok(api, "permit_checks", {{"stage", 7}});
  ASSERT_FALSE(stage7.at("rows").empty());
  EXPECT_EQ(stage7.at("rows")[0].value("item", ""), "構造の確かめ方（建築基準法 第20条）");
  EXPECT_EQ(stage7.at("rows")[0].value("state", ""), "判定の範囲外");
  EXPECT_NE(stage7.at("rows")[0].value("details", "").find("第20条第1項第三号"), std::string::npos);
  for (std::size_t k = 1; k < stage7.at("rows").size(); ++k)
    EXPECT_EQ(stage7.at("rows")[k].value("state", ""), "参考") << stage7.at("rows")[k].dump().substr(0, 200);
  for (const auto& r : json(ok(api, "permit_checks", {{"stage", 8}}).at("rows")))
    if (r.value("item", "").find("横架材") != std::string::npos) EXPECT_EQ(r.value("state", ""), "参考") << r.dump().substr(0, 200);
  const auto [cells, note] = wallTableVerdicts(modeler->document());
  ASSERT_FALSE(cells.empty());
  EXPECT_EQ(cells, std::set<std::string>{"参考（範囲外）"});
  EXPECT_NE(note.find("建築基準法 第20条第1項第三号"), std::string::npos) << note;
  const json structure = ok(api, "check_structure", json::object());
  EXPECT_EQ(structure.at("verdict").value("status", ""), "reference");
  for (const auto& c : structure.at("checks")) {
    EXPECT_NE(c.value("status", ""), "pass") << c.dump().substr(0, 200);
    EXPECT_NE(c.value("status", ""), "fail") << c.dump().substr(0, 200);
  }
  const json check = ok(api, "check_drawing_set", {{"purpose", "submit"}});
  EXPECT_EQ(test::otherErrorsOfHouseH(check), std::vector<std::string>{});  // lane reviewfix1: review10 tells the example's own 根入れ
  bool out = false;
  for (const auto& f : check.at("model")) out = out || f.value("kind", "") == "check_scope_out";
  EXPECT_TRUE(out);
  ok(api, "set_project_outline", {{"items", {{"form_building_above", "2"}, {"form_building_height", "16.5"}}}});
  laws = ok(api, "other_laws", json::object());
  EXPECT_EQ(laws.at("structure_route").value("clause", ""), "第二号");
  ok(api, "set_project_outline", {{"items", {{"form_building_above", ""}, {"form_building_height", ""}}}});
  EXPECT_FALSE(ok(api, "other_laws", json::object()).at("structure_route").value("needs_calculation", true));
}

// The record of the attached calculation (title and who made it, from the engineer's book): the route becomes
// calculation_attached and every structure row says 構造計算書による（入力どおり）; the table's cells say 参考（構造計算書）.
// Without who made it, nothing changes. One undo step takes it away.
TEST_F(OtherLaw2H, ARecordedCalculationIsPrintedAsEntered) {
  api::CommandApi api(*modeler);
  ok(api, "set_project_outline", {{"items", {{"form_building_above", "3"}}}});
  const std::string before = modeler->document().settings().projectOutline;
  const json refused = json::parse(api.execute(
      json{{"command", "other_laws"}, {"args", {{"set", {{"structure_calc", {{"title", "構造計算書 第1号"}}}}}}}}.dump()));
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_EQ(modeler->document().settings().projectOutline, before);
  const json laws = ok(api, "other_laws", {{"set", {{"structure_calc", {{"title", "構造計算書（許容応力度計算）第1号"},
                                                                         {"by", "架空 構造設計者（構造設計一級建築士 第0000号）"},
                                                                         {"date", "2027-02-01"}}}}}});
  ASSERT_TRUE(laws.contains("structure_route"));
  EXPECT_EQ(laws.at("structure_route").value("route", ""), "calculation_attached");
  EXPECT_EQ(scopeRow(laws, "structure_scale").value("state", ""), "入力どおり");
  const json stage7 = ok(api, "permit_checks", {{"stage", 7}});
  EXPECT_EQ(stage7.at("rows")[0].value("state", ""), "構造計算書による（入力どおり）");
  EXPECT_NE(stage7.at("rows")[0].value("details", "").find("構造計算書（許容応力度計算）第1号"), std::string::npos);
  for (std::size_t k = 1; k < stage7.at("rows").size(); ++k) EXPECT_EQ(stage7.at("rows")[k].value("state", ""), "参考");
  const auto [cells, note] = wallTableVerdicts(modeler->document());
  EXPECT_EQ(cells, std::set<std::string>{"参考（構造計算書）"});
  EXPECT_NE(note.find("構造計算書による（入力どおり）"), std::string::npos) << note;
  ASSERT_TRUE(modeler->undo());
  EXPECT_EQ(modeler->document().settings().projectOutline, before);
  ASSERT_TRUE(modeler->undo());  // the 地上階数
}
