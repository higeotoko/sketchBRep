// Lane through-columns: which columns of a generated 2-storey frame are through columns (通し柱), chosen by the
// frame input through_columns:
// - "perimeter" (the default, as before): every column on the second floor's outline (docs/52 §5 手順2);
// - "corners": only the four corners of the second floor;
// - a list of grid points [[i, j], ...]: the designer's choice.
// A column on the second floor that is not a through column is a pair of 管柱 (column/i/j/1 and column/i/j/2) and
// the 胴差 goes on over it (lane rim-eave-runs: a rim run is cut only at through columns).
// 建築基準法施行令 第43条第5項 (e-Gov, read 2026-12-01): a corner column (隅柱) of a building of two or more
// storeys, or a column like it, is a through column, unless its joint is reinforced to the same strength. Leaving a
// corner out warns (the reinforcement is not evaluated); it does not stop the modelling. docs/lanes/through-columns.md.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/ConstructionCheck.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct ThroughColumns : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(json args) {
    args["expected_revision"] = m.history().revision();
    return json::parse(api.execute(json{{"command", "generate_frame"}, {"args", args}}.dump()));
  }
  json frame(json inputs = json::object()) {
    const auto r = run({{"inputs", inputs}, {"preview", false}});
    EXPECT_TRUE(r.value("ok", false)) << r.dump();
    return r.value("result", json::object());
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
  std::set<std::string> members(const std::string& role, const std::string& prefix = "") const {
    std::set<std::string> out;
    for (const auto& [key, o] : byKey()) {
      const auto k = o->attributes.find("kind");
      if (k != o->attributes.end() && k->second == role && key.rfind(prefix, 0) == 0) out.insert(key);
    }
    return out;
  }
  static bool warns(const json& result, const std::string& text) {
    for (const auto& w : result.value("warnings", json::array()))
      if (w.is_string() && w.get<std::string>().find(text) != std::string::npos) return true;
    return false;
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
};
}  // namespace

// Lane posts (D-15): the default is key, the second floor's corners and the first storey's corners on its outline
// (a rectangle: the four corners); the other outline columns are 管柱 pairs and the 胴差 runs from corner to corner.
// perimeter keeps every outline column a through column, as the default was before.
TEST_F(ThroughColumns, KeyIsTheDefault) {
  const auto r = frame({{"x_bays", 4}, {"y_bays", 4}});
  EXPECT_EQ(members("through_column").size(), 4u);
  EXPECT_EQ(kind("column/2/0/1"), "column");
  EXPECT_EQ(kind("column/2/0/2"), "column");
  EXPECT_EQ(members("rim_beam", "floor2/rim/").size(), 4u);
  EXPECT_FALSE(warns(r, "2階の隅柱"));  // the corners are through columns
  EXPECT_TRUE(warns(r, "隅柱に準ずる柱"));  // the rest is told not evaluated
}
TEST_F(ThroughColumns, PerimeterAsTheDefaultWasBefore) {
  const auto p = frame({{"x_bays", 4}, {"y_bays", 4}, {"through_columns", "perimeter"}});
  EXPECT_EQ(members("through_column").size(), 16u);
  EXPECT_EQ(kind("column/2/0/1"), "through_column");
  EXPECT_EQ(kind("column/2/0/2"), "");
  EXPECT_EQ(members("rim_beam", "floor2/rim/").size(), 16u);
  EXPECT_FALSE(warns(p, "令第43条第5項"));
}

// "corners": the second floor's four corners are through columns; the other columns on its outline are 管柱 (one
// per storey) and the 胴差 goes over them from corner to corner, joined past a column where it is longer than the
// stock (lane rim-eave-runs).
TEST_F(ThroughColumns, CornersKeepsOnlyTheCornersAndTheRimRunsOverTheColumns) {
  const auto r = frame({{"x_bays", 4}, {"y_bays", 4}, {"through_columns", "corners"}});
  EXPECT_EQ(members("through_column"),
            (std::set<std::string>{"column/0/0/1", "column/4/0/1", "column/0/4/1", "column/4/4/1"}));
  for (const auto* key : {"column/2/0", "column/0/1", "column/4/3", "column/3/4"}) {
    EXPECT_EQ(kind(std::string(key) + "/1"), "column") << key;
    EXPECT_EQ(kind(std::string(key) + "/2"), "column") << key;
  }
  EXPECT_EQ(members("rim_beam", "floor2/rim/"),
            (std::set<std::string>{"floor2/rim/0,0-4,0", "floor2/rim/0,4-4,4", "floor2/rim/0,0-0,4",
                                   "floor2/rim/4,0-4,4"}));
  // Every corner is a through column: no warning from 令43条5項 about a corner.
  EXPECT_FALSE(warns(r, "通し柱ではありません"));
  EXPECT_EQ(collisions(), 0);
}

// A designer's list: the listed points are the through columns. Leaving out a corner of the second floor warns
// (令第43条第5項; the reinforced joint of its proviso is not evaluated) and still makes the frame.
TEST_F(ThroughColumns, AListLeavingOutACornerWarnsAndStillMakesTheFrame) {
  const auto r = frame({{"x_bays", 4}, {"y_bays", 4}, {"through_columns", json::array({json::array({0, 0}),
                                                                                       json::array({4, 0}),
                                                                                       json::array({0, 4}),
                                                                                       json::array({2, 0})})}});
  EXPECT_EQ(members("through_column"),
            (std::set<std::string>{"column/0/0/1", "column/4/0/1", "column/0/4/1", "column/2/0/1"}));
  EXPECT_EQ(kind("column/4/4/1"), "column");
  EXPECT_EQ(kind("column/4/4/2"), "column");
  EXPECT_TRUE(warns(r, "令第43条第5項")) << r.dump();
  EXPECT_TRUE(warns(r, "X5Y5")) << r.dump();
  EXPECT_TRUE(warns(r, "未評価")) << r.dump();
  // The rim is cut at the listed through column X3Y1.
  EXPECT_TRUE(byKey().count("floor2/rim/0,0-2,0"));
  EXPECT_TRUE(byKey().count("floor2/rim/2,0-4,0"));
  EXPECT_TRUE(byKey().count("floor2/rim/0,4-4,4"));
  EXPECT_EQ(collisions(), 0);
}

