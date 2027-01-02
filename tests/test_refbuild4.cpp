// Lane refbuild4 (docs/lanes/refbuild4.md): the 面材 of two bearing walls meeting in an inside corner (入隅): each stops
// there on a 受け材 set against the column. Every size here is the test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct Box {
  double x0, y0, z0, x1, y1, z1;
};

struct RefBuild4 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string frame;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  static std::string of(const Object& o, const char* key) {
    const auto it = o.attributes.find(key);
    return it == o.attributes.end() ? std::string() : it->second;
  }
  void house(json inputs) {
    const json shown = ok("generate_frame", {{"inputs", inputs}, {"preview", true}});
    const json made = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", shown.at("revision")}});
    frame = made.at("frame");
    ok("set_wall_calculation",
       {{"inputs", {{"height_m", 5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"}, {"frame", frame},
                    {"floors", json::array({{{"id", "1"}, {"name", "1階"}, {"area_m2", 30}, {"weight_kn", 40}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                                             {"walls_complete", true}, {"plan", {{"x", {0, 8 * M}}, {"y", {0, 6 * M}}}}}})},
                    {"walls", json::array()}}}});
  }
  json add(json from, json to, const char* side, const char* kind = "plywood_n50_150") {
    json args = {{"from", from}, {"to", to}, {"storey", 1}, {"kind", kind}, {"verified", true}, {"panel", {{"side", side}}}};
    const json preview = ok("add_bearing_wall", args);
    if (preview.value("status", std::string()) != "ok") return preview;
    args["preview"] = false;
    args["expected_revision"] = preview.at("revision");
    return ok("add_bearing_wall", args);
  }
  std::vector<std::pair<const Object*, Box>> parts(const std::string& wall, const std::string& kind) {
    std::vector<std::pair<const Object*, Box>> out;
    for (const Object& o : m.document().objects()) {
      if (of(o, "kind") != kind || of(o, "bearing_wall") != wall || of(o, "display_only") == "true") continue;
      Box b{};
      auto box = m.document().worldBounds(o);
      box.SetGap(0);
      box.Get(b.x0, b.y0, b.z0, b.x1, b.y1, b.z1);
      out.push_back({&o, b});
    }
    return out;
  }
  std::vector<Box> receivers(const std::string& wall) {
    std::vector<Box> out;
    for (const auto& [o, b] : parts(wall, "stud"))
      if (of(*o, "panel_support") == "corner") {
        out.push_back(b);
        EXPECT_EQ(of(*o, "receiver_nail"), "N75");
      }
    return out;
  }
  json quantityWall(const std::string& id) {
    const json all = ok("check_wall_quantity");
    for (const auto& w : all.at("walls"))
      if (w.at("id") == id) return w;
    return json::object();
  }
  void panelsHold() {
    int rows = 0;
    const json checked = ok("check_frame", {{"rules", {"PNL-01", "PNL-02", "COM-01"}}});
    for (const auto& row : checked.at("results")) {
      const std::string rule = row.at("rule");
      if (rule == "PNL-01") {
        ++rows;
        EXPECT_EQ(row.at("status"), "pass") << row.dump().substr(0, 800);
      }
      if (rule == "PNL-02" || rule == "COM-01") EXPECT_NE(row.at("status"), "fail") << row.dump().substr(0, 800);
    }
    EXPECT_GT(rows, 0);
  }
  static void apart(const std::vector<std::pair<const Object*, Box>>& a, const std::vector<std::pair<const Object*, Box>>& b) {
    for (const auto& [o, p] : a)
      for (const auto& [q, r] : b)
        EXPECT_FALSE(p.x0 < r.x1 - .01 && r.x0 < p.x1 - .01 && p.y0 < r.y1 - .01 && r.y0 < p.y1 - .01 && p.z0 < r.z1 - .01 && r.z0 < p.z1 - .01)
            << o->name << " / " << q->name;
  }
};

const json kL = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 1}, {"module", M}};
}  // namespace

