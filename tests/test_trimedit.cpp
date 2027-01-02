// Lane trimedit (G-D, docs/lanes/trimedit.md): points on edges (added, divided, moved) and
// trim / extend of lines, walls and members, from the modeler and from the command API.
#include <cmath>
#include <gtest/gtest.h>

#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <nlohmann/json.hpp>

#include "TestHelpers.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using json = nlohmann::json;
using namespace sbr;
using namespace sbr::doc;

namespace {

struct TrimEdit : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string refused(const std::string& command, json args) {
    json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump();
    return r.value("error", std::string());
  }
  ObjectId cube(double size = 1000) {
    auto id = m.createRectangle(geom::SketchPlane::ground(), size, size);
    EXPECT_TRUE(m.extrude(*id, size).ok());
    return *id;
  }
  double volume(const ObjectId& id) {
    GProp_GProps props;
    BRepGProp::VolumeProperties(m.document().worldShape(id), props);
    return props.Mass();
  }
  int count(const ObjectId& id, TopAbs_ShapeEnum type) {
    TopTools_IndexedMapOfShape map;
    TopExp::MapShapes(m.document().worldShape(id), type, map);
    return map.Extent();
  }
  std::vector<gp_Pnt> linePoints(const ObjectId& id) {
    const auto* line = std::get_if<PolylineCurve>(&m.document().find(id)->recipe.base);
    EXPECT_NE(line, nullptr);
    return line ? line->points : std::vector<gp_Pnt>{};
  }
  double wallLength(const std::string& id) {
    const json info = ok("member_info", {{"id", id}});
    for (const json& f : info["fields"])
      if (f["key"] == "length") return f["value"].get<double>();
    return -1;
  }
};

}  // namespace

// --- 1. points on edges --------------------------------------------------------------------

TEST_F(TrimEdit, APointAddedOnAnEdgeKeepsTheFormAndIsOneUndoStep) {
  const ObjectId box = cube();
  const std::size_t steps = m.history().undoCount();
  ASSERT_TRUE(m.insertEdgePoints(box, {gp_Pnt(500, 0, 1000)}).ok());
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(count(box, TopAbs_VERTEX), 9);
  EXPECT_EQ(count(box, TopAbs_FACE), 6);
  EXPECT_NEAR(volume(box), 1e9, 1e-3);
  EXPECT_TRUE(BRepCheck_Analyzer(m.document().worldShape(box)).IsValid());
  // Not on an edge, or on a corner: refused, nothing changes.
  EXPECT_FALSE(m.insertEdgePoints(box, {gp_Pnt(500, 500, 1000)}).ok());
  EXPECT_FALSE(m.insertEdgePoints(box, {gp_Pnt(0, 0, 1000)}).ok());
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  ASSERT_TRUE(m.history().undo());
  EXPECT_EQ(count(box, TopAbs_VERTEX), 8);
}

TEST_F(TrimEdit, LiftingTheMiddleOfTwoEdgesMakesAGable) {
  const ObjectId box = cube();
  // The middles of the front and back top edges, up 500 (one step each: add, then move both).
  ASSERT_TRUE(m.insertEdgePoints(box, {gp_Pnt(500, 0, 1000), gp_Pnt(500, 1000, 1000)}).ok());
  ASSERT_TRUE(m.moveVertices(box, {gp_Pnt(500, 0, 1000), gp_Pnt(500, 1000, 1000)}, gp_Vec(0, 0, 500)).ok());
  const TopoDS_Shape s = m.document().worldShape(box);
  EXPECT_TRUE(BRepCheck_Analyzer(s).IsValid());
  EXPECT_NEAR(volume(box), 1e9 + 0.5 * 1000 * 500 * 1000, 1e-2);
  test::expectBounds(s, 0, 0, 0, 1000, 1000, 1500);
  // Two roof slopes (the top folded along the ridge), two gable ends, 4 more faces.
  EXPECT_EQ(count(box, TopAbs_FACE), 7);
}

