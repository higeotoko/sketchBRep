// Lane mirror (G-E, docs/lanes/mirror.md): mirror (in place and as a copy) of solids, walls with
// their openings and hands, members, stairs and fixtures; distribute and the two-way array; from
// the modeler and from the command API.
#include <cmath>
#include <gtest/gtest.h>

#include <BRepBndLib.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <nlohmann/json.hpp>

#include "TestHelpers.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"

using json = nlohmann::json;
using namespace sbr;
using namespace sbr::doc;

namespace {

struct Mirror : testing::Test {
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
  Bnd_Box box(const ObjectId& id) {
    Bnd_Box b;
    BRepBndLib::AddOptimal(m.document().worldShape(id), b, false, false);
    return b;
  }
  std::string fitting(const ObjectId& wall) {
    const Object* o = m.document().find(wall);
    if (!o) return {};
    const auto it = o->attributes.find("opening_fittings");
    return it == o->attributes.end() ? std::string() : it->second;
  }
};

}  // namespace

// A solid across a line in plan, in place: the mirror image, exact and valid, one undo step.
TEST_F(Mirror, ASolidIsMirroredInPlaceAcrossALine) {
  const ObjectId b = cube();
  ASSERT_TRUE(m.moveVertices(b, {gp_Pnt(1000, 1000, 1000)}, gp_Vec(0, 0, 500)).ok());  // not symmetric any more
  const double v = volume(b);
  const std::size_t steps = m.history().undoCount();
  const json r = ok("mirror", {{"ids", {b}}, {"line", {{2000, 0, 0}, {2000, 1000, 0}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(r["ids"][0], b);
  const Bnd_Box after = box(b);
  EXPECT_NEAR(after.CornerMin().X(), 3000, 1e-3);
  EXPECT_NEAR(after.CornerMax().X(), 4000, 1e-3);
  EXPECT_NEAR(volume(b), v, 1e-3 * v);
  EXPECT_TRUE(BRepCheck_Analyzer(m.document().worldShape(b)).IsValid());
  // The lifted corner went to the mirrored side (x = 3000 now, its far side).
  Bnd_Box high;
  BRepBndLib::Add(m.document().worldShape(b), high);
  EXPECT_NEAR(high.CornerMax().Z(), 1500, 1e-3);
  ASSERT_TRUE(m.history().undo());
  EXPECT_NEAR(box(b).CornerMin().X(), 0, 1e-3);
}

TEST_F(Mirror, ACopyKeepsTheOriginalAndTheParametersStayEditable) {
  const ObjectId b = cube();
  const json r = ok("mirror", {{"ids", {b}}, {"point", {-500, 0, 0}}, {"normal", {1, 0, 0}}, {"copy", true}});
  ASSERT_EQ(r["ids"].size(), 1u);
  const std::string copy = r["ids"][0];
  EXPECT_NE(copy, b);
  EXPECT_NEAR(box(b).CornerMin().X(), 0, 1e-3);
  EXPECT_NEAR(box(copy).CornerMin().X(), -2000, 1e-3);
  EXPECT_NEAR(box(copy).CornerMax().X(), -1000, 1e-3);
  // Saved and read back: the mirror step survives.
  const std::string path = sbr::test::tempPath("mirror_copy.sbr");
  ASSERT_TRUE(m.save(path).ok());
  Modeler again;
  ASSERT_TRUE(again.load(path).ok());
  Bnd_Box b2;
  BRepBndLib::AddOptimal(again.document().worldShape(copy), b2, false, false);
  EXPECT_NEAR(b2.CornerMin().X(), -2000, 1e-3);
}

// A wall with a door: it stays a wall (its length readable), its opening goes with the mirror and
// the door's hinge is turned over; flip_hands false keeps it.
TEST_F(Mirror, AWallKeepsItsOpeningsAndTheDoorIsTurnedOver) {
  const json walls =
      ok("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 200}, {"height", 2700}, {"justification", "left"}})["ids"];
  const std::string w = walls[0];
  const Bnd_Box before = box(w);
  ok("place_openings", {{"host", w}, {"face_normal", {0, 1, 0}}, {"at", {1000, 0, 1000}}, {"width", 800},
                        {"height", 2000}, {"sill", 0}});
  ok("set_opening_fittings", {{"host", w}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "in"}}}});
  ASSERT_NE(fitting(w).find("\"left\""), std::string::npos);
  const double v = volume(w);
  const json r = ok("mirror", {{"ids", {w}}, {"line", {{5000, 0, 0}, {5000, 1000, 0}}}, {"copy", true}});
  EXPECT_EQ(r["hands_flipped"], 1);
  const std::string c = r["ids"][0];
  const Bnd_Box after = box(c);
  EXPECT_NEAR(after.CornerMin().X(), 6000, 1e-3);
  EXPECT_NEAR(after.CornerMax().X(), 10000, 1e-3);
  // Its band stays on the same side of the line (y as before).
  EXPECT_NEAR(after.CornerMin().Y(), before.CornerMin().Y(), 1e-3);
  EXPECT_NEAR(after.CornerMax().Y(), before.CornerMax().Y(), 1e-3);
  EXPECT_NEAR(volume(c), v, 1e-3 * v);
  // Still a wall: its length, and the opening where the mirror puts it (x 9000).
  const json info = ok("member_info", {{"id", c}});
  EXPECT_EQ(info["element"], "wall");
  const auto openings = m.openings(c);
  ASSERT_TRUE(openings.ok());
  ASSERT_EQ(openings->size(), 1u);
  EXPECT_NEAR(openings->front().center.X(), 9000, 1e-3);
  EXPECT_NE(fitting(c).find("\"right\""), std::string::npos) << fitting(c);
  EXPECT_NE(fitting(w).find("\"left\""), std::string::npos);  // the original as it was

  const json kept = ok("mirror", {{"ids", {w}}, {"line", {{5000, 0, 0}, {5000, 1000, 0}}}, {"copy", true}, {"flip_hands", false}});
  EXPECT_EQ(kept["hands_flipped"], 0);
  EXPECT_NE(fitting(kept["ids"][0]).find("\"left\""), std::string::npos);
}

// A whole room in place: the walls stay joined and walls (each readable), one undo step.
TEST_F(Mirror, AClosedRoomOfWallsIsMirroredInPlace) {
  const json room = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}},
                                       {"thickness", 200}, {"height", 3000}})["ids"];
  std::vector<std::string> ids;
  for (const json& id : room) ids.push_back(id);
  const std::size_t steps = m.history().undoCount();
  ok("mirror", {{"ids", ids}, {"line", {{0, 0, 0}, {0, 1000, 0}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  for (const std::string& id : ids) EXPECT_EQ(ok("member_info", {{"id", id}})["element"], "wall") << id;
  Bnd_Box all;
  for (const std::string& id : ids) all.Add(box(id));
  EXPECT_NEAR(all.CornerMin().X(), -6100, 1e-3);
  EXPECT_NEAR(all.CornerMax().X(), 100, 1e-3);
}

TEST_F(Mirror, AMemberTakesTheMirroredPlaceAndStaysAMember) {
  const json made = ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 120}, {"depth", 240}}},
                                         {"start", {0, 0, 3000}}, {"end", {3000, 1000, 3000}}, {"role", "beam"},
                                         {"anchor", {{"across", "left"}, {"up", "top"}}}});
  const std::string id = made["id"];
  const double v = volume(id);
  const Bnd_Box before = box(id);
  ok("mirror", {{"ids", {id}}, {"line", {{-1000, 0, 0}, {-1000, 1000, 0}}}});
  const json info = ok("member_info", {{"id", id}});
  EXPECT_EQ(info["element"], "member");
  EXPECT_FALSE(info.value("edited", false));
  const Bnd_Box after = box(id);
  EXPECT_NEAR(after.CornerMin().X(), -2000 - before.CornerMax().X(), 1e-3);
  EXPECT_NEAR(after.CornerMax().X(), -2000 - before.CornerMin().X(), 1e-3);
  EXPECT_NEAR(after.CornerMin().Y(), before.CornerMin().Y(), 1e-3);
  EXPECT_NEAR(after.CornerMax().Z(), before.CornerMax().Z(), 1e-3);
  EXPECT_NEAR(volume(id), v, 1e-3 * v);
}

