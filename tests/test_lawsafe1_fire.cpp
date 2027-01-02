// Lane lawsafe1, chapter fire: what the fire checks read on the unsafe side (法2条6号・法61条・令128条の4・令136条の2・
// 消防令5条の7). Each test fails on 9bc3a035 and passes with the fixes of report.md. Not compiled when written.
#include <gtest/gtest.h>

#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/FireSpread.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"
#include "sbr/doc/Schedules.h"

namespace {
using nlohmann::json;
namespace doc = sbr::doc;

constexpr const char* kWall = "外壁の防火（延焼のおそれのある部分）";
constexpr const char* kLayers = "外壁の層と防火の仕様";

struct LawSafe1Fire : testing::Test {
  doc::Modeler modeler;
  sbr::api::CommandApi api{modeler};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static doc::PermitCheck row(const std::vector<doc::PermitCheck>& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.item == item) return r;
    return {};
  }
  void twoStoreys() { ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}})); }
  json box(double x0, double y0, double x1, double y1, double base) {
    return ok("create_wall", {{"points", {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}}}, {"thickness", 200}, {"height", 2800}, {"base", base}})["ids"];
  }
  void place(const char* kind, double x, double y, double z) {
    const auto id = modeler.placeDevice(kind, gp_Pnt(x, y, z), std::nullopt, std::string(kind) == "cooking_appliance" ? "ガスこんろ 都市ガス 10.78kW" : "");
    ASSERT_TRUE(id) << id.error();
  }
  // Road 4 m wide on the south (centre y = -2500) and the north side (y = 12000) registered; east and west not, unless `all`.
  void fireLines(bool all) {
    const std::string site =
        ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
    ok("set_site_road", {{"start", {-3000, -500, 0}}, {"end", {11000, -500, 0}}, {"source", "道路台帳"}, {"width_m", 4}});
    const auto geometry = modeler.document().siteBoundaryGeometry(site);
    ASSERT_TRUE(geometry);
    std::vector<std::size_t> neighbors;
    const std::size_t n = geometry->vertices.size();
    for (std::size_t i = 0; i < n; ++i) {
      const gp_Pnt &a = geometry->vertices[i], &b = geometry->vertices[(i + 1) % n];
      const bool south = a.Y() < 0 && b.Y() < 0, north = a.Y() > 11000 && b.Y() > 11000;
      if (north || (all && !south)) neighbors.push_back(i);
    }
    ASSERT_EQ(neighbors.size(), all ? 3u : 1u);
    ASSERT_TRUE(modeler.setFireSpreadConditions({neighbors, true, "調査票"}));
  }
  std::string siding(const json& points, double base, double height) {
    const json ids = ok("create_wall", {{"points", points}, {"base", base}, {"height", height}, {"type", "exterior_siding"}, {"outside", "right"}})["ids"];
    return ids.empty() ? std::string() : ids[0].get<std::string>();
  }
  // Its siding 14 mm (15 or more is asked), the batten thicker by the same, so the layers still add up.
  void thin(const std::string& wall) {
    const doc::Object* o = modeler.document().find(wall);
    ASSERT_TRUE(o);
    json layers = json::parse(o->attributes.at("wall_layers"));
    layers[0]["thickness"] = 14.0;
    layers[1]["thickness"] = layers[1]["thickness"].get<double>() + 2.0;
    ASSERT_TRUE(modeler.setAttribute({wall}, "wall_layers", layers.dump()));
  }
  void sidingSpec() {
    ok("set_fire_envelope", {{"wall", "w_ho_siding"}, {"eave", "e_gb_metal"}, {"roof", "r_noncomb"}, {"source", "仕様書"}});
  }
  doc::PermitCheck fire(const std::string& item) { return row(doc::fireEnvelopeChecks(modeler.document()), item); }
  // As tests/test_rules_fire.cpp: every place the rules ask for has its alarm.
  void houseWithAlarms() {
    twoStoreys();
    ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
    ok("set_project_outline", {{"items", {{"region", "jp-14100"}}}});
    box(0, 0, 8000, 6000, 0);
    box(0, 0, 8000, 6000, 3000);
    ok("create_room", {{"at", {3000, 3000}}, {"name", "LDK"}});
    ok("create_room", {{"at", {3000, 3000}}, {"base", 3000}, {"name", "寝室"}});
    ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}});
    place("cooking_appliance", 2000, 1000, 850);
    place("smoke_detector", 3000, 3000, 5700);
    place("smoke_detector", 7000, 4600, 5700);
    place("smoke_detector", 4000, 3000, 2700);
  }
};