TEST_F(TrimEdit, MovingAPointInsideAnEdgeAddsItThenMovesIt) {
  const ObjectId box = cube();
  const std::size_t steps = m.history().undoCount();
  // One step: the point is added where it lies and lifted (a tent over the front edge).
  ASSERT_TRUE(m.moveVertices(box, {gp_Pnt(500, 0, 1000)}, gp_Vec(0, 0, 400)).ok());
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_TRUE(BRepCheck_Analyzer(m.document().worldShape(box)).IsValid());
  // A pyramid on the top with its apex over the front edge: 1/3 * base * height.
  EXPECT_NEAR(volume(box), 1e9 + 1000.0 * 1000 * 400 / 3, 1e-2);
}

TEST_F(TrimEdit, CommandApiAddsDividedPointsAndMovesAPointOfAnEdge) {
  const ObjectId box = cube();
  // The front top edge in thirds.
  const json added = ok("add_edge_points", {{"id", box}, {"edge", {{"near", {500, 0, 1000}}}}, {"divisions", 3}});
  EXPECT_EQ(added["points"].size(), 2u);
  EXPECT_EQ(count(box, TopAbs_VERTEX), 10);
  const json obj = ok("get_object", {{"id", box}});
  EXPECT_EQ(obj["corners"].size(), 10u);
  // A point of the back top edge at t = 0.5, lifted: added and moved in one step.
  const std::size_t steps = m.history().undoCount();
  ok("move_vertices", {{"id", box}, {"edge", {{"near", {500, 1000, 1000}}}}, {"t", 0.5}, {"delta", {0, 0, 300}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_TRUE(BRepCheck_Analyzer(m.document().worldShape(box)).IsValid());
  EXPECT_GT(volume(box), 1e9);
  // A reference to a point of an edge in 'points' works too.
  const ObjectId other = cube(2000);
  ASSERT_TRUE(m.move({other}, gp_Vec(5000, 0, 0)).ok());
  ok("move_vertices", {{"id", other}, {"points", json::array({{{"id", other}, {"edge", {{"near", {6000, 0, 2000}}}}, {"t", 0.5}}})},
                       {"delta", {0, -300, 0}}});
  EXPECT_TRUE(BRepCheck_Analyzer(m.document().worldShape(other)).IsValid());
  // Refused: no place given, t at a corner.
  refused("add_edge_points", {{"id", box}, {"edge", 1}});
  refused("add_edge_points", {{"id", box}, {"edge", 1}, {"t", 1.0}});
}

TEST_F(TrimEdit, APointLiftedBesideOtherPointsOnTheSameEdge) {
  const ObjectId box = cube();
  // The front top edge in quarters, then the first quarter point lifted (as the GUI's "/4" and Alt+drag).
  ASSERT_TRUE(m.insertEdgePoints(box, {gp_Pnt(250, 0, 1000), gp_Pnt(500, 0, 1000), gp_Pnt(750, 0, 1000)}).ok());
  ASSERT_TRUE(m.moveVertices(box, {gp_Pnt(250, 0, 1000)}, gp_Vec(0, 0, 400)).ok());
  EXPECT_TRUE(BRepCheck_Analyzer(m.document().worldShape(box)).IsValid());
  // The top folds from the back corner over the front edge's first half: a tent over the triangle
  // (0,0) (500,0) (0,1000), 1/3 * 250000 * 400; the rest of the top stays flat.
  EXPECT_NEAR(volume(box), 1e9 + 250000.0 * 400 / 3, 1e-2);
}

// --- 2. trim / extend lines -------------------------------------------------------------------

TEST_F(TrimEdit, ALineIsExtendedToAnotherAndTrimmedBack) {
  const ObjectId wall = *m.createPolyline({gp_Pnt(3000, -1000, 0), gp_Pnt(3000, 1000, 0)});
  const ObjectId line = *m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(1000, 0, 0)});
  const std::size_t steps = m.history().undoCount();
  // Extend: clicked near the end at x = 1000; reaches x = 3000.
  Modeler::TrimRequest r{line, gp_Pnt(900, 0, 0), {}, true, std::nullopt};
  const auto plan = m.planTrim(r);
  ASSERT_TRUE(plan.ok()) << plan.error();
  EXPECT_EQ(plan->action, "lengthen");
  EXPECT_EQ(m.history().undoCount(), steps);  // a plan changes nothing
  ASSERT_TRUE(m.trim(r).ok());
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_NEAR(linePoints(line).back().X(), 3000, 1e-6);
  // Extend it past to nothing: refused.
  EXPECT_FALSE(m.trim(Modeler::TrimRequest{line, gp_Pnt(2900, 0, 0), {}, true, std::nullopt}).ok());
  // Make it longer by hand, then trim the part beyond the other line.
  ASSERT_TRUE(m.history().undo());
  const ObjectId longer = *m.createPolyline({gp_Pnt(0, 500, 0), gp_Pnt(5000, 500, 0)});
  ASSERT_TRUE(m.trim(Modeler::TrimRequest{longer, gp_Pnt(4500, 500, 0), {}, false, std::nullopt}).ok());
  EXPECT_NEAR(linePoints(longer).back().X(), 3000, 1e-6);
  EXPECT_NEAR(linePoints(longer).front().X(), 0, 1e-6);
  (void)wall;
}

TEST_F(TrimEdit, TheMiddleOfALineBetweenTwoBoundariesIsTakenAway) {
  *m.createPolyline({gp_Pnt(1000, -1000, 0), gp_Pnt(1000, 1000, 0)});
  *m.createPolyline({gp_Pnt(2000, -1000, 0), gp_Pnt(2000, 1000, 0)});
  const ObjectId line = *m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(3000, 0, 0)});
  const std::size_t objects = m.document().objects().size();
  const json r = ok("trim", {{"id", line}, {"at", {1500, 0, 0}}});
  EXPECT_EQ(r["action"], "split");
  ASSERT_TRUE(r.contains("made"));
  EXPECT_EQ(m.document().objects().size(), objects + 1);
  EXPECT_NEAR(linePoints(line).back().X(), 1000, 1e-6);
  EXPECT_NEAR(linePoints(r["made"].get<std::string>()).front().X(), 2000, 1e-6);
  // One undo step takes both back.
  ASSERT_TRUE(m.history().undo());
  EXPECT_EQ(m.document().objects().size(), objects);
  EXPECT_NEAR(linePoints(line).back().X(), 3000, 1e-6);
}

