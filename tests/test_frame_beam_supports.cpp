// Lane struct3 (A1-15, docs/lanes/struct3.md): a long second-floor beam (床梁) or roof beam (小屋梁) with no place to
// be joined within one stock length gets a support (inputs.beam_supports: "auto", the default; "none" leaves it):
// a column at the farthest grid point on its line whose joint place (beam_joint_offset_mm past it) is within the
// stock, standing on a sill (first storey) or on a second-floor beam held up there (second storey); in a door of
// the wall under it, a 受け梁 over the door between the nearest grid points where a column can stand. The joints
// then go 150 mm past it (木造住宅工事仕様書 2025年版 5.9.5・5.6.2; not law). And: a floor post that is only a
// hardware mark (床束 under a 大引) is no support of the beams two storeys over it.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <gp.hxx>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct BeamSupports : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  // Through the AI command (the same path the MCP tool generate_frame takes).
  json frame(json args) {
    args["preview"] = false;
    args["expected_revision"] = m.history().revision();
    const auto r = json::parse(api.execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << r.dump();
    return r.value("result", json::object());
  }
  json make(const json& inputs) { return frame({{"inputs", inputs}}); }
  std::map<std::string, const Object*> byKey() const {
    std::map<std::string, const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key")) out[o.attributes.at("frame_key")] = &o;
    return out;
  }
  std::string attr(const std::string& key, const std::string& name) const {
    const auto all = byKey();
    if (!all.count(key)) return "";
    const auto it = all.at(key)->attributes.find(name);
    return it == all.at(key)->attributes.end() ? "" : it->second;
  }
  Bnd_Box box(const std::string& key) const { return m.document().worldBounds(*byKey().at(key)); }
  // Joint marks of a member along Y (the beams here run along Y), as Y on its line.
  std::vector<double> joints(const std::string& member) const {
    std::vector<double> out;
    for (const auto& [key, o] : byKey())
      if (key.rfind(member + "/joint/", 0) == 0) {
        const auto b = m.document().worldBounds(*o);
        out.push_back(std::round((b.CornerMin().Y() + b.CornerMax().Y()) / 2));
      }
    std::sort(out.begin(), out.end());
    return out;
  }
  static bool warns(const json& result, const std::string& text) {
    for (const auto& w : result.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  static std::set<std::string> added(const json& result) {
    std::set<std::string> out;
    for (const auto& a : result.value("added_supports", json::array())) out.insert(a.at("key").get<std::string>());
    return out;
  }
  int collisions() const {
    const auto result = construction::checkFrame(m.document(), R"({"rules":["COM-01"]})");
    EXPECT_TRUE(result) << result.error();
    int n = 0;
    for (const auto& row : json(json::parse(*result).at("results"))) {
      if (!row.at("targets").empty()) ++n;
      else n += row.at("measured").at("collisions").get<int>();
    }
    return n;
  }
  double elevation(const json& result, const std::string& level) const {
    const std::string id = result.at("levels").at(level);
    for (const auto& l : m.document().settings().levels)
      if (l.id == id) return l.elevation;
    ADD_FAILURE() << level;
    return 0;
  }
};
const std::string kNoPlace = "定尺の長さの中に継ぐ所";
// 8 x 8 bays, two storeys, an interior bearing wall line Y5 (j = 4) with a sill under it.
// Lane floorfound (D-17): the second floor's beams of the old layout (floor_beams "grid": a beam on every line), whose
// supports these tests are about; the 大梁・小梁 layout is test_floorfound's.
json overSill(const json& more = json::object()) {
  json inputs = {{"x_bays", 8}, {"y_bays", 8}, {"roof", "gable"}, {"ridge_axis", "x"}, {"floor_beams", "grid"},
                 {"interior_sills", json::array({json{{"from", {0, 4}}, {"to", {8, 4}}}})}};
  inputs.update(more);
  return inputs;
}
}  // namespace

// The floor beams (7,280 long, along Y) cross the sill of Y5 at 3,640: a 管柱 there on the sill holds each up,
// and the joint is 150 past it. The roof beams over them get a second-storey column on the floor beam at the same
// point, which that column holds up (the load goes straight down). No beam is left without a place to be joined.
TEST_F(BeamSupports, BeamsOverAnInteriorSillGetAColumnOnIt) {
  const auto r = make(overSill());
  EXPECT_FALSE(warns(r, kNoPlace)) << r.at("warnings").dump();
  const auto keys = added(r);
  for (int i = 1; i <= 7; ++i) {
    const std::string i_ = std::to_string(i);
    EXPECT_TRUE(keys.count("column/" + i_ + "/4/1")) << i;
    EXPECT_TRUE(keys.count("column/" + i_ + "/4/2")) << i;
    EXPECT_EQ(joints("floor/2/beam/" + i_), std::vector<double>{3790}) << i;
    EXPECT_EQ(joints("roof/main/tie/" + i_), std::vector<double>{3790}) << i;
    EXPECT_EQ(attr("column/" + i_ + "/4/1", "beam_support"), "floor/2/beam/" + i_);
    EXPECT_EQ(attr("column/" + i_ + "/4/2", "beam_support"), "roof/main/tie/" + i_);
    // The first-storey column from the sill to the floor beam; the second from the floor beam to the roof beam.
    EXPECT_NEAR(box("column/" + i_ + "/4/1").CornerMax().Z(), box("floor/2/beam/" + i_).CornerMin().Z(), 1);
    EXPECT_NEAR(box("column/" + i_ + "/4/2").CornerMin().Z(), box("floor/2/beam/" + i_).CornerMax().Z(), 1);
    EXPECT_NEAR(box("column/" + i_ + "/4/2").CornerMax().Z(), box("roof/main/tie/" + i_).CornerMin().Z(), 1);
  }
  EXPECT_EQ(keys.size(), 14u);
  // Their connections are counted like the other columns' (N値 per column head and foot).
  const auto all = byKey();
  EXPECT_TRUE(all.count("column/3/4/foot") && all.count("column/3/4/head") && all.count("column/3/4/2/foot") &&
              all.count("column/3/4/2/head"));
  // Nothing added collides with anything (COM-01 as without them).
  const int with = collisions();
  Modeler bare;
  ASSERT_TRUE(bare.generateFrame(json{{"inputs", overSill({{"beam_supports", "none"}})}}.dump()));
  const auto none = construction::checkFrame(bare.document(), R"({"rules":["COM-01"]})");
  ASSERT_TRUE(none) << none.error();
  int without = 0;
  for (const auto& row : json(json::parse(*none).at("results")))
    without += row.at("targets").empty() ? row.at("measured").at("collisions").get<int>() : 1;
  EXPECT_EQ(with, without);
}

// beam_supports none: nothing added, the joint at the stock length, and the warning as before.
TEST_F(BeamSupports, NoneLeavesTheBeamsAndWarns) {
  const auto r = make(overSill({{"beam_supports", "none"}}));
  EXPECT_TRUE(added(r).empty());
  EXPECT_TRUE(warns(r, kNoPlace));
  EXPECT_EQ(joints("floor/2/beam/3"), std::vector<double>{4000});
  EXPECT_FALSE(byKey().count("column/3/4/1"));
}

// Without a sill under the beams (the standard frame), no first-storey column can stand there, and no second-storey
// column stands on a beam held up by nothing: nothing is added and the warning stays. The 床束 under the first floor
// (hardware marks, STEEL-POST-UNSELECTED) used to be taken for supports of the second-floor beams over them (their
// joints were at 2,880 and 6,520): now the beams over them are joined at the stock length.
TEST_F(BeamSupports, NoSillNoColumnAndFloorPostMarksHoldNothingUpstairs) {
  const auto r = make({{"x_bays", 10}, {"y_bays", 8}, {"roof", "gable"}, {"ridge_axis", "x"}, {"floor_beams", "grid"}});  // lane floorfound
  EXPECT_TRUE(added(r).empty()) << r.at("added_supports").dump();
  EXPECT_TRUE(warns(r, kNoPlace));
  EXPECT_EQ(joints("floor/2/beam/2"), std::vector<double>{4000});
  EXPECT_EQ(joints("roof/main/tie/2"), std::vector<double>{4000});
}

// A door in the wall on Y5 at X4 (2,730): no column in it. A 受け梁 (floor beam) goes over the door along the wall
// from X3 to X5, under the floor beams, with a column at each end on the sill; the floor beams X3-X5 rest on it and
// are joined 150 past it. The column at X3 (made first for the floor beam X3) is cut down under the 受け梁.
TEST_F(BeamSupports, ADoorUnderTheBeamGetsAHeaderOverIt) {
  const auto first = make(overSill());
  const double fl = elevation(first, "first_fl");
  const auto walls = m.createWalls({{0, 3640, fl}, {7280, 3640, fl}}, 120, 2400);
  ASSERT_TRUE(walls) << walls.error();
  const auto door = m.placeOpeningAt(walls->front(), gp::DY(), gp_Pnt(2730, 3640, fl + 1000), 780, 2000, 0);
  ASSERT_TRUE(door) << door.error();
  const auto r = frame({{"replace", first.at("frame")},
                        {"inputs", {{"opening_hosts", {*door}}, {"omit_columns_in_openings", true}}}});
  EXPECT_FALSE(warns(r, kNoPlace)) << r.at("warnings").dump();
  const auto keys = added(r);
  EXPECT_TRUE(keys.count("support/1/2,4-4,4")) << r.at("added_supports").dump();
  EXPECT_FALSE(byKey().count("column/3/4/1"));
  EXPECT_EQ(attr("support/1/2,4-4,4", "kind"), "floor_beam");
  const double under = box("floor/2/beam/3").CornerMin().Z();
  EXPECT_NEAR(box("support/1/2,4-4,4").CornerMax().Z(), under, 1);
  const double header = box("support/1/2,4-4,4").CornerMin().Z();
  EXPECT_NEAR(box("column/2/4/1").CornerMax().Z(), header, 1);
  EXPECT_NEAR(box("column/4/4/1").CornerMax().Z(), header, 1);
  EXPECT_NEAR((box("column/2/4/head").CornerMin().Z() + box("column/2/4/head").CornerMax().Z()) / 2, header, 1);
  for (const auto* beam : {"floor/2/beam/2", "floor/2/beam/3", "floor/2/beam/4"})
    EXPECT_EQ(joints(beam), std::vector<double>{3790}) << beam;
  // The roof beam over the door stands its second-storey column on the floor beam the 受け梁 holds.
  EXPECT_TRUE(keys.count("column/3/4/2"));
  EXPECT_EQ(joints("roof/main/tie/3"), std::vector<double>{3790});
}

// The joint offset is an input too (beam_joint_offset_mm, also in the frame dialog): 300 puts the joints 300 past.
TEST_F(BeamSupports, TheOffsetMovesTheJoints) {
  make(overSill({{"beam_joint_offset_mm", 300}}));
  EXPECT_EQ(joints("floor/2/beam/5"), std::vector<double>{3940});
}
