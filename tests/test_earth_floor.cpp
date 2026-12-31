// Lane doma (docs/lanes/doma.md, docs/428 P0'): an earth floor (土間: a 玄関's) as a shape. A room, or a part of a room,
// made one: the floors opened, the frame's floor framing gone inside it and a sill all round, the foundation's 土間
// コンクリート between the stems, the 上がり框, the envelope's 土間床等 from its outline; one undo step; told when not made.
#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <Bnd_Box.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EarthFloor.h"
#include "sbr/doc/FoundationInsulation.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct EarthFloors : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl = 0;
  std::string frameId, slabId, hall, entrance, innerWall;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json::object());
  }
  // A one-storey frame of 6 x 4 bays, outer walls, a floor made by the slab tool over it.
  void house(bool strip = true, bool foundation = true) {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    frameId = f.at("frame");
    const std::string id = f.at("levels").at("first_fl");
    for (const auto& l : m.levels())
      if (l.id == id) fl = l.elevation;
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"},
                       {"height", 2400}, {"base", fl}});
    slabId = ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}}).at("id");
    if (foundation) {
      json inputs = {{"frame", frameId}};
      if (!strip) inputs["type"] = "mat";
      ok("generate_foundation", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    }
  }
  // The 玄関 walled off at the south-east corner (bays 4..6 x 0..2), a door to the hall in its west wall.
  void entranceRoom() {
    const json w = ok("create_wall", {{"points", json::array({{4 * M, 0}, {4 * M, 2 * M}, {6 * M, 2 * M}})}, {"type", "interior_board"},
                                      {"height", 2400}, {"base", fl}});
    innerWall = w.at("ids")[0];
    ok("place_openings", {{"host", innerWall}, {"face_normal", {-1, 0, 0}}, {"at", {4 * M, M, fl + 1000}}, {"width", 800},
                          {"height", 2000}, {"sill", 0}});
    entrance = ok("create_room", {{"at", {5 * M, M}}, {"base", fl}, {"name", "玄関"}}).at("id");
    hall = ok("create_room", {{"at", {2 * M, 3 * M}}, {"base", fl}, {"name", "ホール"}}).at("id");
  }
  std::array<double, 6> box(const std::string& id) const {
    std::array<double, 6> a{};
    m.document().worldBounds(*m.document().find(id)).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
    return a;
  }
  double volume(const std::string& id) const { return geom::volume(m.document().worldShape(*m.document().find(id))); }
  std::vector<std::string> ofKind(const std::string& kind) const {
    std::vector<std::string> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == kind) out.push_back(o.id);
    return out;
  }
  // A sill of the frame lying over plan point (x, y)?
  bool sillAt(double x, double y) const {
    for (const auto& o : m.document().objects()) {
      if (o.isContainer() || o.shape.IsNull()) continue;
      const auto* instance = std::get_if<ComponentInstance>(&o.recipe.base);
      const auto* def = instance ? m.document().findDefinition(instance->definitionId) : nullptr;
      const auto own = o.attributes.find("kind");
      const std::string kind = own != o.attributes.end() ? own->second
                               : def && def->objects.size() == 1 && def->objects[0].attributes.count("kind") ? def->objects[0].attributes.at("kind")
                                                                                                              : std::string();
      if (kind != "sill") continue;
      const Bnd_Box b = m.document().worldBounds(o);
      const gp_Pnt lo = b.CornerMin(), hi = b.CornerMax();
      if (x > lo.X() - 1 && x < hi.X() + 1 && y > lo.Y() - 1 && y < hi.Y() + 1) return true;
    }
    return false;
  }
  json earth(const std::string& room) {
    const json all = ok("earth_floors");  // kept: a range-for over a temporary's member would dangle
    for (const auto& e : all.at("earth_floors"))
      if (e.at("room") == room) return e;
    return json();
  }
  json envelopeRow(const std::string& part, const std::string& id) {
    const json all = ok("envelope_inputs");
    for (const auto& p : all.at("parts"))
      if (p.at("part") == part && p.at("id") == id && p.at("name").get<std::string>().find("床裏側") == std::string::npos) return p;
    return json();
  }
};
}  // namespace

