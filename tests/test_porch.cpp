// Lane porch (docs/lanes/porch.md, docs/428 §4 の 6・8): a porch (ポーチ) and steps on the ground (外の段) in front of a
// door, as one object; how they count (神奈川県建築基準法取扱基準 p11-12 図1-10, p48-49 図2-7・2-8・2-9 read 2026-12-06;
// 住指発第115号 1(2); 法2条1号): the floor area, the building area (the 8 drawings of 図2-9 through make_porch), the rows
// of the permit stages, the drawings' words; one undo step.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Porch.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double kHouse = 6 * M * 4 * M;  // mm2, within the walls' centre lines

double cellsArea(const std::vector<PlanRect>& cells) {
  double a = 0;
  for (const auto& c : cells) a += (c.x1 - c.x0) * (c.y1 - c.y0);
  return a;
}

struct Porches : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string south;
  // From the wall's outer face to its line (the 柱芯, y = 0, that kHouse is counted by): 16 + 18 + 9 + 105 / 2. Not the middle
  // of its whole thickness (80.25): that left a strip 15.25 wide between the house and the porch out (lane sheeteyes2).
  static constexpr double kBehind = 95.5;
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // GL 0, 1FL 600; the outer walls of 6 x 4 bays (drawn clockwise: west, north, east, south), a door 800 x 2000 in the
  // middle of the south wall.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
    const json w = ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                                      {"type", "exterior_siding"}, {"height", 2700}, {"base", 600}});
    south = w.at("ids")[3];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3 * M, 0, 1600}}, {"width", 800},
                          {"height", 2000}, {"sill", 0}});
  }
  double building() { return ok("area_table").at("building_area").get<double>() * 1e6; }
  double floor() { return ok("area_table").at("total_legal_floor").get<double>() * 1e6; }
  json porch(const std::string& id) {
    const json all = ok("porches");  // kept: a range-for over a temporary's member would dangle
    for (const auto& p : all.at("porches"))
      if (p.at("id") == id) return p;
    return json();
  }
  json rows(int stage) {
    const json r = ok("permit_checks", {{"stage", stage}});
    return r.at("rows");
  }
  json row(int stage, const std::string& item) {
    const json all = rows(stage);
    for (const auto& r : all)
      if (r.at("item") == item) return r;
    return json();
  }
};
}  // namespace

// The rule of 図2-8・2-9 on its own (the wall's centre line y = 0, 1 m = 1000).
TEST(PorchRule, KanagawaFigures2_8And2_9) {
  // 図2-8: no posts: 1 m back from the three ends.
  EXPECT_NEAR(cellsArea(eavesCountedCells({-1500, 0, 1500, 2000}, {})), 1000.0 * 1000.0, 1e-6);
  // A canopy under 1 m: nothing.
  EXPECT_NEAR(cellsArea(eavesCountedCells({-1500, 0, 1500, 900}, {})), 0.0, 1e-6);
  // 図2-9 1st row: two posts, the right overhang past them under 1 m, the left and front 1 m or more: what the posts' lines
  // enclose, and the lines 1 m back from the ends (not round the right post's corner).
  const PlanRect wide{-2000, 0, 1600, 2500};
  const double row1 = 2000.0 * 1200 + 1600.0 * 1500 - 1400.0 * 1200;
  EXPECT_NEAR(cellsArea(eavesCountedCells(wide, {{-800, 1200}, {1200, 1200}})), row1, 1e-6);
  // 2nd row: the front under 1 m past the posts: up to their line; the left strip only to 1 m back from the front.
  EXPECT_NEAR(cellsArea(eavesCountedCells({-2000, 0, 1600, 1800}, {{-800, 1200}, {1200, 1200}})), 2000.0 * 1200 + 200.0 * 800, 1e-6);
  // 3rd row: one post at the right front corner (under 1 m from the right end): its line is the side, the front 1 m back.
  EXPECT_NEAR(cellsArea(eavesCountedCells(wide, {{1200, 2200}})), 2200.0 * 1500, 1e-6);
  // 4th row: one post at the left, 1 m or more from the left end: as with no post.
  EXPECT_NEAR(cellsArea(eavesCountedCells(wide, {{-800, 2200}})), 1600.0 * 1500, 1e-6);
  // A side against the building is not an end.
  EXPECT_NEAR(cellsArea(eavesCountedCells({-1500, 0, 1500, 2000}, {}, false, true)), 2000.0 * 1000, 1e-6);
}

