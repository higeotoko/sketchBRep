// Lane blankwalk6 (docs/lanes/blankwalk6.md): the third walk by the screen alone (片流れ＋吹抜け): what the core told wrongly or not at
// all. Every figure of the houses is made up for the test.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// Two storeys of 8 x 6 m, a wall across the middle of each: LDK and ホール below, a 寝室 over the LDK (or a 吹抜け) and a ホール above.
struct BlankWalk6 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string innerBelow, innerAbove, ldk, hall, upper, hallAbove;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void house(const char* upperName) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3400}}}}});
    for (const double z : {500.0, 3400.0}) {
      ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2900}, {"base", z}});
      (z < 1000 ? innerBelow : innerAbove) =
          ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"type", "interior_board"}, {"height", 2900}, {"base", z}}).at("ids")[0];
    }
    ldk = ok("create_room", {{"at", {2000, 3000}}, {"base", 500}, {"name", "LDK"}}).at("id");
    hall = ok("create_room", {{"at", {6000, 3000}}, {"base", 500}, {"name", "ホール"}}).at("id");
    upper = ok("create_room", {{"at", {2000, 3000}}, {"base", 3400}, {"name", upperName}}).at("id");
    hallAbove = ok("create_room", {{"at", {6000, 3000}}, {"base", 3400}, {"name", "廊下"}}).at("id");
    for (const auto& id : {ldk, hall, upper, hallAbove}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
  }
  void door(const std::string& wall, double z) {
    const json a = {{"host", wall}, {"face_normal", {1, 0, 0}}, {"at", {4000, 1500, z + 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0}};
    ok("place_openings", a);
    ok("set_opening_fittings", {{"host", wall}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "in"}}}});
  }
  VentilationPathRow path(const std::string& room) {
    for (const auto& r : ventilationPaths(m.document()))
      if (r.room == room) return r;
    ADD_FAILURE() << "no row";
    return {};
  }
  RoomRow row(const std::string& room) {
    for (const auto& r : roomSchedule(m.document()).rows)
      if (r.id == room) return r;
    ADD_FAILURE() << "no room";
    return {};
  }
};
}  // namespace

// A 吹抜け over a room has no 居室の区分 to be told: its air and its light are the room's below. Over no room it is left to be told, and
// what the person gave stays.
TEST_F(BlankWalk6, AVoidOverARoomIsNoHabitableRoomOfItsOwn) {
  house("吹抜け");
  EXPECT_EQ(row(upper).voidOver.size(), 1u);
  EXPECT_EQ(row(upper).daylightKind, "none");
  EXPECT_EQ(row(ldk).daylightKind, "");  // the others are asked as before
  ok("set_room_daylight", {{"id", upper}, {"kind", "dwelling"}});
  EXPECT_EQ(row(upper).daylightKind, "dwelling");
  ok("set_room_daylight", {{"id", upper}, {"kind", ""}});
  ok("delete", {{"ids", {ldk}}});
  EXPECT_EQ(row(upper).daylightKind, "");
}

// A 2F room to the fan of the 1F: by the door's undercut, then the stair; not by a door with a leaf and no undercut.
TEST_F(BlankWalk6, TheAirGoesDownTheStairToTheFan) {
  house("寝室");
  ok("set_room_daylight", {{"id", upper}, {"kind", "dwelling"}});
  door(innerAbove, 3400);
  ok("place_device", {{"kind", "supply_vent"}, {"position", {100, 3000, 5400}}, {"airflow", {1, 0}}});
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {7500, 5000, 2700}}, {"airflow", {1, 0}}});
  EXPECT_TRUE(path(upper).path.empty());
  ok("create_stair", {{"path", {{7000, 800}, {7000, 4400}}}, {"base", 500}, {"rise", 2900}, {"width", 780}});
  EXPECT_TRUE(path(upper).path.empty());  // the 寝室's door shut: no undercut yet
  EXPECT_TRUE(path(upper).attention);
  ok("place_device", {{"kind", "undercut"}, {"position", {4000, 1500, 3400}}, {"airflow", {1, 0}}});
  const auto r = path(upper);
  EXPECT_EQ(r.path, (std::vector<std::string>{"寝室", "廊下", "ホール"}));
  EXPECT_TRUE(r.reaches);
  EXPECT_FALSE(r.attention) << r.note;
  EXPECT_NE(r.note.find("階段"), std::string::npos) << r.note;  // said, not hidden
}

// An opening with no leaf passes the air; the same one with a leaf does not.
TEST_F(BlankWalk6, TheAirGoesThroughAnOpeningWithNoLeaf) {
  house("寝室");
  ok("set_room_daylight", {{"id", ldk}, {"kind", "dwelling"}});
  ok("place_device", {{"kind", "supply_vent"}, {"position", {100, 3000, 2500}}, {"airflow", {1, 0}}});
  ok("place_device", {{"kind", "exhaust_fan"}, {"position", {7500, 5000, 2700}}, {"airflow", {1, 0}}});
  EXPECT_TRUE(path(ldk).path.empty());
  ok("place_openings", {{"host", innerBelow}, {"face_normal", {1, 0, 0}}, {"at", {4000, 1500, 1500}}, {"width", 800}, {"height", 2000}, {"sill", 0}});
  EXPECT_TRUE(path(ldk).path.empty());  // what goes in it is not told yet
  ok("set_opening_no_fitting", {{"host", innerBelow}, {"no_fitting", true}});
  EXPECT_EQ(path(ldk).path, (std::vector<std::string>{"LDK", "ホール"}));
}