// The corner of a rectangle, both sheets on the room's side: a 受け材 against the column in each wall, the first wall's
// sheet into the corner and the second's to its face, 2 mm between; taken back in one undo step.
TEST_F(RefBuild4, TwoWallsInACorner) {
  house(kL);
  const std::string a = add({0, 0}, {2 * M, 0}, "inside").at("id");
  const double before = parts(a, "wall_panel").front().second.x0;
  EXPECT_NEAR(before, 0, 1);
  const json r = add({0, 0}, {0, 2 * M}, "inside");
  ASSERT_EQ(r.value("status", std::string()), "ok") << r.at("refused").dump();
  const std::string b = r.at("id");
  const auto ra = receivers(a), rb = receivers(b);
  ASSERT_EQ(ra.size(), 1u);
  ASSERT_EQ(rb.size(), 1u);
  EXPECT_NEAR(ra[0].y1 - ra[0].y0, 105, 0.5);  // as deep as the column
  const double half = 67.5;  // lane outerdefault1: the sheets lie on the 120 土台's inner face, its outer one at the columns'
  EXPECT_NEAR(ra[0].x0, half, 0.5);
  EXPECT_NEAR(ra[0].x1, half + 45, 0.5);
  EXPECT_NEAR(rb[0].y0, half, 0.5);
  double x0 = 1e9, y0 = 1e9, t = 0;
  for (const auto& [o, p] : parts(a, "wall_panel")) x0 = std::min(x0, p.x0), t = p.y1 - p.y0;
  for (const auto& [o, p] : parts(b, "wall_panel")) y0 = std::min(y0, p.y0);
  EXPECT_NEAR(x0, half + 2, 0.5);
  EXPECT_NEAR(y0, half + t + 2, 0.5);
  EXPECT_GE(half + 45 - y0, 22.5);  // the sheet's hold on it
  apart(parts(a, "wall_panel"), parts(b, "wall_panel"));
  panelsHold();
  for (const auto& id : {a, b}) EXPECT_TRUE(has(quantityWall(id).at("reasons").dump(), "未評価")) << id;
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(receivers(a).empty());
  EXPECT_NEAR(parts(a, "wall_panel").front().second.x0, before, 0.5);
}

// The outside of an L: its 入隅 is the same corner; the far end of a wall as well as its near one.
TEST_F(RefBuild4, TheOutsideOfAnL) {
  json l = kL;
  l["first_floor"] = {{"outline", json::array({{0, 0}, {8, 0}, {8, 3}, {4, 3}, {4, 6}, {0, 6}})}};
  house(l);
  // the notch's two sides, x 4..8 on y = 3 and y 3..6 on x = 4
  const json one = add({4 * M, 3 * M}, {6 * M, 3 * M}, "outside");
  ASSERT_EQ(one.value("status", std::string()), "ok") << one.at("refused").dump();
  const json two = add({4 * M, 5 * M}, {4 * M, 3 * M}, "outside");
  ASSERT_EQ(two.value("status", std::string()), "ok") << two.at("refused").dump();
  EXPECT_EQ(receivers(one.at("id")).size(), 1u);
  EXPECT_EQ(receivers(two.at("id")).size(), 1u);
  EXPECT_EQ(two.at("panel_corners").size(), 2u);
  EXPECT_EQ(two.at("panel_corners")[0].at("status"), "not_evaluated");
  const std::string told = construction::panelCornerNote(m.document());  // on the 平面詳細図 and the 耐力壁仕様一覧, once
  EXPECT_TRUE(has(told, "X5Y4") && has(told, "N75 @300") && has(told, "未評価")) << told;
  EXPECT_EQ(told.find("X5Y4"), told.rfind("X5Y4")) << told;
  apart(parts(one.at("id"), "wall_panel"), parts(two.at("id"), "wall_panel"));
  panelsHold();
}

// A wall ending against one whose sheets run on past the column (a T): that one stays as it was, counted; the 受け材 is set
// over its sheets.
TEST_F(RefBuild4, AWallEndingAgainstOneRunningOn) {
  house(kL);
  const std::string through = add({0, 0}, {4 * M, 0}, "inside").at("id");
  const json r = add({2 * M, 0}, {2 * M, 2 * M}, "positive");
  ASSERT_EQ(r.value("status", std::string()), "ok") << r.at("refused").dump();
  EXPECT_TRUE(receivers(through).empty());
  const auto mine = receivers(r.at("id"));
  ASSERT_EQ(mine.size(), 1u);
  double face = 0;
  for (const auto& [o, p] : parts(through, "wall_panel")) face = std::max(face, p.y1);
  EXPECT_NEAR(mine[0].y0, face, 0.5);
  EXPECT_TRUE(quantityWall(through).at("reasons").empty()) << quantityWall(through).at("reasons").dump();
  EXPECT_FALSE(quantityWall(r.at("id")).at("reasons").empty());
  apart(parts(through, "wall_panel"), parts(r.at("id"), "wall_panel"));
  panelsHold();
}

// The outer face at a building's corner, on the sides whose 土台 stops at the one across it: that one holds the sheet's foot
// (it was refused as PNL-02, a few mm short of the column).
TEST_F(RefBuild4, TheOuterFaceAtACornerOfTheBuilding) {
  house(kL);
  for (const json& to : {json::array({0, 2 * M}), json::array({2 * M, 0})}) {
    const json r = add({0, 0}, to, "outside");
    ASSERT_EQ(r.value("status", std::string()), "ok") << r.at("refused").dump();
    EXPECT_FALSE(r.contains("panel_corners"));
    EXPECT_TRUE(quantityWall(r.at("id")).at("reasons").empty()) << quantityWall(r.at("id")).at("reasons").dump();
  }
  panelsHold();
}