// The 8 drawings of 図2-9 made with make_porch (posts, and wing walls in their place), each read in the area table.
TEST_F(Porches, BuildingAreaFollowsTheEightDrawingsOfFigure2_9) {
  house();
  const double base = building();
  EXPECT_NEAR(base, kHouse, 1.0);
  // Canopy x within -1800 .. 1800 (the door 800 wide, 1400 more each side).
  const auto make = [&](double canopyDepth, const json& posts, double porchDepth) {
    const json made = ok("make_porch", {{"host", south}, {"opening", 1}, {"width", 3000}, {"depth", porchDepth}, {"posts", posts},
                                        {"canopy", {{"depth", canopyDepth}, {"extra", 1400}}}});
    return made;
  };
  for (const bool walls : {false, true}) {
    const auto list = [&](std::vector<std::array<double, 2>> at) {
      json out = json::array();
      for (const auto& p : at) out.push_back(walls ? json::array({p[0], p[1], true}) : json::array({p[0], p[1]}));
      return out;
    };
    // 1st row: posts at along -700 (left overhang 1100) and 1400 (right overhang 400), 1100 out; canopy 2300 out.
    {
      const json made = make(2300, list({{-700, 1100}, {1400, 1100}}), 1200);
      const double b = porch(made.at("id")).at("behind").get<double>();
      ASSERT_NEAR(b, kBehind, 0.02);
      const double expected = 2100.0 * (b + 1100) + 1600.0 * (b + 1300) - 1500.0 * (b + 1100);
      EXPECT_NEAR(building() - base, expected, 2.0) << "1st row " << (walls ? "wing walls" : "posts") << " " << made.dump().substr(0, 600);
      ok("undo");
      EXPECT_NEAR(building(), base, 1.0);
    }
    // 2nd row: the canopy 1500 out (400 past the posts' line).
    {
      const json made = make(1500, list({{-700, 1100}, {1400, 1100}}), 1200);
      const double b = porch(made.at("id")).at("behind").get<double>();
      ASSERT_NEAR(b, kBehind, 0.02);
      EXPECT_NEAR(building() - base, 2100.0 * (b + 1100) + 100.0 * (b + 500), 2.0) << "2nd row " << walls;
      ok("undo");
    }
    // 3rd row: one at the right front (400 from the right end, 300 from the front).
    {
      const json made = make(2300, list({{1400, 2000}}), 2100);
      const double b = porch(made.at("id")).at("behind").get<double>();
      ASSERT_NEAR(b, kBehind, 0.02);
      EXPECT_NEAR(building() - base, 2200.0 * (b + 1300), 2.0) << "3rd row " << walls;
      ok("undo");
    }
    // 4th row: one at the left, 1100 from the left end.
    {
      const json made = make(2300, list({{-700, 2000}}), 2100);
      const double b = porch(made.at("id")).at("behind").get<double>();
      ASSERT_NEAR(b, kBehind, 0.02);
      EXPECT_NEAR(building() - base, 1600.0 * (b + 1300), 2.0) << "4th row " << walls;
      ok("undo");
    }
  }
  // 図2-8 through make_porch (no posts) and a canopy alone: 1 m back from every end, not the front alone.
  {
    const json made = make(1600, "none", 910);
    const double b = porch(made.at("id")).at("behind").get<double>();
      ASSERT_NEAR(b, kBehind, 0.02);
    // canopy -1800..1800 wide: x within -800..800, y up to b + 600
    EXPECT_NEAR(building() - base, 1600.0 * (b + 600), 2.0);
    EXPECT_NE(row(6, porch(made.at("id")).at("name").get<std::string>() + " の建築面積").at("details").get<std::string>().find("図2-8"), std::string::npos);
    ok("undo");
    ok("make_canopy", {{"host", south}, {"opening", 1}, {"depth", 1600}, {"extra", 1400}});
    EXPECT_NEAR(building() - base, 1600.0 * (b + 600), 2.0);
  }
}

