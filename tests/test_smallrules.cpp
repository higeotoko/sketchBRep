// docs/lanes/smallrules.md: small rules from the research notes (docs/research): the N value's A for 面材 and 筋かい
// together (A1-5), 告示251号 第五号 (A7-1), 住宅用防災機器 省令第138号 第4条第1号・第3号 and a room with no ceiling (A2-4),
// the region's V0 and a tile roof's 平部 (A8-6).
#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Roofing.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using namespace sbr;

namespace {
struct SmallRules : testing::Test {
  doc::Modeler modeler;
  api::CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string device(const std::string& kind, double x, double y, double z) {
    return ok("place_device", {{"kind", kind}, {"position", {x, y, z}}})["id"];
  }
  // N value: a frame 4 × 2 bays (910) and second-storey X walls on y = 0, in a user table with a 面材 and 筋かい wall.
  static json floor(std::string id, double weight) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 13.25}, {"weight_kn", weight}, {"wind_x_m2", 10},
                {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
  }
  static json table() {
    json t = json::parse(construction::wallTables());
    t["version"] = "smallrules-test-v1";
    t["normative"] = "user";
    t["source"]["name"] = "計算テストの独自表（実の資料ではない）";
    t["entries"]["combo"] = {{"name", "筋かい45×90たすき掛け＋構造用合板両面"}, {"ratio", 7.0}, {"brace", true},
                             {"combined", {{"brace", 4.0}, {"other", 5.0}}}, {"conditions", "計算テスト"}};
    // docs/lanes/smallfix3.md: a single 面材 entry of 5.0, to put with a 筋かい on one wall (spec + spec2).
    t["entries"]["board5"] = {{"name", "面材（計算テスト 5.0）"}, {"ratio", 5.0}, {"brace", false}, {"conditions", "計算テスト"}};
    return t;
  }
  json nValues(const json& walls) { return nValuesOf(modeler, walls); }
  static json nValuesOf(doc::Modeler& modeler, const json& walls) {
    const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                  {"input_basis", "計算テストの仮想入力（実建物ではない）"}, {"floors", {floor("1", 60), floor("2", 30)}},
                  {"walls", walls}, {"table_snapshot", table()}};
    const auto set = modeler.setWallCalculation(in.dump());
    EXPECT_TRUE(set) << set.message();
    return json::parse(*construction::columnNValues(modeler.document()));
  }
  static json wall(const std::string& id, const std::string& spec, double a, double b, double height = 2700) {
    json w{{"id", id}, {"floor", "2"}, {"direction", "X"}, {"spec", spec}, {"start", {a, 0}}, {"end", {b, 0}},
           {"height_mm", height}, {"verified", true}};
    if (height > 3200) w["bay_mm"] = 910;
    return w;
  }
  static json column(const json& r, double x) {
    for (const auto& c : r["columns"])
      if (c["floor"] == "2階" && std::abs(c["at"][0].get<double>() - x) < 1 && std::abs(c["at"][1].get<double>()) < 1) return c;
    ADD_FAILURE() << x << " " << r.dump();
    return json();
  }
};
}  // namespace