TEST_F(Mirror, AStairIsLaidOutMirrored) {
  const std::string stair =
      ok("create_stair", {{"path", {{1000, 1000}, {3000, 1000}, {3000, 2500}}}, {"rise", 3000}, {"handrail", "right"}})["id"];
  ok("mirror", {{"ids", {stair}}, {"line", {{0, 0, 0}, {0, 1000, 0}}}});
  const json info = ok("stair_info", {{"id", stair}});
  ASSERT_EQ(info["path"].size(), 3u);
  EXPECT_NEAR(info["path"][0][0].get<double>(), -1000, 1e-6);
  EXPECT_NEAR(info["path"][1][0].get<double>(), -3000, 1e-6);
  EXPECT_NEAR(info["path"][2][0].get<double>(), -3000, 1e-6);
  EXPECT_NEAR(info["path"][2][1].get<double>(), 2500, 1e-6);
  EXPECT_EQ(info["handrail"], "left");
}

TEST_F(Mirror, AFixtureIsTurnedOver) {
  if (fixtureCatalog().empty()) GTEST_SKIP() << "no fixture catalog";
  const std::string id = ok("place_fixture", {{"product", "lidea-1616"}, {"position", {700, 300, 0}}})["id"];
  const json r = ok("mirror", {{"ids", {id}}, {"line", {{2000, 0, 0}, {2000, 1000, 0}}}});
  EXPECT_EQ(r["fixtures_flipped"], 1);
  for (const FixtureInfo& f : fixturesIn(m.document())) {
    if (f.id != id) continue;
    EXPECT_TRUE(f.mirrored);
    EXPECT_NEAR(f.position.X(), 3300, 1e-6);
    EXPECT_NEAR(f.front.X(), 0, 1e-9);
    EXPECT_NEAR(f.front.Y(), -1, 1e-9);
  }
}

