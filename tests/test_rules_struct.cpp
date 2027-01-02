// docs/lanes/rules-struct: A1-3 (告示1460号 表一・表二の「構造用合板等」の行 = 今の告示1100号 別表第二 (四)項・(五)項) and
// A2-6 (P-Q と経路の抵抗の交点＝運転点、壁付けの屋外端末の損失。建研 第五章 換気設備 Ver.07 付録 B・D), in a file of their own.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <cmath>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VentilationCalc.h"

using namespace sbr;
using nlohmann::json;

namespace {
using F = construction::JointTableFrame;

struct RulesStructJoint : testing::Test {
  doc::Modeler m;
  void frame() {
    const auto made = m.generateFrame(json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}}}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  static json floor(std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 13.25}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  }
  // A second-storey X wall (0,0)-(910,0) of the given specification, in a user table with a few more boards.
  json tableWayOf(const std::string& spec) {
    json table = json::parse(construction::wallTables());
    table["version"] = "rules-struct-test-v1";
    table["normative"] = "user";
    table["source"]["name"] = "計算テストの独自表（実の資料ではない）";
    const auto entry = [](const std::string& name, double ratio) {
      return json{{"name", name}, {"ratio", ratio}, {"brace", false}, {"conditions", "計算テスト"}};
    };
    table["entries"]["ply_37"] = entry("構造用合板9mm・CN50・外周75mm", 3.7);
    table["entries"]["mdf_25"] = entry("構造用MDF・N50・150mm以下", 2.5);
    table["entries"]["mdf_43"] = entry("構造用ＭＤＦ・N50・外周75mm", 4.3);
    table["entries"]["item_2"] = entry("自社の面材 A", 3.7);
    table["entries"]["item_2"]["table2_item"] = "2";
    table["entries"]["item_5"] = entry("自社の面材 B", 2.5);
    table["entries"]["item_5"]["table2_item"] = "5";
    table["entries"]["ply_double"] = entry("構造用合板・両面", 5.0);
    table["entries"]["ply_double_board"] = entry("構造用合板・両面（人の判断）", 5.0);
    table["entries"]["ply_double_board"]["joint_table"] = "board";
    table["entries"]["ply_unknown"] = entry("構造用合板・倍率は別表", 2.5);
    const json in{{"height_m", 6},
                  {"co_designated", false},
                  {"wind_coefficient_cm_m2", 50},
                  {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                  {"floors", {floor("1", 60), floor("2", 30)}},
                  {"walls", {{{"id", "w"}, {"floor", "2"}, {"direction", "X"}, {"spec", spec}, {"start", {0, 0}},
                              {"end", {910, 0}}, {"height_mm", 2700}, {"verified", true}}}},
                  {"table_snapshot", table}};
    const auto set = m.setWallCalculation(in.dump());
    EXPECT_TRUE(set) << set.message();
    return json::parse(*construction::columnNValues(m.document()));
  }
  static json column(const json& r, double x) {
    for (const auto& c : r["columns"])
      if (c["floor"] == "2階" && std::abs(c["at"][0].get<double>() - x) < 1 && std::abs(c["at"][1].get<double>()) < 1) return c;
    ADD_FAILURE() << x << " " << r.dump();
    return json();
  }
};
}  // namespace

