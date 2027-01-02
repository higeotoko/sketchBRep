// Lane structaudit1 (wall): 鉛直構面 checked again by another hand. The houses and the values a person gives are made up here;
// the expected numbers are worked out from the law's and the notices' formulas in the comments, not from the code.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/WallLineCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructAudit1Wall : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json wall(std::string id, std::string direction, json start, json end, std::string spec = "plywood_n50_150", double height = 2800) {
    return {{"id", id}, {"floor", "1"}, {"direction", direction}, {"spec", spec}, {"start", start}, {"end", end}, {"height_mm", height}, {"verified", true}};
  }
  static json gypsum(std::string id, json start, json end, double base = 0.9, std::string item = "12", double clear = 2700, double put = 2400) {
    json layer = {{"material", "board"}, {"table2_item", item}, {"base_ratio", base}, {"base_source", "試験の入力"}, {"faces", 1}, {"heights_mm", {put}}};
    json w = wall(id, "X", start, end, "準耐力壁");
    w["semi"] = {{"clear_height_mm", clear}, {"layers", json::array({layer})}};
    return w;
  }
  void walls(json list) {
    json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 48}, {"weight_kn", 100}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                  {"walls_complete", true}, {"plan", {{"x", {0, 8000}}, {"y", {0, 6000}}}}};
    ok("set_wall_calculation", {{"inputs", {{"height_m", 4}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                            {"floors", json::array({floor})}, {"walls", list}}}});
  }
  // X walls on y = 0 and y = 6 m, Y walls on x = 0 and x = 8 m.
  static json four() {
    return json::array({wall("a", "X", {0, 0}, {4000, 0}), wall("b", "X", {0, 6000}, {2000, 6000}), wall("c", "Y", {0, 0}, {0, 3000}),
                        wall("d", "Y", {8000, 0}, {8000, 3000})});
  }
  static json inputs(double qe = 12, double wx = 5, double wy = 5, double gx = 4000, double gy = 3000) {
    json storey = {{"center", {{"x_mm", gx}, {"y_mm", gy}, {"source", "仮"}}}, {"qe_kn", qe}, {"qe_source", "仮"}, {"qwx_kn", wx}, {"qwy_kn", wy}, {"qw_source", "仮"}};
    return {{"drift", {{"board_brace", 140}, {"lath_mud", 110}, {"source", "仮"}}}, {"storeys", {{"1", storey}}}};
  }
  static json braced(json in, const std::string& spec, double compression, double tension) {
    in["braces"][spec] = {{"compression", compression}, {"tension", tension}, {"source", "仮"}};
    in["brace_length"] = {{"standard_mm", 9000}, {"compression_exponent", 2}, {"tension_exponent", 1}, {"source", "仮"}};
    return in;
  }
  json check(const json& in) {
    ok("set_wall_line_inputs", {{"inputs", in}});
    return ok("check_wall_lines");
  }
  static json by(const json& list, const char* key, const json& value) {
    for (const auto& e : list)
      if (e.at(key) == value) return e;
    ADD_FAILURE() << "no " << value << " in " << list.dump().substr(0, 500);
    return json::object();
  }
  static json direction(const json& r, const char* k) { return by(r.at("storeys").at(0).at("directions"), "direction", k); }
  static bool told(const json& list, const std::string& text) { return list.dump().find(text) != std::string::npos; }
};
}  // namespace

// 国住指第147号 第４ ２（２）: a wall whose 倍率 together pass 7 is taken in the 偏心率 both with 7 and as it is.
TEST_F(StructAudit1Wall, TheEccentricityOfAWallPastSevenIsLookedAtBothWays) {
  json list = json::array({wall("a", "X", {0, 0}, {2000, 0}, "pb_mdf_n50_75"), wall("b", "X", {0, 6000}, {2000, 6000}, "pb_mdf_n50_75"),
                           wall("c", "Y", {0, 0}, {0, 3000}), wall("d", "Y", {8000, 0}, {8000, 3000})});
  list[0]["spec2"] = "brace_cross_90x90";  // 4.3 + 5.0 = 9.3 -> 7
  walls(list);
  json in = inputs();
  in = braced(in, "brace_90x90", 1, 1);
  const json r = check(in);
  // D per 倍率 and metre: 1.96 x 140 / 2.8 = 98. b: 4.3 x 2, c and d: 2.5 x 3 each. The gravity at y = 3 m, the Y lines 4 m off.
  const auto re = [](double ratio) {
    const double a = ratio * 2 * 98, b = 4.3 * 2 * 98, y = 7.5 * 98, centre = 6 * b / (a + b);
    const double kt = a * centre * centre + b * (6 - centre) * (6 - centre) + 2 * y * 16;
    return std::abs(3 - centre) / std::sqrt(kt / (a + b));
  };
  ASSERT_GT(re(9.3), re(7));
  const json x = direction(r, "X");
  ASSERT_EQ(by(r.at("walls"), "id", "a").at("status"), "evaluated") << r.dump().substr(0, 3000);
  EXPECT_NEAR(by(r.at("walls"), "id", "a").at("ratio")[0].get<double>(), 7, 1e-9);  // the strength: 7 still
  EXPECT_NEAR(by(r.at("walls"), "id", "a").at("pa_full_kn")[0].get<double>(), 9.3 * 1.96 * 2, 1e-9);  // for the joints (国住指第147号)
  EXPECT_NEAR(x.at("eccentricity").get<double>(), re(9.3), 1e-9);
  EXPECT_TRUE(told(r.at("assumptions"), "実態上の倍率"));
}

