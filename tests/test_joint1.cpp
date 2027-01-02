// Lane joint1 (docs/lanes/structurecalc.md): the pull at the columns' ends from the walls' allowable shear (sbr/doc/JointCheck.h), worked
// out by hand on made-up houses, and the MCP commands column_joint_checks / set_column_joint_check.
#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/JointCheck.h"
#include "sbr/doc/Modeler.h"

using json = nlohmann::json;
using namespace sbr;

namespace {
doc::PullColumn at(int storey, double x, double y, bool corner, std::optional<doc::PullDirection> x_ = std::nullopt) {
  doc::PullColumn c;
  c.storey = storey;
  c.x = x;
  c.y = y;
  c.corner = corner;
  c.dir[0] = std::move(x_);
  return c;
}
doc::PullDirection walls(double left, double right, double h) { return {{left, left}, {right, right}, h}; }
const std::map<int, double> kNone[2];

struct Joint1 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // 2 storeys, 4 × 2 bays of 910
  static json wall(const std::string& id, const std::string& floor, const std::string& spec, double a, double b, double height) {
    return {{"id", id}, {"floor", floor}, {"direction", "X"}, {"spec", spec}, {"start", {a, 0}}, {"end", {b, 0}}, {"height_mm", height}, {"verified", true}};
  }
  void house(const json& braces, const json& list) {
    const auto made = m.generateFrame(json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"braces", braces}}}}.dump());
    ASSERT_TRUE(made) << made.error();
    const auto floor = [](std::string id, double weight) {
      return json{{"id", id}, {"name", id + "階"}, {"area_m2", 6.62}, {"weight_kn", weight}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true},
                  {"plan", {{"x", {0, 3640}}, {"y", {0, 1820}}}}};
    };
    const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                               {"floors", {floor("1", 60), floor("2", 30)}}, {"walls", list}}.dump());
    ASSERT_TRUE(set) << set.message();
  }
  static json column(const json& r, int storey, double x, double y = 0) {
    for (const auto& c : r.at("columns"))
      if (c.at("storey") == storey && std::hypot(c.at("at")[0].get<double>() - x, c.at("at")[1].get<double>() - y) < 1) return c;
    ADD_FAILURE() << storey << " " << x << "," << y << " " << r.dump();
    return json();
  }
  static json one(const json& column, const std::string& direction, const std::string& load) {
    for (const auto& c : column.at("cases"))
      if (c.at("direction") == direction && c.at("load") == load) return c;
    ADD_FAILURE() << column.dump();
    return json();
  }
};
}  // namespace

// A corner column of two storeys: 4 kN/m over 2.9 m under 3 kN/m over 2.7 m, the wall on its right.
TEST(JointPull, AddsTheStoreyAboveWithItsFactor) {
  const std::vector<doc::PullColumn> c{at(1, 0, 0, true, walls(0, 4, 2.9)), at(2, 0, 0, true, walls(0, 3, 2.7))};
  const auto paths = doc::pullPaths(c);
  EXPECT_TRUE(paths.lost.empty());
  doc::PullFactors f;
  f.bCornerHead = 0.5;
  const std::map<int, double> alpha[2]{{{2, 0.5}}, {}};
  const auto cases = doc::pullCases(c, paths, 0, f, alpha);
  ASSERT_EQ(cases.size(), 2u);
  EXPECT_TRUE(cases[0].positive);
  EXPECT_NEAR(cases[0].upperKn, 3 * 2.7 * 0.8 * 0.5, 1e-12);                   // 3.24
  EXPECT_NEAR(cases[0].footKn, 4 * 2.9 * 0.8 + 3.24, 1e-12);                  // 12.52
  EXPECT_NEAR(cases[0].headKn, 4 * 2.9 * 0.5 + 3.24, 1e-12);                  // 9.04
  EXPECT_NEAR(cases[1].footKn, -12.52, 1e-12);                                 // the load the other way presses it
  // walls alike on both sides: nothing
  const std::vector<doc::PullColumn> even{at(1, 0, 0, false, walls(5, 5, 2.8))};
  EXPECT_NEAR(doc::pullCases(even, doc::pullPaths(even), 0, {}, kNone)[0].footKn, 0, 1e-12);
}

