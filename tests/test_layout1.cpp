// Lane layout1 (docs/lanes/layout1.md): a storey's walls, openings and rooms from its rooms' outlines (layout_storey),
// in one step. Before the lane there was no such command: every test here failed with "unknown command".
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/LayoutStorey.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Layout1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  int walls() const {
    int n = 0;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == "wall") ++n;
    return n;
  }
  int openingCount() const {
    int n = 0;
    for (const auto& o : m.document().objects())
      if (const auto list = m.openings(o.id)) n += static_cast<int>(list->size());
    return n;
  }
  // Two rooms side by side (3,640 square each) with a window to the south and a door between them.
  static json twoRooms() {
    return {{"base", 0},
            {"height", 2800},
            {"rooms",
             {{{"name", "居間"}, {"use", "居間"}, {"rect", {0, 0, 3640, 3640}},
               {"openings", {{{"side", "south"}, {"width", 1690}, {"height", 1800}, {"sill", 0}},
                             {{"to", "寝室"}}}}},
              {{"name", "寝室"}, {"use", "寝室"}, {"rect", {3640, 0, 7280, 3640}},
               {"openings", {{{"side", "east"}}, {{"to", "居間"}}}}}}}};
  }
};
}  // namespace

// The plan alone: one outer ring round the two (4 sides: the line where they meet is not a corner), one inner wall.
TEST(Layout1Plan, TwoRoomsHaveOneRingAndOneInnerWall) {
  const layout::StoreyLayout plan({{"A", {{0, 0}, {3640, 0}, {3640, 3640}, {0, 3640}}},
                                   {"B", {{3640, 0}, {7280, 0}, {7280, 3640}, {3640, 3640}}}});
  ASSERT_TRUE(plan.error().empty()) << plan.error();
  const auto walls = plan.walls();
  ASSERT_EQ(walls.size(), 2u);
  EXPECT_TRUE(walls[0].exterior);
  EXPECT_EQ(walls[0].points.size(), 5u);  // closed: 4 corners and back
  // clockwise from the lowest-left corner: the room on the right, the outside on the left (the wall tool's rule)
  EXPECT_DOUBLE_EQ(walls[0].points[1][0], 0.0);
  EXPECT_DOUBLE_EQ(walls[0].points[1][1], 3640.0);
  EXPECT_FALSE(walls[1].exterior);
  EXPECT_DOUBLE_EQ(walls[1].length, 3640.0);
}

// Three rooms along one line (a row of closets beside a hall): one inner wall on that line, never two.
TEST(Layout1Plan, ALineSharedByManyRoomsIsOneWall) {
  const layout::StoreyLayout plan({{"A", {{0, 0}, {910, 0}, {910, 910}, {0, 910}}},
                                   {"B", {{910, 0}, {1820, 0}, {1820, 910}, {910, 910}}},
                                   {"C", {{1820, 0}, {2730, 0}, {2730, 910}, {1820, 910}}},
                                   {"Hall", {{0, 910}, {2730, 910}, {2730, 1820}, {0, 1820}}}});
  ASSERT_TRUE(plan.error().empty());
  int along = 0;
  for (const auto& w : plan.walls())
    if (!w.exterior && w.points.front()[1] == 910.0 && w.points.back()[1] == 910.0) {
      ++along;
      EXPECT_DOUBLE_EQ(w.length, 2730.0);
    }
  EXPECT_EQ(along, 1);
}

TEST(Layout1Plan, OverlappingRoomsAreRefusedByName) {
  const layout::StoreyLayout plan({{"A", {{0, 0}, {2000, 0}, {2000, 2000}, {0, 2000}}},
                                   {"B", {{1000, 0}, {3000, 0}, {3000, 2000}, {1000, 2000}}}});
  EXPECT_NE(plan.error().find("重なって"), std::string::npos) << plan.error();
}

// An L: the room's point is inside it, its ring turns at the inner corner.
TEST(Layout1Plan, AnLShapedRoomHasItsPointInsideAndSixCorners) {
  const layout::StoreyLayout plan({{"L", {{0, 0}, {4000, 0}, {4000, 1000}, {1000, 1000}, {1000, 4000}, {0, 4000}}}});
  ASSERT_TRUE(plan.error().empty());
  const auto walls = plan.walls();
  ASSERT_EQ(walls.size(), 1u);
  EXPECT_EQ(walls[0].points.size(), 7u);
  const auto p = plan.inside(0);
  EXPECT_TRUE((p[0] < 1000 && p[1] < 4000) || (p[1] < 1000 && p[0] < 4000)) << p[0] << "," << p[1];
}

