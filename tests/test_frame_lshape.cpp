// Lane lshape (roadmap C2-5): a frame whose first floor is an L (a plan with a notch), from the frame input first_floor
// (an outline through grid points, or rectangles). The L is made by the rules of the rectangle: columns on every
// outline point (the 入隅 too), sills round the outline (an L's corner: the one along X goes through), girders and
// joists inside the plan only, 火打ち at the 出隅, the 胴差 / 桁 round the outline, the lean-to roofs cut to the plan,
// and what reads the plan (the wall quantity's side parts, the N value's 出隅, the 軸組図) reads the L.
// A rectangle given as first_floor is the frame as before. docs/lanes/lshape.md.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/ConstructionCheck.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;  // the module
// 8 x 6 bays with the corner X5..X9 / Y4..Y7 (x 3640..7280, y 2730..5460) left out.
json lOutline() { return json::array({{0, 0}, {8, 0}, {8, 3}, {4, 3}, {4, 6}, {0, 6}}); }
json lInputs(json more = json::object()) {
  json in = {{"x_bays", 8}, {"y_bays", 6}, {"first_floor", {{"outline", lOutline()}}}};
  in.merge_patch(more);
  return in;
}
bool inNotch(double x, double y) { return x > 4 * M + 1 && y > 3 * M + 1; }

struct LShape : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(json args) {
    args["expected_revision"] = m.history().revision();
    return json::parse(api.execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
  }
  json frame(json inputs) {
    const auto r = run({{"inputs", inputs}, {"preview", false}});
    EXPECT_TRUE(r.value("ok", false)) << r.dump();
    return r.value("result", json::object());
  }
  std::string refused(json inputs) {
    const auto r = run({{"inputs", inputs}, {"preview", false}});
    EXPECT_FALSE(r.value("ok", true)) << r.dump();
    return r.value("error", std::string());
  }
  std::map<std::string, const Object*> byKey() const {
    std::map<std::string, const Object*> out;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("frame_key")) out[o.attributes.at("frame_key")] = &o;
    return out;
  }
  std::string kind(const std::string& key) const {
    const auto all = byKey();
    const auto it = all.find(key);
    if (it == all.end()) return "";
    const auto k = it->second->attributes.find("kind");
    return k == it->second->attributes.end() ? "" : k->second;
  }
  std::set<std::string> keys(const std::string& prefix, const std::string& role = "") const {
    std::set<std::string> out;
    for (const auto& [key, o] : byKey()) {
      if (key.rfind(prefix, 0) != 0) continue;
      const auto k = o->attributes.find("kind");
      if (role.empty() || (k != o->attributes.end() && k->second == role)) out.insert(key);
    }
    return out;
  }
  Bnd_Box bounds(const std::string& key) const {
    const auto all = byKey();
    EXPECT_TRUE(all.count(key)) << key;
    return all.count(key) ? m.document().worldBounds(*all.at(key)) : Bnd_Box();
  }
  static bool warns(const json& result, const std::string& text) {
    for (const auto& w : result.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  // The members (not hardware marks) of a role that overlap one another by more than 1 mm in X, Y and Z.
  int overlaps(const std::string& role) const {
    std::vector<Bnd_Box> boxes;
    for (const auto& o : m.document().objects())
      if (o.attributes.count("kind") && o.attributes.at("kind") == role && !o.attributes.count("display_only"))
        boxes.push_back(m.document().worldBounds(o));
    int n = 0;
    for (std::size_t i = 0; i < boxes.size(); ++i)
      for (std::size_t j = i + 1; j < boxes.size(); ++j) {
        const gp_Pnt a0 = boxes[i].CornerMin(), a1 = boxes[i].CornerMax(), b0 = boxes[j].CornerMin(),
                     b1 = boxes[j].CornerMax();
        if (std::min(a1.X(), b1.X()) - std::max(a0.X(), b0.X()) > 1 &&
            std::min(a1.Y(), b1.Y()) - std::max(a0.Y(), b0.Y()) > 1 &&
            std::min(a1.Z(), b1.Z()) - std::max(a0.Z(), b0.Z()) > 1)
          ++n;
      }
    return n;
  }
};
}  // namespace

