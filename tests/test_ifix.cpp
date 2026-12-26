// Lane ifix (例題I の 1 回目の比べの誤り, docs/lanes/ifix.md): from their causes, on a house of the test's own (not example I):
// a one-storey L (7,280 × 4,550 with a wing 1,820 × 1,365 on the north-east), a corner room 3,185 × 2,730 (8.69505 m²),
// a door in the north wall beside the wing, on a site between two roads (south and north).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct IFix : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string north, south, corner;
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json());
  }
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    // Clockwise (outside on the left): west, north (main), the wing's west, the wing's north, east, south.
    const json w = ok("create_wall", {{"points", {{0, 0}, {0, 4550}, {5460, 4550}, {5460, 5915}, {7280, 5915}, {7280, 0}, {0, 0}}},
                                      {"type", "exterior_siding"}, {"thickness", 120}, {"base", 0}, {"height", 2700}});
    north = w.at("ids")[1];
    south = w.at("ids")[5];
    ok("create_wall", {{"points", {{3185, 0}, {3185, 2730}}}, {"thickness", 105}, {"base", 0}, {"height", 2700}});
    ok("create_wall", {{"points", {{0, 2730}, {3185, 2730}}}, {"thickness", 105}, {"base", 0}, {"height", 2700}});
    corner = ok("create_room", {{"at", {1500, 1300}}, {"base", 0}, {"name", "寝室"}})["id"];
    ok("create_room", {{"at", {5000, 2000}}, {"base", 0}, {"name", "居間"}});
    ok("set_room_daylight", {{"id", corner}, {"kind", "dwelling"}, {"ventilation", "window"}});
    ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {4550, 4550, 1000}}, {"width", 800},
                          {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "swing_single"}, {"hinge", "right"}, {"swing", "out"}}}});
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {1592, 0, 1450}}, {"width", 1650},
                          {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "window"}}}});
    ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5915}, {0, 5915}}}, {"kind", "gable"}, {"height", 2700},
                       {"pitch", 4}, {"eave", 600}});
  }
  void site() {
    const std::string outline =
        ok("create_polygon", {{"points", {{-1500, -2500, 0}, {8780, -2500, 0}, {8780, 8415, 0}, {-1500, 8415, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "確認用"}});
    ok("set_site_road", {{"start", {-1500, -2500, 0}}, {"end", {8780, -2500, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 4.5},
                         {"source", "確認用"}});
    ok("set_site_road", {{"start", {-1500, 8415, 0}}, {"end", {8780, 8415, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 6.0},
                         {"source", "確認用"}, {"another", true}});
    ok("set_site_zone", {{"zone", "residential"}, {"source", "確認用"}});
  }
};

int textsEqual(const draw::View& v, const std::string& text) {
  int n = 0;
  for (const draw::Item& i : v.items)
    if (i.kind == draw::Item::Kind::Text && i.text == text) ++n;
  return n;
}

}  // namespace

// 誤-1: a one-storey house with no stair: 工程 5「階段」is 対象外, not 未入力 (left to do); with a storey above, 未入力 again.
TEST_F(IFix, StairIsNotApplicableToAOneStoreyHouse) {
  house();
  const auto rows = permitStairChecks(m.document());
  ASSERT_EQ(rows.size(), 1u);
  EXPECT_EQ(rows[0].state, "対象外");
  EXPECT_FALSE(rows[0].attention);
  EXPECT_NE(rows[0].details.find("平屋"), std::string::npos);
  // A 2FL given before its walls (a second storey to come; GuiPhase1 and the Schedules fixture build so): 未入力.
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2700}}}}});
  {
    const auto upper = permitStairChecks(m.document());
    ASSERT_EQ(upper.size(), 1u);
    EXPECT_EQ(upper[0].state, "未入力");
  }
  ok("create_wall", {{"points", {{0, 0}, {0, 4550}, {7280, 4550}, {7280, 0}, {0, 0}}}, {"thickness", 120}, {"base", 2700}, {"height", 2600}});
  const auto two = permitStairChecks(m.document());
  ASSERT_EQ(two.size(), 1u);
  EXPECT_EQ(two[0].state, "未入力");
}

// 誤-3: a section across a site between two roads draws both roads (each with its far side), not the second as 敷地境界線.
TEST_F(IFix, SectionDrawsEveryRoadItSeesAcross) {
  house();
  site();
  draw::ViewSpec spec = draw::sectionView(gp_Pnt(2000, 0, 0), gp_Dir(1, 0, 0));
  spec.paperScale = 100;
  spec.heightDims = true;  // as the drawing set's sections
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  EXPECT_EQ(textsEqual(*view, "道路境界線"), 2);
  EXPECT_EQ(textsEqual(*view, "道路境界線（向かい側）"), 2);
  EXPECT_EQ(textsEqual(*view, "敷地境界線"), 0) << "both sides are roads";
  int widths = 0;
  for (const draw::DimensionMark& d : view->dimensions) widths += d.text == "4,500" || d.text == "6,000";
  EXPECT_EQ(widths, 2) << "each road's width";
}