// A1-5: a 45×90 brace whose lower end is on the column (補正 −0.5) on one side, a plywood 2.5 on the other. The makers'
// way: A = (2.0 − 0 − 0.5) + (0 − 2.5) → 1.0 (it was |2.0 − 2.5| − 0.5 = 0.0). Swapped left and right: the same.
TEST_F(SmallRules, NValueBraceAndBoardDifferencesAddEachTheirWay) {
  {
    const auto made = modeler.generateFrame(
        json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {2, 0}}, {"to", {1, 0}}}})}}}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  json r = nValues({wall("b", "brace_45x90", 910, 1820), wall("p", "plywood_n50_150", 1820, 2730)});
  json x = column(r, 1820)["directions"]["X"];
  EXPECT_EQ(x["brace_left"], "柱脚に筋かい") << x.dump();
  EXPECT_DOUBLE_EQ(x["correction"].get<double>(), -0.5);
  EXPECT_NEAR(x["A1"].get<double>(), 1.0, 1e-9) << x.dump();
  EXPECT_NEAR(x["brace_ratio_left"].get<double>(), 2.0, 1e-9);
  const double n = column(r, 1820)["N"].get<double>();
  EXPECT_NE(r["notes"].dump().find("面材の差を足して A"), std::string::npos);
  EXPECT_NE(r["notes"].dump().find("国住指第147号"), std::string::npos);

  // Mirrored: the brace (its lower end on the column) on the right, the plywood on the left.
  doc::Modeler mirrored;
  {
    const auto made = mirrored.generateFrame(
        json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array({{{"storey", 2}, {"from", {2, 0}}, {"to", {3, 0}}}})}}}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  r = nValuesOf(mirrored, {wall("p", "plywood_n50_150", 910, 1820), wall("b", "brace_45x90", 1820, 2730)});
  x = column(r, 1820)["directions"]["X"];
  EXPECT_EQ(x["brace_right"], "柱脚に筋かい") << x.dump();
  EXPECT_NEAR(x["A1"].get<double>(), 1.0, 1e-9) << x.dump();
  EXPECT_NEAR(column(r, 1820)["N"].get<double>(), n, 1e-9);
}

