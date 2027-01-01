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
#include <sstream>
#include <string>
#include <vector>

#include "sbr/ConstructionCheck.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SiteFit.h"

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
  // (and the 受け梁 under the floor's beams: the one beam in their plane, the default since lane frameends1, is test_frameends1's)
  json inputs = {{"x_bays", 8}, {"y_bays", 8}, {"roof", "gable"}, {"ridge_axis", "x"}, {"floor_beams", "grid"}, {"opening_beams", "under"},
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

// Lane framefix3 (例題 F・G・N): the 受け梁's top is at the underside of the beam it holds. Where a beam of another depth passes over
// its end, that beam hung 30 mm over it (a shallower one) or ran 30 mm into it (a deeper one), and the second-storey column there
// stood on the 受け梁, through the floor beam. The column under the end goes up to that beam now, the 受け梁 at its side.
TEST_F(BeamSupports, AHeaderUnderBeamsOfTwoDepths) {
  const auto first = make(overSill());
  const double fl = elevation(first, "first_fl");
  const auto walls = m.createWalls({{0, 3640, fl}, {7280, 3640, fl}}, 120, 2400);
  ASSERT_TRUE(walls) << walls.error();
  const auto door = m.placeOpeningAt(walls->front(), gp::DY(), gp_Pnt(2730, 3640, fl + 1000), 780, 2000, 0);
  ASSERT_TRUE(door) << door.error();
  const auto r = frame({{"replace", first.at("frame")},
                        {"inputs", {{"opening_hosts", {*door}}, {"omit_columns_in_openings", true},
                                    {"member_sections", {{"floor/2/beam/3", "TIMBER-105x270"}, {"floor/2/beam/4", "TIMBER-105x300"}}}}}});
  const std::string header = "support/1/2,4-4,4";
  const auto parts = byKey();
  ASSERT_TRUE(parts.count(header)) << r.at("added_supports").dump();
  const auto low = [&](const std::string& key) { return box(key).CornerMin().Z(); };
  const auto high = [&](const std::string& key) { return box(key).CornerMax().Z(); };
  EXPECT_NEAR(high(header), low("floor/2/beam/3"), 0.1);                          // the beam it holds lies on it
  EXPECT_NEAR(low("floor/2/beam/2") - high(header), 30, 0.1);                     // the three are of three depths
  EXPECT_NEAR(low("floor/2/beam/4") - high(header), -30, 0.1);
  for (const std::string i : {"2", "4"}) {
    SCOPED_TRACE(i);
    EXPECT_NEAR(high("column/" + i + "/4/1"), low("floor/2/beam/" + i), 0.1);     // no gap, nothing run into
    EXPECT_NEAR(low("column/" + i + "/4/2"), high("floor/2/beam/" + i), 0.1);     // the upper column on the floor beam
    EXPECT_NEAR((low("column/" + i + "/4/head") + high("column/" + i + "/4/head")) / 2, low("floor/2/beam/" + i), 0.1);
  }
  EXPECT_NEAR(low("column/3/4/2"), high("floor/2/beam/3"), 0.1);
  EXPECT_EQ(collisions(), 0);
  const auto read = construction::checkFrame(m.document(), R"({"rules":["COM-02","TMB-01","TMB-02"]})");
  ASSERT_TRUE(read) << read.error();
  for (const auto& row : json(json::parse(*read).at("results"))) EXPECT_NE(row.at("status"), "fail") << row.dump();
}

// The three houses it was found on, made again: every column's head is at the lowest beam over it, no upper column's foot is under a
// floor beam's top, and the frame's checks say nothing new.
TEST_F(BeamSupports, TheExamplesHeadersMeetTheBeamsOverTheirEnds) {
  for (const std::string name : {"f", "g", "n"}) {
    SCOPED_TRACE(name);
    m.newDocument();
    const auto open = json::parse(api.execute(json{{"command", "open"}, {"args", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr"}}}}.dump()));
    ASSERT_TRUE(open.value("ok", false)) << open.dump().substr(0, 400);
    std::string id;
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) id = o.id;
    // Lane frameends1: saved with the beam over an opening in the floor beams' plane (one). Made again so: no 受け梁 under them, a column's
    // head at the lowest beam over it. Then as before (under), where the 受け梁 meets the beams over its ends.
    frame({{"replace", id}, {"inputs", json::object()}});
    int held = 0;
    for (const auto& [key, o] : byKey()) {
      if (key.rfind("support/1/", 0) != 0 || !o->attributes.count("opening_beam")) continue;
      EXPECT_EQ(o->attributes.at("opening_beam"), "one") << key;
      std::stringstream all(o->attributes.at("holds"));
      for (std::string beam; all >> beam; ++held) EXPECT_NEAR(box(beam).CornerMax().Z(), box(key).CornerMax().Z(), 0.1) << key << " " << beam;
    }
    EXPECT_GE(held, 1);
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) id = o.id;
    frame({{"replace", id}, {"inputs", {{"opening_beams", "under"}}}});
    struct Box6 { std::string key; double b[6]; };
    std::vector<Box6> beams, columns;
    int headers = 0;
    for (const auto& [key, o] : byKey()) {
      const auto kind = o->attributes.count("kind") ? o->attributes.at("kind") : "";
      if (o->attributes.count("display_only")) continue;
      const bool beam = kind == "floor_beam" || kind == "rim_beam";
      if (!beam && kind != "column") continue;
      Box6 p{key, {}};
      Bnd_Box all = m.document().worldBounds(*o);
      all.SetGap(0);
      all.Get(p.b[0], p.b[1], p.b[2], p.b[3], p.b[4], p.b[5]);
      (beam ? beams : columns).push_back(p);
      headers += beam && key.rfind("support/1/", 0) == 0;
    }
    EXPECT_GE(headers, 1);
    int seen = 0;
    for (const auto& c : columns) {
      const double cx = (c.b[0] + c.b[3]) / 2, cy = (c.b[1] + c.b[4]) / 2;
      for (const auto& h : beams) {  // the columns at the ends of the 受け梁
        if (h.key.rfind("support/1/", 0) != 0) continue;
        const bool along = h.b[3] - h.b[0] > h.b[4] - h.b[1];
        const double hx = (h.b[0] + h.b[3]) / 2, hy = (h.b[1] + h.b[4]) / 2;
        const bool end = along ? std::abs(cy - hy) < 1 && std::min(std::abs(cx - h.b[0]), std::abs(cx - h.b[3])) < 1
                               : std::abs(cx - hx) < 1 && std::min(std::abs(cy - h.b[1]), std::abs(cy - h.b[4])) < 1;
        if (!end) continue;
        double under = 1e300, top = -1e300;
        for (const auto& b : beams)
          if (b.key != h.key && b.b[5] > h.b[5] + 100 && b.b[5] < h.b[5] + 500 && b.b[0] - 1 <= cx && cx <= b.b[3] + 1 && b.b[1] - 1 <= cy && cy <= b.b[4] + 1)
            under = std::min(under, b.b[2]), top = std::max(top, b.b[5]);
        if (under > 1e299) continue;
        ++seen;
        if (c.b[2] < h.b[2])  // of the first storey: on the 受け梁's underside with the beam on the 受け梁, or up to the beam
          EXPECT_TRUE(std::abs(c.b[5] - under) < 0.1 || (std::abs(c.b[5] - h.b[2]) < 0.1 && std::abs(under - h.b[5]) < 0.1))
              << c.key << " " << c.b[5] << " beam " << under << " header " << h.b[2] << "-" << h.b[5];
        else
          EXPECT_NEAR(c.b[2], top, 0.1) << c.key;
      }
    }
    EXPECT_GE(seen, 2);
    const auto read = construction::checkFrame(m.document(), R"({"rules":["COM-01","COM-02","TMB-01","TMB-02"]})");
    ASSERT_TRUE(read) << read.error();
    for (const auto& row : json(json::parse(*read).at("results"))) EXPECT_NE(row.at("status"), "fail") << row.dump().substr(0, 400);
  }
}

// Every example made again: no timber runs through another or misses the one it is to hold by up to 80 mm. Counted here from the boxes
// alone, for all the level beams (the 納まらない所 looks at the 受け梁 only), and none is told there. A new one must be put right, or
// written into kKnown with its reason.
TEST_F(BeamSupports, NoTimberOfTheExamplesRunsThroughAnotherOrMissesIt) {
  static const std::map<std::string, std::string> kKnown = {};  // "house: a > b" -> why it is so
  for (const std::string name : {"e", "f", "g", "h", "j", "k", "n"}) {
    SCOPED_TRACE(name);
    m.newDocument();
    const auto open = json::parse(api.execute(json{{"command", "open"}, {"args", {{"path", std::string(SBR_SOURCE_DIR) + "/examples/example_" + name + ".sbr"}}}}.dump()));
    ASSERT_TRUE(open.value("ok", false)) << open.dump().substr(0, 400);
    std::string id;
    for (const auto& o : m.document().objects())
      if (const auto* g = std::get_if<GroupNode>(&o.recipe.base); g && !g->constructionFrame.empty()) id = o.id;
    frame({{"replace", id}, {"inputs", json::object()}});
    struct Part { std::string key; double b[6]; bool alongX() const { return b[3] - b[0] >= b[4] - b[1]; } };
    std::vector<Part> beams, columns;
    for (const auto& [key, o] : byKey()) {
      const auto kind = o->attributes.count("kind") ? o->attributes.at("kind") : "";
      if (o->attributes.count("display_only")) continue;
      const bool column = kind == "column" || kind == "through_column";
      if (!column && kind != "floor_beam" && kind != "rim_beam" && kind != "eave_beam" && kind != "roof_beam") continue;
      Part p{key, {}};
      Bnd_Box all = m.document().worldBounds(*o);
      all.SetGap(0);
      all.Get(p.b[0], p.b[1], p.b[2], p.b[3], p.b[4], p.b[5]);
      if (column) columns.push_back(p);
      else if (p.b[5] - p.b[2] < 600) beams.push_back(p);
    }
    ASSERT_GT(beams.size(), 10u);
    ASSERT_GT(columns.size(), 10u);
    int pairs = 0;
    const auto tell = [&](const Part& a, const Part& b, const std::string& what, double mm) {
      if (!kKnown.count(name + ": " + a.key + " > " + b.key)) ADD_FAILURE() << a.key << " " << what << " " << b.key << " " << mm << " mm";
    };
    for (const auto& a : beams)
      for (const auto& b : beams) {  // a crosses over b
        if (a.alongX() == b.alongX() || a.b[5] <= b.b[5] + 80) continue;
        const double x0 = std::max(a.b[0], b.b[0]), x1 = std::min(a.b[3], b.b[3]), y0 = std::max(a.b[1], b.b[1]), y1 = std::min(a.b[4], b.b[4]);
        if (x1 - x0 < 1 || y1 - y0 < 1) continue;
        ++pairs;
        const double apart = a.b[2] - b.b[5], x = (x0 + x1) / 2, y = (y0 + y1) / 2;
        if (std::abs(apart) < 0.5 || std::abs(apart) > 80) continue;
        if (std::none_of(columns.begin(), columns.end(), [&](const Part& c) { return std::abs(c.b[5] - a.b[2]) < 0.5 && x > c.b[0] - 70 && x < c.b[3] + 70 && y > c.b[1] - 70 && y < c.b[4] + 70; }))
          tell(a, b, apart > 0 ? "hangs over" : "is in", std::abs(apart));
      }
    for (const auto& c : columns) {
      const double x = (c.b[0] + c.b[3]) / 2, y = (c.b[1] + c.b[4]) / 2;
      double under = 1e300;
      const Part* over = nullptr;
      // Lane examplefix6: with a beam running on over it seated on its head (a 跳ね出し梁), a deeper one that ends there is let into
      // the column's side (胴差し), and is not what the head is to meet.
      const auto endsHere = [&](const Part& b) {
        return b.alongX() ? std::abs(x - b.b[0]) < 1 || std::abs(x - b.b[3]) < 1 : std::abs(y - b.b[1]) < 1 || std::abs(y - b.b[4]) < 1;
      };
      const bool seated = std::any_of(beams.begin(), beams.end(), [&](const Part& b) {
        return x > b.b[0] - 1 && x < b.b[3] + 1 && y > b.b[1] - 1 && y < b.b[4] + 1 && !endsHere(b) && std::abs(b.b[2] - c.b[5]) < 0.5;
      });
      for (const auto& b : beams) {
        if (x < b.b[0] - 1 || x > b.b[3] + 1 || y < b.b[1] - 1 || y > b.b[4] + 1) continue;
        const bool on = b.alongX() ? b.b[0] < c.b[0] - 20 && b.b[3] > c.b[3] + 20 : b.b[1] < c.b[1] - 20 && b.b[4] > c.b[4] + 20;
        if (on && c.b[2] < b.b[5] - 5 && c.b[5] > b.b[5] + 5) tell(c, b, "runs through", b.b[5] - c.b[2]);
        if (seated && endsHere(b) && b.b[2] < c.b[5]) continue;
        if (b.b[5] > c.b[5] + 80 && std::abs(b.b[2] - c.b[5]) <= 80 && b.b[2] < under) under = b.b[2], over = &b;  // the lowest beam over its head
      }
      if (over && std::abs(under - c.b[5]) > 0.5) tell(c, *over, "does not meet", under - c.b[5]);
    }
    for (const auto& f : siteFits(m.document()))
      if (f.kind == "column_through_beam" || f.kind == "header_off_beam") ADD_FAILURE() << f.text;
    EXPECT_GT(pairs, name == "e" || name == "j" ? -1 : 0);
  }
}

// What the frame cannot put right is told with its figure: a column let down through the beam it stood on, a 受け梁 let down under its own.
TEST_F(BeamSupports, AColumnThroughABeamAndAHeaderOffItAreTold) {
  const auto first = make(overSill());
  const double fl = elevation(first, "first_fl");
  const auto walls = m.createWalls({{0, 3640, fl}, {7280, 3640, fl}}, 120, 2400);
  ASSERT_TRUE(walls) << walls.error();
  const auto door = m.placeOpeningAt(walls->front(), gp::DY(), gp_Pnt(2730, 3640, fl + 1000), 780, 2000, 0);
  ASSERT_TRUE(door) << door.error();
  frame({{"replace", first.at("frame")}, {"inputs", {{"opening_hosts", {*door}}, {"omit_columns_in_openings", true}}}});
  const auto told = [&](const std::string& kind) {
    std::vector<SiteFit> out;
    for (const auto& f : siteFits(m.document()))
      if (f.kind == kind) out.push_back(f);
    return out;
  };
  EXPECT_TRUE(told("column_through_beam").empty());
  EXPECT_TRUE(told("header_off_beam").empty());
  const auto down = [&](const std::string& key, double by) {
    const auto r = json::parse(api.execute(json{{"command", "move"}, {"args", {{"ids", {byKey().at(key)->id}}, {"vector", {0, 0, -by}}}}}.dump()));
    ASSERT_TRUE(r.value("ok", false)) << r.dump();
  };
  down("column/6/4/2", 100);
  const auto through = told("column_through_beam");
  ASSERT_EQ(through.size(), 1u);
  EXPECT_NE(through[0].text.find("床梁を 100 mm 貫いている"), std::string::npos) << through[0].text;
  EXPECT_TRUE(siteFitListed(through[0]));
  EXPECT_NE(siteFitTitle(m.document(), through[0]).find("梁を貫く柱"), std::string::npos);
  down("support/1/2,4-4,4", 30);
  const auto off = told("header_off_beam");
  ASSERT_EQ(off.size(), 3u);  // the three beams over it (the columns at its ends stop under it)
  for (const auto& f : off) EXPECT_NE(f.text.find("30 mm 離れている"), std::string::npos) << f.text;
  down("support/1/2,4-4,4", -50);
  for (const auto& f : told("header_off_beam")) EXPECT_NE(f.text.find("20 mm 重なっている"), std::string::npos) << f.text;
  EXPECT_EQ(told("header_off_beam").size(), 3u);
}
