// Lane sheeteyes2 (docs/lanes/sheeteyes2.md): what eyes found on the submitted sheets of the examples, each on a house of the
// test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SeismicLoad.h"
#include "sbr/doc/SheetAgreement.h"
#include "sbr/doc/SubmissionSet.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct SheetEyes2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json());
  }
  std::string box(double x, double y, double z, double w, double d, double h, const char* kind) {
    const std::string id = ok("create_box", {{"origin", {x, y, z}}, {"width", w}, {"depth", d}, {"height", h}})["id"];
    ok("set_attribute", {{"ids", {id}}, {"key", "kind"}, {"value", kind}});
    return id;
  }
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  }
  void walls(double base = 0, double height = 2700) {
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"type", "exterior_siding"},
                              {"base", base}, {"height", height}});
  }
};

draw::Item words(const std::string& text, double y) {
  draw::Item i;
  i.kind = draw::Item::Kind::Text;
  i.pen = draw::Pen::Text;
  i.text = text;
  i.height = 2.5;
  i.points = {gp_Pnt2d(1000, y)};
  return i;
}
}  // namespace

// 例題I の A-37〜A-39: notes that begin 「要確認：」 were not counted, for the 「。」 at their end.
TEST(SheetEyes2Words, ANoteThatBeginsWithTheMarkIsAThingLeft) {
  draw::Sheet sheet;
  sheet.scale = 100;
  sheet.items = {words("注2　要確認：AW2 の採光補正係数を確かめる。", 1000), words("入力の無い欄は「未入力」と書く。", 3000),
                 words("要確認：経路の先の排気がレンジフードだけです。", 5000), words("電源周波数：未入力", 7000),
                 words("比べて違えば要確認と書く。", 9000)};
  const auto [missing, look] = unfinishedWords(sheet);
  EXPECT_EQ(missing, 1);
  EXPECT_EQ(look, 2);
}

// 例題E・I・K: where the window's end set the ratio, the ★D line ran from there to the point across from its middle.
TEST_F(SheetEyes2, TheDaylightDistanceIsSquareToTheBoundary) {
  levels();
  walls();
  ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {3000, 0, 1450}}, {"width", 1650}, {"height", 1100}, {"sill", 900}});
  box(3600, -900, 2500, 2000, 900, 100, "roof");  // over the window's right end only
  ok("set_site_boundary", {{"points", {{-3000, -4000}, {9000, -4000}, {9000, 8000}, {-3000, 8000}}}, {"source", "架空の測量図"}});
  ok("set_site_zone", {{"zone", "residential"}, {"source", "架空の都市計画図"}});
  int measured = 0;
  for (const auto& e : daylightFactorEstimates(m.document())) {
    if (!e.problem.empty()) continue;
    ++measured;
    const gp_Vec line(gp_Pnt(e.top.X(), e.top.Y(), 0), gp_Pnt(e.boundaryPoint.X(), e.boundaryPoint.Y(), 0));
    EXPECT_LT(line.Crossed(gp_Vec(e.outward)).Magnitude(), 1.0) << e.top.X() << " / " << e.boundaryPoint.X();
    EXPECT_NEAR(line.Magnitude(), e.horizontal, 1.0);
    EXPECT_GT(e.top.X(), 3500.0);
  }
  EXPECT_EQ(measured, 1);
}

// 例題G・J: a canopy on a wall of a build-up, from the line the building area is counted by.
TEST_F(SheetEyes2, ACanopyIsCountedFromTheWallsCentreLine) {
  levels();
  walls();
  ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {3000, 0, 1000}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
  ok("make_porch", {{"at", {3000, 0}}, {"width", 3000}, {"depth", 1500}, {"canopy", {{"depth", 1500}, {"extra", 0}}},
                    {"posts", {{-1300, 1300}, {1300, 1300}}}});
  const auto counts = porchCounts(m.document(), [](double x, double y) { return x > 0 && x < 6000 && y > 0 && y < 4000; });
  ASSERT_EQ(counts.size(), 1u);
  ASSERT_FALSE(counts[0].building.empty()) << counts[0].buildingText;
  double top = -1e300;
  for (const auto& part : counts[0].building)
    for (const auto& p : part) top = std::max(top, p.Y());
  EXPECT_NEAR(top, 0.0, 0.05);  // no strip between the house and the porch
}

// 例題F・K・N: the 5 m range over a wall that belongs to the storey below.
TEST_F(SheetEyes2, AOneStoreyPartHasNoUpperStoreysFireRange) {
  levels();
  const std::string site = ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {-3000, -500, 0}}, {"end", {11000, -500, 0}}, {"source", "道路台帳"}, {"width_m", 4}});
  ok("set_fire_spread_conditions", {{"boundaries", json::array()}, {"parallel_road_confirmed", true}, {"source", "調査票"}});
  const auto wall = [&](double height) {
    return ok("create_wall", {{"points", {{6000, 0}, {6000, 6000}}}, {"base", 0}, {"height", height}, {"type", "exterior_siding"},
                              {"outside", "right"}})["ids"][0].get<std::string>();
  };
  const std::string low = wall(3900);  // to a lower roof, 900 over 2FL
  auto areas = fireSpreadAreas(m.document(), gp_Dir(1, 0, 0));
  ASSERT_EQ(areas.size(), 1u);
  EXPECT_EQ(areas[0].metres, 3);
  double top = -1e300;
  for (const auto& p : areas[0].corners) top = std::max(top, p.Z());
  EXPECT_NEAR(top, 3900, 1.0);
  ok("delete", {{"ids", {low}}});
  wall(5800);  // through both storeys: a range of each
  areas = fireSpreadAreas(m.document(), gp_Dir(1, 0, 0));
  EXPECT_EQ(areas.size(), 2u);
}

