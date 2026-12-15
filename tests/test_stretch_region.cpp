// Lane stretch (G-F, docs/lanes/stretch.md): stretch by a region (AutoCAD's STRETCH), from the modeler
// and from the command API.
#include <cmath>
#include <gtest/gtest.h>

#include <BRepGProp.hxx>
#include <GProp_GProps.hxx>
#include <nlohmann/json.hpp>

#include "TestHelpers.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using json = nlohmann::json;
using namespace sbr;
using namespace sbr::doc;

namespace {

struct StretchRegion : testing::Test {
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
  double field(const std::string& id, const std::string& key) {
    const json info = ok("member_info", {{"id", id}});
    for (const json& f : info["fields"])
      if (f["key"] == key) return f["value"].get<double>();
    return -1;
  }
  double volume(const ObjectId& id) {
    GProp_GProps props;
    BRepGProp::VolumeProperties(m.document().worldShape(id), props);
    return props.Mass();
  }
  // A room of four walls 6000 x 4000, drawn round from the origin: south, east, north, west.
  std::vector<std::string> room() {
    const json ids = ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}},
                                        {"thickness", 120}, {"height", 3000}})["ids"];
    std::vector<std::string> out;
    for (const json& id : ids) out.push_back(id.get<std::string>());
    return out;
  }
  static json northHalf() { return {{"min", {-1000, 3000, -100}}, {"max", {7000, 5000, 4000}}}; }
};

const json* itemOf(const json& result, const std::string& id) {
  for (const json& i : result["items"])
    if (i["id"] == id) return &i;
  return nullptr;
}

}  // namespace

// The owner's "家を北へ 455 伸ばす": the north wall moves, the east and west walls get longer, the
// corners stay joined, the south wall stays. One undo step.
TEST_F(StretchRegion, ARoomIsLengthenedNorthAndItsCornersStay) {
  const auto w = room();
  const double east = field(w[1], "length"), west = field(w[3], "length"), south = field(w[0], "length");
  const json r = ok("stretch", {{"region", northHalf()}, {"vector", {0, 455, 0}}});
  ASSERT_NE(itemOf(r, w[2]), nullptr) << r.dump();
  EXPECT_EQ((*itemOf(r, w[2]))["action"], "move");
  EXPECT_EQ((*itemOf(r, w[1]))["action"], "length");
  EXPECT_EQ((*itemOf(r, w[1]))["end"], "end");
  EXPECT_EQ((*itemOf(r, w[3]))["end"], "start");
  EXPECT_EQ(itemOf(r, w[0]), nullptr);
  EXPECT_NEAR(field(w[1], "length"), east + 455, 1e-3);
  EXPECT_NEAR(field(w[3], "length"), west + 455, 1e-3);
  EXPECT_NEAR(field(w[0], "length"), south, 1e-3);
  // The north wall stands 455 further north; the corners are still joints (a wall at each end).
  const Bnd_Box north = m.document().worldBounds(*m.document().find(w[2]));
  EXPECT_NEAR(north.CornerMax().Y(), 4000 + 60 + 455, 1.0);
  const auto east2 = m.document().worldBounds(*m.document().find(w[1]));
  EXPECT_NEAR(east2.CornerMax().Y(), north.CornerMax().Y(), 1.0);
  // One undo step takes all of it back.
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(field(w[1], "length"), east, 1e-3);
  EXPECT_NEAR(field(w[3], "length"), west, 1e-3);
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(w[2])).CornerMax().Y(), 4060, 1.0);
}

// Openings whose middle is inside go with the vector; the others stay where they are.
TEST_F(StretchRegion, OpeningsInsideTheRegionMoveWithIt) {
  const auto w = room();
  // Two windows in the east wall: one near the north end (inside the region), one near the south.
  ok("place_openings", {{"host", w[1]}, {"face_normal", {1, 0, 0}}, {"width", 800}, {"height", 1000}, {"sill", 900},
                        {"at", {6060, 3400, 1400}}});
  ok("place_openings", {{"host", w[1]}, {"face_normal", {1, 0, 0}}, {"width", 800}, {"height", 1000}, {"sill", 900},
                        {"at", {6060, 1000, 1400}}});
  const json before = ok("list_openings", {{"ids", {w[1]}}});
  const json r = ok("stretch", {{"region", northHalf()}, {"vector", {0, 455, 0}}});
  ASSERT_NE(itemOf(r, w[1]), nullptr);
  EXPECT_EQ((*itemOf(r, w[1]))["openings"].size(), 1u) << r.dump();
  const json after = ok("list_openings", {{"ids", {w[1]}}});
  auto centerY = [](const json& list, double nearY) {
    for (const json& o : list["hosts"][0]["openings"])
      if (std::abs(o["center"][1].get<double>() - nearY) < 600) return o["center"][1].get<double>();
    return -1.0;
  };
  EXPECT_NEAR(centerY(after, 3400 + 455), 3400 + 455, 1.0) << after.dump();
  EXPECT_NEAR(centerY(after, 1000), 1000, 1.0) << after.dump();
  (void)before;
}

// Pulling the tops up (only the tops in the region, a vector straight up): the walls get taller.
TEST_F(StretchRegion, TopsInTheRegionRaiseTheWalls) {
  const auto w = room();
  const json r = ok("stretch", {{"region", {{"min", {-1000, -1000, 2900}}, {"max", {7000, 5000, 3100}}}}, {"vector", {0, 0, 300}}});
  for (const std::string& id : w) {
    ASSERT_NE(itemOf(r, id), nullptr) << r.dump();
    EXPECT_EQ((*itemOf(r, id))["action"], "height");
    EXPECT_NEAR(field(id, "height"), 3300, 1e-3);
  }
  // Sideways is refused (a height only goes up or down).
  const std::string why = refused("stretch", {{"region", {{"min", {-1000, -1000, 3200}}, {"max", {7000, 5000, 3400}}}},
                                              {"vector", {100, 0, 0}}});
  EXPECT_NE(why.find("height"), std::string::npos) << why;
}