// A walled 玄関 made an earth floor: everything in one step, read back with nothing wrong, and undone in one step.
TEST_F(EarthFloors, AWalledRoomBecomesAnEarthFloorInOneStep) {
  house();
  entranceRoom();
  const double slabBefore = volume(slabId);
  EXPECT_FALSE(sillAt(4 * M, M));  // no sill between the hall and the 玄関 yet
  // The floor given under the FL with the frame's floor still under it: the drawing set's check says so.
  ok("set_room_finish", {{"id", entrance}, {"floor_offset", -180}});
  ASSERT_EQ(earthFloorIssues(m.document()).size(), 1u) << ok("earth_floors").dump().substr(0, 600);
  EXPECT_NE(earthFloorIssues(m.document())[0].find("土間にします"), std::string::npos);
  const json candidates = ok("earth_floors").at("candidates");
  ASSERT_EQ(candidates.size(), 1u);
  EXPECT_EQ(candidates[0].at("room"), entrance);

  const auto revision = m.history().revision();
  const json r = ok("make_earth_floor", {{"room", entrance}});  // the room's 床の高さ is taken
  EXPECT_EQ(r.at("whole"), true);
  EXPECT_NEAR(r.at("top_z").get<double>(), fl - 180, 1e-6);
  EXPECT_NEAR(r.at("area_m2").get<double>(), 4 * M * M / 1e6, 0.01);
  ASSERT_EQ(r.at("floors_opened").size(), 1u);
  ASSERT_EQ(r.at("frames").size(), 1u);
  EXPECT_EQ(r.at("frames")[0].at("status"), "remade") << r.dump();
  EXPECT_EQ(r.at("frames")[0].at("earth_floors"), json::array({{{"x", {4, 6}}, {"y", {0, 2}}}}));
  ASSERT_EQ(r.at("foundations").size(), 1u);
  EXPECT_EQ(r.at("foundations")[0].at("status"), "remade") << r.dump();
  ASSERT_EQ(r.at("steps").size(), 1u) << r.dump();  // across the door to the hall
  EXPECT_NEAR(r.at("steps")[0].at("length").get<double>(), 800, 1.0);

  // The floor made by the slab tool is opened over the 玄関 (its outline as before).
  EXPECT_NEAR(volume(slabId), slabBefore - 4 * M * M * 24, 1.0);
  // A sill on the two inner sides, so the foundation's stems stand all round.
  EXPECT_TRUE(sillAt(4 * M, M));
  EXPECT_TRUE(sillAt(5 * M, 2 * M));
  // The 土間コンクリート: its top at FL-180, 150 thick, between the stems (150 wide: 75 each side of the lines).
  const auto concrete = ofKind("foundation_earth_floor");
  ASSERT_EQ(concrete.size(), 1u);
  const auto b = box(concrete[0]);
  EXPECT_NEAR(b[5], fl - 180, 1e-6);
  EXPECT_NEAR(b[2], fl - 330, 1e-6);
  EXPECT_NEAR(b[0], 4 * M + 75, 1e-6);
  EXPECT_NEAR(b[3], 6 * M - 75, 1e-6);
  EXPECT_NEAR(b[1], 75, 1e-6);
  EXPECT_NEAR(b[4], 2 * M - 75, 1e-6);
  EXPECT_EQ(ofKind("foundation_earth_fill").size(), 1u);
  // The 上がり框: its top at the FL, across the door.
  const auto steps = ofKind("entrance_step");
  ASSERT_EQ(steps.size(), 1u);
  EXPECT_NEAR(box(steps[0])[5], fl, 1e-6);
  EXPECT_NEAR(box(steps[0])[4] - box(steps[0])[1], 800, 1.0);
  // Read back: nothing left inside, nothing wrong.
  const json e = earth(entrance);
  ASSERT_FALSE(e.is_null());
  EXPECT_EQ(e.at("floor_framing_inside"), 0);
  EXPECT_EQ(e.at("floors_opened"), 1);
  EXPECT_EQ(e.at("concrete"), concrete[0]);
  EXPECT_EQ(e.at("steps"), 1);
  EXPECT_TRUE(e.at("problems").empty()) << e.dump();
  EXPECT_TRUE(earthFloorIssues(m.document()).empty());
  EXPECT_TRUE(ok("earth_floors").at("candidates").empty());
  // The envelope: the 土間床等 row of the 玄関, and the floor's row is the opened floor (the earth floor taken off once).
  const json row = envelopeRow("earth_floor", entrance);
  ASSERT_FALSE(row.is_null());
  EXPECT_NEAR(row.at("area_m2").get<double>(), 3.31, 0.011);
  const json floor = envelopeRow("floor", slabId);
  ASSERT_FALSE(floor.is_null());
  EXPECT_NEAR(floor.at("area_m2").get<double>(), 20 * M * M / 1e6, 0.011) << floor.dump();

  // The storey's floor area is as before: the earth floor is a floor (令 2 条 1 項 3 号: the opened slab does not take it off).
  {
    const json areas = ok("area_table");
    ASSERT_TRUE(areas.contains("total_legal_floor") && areas.at("total_legal_floor").is_number()) << areas.dump().substr(0, 900);
    EXPECT_NEAR(areas.at("total_legal_floor").get<double>(), 24 * M * M / 1e6, 0.011) << areas.dump().substr(0, 900);
  }

  // Again with nothing changed: nothing is made again.
  const json again = ok("make_earth_floor", {{"room", entrance}});
  EXPECT_EQ(again.at("frames")[0].at("status"), "unchanged");
  EXPECT_EQ(again.at("foundations")[0].at("status"), "unchanged");
  EXPECT_EQ(ofKind("entrance_step").size(), 1u);
  ok("undo");

  // One undo step: the floor, the frame, the foundation and the step as before.
  ok("undo");
  EXPECT_EQ(m.history().revision(), revision);
  EXPECT_NEAR(volume(slabId), slabBefore, 1.0);
  EXPECT_FALSE(sillAt(4 * M, M));
  EXPECT_TRUE(ofKind("foundation_earth_floor").empty());
  EXPECT_TRUE(ofKind("entrance_step").empty());
  EXPECT_TRUE(ok("earth_floors").at("earth_floors").empty());
  ok("redo");
  EXPECT_EQ(ofKind("foundation_earth_floor").size(), 1u);

  // Taken away: the floor closed, the framing back, no concrete, no step; the room's 床の高さ stays.
  ok("remove_earth_floor", {{"room", entrance}});
  EXPECT_NEAR(volume(slabId), slabBefore, 1.0);
  EXPECT_FALSE(sillAt(4 * M, M));
  EXPECT_TRUE(ofKind("foundation_earth_floor").empty());
  EXPECT_TRUE(ofKind("entrance_step").empty());
  EXPECT_EQ(earthFloorIssues(m.document()).size(), 1u);
}

