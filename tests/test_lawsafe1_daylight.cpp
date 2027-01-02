// Lane lawsafe1, chapter Daylight: where 採光・天井高・床高・手すり・通路 read 「参考値内」/「対象外」 though the building may fall
// short. Each test is on a house of its own and fails before the fix of the finding named (D1 ...). All sources are made up.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SitePassage.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct LawSafe1Daylight : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json ring(double x0, double y0, double x1, double y1) {
    return json::array({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}});
  }
  // The walls' ids; of a ring: south, east, north, west.
  std::vector<std::string> walls(const json& points, double base, double height) {
    return ok("create_wall", {{"points", points}, {"thickness", 120}, {"height", height}, {"base", base}})
        .at("ids")
        .get<std::vector<std::string>>();
  }
  void southWindow(const std::string& wall, double width, double height, double sill) {
    ok("place_openings", {{"host", wall}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", width}, {"height", height}, {"sill", sill}});
  }
  void site(const json& points) {
    const std::string outline = ok("create_polygon", {{"points", points}}).at("id");
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_site_zone", {{"zone", "residential"}, {"source", "架空の都市計画図"}});
  }
  void plainSite() { site({{-5000, -1500, 0}, {13000, -1500, 0}, {13000, 10000, 0}, {-5000, 10000, 0}}); }
  std::string room(double x, double y, const std::string& name, bool habitable = true) {
    const std::string id = ok("create_room", {{"at", {x, y}}, {"name", name}}).at("id");
    if (habitable) ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}});
    return id;
  }
  double factor(const std::string& host) {
    for (const DaylightFactorEstimate& e : daylightFactorEstimates(m.document()))
      if (e.host == host) {
        EXPECT_TRUE(e.problem.empty()) << e.problem;
        return e.factor;
      }
    ADD_FAILURE() << "no estimate";
    return -1;
  }
  PermitCheck law(const std::string& item) {
    for (const PermitCheck& r : permitRoomLawChecks(m.document()))
      if (r.item == item) return r;
    return PermitCheck{};
  }
  PermitCheck ceiling() { return law("居室の天井の高さ"); }
  void levels(double gl) { ASSERT_TRUE(m.setLevels({{"", "GL", gl}, {"", "1FL", 0}})); }
  void vents() {
    ok("set_structural_specs", {{"underfloor_vent", "vents"}, {"vent_spacing_mm", 4000}, {"vent_area_cm2", 300},
                                {"rodent_guard", true}, {"source", "架空の仕様書"}});
  }
};
}  // namespace

// D1, 令20条2項1号: the parts set back from the plumb line over the opening count too: the 2nd floor's wall 910 behind the
// 1st's. (1440 + 910) / (5600 - 1450) x 6 - 1.4 = 1.998 (2.13 at the 100 mm step before it), not the 1st wall's 3.0.
TEST_F(LawSafe1Daylight, TheUpperStoreySetBackCounts) {
  const auto lower = walls(ring(0, 0, 8000, 5000), 0, 2700);
  walls(ring(0, 910, 8000, 5000), 2700, 2900);
  southWindow(lower[0], 1600, 1100, 900);
  plainSite();
  const double f = factor(lower[0]);
  EXPECT_LT(f, 2.2);
  EXPECT_GT(f, 1.9);
  for (const DaylightFactorEstimate& e : daylightFactorEstimates(m.document()))
    if (e.host == lower[0]) {
      EXPECT_NEAR(e.horizontal, 2350, 1.0);  // to the 2nd floor wall's face
      EXPECT_NEAR(e.vertical, 4150, 1.0);
      EXPECT_NE(e.basis.find("後退した部分"), std::string::npos) << e.basis;
    }
}

