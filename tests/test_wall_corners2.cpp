// Wall corners stay closed whatever is done to the walls (roadmap C2-1, docs/lanes/corners.md):
// walls slid or made longer at corners that are not right angles, the end a wall was drawn from,
// a wall made thicker or turned, and floors drawn on the walls' inner faces. Each scene checks
// the walls' solids: no gaps (the volume is the band of the outline) and no overlaps.
#include <cmath>
#include <gtest/gtest.h>
#include <BRepAlgoAPI_Common.hxx>
#include <TopExp_Explorer.hxx>
#include <gp_Vec.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
const double kPi = 3.14159265358979323846;
const double kRoot2 = std::sqrt(2.0);

struct Box {
  double x0, y0, z0, x1, y1, z1;
};
struct P {
  double x, y;
};

// The area inside a closed outline (anticlockwise) with each side moved `out[i]` to its right
// (outwards; negative: inwards): the corners are where neighbouring sides meet.
double offsetArea(const std::vector<P>& outline, const std::vector<double>& out) {
  const std::size_t n = outline.size();
  struct Line {
    P at, dir;
  };
  std::vector<Line> lines;
  for (std::size_t i = 0; i < n; ++i) {
    const P a = outline[i], b = outline[(i + 1) % n];
    const double length = std::hypot(b.x - a.x, b.y - a.y);
    const P dir{(b.x - a.x) / length, (b.y - a.y) / length};
    lines.push_back({{a.x + dir.y * out[i], a.y - dir.x * out[i]}, dir});
  }
  std::vector<P> corners;
  for (std::size_t i = 0; i < n; ++i) {
    const Line& a = lines[(i + n - 1) % n];
    const Line& b = lines[i];
    const double den = a.dir.x * b.dir.y - a.dir.y * b.dir.x;
    const double t = ((b.at.x - a.at.x) * b.dir.y - (b.at.y - a.at.y) * b.dir.x) / den;
    corners.push_back({a.at.x + a.dir.x * t, a.at.y + a.dir.y * t});
  }
  double area2 = 0.0;
  for (std::size_t i = 0; i < n; ++i) area2 += corners[i].x * corners[(i + 1) % n].y - corners[(i + 1) % n].x * corners[i].y;
  return area2 / 2;
}

struct Corners : testing::Test {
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
  Box box(const std::string& id) {
    const auto b = sbr::geom::exactBounds(modeler.document().worldShape(*modeler.document().find(id)));
    return {b.CornerMin().X(), b.CornerMin().Y(), b.CornerMin().Z(), b.CornerMax().X(), b.CornerMax().Y(), b.CornerMax().Z()};
  }
  double volume(const std::string& id) { return sbr::geom::volume(modeler.document().find(id)->shape); }
  double total(const json& ids) {
    double sum = 0.0;
    for (const json& id : ids) sum += volume(id.get<std::string>());
    return sum;
  }
  // What any two of the walls share (mm3): nothing when they only touch.
  double overlap(const json& ids) {
    double sum = 0.0;
    for (std::size_t i = 0; i < ids.size(); ++i)
      for (std::size_t j = i + 1; j < ids.size(); ++j) {
        const auto a = modeler.document().worldShape(*modeler.document().find(ids[i].get<std::string>()));
        const auto b = modeler.document().worldShape(*modeler.document().find(ids[j].get<std::string>()));
        BRepAlgoAPI_Common common(a, b);
        if (!common.IsDone() || common.Shape().IsNull()) continue;
        for (TopExp_Explorer e(common.Shape(), TopAbs_SOLID); e.More(); e.Next()) sum += sbr::geom::volume(e.Current());
      }
    return sum;
  }
  // The room at a point: its area on the wall lines (m2), or -1 when it is open.
  double area(double x, double y) {
    const json r = ok("room_at", {{"at", {x, y}}});
    return r.value("closed", false) ? r["area_centre"].get<double>() : -1.0;
  }
  double size(const std::string& id, const std::string& key) {
    const json info = ok("member_info", {{"id", id}});
    for (const json& f : info["fields"])
      if (f["key"] == key) return f["value"].get<double>();
    ADD_FAILURE() << "no " << key;
    return 0.0;
  }
  double length(const std::string& id) { return size(id, "length"); }
  // The walls' solids are the band of a closed outline (its length on the wall lines, mm) of
  // one thickness, mitred: nothing missing and nothing twice.
  void expectBand(const json& ids, double perimeter, double thickness, double height, const char* what) {
    EXPECT_NEAR(total(ids), perimeter * thickness * height, 20.0) << what;
    EXPECT_NEAR(overlap(ids), 0.0, 20.0) << what;
  }
  // The walls' solids fill the ring between two outlines exactly (mm2 in plan x height).
  void expectRing(const json& ids, double ring, double height, const char* what) {
    EXPECT_NEAR(total(ids), ring * height, 20.0) << what;
    EXPECT_NEAR(overlap(ids), 0.0, 20.0) << what;
  }
  // The outline of docs/107: 8000 x 6000 with its south-east corner cut at 45 degrees.
  const std::vector<P> skew{{0, 0}, {6000, 0}, {8000, 2000}, {8000, 6000}, {0, 6000}};
  json skewRoom(bool mitre = true) {
    const json ids = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {8000, 2000}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                        {"thickness", 200}, {"height", 3000}, {"mitre", mitre}})["ids"];
    EXPECT_EQ(ids.size(), 5u);
    return ids;  // south, diagonal, east, north, west
  }
  json squareRoom(bool mitre = true, double thickness = 200) {
    const json ids = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}},
                                        {"thickness", thickness}, {"height", 3000}, {"mitre", mitre}})["ids"];
    EXPECT_EQ(ids.size(), 4u);
    return ids;  // south, east, north, west
  }
};
}  // namespace

