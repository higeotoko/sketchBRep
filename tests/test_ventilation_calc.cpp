// A2-6 (docs/lanes/vent3.md): 換気能力の計算書. The fans' P-Q points and the losses of their way given on a room (and
// so on every room of its ventilation unit), compared as MLIT's answer to the notice's public comments has it: a
// ducted fan's static pressure at its design airflow against the sum of the losses, a wall fan's airflow at 0 Pa
// against its design airflow, the design airflows against Σ Vr. Comparisons of what was given, never a pass.
#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VentilationCalc.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {

// An 8000 x 6000 storey cut in two at x = 4000: 居間 (west) and 寝室 (east), 24 m² each, ceiling 2400:
// Vr = 0.5 × 24 × 2.4 = 28.8 m³/h each, 57.6 for the two.
struct VentilationCalc : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string living, bedroom;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}});
    living = ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}})["id"];
    bedroom = ok("create_room", {{"at", {6000, 3000}}, {"name", "寝室"}})["id"];
  }
  // Both 居室 on one unit 「24時間換気」, 第三種, ceiling 2400.
  void oneUnit(const std::string& method = "type3") {
    for (const std::string& id : {living, bedroom}) {
      ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
      ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
      ok("set_room_ventilation", {{"id", id}, {"fan_unit", "24時間換気"}});
    }
    ok("set_room_ventilation", {{"id", living}, {"method", method}, {"capacity", "calculated"}});
  }
  static json ductedFan(double flow, double terminalPa) {
    return {{"name", "浴室 排気"},
            {"role", "exhaust"},
            {"flow_m3h", flow},
            {"pq", {{0, 150}, {60, 110}, {120, 0}}},
            {"pq_source", "換気扇 型番 A の資料"},
            {"losses",
             {{{"kind", "straight"}, {"label", "φ100 直管"}, {"count", 6}, {"unit_pa", 2.5}, {"source", "ダクトの資料"}},
              {{"kind", "bend"}, {"label", "90° 曲がり"}, {"count", 3}, {"unit_pa", 5}, {"source", "ダクトの資料"}},
              {{"kind", "terminal"}, {"label", "屋外フード"}, {"count", 1}, {"unit_pa", terminalPa}, {"source", "フードの資料"}}}}};
  }
  json row(const std::string& item) {
    const json checks = ok("permit_checks", {{"stage", 3}});
    for (const json& r : checks["rows"])
      if (r["item"] == item) return r;
    return json();
  }
  json unit() {
    const json units = ok("ventilation_calc", {{"id", living}})["units"];
    EXPECT_EQ(units.size(), 1u) << units.dump();
    return units.empty() ? json() : units[0];
  }
};

}  // namespace

TEST_F(VentilationCalc, ReadsTheStaticPressureOnTheLinesBetweenThePoints) {
  const std::vector<std::pair<double, double>> pq{{120, 0}, {0, 150}, {60, 110}};  // any order
  EXPECT_DOUBLE_EQ(*sbr::doc::pqPressureAt(pq, 90), 55.0);
  EXPECT_DOUBLE_EQ(*sbr::doc::pqPressureAt(pq, 30), 130.0);
  EXPECT_DOUBLE_EQ(*sbr::doc::pqPressureAt(pq, 60), 110.0);
  EXPECT_FALSE(sbr::doc::pqPressureAt(pq, 130));  // beyond the points: not read
  EXPECT_FALSE(sbr::doc::pqPressureAt({}, 10));
  EXPECT_DOUBLE_EQ(*sbr::doc::pqOpenFlow(pq), 120.0);
  EXPECT_FALSE(sbr::doc::pqOpenFlow({{0, 150}, {60, 110}}));  // no 0 Pa point
}

TEST_F(VentilationCalc, NothingUntilACalculationIsAskedFor) {
  for (const std::string& id : {living, bedroom})
    ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
  EXPECT_TRUE(row("給気・排気能力の計算書").is_null());
  const auto table = sbr::doc::scheduleTable(modeler.document(), 16);
  EXPECT_FALSE(sbr::doc::tableHasContent(table, 16));
  // 「全圧力損失を考慮した計算」 chosen without the inputs: 未入力, to look at.
  oneUnit();
  const json r = row("給気・排気能力の計算書");
  ASSERT_FALSE(r.is_null());
  EXPECT_EQ(r["state"], "要確認");
  EXPECT_EQ(unit()["state"], "未入力");
  // lane persona4 (U-05): where a person enters it, not the AI's tool (it said 「AI では set_ventilation_calc」)
  EXPECT_NE(r["details"].get<std::string>().find("室のプロパティの「能力の計算…」"), std::string::npos) << r["details"];
  EXPECT_EQ(r["details"].get<std::string>().find("set_ventilation_calc"), std::string::npos) << r["details"];
}