// 例題F・G・K・N: vents moved off the columns stood on the studs, and nothing said so; a brace is a fault, a stud a remark.
TEST_F(SheetEyes2, AVentsHoleOnAStudOrABraceIsTold) {
  levels();
  walls();
  box(2260, -52.5, 0, 30, 105, 2700, "stud");
  const std::string vent = ok("place_device", {{"kind", "supply_vent"}, {"position", {2275, 100, 2100}}, {"airflow", {0, 1}}, {"note", "100φ FL+2100"}})["id"];
  auto issues = deviceHoleIssues(m.document());
  ASSERT_EQ(issues.size(), 1u);
  EXPECT_TRUE(issues[0].stud);
  EXPECT_TRUE(has(issues[0].text, "間柱に 30 mm")) << issues[0].text;
  const auto row = [&] {
    for (const PermitCheck& r : sheetAgreementChecks(m.document()))
      if (r.item == "換気の穴と柱・梁・窓") return r;
    return PermitCheck{};
  };
  const auto told = [&] {
    const auto findings = sheetAgreementFindings(m.document());
    return std::any_of(findings.begin(), findings.end(), [](const auto& f) { return f.kind == "vent_hole_blocked"; });
  };
  EXPECT_EQ(row().state, "参考");
  EXPECT_FALSE(told());
  // a brace from (3000, 0) up to (3900, 2700): at 2,100 it is at x = 3,700
  const std::string brace = ok("create_polygon", {{"points", {{2950, -15, 0}, {3050, -15, 0}, {3950, -15, 2700}, {3850, -15, 2700}}}})["id"];
  ok("extrude", {{"id", brace}, {"distance", 30}});
  ok("set_attribute", {{"ids", {brace}}, {"key", "kind"}, {"value", "brace"}});
  ok("change_device", {{"id", vent}, {"position", {3700, 100, 2100}}});
  issues = deviceHoleIssues(m.document());
  ASSERT_EQ(issues.size(), 1u);
  EXPECT_FALSE(issues[0].stud);
  EXPECT_TRUE(has(issues[0].text, "筋かいに")) << issues[0].text;
  EXPECT_EQ(row().state, "要確認");
  EXPECT_TRUE(told());
  // the other half of its bay: inside the brace's box, clear of the brace
  ok("change_device", {{"id", vent}, {"position", {3300, 100, 2100}}});
  EXPECT_TRUE(deviceHoleIssues(m.document()).empty());
}

// 例題G・H・K: a kitchen's tap and drain at the middle of its counter, beside the sink (in 例題G by the cooker).
TEST_F(SheetEyes2, AKitchensPipesAreAtItsSink) {
  const auto kitchens = fixtureProductsOf("kitchen");
  ASSERT_FALSE(kitchens.empty());
  levels();
  walls();
  std::vector<double> across;
  for (const bool mirrored : {false, true}) {
    ok("place_fixture", {{"product", kitchens.front()->id}, {"position", {3000, 3000, 0}}, {"mirrored", mirrored}});
    const auto plumbing = fixturePlumbing(m.document());
    ASSERT_EQ(plumbing.size(), 1u);
    const gp_Vec left = gp_Vec(0, 0, 1).Crossed(gp_Vec(fixturesIn(m.document()).at(0).front));
    across.push_back(gp_Vec(plumbing[0].position, plumbing[0].at).Dot(left));
    ok("undo");
  }
  EXPECT_GT(std::abs(across[0]), 300.0);  // at one end of the counter, not its middle
  EXPECT_NEAR(across[0], -across[1], 1.0);  // and at the other end when it is mirrored
}

// The weights asked for a bay window under a kind no object has: its weight was neither counted nor told as missing.
TEST_F(SheetEyes2, ABayWindowIsAskedForItsWeight) {
  levels();
  walls();
  const auto bays = [&] {
    const json report = json::parse(seismicForceReport(m.document()));  // named: a temporary would be gone in the loop
    for (const json& o : report.at("others"))
      if (o.value("key", std::string()) == "bay_window") return o.value("amount", 0.0);
    return 0.0;
  };
  EXPECT_EQ(bays(), 0.0);
  box(2000, -500, 900, 1600, 400, 1200, "baywindow");
  EXPECT_EQ(bays(), 1.0);
}

// A low wall as high as the cut that looks for rooms (1,100 over the floor) stands in its room as a railing does: the room
// keeps its inner area. A wall to the ceiling in the same place ends in the room, and the inner area is not given.
TEST_F(SheetEyes2, ALowWallInARoomLeavesItsInnerArea) {
  levels();
  walls(3000.0);
  ok("create_room", {{"name", "ホール"}, {"at", {4000, 3000}}, {"base", 3000}});
  for (const double height : {1100.0005, 2700.0}) {  // the height as the solid gives it back
    ok("create_wall", {{"points", {{2000, 0}, {2000, 2000}}}, {"type", "interior_board"}, {"base", 3000}, {"height", height}});
    const auto rooms = Modeler::roomsIn(m.document());
    ASSERT_EQ(rooms.size(), 1u);
    EXPECT_TRUE(rooms[0].closed);
    EXPECT_EQ(rooms[0].innerKnown, height < 1200) << height;
    ok("undo");
  }
}