TEST_F(Layout1, TwoRoomsAreMadeWithTheirWallsOpeningsAndUsesInOneUndoStep) {
  const long long before = m.history().revision();
  const json r = ok("layout_storey", twoRooms());
  EXPECT_EQ(m.history().revision(), before + 1);  // one undo step
  // 4 outer walls (one per side) and 1 inner wall: the line between them is drawn once.
  EXPECT_EQ(walls(), 5);
  ASSERT_EQ(r.at("walls").size(), 2u);
  EXPECT_EQ(r.at("walls")[0].at("ids").size(), 4u);
  EXPECT_EQ(r.at("walls")[0].at("type"), "exterior_siding");
  EXPECT_EQ(r.at("walls")[1].at("type"), "interior_board");
  // The door between them asked for from both rooms: once. South window, east window, the door.
  EXPECT_EQ(r.at("openings").size(), 3u);
  EXPECT_EQ(openingCount(), 3);
  // Rooms with their uses, closed, 13.24 m2 each (3.64 x 3.64 within the wall lines).
  const json rooms = ok("list_rooms").at("rooms");
  ASSERT_EQ(rooms.size(), 2u);
  for (const auto& room : rooms) {
    EXPECT_TRUE(room.value("closed", false)) << room.dump();
    EXPECT_NEAR(room.at("area_centre").get<double>(), 13.2496, 0.01);
  }
  const json schedule = ok("room_schedule");
  EXPECT_NE(schedule.dump().find("寝室"), std::string::npos);
  // One undo takes it all back.
  m.history().undo();
  EXPECT_EQ(walls(), 0);
  EXPECT_TRUE(ok("list_rooms").at("rooms").empty());
}

TEST_F(Layout1, APreviewChangesNothingAndAnswersThePlan) {
  json args = twoRooms();
  args["preview"] = true;
  const long long before = m.history().revision();
  const json r = ok("layout_storey", args);
  EXPECT_EQ(m.history().revision(), before);
  EXPECT_EQ(walls(), 0);
  EXPECT_TRUE(r.value("preview", false));
  EXPECT_EQ(r.at("walls").size(), 2u);
  EXPECT_EQ(r.at("rooms")[0].at("area_m2"), 13.25);
  EXPECT_EQ(api.effectOf(json{{"command", "layout_storey"}, {"args", args}}.dump()), api::CommandApi::Effect::Read);
}

// Made again on the same storey: what stands is kept, nothing drawn twice; a wall drawn by hand there is asked about,
// never taken away unasked.
TEST_F(Layout1, MadeAgainKeepsWhatStandsAndAsksAboutHandDrawnWalls) {
  ok("layout_storey", twoRooms());
  ASSERT_EQ(walls(), 5);
  json again = ok("layout_storey", twoRooms());
  EXPECT_EQ(walls(), 5);
  EXPECT_TRUE(again.at("walls").empty()) << again.at("walls").dump();
  EXPECT_EQ(again.at("kept_walls").size(), 5u);
  EXPECT_EQ(openingCount(), 3);  // the openings there are kept, not cut again
  EXPECT_EQ(ok("list_rooms").at("rooms").size(), 2u);
  // A wall drawn by hand inside the 寝室 (a closet's side): not in the plan.
  const json hand = ok("create_wall", {{"points", {{5460, 1820}, {5460, 3640}}}, {"type", "interior_board"}, {"height", 2800}});
  ASSERT_EQ(walls(), 6);
  json preview = twoRooms();
  preview["preview"] = true;
  const json asked = ok("layout_storey", preview);
  ASSERT_EQ(asked.at("not_in_plan").size(), 1u);
  EXPECT_TRUE(asked.contains("question"));
  const json refused = run("layout_storey", twoRooms());
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_NE(refused.value("error", std::string()).find("others"), std::string::npos);
  EXPECT_EQ(walls(), 6);
  json keep = twoRooms();
  keep["others"] = "keep";
  ok("layout_storey", keep);
  EXPECT_EQ(walls(), 6);
  json remove = twoRooms();
  remove["remove"] = hand.at("ids");
  ok("layout_storey", remove);
  EXPECT_EQ(walls(), 5);
}

// The wall types the project already uses, and grid line names for the rooms.
TEST_F(Layout1, TheProjectsWallTypesAndGridNamesAreUsed) {
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {3640, 3640}}, {"y_spacings", {3640}}});
  ok("create_wall", {{"points", {{0, 8000}, {3000, 8000}}}, {"type", "exterior_metal"}, {"height", 2800}});
  const json r = ok("layout_storey", {{"base", 0}, {"height", 2800},
                                      {"rooms", {{{"name", "A"}, {"rect", {{"x", {"X1", "X2"}}, {"y", {"Y1", "Y2"}}}}},
                                                 {{"name", "B"}, {"rect", {{"x", {"X2", "X3"}}, {"y", {"Y1", "Y2"}}}}}}},
                                      {"others", "keep"}});
  EXPECT_EQ(r.at("wall_types").at("exterior"), "exterior_metal");
  EXPECT_EQ(r.at("wall_types").at("from"), "model");
  EXPECT_DOUBLE_EQ(r.at("walls")[1].at("points")[0][0].get<double>(), 3640.0);
}