// A rectangle as first_floor ({x, y} or its outline) is the frame as before: the same parts in the same places, and
// no first_floor in the result.
TEST_F(LShape, ARectangleGivenAsFirstFloorIsTheFrameAsBefore) {
  const json before = frame({{"x_bays", 8}, {"y_bays", 6}, {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  std::map<std::string, std::array<double, 6>> places;
  for (const auto& [key, o] : byKey()) {
    if (key.rfind("grid/", 0) == 0) continue;  // the grid's key names its id
    double a[6] = {0, 0, 0, 0, 0, 0};
    if (const Bnd_Box b = m.document().worldBounds(*o); !b.IsVoid()) b.Get(a[0], a[1], a[2], a[3], a[4], a[5]);
    places[key] = {a[0], a[1], a[2], a[3], a[4], a[5]};
  }
  EXPECT_FALSE(before.contains("first_floor"));
  for (const json& given : {json{{"x", {0, 8}}, {"y", {0, 6}}},
                            json{{"outline", json::array({{0, 6}, {0, 0}, {8, 0}, {8, 6}})}},
                            json{{"rectangles", json::array({{{"x", {0, 8}}, {"y", {0, 3}}}, {{"x", {0, 8}}, {"y", {3, 6}}}})}}}) {
    Modeler other;
    api::CommandApi otherApi{other};
    const json r = json::parse(otherApi.execute(
        json{{"command", "generate_frame"},
             {"args", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"first_floor", given},
                                   {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})}}},
                       {"preview", false}, {"expected_revision", other.history().revision()}}}}
            .dump()));
    ASSERT_TRUE(r.value("ok", false)) << r.dump();
    EXPECT_EQ(r["result"]["counts"], before["counts"]) << given.dump();
    EXPECT_FALSE(r["result"].contains("first_floor"));
    std::size_t same = 0;
    for (const auto& o : other.document().objects()) {
      if (!o.attributes.count("frame_key") || o.attributes.at("frame_key").rfind("grid/", 0) == 0) continue;
      const auto it = places.find(o.attributes.at("frame_key"));
      ASSERT_NE(it, places.end()) << o.attributes.at("frame_key");
      double a[6] = {0, 0, 0, 0, 0, 0};
      if (const Bnd_Box b = other.document().worldBounds(o); !b.IsVoid()) b.Get(a[0], a[1], a[2], a[3], a[4], a[5]);
      for (int k = 0; k < 6; ++k) EXPECT_NEAR(a[k], it->second[k], 1e-6) << it->first;
      ++same;
    }
    EXPECT_EQ(same, places.size());
  }
}