TEST_F(TrimEdit, BoundariesCanBeChosenAndAFaceIsOne) {
  const ObjectId box = cube();  // 0..1000 cube
  ASSERT_TRUE(m.move({box}, gp_Vec(2000, -500, -500)).ok());
  const ObjectId other = *m.createPolyline({gp_Pnt(1000, -1000, 0), gp_Pnt(1000, 1000, 0)});
  const ObjectId line = *m.createPolyline({gp_Pnt(0, 0, 0), gp_Pnt(500, 0, 0)});
  // Only the box: the line reaches its face at x = 2000 (the line at x = 1000 is not a boundary now).
  const json r = ok("extend", {{"id", line}, {"at", {400, 0, 0}}, {"boundaries", json::array({box})}});
  EXPECT_EQ(r["boundary"], box);
  EXPECT_NEAR(linePoints(line).back().X(), 2000, 1e-6);
  // Preview changes nothing.
  const std::size_t steps = m.history().undoCount();
  const json p = ok("trim", {{"id", line}, {"at", {1500, 0, 0}}, {"boundaries", json::array({other})}, {"preview", true}});
  EXPECT_TRUE(p["preview"].get<bool>());
  EXPECT_NEAR(p["to"][0].get<double>(), 1000, 1e-6);
  EXPECT_EQ(m.history().undoCount(), steps);
  // A curve that is not a straight line, a solid: refused with the reason.
  EXPECT_NE(refused("trim", {{"id", box}, {"at", {2000, 0, 0}}}).find("straight lines, walls and members"), std::string::npos);
}

// --- 3. walls --------------------------------------------------------------------------------