// The floor area: none by default, all when enclosed, a recessed porch's part deeper than wide (図1-10); steps on the
// ground and a porch with no roof are not counted at all; the rows say so with their sources.
TEST_F(Porches, FloorAreaAndTheRowsOfTheStages) {
  house();
  const double floor0 = floor(), building0 = building();
  // Stage 1 with none: a row saying how to add one, not a matter to look at.
  const json none = row(1, "ポーチ・外の段");
  ASSERT_TRUE(none.is_object());
  EXPECT_EQ(none.at("state"), "入力なし");
  EXPECT_FALSE(none.at("attention").get<bool>());

  // The defaults: under no canopy, open to the sky: GL+420 (the door's foot 600 - 180), 2 steps of 140, nothing counted.
  const json made = ok("make_porch", {{"host", south}, {"opening", 1}});
  const json p = porch(made.at("id"));
  EXPECT_EQ(p.at("type"), "canopy");
  EXPECT_NEAR(p.at("gl_offset").get<double>(), 420, 1e-6);
  EXPECT_NEAR(p.at("fl_offset").get<double>(), -180, 1e-6);
  EXPECT_EQ(p.at("steps"), 2);
  EXPECT_NEAR(p.at("rise").get<double>(), 140, 1e-6);
  EXPECT_NEAR(p.at("width").get<double>(), 1400, 1e-6);
  EXPECT_NEAR(p.at("depth").get<double>(), 910, 1e-6);
  EXPECT_NEAR(floor(), floor0, 1.0);
  EXPECT_NEAR(building(), building0, 1.0);
  const std::string name = p.at("name");
  EXPECT_NE(p.at("floor_area").at("text").get<std::string>().find("法2条1号"), std::string::npos);
  EXPECT_EQ(row(1, name).at("state"), "入力済み");
  EXPECT_NE(row(1, name).at("details").get<std::string>().find("GL+420"), std::string::npos);
  EXPECT_EQ(row(3, name + " の床面積").at("state"), "数えない");
  EXPECT_EQ(row(6, name + " の建築面積").at("state"), "数えない");
  EXPECT_TRUE(row(10, name + "（立面）").is_object());

  // Under a canopy (made in the same step): not counted as floor (住指発第115号 1(2)).
  ok("undo");
  const json under = ok("make_porch", {{"host", south}, {"opening", 1}, {"canopy", {{"depth", 1000}}}});
  EXPECT_EQ(row(3, porch(under.at("id")).at("name").get<std::string>() + " の床面積").at("state"), "入れない");
  EXPECT_NE(porch(under.at("id")).at("floor_area").at("text").get<std::string>().find("住指発第115号 1(2)"), std::string::npos);
  EXPECT_NEAR(floor(), floor0, 1.0);
  // Enclosed: all of it, from the wall's centre line (神奈川 p12 (2)).
  const json closed = ok("change_porch", {{"id", under.at("id")}, {"enclosed", true}});
  const json pc = porch(closed.at("id"));
  EXPECT_EQ(pc.at("name"), porch(closed.at("id")).at("name"));
  const double b = pc.at("behind").get<double>();
      ASSERT_NEAR(b, kBehind, 0.02);
  EXPECT_NEAR(floor() - floor0, 1400.0 * (b + 910), 2.0);
  EXPECT_EQ(row(3, pc.at("name").get<std::string>() + " の床面積").at("state"), "入れる");
  ok("undo");  // the change
  ok("undo");  // the porch and its canopy, in one step
  EXPECT_TRUE(ok("porches").at("porches").empty());
  int canopies = 0;
  for (const auto& o : m.document().objects()) canopies += o.attributes.count("kind") && o.attributes.at("kind") == "canopy";
  EXPECT_EQ(canopies, 0);

  // Recessed (寄り付き型) 1000 wide, 1500 deep from the wall's centre line: c x b = 500 x 1000 counted as floor, all of
  // a x b in the building area (図1-10, 図2-7).
  const json rec = ok("make_porch", {{"host", south}, {"opening", 1}, {"type", "recessed"}, {"width", 1000}, {"depth", 1300},
                                     {"recess", {{"width", 1000}, {"depth", 1500}}}});
  EXPECT_NEAR(floor() - floor0, 500.0 * 1000, 1.0);
  EXPECT_NEAR(building() - building0, 1500.0 * 1000, 2.0);
  const std::string rname = porch(rec.at("id")).at("name");
  EXPECT_EQ(row(3, rname + " の床面積").at("state"), "一部入れる");
  EXPECT_NE(row(3, rname + " の床面積").at("details").get<std::string>().find("図1-10"), std::string::npos);
  EXPECT_NE(row(3, rname + " の床面積").at("details").get<std::string>().find("見る事"), std::string::npos);
  // As wide as deep: none.
  ok("change_porch", {{"id", rec.at("id")}, {"recess", {{"width", 1500}, {"depth", 1500}}}});
  EXPECT_NEAR(floor(), floor0, 1.0);
  ok("undo");
  ok("undo");

  // Steps on the ground (a 勝手口's): one rise under the door's foot, not counted; the row's words as decided.
  const json g = ok("make_porch", {{"host", south}, {"opening", "1"}, {"type", "ground"}});
  const json pg = porch(g.at("id"));
  const std::string gname = pg.at("name");
  EXPECT_EQ(gname.rfind("外の段", 0), 0u) << gname;
  EXPECT_NEAR(pg.at("gl_offset").get<double>(), 450, 1e-6);
  EXPECT_EQ(pg.at("steps"), 2);
  EXPECT_NEAR(floor(), floor0, 1.0);
  EXPECT_NEAR(building(), building0, 1.0);
  const std::string text = row(3, gname + " の床面積").at("details");
  EXPECT_NE(text.find("屋根・柱・壁の無い地面の上の物は建築物の部分として数えない（法2条1号の読み。資料に個別の項目なし）"), std::string::npos);
  // Steps on the ground take no posts.
  EXPECT_FALSE(run("make_porch", {{"host", south}, {"opening", 1}, {"type", "ground"}, {"posts", "front_corners"}}).value("ok", true));
  // Posts need a canopy.
  EXPECT_FALSE(run("make_porch", {{"host", south}, {"opening", 1}, {"posts", "front_corners"}}).value("ok", true));
  // Refused: nothing changed.
  EXPECT_EQ(ok("porches").at("porches").size(), 1u);
}