// docs/467 §6 (例題H の 3 回目の読み A2): the outer wall's door onto the 土間 stands on it: its foot let down from the FL, its size
// kept, nothing of the wall's skirt or 水切り left under it; back at the FL when the earth floor is taken away. The door of the
// inner wall (up to the hall) stays at the FL. A door wider than the clear width between its columns is told by the check.
TEST_F(EarthFloors, TheEntranceDoorStandsOnTheEarthFloor) {
  house();
  entranceRoom();
  ok("fit_walls_to_sill");
  std::string east;
  for (const std::string& id : ofKind("wall"))
    if (const auto b = box(id); b[0] > 5 * M && b[4] - b[1] > 3 * M) east = id;
  ASSERT_FALSE(east.empty());
  ok("place_openings", {{"host", east}, {"face_normal", {1, 0, 0}}, {"at", {6 * M, M, fl + 1000}}, {"width", 800}, {"height", 2000}, {"sill", 0},
                        {"fitting", {{"type", "swing_single"}}}});
  const auto door = [&](const std::string& host) { return m.openings(host).value().at(0); };
  const auto wallIn = [&](double y0, double y1, double z0, double z1) {
    const auto b = box(east);
    const TopoDS_Shape part = BRepPrimAPI_MakeBox(gp_Pnt(b[0] - 10, y0, z0), gp_Pnt(b[3] + 10, y1, z1)).Shape();
    return geom::volume(BRepAlgoAPI_Common(m.document().worldShape(*m.document().find(east)), part).Shape());
  };
  EXPECT_GT(wallIn(M - 390, M + 390, fl - 170, fl), 1000.0);  // the skirt runs under a door at the FL
  // Left at the FL when asked, and the drawing set's check says so.
  json r = ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}, {"doors", false}});
  EXPECT_NEAR(door(east).bottom, fl, 1e-6);
  ASSERT_EQ(earthFloorIssues(m.document()).size(), 1u);
  EXPECT_NE(earthFloorIssues(m.document())[0].find("180 mm 上にあります"), std::string::npos) << earthFloorIssues(m.document())[0];
  const auto revision = m.history().revision();
  r = ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}});
  EXPECT_EQ(r.at("doors_lowered"), 1) << r.dump();
  EXPECT_NEAR(door(east).bottom, fl - 180, 1e-6);
  EXPECT_NEAR(door(east).sill, -180, 1e-3);
  EXPECT_NEAR(door(east).height, 2000, 1e-6);
  EXPECT_NEAR(door(innerWall).bottom, fl, 1e-6);
  EXPECT_LT(wallIn(M - 390, M + 390, fl - 200, fl + 1800), 1.0);  // nothing across the door
  EXPECT_GT(wallIn(2 * M, 3 * M, fl - 170, fl), 1000.0);         // the skirt beside it stays
  EXPECT_TRUE(earthFloorIssues(m.document()).empty()) << earthFloorIssues(m.document())[0];
  // Lane examplefix5: the concrete lowered by the tile and its mortar (10 + 30), the door left on the finish: right. More is not.
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -220}, {"doors", false}});
  EXPECT_NEAR(door(east).bottom, fl - 180, 1e-6);
  EXPECT_TRUE(earthFloorIssues(m.document()).empty()) << earthFloorIssues(m.document())[0];
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -260}, {"doors", false}});
  ASSERT_EQ(earthFloorIssues(m.document()).size(), 1u);
  EXPECT_NE(earthFloorIssues(m.document())[0].find("80 mm 上にあります"), std::string::npos) << earthFloorIssues(m.document())[0];
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}, {"doors", false}});
  EXPECT_TRUE(earthFloorIssues(m.document()).empty());
  // Still the 玄関's door for the rooms' openings (its foot is under the FL).
  const json inputs = ok("room_opening_inputs");
  bool found = false;
  for (const auto& row : inputs.at("rooms"))
    if (row.dump().find(entrance) != std::string::npos) found = row.dump().find(door(east).id) != std::string::npos;
  EXPECT_TRUE(found) << inputs.dump().substr(0, 1500);
  // Moved along the wall and made wider, it stays there and the skirt opens where it is now.
  ASSERT_TRUE(m.moveOpening(east, 1, gp_Vec(0, 100, 0)));
  ASSERT_TRUE(m.setOpeningSize(east, {1}, 900.0, std::nullopt, false));
  EXPECT_NEAR(door(east).bottom, fl - 180, 1e-6);
  EXPECT_LT(wallIn(M + 100 - 440, M + 100 + 440, fl - 200, fl + 1800), 1.0);
  EXPECT_GT(wallIn(M - 390, M - 360, fl - 170, fl), 100.0);
  EXPECT_NE(m.history().revision(), revision);
  ok("remove_earth_floor", {{"room", entrance}});
  EXPECT_NEAR(door(east).bottom, fl, 1e-6);
  EXPECT_GT(wallIn(M - 300, M + 390, fl - 170, fl), 1000.0);
}

