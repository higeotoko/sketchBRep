// Lane pointref (docs/lanes/pointref.md): points named by the model in AI commands (corner / vertex / face /
// edge / grid / between, with level / z / offset), from-to moves, rotate from_direction / to_direction,
// get_object's edges and corners, measure; the old coordinates still work and a reference that cannot be read
// changes nothing and says what is missing.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct PointRef : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json raw(const std::string& command, const json& args) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json call(const std::string& command, const json& args) {
    const json r = raw(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  // The error of a call that must fail, and nothing in the model changed.
  std::string refused(const std::string& command, const json& args) {
    const auto before = m.history().revision();
    const json r = raw(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << " should fail: " << r.dump().substr(0, 600);
    EXPECT_EQ(m.history().revision(), before) << command;
    return r.value("error", std::string());
  }
  std::string box(double x, double y, double z, double w, double d, double h) {
    return call("create_box", {{"origin", {x, y, z}}, {"width", w}, {"depth", d}, {"height", h}}).at("id");
  }
  json bounds(const std::string& id) { return call("get_object", {{"id", id}, {"elements", false}}).at("bounds"); }
  static void near3(const json& p, double x, double y, double z, const char* what) {
    ASSERT_TRUE(p.is_array() && p.size() == 3) << what << ": " << p.dump();
    EXPECT_NEAR(p[0].get<double>(), x, 1e-6) << what;
    EXPECT_NEAR(p[1].get<double>(), y, 1e-6) << what;
    EXPECT_NEAR(p[2].get<double>(), z, 1e-6) << what;
  }
  // A probe: a small box put with its min corner on the point `ref` names; returns that corner.
  json at(const json& ref) {
    const std::string probe = call("create_box", {{"origin", ref}, {"width", 10}, {"depth", 10}, {"height", 10}}).at("id");
    return bounds(probe).at("min");
  }
};
}  // namespace