// D1: with a roof over it and nothing set back, the measure is the eaves' as before, though the ridge is higher.
TEST_F(LawSafe1Daylight, AHouseWithNothingSetBackIsMeasuredAsBefore) {
  const auto w = walls(ring(0, 0, 8000, 5000), 0, 5000);
  southWindow(w[0], 1600, 1100, 900);
  ok("create_roof", {{"outline", json::array({{0, 0}, {8000, 0}, {8000, 5000}, {0, 5000}})}, {"kind", "gable"},
                     {"height", 5000}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  plainSite();
  for (const DaylightFactorEstimate& e : daylightFactorEstimates(m.document()))
    if (e.host == w[0]) {
      EXPECT_NEAR(e.horizontal, 1500 - 600, 1.0);
      EXPECT_EQ(e.basis.find("後退"), std::string::npos) << e.basis;
      EXPECT_EQ(e.basis.find("要確認"), std::string::npos) << e.basis;
    }
}

// D2: a boundary not parallel to the wall (1 in 4): the end of the opening nearer to it has its own distance:
// (1441 - 799 / 4) / 3550 x 6 - 1.4 = 0.698, not the middle's 1.035.
TEST_F(LawSafe1Daylight, ASlantedBoundaryIsMeasuredAtTheNearerEnd) {
  const auto w = walls(ring(0, 0, 8000, 5000), 0, 5000);
  southWindow(w[0], 1600, 1100, 900);
  site({{-3000, -3250, 0}, {11000, 250, 0}, {11000, 10000, 0}, {-3000, 10000, 0}});  // y = -1500 at the window's middle
  EXPECT_NEAR(factor(w[0]), 0.698, 0.01);
  for (const DaylightFactorEstimate& e : daylightFactorEstimates(m.document()))
    if (e.host == w[0]) EXPECT_NE(e.basis.find("要確認"), std::string::npos) << e.basis;
}

// D3, 令116条の2第1項1号 with 令2条1項3号: 1/20 of the floor by the walls' centre lines (40 m2: 2.0), not the inner area.
TEST_F(LawSafe1Daylight, OneTwentiethIsOfTheFloorByTheCentreLines) {
  levels(-600);
  const auto w = walls(ring(0, 0, 8000, 5000), 0, 2700);
  southWindow(w[0], 1760, 1110, 900);  // 1.954 m2
  ok("set_opening_daylight", {{"host", w[0]}, {"factor", 1.0}, {"basis", "架空の値"}});
  room(4000, 2500, "寝室");
  EXPECT_EQ(daylightWindowlessRooms(m.document()).windowless, "寝室");
}

// D4, 法28条4項: two rooms are one, not three: B's window does not serve A + B and C + B.
TEST_F(LawSafe1Daylight, AWindowServesOnePairOnly) {
  levels(-600);
  const auto w = walls(ring(0, 0, 12000, 4000), 0, 2700);
  for (const double x : {4000.0, 8000.0}) walls(json::array({{x, 0}, {x, 4000}}), 0, 2700);
  southWindow(w[0], 2400, 2000, 100);  // in the middle: B's. 4.8 m2 >= 32 / 7, < 48 / 7
  ok("set_opening_daylight", {{"host", w[0]}, {"factor", 1.0}, {"basis", "架空の値"}, {"ventilation_m2", 2.4}});
  const std::string a = room(2000, 2000, "和室A"), b = room(6000, 2000, "和室B"), c = room(10000, 2000, "和室C");
  const auto within = [&] {
    int n = 0;
    for (const RoomOpeningInput& r : roomOpeningInputs(m.document()).rooms) n += roomDaylightCheck(r).daylightState == "参考値内";
    return n;
  };
  ok("set_room_ventilation", {{"id", a}, {"joined_with", b}});
  EXPECT_EQ(within(), 2);
  ok("set_room_ventilation", {{"id", c}, {"joined_with", b}});
  EXPECT_LE(within(), 2);
}

// D4: a storey copied: its rooms are joined to each other, not to the rooms below.
TEST_F(LawSafe1Daylight, CopiedRoomsAreJoinedToEachOther) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  walls(ring(0, 0, 8000, 4000), 0, 3000);
  walls(json::array({{4000, 0}, {4000, 4000}}), 0, 3000);
  const std::string a = room(2000, 2000, "和室A"), b = room(6000, 2000, "和室B");
  ok("set_room_ventilation", {{"id", a}, {"joined_with", b}});
  ok("copy_storey", {{"from", "1FL"}, {"to", "2FL"}});
  int copies = 0;
  const auto rows = roomSchedule(m.document()).rows;
  for (const RoomRow& r : rows) {
    if (r.id == a || r.id == b) continue;
    ++copies;
    for (const RoomRow& other : rows)
      if (other.id == r.joinedWith) {
        EXPECT_NEAR(other.at.Z(), 3000, 1.0);
        EXPECT_EQ(other.joinedWith, r.id);
      }
    EXPECT_FALSE(r.joinedWith.empty());
  }
  EXPECT_EQ(copies, 2);
}

// D5, 令21条1項: a room not said to be a 居室 or not is no reason for 「参考値内」.
TEST_F(LawSafe1Daylight, AnUndecidedRoomLeavesTheCeilingRowOpen) {
  levels(-600);
  walls(ring(0, 0, 8000, 4000), 0, 2700);
  walls(json::array({{4000, 0}, {4000, 4000}}), 0, 2700);
  ok("set_room_finish", {{"id", room(2000, 2000, "寝室")}, {"ceiling_height", 2400}});
  ok("set_room_finish", {{"id", room(6000, 2000, "室A", false)}, {"ceiling_height", 2000}});
  EXPECT_NE(ceiling().state, "参考値内") << ceiling().details;
  EXPECT_NE(ceiling().details.find("室A"), std::string::npos) << ceiling().details;
}

// D6, 令21条2項: a sloped ceiling that cannot be worked out (no roof over it) has no average: not the height typed in.
TEST_F(LawSafe1Daylight, ASlopedCeilingNotWorkedOutIsNotTheTypedHeight) {
  levels(-600);
  walls(ring(0, 0, 6000, 4000), 0, 2700);
  ok("set_room_finish", {{"id", room(3000, 2000, "寝室")}, {"ceiling_height", 2400}, {"ceiling_shape", "sloped"}});
  EXPECT_NE(ceiling().state, "参考値内") << ceiling().details;
}

// D7, 令21条2項: measured from the room's own floor: 300 higher, 300 less.
TEST_F(LawSafe1Daylight, TheSlopedAverageIsFromTheRoomsFloor) {
  levels(-600);
  walls(ring(0, 0, 6000, 4000), 0, 2700);
  ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "gable"},
                     {"height", 2700}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  const std::string id = room(3000, 2000, "寝室");
  const auto average = [&] {
    for (const RoomRow& r : roomSchedule(m.document()).rows)
      if (r.id == id && r.ceilingSloped) return r.ceilingHeight;
    ADD_FAILURE() << "no sloped ceiling";
    return 0.0;
  };
  ok("set_room_finish", {{"id", id}, {"ceiling_shape", "sloped"}});
  const double flat = average();
  ok("set_room_finish", {{"id", id}, {"ceiling_shape", "sloped"}, {"floor_offset", 300}});
  EXPECT_NEAR(average(), flat - 300, 1.1);
}