// An upper column 1 m from one lower column and 1.5 m from the next: 0.6 and 0.4 of its pull. Three storeys: what stands on it too.
TEST(JointPull, SharesAColumnWithNoneUnderIt) {
  const std::vector<doc::PullColumn> c{at(1, 0, 0, false), at(1, 2500, 0, false), at(2, 1000, 0, false, walls(0, 5, 2.8)), at(3, 1000, 0, false, walls(0, 2, 2.6)),
                                       at(1, 9000, 0, false)};
  const auto paths = doc::pullPaths(c);
  EXPECT_TRUE(paths.lost.empty());
  const auto left = doc::pullCases(c, paths, 0, {}, kNone), right = doc::pullCases(c, paths, 1, {}, kNone);
  ASSERT_EQ(left.size(), 2u);
  const double whole = 5 * 2.8 * 0.5 + 2 * 2.6 * 0.5;  // 9.6
  EXPECT_NEAR(left[0].footKn, whole * 0.6, 1e-9);
  EXPECT_NEAR(right[0].footKn, whole * 0.4, 1e-9);
  EXPECT_NEAR(doc::pullCases(c, paths, 2, {}, kNone)[0].footKn, whole, 1e-9);
  EXPECT_TRUE(doc::pullCases(c, paths, 4, {}, kNone).empty());
  // across, when there is none along the wall
  const std::vector<doc::PullColumn> across{at(1, 0, 0, false), at(1, 0, 4000, false), at(2, 0, 1000, false, walls(0, 4, 2.5))};
  EXPECT_NEAR(doc::pullCases(across, doc::pullPaths(across), 0, {}, kNone)[0].footKn, 5.0 * 0.75, 1e-9);
  // only one side: lost, never given whole to it
  const std::vector<doc::PullColumn> cantilever{at(1, 0, 0, false), at(2, 1000, 0, false, walls(0, 4, 2.5))};
  const auto lost = doc::pullPaths(cantilever);
  ASSERT_EQ(lost.lost.size(), 1u);
  EXPECT_EQ(lost.lost[0].nearest, std::optional<std::size_t>(0));
}

// With no 検定比 an upper storey that presses is not counted; with it, it is.
TEST(JointPull, AnUnknownFactorIsTakenOnTheLargerSide) {
  const std::vector<doc::PullColumn> c{at(1, 0, 0, false, walls(0, 4, 3)), at(2, 0, 0, false, walls(4, 0, 3))};
  const auto paths = doc::pullPaths(c);
  const auto open = doc::pullCases(c, paths, 0, {}, kNone);
  EXPECT_NEAR(open[0].footKn, 6, 1e-12);
  EXPECT_NEAR(open[0].upperLeastKn, -6, 1e-12);
  const std::map<int, double> alpha[2]{{{2, 0.75}}, {}};
  EXPECT_NEAR(doc::pullCases(c, paths, 0, {}, alpha)[0].footKn, 6 - 4.5, 1e-12);
}

TEST(JointPull, ShearAndTensionTogether) {
  EXPECT_NEAR(doc::braceFrictionFactor(2000, 1000, 0.3), 0.4, 1e-12);
  EXPECT_DOUBLE_EQ(doc::braceFrictionFactor(3000, 900, 0.4), 0.0);
  EXPECT_NEAR(doc::jointInteraction(3, 1, 6, 4, 8, 1), 1.0, 1e-12);
  EXPECT_NEAR(doc::jointInteraction(3, 1, 6, 4, 8, 2), 0.5, 1e-12);
}

