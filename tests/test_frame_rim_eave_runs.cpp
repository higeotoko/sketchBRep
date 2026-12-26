// Lane rim-eave-runs (A1-15): the 胴差 (rim_beam) and 桁 (eave_beam) are long members, corner to corner along
// a side, not one grid bay each, and are joined past a column as 木造住宅工事仕様書（2025年版）5.1.6 胴差・
// 5.1.7 軒げた set (docs/research/joint_positions_jhf_spec.md; not law): beam_joint_offset_mm (default 150)
// past a column, never in a bay (between two columns) that carries a brace or where a beam frames in between
// the columns (梁・筋かいを受ける柱の間を避け). docs/lanes/rim-eave-runs.md.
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

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
gp_Pnt middle(const Bnd_Box& b) {
  return gp_Pnt((b.CornerMin().X() + b.CornerMax().X()) / 2, (b.CornerMin().Y() + b.CornerMax().Y()) / 2,
                (b.CornerMin().Z() + b.CornerMax().Z()) / 2);
}

struct RimEaveRuns : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json frame(json inputs = json::object()) {
    json args{{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}};
    const auto r = json::parse(api.execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << r.dump();
    return r.value("result", json::object());
  }
  std::map<std::string, const Object*> byKey() const {
    std::map<std::string, const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key")) out[o.attributes.at("frame_key")] = &o;
    return out;
  }
  std::string kind(const Object& o) const {
    const auto it = o.attributes.find("kind");
    return it == o.attributes.end() ? "" : it->second;
  }
  // Keys of the members of a role whose key starts with the prefix.
  std::set<std::string> members(const std::string& role, const std::string& prefix) const {
    std::set<std::string> out;
    for (const auto& [key, o] : byKey())
      if (kind(*o) == role && key.rfind(prefix, 0) == 0) out.insert(key);
    return out;
  }
  // Joint marks of a member, as distances along X (or Y) on its line.
  std::vector<double> joints(const std::string& member, bool alongX) const {
    std::vector<double> out;
    for (const auto& [key, o] : byKey())
      if (key.rfind(member + "/joint/", 0) == 0) {
        const auto c = middle(m.document().worldBounds(*o));
        out.push_back(std::round(alongX ? c.X() : c.Y()));
      }
    std::sort(out.begin(), out.end());
    return out;
  }
};
}  // namespace