// D8: 2,099.6 is under 2.1 m (rounded to 2,100 before it was compared).
TEST_F(LawSafe1Daylight, TheSlopedAverageIsNotRoundedUpToTheLimit) {
  levels(-600);
  walls(ring(0, 0, 6000, 4000), 0, 2700);
  ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "gable"},
                     {"height", 2700}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  const std::string id = room(3000, 2000, "寝室");
  ok("set_room_finish", {{"id", id}, {"ceiling_shape", "sloped"}, {"ceiling_height", 2099.6}});  // capped level all over
  EXPECT_EQ(ceiling().state, "規定外") << ceiling().details;
}

// D9, 令22条1号: a 居室 of the lowest storey whose own floor is 200 lower: 400 over the ground.
TEST_F(LawSafe1Daylight, ALoweredFloorIsLookedAt) {
  levels(-600);
  walls(ring(0, 0, 6000, 4000), 0, 2700);
  vents();
  const std::string id = room(3000, 2000, "寝室");
  ASSERT_EQ(permitFloorHeightCheck(m.document()).state, "参考値内");
  ok("set_room_finish", {{"id", id}, {"floor_offset", -200}});
  EXPECT_NE(permitFloorHeightCheck(m.document()).state, "参考値内");
}

// D10, 令22条ただし書: a slab under one part does not cover the ground under the part on strip footings.
TEST_F(LawSafe1Daylight, ASlabUnderOnePartIsNotTheWholeHouse) {
  levels(-400);
  const auto part = [&](double x, const char* kind) {
    const std::string id = ok("create_box", {{"origin", {x, 0, -600}}, {"width", 3000}, {"depth", 3000}, {"height", 150}}).at("id");
    ok("set_attribute", {{"ids", json::array({id})}, {"key", "kind"}, {"value", kind}});
  };
  part(0, "foundation_slab");
  EXPECT_EQ(permitFloorHeightCheck(m.document()).state, "対象外");
  part(4000, "foundation_footing");
  EXPECT_NE(permitFloorHeightCheck(m.document()).state, "対象外");
}