// A part of a room (a 玄関 that is one room with its hall): the outline given; a step along each side inside the room;
// the room's 床の高さ is not touched; the envelope's row is the part.
TEST_F(EarthFloors, APartOfARoom) {
  house();
  const std::string room = ok("create_room", {{"at", {2 * M, 2 * M}}, {"base", fl}, {"name", "玄関ホール"}}).at("id");
  const json outline = json::array({{4 * M, 0}, {6 * M, 0}, {6 * M, 2 * M}, {4 * M, 2 * M}});
  EXPECT_FALSE(run("make_earth_floor", {{"room", room}, {"outline", outline}}).value("ok", true));  // no height given
  EXPECT_FALSE(run("make_earth_floor", {{"room", room}, {"outline", json::array({{4 * M, 0}, {7 * M, 0}, {7 * M, 2 * M}, {4 * M, 2 * M}})},
                                        {"floor_offset", -180}}).value("ok", true));  // out of the room
  EXPECT_FALSE(run("make_earth_floor", {{"room", room}, {"outline", outline}, {"floor_offset", 50}}).value("ok", true));
  const json r = ok("make_earth_floor", {{"room", room}, {"outline", outline}, {"floor_offset", -180}, {"thickness", 120}});
  EXPECT_EQ(r.at("whole"), false);
  EXPECT_EQ(r.at("frames")[0].at("status"), "remade");
  EXPECT_EQ(r.at("foundations")[0].at("status"), "remade");
  // The two sides inside the room (lane drawsmall2: between the posts at their ends, a little shorter; split where a
  // post stands in a side).
  ASSERT_GE(r.at("steps").size(), 2u) << r.dump();
  double along = 0;
  for (const auto& s : r.at("steps")) {
    EXPECT_LE(s.at("length").get<double>(), 2 * M + 1.0);
    along += s.at("length").get<double>();
  }
  EXPECT_GT(along, 2 * 2 * M - 4 * 150.0) << r.dump();
  EXPECT_TRUE(sillAt(4 * M, M));
  EXPECT_TRUE(sillAt(5 * M, 2 * M));
  const auto concrete = ofKind("foundation_earth_floor");
  ASSERT_EQ(concrete.size(), 1u);
  EXPECT_NEAR(box(concrete[0])[5] - box(concrete[0])[2], 120, 1e-6);
  EXPECT_FALSE(roomFinishOf(*m.document().find(room)).floorOffset.has_value());
  const json e = earth(room);
  EXPECT_TRUE(e.at("problems").empty()) << e.dump();
  const json row = envelopeRow("earth_floor", room);
  ASSERT_FALSE(row.is_null());
  EXPECT_NEAR(row.at("area_m2").get<double>(), 3.31, 0.011);
  EXPECT_EQ(row.at("name"), "玄関ホール（土間）");
  // The whole room asked for afterwards: the same room's earth floor is made again as the whole room.
  const json whole = ok("make_earth_floor", {{"room", room}});
  EXPECT_EQ(whole.at("whole"), true);
  EXPECT_TRUE(ofKind("entrance_step").empty());
  EXPECT_NEAR(*roomFinishOf(*m.document().find(room)).floorOffset, -180, 1e-9);
}