// --- 1. corners that are not right angles: walls carried along ---------------------------------

TEST_F(Corners, AWallSlidAlongItselfKeepsItsSlantedCorner) {
  const json ids = skewRoom();
  expectBand(ids, 6000 + 2000 * kRoot2 + 4000 + 8000 + 6000, 200, 3000, "as drawn");
  // The south wall 700 east: the west wall and the diagonal go with it; the diagonal now meets
  // the east wall at y = 1300.
  const auto steps = modeler.history().undoCount();
  ok("move", {{"ids", {ids[0]}}, {"vector", {700, 0, 0}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_NEAR(area(3000, 3000), 7.3 * 6.0 - 1.3 * 1.3 / 2, 1e-6);
  expectBand(ids, 6000 + 1300 * kRoot2 + 4700 + 7300 + 6000, 200, 3000, "south slid");
  ASSERT_TRUE(modeler.undo());
  expectBand(ids, 6000 + 2000 * kRoot2 + 4000 + 8000 + 6000, 200, 3000, "undone");
}

TEST_F(Corners, ASlantedWallSlidAlongItselfCarriesItsNeighbours) {
  const json ids = skewRoom();
  // The diagonal (500, 500) along itself: the south wall goes to y = 500, the east wall to x = 8500.
  ok("move", {{"ids", {ids[1]}}, {"vector", {500, 500, 0}}});
  EXPECT_NEAR(area(3000, 3000), 8.5 * 5.5 - 2.0, 1e-6);
  expectBand(ids, 6500 + 2000 * kRoot2 + 3500 + 8500 + 5500, 200, 3000, "diagonal slid");
}

TEST_F(Corners, AWallMadeLongerCarriesASlantedWall) {
  const json ids = skewRoom();
  // The south wall 1000 longer: the diagonal goes 1000 east and meets the east wall at y = 1000.
  ok("change_member", {{"id", ids[0]}, {"length", length(ids[0]) + 1000}});
  EXPECT_NEAR(area(3000, 3000), 48.0 - 0.5, 1e-6);
  expectBand(ids, 7000 + 1000 * kRoot2 + 5000 + 8000 + 6000, 200, 3000, "south longer");
  ASSERT_TRUE(modeler.undo());
  // The diagonal 1000 * sqrt 2 longer: the east wall goes to x = 9000 and starts at y = 3000.
  ok("change_member", {{"id", ids[1]}, {"length", length(ids[1]) + 1000 * kRoot2}});
  EXPECT_NEAR(area(3000, 3000), 54.0 - 4.5, 1e-6);
  expectBand(ids, 6000 + 3000 * kRoot2 + 3000 + 9000 + 6000, 200, 3000, "diagonal longer");
}

TEST_F(Corners, AWallSlidInARoomWithoutRightAngles) {
  // A parallelogram: every corner slanted (63.4 degrees), mitred and butt-joined.
  for (const bool mitre : {true, false}) {
    const json ids = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {8000, 4000}, {2000, 4000}, {0, 0}}},
                                        {"thickness", 200}, {"height", 3000}, {"mitre", mitre}})["ids"];
    const double side = std::hypot(2000.0, 4000.0);
    if (mitre) expectBand(ids, 12000 + 2 * side, 200, 3000, "as drawn");
    const double before = total(ids);
    // The south wall 700 along itself: the slanted walls go with it, the north wall follows them.
    const json moved = ok("move", {{"ids", {ids[0]}}, {"vector", {700, 0, 0}}});
    EXPECT_EQ(moved["joined_walls"]["carried"], 2) << mitre;
    EXPECT_NEAR(area(4000, 2000), 24.0, 1e-6) << mitre;
    EXPECT_NEAR(total(ids), before, 20.0) << mitre;
    if (mitre) expectBand(ids, 12000 + 2 * side, 200, 3000, "slid");
    ASSERT_TRUE(modeler.undo());
    // A slanted wall 1000 along itself: the south and north walls go with it, the other slanted
    // wall follows; the room is the same parallelogram, moved.
    const gp_Vec along(2000 / side * 1000, 4000 / side * 1000, 0);
    ok("move", {{"ids", {ids[1]}}, {"vector", {along.X(), along.Y(), 0}}});
    EXPECT_NEAR(area(4000 + along.X(), 2000 + along.Y()), 24.0, 1e-6) << mitre;
    EXPECT_NEAR(total(ids), before, 20.0) << mitre;
    ASSERT_TRUE(modeler.undo());
    // The south wall 1000 longer: 4 m2 more.
    ok("change_member", {{"id", ids[0]}, {"length", length(ids[0]) + 1000}});
    EXPECT_NEAR(area(4000, 2000), 28.0, 1e-6) << mitre;
    if (mitre) expectBand(ids, 14000 + 2 * side, 200, 3000, "longer");
    ok("delete", {{"ids", ids}});
  }
}