// 誤-5: a recessed porch reaching into the walls' plan: counted once (the building area is the union); its words and
// area_table's building_added_m2 say what it adds, and it is a thing to look at.
TEST_F(IFix, RecessedPorchOverTheWallsIsCountedOnceAndSaid) {
  house();
  const double before = ok("area_table").at("building_area").get<double>();
  EXPECT_NEAR(before, (7280.0 * 4550 + 1820.0 * 1365) / 1e6, 0.005);
  // Shift -455 (seen from outside, right is +: here the west): the porch's middle 455 east of the door, into the wing.
  ok("make_porch", {{"at", {4550, 4550}}, {"type", "recessed"}, {"width", 1820}, {"depth", 1365}, {"shift", -455},
                    {"recess", {{"width", 1820}, {"depth", 1365}}}, {"steps", 0}});
  const json table = ok("area_table");
  ASSERT_EQ(table.at("porches").size(), 1u);
  const json& p = table.at("porches")[0];
  // The wing's wall-core plan meets the main one at its walls' joins: the overlap is about 455 × 1,365 (within 0.01 m²).
  const double whole = 1820.0 * 1365 / 1e6, over = 455.0 * 1365 / 1e6;
  const double added = p.at("building_added_m2").get<double>();
  EXPECT_NEAR(p.at("building_m2").get<double>(), whole, 0.001);
  EXPECT_NEAR(added, whole - over, 0.01);
  EXPECT_NEAR(table.at("building_area").get<double>(), before + added, 0.001) << "the table adds up: the walls' plan + what the porch adds";
  EXPECT_NE(p.at("building_text").get<std::string>().find("は各階の壁芯の範囲と重なり"), std::string::npos) << p.dump();
  bool said = false;
  for (const auto& l : p.at("look_at")) said = said || l.get<std::string>().find("外から見て右が＋") != std::string::npos;
  EXPECT_TRUE(said) << p.dump();
}

// 誤-2: on the papers, a room's area and the daylight table are cut as the permit's areas (8.69505 → 8.69), what is needed
// rounded up.
TEST_F(IFix, RoomAndDaylightAreasAreCutAsThePermitWritesThem) {
  house();
  site();
  const RoomSchedule rooms = roomSchedule(m.document());
  const auto room = std::find_if(rooms.rows.begin(), rooms.rows.end(), [&](const RoomRow& r) { return r.id == corner; });
  ASSERT_NE(room, rooms.rows.end());
  EXPECT_NEAR(room->centreArea, 3185.0 * 2730, 1.0);
  EXPECT_EQ(roomTagText(m.document(), *room), "寝室  8.69 m²");
  const draw::Table t = scheduleTable(m.document(), 6);
  ASSERT_FALSE(t.rows.empty());
  EXPECT_EQ(t.rows[0][0], "寝室");
  EXPECT_EQ(t.rows[0][3], "8.69");
  EXPECT_EQ(t.rows[0][5], "1.81") << "1.65 × 1.1 = 1.815";
  ok("set_drawing_choices", {{"area_rounding", "round"}});
  EXPECT_EQ(roomTagText(m.document(), *room), "寝室  8.70 m²");
}

// 誤-7: the daylight's vertical distance: by default to the top of the part over the opening (the roof's upper face, the
// safe side: 令20条2項1号 names no face); chosen, past the wall to the eaves' underside. 誤-6: a window facing a road
// is measured to the road's far side.
TEST_F(IFix, DaylightHeightIsMeasuredWhereChosen) {
  house();
  site();
  const auto find = [&]() {
    for (const DaylightFactorEstimate& e : daylightFactorEstimates(m.document()))
      if (e.host == south && e.problem.empty()) return e;
    ADD_FAILURE() << "no estimate for the south window";
    return DaylightFactorEstimate{};
  };
  const DaylightFactorEstimate top = find();
  EXPECT_TRUE(top.facesRoad);
  EXPECT_GT(top.horizontal, 2500.0 + 4500.0 - 700.0) << "to the road's far side";
  EXPECT_NE(top.basis.find("上端"), std::string::npos) << top.basis;
  ok("set_drawing_choices", {{"daylight_height", "underside"}});
  const DaylightFactorEstimate under = find();
  EXPECT_GT(under.vertical, 0.0);
  EXPECT_LT(under.vertical, top.vertical) << "the eaves' underside is lower than the roof's upper face";
  EXPECT_NE(under.basis.find("下端"), std::string::npos) << under.basis;
  EXPECT_FALSE(call("set_drawing_choices", {{"daylight_height", "middle"}}).value("ok", true)) << "an unknown value";
  ok("set_drawing_choices", {{"daylight_height", "top"}});
  EXPECT_EQ(m.document().settings().drawingStyle.find("daylight_height"), std::string::npos) << "the default is not written";
}