// The L (two storeys, the second floor over X1..X5): columns on every outline point and none in the notch; the sills
// round the six sides, the 入隅's two meeting like the corners (the one along X goes through, the other stops at its
// face), so no two sills overlap; girders and joists inside the plan only; 火打ち at the five 出隅.
TEST_F(LShape, TheLFrameFollowsTheOutline) {
  const json r = frame(lInputs({{"second_floor", {{"x", {0, 4}}, {"y", {0, 6}}}}}));
  // Columns: 28 outline points (8+3+4+3+4+6 bays); the 入隅 X5Y4 and the two 出隅 of the notch are columns.
  for (const auto* key : {"column/4/3/1", "column/8/3/1", "column/4/6/1", "column/6/3/1", "column/4/5/1"})
    EXPECT_FALSE(kind(key).empty()) << key;
  for (const auto* key : {"column/8/6/1", "column/6/6/1", "column/8/4/1", "column/6/5/1"}) EXPECT_EQ(kind(key), "") << key;
  // X5Y4 is on the second floor's outline: a through column (perimeter, the default).
  EXPECT_EQ(kind("column/4/3/1"), "through_column");
  EXPECT_EQ(kind("column/8/3/1"), "column");
  // Sills: one run a side, keyed by its line.
  for (const auto* prefix : {"sill/y0/", "sill/y3/", "sill/y6/", "sill/x0/", "sill/x4/", "sill/x8/"})
    EXPECT_FALSE(keys(prefix, "sill").empty()) << prefix;
  EXPECT_TRUE(keys("sill/inner/").empty());
  const Bnd_Box y3 = bounds("sill/y3/0"), x4 = bounds("sill/x4/0");
  const double half = (y3.CornerMax().Y() - y3.CornerMin().Y()) / 2;
  EXPECT_NEAR(y3.CornerMin().X(), 4 * M - half, 1e-6);  // through to the face of X5's sill
  EXPECT_NEAR(x4.CornerMin().Y(), 3 * M + half, 1e-6);  // stops at the face of Y4's sill
  for (const auto& key : keys("sill/y6/", "sill")) EXPECT_LE(bounds(key).CornerMax().X(), 4 * M + half + 1e-6) << key;
  EXPECT_EQ(overlaps("sill"), 0);
  // The first floor's girders: Y2 across, Y4 and Y6 inside the L's arm only (X1..X5).
  EXPECT_FALSE(kind("floor/1/beam/1").empty());
  EXPECT_FALSE(kind("floor/1/beam/3/0-4").empty());
  EXPECT_FALSE(kind("floor/1/beam/5/0-4").empty());
  EXPECT_EQ(kind("floor/1/beam/3"), "");
  // Nothing of the first floor in the notch (joists, boards, girders, posts).
  for (const auto& o : m.document().objects()) {
    if (o.layer != "1階床組" || !o.attributes.count("frame_key")) continue;
    const Bnd_Box b = m.document().worldBounds(o);
    const double cx = (b.CornerMin().X() + b.CornerMax().X()) / 2, cy = (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
    EXPECT_FALSE(inNotch(cx, cy)) << o.attributes.at("frame_key");
  }
  // The last joist of the arm's X4 column is the 際根太 beside X5 (the outline), over Y4..Y7 only (lane subfloor1: it stood on X5).
  const Bnd_Box end = bounds("floor/1/joists/3/0/wall/1/3");
  EXPECT_LT(end.CornerMax().X(), 4 * M - 60 + 0.1);
  EXPECT_GT(end.CornerMax().X(), 4 * M - 70);
  EXPECT_NEAR(end.CornerMin().Y(), 3 * M, 1);
  EXPECT_NEAR(end.CornerMax().Y(), 6 * M, 1);
  // 火打ち (first floor): the five 出隅.
  EXPECT_EQ(keys("floor/1/horizontal_brace/", "horizontal_brace").size(), 5u);
  // Studs on the outline bays only.
  EXPECT_FALSE(kind("stud/1/x/5/3/0").empty());
  EXPECT_EQ(kind("stud/1/x/5/6/0"), "");
  EXPECT_FALSE(kind("stud/1/y/4/4/0").empty());
  // The lean-to over the bar's east half (X5..X9, Y1..Y4) only: one roof, its eaves inside that part.
  EXPECT_FALSE(keys("roof/lower/0/").empty());
  EXPECT_TRUE(keys("roof/lower/1/").empty());
  for (const auto& key : keys("roof/lower/0/eaves/", "eave_beam")) {
    const Bnd_Box b = bounds(key);
    EXPECT_GE(b.CornerMin().X(), 4 * M - 200) << key;
    EXPECT_LE(b.CornerMax().Y(), 3 * M + 450 + 1) << key;  // (lane examplefix1: out to the verge)
  }
  // The plan in the result: the outline counter-clockwise from X1Y1, its area by the column axes, and the side parts
  // (quarters of the box at both ends) as the wall quantity's 四分割法 takes them.
  ASSERT_TRUE(r.contains("first_floor")) << r.dump();
  const json& plan = r["first_floor"];
  EXPECT_EQ(plan["outline"], lOutline());
  EXPECT_NEAR(plan["area_m2"].get<double>(), 36 * .91 * .91, .006);  // 29.81
  EXPECT_NEAR(plan["side_areas_m2"]["X"][0].get<double>(), 7.28 * 1.365, .006);   // Y low quarter: all 8 bays wide
  EXPECT_NEAR(plan["side_areas_m2"]["X"][1].get<double>(), 3.64 * 1.365, .006);   // Y high quarter: the arm only
  EXPECT_NEAR(plan["side_areas_m2"]["Y"][0].get<double>(), 1.82 * 5.46, .006);
  EXPECT_NEAR(plan["side_areas_m2"]["Y"][1].get<double>(), 1.82 * 2.73, .006);
  EXPECT_EQ(plan["plan"], (json{{"x", {0.0, 7280.0}}, {"y", {0.0, 5460.0}}}));
  EXPECT_FALSE(warns(r, "一番大きい"));
}

// The L given as rectangles is the same L.
TEST_F(LShape, RectanglesMakeTheSameL) {
  const json a = frame(lInputs());
  Modeler other;
  api::CommandApi otherApi{other};
  json in = lInputs();
  in["first_floor"] = {{"rectangles", json::array({{{"x", {0, 8}}, {"y", {0, 3}}}, {{"x", {0, 4}}, {"y", {3, 6}}}})}};
  const json b = json::parse(otherApi.execute(
      json{{"command", "generate_frame"},
           {"args", {{"inputs", in}, {"preview", false}, {"expected_revision", other.history().revision()}}}}
          .dump()));
  ASSERT_TRUE(b.value("ok", false)) << b.dump();
  EXPECT_EQ(b["result"]["counts"], a["counts"]);
  EXPECT_EQ(b["result"]["first_floor"]["outline"], a["first_floor"]["outline"]);
}

// No second_floor over an L: the largest rectangle in it (the first found: X1..X5 x Y1..Y7), said in the warnings.
// A second floor that is not on the L is refused. (Lane upperfree: one partly on it, reaching out over the notch, is an
// overhang, made with its beams run out over the first storey's wall: test_upperfree.cpp.)
TEST_F(LShape, TheSecondFloorDefaultsToTheLargestRectangleAndMustSitOnTheL) {
  const json r = frame(lInputs({{"through_columns", "perimeter"}}));  // lane posts (D-15): the through columns as before (the default is key now)
  EXPECT_TRUE(warns(r, "一番大きい長方形 X1〜X5・Y1〜Y7")) << r.dump();
  EXPECT_EQ(kind("floor2/rim/3,0-4,0"), "rim_beam");  // cut at each through column (perimeter)
  EXPECT_EQ(kind("floor2/rim/4,5-4,6"), "rim_beam");
  EXPECT_EQ(kind("floor2/rim/4,0-5,0"), "");
  EXPECT_NE(refused(lInputs({{"second_floor", {{"x", {6, 8}}, {"y", {5, 6}}}}})).find("stand on first_floor"),
            std::string::npos);
}

// The second floor over the bar (X1..X9 x Y1..Y4): the arm is the lean-to, its shed roof over the arm only; the
// columns of the arm stay one storey, those of the bar are through columns.
TEST_F(LShape, TheSecondFloorOverTheBarLeavesTheArmALeanTo) {
  frame(lInputs({{"second_floor", {{"x", {0, 8}}, {"y", {0, 3}}}}}));
  EXPECT_EQ(kind("column/8/3/1"), "through_column");
  EXPECT_EQ(kind("column/4/3/1"), "through_column");
  EXPECT_EQ(kind("column/4/6/1"), "column");
  EXPECT_EQ(kind("column/4/6/2"), "");
  EXPECT_FALSE(keys("roof/lower/0/").empty());
  EXPECT_TRUE(keys("roof/lower/1/").empty());
  for (const auto& key : keys("roof/lower/0/eaves/", "eave_beam")) {
    const Bnd_Box b = bounds(key);
    EXPECT_GE(b.CornerMin().Y(), 3 * M - 200) << key;
    EXPECT_LE(b.CornerMax().X(), 4 * M + 450 + 1) << key;  // (lane examplefix1: out to the verge)
  }
  const auto checked = construction::checkFrame(m.document());
  ASSERT_TRUE(checked) << checked.error();
}

// One storey: the eave beams (桁) round the six sides and the roof beams across inside the plan; no purlins or rafters
// (the L's roof is the designer's), said in the warnings.
TEST_F(LShape, OneStoreyLHasEavesRoundItAndRoofBeamsInside) {
  const json r = frame(lInputs({{"storeys", 1}}));
  for (const auto* key : {"roof/main/eaves/0,0-8,0", "roof/main/eaves/4,3-8,3", "roof/main/eaves/0,6-4,6",
                          "roof/main/eaves/0,0-0,6", "roof/main/eaves/4,3-4,6", "roof/main/eaves/8,0-8,3"})
    EXPECT_EQ(kind(key), "eave_beam") << key;
  EXPECT_EQ(kind("roof/main/tie/2/0-6"), "roof_beam");
  EXPECT_EQ(kind("roof/main/tie/4/0-3"), "roof_beam");
  EXPECT_EQ(kind("roof/main/tie/6/0-3"), "roof_beam");
  EXPECT_TRUE(keys("roof/main/rafter/").empty());
  EXPECT_TRUE(keys("roof/main/purlin/").empty());
  EXPECT_TRUE(warns(r, "L 字の平屋の小屋組")) << r.dump();
}

// An interior sill from the 入隅 into the house, along the notch's side line, is one run with that side (joined past a
// column, not two pieces butting on the corner column); the girder on that line gives way. One wholly on the outline
// is refused as before.
TEST_F(LShape, AnInteriorSillFromTheInnerCornerJoinsTheOutlineSill) {
  frame(lInputs({{"interior_sills", json::array({{{"from", {0, 3}}, {"to", {4, 3}}}})}}));
  EXPECT_TRUE(keys("sill/inner/").empty());
  double low = 1e9, high = -1e9;
  for (const auto& key : keys("sill/y3/", "sill")) {
    low = std::min(low, bounds(key).CornerMin().X());
    high = std::max(high, bounds(key).CornerMax().X());
  }
  const Bnd_Box y3 = bounds("sill/y3/0");
  const double half = (y3.CornerMax().Y() - y3.CornerMin().Y()) / 2;
  EXPECT_NEAR(low, half + 7.5, 1e-6);     // a T on X1's sill: stops at its face (7.5 in: lane outerdefault1)
  EXPECT_NEAR(high, 8 * M + half - 7.5, 1e-6);  // the corner X9Y4: through, to the outer face
  EXPECT_FALSE(keys("sill/y3/joint/").empty());
  EXPECT_TRUE(keys("floor/1/beam/3").empty());
  EXPECT_EQ(overlaps("sill"), 0);
  Modeler other;
  api::CommandApi otherApi{other};
  const json r = json::parse(otherApi.execute(
      json{{"command", "generate_frame"},
           {"args", {{"inputs", lInputs({{"interior_sills", json::array({{{"from", {4, 3}}, {"to", {8, 3}}}})}})},
                     {"preview", false}, {"expected_revision", other.history().revision()}}}}
          .dump()));
  EXPECT_FALSE(r.value("ok", true));
  EXPECT_NE(r.value("error", std::string()).find("perimeter already has sills"), std::string::npos) << r.dump();
}

// Braces on the notch's sides are outer walls (under the 胴差 as on the box's); one across the notch is refused.
TEST_F(LShape, BracesOnTheNotchAndAcrossIt) {
  frame(lInputs({{"second_floor", {{"x", {0, 4}}, {"y", {0, 6}}}},
                 {"braces", json::array({{{"storey", 1}, {"from", {5, 3}}, {"to", {6, 3}}},
                                         {{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})}}));
  // Lane framegen (G-7): each brace's head at the top of the column at its head (the underside of the beam over it):
  // on the notch (one storey) the 下屋's eave beam at 2FL (before: the 胴差's height, 28 mm under that beam). On the
  // box, at a through column, it stays under the 胴差 as before.
  const Bnd_Box notchHead = bounds("brace/0/head");
  EXPECT_NEAR(notchHead.CornerMin().Z(), bounds("column/6/3/1").CornerMax().Z(), 1);  // the plate mark stands on its point
  EXPECT_LT(bounds("brace/1").CornerMax().Z(), bounds("brace/0").CornerMax().Z());
  EXPECT_NE(refused(lInputs({{"braces", json::array({{{"storey", 1}, {"from", {5, 4}}, {"to", {6, 4}}}})}})).find("brace"),
            std::string::npos);
}

// Plans that are not one piece of whole bays without a hole are refused with the reason.
TEST_F(LShape, BadPlansAreRefused) {
  const auto with = [&](json plan) { return refused({{"x_bays", 8}, {"y_bays", 6}, {"first_floor", plan}}); };
  EXPECT_NE(with({{"rectangles", json::array({{{"x", {0, 2}}, {"y", {0, 2}}}, {{"x", {3, 5}}, {"y", {0, 2}}}})}}).find("one piece"),
            std::string::npos);
  EXPECT_NE(with({{"rectangles", json::array({{{"x", {0, 3}}, {"y", {0, 1}}}, {{"x", {0, 1}}, {"y", {0, 3}}},
                                              {{"x", {2, 3}}, {"y", {0, 3}}}, {{"x", {0, 3}}, {"y", {2, 3}}}})}})
                .find("hole"),
            std::string::npos);
  EXPECT_NE(with({{"outline", json::array({{0, 0}, {4, 0}, {4, 4}, {2, 2}})}}).find("grid line"), std::string::npos);
  EXPECT_NE(with({{"outline", json::array({{0, 0}, {9, 0}, {9, 6}, {0, 6}})}}).find("outside the grid"), std::string::npos);
  EXPECT_NE(with({{"outline", json::array({{0, 0}, {4, 0}, {4, 2}, {0, 2}, {0, 4}, {4, 4}, {4, 6}, {0, 6}})}}).find("crosses"),
            std::string::npos);
}

// What reads the plan reads the L: with a wall calculation from the result's first_floor (its plan and side areas),
// the 四分割法 takes the L's side parts; the N value's 出隅 come from the frame's outline (no walls drawn): the notch's
// two 出隅 are corners, the 入隅 is not; the 柱頭柱脚金物算定表 and the framing plans are made.
TEST_F(LShape, WallQuantityNValuesAndDrawingsReadTheL) {
  const json r = frame(lInputs({{"second_floor", {{"x", {0, 4}}, {"y", {0, 6}}}},
                                {"braces", json::array({{{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}},
                                                        {{"storey", 1}, {"from", {0, 6}}, {"to", {1, 6}}},
                                                        {{"storey", 1}, {"from", {7, 3}}, {"to", {8, 3}}},
                                                        {{"storey", 1}, {"from", {4, 3}}, {"to", {5, 3}}},
                                                        {{"storey", 1}, {"from", {0, 0}}, {"to", {0, 1}}},
                                                        {{"storey", 1}, {"from", {8, 0}}, {"to", {8, 1}}},
                                                        {{"storey", 1}, {"from", {4, 5}}, {"to", {4, 6}}}})}}));
  ASSERT_TRUE(r.contains("first_floor"));
  const json plan = r["first_floor"];
  const auto wall = [](std::string id, std::string dir, double x0, double y0, double x1, double y1) {
    return json{{"id", id}, {"floor", "1"}, {"direction", dir}, {"spec", "brace_45x90"}, {"start", {x0, y0}},
                {"end", {x1, y1}}, {"height_mm", 2700}, {"verified", true}};
  };
  const json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50},
                {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", plan["area_m2"]}, {"weight_kn", 60}, {"wind_x_m2", 10},
                             {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", plan["plan"]},
                             {"side_areas_m2", plan["side_areas_m2"]}, {"lean_to_cm_m2", 11}},
                            {{"id", "2"}, {"name", "2階"}, {"area_m2", 19.87}, {"weight_kn", 30}, {"wind_x_m2", 10},
                             {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 5460}}}}}}},
                {"walls", {wall("a", "X", 0, 0, M, 0), wall("b", "X", 0, 6 * M, M, 6 * M), wall("c", "X", 7 * M, 3 * M, 8 * M, 3 * M),
                           wall("d", "X", 4 * M, 3 * M, 5 * M, 3 * M), wall("e", "Y", 0, 0, 0, M), wall("f", "Y", 8 * M, 0, 8 * M, M),
                           wall("g", "Y", 4 * M, 5 * M, 4 * M, 6 * M)}}};
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  const auto checked = construction::checkWallQuantity(m.document());
  ASSERT_TRUE(checked) << checked.error();
  const json report = json::parse(*checked);
  int read = 0;
  for (const auto& row : report["quarter_balance"]) {
    if (row["floor"] != "1") continue;
    ++read;
    const int side = row["direction"] == "X" ? 1 : 0;
    EXPECT_NEAR(row["strips"][1]["area_m2"].get<double>(), plan["side_areas_m2"][row["direction"].get<std::string>()][1].get<double>(), 1e-9);
    (void)side;
    EXPECT_NE(row["status"], "not_evaluated") << row.dump();
  }
  EXPECT_EQ(read, 2);
  // N values: the 出隅 of the L from the frame's outline.
  const auto made = construction::columnNValues(m.document());
  ASSERT_TRUE(made) << made.error();
  const json n = json::parse(*made);
  const auto corner = [&](double x, double y) {
    for (const auto& c : n["columns"])
      if (c["floor"] == "1階" && std::abs(c["at"][0].get<double>() - x) < 1 && std::abs(c["at"][1].get<double>() - y) < 1)
        return c["corner"];
    ADD_FAILURE() << x << "," << y << " " << n.dump();
    return json();
  };
  EXPECT_EQ(corner(8 * M, 3 * M), json(true));   // the notch's 出隅 on the box's side
  EXPECT_EQ(corner(4 * M, 6 * M), json(true));   // the other one
  EXPECT_EQ(corner(4 * M, 3 * M), json(false));  // the 入隅
  EXPECT_EQ(corner(0, 0), json(true));
  // The 柱頭柱脚金物算定表 has the 入隅's row; the framing plans are drawn.
  const draw::Table table = doc::scheduleTable(m.document(), 15);
  bool row = false;
  for (const auto& t : table.rows) row = row || (t[0] == "1階" && t[2] == "3640, 2730");
  EXPECT_TRUE(row);
  for (const auto* preset : {"foundation", "first_floor", "second_floor", "roof"}) {
    const auto spec = draw::framingView(m.document(), preset);
    ASSERT_TRUE(spec) << preset;
    const auto view = draw::makeView(m.document(), *spec);
    ASSERT_TRUE(view) << preset;
    EXPECT_FALSE(view->items.empty()) << preset;
  }
  // check_frame reads it (missing information stays not evaluated, never a pass).
  const auto checkedFrame = construction::checkFrame(m.document());
  ASSERT_TRUE(checkedFrame) << checkedFrame.error();
}

// The drawing set has a 軸組図 on the notch's two sides (X5, Y4: interior grid lines that are the L's outer walls), as
// on the box's; a rectangle of the same grid has none there.
TEST_F(LShape, TheNotchSidesHaveTheirFrameElevations) {
  frame(lInputs({{"storeys", 1}}));
  const auto set = doc::drawingSet(m.document(), {});
  ASSERT_TRUE(set) << set.error();
  const auto has = [&](const doc::DrawingSet& s, const std::string& name) {
    return std::find(s.names.begin(), s.names.end(), name) != s.names.end();
  };
  EXPECT_TRUE(has(*set, "X5通り軸組図"));
  EXPECT_TRUE(has(*set, "Y4通り軸組図"));
  EXPECT_TRUE(has(*set, "X1通り軸組図"));
  Modeler other;
  ASSERT_TRUE(other.generateFrame(json{{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}}}}.dump()));
  const auto box = doc::drawingSet(other.document(), {});
  ASSERT_TRUE(box) << box.error();
  EXPECT_FALSE(has(*box, "X5通り軸組図"));
}