// FIRE-1 (令128条の4第4項・128条の5第6項): a stove on 1F in walls that do not close was 「こんろ等を置いた室がありません：対象外」.
TEST_F(LawSafe1Fire, StoveOutsideAClosedRoomIsNotNone) {
  twoStoreys();
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}}}, {"thickness", 200}, {"height", 2800}});  // west side open
  place("cooking_appliance", 3000, 2500, 850);
  const auto c = doc::interiorFireCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_TRUE(c.attention);
  EXPECT_FALSE(c.targets.empty());
}

// FIRE-2: no storey registered was read as 「階数が1の住宅」.
TEST_F(LawSafe1Fire, NoStoreysIsNotAOneStoreyHouse) {
  ASSERT_TRUE(modeler.setLevels({}));
  ASSERT_TRUE(modeler.setProjectOutline({{"main_use", "一戸建ての住宅"}}));
  box(0, 0, 6000, 5000, 0);
  ok("create_room", {{"at", {3000, 2500}}, {"name", "台所"}});
  place("cooking_appliance", 3000, 2500, 850);
  const auto c = doc::interiorFireCheck(modeler.document());
  EXPECT_NE(c.state, "対象外") << c.details;
  EXPECT_NE(c.state, "参考値内") << c.details;
  EXPECT_TRUE(c.attention);
}

// FIRE-3 (令136条の2): a storey whose floor area is not known: fireDistrictClause chose no 号, the walls' row took 第三号.
TEST_F(LawSafe1Fire, WallsRowTakesNoClauseWithoutTheWholeFloorArea) {
  twoStoreys();
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "quasi_fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  const json walls = box(0, 0, 8000, 6000, 0);
  box(0, 0, 8000, 6000, 3000);
  // Counted as floor area, 1500 from either floor: that storey's area is not known (lane codereview3).
  ok("create_balcony", {{"host", walls[0]}, {"top", 1500}, {"floor_area", "count"}});
  sidingSpec();
  ASSERT_EQ(doc::fireDistrictClause(modeler.document()).clause, 0);
  const auto c = fire(kWall);
  EXPECT_EQ(c.state, "未評価") << c.details;
  EXPECT_EQ(c.details.find("第三号"), std::string::npos) << c.details;
}

// FIRE-3: 1F 260 m2, and a 2F as large whose walls do not close (read as 0 m2): 第三号 (500 m2 or less) may not be said.
TEST_F(LawSafe1Fire, StoreyWhoseWallsDoNotCloseIsNotZeroFloorArea) {
  twoStoreys();
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "quasi_fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  box(0, 0, 20000, 13000, 0);
  ok("create_wall", {{"points", {{0, 0}, {20000, 0}, {20000, 13000}, {0, 13000}}}, {"thickness", 200}, {"height", 2800}, {"base", 3000}});
  const auto clause = doc::fireDistrictClause(modeler.document());
  EXPECT_EQ(clause.clause, 0) << clause.scale;
  EXPECT_FALSE(clause.why.empty());
  EXPECT_EQ(fire(kWall).state, "未評価") << fire(kWall).details;
}

// FIRE-4 (消防令5条の7第1項1号イ): a room whose kind no word tells (子供部屋) has no alarm: not 参考値内.
TEST_F(LawSafe1Fire, RoomOfNoKindIsAskedAboutForTheAlarms) {
  houseWithAlarms();
  ok("create_wall", {{"points", {{5000, 0}, {5000, 6000}}}, {"thickness", 100}, {"height", 2800}, {"base", 3000}});
  ok("create_wall", {{"points", {{0, 4000}, {5000, 4000}}}, {"thickness", 100}, {"height", 2800}, {"base", 3000}});
  ok("create_room", {{"at", {2500, 5000}}, {"base", 3000}, {"name", "子供部屋"}});
  const auto c = doc::homeFireAlarmCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_NE(c.details.find("子供部屋"), std::string::npos) << c.details;
}