TEST_F(VentilationCalc, ADuctedFanAgainstTheLossesOfItsWay) {
  oneUnit();
  const auto steps = modeler.history().undoCount();
  ok("set_ventilation_calc", {{"id", living}, {"fans", {ductedFan(60, 20)}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  // Kept on both rooms of the unit.
  ASSERT_TRUE(sbr::doc::ventilationCalcOf(modeler.document(), bedroom));
  EXPECT_EQ(sbr::doc::ventilationCalcOf(modeler.document(), bedroom)->fans.at(0).name, "浴室 排気");
  json u = unit();
  EXPECT_NEAR(u["required_m3h"].get<double>(), 57.6, 1e-6);
  const json fan = u["fans"][0];
  EXPECT_NEAR(fan["straight_pa"].get<double>(), 15.0, 1e-9);
  EXPECT_NEAR(fan["local_pa"].get<double>(), 35.0, 1e-9);  // 3 × 5 + 1 × 20
  EXPECT_NEAR(fan["loss_pa"].get<double>(), 50.0, 1e-9);
  EXPECT_NEAR(fan["fan_pa"].get<double>(), 110.0, 1e-9);
  EXPECT_EQ(fan["state"], "足りる");
  EXPECT_EQ(u["state"], "足りる");
  json r = row("給気・排気能力の計算書");
  EXPECT_EQ(r["state"], "参考値内");
  EXPECT_EQ(r["details"].get<std::string>().find("合格"), std::string::npos);
  // The calculation is the basis of 「給気・排気能力の確かめ方」 for the 居室 that chose it.
  const std::string capacity = row("給気・排気能力の確かめ方")["details"];
  EXPECT_NE(capacity.find("居間：全圧力損失を考慮した計算（換気能力の計算書）"), std::string::npos) << capacity;
  // The sheet: the unit, the fan, the parts item by item and their sum; its notes the law and the method's source.
  const auto table = sbr::doc::scheduleTable(modeler.document(), 16);
  ASSERT_TRUE(sbr::doc::tableHasContent(table, 16));
  EXPECT_EQ(table.title, "換気能力の計算書");
  bool losses = false, straight = false;
  for (const auto& line : table.rows) {
    losses = losses || (line[7] == "50.0" && line[8] == "110.0");
    straight = straight || (line[4].find("直管部") == 0 && line[5] == "6.00 m" && line[7] == "15.0");
  }
  EXPECT_TRUE(losses);
  EXPECT_TRUE(straight);
  std::string notes;
  for (const auto& n : table.notes) notes += n;
  EXPECT_NE(notes.find("告示第274号 第1 一"), std::string::npos);
  EXPECT_NE(notes.find("pubcomk137"), std::string::npos);
  EXPECT_NE(notes.find("本文にありません"), std::string::npos);
  // More loss at the terminal: 130 Pa > 110 Pa.
  ok("set_ventilation_calc", {{"id", bedroom}, {"fans", {ductedFan(60, 100)}}});
  u = unit();
  EXPECT_EQ(u["fans"][0]["state"], "不足");
  EXPECT_EQ(u["state"], "不足");
  r = row("給気・排気能力の計算書");
  EXPECT_EQ(r["state"], "参考値を外れる");
  EXPECT_FALSE(r["targets"].empty());
  // Less airflow than Σ Vr: 50 < 57.6, even when the fan is enough for its way.
  ok("set_ventilation_calc", {{"id", living}, {"fans", {ductedFan(50, 20)}}});
  u = unit();
  EXPECT_EQ(u["fans"][0]["state"], "足りる");
  EXPECT_EQ(u["state"], "不足");
  EXPECT_NE(u["text"].get<std::string>().find("足りません"), std::string::npos);
  // Undo takes the last one back.
  modeler.undo();
  EXPECT_NEAR(unit()["fans"][0]["flow_m3h"].get<double>(), 60.0, 1e-9);
}

TEST_F(VentilationCalc, AFanWithoutADuctByItsAirflowAtZeroPascal) {
  oneUnit();
  json fan{{"name", "壁付け換気扇"}, {"role", "exhaust"}, {"flow_m3h", 60}, {"ducted", false},
           {"pq", {{0, 40}, {80, 0}}}, {"pq_source", "換気扇 型番 B の資料"}};
  ok("set_ventilation_calc", {{"id", living}, {"fans", {fan}}});
  json f = unit()["fans"][0];
  EXPECT_NEAR(f["open_flow_m3h"].get<double>(), 80.0, 1e-9);
  EXPECT_EQ(f["state"], "足りる");
  // No 0 Pa point: not evaluated.
  fan["pq"] = {{0, 40}, {60, 10}};
  ok("set_ventilation_calc", {{"id", living}, {"fans", {fan}}});
  f = unit()["fans"][0];
  EXPECT_EQ(f["state"], "未評価");
  EXPECT_EQ(unit()["state"], "未評価");
  // No source of the P-Q: not evaluated either.
  fan["pq"] = {{0, 40}, {80, 0}};
  fan.erase("pq_source");
  ok("set_ventilation_calc", {{"id", living}, {"fans", {fan}}});
  EXPECT_EQ(unit()["fans"][0]["state"], "未評価");
  // A wall fan with a bend is refused (建研 付録 B.2: its wall pipe and outdoor terminal only; docs/lanes/rules-struct);
  // nothing changes.
  const auto steps = modeler.history().undoCount();
  fan["losses"] = {{{"kind", "bend"}, {"count", 1}, {"unit_pa", 1}}};
  EXPECT_FALSE(call("set_ventilation_calc", {{"id", living}, {"fans", {fan}}}).value("ok", true));
  EXPECT_EQ(modeler.history().undoCount(), steps);
}

TEST_F(VentilationCalc, WrongValuesAreRefusedAndAnEmptyListTakesItAway) {
  oneUnit();
  ok("set_ventilation_calc", {{"id", living}, {"fans", {ductedFan(60, 20)}}});
  const auto steps = modeler.history().undoCount();
  for (const json& wrong : {json{{"role", "fan"}}, json{{"flow_m3h", -1}}, json{{"pq", {{10, -1}}}},
                            json{{"pq", {{10, 1}, {10, 2}}}}, json{{"name", ""}},
                            json{{"losses", {{{"kind", "pipe"}, {"count", 1}, {"unit_pa", 1}}}}},
                            json{{"losses", {{{"kind", "bend"}, {"count", 0}, {"unit_pa", 1}}}}}}) {
    json fan = ductedFan(60, 20);
    fan.update(wrong);
    EXPECT_FALSE(call("set_ventilation_calc", {{"id", living}, {"fans", {fan}}}).value("ok", true)) << wrong.dump();
  }
  EXPECT_EQ(modeler.history().undoCount(), steps);
  EXPECT_FALSE(call("set_ventilation_calc", {{"id", "nothing"}, {"fans", json::array()}}).value("ok", true));
  ok("set_ventilation_calc", {{"id", bedroom}, {"fans", json::array()}});
  EXPECT_FALSE(sbr::doc::ventilationCalcOf(modeler.document(), living));
  EXPECT_FALSE(sbr::doc::ventilationCalcOf(modeler.document(), bedroom));
  EXPECT_EQ(unit()["state"], "未入力");  // the capacity is still to be calculated
}

TEST_F(VentilationCalc, TheKindDecidesWhichFansCarryTheAirflow) {
  oneUnit("type1");
  json exhaust = ductedFan(60, 20);
  ok("set_ventilation_calc", {{"id", living}, {"fans", {exhaust}}});
  EXPECT_EQ(unit()["state"], "未評価");  // 第一種 without a supply fan
  EXPECT_NE(unit()["text"].get<std::string>().find("給気機がありません"), std::string::npos);
  json supply = ductedFan(60, 20);
  supply["name"] = "給気";
  supply["role"] = "supply";
  ok("set_ventilation_calc", {{"id", living}, {"fans", {exhaust, supply}}});
  EXPECT_EQ(unit()["state"], "足りる");
  // The effective airflow given on the rooms above what was worked out: to look at.
  ok("set_room_ventilation", {{"id", living}, {"fan_m3h", 200}});
  EXPECT_EQ(unit()["state"], "要確認");
  EXPECT_EQ(row("給気・排気能力の計算書")["state"], "要確認");
}

TEST_F(VentilationCalc, TheSheetGoesToTheDrawingSetAndExportSchedule) {
  {  // No calculation asked for: no sheet.
    const auto set = sbr::doc::drawingSet(modeler.document(), {});
    ASSERT_TRUE(set);
    for (const auto& n : set->names) EXPECT_EQ(n.find("換気能力の計算書"), std::string::npos) << n;
  }
  oneUnit();
  // A calculation given: the sheet is in the set.
  ok("set_ventilation_calc", {{"id", living}, {"fans", {ductedFan(60, 20)}}});
  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set);
  bool found = false;
  for (const auto& n : set->names) found = found || n.find("換気能力の計算書") != std::string::npos;
  EXPECT_TRUE(found);
  const std::string path = (std::filesystem::path(::testing::TempDir()) / "ventilation_capacity.dxf").u8string();
  const json r = ok("export_schedule", {{"replace", true}, {"path", path}, {"table", "ventilation_capacity"}});
  EXPECT_GT(r["rows"].get<int>(), 3);
  EXPECT_TRUE(std::filesystem::exists(std::filesystem::u8path(path)));
  // Saved and read back.
  const std::string file = (std::filesystem::path(::testing::TempDir()) / "ventilation_calc.sbr").u8string();
  ASSERT_TRUE(modeler.save(file));
  sbr::doc::Modeler loaded;
  ASSERT_TRUE(loaded.load(file));
  ASSERT_TRUE(sbr::doc::ventilationCalcOf(loaded.document(), living));
  EXPECT_EQ(sbr::doc::ventilationCalcOf(loaded.document(), living)->fans.at(0).losses.size(), 3u);
}
