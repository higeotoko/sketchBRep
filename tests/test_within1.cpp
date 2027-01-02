// Lane within1 (docs/lanes/within1.md): beams and columns that were told 「以内」 or a joint with a load or a pull left out. Every house is made up.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <gp.hxx>
#include <gp_Pnt.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Within1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth > 0 ? depth : width, s.role = role, s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json checked(const std::string& id) {
    const json all = json::parse(allBeamChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  void inputs() {
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"purlin", {{"n_m2", 100}, {"source", "計算テストの仮の値"}}}}}});
  }
  // Two side beams that go out 900 past their columns, a front beam at their tips, no column at the corners.
  std::vector<ObjectId> sides;
  ObjectId front;
  void overhang(double side, double wide) {
    for (const double x : {0.0, wide}) {
      for (const double y : {900.0, side}) member("column", {x, y, 540}, {x, y, 2760});
      sides.push_back(member("rim_beam", {x, 0, 3000}, {x, side, 3000}, 120, 240));
    }
    front = member("rim_beam", {0, 0, 3000}, {wide, 0, 3000}, 120, 240);
    member("rim_beam", {0, side, 3000}, {wide, side, 3000}, 120, 240);
    inputs();
  }
};
}  // namespace

// The front as long as the sides, longer, shorter: the sides hold it every time, and have half of its load at their tips.
TEST_F(Within1, TheTipsOfTheOverhangHoldTheFrontBeam) {
  for (const auto& [side, wide] : {std::pair{2000.0, 2000.0}, {1900.0, 2700.0}, {2700.0, 1900.0}}) {
    SCOPED_TRACE(wide);
    json all = json::array();
    for (const auto& o : m.document().objects()) all.push_back(o.id);
    if (!all.empty()) ok("delete", {{"ids", all}});
    sides.clear();
    overhang(side, wide);
    const json f = checked(front);
    ASSERT_TRUE(f.contains("spans") && f.at("spans").size() == 1) << f.dump();
    EXPECT_NEAR(f.at("spans")[0].at("to_mm").get<double>() - f.at("spans")[0].at("from_mm").get<double>(), wide, 1);
    EXPECT_EQ(f.at("status"), "within") << f.dump();
    for (const auto& id : sides) {
      const json s = checked(id);
      ASSERT_EQ(s.at("spans").size(), 1u) << s.dump();  // from one column to the other: no support at the tip
      EXPECT_NEAR(s.at("spans")[0].at("from_mm").get<double>(), 900, 1);
      // the root bends by the front's half at 900: no less than that alone
      const double load = f.at("worst_span").at("load_kn").get<double>() * 1000, z = 120.0 * 240 * 240 / 6;
      EXPECT_GE(s.at("worst_span").at("bending").at("stress").get<double>(), load / 2 * 900 / z - 0.02) << s.dump();
    }
  }
}

// Farther out than that, nothing holds the front: the beams that had their own support in it are not 「以内」.
TEST_F(Within1, ABeamThatIsNotHeldIsNoSupport) {
  for (const double x : {0.0, 4000.0}) {
    for (const double y : {1500.0, 3000.0}) member("column", {x, y, 540}, {x, y, 2760});
    sides.push_back(member("rim_beam", {x, 0, 3000}, {x, 3000, 3000}, 120, 240));
  }
  front = member("rim_beam", {0, 0, 3000}, {4000, 0, 3000}, 120, 240);
  inputs();
  ASSERT_EQ(checked(front).at("status"), "not_evaluated");
  for (const auto& id : sides) EXPECT_EQ(checked(id).at("status"), "not_evaluated") << checked(id).dump();
}