// Lane drawsmall2 (SF-1, SF-2): the steps take no room of the raised floor (the floor made by the slab tool, the frame's
// joists and sheathing) nor of the posts: the interference check finds nothing with them. Their tops stay at the FL,
// their back faces at or past the earth floor's sides (towards the earth floor), and they still run most of each side.
TEST_F(EarthFloors, StepsTakeNoRoomOfTheRaisedFloorOrThePosts) {
  house();
  const std::string room = ok("create_room", {{"at", {2 * M, 2 * M}}, {"base", fl}, {"name", "玄関ホール"}}).at("id");
  const json outline = json::array({{4 * M, 0}, {6 * M, 0}, {6 * M, 2 * M}, {4 * M, 2 * M}});
  const json r = ok("make_earth_floor", {{"room", room}, {"outline", outline}, {"floor_offset", -180}});
  const auto steps = ofKind("entrance_step");
  ASSERT_FALSE(steps.empty()) << r.dump();
  double west = 0, north = 0;
  for (const auto& id : steps) {
    const auto b = box(id);
    EXPECT_NEAR(b[5], fl, 1e-6);
    const bool alongY = b[4] - b[1] > b[3] - b[0];
    if (alongY) {
      EXPECT_GE(b[0], 4 * M - 1.0) << "the west side's step stands in the raised floor";
      west += b[4] - b[1];
    } else {
      EXPECT_LE(b[4], 2 * M + 1.0) << "the north side's step stands in the raised floor";
      north += b[3] - b[0];
    }
    const json c = ok("check_interference", {{"ids", {id}}, {"against", "model"}, {"include_hidden", true}});
    EXPECT_EQ(c.at("count"), 0) << c.at("clashes").dump().substr(0, 600);
  }
  EXPECT_GT(west, 2 * M - 300);
  EXPECT_GT(north, 2 * M - 300);
  // Said how they were put.
  bool told = false;
  for (const auto& n : r.at("notes")) told |= n.get<std::string>().find("柱・間柱・筋かいの所では框を分けました") != std::string::npos;
  EXPECT_TRUE(told) << r.at("notes").dump();
}

