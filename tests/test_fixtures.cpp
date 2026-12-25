// docs/lanes/fixtures.md: the sanitary fixtures (LIXIL, sizes only) read from the catalog folder, placed in a room like a
// person's click (a unit bath filling the room, a toilet with its back to the nearest wall), changed (another size keeps
// the back), drawn on the plan of their storey at true size, and compared: a unit bath with its room's inner size
// (据付必要寸法), a toilet with its room's (取付最小スペース, a guide) and its room with 令第28条 (a window, or the proviso).
#include <cmath>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {

struct Fixtures : testing::Test {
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
  std::string west, bath, toilet, wash;
  // A 3640 square storey (walls 120 thick on their centre lines): the bath room 1820 square in the south-west (inner
  // 1700 × 1700), the toilet room 910 × 1820 in the north-west (inner 790 × 1700), the washroom the east half.
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    const json walls = ok("create_wall", {{"points", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}, {0, 0}}},
                                          {"thickness", 120}, {"height", 2800}})["ids"];
    west = walls[3];
    ok("create_wall", {{"points", {{1820, 0}, {1820, 3640}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_wall", {{"points", {{0, 1820}, {1820, 1820}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_wall", {{"points", {{910, 1820}, {910, 3640}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_slab", {{"outline", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}}}, {"top", 0}, {"thickness", 200}});
    bath = ok("create_room", {{"at", {900, 900}}, {"name", "浴室"}})["id"];
    toilet = ok("create_room", {{"at", {450, 2700}}, {"name", "便所"}})["id"];
    wash = ok("create_room", {{"at", {2700, 1800}}, {"name", "洗面所"}})["id"];
  }
  sbr::doc::PermitCheck row(int stage, const std::string& item) {
    for (const auto& c : sbr::doc::permitChecks(modeler.document(), stage))
      if (c.item == item) return c;
    return {};
  }
};

}  // namespace

TEST_F(Fixtures, TheCatalogHasTheStandardSeriesBySize) {
  ASSERT_FALSE(sbr::doc::fixtureCatalog().empty()) << "no catalog folder";
  EXPECT_EQ(sbr::doc::fixtureProductsOf("unit_bath").size(), 10u);
  EXPECT_EQ(sbr::doc::fixtureProductsOf("toilet").size(), 3u);
  EXPECT_EQ(sbr::doc::fixtureProductsOf("washbasin").size(), 4u);
  EXPECT_EQ(sbr::doc::fixtureProductsOf("kitchen").size(), 12u);
  EXPECT_EQ(sbr::doc::fixtureProductsOf("laundry_pan").size(), 6u);
  const sbr::doc::FixtureFamily* family = nullptr;
  const auto* ub = sbr::doc::fixtureProduct("lidea-1616", &family);
  ASSERT_TRUE(ub);
  EXPECT_DOUBLE_EQ(ub->installW, 1670);
  EXPECT_DOUBLE_EQ(ub->installD, 1670);
  EXPECT_DOUBLE_EQ(ub->innerW, 1600);
  EXPECT_NE(sbr::doc::fixtureSourceText(*family).find("ヨ-PU87A-7"), std::string::npos);
  const auto* satis = sbr::doc::fixtureProduct("satis-s");
  ASSERT_TRUE(satis);
  EXPECT_FALSE(satis->tank);
  EXPECT_DOUBLE_EQ(satis->spaceD, 1050);
  EXPECT_FALSE(sbr::doc::fixtureProduct("lidea-1316")->onGrid);
  // The AI reads the same.
  const json kinds = ok("fixture_catalog");
  EXPECT_EQ(kinds["kinds"].size(), 5u);
  const json baths = ok("fixture_catalog", {{"kind", "unit_bath"}});
  ASSERT_EQ(baths["families"].size(), 1u);
  EXPECT_EQ(baths["families"][0]["products"].size(), 10u);
  EXPECT_EQ(ok("fixture_catalog", {{"product", "pf-9375"}})["product"]["width"], 930);
  EXPECT_FALSE(call("fixture_catalog", {{"product", "nothing"}}).value("ok", true));
}

TEST_F(Fixtures, AUnitBathFillsItsRoomAndIsComparedWithIt) {
  // Clicked in the bath room's south part: in the middle of the room, the tub at the south end (front north).
  const json placed = ok("place_fixture", {{"product", "lidea-1616"}, {"position", {700, 300, 0}}});
  const std::string id = placed["id"];
  EXPECT_NEAR(placed["position"][0].get<double>(), 910, 1.0);
  EXPECT_NEAR(placed["position"][1].get<double>(), 910, 1.0);
  EXPECT_NEAR(placed["front"][1].get<double>(), 1.0, 1e-6) << placed.dump();
  EXPECT_EQ(placed["room"]["name"], "浴室");
  EXPECT_EQ(placed["room"]["level"], "1FL");
  EXPECT_EQ(placed["check"]["state"], "参考値内") << placed.dump();
  EXPECT_NEAR(placed["check"]["room_inner"][0].get<double>(), 1700, 1.0);
  EXPECT_NE(placed.value("placed_as", std::string()).find("浴室"), std::string::npos);
  EXPECT_EQ(row(3, "衛生器具").state, "入力済み");
  EXPECT_EQ(row(3, "ユニットバスの据付寸法").state, "参考値内");
  // A 1620 needs 2070 along its long side: the row says it falls short, by how much. The back (tub end) stays.
  const json bigger = ok("change_fixture", {{"id", id}, {"product", "lidea-1620"}});
  EXPECT_EQ(bigger["check"]["state"], "要確認");
  EXPECT_NE(bigger["check"]["text"].get<std::string>().find("長辺 370 mm"), std::string::npos) << bigger.dump();
  EXPECT_NEAR(bigger["position"][1].get<double>(), 910 + 200, 1.0);
  const auto check = row(3, "ユニットバスの据付寸法");
  EXPECT_EQ(check.state, "要確認");
  EXPECT_TRUE(check.attention);
  // One undo step back to the 1616.
  ok("undo");
  EXPECT_EQ(ok("list_fixtures")["fixtures"][0]["product"], "lidea-1616");
  // Refused: another kind, an unknown product (nothing changed).
  EXPECT_FALSE(call("change_fixture", {{"id", id}, {"product", "satis-s"}}).value("ok", true));
  EXPECT_FALSE(call("place_fixture", {{"product", "nothing"}, {"position", {0, 0, 0}}}).value("ok", true));
  EXPECT_EQ(ok("list_fixtures")["fixtures"].size(), 1u);
  // In a larger room (the washroom, inner 1700 × 3520) it goes to the end clicked, its 据付必要寸法 off the wall.
  const json snug = ok("place_fixture", {{"product", "lidea-1616"}, {"position", {2700, 300, 0}}});
  EXPECT_NEAR(snug["position"][0].get<double>(), 2730, 1.0) << snug.dump();
  EXPECT_NEAR(snug["position"][1].get<double>(), 60 + 835, 1.0) << snug.dump();
  EXPECT_NEAR(snug["front"][1].get<double>(), 1.0, 1e-6);
  EXPECT_EQ(snug["check"]["state"], "参考値内");
}

TEST_F(Fixtures, AToiletGoesToTheNearestWallAndItsRoomIsComparedWithRei28) {
  // Clicked near the toilet room's north wall: its back to the wall's inner face (3640 - 60), facing south.
  const json placed = ok("place_fixture", {{"product", "amage-tank"}, {"position", {450, 3500, 0}}});
  EXPECT_NEAR(placed["front"][1].get<double>(), -1.0, 1e-6) << placed.dump();
  EXPECT_NEAR(placed["position"][1].get<double>(), 3580 - 380, 1.0);
  EXPECT_NEAR(placed["position"][0].get<double>(), 450, 1.0);  // where clicked along the wall
  EXPECT_EQ(placed["check"]["state"], "参考値内") << placed.dump();
  EXPECT_EQ(row(3, "便所の広さ（目安）").state, "参考値内");
  // A tankless one keeps its back at the wall.
  const json tankless = ok("change_fixture", {{"id", placed["id"]}, {"product", "satis-s"}});
  EXPECT_NEAR(tankless["position"][1].get<double>(), 3580 - 635.0 / 2, 1.0);
  // 令第28条: no window, no fan.
  auto rei28 = row(4, "便所の採光・換気（令第28条）");
  EXPECT_EQ(rei28.state, "要確認");
  EXPECT_NE(rei28.details.find("換気扇も置かれていません"), std::string::npos) << rei28.details;
  EXPECT_NE(rei28.details.find("直接外気に接する窓"), std::string::npos);
  // A fan: the proviso to check.
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {450, 2500, 2100}}, {"airflow", {-1, 0}}});
  rei28 = row(4, "便所の採光・換気（令第28条）");
  EXPECT_EQ(rei28.state, "要確認");
  EXPECT_NE(rei28.details.find("ただし書き"), std::string::npos) << rei28.details;
  // A window in its outer wall.
  ok("place_openings", {{"host", west}, {"face_normal", {-1, 0, 0}}, {"at", {-60, 2700, 1000}}, {"width", 400},
                        {"height", 600}, {"sill", 1000}, {"fitting", {{"type", "sliding_double"}}}});
  rei28 = row(4, "便所の採光・換気（令第28条）");
  EXPECT_EQ(rei28.state, "参考値内") << rei28.details;
  EXPECT_FALSE(rei28.attention);
}

TEST_F(Fixtures, ThePlanDrawsTheirSymbolsAndNotTheirNames) {
  ok("place_fixture", {{"product", "lidea-1616"}, {"position", {900, 300, 0}}});
  ok("place_fixture", {{"product", "pf-6464"}, {"position", {3500, 1800, 0}}});
  ok("place_fixture", {{"product", "sierra-wall-2550"}, {"position", {2700, 3500, 0}}, {"mirrored", true}});
  sbr::draw::ViewSpec spec = sbr::draw::planView(1100.0);
  spec.depth = 1500.0;
  spec.paperScale = 100;
  const auto view = sbr::draw::makeView(modeler.document(), spec);
  ASSERT_TRUE(view) << view.error();
  bool pan = false, label = false;
  int polylines = 0;
  for (const auto& i : view->items) {
    // The pan's drain: a 45 circle at its centre (3500 - 60 - 320 from the east wall's face ...), its only arc.
    pan = pan || (i.kind == sbr::draw::Item::Kind::Arc && std::abs(i.radius - 45) < 1e-6);
    label = label || (i.kind == sbr::draw::Item::Kind::Text && i.text.find("リデア") != std::string::npos);
    polylines += i.kind == sbr::draw::Item::Kind::Polyline;
  }
  EXPECT_TRUE(pan);
  EXPECT_FALSE(label);
  EXPECT_GE(polylines, 7);
  // The bath's outline is its pan's (1646 square) around the room's middle.
  const auto symbol = sbr::draw::fixtureSymbol(*sbr::doc::fixtureProduct("lidea-1616"), gp_Pnt2d(0, 0), gp_Vec2d(0, 1), false);
  ASSERT_FALSE(symbol.empty());
  EXPECT_NEAR(symbol.front().points[1].X() - symbol.front().points[0].X(), -1646, 1e-6);
  // Not on the plan of the storey above, nor on an elevation.
  sbr::draw::ViewSpec upper = sbr::draw::planView(4100.0);
  upper.depth = 1500.0;
  const auto above = sbr::draw::makeView(modeler.document(), upper);
  if (above)
    for (const auto& i : above->items) EXPECT_FALSE(i.kind == sbr::draw::Item::Kind::Arc && std::abs(i.radius - 45) < 1e-6);
}

// Lane trialwalk2: a fixture put across a door is told (450 mm before the wall, over the door's width).
TEST_F(Fixtures, AFixtureBeforeADoorIsTold) {
  const std::string south = ok("create_wall", {{"points", {{5000, 0}, {8640, 0}}}, {"thickness", 120}, {"height", 2800}})["ids"][0];
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {6000, -60, 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  const std::string before = ok("place_fixture", {{"product", "pf-6464"}, {"position", {6000, 400, 0}}, {"front", {0, 1, 0}}})["id"];
  const std::string beside = ok("place_fixture", {{"product", "pf-6464"}, {"position", {7800, 400, 0}}, {"front", {0, 1, 0}}})["id"];
  const std::string away = ok("place_fixture", {{"product", "pf-6464"}, {"position", {6000, 2000, 0}}, {"front", {0, 1, 0}}})["id"];
  const auto& document = modeler.document();
  EXPECT_NE(sbr::doc::doorBehindFixture(document, before).find("O1"), std::string::npos) << sbr::doc::doorBehindFixture(document, before);
  EXPECT_EQ(sbr::doc::doorBehindFixture(document, beside), "");
  EXPECT_EQ(sbr::doc::doorBehindFixture(document, away), "");
}