// Joints (docs/90 B-04) as trim / extend keeps them: a partition's end joined to a wall the region
// leaves is refused, nothing changes; a vector across a wall's line is refused too.
TEST_F(StretchRegion, JointsThatWouldPartAreRefused) {
  const auto w = room();
  const double eastBefore = field(w[1], "length");
  const json part = ok("create_wall", {{"points", {{3000, 60}, {3000, 3940}}}, {"thickness", 120}, {"height", 3000}})["ids"];
  const std::string p = part[0];
  const double before = field(p, "length");
  // Only the partition's north end in the region: it is joined to the north wall, which stays.
  std::string why = refused("stretch", {{"region", {{"min", {2800, 3700, -100}}, {"max", {3200, 4100, 4000}}}},
                                        {"vector", {0, -500, 0}}});
  EXPECT_NE(why.find("joined"), std::string::npos) << why;
  EXPECT_NEAR(field(p, "length"), before, 1e-9);
  // The east wall's north end with the north wall in too, but the vector runs east: the east wall would turn.
  why = refused("stretch", {{"region", northHalf()}, {"vector", {300, 300, 0}}});
  EXPECT_NE(why.find("not along the wall"), std::string::npos) << why;
  // preview says the same and changes nothing.
  const json pv = ok("stretch", {{"region", northHalf()}, {"vector", {300, 300, 0}}, {"preview", true}});
  EXPECT_TRUE(pv["preview"].get<bool>());
  EXPECT_FALSE(pv["refused"].empty());
  EXPECT_NEAR(field(w[1], "length"), eastBefore, 1e-9);
}

// A solid's corners inside move (the box gets longer); a line's points inside move; a member's end.
TEST_F(StretchRegion, SolidsLinesAndMembersStretch) {
  auto rect = m.createRectangle(geom::SketchPlane::ground(), 1000, 1000);
  ASSERT_TRUE(rect.ok());
  ASSERT_TRUE(m.extrude(*rect, 1000).ok());
  const ObjectId box = *rect;
  const json line = ok("create_line", {{"points", {{0, 3000, 0}, {1000, 3000, 0}, {1000, 4000, 0}}}});
  const std::string l = line["id"];
  const json beam = ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 240}}},
                                         {"start", {-2000, 6000, 1500}}, {"end", {1000, 6000, 1500}}, {"role", "beam"}});
  const std::string b = beam["id"];
  const json r = ok("stretch", {{"region", {{"min", {900, -500, -500}}, {"max", {1500, 7000, 2000}}}}, {"vector", {500, 0, 0}}});
  EXPECT_EQ((*itemOf(r, box))["action"], "points");
  EXPECT_NEAR(volume(box), 1.5e9, 1e3);
  const auto* pts = std::get_if<PolylineCurve>(&m.document().find(l)->recipe.base);
  ASSERT_NE(pts, nullptr);
  EXPECT_NEAR(pts->points[0].X(), 0, 1e-6);
  EXPECT_NEAR(pts->points[1].X(), 1500, 1e-6);
  EXPECT_NEAR(pts->points[2].X(), 1500, 1e-6);
  EXPECT_NEAR(field(b, "length"), 3500, 1e-3);
  EXPECT_EQ((*itemOf(r, b))["end"], "end");
  // One undo step for all three.
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(volume(box), 1.0e9, 1e3);
  EXPECT_NEAR(field(b, "length"), 3000, 1e-3);
}

// Things whose sizes their own tool keeps are refused when the region cuts across them; taken in
// whole they move. A region with nothing in it says so.
TEST_F(StretchRegion, ARoofCutAcrossIsRefusedAndMovedWhole) {
  const json roof = ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"height", 3000}});
  const std::string id = roof["id"];
  const std::string why = refused("stretch", {{"region", northHalf()}, {"vector", {0, 455, 0}}});
  EXPECT_NE(why.find("its own tool"), std::string::npos) << why;
  const json r = ok("stretch", {{"region", {{"min", {-2000, -2000, -100}}, {"max", {8000, 6000, 9000}}}}, {"vector", {0, 455, 0}}});
  EXPECT_EQ((*itemOf(r, id))["action"], "move");
  const std::string none = refused("stretch", {{"region", {{"min", {50000, 50000, 0}}, {"max", {60000, 60000, 10}}}},
                                               {"vector", {0, 455, 0}}});
  EXPECT_NE(none.find("Nothing to stretch"), std::string::npos) << none;
}

// A plan outline (with heights) and from / to, as the AI may give them; 'ids' limits the stretch.
TEST_F(StretchRegion, AnOutlineInPlanAndFromToWork) {
  const auto w = room();
  const double east = field(w[1], "length");
  const json r = ok("stretch", {{"region", {{"outline", {{-1000, 3000}, {7000, 3000}, {7000, 5000}, {-1000, 5000}}}}},
                                {"from", {0, 4000, 0}}, {"to", {0, 4910, 0}}, {"ids", w}});
  EXPECT_NEAR(field(w[1], "length"), east + 910, 1e-3) << r.dump();
  EXPECT_EQ((*itemOf(r, w[2]))["action"], "move");
}