// A 45×90 筋かい of the second storey, its foot at the corner column (0,0), its top at (910,0): pulled 2.0 − 0.5, pressed 2.0 + 0.5.
TEST_F(Joint1, ABraceLiftsItsTwoColumnsByTheWayOfTheLoad) {
  house(json::array({{{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}}), json::array({wall("w", "2", "brace_45x90", 0, 910, 2800)}));
  json r = ok("column_joint_checks");
  EXPECT_EQ(r["status"], "partial");
  const json corner = column(r, 2, 0), next = column(r, 2, 910), under = column(r, 1, 0);
  const double foot = 1.5 * 1.96 * 2.8 * 0.8, head = 2.5 * 1.96 * 2.8 * 0.5;  // 6.5856, 6.86
  EXPECT_EQ(corner["corner"], true);
  EXPECT_NEAR(one(corner, "X", "+")["foot_kn"].get<double>(), foot, 1e-9);
  EXPECT_NEAR(one(corner, "X", "-")["foot_kn"].get<double>(), -2.5 * 1.96 * 2.8 * 0.8, 1e-9);
  EXPECT_NEAR(one(next, "X", "-")["foot_kn"].get<double>(), head, 1e-9);
  EXPECT_NEAR(one(next, "X", "+")["foot_kn"].get<double>(), -1.5 * 1.96 * 2.8 * 0.5, 1e-9);
  EXPECT_NEAR(one(under, "X", "+")["foot_kn"].get<double>(), foot, 1e-9);
  EXPECT_EQ(one(under, "X", "+")["upper"][0]["alpha"], nullptr);
  EXPECT_TRUE(next.contains("n_joint")) << next.dump();  // the N value beside it
  // the 筋かい itself: q·W / cosθ
  ASSERT_EQ(r["braces"].size(), 1u);
  const json b = r["braces"][0];
  EXPECT_NEAR(b["tension_kn"].get<double>(), 1.5 * 1.96 * b["length_m"].get<double>(), 1e-9);
  EXPECT_GT(b["length_m"].get<double>(), 2.5);
  EXPECT_EQ(b["class"], "45x90");
  EXPECT_EQ(b["status"], "not_evaluated");

  // ---- the check: nothing put, then a mark, then its capacity
  const auto headOf = [&](const json& all) { return column(all, 2, 910)["ends"]["head"]; };
  EXPECT_EQ(headOf(r)["status"], "not_evaluated");
  EXPECT_NE(headOf(r)["missing"].dump().find("付けた金物"), std::string::npos);
  const std::string key = headOf(r).at("key").get<std::string>();
  ok("set_column_joints", {{"items", {{{"key", key}, {"mark", "(に)"}}}}});
  r = ok("column_joint_checks");
  EXPECT_NE(headOf(r)["missing"].dump().find("許容引張耐力"), std::string::npos);
  EXPECT_FALSE(call("set_column_joint_check", {{"capacity", {{"(に)", {{"ta_kn", 8}}}}}}).value("ok", true));  // no source
  EXPECT_FALSE(call("set_column_joint_check", {{"capacity", {{"(を)", {{"ta_kn", 8}, {"source", "x"}}}}}}).value("ok", true));
  EXPECT_FALSE(call("set_column_joint_check", {{"axle", json::object()}}).value("ok", true));
  EXPECT_EQ(doc::jointCheckText(m.document(), "{}").value(), "{}");
  // Lane link1: the chapters before this one (鉛直構面, the posts' axial force) have not their inputs here: the person's 1.96 kN/m and Nw 0 instead.
  EXPECT_NE(headOf(r)["missing"].dump().find("前の章「鉛直構面と偏心」が未評価"), std::string::npos);
  ok("set_column_joint_check", {{"unit_shear", {{"kn_m", 1.96}, {"source", "計算テスト"}}},
                                {"axial", {{"role:column", {{"n_kn", 0}, {"source", "計算テスト"}}}, {"role:through_column", {{"n_kn", 0}, {"source", "計算テスト"}}}}}});
  // 8 kN holds 6.86, but the 筋かい's 金物 is not told: 未評価; on the beam too: within
  ok("set_column_joint_check", {{"capacity", {{"(に)", {{"ta_kn", 8}, {"source", "計算テスト"}}}, {"(ほ)", {{"ta_kn", 9}, {"source", "計算テスト"}}}}}});
  r = ok("column_joint_checks");
  EXPECT_EQ(headOf(r)["status"], "not_evaluated") << headOf(r).dump();
  EXPECT_EQ(headOf(r)["needed_mark"], "(に)");
  ok("set_column_joint_check", {{"brace_joint", {{"45x90", {{"fastened", "beam"}, {"tension_kn", 9}, {"source", "計算テスト"}}}}}});
  r = ok("column_joint_checks");
  // Lane structaudit3: no roof in this model: the wind's lift is not known, and not within without it; the person's own, 0 here.
  EXPECT_EQ(headOf(r)["status"], "not_evaluated");
  EXPECT_NE(headOf(r)["missing"].dump().find("屋根がありません"), std::string::npos) << headOf(r).dump();
  ok("set_column_joint_check", {{"axial", {{"role:column", {{"n_kn", 0}, {"lift_kn", 0}, {"source", "計算テスト"}}}}}});
  ok("set_column_joint_check", {{"storey_ratio", {{"1", {{"X", 1}, {"Y", 1}, {"source", "計算テスト"}}}, {"2", {{"X", 1}, {"Y", 1}, {"source", "計算テスト"}}}}}});
  r = ok("column_joint_checks");
  EXPECT_EQ(headOf(r)["status"], "within") << headOf(r).dump();
  EXPECT_NEAR(headOf(r)["ratio"].get<double>(), head / 8, 1e-9);
  EXPECT_EQ(r["braces"][0]["status"], "within");
  EXPECT_EQ(ok("column_joint_checks", {{"status", "over"}})["columns"].size(), 0u);
  // on the column only: (Q·Cμ/Qa) + (T/Ta); Q = 2.5 × 1.96 × 0.91, H/W over 1/μ: Cμ 0
  ok("set_column_joint_check", {{"brace_joint", {{"45x90", {{"fastened", "column"}, {"source", "計算テスト"}}}}},
                                {"capacity", {{"(に)", {{"ta_kn", 8}, {"qa_kn", 10}, {"source", "計算テスト"}}}}}});
  r = ok("column_joint_checks");
  EXPECT_NEAR(headOf(r)["combined"]["value"].get<double>(), 2.5 * 1.96 * 0.91 / 10 + head / 8, 1e-9);
  EXPECT_EQ(headOf(r)["status"], "not_evaluated");  // over 1 with no Nw and no μ: they could make it hold
  ok("set_column_joint_check", {{"friction", {{"mu", 0.1}, {"source", "計算テスト"}}}, {"axial", {{"role:column@2", {{"n_kn", 0}, {"source", "計算テスト"}}}}}});
  r = ok("column_joint_checks");
  EXPECT_NEAR(headOf(r)["combined"]["c_mu"].get<double>(), 1 - 0.1 * 2800 / 910, 1e-9);
  EXPECT_EQ(headOf(r)["status"], "over");
  // the axial force taken away from the pull; the nearest key wins
  ok("set_column_joint_check", {{"axial", {{"member:" + column(r, 2, 910)["column"].get<std::string>() + "@2", {{"n_kn", 2.5}, {"source", "計算テスト"}}}}}});
  r = ok("column_joint_checks");
  EXPECT_NEAR(headOf(r)["pull_kn"].get<double>(), head - 2.5, 1e-9);
  EXPECT_EQ(headOf(r)["status"], "within");
  // undone one by one
  m.undo();
  EXPECT_NEAR(headOf(ok("column_joint_checks"))["pull_kn"].get<double>(), head, 1e-9);
}

// Two storeys of 構造用合板 (2.5): α by the 検定比 given; more than 1 is 1; a wrong storey ratio is refused.
TEST_F(Joint1, TheStoreyAboveIsReducedByTheRatios) {
  house(json::array(), json::array({wall("a", "1", "plywood_n50_150", 0, 910, 2900), wall("b", "2", "plywood_n50_150", 0, 910, 2700)}));
  const double own = 2.5 * 1.96 * 2.9 * 0.8, up = 2.5 * 1.96 * 2.7 * 0.8;
  const auto foot = [&] { return column(ok("column_joint_checks"), 1, 0)["ends"]["foot"]["pull_kn"].get<double>(); };
  EXPECT_NEAR(foot(), own + up, 1e-9);
  ok("set_column_joint_check", {{"storey_ratio", {{"1", {{"X", 0.8}, {"source", "計算テスト"}}}, {"2", {{"X", 0.6}, {"source", "計算テスト"}}}}}});
  EXPECT_NEAR(foot(), own + up * 0.75, 1e-9);
  ok("set_column_joint_check", {{"storey_ratio", {{"2", {{"X", 0.9}, {"source", "計算テスト"}}}}}});
  EXPECT_NEAR(foot(), own + up, 1e-9);
  // the corner's head with the person's B
  ok("set_column_joint_check", {{"corner_head_b", {{"value", 0.5}, {"source", "計算テスト"}}}});
  const json corner = column(ok("column_joint_checks"), 1, 0);
  EXPECT_NEAR(one(corner, "X", "+")["head_kn"].get<double>(), 2.5 * 1.96 * 2.9 * 0.5 + up, 1e-9);
  EXPECT_EQ(corner["ends"]["head"]["status"], "none");  // a 通し柱: no joint at the second floor
  // another calculation's numbers through the port
  doc::JointCheckSources port;
  port.walls["a"] = {6, 6, 0, 0};
  port.source = "計算テスト";
  const json r = json::parse(doc::columnJointChecks(m.document(), port));
  EXPECT_NEAR(column(r, 1, 0)["ends"]["foot"]["pull_kn"].get<double>(), 6 * 2.9 * 0.8 + up, 1e-9);
  EXPECT_FALSE(call("set_column_joint_check", {{"storey_ratio", {{"1", {{"X", 0}, {"source", "x"}}}}}}).value("ok", true));
}

TEST_F(Joint1, NothingIsMadeUpWithoutTheWallCalculationOrForAWallLeftOut) {
  json r = ok("column_joint_checks");
  EXPECT_EQ(r["status"], "not_evaluated");
  EXPECT_FALSE(r["missing"].empty());
  // a 筋かい of the calculation with none in the frame: the columns at it are 未評価
  house(json::array(), json::array({wall("gone", "2", "brace_45x90", 0, 910, 2700), wall("b", "2", "plywood_n50_150", 910, 1820, 2700)}));
  r = ok("column_joint_checks");
  EXPECT_NE(r["missing"].dump().find("gone"), std::string::npos) << r["missing"].dump();
  const json beside = column(r, 2, 910)["ends"]["head"];
  EXPECT_EQ(beside["status"], "not_evaluated");
  EXPECT_EQ(beside["pull_kn"], nullptr);
  EXPECT_NE(column(r, 2, 1820)["ends"]["head"]["pull_kn"], nullptr);
}