// The drawings: the plan of the storey says what it is and the steps' way up.
TEST_F(Porches, PlanSaysWhatItIsAndTheWayUp) {
  house();
  ok("make_porch", {{"host", south}, {"opening", 1}, {"canopy", {{"depth", 1000}}}});
  const auto view = draw::makeView(m.document(), draw::planView(1600));
  ASSERT_TRUE(view) << view.error();
  bool words = false, up = false;
  for (const auto& mark : view->bracingMarks) {
    words |= mark.text.find("ポーチ（タイル）GL+420（FL-180）") != std::string::npos;
    up |= mark.text == "上";
  }
  EXPECT_TRUE(words);
  EXPECT_TRUE(up);
  // The plan of a storey above does not (a cut over the next floor).
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
  const auto upper = draw::makeView(m.document(), draw::planView(4500));
  if (upper)
    for (const auto& mark : upper->bracingMarks) EXPECT_EQ(mark.text.find("ポーチ"), std::string::npos);
}

// Moved by hand / its door gone: told, not hidden.
TEST_F(Porches, ProblemsAreTold) {
  house();
  const json made = ok("make_porch", {{"host", south}, {"opening", 1}});
  ok("move", {{"ids", {made.at("id")}}, {"vector", {100, 0, 0}}});
  const json p = porch(made.at("id"));
  ASSERT_FALSE(p.at("problems").empty());
  EXPECT_EQ(row(1, p.at("name")).at("state"), "要確認");
  // change_porch makes it again in front of the door.
  const json again = ok("change_porch", {{"id", made.at("id")}});
  EXPECT_TRUE(porch(again.at("id")).at("problems").empty());
}