// The second floor smaller than the first (下屋): its corners are the through columns; the columns of its outline
// standing inside the first floor are 管柱 too, and the first floor's own corners stay one-storey columns.
TEST_F(ThroughColumns, CornersOfASmallerSecondFloor) {
  frame({{"x_bays", 6}, {"y_bays", 4}, {"second_floor", {{"x", {0, 4}}, {"y", {0, 4}}}}, {"through_columns", "corners"}});
  EXPECT_EQ(members("through_column"),
            (std::set<std::string>{"column/0/0/1", "column/4/0/1", "column/0/4/1", "column/4/4/1"}));
  EXPECT_EQ(kind("column/4/2/1"), "column");
  EXPECT_EQ(kind("column/4/2/2"), "column");
  EXPECT_EQ(kind("column/6/0/1"), "column");
  EXPECT_EQ(kind("column/6/0/2"), "");
  EXPECT_TRUE(byKey().count("floor2/rim/4,0-4,4"));
  EXPECT_EQ(collisions(), 0);
}

// Wrong values are refused with a reason; one storey ignores the setting (no second floor).
TEST_F(ThroughColumns, BadValuesAreRefused) {
  EXPECT_FALSE(run({{"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"through_columns", "some"}}}, {"preview", false}})
                   .value("ok", true));
  EXPECT_FALSE(run({{"inputs", {{"x_bays", 4}, {"y_bays", 4}, {"through_columns", json::array({json::array({9, 0})})}}},
                    {"preview", false}})
                   .value("ok", true));
  frame({{"x_bays", 4}, {"y_bays", 4}, {"storeys", 1}, {"through_columns", "corners"}});
  EXPECT_TRUE(members("through_column").empty());
}

// Regeneration with a hand-edited 管柱 kept: the point follows the kept piece (stays 管柱), so the new frame does
// not put a through column on top of it.
TEST_F(ThroughColumns, AKeptColumnKeepsItsPointOnRegeneration) {
  const auto made = frame({{"x_bays", 4}, {"y_bays", 4}, {"through_columns", "corners"}});
  const auto all = byKey();
  ASSERT_TRUE(all.count("column/2/0/1"));
  ASSERT_TRUE(m.setAttribute({all.at("column/2/0/1")->id}, "note", "hand-edited"));
  const auto r = m.generateFrame(
      json{{"replace", made["frame"]}, {"on_modified", "preserve"}, {"inputs", {{"through_columns", "perimeter"}}}}
          .dump());
  ASSERT_TRUE(r) << r.error();
  EXPECT_EQ(kind("column/2/0/1"), "column");
  EXPECT_EQ(kind("column/2/0/2"), "column");
  EXPECT_TRUE(warns(json::parse(*r), "column/2/0/1")) << *r;
  EXPECT_EQ(kind("column/1/0/1"), "through_column");
  EXPECT_EQ(collisions(), 0);
}

// The standard frame (10 x 8 bays) with corners: 4 through columns and 32 pairs of 管柱; the 胴差 is one run a
// side (9,100 / 7,280 long), joined past a column (lane rim-eave-runs: 150 mm past a column's centre, roles.json
// joint_at past_support), 6 joints in all. The counts that change (docs/373, N-value, drawings) are these.
TEST_F(ThroughColumns, TheStandardFrameWithCorners) {
  const auto r = frame({{"through_columns", "corners"}});
  const auto counts = r.at("counts");
  EXPECT_EQ(counts.value("through_column", 0), 4);
  EXPECT_EQ(counts.value("column", 0), 64);
  EXPECT_EQ(counts.value("rim_beam", 0), 4);
  EXPECT_EQ(counts.value("column_connection", 0), 136);
  // lane floorfound (D-17): the second floor's 大梁 along Y every second line (4 of 9), the 小梁 across them from 大梁 to
  // 大梁 (5 a row): 208 before (a beam on every line, the cross beams a bay each). lane roofframe (D-6): + the 小屋ばり組's
  // 4 corner 火打梁, 2 each.
  // lane ownerans1: the second floor (joistless, a 剛床) has no 火打梁: 4 × 2 fewer.
  EXPECT_EQ(counts.value("beam_end_plate", 0), 152 - 8);
  int joints = 0;
  for (const auto& [key, o] : byKey())
    if (key.rfind("floor2/rim/", 0) == 0 && key.find("/joint/") != std::string::npos) {
      ++joints;
      const auto b = m.document().worldBounds(*o);
      const bool alongX = key.rfind("floor2/rim/0,0-10,0/", 0) == 0 || key.rfind("floor2/rim/0,8-10,8/", 0) == 0;
      const double c = alongX ? (b.CornerMin().X() + b.CornerMax().X()) / 2 : (b.CornerMin().Y() + b.CornerMax().Y()) / 2;
      const double past = std::fmod(c + 1e-6, 910.0);
      EXPECT_TRUE(std::abs(past - 150) < 1 || std::abs(past - 760) < 1) << key << " " << c;
    }
  EXPECT_EQ(joints, 6);
}