// A 片流れ on 登り梁 over columns 1,400 apart; those of the upper storey stand on the middle of beams 2,800 long. A 登り梁 over every column: the
// roof comes down evenly. Without the middle one its neighbours have twice as much, and the beams under them were told the same number, 「以内」.
TEST_F(Within1, ThePostUnderASlopedBeamHasMoreThanAnEvenShare) {
  constexpr double rise = 0.3, half = 90;
  const double up = half * std::sqrt(1 + rise * rise);
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {5600, 0}, {5600, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 6000 + 2 * up}, {"pitch", 3},
                                       {"eave", 400}, {"gable_eave", 0}, {"fall", {0, -1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  ObjectId under, middle;
  json upper = json::array();  // what holds the 登り梁 at their high end
  for (const auto& [y, top] : {std::pair{0.0, 6000.0}, {4000.0, 7200.0}}) {
    for (const double x : {0.0, 2800.0, 5600.0}) member("column", {x, y, 540}, {x, y, 3060});
    const auto beam = member("rim_beam", {0, y, 3300}, {5600, y, 3300}, 120, 240);
    if (y == 0) under = beam;
    for (const double x : {0.0, 1400.0, 2800.0, 4200.0, 5600.0}) {
      const auto post = member("column", {x, y, 3300}, {x, y, top - 240});
      if (y > 0) upper.push_back(post);
    }
    const auto plate = member("eave_beam", {0, y, top}, {5600, y, top}, 120, 240);
    if (y > 0) upper.push_back(plate);
  }
  for (const double x : {0.0, 1400.0, 2800.0, 4200.0, 5600.0}) {
    const auto one = member("sloped_beam", {x, -400, 6000 - 400 * rise + up}, {x, 4000, 7200 + up}, 120, 2 * half);  // (out to the end of the eaves)
    if (x == 2800) middle = one;
  }
  inputs();
  const json even = checked(under);
  ASSERT_EQ(even.at("status"), "within") << even.dump();
  ok("delete", {{"ids", json::array({middle})}});
  const json apart = checked(under);
  // By hand: the 登り梁 at 1,400 takes 2,100 of the roof in place of 1,400, half of the 4,000 to the other 桁 and the eaves by the lever: that much more on
  // the beam under its post, and nothing else.
  ASSERT_EQ(apart.at("status"), "within") << apart.at("missing").dump();
  const double roofing = (loadValueFor(m.document(), "roof:metal_standing_seam").value + 100) * std::sqrt(1 + rise * rise) / 1e6;
  const double more = roofing * 700 * (2000 + 400 * (1 + 200.0 / 4000)) / 1000;
  const auto first = [](const json& b) { return b.at("spans")[0].at("load_kn").get<double>(); };  // (the other span's has the post over the support too)
  EXPECT_NEAR(first(apart) - first(even), more, 0.03 * more) << apart.dump();  // (the roof is read in places 100 wide: 700 is between two of them)
  // Its high end on nothing that is read: how much comes down is not known, and the beam under the posts is not 「以内」.
  ok("delete", {{"ids", upper}});
  EXPECT_EQ(checked(under).at("status"), "not_evaluated") << checked(under).dump();
}

// A 耐力壁 that ends at no column: the columns on both sides of the end wait; one far from it does not.
TEST_F(Within1, TheColumnsAroundAWallsLooseEndWait) {
  const auto made = m.generateFrame(json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"braces", json::array()}}}}.dump());
  ASSERT_TRUE(made) << made.error();
  const auto at = [&](double end) {
    const auto floor = [](const std::string& id) {
      return json{{"id", id}, {"name", id + "階"}, {"area_m2", 6.62}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
    };
    const auto wall = [](const char* id, double a, double b) {
      return json{{"id", id}, {"floor", "1"}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {a, 0}}, {"end", {b, 0}}, {"height_mm", 2700}, {"verified", true}};
    };
    const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                               {"floors", {floor("1"), floor("2")}}, {"walls", {wall("w", 0, end), wall("far", 2730, 3640)}}}.dump());
    EXPECT_TRUE(set) << set.message();
    return json::parse(api.execute(json{{"command", "column_n_values"}, {"args", json::object()}}.dump())).at("result");
  };
  const auto state = [](const json& r, double x) {
    for (const auto& c : r.at("columns"))
      if (c.at("storey") == 1 && std::abs(c.at("at")[0].get<double>() - x) < 1 && std::abs(c.at("at")[1].get<double>()) < 1) return c.at("status").get<std::string>();
    return std::string("none");
  };
  const json whole = at(1820);
  for (const double x : {0.0, 1820.0, 2730.0, 3640.0}) EXPECT_EQ(state(whole, x), "evaluated") << x << whole.dump().substr(0, 1500);
  for (const double end : {1400.0, 1850.0}) {  // between two columns; 30 mm past one
    const json r = at(end);
    EXPECT_EQ(state(r, 1820), "not_evaluated") << end;
    if (end < 1500) EXPECT_EQ(state(r, 910), "not_evaluated");
    for (const double x : {0.0, 3640.0}) EXPECT_EQ(state(r, x), "evaluated") << end << " " << x;
    if (end < 1500) EXPECT_EQ(state(r, 2730), "evaluated");  // (30 mm past a column: that one and the next on its line both wait, lane structverify3)
  }
}