// An outline off the frame's grid: told, not refused; the floor is still opened and the concrete made.
TEST_F(EarthFloors, OffTheGridIsToldAndTheRestIsDone) {
  house();
  const std::string room = ok("create_room", {{"at", {2 * M, 2 * M}}, {"base", fl}, {"name", "玄関ホール"}}).at("id");
  const json r = ok("make_earth_floor", {{"room", room}, {"outline", json::array({{4 * M + 300, 0}, {6 * M, 0}, {6 * M, 2 * M}, {4 * M + 300, 2 * M}})},
                                         {"floor_offset", -180}});
  EXPECT_EQ(r.at("frames")[0].at("status"), "off_grid");
  EXPECT_EQ(r.at("floors_opened").size(), 1u);
  EXPECT_EQ(r.at("foundations")[0].at("status"), "remade");
  const json e = earth(room);
  EXPECT_GT(e.at("floor_framing_inside").get<int>(), 0);
  ASSERT_FALSE(e.at("problems").empty());
  EXPECT_FALSE(earthFloorIssues(m.document()).empty());
}

// On a mat foundation: the concrete and the fill stand on the slab; with no foundation yet it is told, and made when
// the command is given again after the foundation.
TEST_F(EarthFloors, MatFoundationAndNoFoundationYet) {
  house(false, false);
  entranceRoom();
  const json first = ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}});
  EXPECT_TRUE(first.at("foundations").empty());
  EXPECT_EQ(earth(entrance).at("concrete"), nullptr);
  EXPECT_TRUE(earthFloorIssues(m.document()).empty());  // no foundation at all: nothing to say yet
  ok("generate_foundation", {{"inputs", {{"frame", frameId}, {"type", "mat"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ASSERT_EQ(earthFloorIssues(m.document()).size(), 1u);  // a foundation with no 土間コンクリート
  const json r = ok("make_earth_floor", {{"room", entrance}});
  EXPECT_EQ(r.at("frames")[0].at("status"), "unchanged");
  EXPECT_EQ(r.at("foundations")[0].at("status"), "remade");
  const auto concrete = ofKind("foundation_earth_floor"), fill = ofKind("foundation_earth_fill"), slab = ofKind("foundation_slab");
  ASSERT_EQ(concrete.size(), 1u);
  ASSERT_EQ(slab.size(), 1u);
  EXPECT_NEAR(box(concrete[0])[5], fl - 180, 1e-6);
  if (!fill.empty()) {
    EXPECT_NEAR(box(fill[0])[2], box(slab[0])[5], 1e-6);
    EXPECT_NEAR(box(fill[0])[5], box(concrete[0])[2], 1e-6);
  }
  EXPECT_TRUE(earthFloorIssues(m.document()).empty());
  // The foundation's concrete total does not count the fill.
  const json plans = ok("check_foundation").at("plans");
  ASSERT_EQ(plans.size(), 1u);
  EXPECT_EQ(plans[0].at("status"), "current");
}

// The frame's input by itself: no floor framing in the rectangle, a sill on its inner sides, the openings' keys as before.
TEST_F(EarthFloors, FrameInputEarthFloors) {
  const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                                                   {"earth_floors", json::array({{{"x", {2, 4}}, {"y", {1, 3}}}})}}},
                                       {"preview", false}, {"expected_revision", m.history().revision()}});
  EXPECT_TRUE(sillAt(2 * M, 2 * M));
  EXPECT_TRUE(sillAt(4 * M, 2 * M));
  EXPECT_TRUE(sillAt(3 * M, M));
  EXPECT_TRUE(sillAt(3 * M, 3 * M));
  EarthFloorShape s;
  s.outline = {gp_Pnt(2 * M, M, 0), gp_Pnt(4 * M, M, 0), gp_Pnt(4 * M, 3 * M, 0), gp_Pnt(2 * M, 3 * M, 0)};
  bool warned = false;
  for (const auto& w : f.value("warnings", json::array())) warned |= w.get<std::string>().find("土間") != std::string::npos;
  EXPECT_TRUE(warned);
  EXPECT_FALSE(run("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                                                  {"earth_floors", json::array({{{"x", {2, 4}}, {"y", {1, 3}}}, {{"x", {3, 5}}, {"y", {2, 4}}}})}}},
                                      {"preview", true}}).value("ok", true));  // overlapping
}