// 告示1100号 第二: 7 at most, for either push: 4.3 + 2.0 + 0.48 = 6.78 by the notice's 倍率, 4.3 + 2.5 + 0.48 = 7.28 for the
// push that squeezes the 筋かい.
TEST_F(StructAudit1Wall, SevenAtMostForEachPushWithASemiWallOnTheSameInterval) {
  json list = four();
  list[0] = wall("a", "X", {0, 0}, {2000, 0}, "pb_mdf_n50_75");
  list[0]["spec2"] = "brace_45x90";
  list.push_back(gypsum("s", {0, 0}, {2000, 0}));
  walls(list);
  json in = braced(inputs(), "brace_45x90", 2.5, 1.5);
  in["walls"] = {{"a", {{"lean", "plus"}}}};
  const json r = check(in), a = by(r.at("walls"), "id", "a"), s = by(r.at("walls"), "id", "s");
  ASSERT_EQ(a.at("status"), "evaluated") << r.dump().substr(0, 3000);
  ASSERT_EQ(s.at("status"), "evaluated") << s.dump();
  const auto sum = [&](int push) { return a.at("pa_kn")[push].get<double>() + s.at("pa_kn")[push].get<double>(); };
  EXPECT_NEAR(sum(0), (4.3 + 1.5 + 0.48) * 1.96 * 2, 1e-9);
  EXPECT_NEAR(sum(1), 7 * 1.96 * 2, 1e-9);
}

// 木造計画・設計基準の資料 4.6.4(1): 倍率 x length holds from 60 cm (面材; height / width 5 at most) and 90 cm (筋かい).
TEST_F(StructAudit1Wall, AWallTooNarrowForItsHeightIsNotCounted) {
  json list = four();
  list.push_back(wall("n", "X", {5000, 0}, {5455, 0}));
  walls(list);
  json r = check(inputs());
  EXPECT_EQ(by(r.at("walls"), "id", "n").at("status"), "not_evaluated");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "60 cm"));
  list.back() = wall("n", "X", {5000, 0}, {5600, 0}, "plywood_n50_150", 3200);  // 60 cm, but 3200 / 600 = 5.3
  walls(list);
  EXPECT_EQ(by(check(inputs()).at("walls"), "id", "n").at("status"), "not_evaluated");
  list.back() = wall("n", "X", {5000, 0}, {5600, 0});  // 2800 / 600 = 4.7
  walls(list);
  EXPECT_EQ(check(inputs()).at("status"), "within");
  list.back() = wall("n", "X", {4000, 0}, {4455, 0});  // side by side with a: one long run of sheets
  walls(list);
  EXPECT_EQ(check(inputs()).at("status"), "within");
  list.back() = wall("n", "X", {5000, 0}, {5800, 0}, "brace_cross_45x90");
  walls(list);
  r = check(braced(inputs(), "brace_45x90", 2, 2));
  EXPECT_EQ(by(r.at("walls"), "id", "n").at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "90 cm"));
  list.back() = wall("n", "X", {5000, 0}, {5910, 0}, "brace_cross_45x90");
  walls(list);
  EXPECT_EQ(by(check(braced(inputs(), "brace_45x90", 2, 2)).at("walls"), "id", "n").at("status"), "evaluated");
}

// A storey has always a force: 0 is not a force that passes.
TEST_F(StructAudit1Wall, AForceOfZeroIsNotAPass) {
  walls(four());
  EXPECT_EQ(check(inputs()).at("status"), "within");
  json r = check(inputs(0));
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(told(r.at("missing"), "地震力（qe_kn）が 0"));
  r = check(inputs(12, 0, 5));
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_EQ(direction(r, "X").at("status"), "not_evaluated");
  EXPECT_EQ(direction(r, "Y").at("status"), "within");
}

TEST_F(StructAudit1Wall, ValuesInAnotherUnitAndStrongerThanTheNoticeAreNotTaken) {
  json list = four();
  for (auto& w : list) w["height_mm"] = 2.8;  // m
  walls(list);
  EXPECT_EQ(check(inputs()).at("status"), "not_evaluated");
  // a single 筋かい's two values: their mean is the notice's 2.0 at most
  list = four();
  list[0] = wall("a", "X", {0, 0}, {2000, 0}, "brace_45x90");
  walls(list);
  json in = braced(inputs(), "brace_45x90", 6, 6);
  in["walls"] = {{"a", {{"lean", "plus"}}}};
  EXPECT_EQ(by(check(in).at("walls"), "id", "a").at("status"), "not_evaluated");
  in["braces"]["brace_45x90"]["compression"] = 2.5, in["braces"]["brace_45x90"]["tension"] = 1.5;
  EXPECT_EQ(by(check(in).at("walls"), "id", "a").at("status"), "evaluated");
  // a beam's E in kN/m2
  in["beams"] = json::array({{{"floor", "1"}, {"direction", "X"}, {"line_mm", 0}, {"from_mm", 0}, {"to_mm", 4000}, {"width_mm", 120}, {"depth_mm", 300}, {"e_n_mm2", 7e6}, {"source", "仮"}}});
  EXPECT_FALSE(run("set_wall_line_inputs", {{"inputs", in}}).value("ok", true));
  // 別表第二(四)項 is 2.5
  list = four();
  list.push_back(gypsum("s", {5000, 0}, {7000, 0}, 5, "4"));
  walls(list);
  EXPECT_EQ(by(check(inputs()).at("walls"), "id", "s").at("status"), "not_evaluated");
}