// --- 2. the end a wall was drawn from --------------------------------------------------------------

TEST_F(Corners, AWallsLengthFromTheEndItWasDrawnFrom) {
  const json ids = squareRoom();
  const std::string south = ids[0], west = ids[3];
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 800}, {"height", 1000}, {"sill", 900}});
  const json opening = ok("list_openings", {{"ids", {south}}})["hosts"][0]["openings"][0];
  const double was = length(south);
  // 1000 longer with its far end kept: the end at x = 0 goes to x = -1000, the west wall with it.
  const auto steps = modeler.history().undoCount();
  const json changed = ok("change_member", {{"id", south}, {"length", was + 1000}, {"fixed_end", "end"}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(changed["joined_walls"]["carried"], 1);
  EXPECT_EQ(changed["joined_walls"]["followed"], 1);  // the north wall
  EXPECT_NEAR(box(west).x0, -1100, 1e-6);
  EXPECT_NEAR(box(west).x1, -900, 1e-6);
  EXPECT_NEAR(box(ids[1]).x0, 5900, 1e-6);  // the east wall stays
  EXPECT_NEAR(area(3000, 2000), 28.0, 1e-6);
  EXPECT_NEAR(total(ids), 2 * (7000 + 4000) * 200.0 * 3000 - 800.0 * 1000 * 200, 20.0);
  EXPECT_NEAR(overlap(ids), 0.0, 20.0);
  // Its opening stays where it is in the world.
  const json now = ok("list_openings", {{"ids", {south}}})["hosts"][0]["openings"][0];
  for (int k = 0; k < 3; ++k) EXPECT_NEAR(now["center"][k].get<double>(), opening["center"][k].get<double>(), 1e-6);
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(box(west).x0, -100, 1e-6);
  // Shorter until the opening would be left outside: refused, nothing changes.
  const json refused = call("change_member", {{"id", south}, {"length", was - 3000}, {"fixed_end", "end"}});
  EXPECT_FALSE(refused.value("ok", true));
  EXPECT_NEAR(length(south), was, 1e-9);
  // (From the far end the same length is fine: the opening is in the half that stays.)
  ok("change_member", {{"id", south}, {"length", was - 2000}});
  ASSERT_TRUE(modeler.undo());
  EXPECT_FALSE(call("change_member", {{"id", south}, {"length", was + 1}, {"fixed_end", "middle"}}).value("ok", true));
}

TEST_F(Corners, PushPullOnAWallsEndChangesItsLength) {
  // A wall on its own: its start face pulled 500. It is still the wall its tool made.
  const std::string wall = ok("create_wall", {{"points", {{0, 10000}, {4000, 10000}}}, {"thickness", 200}, {"height", 3000}})["ids"][0];
  const json pulled = ok("push_pull", {{"id", wall}, {"face", {{"normal", {-1, 0, 0}}}}, {"distance", 500}});
  EXPECT_EQ(pulled["parameter"], "wall.length");
  EXPECT_EQ(pulled["id"], wall);
  EXPECT_NEAR(box(wall).x0, -500, 1e-6);
  EXPECT_NEAR(box(wall).x1, 4000, 1e-6);
  EXPECT_NEAR(length(wall), 4500, 1e-6);
  // Butt-joined corners: the south wall runs through its far corner; its end face pulled 500
  // takes the east wall along.
  const json ids = squareRoom(false);
  const auto steps = modeler.history().undoCount();
  const json longer = ok("push_pull", {{"id", ids[0]}, {"face", {{"normal", {1, 0, 0}}}}, {"distance", 500}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(longer["joined_walls"]["carried"], 1);
  EXPECT_NEAR(box(ids[1]).x0, 6400, 1e-6);
  EXPECT_NEAR(area(3000, 2000), 26.0, 1e-6);
  expectRing(ids, 6700.0 * 4200 - 6300.0 * 3800, 3000, "end pulled");
  // Pushed in again, past where it was.
  ok("push_pull", {{"id", ids[0]}, {"face", {{"normal", {1, 0, 0}}}}, {"distance", -1000}});
  EXPECT_NEAR(area(3000, 2000), 22.0, 1e-6);
  expectRing(ids, 5700.0 * 4200 - 5300.0 * 3800, 3000, "end pushed");
  // More than the wall is long: refused.
  EXPECT_FALSE(call("push_pull", {{"id", wall}, {"face", {{"normal", {1, 0, 0}}}}, {"distance", -5000}}).value("ok", true));
}

// --- 3. a wall turned ----------------------------------------------------------------------------

TEST_F(Corners, AWallTurnedKeepsItsCorners) {
  for (const bool mitre : {true, false}) {
    const json ids = squareRoom(mitre);
    const std::string partition = ok("create_wall", {{"points", {{3000, 100}, {3000, 3900}}}, {"thickness", 100}, {"height", 3000}})["ids"][0];
    const std::string floor = ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"top", 0}, {"thickness", 200}})["id"];
    // The south wall 10 degrees about (0, 0): it meets the east wall at y = 6000 tan 10.
    const double rise = 6000 * std::tan(10 * kPi / 180), slope = 1 / std::cos(10 * kPi / 180);
    const auto steps = modeler.history().undoCount();
    const json turned = ok("rotate", {{"ids", {ids[0]}}, {"axis_origin", {0, 0, 0}}, {"angle", 10}});
    EXPECT_EQ(modeler.history().undoCount(), steps + 1);
    EXPECT_EQ(turned["joined_walls"]["followed"], 4) << turned.dump();  // itself, east, west, the partition
    EXPECT_EQ(turned["joined_walls"]["slabs"], 1);
    EXPECT_NEAR(area(1500, 2000) + area(4500, 2000), (24e6 - 6000 * rise / 2) / 1e6, 1e-6) << mitre;
    if (mitre) expectBand(ids, 6000 * slope + (4000 - rise) + 6000 + 4000, 200, 3000, "south turned");
    else EXPECT_NEAR(overlap(ids), 0.0, 400.0 * 200 * 3000) << "butt-joined: only the corner squares' wedges";
    // The partition's end is on the south wall's inner face still (on its own line), and cut
    // along that face (lane modeler-c: without the mark too): 50 to the side it reaches lower.
    EXPECT_NEAR(box(partition).y0, 3000 * std::tan(10 * kPi / 180) + 100 * slope - 50 * std::tan(10 * kPi / 180), 1e-6);
    EXPECT_NEAR(box(partition).y1, 3900, 1e-6);
    // The floor's corner went along the east wall.
    EXPECT_NEAR(volume(floor), (24e6 - 6000 * rise / 2) * 200, 1.0);
    ASSERT_TRUE(modeler.undo());
    EXPECT_NEAR(area(1500, 2000) + area(4500, 2000), 24.0, 1e-6);
    // Asked not to keep the joints: the wall alone.
    const double east = length(ids[1]), floorWas = volume(floor);
    const json alone = ok("rotate", {{"ids", {ids[0]}}, {"axis_origin", {0, 0, 0}}, {"angle", 10}, {"keep_joins", false}});
    EXPECT_FALSE(alone.contains("joined_walls")) << alone.dump();
    EXPECT_NEAR(length(ids[1]), east, 1e-9);
    ASSERT_TRUE(modeler.undo());
    // Turned until it runs alongside its neighbours: the corners are let go, nothing follows
    // (the floor stays as well).
    const json quarter = ok("rotate", {{"ids", {ids[0]}}, {"axis_origin", {3000, 0, 0}}, {"angle", 90}});
    EXPECT_FALSE(quarter.contains("joined_walls")) << quarter.dump();
    EXPECT_NEAR(length(ids[1]), east, 1e-9);
    EXPECT_NEAR(volume(floor), floorWas, 1.0);
    ASSERT_TRUE(modeler.undo());
    // The whole room turned: no wall changes; the floor in them goes along (as when all the
    // walls are moved).
    const double before = total(ids);
    json all = ids;
    all.push_back(partition);
    const json whole = ok("rotate", {{"ids", all}, {"axis_origin", {0, 0, 0}}, {"angle", 30}});
    EXPECT_EQ(whole["joined_walls"]["followed"], 0) << whole.dump();
    EXPECT_EQ(whole["joined_walls"]["slabs"], 1) << whole.dump();
    EXPECT_NEAR(total(ids), before, 20.0);
    EXPECT_NEAR(volume(floor), floorWas, 1.0);
    EXPECT_NEAR(box(floor).x0, -4000 * std::sin(30 * kPi / 180), 1e-6);
    ASSERT_TRUE(modeler.undo());
    all.push_back(floor);
    ok("delete", {{"ids", all}});
  }
}