// The rule itself: the item and the ratio decide; the name only with ratio 2.5; a person's joint_table stays.
TEST(RulesStruct, TheBoardRowIsItemsFourAndFiveOfTable2) {
  // Names with ratio 2.5: 構造用合板等 (構造用MDF too, (五)項).
  EXPECT_EQ(construction::jointTableSpec("構造用MDF・N50", "", 2.5, "").kind, F::Board);
  EXPECT_EQ(construction::jointTableSpec("構造用ＭＤＦ・N50", "", 2.5, "").kind, F::Board);
  EXPECT_EQ(construction::jointTableSpec("化粧ばり構造用合板", "", 2.5, "").kind, F::Board);
  // The high-ratio boards of 別表第二 (一)～(三) have no row: outside, with why.
  for (const double ratio : {3.7, 4.3}) {
    const auto s = construction::jointTableSpec("構造用合板9mm", "", ratio, "");
    EXPECT_FALSE(s.kind);
    EXPECT_TRUE(s.outside);
    EXPECT_NE(s.why.find("N値計算による"), std::string::npos) << s.why;
  }
  // No ratio: not decided (not outside).
  const auto none = construction::jointTableSpec("構造用合板", "", 0, "");
  EXPECT_FALSE(none.kind);
  EXPECT_FALSE(none.outside);
  EXPECT_NE(none.why.find("倍率が無い"), std::string::npos);
  // The item, when given, decides; its name does not matter.
  EXPECT_EQ(construction::jointTableSpec("自社の面材", "", 2.5, "4").kind, F::Board);
  EXPECT_EQ(construction::jointTableSpec("自社の面材", "", 2.5, "4").item, "4");
  EXPECT_EQ(construction::jointTableSpec("自社の面材", "", 0, "5").kind, F::Board);
  EXPECT_TRUE(construction::jointTableSpec("構造用合板", "", 3.7, "2").outside);
  EXPECT_TRUE(construction::jointTableSpec("構造用合板", "", 2.5, "6").outside);  // (六) ハードボード: not in the row
  EXPECT_TRUE(construction::jointTableSpec("構造用合板", "", 5.0, "4").outside);  // 両面: not 2.5
  // A person's joint_table is kept; against the ratio a note says so.
  const auto board = construction::jointTableSpec("構造用合板・両面", "board", 5.0, "");
  EXPECT_EQ(board.kind, F::Board);
  EXPECT_NE(board.why.find("2.5 と違います"), std::string::npos);
  EXPECT_FALSE(construction::jointTableSpec("x", "plywood", 2.5, "").kind);
  // The built-in table's plywood is (四)項 (it said (三) before: (三) is 構造用パネル 3.7).
  const json builtin = json::parse(construction::wallTables())["entries"]["plywood_n50_150"];
  EXPECT_EQ(builtin["table2_item"], "4");
  EXPECT_NE(builtin["conditions"].get<std::string>().find("別表第二(四)"), std::string::npos);
  EXPECT_EQ(builtin["conditions"].get<std::string>().find("別表第二(三)"), std::string::npos);
}

TEST_F(RulesStructJoint, TheColumnsOfABoardWallReadTheirRow) {
  frame();
  // The built-in plywood 2.5 ((四)項): 表一 出隅 (ほ), the next (ろ), as before.
  json r = tableWayOf("plywood_n50_150");
  json corner = column(r, 0);
  EXPECT_EQ(corner["table_way"]["status"], "evaluated") << corner.dump();
  EXPECT_EQ(corner["table_way"]["mark"], "(ほ)");
  EXPECT_EQ(column(r, 910)["table_way"]["mark"], "(ろ)");
  EXPECT_EQ(corner["table_way"]["frames"][0], "構造用合板等（告示1100号 別表第二(四)項）");
  EXPECT_NE(r["table_basis"].get<std::string>().find("別表第二 (四)項・(五)項"), std::string::npos);
  // 構造用MDF 2.5 and an item (五) of the user's: the row too.
  EXPECT_EQ(column(tableWayOf("mdf_25"), 0)["table_way"]["mark"], "(ほ)");
  corner = column(tableWayOf("item_5"), 0);
  EXPECT_EQ(corner["table_way"]["mark"], "(ほ)");
  EXPECT_EQ(corner["table_way"]["frames"][0], "構造用合板等（告示1100号 別表第二(五)項）");
  // 構造用合板 3.7, 構造用MDF 4.3, item (二), double-sided 5.0: no row; the table way cannot be used, the N value can.
  for (const std::string spec : {"ply_37", "mdf_43", "item_2", "ply_double"}) {
    r = tableWayOf(spec);
    corner = column(r, 0);
    EXPECT_EQ(corner["table_way"]["status"], "not_applicable") << spec << corner.dump();
    EXPECT_EQ(corner["table_way"]["not_applicable_by"], "spec");
    EXPECT_EQ(construction::jointTableCell(corner.dump()), "使えない（表に無い面材）");
    EXPECT_EQ(corner["status"], "evaluated") << spec;  // the N value as before
    EXPECT_EQ(r["table_not_applicable_spec"], r["table_not_applicable"]);
    EXPECT_NE(construction::jointTableSummary(r.dump()).find("表一・表二に行の無い面材"), std::string::npos);
  }
  // A person's board stays, with its note.
  corner = column(tableWayOf("ply_double_board"), 0);
  EXPECT_EQ(corner["table_way"]["mark"], "(ほ)");
  ASSERT_TRUE(corner["table_way"].contains("notes"));
  // The schedule (柱頭柱脚金物算定表) shows it.
  tableWayOf("ply_37");
  const auto table = doc::scheduleTable(m.document(), 15);
  bool cell = false;
  for (const auto& row : table.rows) cell = cell || row.back() == "使えない（表に無い面材）";
  EXPECT_TRUE(cell);
}