// Lane draftfix (the owner 2026-12-16「下の梁が見えてる？」, 例題G の玄関): on a plan at 1:100 the 上がり框 is one line, the
// step's edge on the earth floor's side (its 120 mm, seen from above as two lines, read as a beam or a sill showing); the
// earth floor carries its finish's tile joints (300角 here) or a light hatch, under the words.
#include "sbr/draw/Drawing.h"
TEST_F(EarthFloors, APlanDrawsTheStepAsOneLineAndTheEarthFloorPatterned) {
  house();
  const std::string room = ok("create_room", {{"at", {2 * M, 2 * M}}, {"base", fl}, {"name", "玄関ホール"}}).at("id");
  const json outline = json::array({{4 * M, 0}, {6 * M, 0}, {6 * M, 2 * M}, {4 * M, 2 * M}});
  ok("make_earth_floor", {{"room", room}, {"outline", outline}, {"floor_offset", -180}});
  ASSERT_FALSE(ofKind("entrance_step").empty());
  const auto plan = [&](double scale) {
    draw::ViewSpec spec = draw::planView(fl + 1100);
    spec.depth = 1500;
    spec.paperScale = scale;
    const auto view = draw::makeView(m.document(), spec);
    EXPECT_TRUE(view) << view.error();
    return view ? *view : draw::View{};
  };
  // The lines of the view along x = c (plan), from y0 to y1 at least, in the visible pen.
  const auto linesAlongX = [](const draw::View& v, double c) {
    int n = 0;
    for (const draw::Item& i : v.items)
      if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Visible && i.points.size() == 2 && !draw::isFloorPattern(i) &&
          std::abs(i.points[0].X() - c) < 1.0 && std::abs(i.points[1].X() - c) < 1.0)
        ++n;
    return n;
  };
  // The west side's step: 4M .. 4M + its width; its far side (x = 4M) is not drawn at 1:100, its edge (x = 4M + w) is.
  double far = 0, edge = 0;
  for (const auto& id : ofKind("entrance_step")) {
    const auto b = box(id);
    if (b[4] - b[1] > b[3] - b[0]) far = b[0], edge = b[3];
  }
  ASSERT_GT(edge, far);
  const draw::View at100 = plan(100), at20 = plan(20);
  EXPECT_GT(linesAlongX(at100, edge), 0);
  EXPECT_GT(linesAlongX(at20, edge) + linesAlongX(at20, far), linesAlongX(at100, edge) + linesAlongX(at100, far));
  // No finish given: a light hatch; 磁器質タイル 300角: the tile joints.
  const auto pattern = [](const draw::View& v) {
    std::string legend;
    for (const draw::Item& i : v.items)
      if (draw::isFloorPattern(i)) legend = i.legend;
    return legend;
  };
  EXPECT_NE(pattern(at100).find("網掛け"), std::string::npos) << pattern(at100);
  ok("set_room_finish", {{"id", room}, {"floor", "磁器質タイル 300角"}});
  EXPECT_NE(pattern(plan(100)).find("タイル目地 300 角"), std::string::npos) << pattern(plan(100));
}

// Lane houses2: stems insulated round the 土間 only (the floor itself insulated) are said to be so, and the side the insulation
// is on is the 土間's; before, the sheets read 「基礎断熱工法」 and drew it along every stem.
TEST_F(EarthFloors, InsulationRoundTheEarthFloorOnlyIsSaidSo) {
  house();
  entranceRoom();
  ok("make_earth_floor", {{"room", entrance}, {"floor_offset", -180}, {"doors", false}});
  json stems = json::array();
  for (const auto& o : m.document().objects())
    if (o.attributes.count("kind") && o.attributes.at("kind") == "foundation_stem") stems.push_back(o.id);
  ASSERT_FALSE(stems.empty());
  ok("set_insulation", {{"ids", stems}, {"material", "押出法ポリスチレンフォーム 3種bA"}, {"thickness_mm", 50}, {"conductivity", 0.028}, {"placement", "inside"}, {"source", "試し"}});
  ok("set_insulation", {{"ids", {slabId}}, {"material", "押出法ポリスチレンフォーム 3種bA"}, {"thickness_mm", 65}, {"conductivity", 0.028}, {"placement", "fill"}, {"source", "試し"}});
  EXPECT_TRUE(foundationInsulationForEarthOnly(m.document()));
  EXPECT_NE(foundationInsulationWithScope(m.document()).find("土間床等のまわりだけ"), std::string::npos);
  const auto into = intoEarthFloorAt(m.document(), gp_Pnt(5 * M, 0, 0), 200);  // the south wall: the 土間 is to the north
  ASSERT_TRUE(into);
  EXPECT_NEAR(into->Y(), 1, 1e-6);
  EXPECT_FALSE(intoEarthFloorAt(m.document(), gp_Pnt(1 * M, 4 * M, 0), 200));  // the far wall has none
}