// D11, 令127条: a room not said to be a 居室 or not leaves 「対象外」 open, as in the row of 令117条.
TEST_F(LawSafe1Daylight, AnUndecidedRoomLeavesThePassageOpen) {
  levels(-600);
  walls(ring(0, 0, 8000, 5000), 0, 2700);
  ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  room(4000, 2500, "室A", false);
  EXPECT_NE(sitePassageReview(m.document()).applies, "対象外");
}

// D12, 令128条: 120 m2 and a 2nd floor whose walls do not close (another 120): not 「200 m² 未満」, so not 900.
TEST_F(LawSafe1Daylight, AStoreyNotReadIsNotUnder200) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -600}, {"", "1FL", 0}, {"", "2FL", 3000}}));
  walls(ring(0, 0, 12000, 10000), 0, 3000);
  walls(json::array({{0, 0}, {12000, 0}, {12000, 10000}, {0, 10000}}), 3000, 2700);  // the west side is open
  EXPECT_DOUBLE_EQ(sitePassageReview(m.document()).requiredMm, 1500.0);
}

// D13: a factor put in from the model is told when the model can give none any more (a wall built before the window).
TEST_F(LawSafe1Daylight, AnOldFactorWithoutAnEstimateIsTold) {
  const auto w = walls(ring(0, 0, 8000, 5000), 0, 5000);
  southWindow(w[0], 1600, 1100, 900);
  plainSite();
  ok("apply_daylight_factors");
  EXPECT_TRUE(inputDiffers(m.document()).empty());
  walls(json::array({{1000, -700}, {7000, -700}}), 0, 5000);
  bool told = false;
  for (const InputDiffer& d : inputDiffers(m.document())) told = told || d.kind == "daylight_factor_differs";
  EXPECT_TRUE(told);
}

// D14, 令126条1項: a balcony squashed by hand: its rail is not the 1,100 kept from when it was made.
TEST_F(LawSafe1Daylight, ABalconyReshapedByHandIsAsked) {
  ASSERT_TRUE(m.setLevels({{"", "GL", -600}, {"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
  const auto w = walls(ring(0, 0, 8000, 6000), 0, 9000);
  const std::string balcony = ok("create_balcony", {{"host", w[0]}, {"at", {4000, -500}}, {"top", 3000}, {"rail_height", 1100}}).at("id");
  const std::string item = "バルコニー等の手すり（令第126条）";
  ASSERT_EQ(law(item).state, "参考値内");
  ok("scale", {{"ids", json::array({balcony})}, {"center", {4000, -500, 3000}}, {"factors", {1, 1, 0.5}}});
  EXPECT_EQ(law(item).state, "要確認");
}