namespace {
// A ducted fan of the research note's example: 6 m × 2.5 Pa, 3 bends × 5 Pa, a hood 20 Pa (50 Pa at 60 m³/h).
doc::VentFan exampleFan(std::optional<double> n) {
  doc::VentFan f;
  f.name = "浴室 排気";
  f.role = "exhaust";
  f.flowM3h = 60;
  f.pq = {{0, 150}, {60, 110}, {120, 40}, {150, 0}};
  f.pqSource = "換気扇 型番 A の資料";
  f.losses = {{"straight", "φ100 直管", 6, 2.5, "ダクトの資料", n},
              {"bend", "90° 曲がり", 3, 5, "ダクトの資料", n},
              {"terminal", "屋外フード", 1, 20, "フードの資料", n}};
  return f;
}
}  // namespace

// The operating point (reference): with n = 2 the way's resistance is 50 (Q/60)² Pa; on 60-120 m³/h the P-Q line is
// 110 − 7/6 (Q − 60), so Q² + 84 Q − 12960 = 0.
TEST(RulesStruct, TheOperatingPointMeetsTheFansLine) {
  const double expected = (-84.0 + std::sqrt(84.0 * 84.0 + 4 * 12960.0)) / 2;
  const auto r = doc::ventFanResult(exampleFan(2.0));
  ASSERT_TRUE(r.operating.flowM3h) << r.operating.why;
  EXPECT_NEAR(*r.operating.flowM3h, expected, 0.1);
  EXPECT_NEAR(*r.operating.pressurePa, 110 - 7.0 / 6.0 * (expected - 60), 0.2);
  EXPECT_EQ(r.state, "足りる");  // the comparison at the design airflow stays: 110 ≥ 50
  EXPECT_NE(r.text.find("運転点（参考）"), std::string::npos);
  // Without n on a part: none, with why; the comparison is the same.
  doc::VentFan noN = exampleFan(2.0);
  noN.losses[1].exponent.reset();
  const auto without = doc::ventFanResult(noN);
  EXPECT_FALSE(without.operating.flowM3h);
  EXPECT_NE(without.operating.why.find("指数 n"), std::string::npos);
  EXPECT_EQ(without.state, "足りる");
  // Past the points: none (not read beyond them).
  doc::VentFan short_ = exampleFan(2.0);
  short_.pq = {{0, 150}, {60, 110}};
  const auto past = doc::ventFanResult(short_);
  EXPECT_FALSE(past.operating.flowM3h);
  EXPECT_NE(past.operating.why.find("点の外"), std::string::npos);
  // Kept and read back with n.
  doc::VentilationCalc calc;
  calc.fans.push_back(exampleFan(1.8));
  const auto back = doc::ventilationCalcFromJson(doc::ventilationCalcJson(calc));
  ASSERT_TRUE(back) << back.error();
  EXPECT_DOUBLE_EQ(*back->fans[0].losses[0].exponent, 1.8);
  // A wrong n is refused.
  for (const json n : {json(0), json(-1), json(5), json("2")}) {
    json j = json::parse(doc::ventilationCalcJson(calc));
    j["fans"][0]["losses"][0]["exponent"] = n;
    EXPECT_FALSE(doc::ventilationCalcFromJson(j.dump())) << n.dump();
  }
}