// FIRE-4: a name no word tells is asked about; one that is plainly none slept in is not (a finished house stays as it was).
TEST_F(LawSafe1Fire, RoomNamedNoBedroomIsNotAskedAboutForTheAlarms) {
  houseWithAlarms();
  box(20000, 0, 23000, 3000, 3000);
  const std::string room = ok("create_room", {{"at", {21500, 1500}}, {"base", 3000}, {"name", "パントリー"}})["id"];
  EXPECT_EQ(doc::homeFireAlarmCheck(modeler.document()).state, "参考値内") << doc::homeFireAlarmCheck(modeler.document()).details;
  ok("delete", {{"ids", json::array({room})}});
  ok("create_room", {{"at", {21500, 1500}}, {"base", 3000}, {"name", "ゲストルーム"}});
  const auto c = doc::homeFireAlarmCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_NE(c.details.find("ゲストルーム"), std::string::npos) << c.details;
}

// FIRE-4: a bedroom without an alarm was asked about; one of its walls taken away, it was left out and the row passed.
TEST_F(LawSafe1Fire, BedroomThatDoesNotCloseIsAskedAboutForTheAlarms) {
  houseWithAlarms();
  ASSERT_EQ(doc::homeFireAlarmCheck(modeler.document()).state, "参考値内") << doc::homeFireAlarmCheck(modeler.document()).details;
  const json annex = box(20000, 0, 23000, 3000, 3000);
  ok("create_room", {{"at", {21500, 1500}}, {"base", 3000}, {"name", "個室"}});
  ASSERT_EQ(doc::homeFireAlarmCheck(modeler.document()).state, "要確認");
  ok("delete", {{"ids", json::array({annex[0]})}});
  const auto c = doc::homeFireAlarmCheck(modeler.document());
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_NE(c.details.find("個室"), std::string::npos) << c.details;
}

// FIRE-5 (法2条6号): one wall through both storeys, its face about 4.2 m from the road's centre: beyond 1階's 3 m, within 2階's 5 m.
TEST_F(LawSafe1Fire, WallThroughTwoStoreysIsMeasuredByTheUpperOneToo) {
  twoStoreys();
  const std::string wall = siding(json::array({{1000, 1800}, {4100, 1800}}), 0, 5800);
  fireLines(true);
  const auto spread = doc::fireSpreadWalls(modeler.document());
  ASSERT_TRUE(spread.configured);
  ASSERT_EQ(spread.walls.size(), 1u);
  EXPECT_EQ(spread.walls[0].wall, wall);
  EXPECT_EQ(spread.walls[0].metres, 5);
  sidingSpec();
  thin(wall);
  EXPECT_EQ(fire(kLayers).state, "要確認") << fire(kLayers).details;
}

// FIRE-5: a wall whose foot is on no floor level (100 over 2FL) was left out without a word.
TEST_F(LawSafe1Fire, WallOffTheFloorLevelsIsMeasuredByItsHeight) {
  twoStoreys();
  siding(json::array({{1000, 1800}, {4100, 1800}}), 3100, 2700);
  fireLines(true);
  const auto spread = doc::fireSpreadWalls(modeler.document());
  ASSERT_TRUE(spread.configured);
  ASSERT_EQ(spread.walls.size(), 1u);
  EXPECT_EQ(spread.walls[0].metres, 5);
}

// FIRE-6 (法2条6号): about 0.9 m from the east side, which is not registered as a line: not 「掛かる外壁はありません」.
TEST_F(LawSafe1Fire, UnregisteredSideOfTheSiteIsSaid) {
  twoStoreys();
  const std::string wall = siding(json::array({{10000, 3000}, {10000, 6000}}), 0, 2800);
  fireLines(false);
  sidingSpec();
  thin(wall);
  EXPECT_EQ(fire(kLayers).state, "要確認") << fire(kLayers).details;
}
}  // namespace