// The walls go up to the next level; a refused piece takes everything back.
TEST_F(Layout1, TheWallsReachTheNextLevelAndARefusedPieceTakesAllBack) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3400}}}}});
  json args = twoRooms();
  args.erase("base");
  args.erase("height");
  args["level"] = "1FL";
  const json r = ok("layout_storey", args);
  EXPECT_DOUBLE_EQ(r.at("storey").at("height").get<double>(), 2900.0);
  // An opening wider than its wall: refused before anything is made.
  json bad = twoRooms();
  bad["base"] = 4000;
  bad["rooms"][0]["openings"][0]["width"] = 5000;
  const int had = walls();
  const json refused = run("layout_storey", bad);
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_EQ(walls(), had);
  // A finish the room command refuses: everything of that call is taken back.
  json wrong = twoRooms();
  wrong["base"] = 8000;
  wrong["rooms"][0]["finish"] = {{"ceiling_height", 5}};
  const long long before = m.history().revision();
  const json refused2 = run("layout_storey", wrong);
  EXPECT_FALSE(refused2.value("ok", true));
  EXPECT_EQ(walls(), had);
  EXPECT_EQ(m.history().revision(), before);
}

// Inside a batch / propose (the screen's preview): one step with the rest.
TEST_F(Layout1, ItRunsInsideABatchAsOneStep) {
  const long long before = m.history().revision();
  ok("batch", {{"commands", {{{"command", "layout_storey"}, {"args", twoRooms()}},
                             {{"command", "create_text"}, {"args", {{"text", "メモ"}, {"position", {0, -1000, 0}}}}}}}});
  EXPECT_EQ(m.history().revision(), before + 1);
  EXPECT_EQ(walls(), 5);
  const json r = run("batch", {{"commands", {{{"command", "layout_storey"}, {"args", [] {
                                                json a = twoRooms();
                                                a["base"] = 5000;
                                                a["rooms"][0]["finish"] = {{"ceiling_height", 5}};
                                                return a;
                                              }()}}}}});
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_EQ(walls(), 5);
}

// A straight outer wall asked to be two walls at a point (where the part under a lower roof starts): two, end to end.
TEST_F(Layout1, AnOuterWallIsSplitWhereAsked) {
  json args = twoRooms();
  args["split_at"] = {{7280, 3000}};
  const json r = ok("layout_storey", args);
  EXPECT_EQ(r.at("walls")[0].at("ids").size(), 5u);  // 4 sides, the east one in two
  EXPECT_EQ(walls(), 6);
  // An opening across the split: refused with the reason, nothing made.
  json across = twoRooms();
  across["base"] = 4000;
  across["split_at"] = {{7280, 1820}};
  const json refused = run("layout_storey", across);
  EXPECT_NE(refused.value("error", std::string()).find("split_at"), std::string::npos) << refused.dump();
  EXPECT_EQ(walls(), 6);
}

// Lane shapes3 (B-2): a wall that stops at the face of a thick one it meets (its end 65 or more short of the crossing) was refused
// as "not on" its own bays, and layout_bearing_walls left it out without a word.
TEST_F(Layout1, AWallStoppingAtAnothersFaceTakesABearingWall) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "桁天端"}, {"elevation", 3400}}}}});
  const json out = ok("create_wall", {{"points", json::array({{0, 0}, {0, 3640}, {7280, 3640}, {7280, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"base", 600}, {"height", 2800}});
  const json in = ok("create_wall", {{"points", json::array({{3705, 1820}, {7215, 1820}})}, {"type", "interior_board"}, {"base", 600}, {"height", 2800}});
  ok("create_wall", {{"points", json::array({{3640, 65}, {3640, 3575}})}, {"type", "interior_board"}, {"base", 600}, {"height", 2800}});
  const json seen = ok("generate_frame", {{"from_walls", true}});
  ok("generate_frame", {{"from_walls", true}, {"preview", false}, {"expected_revision", seen.value("revision", -1)}});
  const std::string wall = in.at("ids").at(0);
  const json r = ok("add_bearing_wall", {{"wall", wall}, {"from", json::array({3640, 1820})}, {"to", json::array({4550, 1820})}, {"kind", "brace_45x90"}});
  EXPECT_EQ(r.dump().find("の上にありません"), std::string::npos) << r.dump().substr(0, 800);  // (the calculation's floors are asked for first)
  const json whole = ok("add_bearing_wall", {{"wall", wall}, {"kind", "brace_45x90"}});
  EXPECT_EQ(whole.dump().find("の上にありません"), std::string::npos) << whole.dump().substr(0, 800);
}