// A wall fan (建研 付録 B.2): without losses its open airflow as before; with its pipe and hood, the losses at the design
// airflow against its static pressure there; a bend is refused.
TEST(RulesStruct, AWallFanMayHaveItsPipeAndHood) {
  doc::VentFan f;
  f.name = "壁付け換気扇";
  f.role = "exhaust";
  f.flowM3h = 60;
  f.ducted = false;
  f.pq = {{0, 40}, {80, 0}};
  f.pqSource = "換気扇 型番 B の資料";
  auto r = doc::ventFanResult(f);
  ASSERT_TRUE(r.openFlow);
  EXPECT_EQ(r.state, "足りる");
  f.losses = {{"terminal", "屋外フード", 1, 15, "フードの資料"}};
  r = doc::ventFanResult(f);
  ASSERT_TRUE(r.fanPa);
  EXPECT_NEAR(*r.fanPa, 10.0, 1e-9);  // 40 − 40 × 60/80
  EXPECT_EQ(r.state, "不足");         // 15 Pa > 10 Pa
  EXPECT_NE(r.text.find("付録 B.2"), std::string::npos);
  f.losses[0].unitPa = 8;
  EXPECT_EQ(doc::ventFanResult(f).state, "足りる");
  json j = json::parse([&] {
    doc::VentilationCalc c;
    c.fans.push_back(f);
    return doc::ventilationCalcJson(c);
  }());
  EXPECT_TRUE(doc::ventilationCalcFromJson(j.dump()));
  j["fans"][0]["losses"][0]["kind"] = "bend";
  EXPECT_FALSE(doc::ventilationCalcFromJson(j.dump()));
}

// Through the AI: exponent in, operating_flow_m3h back; the sheet's row and notes (建研 付録 B and its date).
TEST(RulesStruct, TheAiAndTheSheetCarryTheOperatingPoint) {
  doc::Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  };
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ok("create_wall", {{"points", {{0, 0}, {4000, 0}, {4000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
  const std::string room = ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}})["id"];
  ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  ok("set_room_ventilation", {{"id", room}, {"fan_unit", "24時間換気"}, {"method", "type3"}, {"capacity", "calculated"}});
  doc::VentilationCalc calc;
  calc.fans.push_back(exampleFan(2.0));
  ok("set_ventilation_calc", {{"id", room}, {"fans", json::parse(doc::ventilationCalcJson(calc))["fans"]}});
  const json fan = ok("ventilation_calc", {{"id", room}})["units"][0]["fans"][0];
  EXPECT_NEAR(fan["operating_flow_m3h"].get<double>(), (-84.0 + std::sqrt(84.0 * 84.0 + 4 * 12960.0)) / 2, 0.1);
  EXPECT_DOUBLE_EQ(fan["losses"][0]["exponent"].get<double>(), 2.0);
  const auto table = doc::scheduleTable(m.document(), 16);
  bool row = false, nShown = false;
  for (const auto& line : table.rows) {
    row = row || (line[4].find("運転点（参考）") == 0 && line[3] == "79.3");
    nShown = nShown || line[4].find("（指数 n 2.00）") != std::string::npos;
  }
  EXPECT_TRUE(row);
  EXPECT_TRUE(nShown);
  std::string notes;
  for (const auto& n : table.notes) notes += n;
  EXPECT_NE(notes.find("5_210401_v07.pdf"), std::string::npos);
  EXPECT_NE(notes.find("最大圧力損失経路"), std::string::npos);
  EXPECT_NE(notes.find("既定の値は持ちません"), std::string::npos);
}