TEST_F(Corners, ASlantedWallTurned) {
  const json ids = skewRoom();
  // The diagonal turned about its middle (7000, 1000) to 60 degrees: it meets the south wall
  // at x = 7000 - 1000 / tan 60 and the east wall at y = 1000 + 1000 tan 60.
  const double t = std::tan(60 * kPi / 180);
  ok("rotate", {{"ids", {ids[1]}}, {"axis_origin", {7000, 1000, 0}}, {"angle", 15}});
  const double x = 7000 - 1000 / t, y = 1000 + 1000 * t;
  EXPECT_NEAR(area(3000, 3000), 48.0 - (8000 - x) * y / 2 / 1e6, 1e-6);
  expectBand(ids, x + std::hypot(8000 - x, y) + (6000 - y) + 8000 + 6000, 200, 3000, "diagonal turned");
}

// --- 4. a wall made thicker ----------------------------------------------------------------------

TEST_F(Corners, AWallMadeThickerKeepsItsCorners) {
  for (const bool mitre : {false, true}) {
    const json ids = squareRoom(mitre);
    const std::string partition = ok("create_wall", {{"points", {{3000, 100}, {3000, 3900}}}, {"thickness", 100}, {"height", 3000}})["ids"][0];
    const auto steps = modeler.history().undoCount();
    const json changed = ok("change_member", {{"id", ids[0]}, {"thickness", 300}});
    EXPECT_EQ(modeler.history().undoCount(), steps + 1);
    EXPECT_EQ(changed["joined_walls"]["followed"], 3) << changed.dump();  // east, west, the partition
    // Outside 6200 x 4250, inside 5800 x 3750.
    expectRing(ids, 6200.0 * 4250 - 5800.0 * 3750, 3000, mitre ? "mitred" : "butt");
    EXPECT_NEAR(area(1500, 2000) + area(4500, 2000), 24.0, 1e-6);
    EXPECT_NEAR(box(partition).y0, 150, 1e-6);  // its end on the new inner face
    EXPECT_NEAR(size(ids[0], "thickness"), 300, 1e-9);
    // Thinner than it was, from its outer face (its line moves with it): outside as drawn.
    ok("change_member", {{"id", ids[0]}, {"thickness", 120}, {"keep", "right"}});
    expectRing(ids, 6200.0 * 4250 - 5800.0 * (4000 - 100 + 30), 3000, "thinner");
    EXPECT_NEAR(box(partition).y0, -30, 1e-6);
    ASSERT_TRUE(modeler.undo());
    ASSERT_TRUE(modeler.undo());
    expectRing(ids, 6200.0 * 4200 - 5800.0 * 3800, 3000, "undone");
    json all = ids;
    all.push_back(partition);
    ok("delete", {{"ids", all}});
  }
}