// The standard 2-storey frame (10 x 8 bays): each side of the main roof's eaves is one member from corner to
// corner (the columns stand under it), keyed by its two corners like the bay pieces were. The 2nd-floor rim
// is cut at each through column (a 胴差 frames into a 通し柱's side; through it, the two would collide): in a
// generated frame every column on the upper floor's outline is a through column, so the rim stays a piece per bay.
TEST_F(RimEaveRuns, EaveBeamsAreCornerToCornerRunsAndTheRimStopsAtThroughColumns) {
  frame({{"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now)
  EXPECT_EQ(members("eave_beam", "roof/main/eaves/"),
            (std::set<std::string>{"roof/main/eaves/0,0-10,0", "roof/main/eaves/0,8-10,8", "roof/main/eaves/0,0-0,8",
                                   "roof/main/eaves/10,0-10,8"}));
  const auto all = byKey();
  const auto box = m.document().worldBounds(*all.at("roof/main/eaves/0,0-10,0"));
  // Lane examplefix1: 9,100 from corner to corner and out to the verges (450 each way), as the 母屋.
  EXPECT_NEAR(box.CornerMax().X() - box.CornerMin().X(), 9100 + 2 * 450, 1);
  const auto rims = members("rim_beam", "floor2/rim/");
  EXPECT_EQ(rims.size(), 36u);
  EXPECT_TRUE(rims.count("floor2/rim/0,0-1,0"));
  // No rim piece has a through column inside it (other than at its ends).
  std::vector<gp_Pnt> through;
  for (const auto& [key, o] : all)
    if (kind(*o) == "through_column") through.push_back(middle(m.document().worldBounds(*o)));
  ASSERT_EQ(through.size(), 36u);
  for (const auto& key : rims) {
    const auto b = m.document().worldBounds(*all.at(key));
    for (const auto& c : through) {
      const bool insideX = c.X() > b.CornerMin().X() + 105 && c.X() < b.CornerMax().X() - 105;
      const bool insideY = c.Y() > b.CornerMin().Y() + 105 && c.Y() < b.CornerMax().Y() - 105;
      const bool onLine = c.X() >= b.CornerMin().X() && c.X() <= b.CornerMax().X() && c.Y() >= b.CornerMin().Y() &&
                          c.Y() <= b.CornerMax().Y();
      EXPECT_FALSE(onLine && (insideX || insideY)) << key << " passes a through column";
    }
  }
}

// Joints of the eaves (9100 long, stock 4000) are 150 mm past a column. Lane struct3: a bay with a brace under the
// eave beam (storey 2, X4-X5 and X5-X6) is no longer avoided: 木造住宅工事仕様書 5.1.7 軒げた names the bays
// that receive a beam only (roles.json eave_beam joint_avoid_braced_bays false; 5.1.6 胴差 names 梁・筋かい and
// the rim still avoids them). So the joints were at 3790 and 7430; lane examplefix1: at 2880 and 6520, the 桁 starting at
// the verge, 450 out (the lane rim-eave-runs avoided the braces: 1970, 5610).
TEST_F(RimEaveRuns, EaveJointsArePastAColumnOutsideBracedBays) {
  const json braces = json::array({json{{"storey", 2}, {"from", {4, 0}}, {"to", {5, 0}}},
                                   json{{"storey", 2}, {"from", {3, 0}}, {"to", {4, 0}}},
                                   json{{"storey", 1}, {"from", {6, 0}}, {"to", {7, 0}}},
                                   json{{"storey", 2}, {"from", {10, 4}}, {"to", {10, 5}}}});
  frame({{"braces", braces}});
  EXPECT_EQ(joints("roof/main/eaves/0,0-10,0", true), (std::vector<double>{2880, 6520}));
  // Any side: each joint 150 past a grid line (a column), at most a stock apart.
  const auto sides = std::vector<std::pair<std::string, bool>>{
      {"roof/main/eaves/0,8-10,8", true}, {"roof/main/eaves/0,0-0,8", false}, {"roof/main/eaves/10,0-10,8", false}};
  for (const auto& [key, alongX] : sides) {
    const auto at = joints(key, alongX);
    EXPECT_FALSE(at.empty()) << key;
    double last = 0;
    for (const double a : at) {
      EXPECT_NEAR(std::fmod(a, 910), 150, 1) << key << " " << a;
      EXPECT_LE(a - last, 4000 + 1) << key;
      last = a;
    }
    EXPECT_LE((alongX ? 9100 : 7280) - last, 4000 + 1) << key;
  }
}

// A one-storey frame: the storey's braces end under the eave beam too (given from right to left here). Lane
// struct3: the eaves do not avoid a braced bay (5.1.7, above) unless the role table says so
// (set_construction_overrides: eave_beam joint_avoid_braced_bays true), as the lane rim-eave-runs had it.
TEST_F(RimEaveRuns, OneStoreyEaveJointsAvoidBracedBays) {
  const json one = {{"x_bays", 9}, {"y_bays", 2}, {"storeys", 1},
                    {"braces", json::array({json{{"storey", 1}, {"from", {5, 0}}, {"to", {4, 0}}}})}};
  const auto made = frame(one);
  EXPECT_EQ(joints("roof/main/eaves/0,0-9,0", true), (std::vector<double>{2880, 6520}));
  const auto set = m.setConstructionOverrides(
      "timber", R"({"source":{"name":"test","version":"1","date":"2026-12-02","url":"https://example.org"},)"
                R"("normative":"user","roles":{"entries":{"eave_beam":{"joint_avoid_braced_bays":true}}}})");
  ASSERT_TRUE(set) << set.message();
  const auto again = m.generateFrame(json{{"replace", made["frame"]}}.dump());
  ASSERT_TRUE(again) << again.error();
  EXPECT_EQ(joints("roof/main/eaves/0,0-9,0", true), (std::vector<double>{2880, 6520}));
}

// A beam framing into the eave beam between two columns (here the roof ties at X5 and X6, where the columns
// in a window were left out): the bay X4-X7 receives a beam, so no joint goes in it (else 2880).
TEST_F(RimEaveRuns, EaveJointsAvoidABayWhereABeamFramesInBetweenColumns) {
  const auto walls = m.createWalls({{0, 0, 600}, {8190, 0, 600}}, 120, 2400);
  ASSERT_TRUE(walls);
  const auto cut = m.placeOpenings(walls->front(), gp::DY(), 1, 1800, 1000, 700);
  ASSERT_TRUE(cut);
  const auto made = frame({{"x_bays", 9}, {"y_bays", 2}, {"storeys", 1}, {"opening_hosts", {*cut}},
                           {"omit_columns_in_openings", true}});
  // 22 less the 2 in the window, and a 窓柱 each side of it (lane framefix D-1)
  EXPECT_EQ(made["counts"]["column"], 22);
  // Lane framefix: the 窓柱 split the bay X4-X7: X4 to the first 窓柱 receives no beam, so the joint 150 past X4 (2,880)
  // is there now; none goes between the 窓柱, where the ties at X5 and X6 frame in.
  EXPECT_EQ(joints("roof/main/eaves/0,0-9,0", true), (std::vector<double>{2880, 6520}));
}

// 梁端の金物: at the two ends of each piece, so at the corners and on both sides of each through column (the
// 胴差's 仕口 to it); none where the beam runs over a column standing under it (that column's head connection).
TEST_F(RimEaveRuns, BeamEndPlatesAtRunEndsAndThroughColumns) {
  frame({{"through_columns", "perimeter"}});  // lane posts (D-15): the through columns as before (the default is key now)
  int rim = 0, eave = 0;
  for (const auto& [key, o] : byKey()) {
    if (kind(*o) != "beam_end_plate") continue;
    rim += key.rfind("floor2/rim/", 0) == 0;
    eave += key.rfind("roof/main/eaves/", 0) == 0;
  }
  EXPECT_EQ(eave, 8);  // 4 runs x 2 ends
  EXPECT_EQ(rim, 8 + 2 * 32);  // the ends, and 2 at each of the 32 through columns between the corners
}

// A frame regenerated over a hand-edited bay piece of an older frame (key roof/main/eaves/i,j-k,l of one bay)
// keeps it, and the run is cut around it instead of overlapping it.
TEST_F(RimEaveRuns, AKeptBayPieceOfAnOlderFrameCutsTheRun) {
  const auto made = frame({{"x_bays", 4}, {"y_bays", 3}});
  const auto all = byKey();
  ASSERT_TRUE(all.count("roof/main/eaves/0,0-4,0"));
  ASSERT_TRUE(m.setAttribute({all.at("roof/main/eaves/0,0-4,0")->id}, "frame_key", "roof/main/eaves/1,0-2,0"));
  const auto r = m.generateFrame(json{{"replace", made["frame"]}, {"on_modified", "preserve"}}.dump());
  ASSERT_TRUE(r) << r.error();
  const auto eaves = members("eave_beam", "roof/main/eaves/");
  EXPECT_TRUE(eaves.count("roof/main/eaves/0,0-1,0")) << json(eaves).dump();
  EXPECT_TRUE(eaves.count("roof/main/eaves/2,0-4,0")) << json(eaves).dump();
  EXPECT_TRUE(eaves.count("roof/main/eaves/1,0-2,0")) << json(eaves).dump();  // the kept piece
  EXPECT_FALSE(eaves.count("roof/main/eaves/0,0-4,0")) << json(eaves).dump();
}