// Refusals change nothing: a wall across a level plane; a mix where one cannot be mirrored.
TEST_F(Mirror, RefusalsChangeNothing) {
  const json walls = ok("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 200}, {"height", 2700}})["ids"];
  const ObjectId b = cube();
  const std::size_t steps = m.history().undoCount();
  const std::string why = refused("mirror", {{"ids", {walls[0], b}}, {"point", {0, 0, 5000}}, {"normal", {0, 0, 1}}});
  EXPECT_NE(why.find("upright"), std::string::npos) << why;
  EXPECT_EQ(m.history().undoCount(), steps);
  EXPECT_NEAR(box(b).CornerMin().Z(), 0, 1e-3);
  EXPECT_FALSE(refused("mirror", {{"ids", {b}}, {"line", {{0, 0, 0}, {0, 0, 1000}}}}).empty());
  EXPECT_FALSE(refused("mirror", {{"ids", {b}}}).empty());
}

TEST_F(Mirror, DistributePutsCopiesEvenlyBetweenTwoPoints) {
  const ObjectId b = cube(500);
  const std::size_t steps = m.history().undoCount();
  const json r = ok("distribute", {{"ids", {b}}, {"from", {0, 0, 0}}, {"to", {4000, 0, 0}}, {"count", 4}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  ASSERT_EQ(r["ids"].size(), 4u);
  for (int k = 0; k < 4; ++k) EXPECT_NEAR(box(r["ids"][k]).CornerMin().X(), 1000.0 * (k + 1), 1e-3);
  const json s = ok("distribute", {{"ids", {b}}, {"from", {0, 0, 0}}, {"to", {0, 3500, 0}}, {"spacing", 1000}});
  ASSERT_EQ(s["ids"].size(), 3u);
  EXPECT_NEAR(box(s["ids"][2]).CornerMin().Y(), 3000, 1e-3);
}

TEST_F(Mirror, ATwoWayArrayMakesTheGrid) {
  const ObjectId b = cube(500);
  const std::size_t steps = m.history().undoCount();
  const json r = ok("array_grid", {{"ids", {b}}, {"x_step", {1000, 0, 0}}, {"nx", 3}, {"y_step", {0, 2000, 0}}, {"ny", 2}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  ASSERT_EQ(r["ids"].size(), 5u);
  Bnd_Box all;
  for (const json& id : r["ids"]) all.Add(box(id));
  EXPECT_NEAR(all.CornerMax().X(), 2500, 1e-3);
  EXPECT_NEAR(all.CornerMax().Y(), 2500, 1e-3);
  EXPECT_FALSE(refused("array_grid", {{"ids", {b}}, {"x_step", {1000, 0, 0}}, {"nx", 2}, {"y_step", {2000, 0, 0}}, {"ny", 2}}).empty());
  ASSERT_TRUE(m.history().undo());
  EXPECT_EQ(m.document().objects().size(), 1u);
}

// A group (its contents) and a component placement (its mirror mark; the definition shared) go across.
TEST_F(Mirror, GroupsAndComponentPlacementsAreMirrored) {
  const ObjectId a = cube(500);
  const ObjectId b = cube(300);
  ASSERT_TRUE(m.move({b}, gp_Vec(1000, 0, 0)).ok());
  const auto group = m.group({a, b});
  ASSERT_TRUE(group.ok());
  ok("mirror", {{"ids", {*group}}, {"line", {{-100, 0, 0}, {-100, 1000, 0}}}});
  EXPECT_NEAR(box(a).CornerMax().X(), -200, 1e-3);
  EXPECT_NEAR(box(b).CornerMin().X(), -1500, 1e-3);
  const ObjectId c = cube(400);
  const auto instance = m.makeComponent({c});
  ASSERT_TRUE(instance.ok());
  const double v = volume(*instance);
  const json r = ok("mirror", {{"ids", {*instance}}, {"line", {{2000, 0, 0}, {2000, 1000, 0}}}, {"copy", true}});
  const std::string copy = r["ids"][0];
  EXPECT_NEAR(box(copy).CornerMin().X(), 3600, 1e-3);
  EXPECT_NEAR(volume(copy), v, 1e-3 * v);
  EXPECT_NEAR(box(*instance).CornerMin().X(), 0, 1e-3);
}