TEST_F(Corners, ASlantedWallMadeThicker) {
  const json ids = skewRoom();
  ok("change_member", {{"id", ids[1]}, {"thickness", 300}});
  expectRing(ids, offsetArea(skew, {100, 150, 100, 100, 100}) - offsetArea(skew, {-100, -150, -100, -100, -100}), 3000, "diagonal thicker");
  EXPECT_NEAR(area(3000, 3000), 46.0, 1e-6);
  // And a wall beside it.
  ok("change_member", {{"id", ids[2]}, {"thickness", 120}});
  expectRing(ids, offsetArea(skew, {100, 150, 60, 100, 100}) - offsetArea(skew, {-100, -150, -60, -100, -100}), 3000, "east thinner");
}

TEST_F(Corners, ABuildUpGivenAtSlantedCorners) {
  // set_wall_type (docs/79) refits the corners itself: checked here on slanted, mitred corners.
  const json ids = skewRoom();
  ok("set_wall_type", {{"ids", {ids[1]}}, {"type", "exterior_siding"}});
  std::vector<double> out, in;
  for (const json& id : ids) {
    const auto& attributes = modeler.document().find(id.get<std::string>())->attributes;
    const double thickness = size(id, "thickness");
    const double right = attributes.count("wall_line_offset") ? std::stod(attributes.at("wall_line_offset")) : thickness / 2;
    out.push_back(right);
    in.push_back(-(thickness - right));
  }
  expectRing(ids, offsetArea(skew, out) - offsetArea(skew, in), 3000, "one build-up");
  EXPECT_NEAR(area(3000, 3000), 46.0, 1e-6);
}