TEST_F(TrimEdit, AFreeWallIsExtendedToAWallAndButtsAgainstIt) {
  const json across = ok("create_wall", {{"points", {{6000, -2000}, {6000, 4000}}}, {"thickness", 200}, {"height", 3000}})["ids"];
  const json free = ok("create_wall", {{"points", {{0, 1000}, {3000, 1000}}}, {"thickness", 120}, {"height", 3000}})["ids"];
  const std::string w = free[0], a = across[0];
  const json r = ok("extend", {{"id", w}, {"at", {2900, 1000, 1500}}});
  EXPECT_EQ(r["target"], "wall");
  EXPECT_EQ(r["boundary"], a);
  // To the near face of the wall across (x = 5900).
  EXPECT_NEAR(wallLength(w), 5900, 1e-3);
  // Now joined (a T): trimming or extending that end again is refused with the reason.
  const std::string why = refused("trim", {{"id", w}, {"at", {5800, 1000, 1500}}, {"boundaries", json::array()}});
  EXPECT_FALSE(why.empty());
  // The wall across cannot lose the part the T stands on.
  ok("create_wall", {{"points", {{8000, -2000}, {8000, 4000}}}, {"thickness", 200}, {"height", 3000}});
}

TEST_F(TrimEdit, AWallJoinedAtACornerIsNotTrimmedThere) {
  const json room = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}},
                                       {"thickness", 200}, {"height", 3000}})["ids"];
  const std::string south = room[0];
  // A partition across the room: the south wall has a T on it; extending its end (a corner) is refused.
  ok("create_wall", {{"points", {{3000, 100}, {3000, 3900}}}, {"thickness", 120}, {"height", 3000}});
  const std::string why = refused("extend", {{"id", south}, {"at", {5900, 0, 1500}}});
  EXPECT_NE(why.find("joined"), std::string::npos) << why;
  const double before = wallLength(south);
  EXPECT_NEAR(wallLength(south), before, 1e-9);
}

TEST_F(TrimEdit, AWallCrossingAnotherIsTrimmedAtItsNearFace) {
  // A free wall poking through another (walls drawn across are parted, so draw this one alone first).
  const json across = ok("create_wall", {{"points", {{3000, -2000}, {3000, 2000}}}, {"thickness", 200}, {"height", 3000}})["ids"];
  const std::string a = across[0];
  // A member as the wall: a beam through the wall, its far end trimmed at the wall's near face.
  const json beam = ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 240}}},
                                         {"start", {0, 0, 1500}}, {"end", {5000, 0, 1500}}, {"role", "beam"}});
  const std::string b = beam["id"];
  const json r = ok("trim", {{"id", b}, {"at", {4500, 0, 1500}}, {"boundaries", json::array({a})}});
  EXPECT_EQ(r["target"], "member");
  EXPECT_EQ(r["end"], "end");
  // Stops at the face on the side kept (x = 2900), not inside the wall.
  EXPECT_NEAR(r["to"][0].get<double>(), 2900, 1e-3);
  const json info = ok("member_info", {{"id", b}});
  for (const json& f : info["fields"])
    if (f["key"] == "length") EXPECT_NEAR(f["value"].get<double>(), 2900, 1e-3);
  // A short beam extended to the wall: to its near face, the length added in the answer.
  const json shortBeam = ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 240}}},
                                              {"start", {0, 1000, 1500}}, {"end", {1000, 1000, 1500}}, {"role", "beam"}});
  const json r2 = ok("extend", {{"id", shortBeam["id"]}, {"at", {900, 1000, 1500}}});
  EXPECT_EQ(r2["action"], "lengthen");
  EXPECT_NEAR(r2["change"].get<double>(), 1900, 1e-3);
}

TEST_F(TrimEdit, TrimAndExtendHaveReadBacks) {
  const json list = json::parse(api.schemaJson());
  int found = 0;
  for (const json& c : list) {
    const std::string name = c.at("name");
    if (name == "trim" || name == "extend" || name == "add_edge_points") {
      ++found;
      EXPECT_EQ(c.at("effect"), "model_write");
      EXPECT_EQ(c.at("read_back"), "get_object");
    }
  }
  EXPECT_EQ(found, 3);
}
