// docs/lanes/rules-fire.md: 告示251号 第五号 on the room with fire (A7-1), the 住宅用防災機器 by the national rules and the
// region's 火災予防条例 (A2-4), the region's 法52条5項 ordinance on the basement's ground (A4-4).
#include <gtest/gtest.h>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct RulesFire : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string device(const char* kind, double x, double y, double z) {
    const bool air = std::string(kind) == "supply_vent";
    const auto id = modeler.placeDevice(kind, gp_Pnt(x, y, z), air ? std::optional<gp_Dir>(gp_Dir(1, 0, 0)) : std::nullopt, "");
    EXPECT_TRUE(id) << id.error();
    return id ? *id : std::string();
  }
  // A two-storey house: 1F one LDK with a gas stove, 2F one bedroom, a straight stair between them.
  std::string ldk, bedroom, stair;
  void house() {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
    for (double base : {0.0, 3000.0})
      ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800},
                         {"base", base}});
    ldk = ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}})["id"];
    bedroom = ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "寝室"}})["id"];
    stair = ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}})["id"];
    ASSERT_TRUE(modeler.placeDevice("cooking_appliance", gp_Pnt(2000, 1000, 850), std::nullopt, "ガスこんろ"));
  }
};
}  // namespace

TEST_F(RulesFire, Notice251FourthItemTakesTheRoomOutButIsAlwaysAskedAbout) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
  const std::string kitchen = ok("create_room", {{"at", {3000, 2500}}, {"name", "台所"}})["id"];
  ASSERT_TRUE(modeler.placeDevice("cooking_appliance", gp_Pnt(3000, 2500, 850), std::nullopt, "ガスこんろ"));
  auto c = sbr::doc::interiorFireCheck(modeler.document());
  // The note now tells what the notice says (no longer "not read").
  EXPECT_NE(c.details.find("第一号〜第四号では外れません"), std::string::npos) << c.details;
  EXPECT_EQ(c.details.find("本文を読めていない"), std::string::npos);
  // Chosen without its papers: refused, nothing changed.
  const auto steps = modeler.history().undoCount();
  EXPECT_FALSE(call("set_fire_envelope", {{"kitchens", {{kitchen, {{"method", "notice251_5"}}}}}})["ok"]);
  EXPECT_EQ(modeler.history().undoCount(), steps);
  // With them: the walls and ceiling are not looked at, the row asks (the equipment is not in the model).
  ok("set_fire_envelope", {{"source", "スプリンクラー設備・排煙設備 設計図"}, {"kitchens", {{kitchen, {{"method", "notice251_5"}}}}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  c = sbr::doc::interiorFireCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_TRUE(c.attention);
  EXPECT_NE(c.details.find("告示251号 第五号"), std::string::npos);
  EXPECT_NE(c.details.find("令第126条の3"), std::string::npos);
  EXPECT_NE(c.details.find("スプリンクラー設備・排煙設備 設計図"), std::string::npos);
  EXPECT_EQ(c.details.find("仕上げ未入力"), std::string::npos);
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], kitchen);
  // A こんろ zone only with 告示225号.
  EXPECT_FALSE(call("set_fire_envelope", {{"source", "図"}, {"kitchens", {{kitchen, {{"method", "notice251_5"}, {"stove_zone", "x"}}}}}})["ok"]);
  modeler.history().undo();
  EXPECT_EQ(sbr::doc::fireEnvelopeOf(modeler.document()).kitchens.count(kitchen), 0u);
}