TEST_F(Corners, PushPullOnAWallsSideChangesItsThickness) {
  const json ids = squareRoom();
  // The south wall's outer face pulled 100: 300 thick, its inner face and its line where they were.
  const json pulled = ok("push_pull", {{"id", ids[0]}, {"face", {{"normal", {0, -1, 0}}}}, {"distance", 100}});
  EXPECT_EQ(pulled["parameter"], "wall.thickness");
  EXPECT_NEAR(size(ids[0], "thickness"), 300, 1e-9);
  expectRing(ids, 6200.0 * 4300 - 5800.0 * 3800, 3000, "outer face pulled");
  EXPECT_NEAR(area(3000, 2000), 24.0, 1e-6);  // the wall's line stays
  // Its inner face pushed 50 into the wall.
  ok("push_pull", {{"id", ids[0]}, {"face", {{"normal", {0, 1, 0}}}}, {"distance", -50}});
  expectRing(ids, 6200.0 * 4300 - 5800.0 * 3850, 3000, "inner face pushed");
  // Its top pulled 500: its height, still a wall.
  const json higher = ok("push_pull", {{"id", ids[0]}, {"face", {{"normal", {0, 0, 1}}}}, {"distance", 500}});
  EXPECT_EQ(higher["parameter"], "wall.height");
  EXPECT_NEAR(size(ids[0], "height"), 3500, 1e-9);
  EXPECT_NEAR(box(ids[0]).z1, 3500, 1e-6);
  EXPECT_NEAR(area(3000, 2000), 24.0, 1e-6);
}