// A1-5: a wall of 筋かい (たすき掛け 4.0) and 面材 (5.0) together over 3.2 m: the wall quantity takes 7 at most with αh on
// the 筋かい only; the N value the parts as they are (not capped). A table entry whose ratio is not the capped sum is refused.
TEST_F(SmallRules, CombinedWallIsNotCappedForTheNValueAndReducesItsBraceOnly) {
  {
    const auto made = modeler.generateFrame(
        json{{"inputs", {{"x_bays", 4}, {"y_bays", 2},
                         {"braces", json::array({{{"storey", 2}, {"from", {1, 0}}, {"to", {2, 0}}},
                                                 {{"storey", 2}, {"from", {2, 0}}, {"to", {1, 0}}}})}}}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  const double factor = std::min(1.0, 3.5 * 910 / 3300.0);
  const json r = nValues(json::array({wall("c", "combo", 910, 1820, 3300)}));
  const json report = json::parse(*construction::checkWallQuantity(modeler.document()));
  const json& w = report["walls"][0];
  EXPECT_NEAR(w["ratio"].get<double>(), 7.0, 1e-9) << w.dump();
  EXPECT_NEAR(w["brace_ratio"].get<double>(), 4.0 * factor, 1e-9);
  EXPECT_NEAR(w["other_ratio"].get<double>(), 5.0, 1e-9);
  const json x = column(r, 1820)["directions"]["X"];
  EXPECT_EQ(x["brace_left"], "たすき掛け") << x.dump();
  EXPECT_NEAR(x["wall_left"].get<double>(), 4.0 * factor + 5.0, 1e-9) << x.dump();
  EXPECT_NEAR(x["A1"].get<double>(), 4.0 * factor + 5.0, 1e-9);  // たすき掛け on one side only: 補正 0

  json bad = table();
  bad["entries"]["combo"]["ratio"] = 6.0;
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "x"},
                {"floors", {floor("1", 60), floor("2", 30)}}, {"walls", json::array()}, {"table_snapshot", bad}};
  EXPECT_FALSE(modeler.setWallCalculation(in.dump()));
}

// docs/lanes/smallfix3.md (docs/406 その 3 の 5): the same wall written as the notice writes it: the table's single entries
// (たすき掛け 4.0 and a 面材 5.0) on the wall as 'spec' and 'spec2'. The same numbers as the table's combined entry: 7 at most
// with αh on the 筋かい only, the N value not capped; the report names the pair and its symbol reads it as one specification.
TEST_F(SmallRules, WallOfTwoSpecificationsAddsTheBracePartAndTheBoardPart) {
  {
    const auto made = modeler.generateFrame(
        json{{"inputs", {{"x_bays", 4}, {"y_bays", 2},
                         {"braces", json::array({{{"storey", 2}, {"from", {1, 0}}, {"to", {2, 0}}},
                                                 {{"storey", 2}, {"from", {2, 0}}, {"to", {1, 0}}}})}}}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  const double factor = std::min(1.0, 3.5 * 910 / 3300.0);
  json two = wall("c", "board5", 910, 1820, 3300);  // the 面材 first: the order does not matter
  two["spec2"] = "brace_cross_45x90";
  const json r = nValues(json::array({two}));
  const json report = json::parse(*construction::checkWallQuantity(modeler.document()));
  const json& w = report["walls"][0];
  EXPECT_EQ(w["status"], "evaluated") << w.dump();
  EXPECT_NEAR(w["ratio"].get<double>(), 7.0, 1e-9) << w.dump();
  EXPECT_NEAR(w["brace_ratio"].get<double>(), 4.0 * factor, 1e-9);
  EXPECT_NEAR(w["other_ratio"].get<double>(), 5.0, 1e-9);
  EXPECT_EQ(w["spec"], "board5+brace_cross_45x90");
  EXPECT_EQ(w["specs"], json::array({"board5", "brace_cross_45x90"}));
  const json& entry = report["table_snapshot"]["entries"]["board5+brace_cross_45x90"];
  EXPECT_EQ(entry["name"], "面材（計算テスト 5.0） ＋ 木製筋かい45×90以上・たすき掛け") << entry.dump();
  EXPECT_NEAR(entry["ratio"].get<double>(), 7.0, 1e-9);
  // The inputs' table keeps its single entries.
  EXPECT_FALSE(json::parse(modeler.document().settings().wallCalculation)["table_snapshot"]["entries"].contains("board5+brace_cross_45x90"));
  EXPECT_EQ(construction::wallSymbols(report.dump()).count("board5+brace_cross_45x90"), 1u);
  const json x = column(r, 1820)["directions"]["X"];
  EXPECT_EQ(x["brace_left"], "たすき掛け") << x.dump();
  EXPECT_NEAR(x["wall_left"].get<double>(), 4.0 * factor + 5.0, 1e-9) << x.dump();
  EXPECT_NEAR(x["A1"].get<double>(), 4.0 * factor + 5.0, 1e-9);

  // Under 7: たすき掛け 4.0 + 構造用合板 2.5 = 6.5 at 2.7 m (no reduction).
  json lower = wall("d", "brace_cross_45x90", 910, 1820);
  lower["spec2"] = "plywood_n50_150";
  nValues(json::array({lower}));
  EXPECT_NEAR(json::parse(*construction::checkWallQuantity(modeler.document()))["walls"][0]["ratio"].get<double>(), 6.5, 1e-9);

  // Two 筋かい, or the table's combined entry as the second: not evaluated, said why. The same twice, or with a 準耐力壁等: refused.
  json braces = wall("e", "brace_45x90", 910, 1820);
  braces["spec2"] = "brace_30x90";
  nValues(json::array({braces}));
  const json refusedWall = json::parse(*construction::checkWallQuantity(modeler.document()))["walls"][0];
  EXPECT_EQ(refusedWall["status"], "not_evaluated");
  EXPECT_NE(refusedWall["reasons"].dump().find("筋かいの仕様 1 つと面材等の仕様 1 つ"), std::string::npos) << refusedWall.dump();
  json same = wall("f", "brace_45x90", 910, 1820);
  same["spec2"] = "brace_45x90";
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "x"},
                {"floors", {floor("1", 60), floor("2", 30)}}, {"walls", json::array({same})}, {"table_snapshot", table()}};
  EXPECT_FALSE(modeler.setWallCalculation(in.dump()));
}

// A7-1: 告示251号 第五号 (旧第四号): the new code; a model saved with the old one reads as it.
TEST_F(SmallRules, Notice251FifthItemAndTheOldCodeReadsAsIt) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
  const std::string kitchen = ok("create_room", {{"at", {3000, 2500}}, {"name", "台所"}})["id"];
  ASSERT_TRUE(modeler.placeDevice("cooking_appliance", gp_Pnt(3000, 2500, 850), std::nullopt, "ガスこんろ"));
  EXPECT_NE(doc::interiorFireCheck(modeler.document()).details.find("第一号〜第四号では外れません"), std::string::npos);
  // The old code, as an AI or an old file gives it: stored as notice251_5.
  ok("set_fire_envelope", {{"source", "スプリンクラー設備・排煙設備 設計図"}, {"kitchens", {{kitchen, {{"method", "notice251_4"}}}}}});
  EXPECT_EQ(doc::fireEnvelopeOf(modeler.document()).kitchens.at(kitchen).method, "notice251_5");
  const auto c = doc::interiorFireCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("告示251号 第五号"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("令和6年第221号"), std::string::npos) << c.details;
  EXPECT_EQ(c.details.find("第四号）"), std::string::npos) << c.details;
  EXPECT_EQ(doc::kitchenMethodCode("notice251_4"), "notice251_5");
  EXPECT_EQ(doc::kitchenMethodCode("notice225"), "notice225");
}

// A2-4: 省令第138号 第4条第1号: a bedroom on 3F (避難階 1F): the 下端 on 1F of the stair from 2F, not needed when its 上端 on
// 2F has a smoke detector; 第4条第3号: 2F (no bedroom, no stair top needed) with five 居室 of 7 m2 or more: its corridor.
TEST_F(SmallRules, ThirdStoreyBedroomNeedsTheStairFootTwoStoreysDown) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}}));
  for (double base : {0.0, 3000.0, 6000.0})
    ok("create_wall", {{"points", {{0, 0}, {12000, 0}, {12000, 8000}, {0, 8000}, {0, 0}}}, {"thickness", 200}, {"height", 2800},
                       {"base", base}});
  ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}});
  const std::string bedroom = ok("create_room", {{"at", {3000, 3000}}, {"base", 6000}, {"name", "寝室"}})["id"];
  ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "書斎"}});
  const std::string lower = ok("create_stair", {{"path", {{11000, 500}, {11000, 4000}}}, {"rise", 3000}, {"width", 800}})["id"];
  const std::string upper =
      ok("create_stair", {{"path", {{11000, 4000}, {11000, 7500}}}, {"base", 3000}, {"rise", 3000}, {"width", 800}})["id"];
  device("smoke_detector", 3000, 3000, 8700);  // the bedroom
  device("smoke_detector", 11000, 7700, 8700);  // the stair top on 3F
  const auto placeOf = [&](const doc::HomeFireAlarms& a, const std::string& word) -> const doc::HomeFireAlarmPlace* {
    for (const auto& p : a.places)
      if (p.basis.find(word) != std::string::npos) return &p;
    return nullptr;
  };
  auto a = doc::homeFireAlarms(modeler.document());
  const doc::HomeFireAlarmPlace* foot = placeOf(a, "第4条第1号");
  ASSERT_TRUE(foot) << doc::homeFireAlarmCheck(modeler.document()).details;
  EXPECT_EQ(foot->target, lower);
  EXPECT_EQ(foot->state, "要確認");
  EXPECT_NE(foot->what.find("1FL 階段の下端"), std::string::npos) << foot->what;
  auto c = doc::homeFireAlarmCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(std::find(c.targets.begin(), c.targets.end(), lower), c.targets.end());
  EXPECT_NE(c.details.find("消防安第220号"), std::string::npos) << c.details;
  // At its 上端 (2F, round the stair): none needed at its foot.
  const std::string top = device("smoke_detector", 11000, 4200, 5700);
  a = doc::homeFireAlarms(modeler.document());
  foot = placeOf(a, "第4条第1号");
  ASSERT_TRUE(foot);
  EXPECT_EQ(foot->state, "参考値内");
  EXPECT_NE(foot->note.find("ただし書き"), std::string::npos);
  // Or at its 下端 itself (1F).
  ok("delete", {{"ids", {top}}});
  device("smoke_detector", 11000, 300, 2700);
  a = doc::homeFireAlarms(modeler.document());
  EXPECT_EQ(placeOf(a, "第4条第1号")->state, "参考値内");
  (void)bedroom;
  (void)upper;
}