// Decided 2027-01-02: a wall of the second storey over the tips of an overhang. Its columns' pull is in no first-storey column's N: they wait, and the
// columns at the root with them; the table, the plan and the step's row say the same.
TEST_F(Within1, TheColumnsAtAnOverhangsTipWait) {
  constexpr double M = 910;
  const auto outer = [&](double deep, double base, double height) {
    ok("create_wall", {{"points", json::array({{0, 0}, {0, deep}, {4 * M, deep}, {4 * M, 0}, {0, 0}})}, {"type", "exterior_siding"}, {"base", base}, {"height", height}});
  };
  outer(4 * M, 600, 2900), outer(5 * M, 3500, 2700);
  json args{{"from_walls", true}};
  const json preview = ok("generate_frame", args);
  args["preview"] = false, args["expected_revision"] = preview.value("revision", -1);
  ok("generate_frame", args);
  const auto floor = [&](const std::string& id, double deep) {
    return json{{"id", id}, {"name", id + "階"}, {"area_m2", 4 * M * deep / 1e6}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 4 * M}}, {"y", {0, deep}}}}};
  };
  const auto wall = [&](const char* id, const char* storey, double y) {
    return json{{"id", id}, {"floor", storey}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {0, y}}, {"end", {4 * M, y}}, {"height_mm", 2700}, {"verified", true}};
  };
  const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                             {"floors", {floor("1", 4 * M), floor("2", 5 * M)}},
                                             {"walls", {wall("south", "1", 0), wall("north", "1", 4 * M), wall("upper", "2", 0), wall("tip", "2", 5 * M)}}}.dump());
  ASSERT_TRUE(set) << set.message();
  const json n = ok("column_n_values");
  const auto row = [&](int storey, double x, double y) {
    for (const auto& c : n.at("columns"))
      if (c.at("storey") == storey && std::abs(c.at("at")[0].get<double>() - x) < 1 && std::abs(c.at("at")[1].get<double>() - y) < 1) return c;
    ADD_FAILURE() << storey << " " << x << " " << y << " " << n.dump().substr(0, 1500);
    return json::object();
  };
  int open = 0;
  for (const double x : {0.0, 4 * M}) {
    for (const auto& c : {row(2, x, 5 * M), row(1, x, 4 * M)}) {
      EXPECT_EQ(c.value("status", ""), "not_evaluated") << c.dump();
      EXPECT_NE(c.value("reasons", json()).dump().find("許容応力度計算の引抜き"), std::string::npos) << c.dump();
      EXPECT_NE(c.value("table_way", json::object()).value("status", ""), "evaluated") << c.dump();
      EXPECT_FALSE(c.contains("joint"));
    }
    EXPECT_EQ(row(2, x, 0).value("status", ""), "evaluated");  // a column under it
    EXPECT_EQ(row(1, x, 0).value("status", ""), "evaluated");
  }
  for (const auto& c : n.at("columns")) open += c.at("status") != "evaluated";
  EXPECT_EQ(n.at("not_evaluated").get<int>(), open);
  int inTable = 0;  // a row per column and direction; the walls are all along X
  for (const auto& r : scheduleTable(m.document(), 15).rows)
    inTable += std::any_of(r.begin(), r.end(), [](const std::string& s) { return s.find("未評価") != std::string::npos; });
  EXPECT_GE(inTable, open);
  int onPlan = 0;
  for (const char* id : {"1", "2"}) {
    draw::ViewSpec spec = draw::planView(std::string(id) == "1" ? 1600 : 4500);
    spec.bracingFloor = id, spec.columnJoints = true;
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view) << view.error();
    for (const auto& mark : view->bracingMarks) onPlan += mark.text == "未定" || mark.text.find("：未定") != std::string::npos;  // lane plainframe1 (10): the paper's word
  }
  EXPECT_EQ(onPlan, open);
  bool step = false;
  for (int stage = 1; stage <= 10; ++stage)
    for (const auto& c : permitChecks(m.document(), stage)) step = step || c.details.find("未評価の柱 " + std::to_string(open)) != std::string::npos;
  EXPECT_TRUE(step);
}