TEST_F(RulesFire, HomeFireAlarmsByTheNationalRulesAndTheRegionsOrdinance) {
  house();
  const auto check = [&] { return sbr::doc::homeFireAlarmCheck(modeler.document()); };
  ok("set_project_outline", {{"items", {{"region", "none"}}}});
  // None placed.
  auto c = check();
  EXPECT_EQ(c.item, "住宅用防災機器");
  EXPECT_EQ(c.state, "未入力");
  // The bedroom and the stair's top on 2F (the bedroom is above the 避難階 1F).
  device("smoke_detector", 3000, 3000, 5700);
  const std::string atStair = device("smoke_detector", 7000, 4600, 5700);
  c = check();
  const auto a = sbr::doc::homeFireAlarms(modeler.document());
  ASSERT_EQ(a.places.size(), 2u) << c.details;
  for (const auto& p : a.places) EXPECT_EQ(p.state, "参考値内") << p.what << " " << p.note;
  EXPECT_EQ(a.places[1].target, stair);
  // No region data: the city's ordinance is unread, never a pass.
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("未確認"), std::string::npos) << c.details;
  EXPECT_NE(c.details.find("避難階は 1FL"), std::string::npos);
  // 横浜市: the kitchen too (横浜市火災予防条例 第35条の3第1項第6号).
  ok("set_project_outline", {{"items", {{"region", "jp-14100"}}}});
  c = check();
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_NE(c.details.find("第35条の3第1項第6号"), std::string::npos) << c.details;
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], ldk);
  const std::string inKitchen = device("smoke_detector", 4000, 3000, 2700);
  c = check();
  EXPECT_EQ(c.state, "参考値内") << c.details;
  EXPECT_FALSE(c.attention);
  // A heat alarm in the kitchen: the ordinance allows it where a photoelectric one does not suit.
  ok("delete", {{"ids", {inKitchen}}});
  device("heat_detector", 4000, 3000, 2700);
  c = check();
  EXPECT_EQ(c.state, "参考値内") << c.details;
  EXPECT_NE(c.details.find("定温式"), std::string::npos);
  // The stair's alarm gone: the stair is short, selected from the row.
  ok("delete", {{"ids", {atStair}}});
  c = check();
  EXPECT_EQ(c.state, "要確認");
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], stair);
  device("smoke_detector", 7000, 4600, 5700);
  EXPECT_EQ(check().state, "参考値内");
  // Too near a wall (0.6 m) and an air outlet (1.5 m): asked about, the alarm selected.
  const std::string nearWall = device("smoke_detector", 400, 3000, 5700);
  c = check();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("壁から"), std::string::npos) << c.details;
  ASSERT_EQ(c.targets.size(), 1u);
  EXPECT_EQ(c.targets[0], nearWall);
  ok("delete", {{"ids", {nearWall}}});
  device("supply_vent", 3500, 3000, 5700);
  c = check();
  EXPECT_EQ(c.state, "要確認");
  EXPECT_NE(c.details.find("給気口から"), std::string::npos) << c.details;
  // Stage 3 shows it.
  const auto rows = sbr::doc::permitPlanChecks(modeler.document());
  bool found = false;
  for (const auto& r : rows) found = found || r.item == "住宅用防災機器";
  EXPECT_TRUE(found);
}

// Lane base522: the outlet of the next room, behind a wall, is not the detector's; with the wall open there it is.
TEST_F(RulesFire, AnOutletBehindAWallIsNotTheDetectors) {
  house();
  for (const bool open : {false, true}) {
    SCOPED_TRACE(open);
    const auto wall = ok("create_wall", {{"points", {{3000, 0}, {3000, 6000}}}, {"thickness", 120}, {"height", open ? 2000 : 2800}, {"base", 3000}, {"type", "interior_board"}}).at("ids").at(0);
    ok("delete", {{"ids", {bedroom}}});
    bedroom = ok("create_room", {{"at", {1500, 3000}}, {"base", 3000}, {"name", "寝室"}})["id"];
    const std::string next = ok("create_room", {{"at", {4500, 3000}}, {"base", 3000}, {"name", "納戸"}})["id"];
    const std::string alarm = device("smoke_detector", 2200, 3000, 5700), vent = device("supply_vent", 3300, 3000, 5700);
    const std::string told = sbr::doc::homeFireAlarmCheck(modeler.document()).details;
    EXPECT_EQ(told.find("給気口から") != std::string::npos, open) << told;
    ok("delete", {{"ids", {wall, next, alarm, vent}}});
  }
}

// 省令138号 第4条第2号: 「避難階から上方に数えた階数が二以上である階」 with a bedroom only on the 避難階: the stair of the 3rd
// storey, not of a two-storey house (lane lawaudit1).
TEST_F(RulesFire, BedroomsOnlyOnTheGroundFloorNeedTheStairFromTheThirdStorey) {
  house();
  ok("set_project_outline", {{"items", {{"region", "jp-14100"}}}});
  // 1F: a bedroom too (the LDK becomes a bedroom by its kind), 2F a study (other habitable room).
  sbr::doc::RoomFinish one = sbr::doc::roomFinishOf(*modeler.document().find(ldk));
  one.kind = "bedroom";
  ASSERT_TRUE(modeler.setRoomFinish(ldk, one));
  sbr::doc::RoomFinish two = sbr::doc::roomFinishOf(*modeler.document().find(bedroom));
  two.kind = "other_habitable";
  ASSERT_TRUE(modeler.setRoomFinish(bedroom, two));
  device("heat_detector", 4000, 3000, 2700);
  const auto a = sbr::doc::homeFireAlarms(modeler.document());
  bool stairTop = false, heatOnly = false;
  for (const auto& p : a.places) {
    stairTop = stairTop || (p.target == stair && p.basis.find("第4条第2号") != std::string::npos);
    heatOnly = heatOnly || (p.target == ldk && p.note.find("熱式だけ") != std::string::npos);
  }
  EXPECT_FALSE(stairTop);
  EXPECT_TRUE(heatOnly);
}