TEST_F(SmallRules, FiveLargeRoomsOnAStoreyWithoutAlarmsNeedTheCorridor) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}}));
  // 1F: five 居室 of 3 × 3 m (9 m2) and a corridor along them; the bedroom on 1F only (the 避難階): 第2号 for 2F's stair top.
  ok("create_wall", {{"points", {{0, 0}, {15000, 0}, {15000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 100}, {"height", 2800}});
  ok("create_wall", {{"points", {{0, 3000}, {15000, 3000}}}, {"thickness", 100}, {"height", 2800}});
  for (double x : {3000.0, 6000.0, 9000.0, 12000.0}) ok("create_wall", {{"points", {{x, 0}, {x, 3000}}}, {"thickness", 100}, {"height", 2800}});
  std::vector<std::string> rooms;
  for (double x : {1500.0, 4500.0, 7500.0, 10500.0, 13500.0}) {
    rooms.push_back(ok("create_room", {{"at", {x, 1500}}, {"name", "洋室" + std::to_string(rooms.size() + 1)}})["id"]);
    doc::RoomFinish f = doc::roomFinishOf(*modeler.document().find(rooms.back()));
    f.kind = "other_habitable";
    ASSERT_TRUE(modeler.setRoomFinish(rooms.back(), f));
  }
  const std::string corridor = ok("create_room", {{"at", {7500, 4000}}, {"name", "廊下"}})["id"];
  device("smoke_detector", 1500, 1500, 2700);
  auto a = doc::homeFireAlarms(modeler.document());
  const doc::HomeFireAlarmPlace* hall = nullptr;
  for (const auto& p : a.places)
    if (p.target == corridor) hall = &p;
  ASSERT_TRUE(hall) << doc::homeFireAlarmCheck(modeler.document()).details;
  EXPECT_NE(hall->basis.find("第4条第3号イ"), std::string::npos);
  EXPECT_EQ(hall->state, "要確認");
  device("heat_detector", 7500, 4000, 2700);
  a = doc::homeFireAlarms(modeler.document());
  for (const auto& p : a.places)
    if (p.target == corridor) EXPECT_NE(p.note.find("熱式だけ"), std::string::npos) << p.note;
  device("smoke_detector", 9000, 4000, 2700);
  a = doc::homeFireAlarms(modeler.document());
  for (const auto& p : a.places)
    if (p.target == corridor) EXPECT_EQ(p.state, "参考値内") << p.note;
}

// A2-4: a room with no ceiling (set_room_finish no_ceiling / the properties): the roof's underside above the detector is
// its ceiling; never a pass. Not with a ceiling height.
TEST_F(SmallRules, RoomWithNoCeilingReadsTheRoofAndIsAlwaysAskedAbout) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}}));
  for (double base : {0.0, 3000.0})
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800},
                       {"base", base}});
  ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}});
  const std::string bedroom = ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "寝室"}})["id"];
  ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}});
  ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 5800}, {"pitch", 4},
                     {"eave", 300}, {"thickness", 200}});
  device("smoke_detector", 7000, 4600, 5700);
  device("smoke_detector", 4000, 4000, 4000);
  device("smoke_detector", 3000, 3000, 2700);
  EXPECT_FALSE(call("set_room_finish", {{"id", bedroom}, {"ceiling_height", 2400}, {"no_ceiling", true}})["ok"]);
  const json set = ok("set_room_finish", {{"id", bedroom}, {"no_ceiling", true}});
  EXPECT_EQ(set["no_ceiling"], true);
  bool listed = false;
  const json schedule = ok("room_schedule");
  for (const auto& r : schedule["rooms"])
    if (r["id"] == bedroom) listed = r["no_ceiling"] == true;
  EXPECT_TRUE(listed);
  const std::string onWall = ok("place_device", {{"kind", "smoke_detector"}, {"position", {3000, 3000, 5400}}, {"mount", "wall"}})["id"];
  const auto a = doc::homeFireAlarms(modeler.document());
  EXPECT_NE(std::find(a.underRoof.begin(), a.underRoof.end(), onWall), a.underRoof.end());
  const auto c = doc::homeFireAlarmCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_NE(c.details.find("天井なしの室"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("真上の屋根の下面（高さ"), std::string::npos) << c.details;
  EXPECT_EQ(c.details.find("天井高さが未入力"), std::string::npos) << c.details;
  EXPECT_NE(std::find(c.targets.begin(), c.targets.end(), onWall), c.targets.end());
  // Taken away: one undo step back.
  const auto steps = modeler.history().undoCount();
  ok("set_room_finish", {{"id", bedroom}, {"no_ceiling", false}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_TRUE(doc::homeFireAlarms(modeler.document()).underRoof.empty());
}

// A8-6: 横浜市 V0 34 m/s in the region's data; a tile roof's 平部: F 形 needs 2 or more くぎ等 or hooks (要確認 until
// given), J 形 is fine; without the region's V0: 要確認. The eave table's 平部 row says it; roof_info reads it back.
TEST_F(SmallRules, TileRoofsFlatPartAgainstTheRegionsV0) {
  const doc::Region* yokohama = doc::regionById("jp-14100");
  ASSERT_TRUE(yokohama);
  EXPECT_DOUBLE_EQ(yokohama->wind.v0Mps, 34.0);
  EXPECT_NE(yokohama->wind.source.citation.find("1454号 第2 (3)"), std::string::npos);
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}, {"region", "jp-14100"}}));
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
  const std::string roof = ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"},
                                              {"height", 2800}, {"pitch", 4}, {"eave", 300}})["id"];
  const auto row = [&]() -> doc::PermitCheck {
    for (const auto& c : doc::permitRoofChecks(modeler.document()))
      if (c.item.find("瓦の留め付け（平部）") != std::string::npos) return c;
    return {};
  };
  ok("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
  EXPECT_TRUE(row().item.empty());  // not a tile roof: no row
  EXPECT_FALSE(doc::tileFastening(modeler.document(), *modeler.document().find(roof)).tile);
  ok("set_roof_type", {{"ids", {roof}}, {"type", "clay_tile"}});
  auto c = row();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("瓦の形（J・S・F）が未入力"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("V0＝34 m/s"), std::string::npos) << c.details;
  // F 形, one くぎ等: hooks; two or more: fine. One undo step each.
  auto steps = modeler.history().undoCount();
  EXPECT_EQ(ok("set_roof_tiles", {{"ids", {roof}}, {"shape", "F"}, {"nails", "1"}})["changed"], 1);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  c = row();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("フックなどで構造耐力上有効に組み合わせ"), std::string::npos) << c.details;
  ok("set_roof_tiles", {{"ids", {roof}}, {"nails", "2"}});
  EXPECT_EQ(row().state, "参考値内") << row().details;
  json info = ok("roof_info", {{"id", roof}});
  EXPECT_EQ(info["tile_shape"], "F");
  EXPECT_EQ(info["tile_nails"], "2");
  EXPECT_EQ(info["roof_type"], "clay_tile");
  EXPECT_EQ(info["tile_fastening"]["state"], "参考値内");
  EXPECT_DOUBLE_EQ(info["tile_fastening"]["v0_mps"].get<double>(), 34.0);
  ok("set_roof_tiles", {{"ids", {roof}}, {"shape", "J"}, {"nails", ""}});
  EXPECT_EQ(row().state, "参考値内");
  EXPECT_NE(doc::tileFastening(modeler.document(), *modeler.document().find(roof)).line.find("J 形桟瓦"), std::string::npos);
  // Refused: a bad word, not a roof; nothing changes.
  steps = modeler.history().undoCount();
  EXPECT_FALSE(call("set_roof_tiles", {{"ids", {roof}}, {"shape", "K"}})["ok"]);
  EXPECT_FALSE(modeler.setRoofTiles({roof}, std::nullopt, std::string("3")));
  EXPECT_EQ(modeler.history().undoCount(), steps);
  // No region data: V0 not known, never decided.
  ok("set_project_outline", {{"items", {{"region", "none"}}}});
  c = row();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("基準風速 V0"), std::string::npos) << c.details;
  EXPECT_TRUE(ok("roof_info", {{"id", roof}})["tile_fastening"]["v0_mps"].is_null());
}