// A 準耐力壁 whose 倍率 comes to 0.00 had 0 / 0 for a ratio, and the line read "within".
TEST_F(StructAudit1Wall, AWallOfNoStrengthIsNotALineThatPasses) {
  json list = four();
  json s = gypsum("s", {0, 3000}, {1500, 3000}, 0.9, "12", 100000, 400);
  s["semi"]["ends_continue"] = true;
  list.push_back(s);
  walls(list);
  const json r = check(inputs());
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(by(direction(r, "X").at("lines"), "at_mm", 3000.0).at("status"), "within");
}

// The whole of one direction worked out apart (Python, docs/lanes: structaudit1): two kinds of walls, a single 筋かい, both eccentric.
TEST_F(StructAudit1Wall, AHouseWorkedOutApart) {
  walls(json::array({wall("a", "X", {0, 0}, {3000, 0}), wall("b", "X", {0, 6000}, {2000, 6000}, "brace_45x90"), wall("m", "X", {0, 4000}, {2500, 4000}, "mud_wall_both_55"),
                     wall("c", "Y", {0, 0}, {0, 3000}), wall("d", "Y", {8000, 0}, {8000, 2000})}));
  json in = braced(inputs(11, 9, 7, 4200, 2700), "brace_45x90", 2.4, 1.6);
  in["walls"] = {{"b", {{"lean", "minus"}}}};
  const json r = check(in), x = direction(r, "X");
  double worst[3] = {0, 0, 0}, most = 0;
  const double at[3] = {0, 6, 4};
  for (const double brace : {2.4, 1.6}) {
    const double pa[3] = {2.5 * 1.96 * 3, brace * 1.96 * 2, 1.0 * 1.96 * 2.5}, n[3] = {140, 140, 110};
    const double yc = 2.5 * 1.96 * 3 * 140 / 2.8, yd = 2.5 * 1.96 * 2 * 140 / 2.8;
    double d[3], sum = 0, moment = 0;
    for (int i = 0; i < 3; ++i) d[i] = pa[i] * n[i] / 2.8, sum += d[i], moment += d[i] * at[i];
    const double gy = moment / sum, gx = 8 * yd / (yc + yd);
    double kt = yc * gx * gx + yd * (8 - gx) * (8 - gx);
    for (int i = 0; i < 3; ++i) kt += d[i] * (at[i] - gy) * (at[i] - gy);
    most = std::max(most, std::abs(2.7 - gy) / std::sqrt(kt / sum));
    for (int i = 0; i < 3; ++i) {
      const double alpha = 1 + sum * (2.7 - gy) * (at[i] - gy) / kt;
      worst[i] = std::max(worst[i], d[i] / sum * std::max(1.0, alpha) * 11 / pa[i]);
    }
  }
  EXPECT_NEAR(x.at("eccentricity").get<double>(), most, 1e-9);
  for (int i = 0; i < 3; ++i) EXPECT_NEAR(by(x.at("lines"), "at_mm", at[i] * 1000).at("earthquake_ratio").get<double>(), worst[i], 1e-9) << i;
}

// Ck against a finite element beam (Python, 400 elements, 梁理論) made apart from the code.
TEST(StructAudit1WallBeam, CkAgreesWithABeamOfFiniteElements) {
  const double ei = 8000.0 * 120 * 330 * 330 * 330 / 12, second = 8000.0 * 120 * 270 * 270 * 270 / 12;
  const std::vector<WallOnBeam> two = {{0, 1500, 700, 2750}, {1500, 3700, 300, 2750}};
  auto more = beamIncreases({0, 3700, ei, {}, {}}, two);
  EXPECT_NEAR(1 / (1 + more[0]), 0.637643, 1e-5);
  EXPECT_NEAR(1 / (1 + more[1]), 1.0, 1e-9);
  more = beamIncreases({0, 3700, ei, {true, false, 1000, 1700, second}, {true, true, 600, 2000, second}}, two);
  EXPECT_NEAR(1 / (1 + more[0]), 0.554662, 1e-5);
  more = beamIncreases({0, 4500, ei, {}, {}}, {{0, 900, 500, 2800}, {2700, 3600, 900, 2800}});
  EXPECT_NEAR(1 / (1 + more[0]), 0.945835, 1e-5);
  EXPECT_NEAR(1 / (1 + more[1]), 0.748828, 1e-5);
}