// --- 5. floors on the walls' inner faces ---------------------------------------------------------

TEST_F(Corners, AFloorOnTheInnerFacesGoesWithTheWalls) {
  const json ids = squareRoom();
  const std::string floor = ok("create_slab", {{"outline", {{100, 100}, {5900, 100}, {5900, 3900}, {100, 3900}}}, {"top", 0}, {"thickness", 200}})["id"];
  const std::string onLines = ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"top", 0}, {"thickness", 100}})["id"];
  ok("move", {{"ids", {ids[0]}}, {"vector", {0, -455, 0}}});
  EXPECT_NEAR(box(floor).y0, -355, 1e-6);
  EXPECT_NEAR(volume(floor), 5800.0 * 4255 * 200, 1);
  ASSERT_TRUE(modeler.undo());
  // The south wall thicker (its line stays): the floor's edge goes to the new inner face; the
  // floor drawn on the wall lines stays.
  const json changed = ok("change_member", {{"id", ids[0]}, {"thickness", 300}});
  EXPECT_EQ(changed["joined_walls"]["slabs"], 1);
  EXPECT_NEAR(box(floor).y0, 150, 1e-6);
  EXPECT_NEAR(box(floor).x0, 100, 1e-6);
  EXPECT_NEAR(volume(floor), 5800.0 * 3750 * 200, 1);
  EXPECT_NEAR(volume(onLines), 6000.0 * 4000 * 100, 1);
  ASSERT_TRUE(modeler.undo());
  // Its inner face pushed 40 into the room: the same.
  ok("push_pull", {{"id", ids[0]}, {"face", {{"normal", {0, 1, 0}}}}, {"distance", 40}});
  EXPECT_NEAR(box(floor).y0, 140, 1e-6);
  EXPECT_NEAR(volume(onLines), 6000.0 * 4000 * 100, 1);
}

TEST_F(Corners, AFloorAtASlantedCornerGoesWithTheWalls) {
  const json ids = skewRoom();
  const std::string floor = ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {8000, 2000}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
  // On the inner faces too (their corners are where the faces meet).
  const double in = 100, cut = 100 * (kRoot2 - 1);
  const std::string inner = ok("create_slab", {{"outline", {{in, in}, {6000 - cut, in}, {8000 - in, 2000 + cut}, {8000 - in, 6000 - in}, {in, 6000 - in}}},
                                               {"top", 0}, {"thickness", 100}})["id"];
  EXPECT_NEAR(volume(floor), 46e6 * 200, 1);
  EXPECT_NEAR(volume(inner), offsetArea(skew, {-100, -100, -100, -100, -100}) * 100, 1);
  // The east wall 1000 out: the floors' corners on the diagonal go along it.
  ok("move", {{"ids", {ids[2]}}, {"vector", {1000, 0, 0}}});
  const std::vector<P> wider{{0, 0}, {6000, 0}, {9000, 3000}, {9000, 6000}, {0, 6000}};
  EXPECT_NEAR(volume(floor), 49.5e6 * 200, 1);
  EXPECT_NEAR(volume(inner), offsetArea(wider, {-100, -100, -100, -100, -100}) * 100, 1);
  ASSERT_TRUE(modeler.undo());
  // The diagonal out (500, -500): they go along the south and the east walls.
  ok("move", {{"ids", {ids[1]}}, {"vector", {500, -500, 0}}});
  const std::vector<P> less{{0, 0}, {7000, 0}, {8000, 1000}, {8000, 6000}, {0, 6000}};
  EXPECT_NEAR(volume(floor), 47.5e6 * 200, 1);
  EXPECT_NEAR(volume(inner), offsetArea(less, {-100, -100, -100, -100, -100}) * 100, 1);
}