TEST_F(RulesFire, BedroomsOnlyOnTheGroundFloorOfAThreeStoreyHouseNeedTheTopStair) {
  house();
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}, {"base", 6000}});
  const std::string top = ok("create_room", {{"at", {3000, 3000}}, {"base", 6000}, {"name", "書斎"}})["id"];
  const std::string upper = ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}, {"base", 3000}})["id"];
  const auto kind = [&](const std::string& room, const char* k) {
    sbr::doc::RoomFinish f = sbr::doc::roomFinishOf(*modeler.document().find(room));
    f.kind = k;
    ASSERT_TRUE(modeler.setRoomFinish(room, f));
  };
  kind(ldk, "bedroom");
  kind(bedroom, "other_habitable");
  kind(top, "other_habitable");
  bool stairTop = false;
  for (const auto& p : sbr::doc::homeFireAlarms(modeler.document()).places)
    stairTop = stairTop || (p.target == upper && p.basis.find("第4条第2号") != std::string::npos);
  EXPECT_TRUE(stairTop);
}

TEST_F(RulesFire, YokohamasBasementGroundOrdinanceIsNotForADetachedHouse) {
  const sbr::doc::Region* yokohama = sbr::doc::regionById("jp-14100");
  ASSERT_TRUE(yokohama);
  EXPECT_EQ(yokohama->basementGround.zones.size(), 8u);
  EXPECT_EQ(yokohama->basementGround.lowestBandM, 3.0);
  EXPECT_FALSE(yokohama->homeFireAlarms.extraPlaces.empty());
  EXPECT_EQ(yokohama->homeFireAlarms.ceilingFromWallM, 0.6);
  ASSERT_TRUE(modeler.setLevels({{"", "B1FL", -3000}, {"", "1FL", 0}}));
  ok("set_project_outline", {{"items", {{"region", "jp-14100"}, {"main_use", "一戸建ての住宅"}}}});
  auto o = sbr::doc::basementOrdinance(modeler.document());
  EXPECT_FALSE(o.applies);
  EXPECT_FALSE(o.attention);
  EXPECT_NE(o.text.find("一戸建ての住宅は対象外"), std::string::npos) << o.text;
  EXPECT_NE(o.text.find("第4条の5"), std::string::npos);
  // 長屋: applies (the zone not given: within it if so); never worked out here.
  ok("set_project_outline", {{"items", {{"main_use", "長屋"}}}});
  o = sbr::doc::basementOrdinance(modeler.document());
  EXPECT_TRUE(o.applies);
  EXPECT_TRUE(o.attention);
  EXPECT_NE(o.text.find("最も低い位置から3 m"), std::string::npos) << o.text;
  // Out of the zones (近隣商業地域): not applied, but a building across the line is.
  const std::string site = ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ASSERT_TRUE(modeler.setSiteHeightConditions("neighborhood_commercial", "", "都市計画図"));
  o = sbr::doc::basementOrdinance(modeler.document());
  EXPECT_FALSE(o.applies);
  EXPECT_NE(o.text.find("の外です"), std::string::npos) << o.text;
  ASSERT_TRUE(modeler.setSiteHeightConditions("rural_residential", "", "都市計画図"));  // not in the ordinance's list
  EXPECT_FALSE(sbr::doc::basementOrdinance(modeler.document()).applies);
  ASSERT_TRUE(modeler.setSiteHeightConditions("low_1", "", "都市計画図"));
  EXPECT_TRUE(sbr::doc::basementOrdinance(modeler.document()).applies);
  // No region data: unread, asked about for a 長屋.
  ok("set_project_outline", {{"items", {{"region", "none"}}}});
  o = sbr::doc::basementOrdinance(modeler.document());
  EXPECT_NE(o.text.find("未確認"), std::string::npos);
  EXPECT_TRUE(o.attention);
}