// corner (word and per axis), vertex, face, edge (at / t), from-to, level / z / offset: each names the point.
TEST_F(PointRef, ReferencesNameThePoints) {
  const std::string a = box(0, 0, 0, 1000, 2000, 3000);
  near3(at({{"id", a}, {"corner", "max"}}), 1000, 2000, 3000, "corner max");
  near3(at({{"id", a}, {"corner", "center"}}), 500, 1000, 1500, "corner center");
  near3(at({{"id", a}, {"corner", {"center", "center", "max"}}}), 500, 1000, 3000, "middle of the top");
  near3(at({{"id", a}, {"face", {{"normal", {0, 0, 1}}}}}), 500, 1000, 3000, "top face's centre");

  const json described = call("get_object", {{"id", a}});
  ASSERT_EQ(described.at("edges").size(), 12u);
  ASSERT_EQ(described.at("corners").size(), 8u);
  // a vertex: as get_object lists it
  const json& c3 = described.at("corners")[2];
  const json p3 = at({{"id", a}, {"vertex", c3.at("index")}});
  near3(p3, c3.at("point")[0], c3.at("point")[1], c3.at("point")[2], "vertex 3");
  // an edge: start / mid / end and t, as listed (length-wise)
  for (const json& e : described.at("edges")) {
    const int i = e.at("index");
    near3(at({{"id", a}, {"edge", i}, {"at", "start"}}), e["start"][0], e["start"][1], e["start"][2], "edge start");
    near3(at({{"id", a}, {"edge", i}}), e["mid"][0], e["mid"][1], e["mid"][2], "edge mid (default)");
    near3(at({{"id", a}, {"edge", i}, {"at", "end"}}), e["end"][0], e["end"][1], e["end"][2], "edge end");
    const json q = at({{"id", a}, {"edge", i}, {"t", 0.25}});
    for (int k = 0; k < 3; ++k)
      EXPECT_NEAR(q[k].get<double>(), 0.75 * e["start"][k].get<double>() + 0.25 * e["end"][k].get<double>(), 1e-6);
  }
  // an edge picked by a point near it (the selector every command takes)
  near3(at({{"id", a}, {"edge", {{"near", {500, -5, 0}}}}, {"at", "mid"}}), 500, 0, 0, "edge near");
  // between two points, with t
  near3(at({{"from", {0, 0, 0}}, {"to", {{"id", a}, {"corner", "max"}}}, {"t", 0.25}}), 250, 500, 750, "between");

  // level (z = its height, z then above it) and offset
  call("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2800}}}}});
  near3(at({{"id", a}, {"corner", "min"}, {"level", "2FL"}}), 0, 0, 2800, "on 2FL");
  near3(at({{"id", a}, {"corner", "min"}, {"level", "2FL"}, {"z", 100}, {"offset", {10, 20, 0}}}), 10, 20, 2900,
        "100 above 2FL, offset");
  near3(at({{"id", a}, {"corner", "max"}, {"z", 0}}), 1000, 2000, 0, "absolute z");
}

// move / copy_array / move_vertices from - to; a batch may refer to its own steps; old vectors still work.
TEST_F(PointRef, MovesFromPointToPoint) {
  const std::string a = box(0, 0, 0, 1000, 2000, 3000);
  const std::string b = box(5000, 5000, 0, 100, 100, 100);
  // b's min corner onto a's top far corner
  call("move", {{"ids", {b}}, {"from", {{"id", b}, {"corner", "min"}}}, {"to", {{"id", a}, {"corner", "max"}}}});
  near3(bounds(b).at("min"), 1000, 2000, 3000, "moved by references");
  // the old way still works
  call("move", {{"ids", {b}}, {"vector", {0, 0, -3000}}});
  near3(bounds(b).at("min"), 1000, 2000, 0, "moved by a vector");
  // a vector named by points
  call("move", {{"ids", {b}}, {"vector", {{"from", {0, 0, 0}}, {"to", {-1000, 0, 0}}}}});
  near3(bounds(b).at("min"), 0, 2000, 0, "vector from - to");
  // a vector along an edge: its start to its end, as get_object lists them
  const json edge = call("get_object", {{"id", a}}).at("edges")[0];
  call("move", {{"ids", {b}}, {"vector", {{"id", a}, {"edge", edge.at("index")}}}});
  near3(bounds(b).at("min"), edge["end"][0].get<double>() - edge["start"][0].get<double>(),
        2000 + edge["end"][1].get<double>() - edge["start"][1].get<double>(),
        edge["end"][2].get<double>() - edge["start"][2].get<double>(), "vector along an edge");
  call("move", {{"ids", {b}}, {"vector", {{"id", a}, {"edge", edge.at("index")}, {"reverse", true}}}});
  near3(bounds(b).at("min"), 0, 2000, 0, "and back (reverse)");
  // copies along a's front bottom edge, two steps of its length / 2 (divide)
  const json copies = call("copy_array", {{"ids", {b}}, {"count", 2}, {"divide", true},
                                          {"from", {{"id", a}, {"corner", "min"}}},
                                          {"to", {{"id", a}, {"corner", {"max", "min", "min"}}}}});
  ASSERT_EQ(copies.at("ids").size(), 2u);
  near3(bounds(copies["ids"][1]).at("min"), 1000, 2000, 0, "second copy one length on");
  // move_vertices by corner numbers, up to the top of a (from - to)
  const std::string c = box(3000, 0, 0, 1000, 1000, 1000);
  const json corners = call("get_object", {{"id", c}}).at("corners");
  json top = json::array();
  for (const json& v : corners)
    if (v["point"][2].get<double>() > 999.0 && v["point"][1].get<double>() < 1.0) top.push_back(v["index"]);
  ASSERT_EQ(top.size(), 2u);
  call("move_vertices", {{"id", c}, {"vertices", top}, {"from", {{"id", c}, {"corner", "max"}}},
                         {"to", {{"id", c}, {"corner", "max"}, {"offset", {0, 0, 500}}}}});
  near3(bounds(c).at("max"), 4000, 1000, 1500, "front top edge lifted 500");
  // inside a batch: "$1.id" in a reference
  const json step1 = {{"command", "create_box"},
                      {"args", {{"origin", {0, 0, 0}}, {"width", 50}, {"depth", 50}, {"height", 50}}}};
  const json face = {{"id", a}, {"face", {{"normal", {0, 0, 1}}}}};
  const json step2 = {{"command", "move"},
                      {"args", {{"ids", {"$1.id"}}, {"from", {{"id", "$1.id"}, {"corner", "min"}}}, {"to", face}}}};
  const json r = call("batch", {{"commands", json::array({step1, step2})}});
  const std::string made = r.at("results")[0].at("result").at("id");
  near3(bounds(made).at("min"), 500, 1000, 3000, "batch: onto the top face's centre");
}

// rotate from_direction / to_direction: the angle about the axis comes out of the two directions.
TEST_F(PointRef, RotatesOneDirectionOntoAnother) {
  const std::string a = box(0, 0, 0, 1000, 100, 100);
  const json minCorner = {{"id", a}, {"corner", "min"}};
  const json farCorner = {{"id", a}, {"corner", {"max", "min", "min"}}};
  const json fromDir = {{"from", minCorner}, {"to", farCorner}};
  const json toDir = {{"from", {0, 0, 0}}, {"to", {1, 1, 0}}};
  json r = call("rotate", {{"ids", {a}}, {"axis_origin", minCorner}, {"from_direction", fromDir}, {"to_direction", toDir}});
  EXPECT_NEAR(r.at("angle").get<double>(), 45.0, 1e-6) << r.dump();
  // the long edge now runs at 45°: measure against a line along x
  const json angle = call("measure", {{"a", {{"id", a}, {"edge", {{"near", {353.553, 353.553, 0}}}}}},
                                      {"b", {{"id", box(0, -5000, 0, 1000, 10, 10)}, {"edge", {{"near", {500, -5000, 0}}}}}}});
  EXPECT_NEAR(angle.at("angle").get<double>(), 45.0, 1e-6) << angle.dump();
  // a quarter turn the other way: from y onto x is -90 about +z
  r = call("rotate", {{"ids", {a}}, {"axis_origin", {0, 0, 0}}, {"from_direction", {0, 1, 0}}, {"to_direction", {1, 0, 0}}});
  EXPECT_NEAR(r.at("angle").get<double>(), -90.0, 1e-6);
  EXPECT_NE(refused("rotate", {{"ids", {a}}, {"axis_origin", {0, 0, 0}}, {"angle", 10}, {"from_direction", {1, 0, 0}},
                               {"to_direction", {0, 1, 0}}}).find("not both"), std::string::npos);
  EXPECT_NE(refused("rotate", {{"ids", {a}}, {"axis_origin", {0, 0, 0}}, {"from_direction", {0, 0, 1}},
                               {"to_direction", {0, 1, 0}}}).find("along the axis"), std::string::npos);
}

// measure: distances, the nearest points, delta, touching, angles between edges / faces.
TEST_F(PointRef, MeasuresDistancesAndAngles) {
  const std::string a = box(0, 0, 0, 1000, 1000, 1000);
  const std::string b = box(1500, 0, 0, 1000, 1000, 1000);
  json r = call("measure", {{"a", a}, {"b", b}});
  EXPECT_NEAR(r.at("distance").get<double>(), 500, 1e-6);
  EXPECT_NEAR(r.at("delta")[0].get<double>(), 500, 1e-6);
  EXPECT_FALSE(r.contains("touching"));
  r = call("measure", {{"a", {{"id", a}, {"corner", "max"}}}, {"b", {{"id", b}, {"corner", "max"}}}});
  EXPECT_NEAR(r.at("distance").get<double>(), 1500, 1e-6);
  near3(r.at("delta"), 1500, 0, 0, "corner to corner");
  r = call("measure", {{"a", {0, 0, 5000}}, {"b", {{"id", a}, {"face", {{"normal", {0, 0, 1}}}}}}});
  EXPECT_NEAR(r.at("distance").get<double>(), 4000, 1e-6);
  near3(r.at("b").at("point"), 0, 0, 1000, "nearest on the top");
  // faces: top and side are perpendicular, top and bottom parallel
  r = call("measure", {{"a", {{"id", a}, {"face", {{"normal", {0, 0, 1}}}}}}, {"b", {{"id", a}, {"face", {{"normal", {1, 0, 0}}}}}}});
  EXPECT_TRUE(r.at("perpendicular").get<bool>());
  EXPECT_TRUE(r.at("touching").get<bool>());
  r = call("measure", {{"a", {{"id", a}, {"face", {{"normal", {0, 0, 1}}}}}}, {"b", {{"id", b}, {"face", {{"normal", {0, 0, -1}}}}}}});
  EXPECT_TRUE(r.at("parallel").get<bool>());
  // overlapping boxes touch
  const std::string c = box(500, 500, 500, 1000, 1000, 1000);
  EXPECT_TRUE(call("measure", {{"a", a}, {"b", c}}).at("touching").get<bool>());
}

// get_object lists edges and corners unless told not to; the commands' schemas say references are taken.
TEST_F(PointRef, ObjectListsAndSchemas) {
  const std::string a = box(0, 0, 0, 1000, 2000, 3000);
  json o = call("get_object", {{"id", a}});
  EXPECT_TRUE(o.contains("faces"));
  ASSERT_EQ(o.at("edges").size(), 12u);
  for (const json& e : o.at("edges")) {
    const double len = e.at("length");
    EXPECT_TRUE(std::abs(len - 1000) < 1e-6 || std::abs(len - 2000) < 1e-6 || std::abs(len - 3000) < 1e-6) << e.dump();
  }
  o = call("get_object", {{"id", a}, {"elements", false}});
  EXPECT_FALSE(o.contains("edges"));
  EXPECT_FALSE(o.contains("corners"));
  const json schema = json::parse(api.schemaJson());
  auto find = [&](const std::string& name) {
    for (const json& c : schema)
      if (c.at("name") == name) return c.at("input_schema");
    ADD_FAILURE() << name;
    return json();
  };
  EXPECT_TRUE(find("move")["properties"]["to"].contains("anyOf"));
  EXPECT_TRUE(find("move")["properties"]["vector"].contains("anyOf"));
  EXPECT_TRUE(find("create_box")["properties"]["origin"].contains("anyOf"));
  EXPECT_TRUE(find("create_line")["properties"]["points"]["items"].contains("anyOf"));
  EXPECT_TRUE(find("rotate")["properties"]["from_direction"].contains("anyOf"));
  EXPECT_EQ(find("move")["required"], json::array({"ids"}));
  EXPECT_EQ(api.effectOf(json{{"command", "measure"}}.dump()), api::CommandApi::Effect::Read);
}

// Grid crossings and plan points: a wall by references is the wall by names; plan points take references too.
TEST_F(PointRef, GridAndPlanPoints) {
  call("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910}}, {"y_spacings", {1820}}});
  const json w1 = call("create_wall", {{"points", {"X1/Y1", "X2/Y1"}}, {"thickness", 120}, {"height", 2400}});
  const json w2 = call("create_wall", {{"points", {{{"grid", "X1/Y2"}}, {{"grid", "X2/Y2"}, {"offset", {0, 0, 999}}}}},
                                       {"thickness", 120}, {"height", 2400}});
  const std::string id1 = w1.contains("id") ? w1["id"].get<std::string>() : w1.at("ids")[0].get<std::string>();
  const std::string id2 = w2.contains("id") ? w2["id"].get<std::string>() : w2.at("ids")[0].get<std::string>();
  const json b1 = bounds(id1), b2 = bounds(id2);
  EXPECT_NEAR(b2["max"][0].get<double>() - b2["min"][0].get<double>(), b1["max"][0].get<double>() - b1["min"][0].get<double>(), 1e-6);
  EXPECT_NEAR(b2["min"][2].get<double>(), 0.0, 1e-6) << "plan points stand on the base, whatever z the reference has";
  // the crossing as a 3D point
  const json crossing = at({{"grid", "X3/Y2"}});
  EXPECT_NEAR(crossing[0].get<double>(), 1820, 1e-6);
  EXPECT_NEAR(crossing[1].get<double>(), 1820, 1e-6);
  // measure from a wall to a crossing
  const json d = call("measure", {{"a", id1}, {"b", {{"grid", "X1/Y2"}}}});
  EXPECT_NEAR(d.at("distance").get<double>(), 1820 - 60, 1e-6) << d.dump();
}

// A reference that cannot be read fails, says what is missing, and nothing changes.
TEST_F(PointRef, UnreadableReferencesChangeNothing) {
  const std::string a = box(0, 0, 0, 1000, 1000, 1000);
  const std::string b = box(2000, 0, 0, 100, 100, 100);
  auto moveTo = [&](const json& to) { return refused("move", {{"ids", {b}}, {"from", {0, 0, 0}}, {"to", to}}); };
  EXPECT_NE(moveTo({{"id", "nope"}, {"corner", "min"}}).find("no object with id 'nope'"), std::string::npos);
  EXPECT_NE(moveTo({{"id", a}, {"corner", "top"}}).find("\"min\", \"max\" or \"center\""), std::string::npos);
  EXPECT_NE(moveTo({{"id", a}, {"vertex", 99}}).find("has no corner 99 (it has 8"), std::string::npos);
  EXPECT_NE(moveTo({{"id", a}, {"edge", 99}}).find("edge index out of range"), std::string::npos);
  EXPECT_NE(moveTo({{"id", a}, {"edge", 1}, {"at", "top"}}).find("\"start\", \"mid\" or \"end\""), std::string::npos);
  EXPECT_NE(moveTo({{"id", a}, {"edge", 1}, {"t", 2}}).find("0 (start) to 1 (end)"), std::string::npos);
  EXPECT_NE(moveTo({{"id", a}}).find("give one of 'corner', 'vertex', 'face' or 'edge'"), std::string::npos);
  EXPECT_NE(moveTo({{"id", a}, {"corner", "min"}, {"vertex", 1}}).find("give one of"), std::string::npos);
  EXPECT_NE(moveTo({{"id", a}, {"corner", "min"}, {"level", "9FL"}}).find("no level '9FL'"), std::string::npos);
  EXPECT_NE(moveTo({{"grid", "X1/Y1"}}).find("no grid line named 'X1'"), std::string::npos);
  EXPECT_NE(moveTo({{"from", {0, 0, 0}}}).find("needs both 'from' and 'to'"), std::string::npos);
  EXPECT_NE(moveTo({{"where", 1}}).find("a point is [x, y, z] or a reference"), std::string::npos);
  EXPECT_NE(refused("move", {{"ids", {b}}, {"vector", {1, 0, 0}}, {"to", {0, 0, 0}}}).find("not both"), std::string::npos);
  EXPECT_NE(refused("move", {{"ids", {b}}, {"from", {0, 0, 0}}}).find("go together"), std::string::npos);
  EXPECT_NE(refused("move", {{"ids", {b}}}).find("missing argument 'vector' (or 'from' and 'to')"), std::string::npos);
  EXPECT_NE(refused("move", {{"ids", {b}}, {"vector", {{"id", a}, {"face", {{"normal", {1, 1, 0}}}}}}}).find("no planar face"),
            std::string::npos);
  near3(bounds(b).at("min"), 2000, 0, 0, "b stayed");
}

// An example model (a copy; never saved): SBR_POINTREF_MODEL=<path of a copy of 例題H .sbr>. A few steps an AI
// takes there with references only (no coordinate worked out): a box onto a wall's top corner, moved from its
// corner onto another wall's corner, copied along a wall's edge; measure checks each. Skipped without the
// variable (CI).
TEST_F(PointRef, ExampleModelSteps) {
  const char* path = std::getenv("SBR_POINTREF_MODEL");
  if (!path || !*path) GTEST_SKIP() << "SBR_POINTREF_MODEL not set";
  call("open", {{"path", path}});
  const json walls = call("query_objects", {{"attributes", {{"kind", "wall"}}}, {"limit", 50}}).at("objects");
  ASSERT_GE(walls.size(), 2u);
  const std::string w1 = walls[0].at("id"), w2 = walls[1].at("id");
  // 1. a 300 box with its min corner on the top corner of the first wall
  const std::string b = call("create_box", {{"origin", {{"id", w1}, {"corner", {"min", "min", "max"}}}},
                                            {"width", 300}, {"depth", 300}, {"height", 300}}).at("id");
  json d = call("measure", {{"a", {{"id", b}, {"corner", "min"}}}, {"b", {{"id", w1}, {"corner", {"min", "min", "max"}}}}});
  EXPECT_NEAR(d.at("distance").get<double>(), 0.0, 1e-6) << d.dump();
  // 2. its corner onto the second wall's first corner (get_object.corners)
  const json c = call("get_object", {{"id", w2}}).at("corners")[0];
  call("move", {{"ids", {b}}, {"from", {{"id", b}, {"corner", "min"}}}, {"to", {{"id", w2}, {"vertex", c.at("index")}}}});
  d = call("measure", {{"a", {{"id", b}, {"corner", "min"}}}, {"b", c.at("point")}});
  EXPECT_NEAR(d.at("distance").get<double>(), 0.0, 1e-3) << d.dump();
  // 3. three more along the second wall's longest edge, end to end (divide)
  const json edges = call("get_object", {{"id", w2}}).at("edges");
  json longest;
  for (const json& e : edges)
    if (e.contains("length") && (longest.is_null() || e["length"].get<double>() > longest["length"].get<double>())) longest = e;
  const json copies = call("copy_array", {{"ids", {b}}, {"count", 3}, {"divide", true},
                                          {"vector", {{"id", w2}, {"edge", longest.at("index")}}}});
  ASSERT_EQ(copies.at("ids").size(), 3u);
  d = call("measure", {{"a", {{"id", b}, {"corner", "min"}}}, {"b", {{"id", copies["ids"][2]}, {"corner", "min"}}}});
  EXPECT_NEAR(d.at("distance").get<double>(), longest.at("length").get<double>(), 1e-3) << d.dump();
  std::printf("example: walls %s / %s, longest edge %.1f mm, last copy %.3f mm away\n", w1.c_str(), w2.c_str(),
              longest.at("length").get<double>(), d.at("distance").get<double>());
}
