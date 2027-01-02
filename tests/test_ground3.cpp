// Lane ground3 (docs/lanes/structurecalc.md): the mat foundation's contact pressure per 区画, the overturning by earthquake and wind. The formulas
// against hand calculations, the house's own weights against the storeys' table (lane lw1), what is missing named, never a pass.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationPressure.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kTest = "計算テストの仮の値";

struct Ground3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // 8 x 6 bays, two storeys, a gable roof, outer walls, sills inside at X = 4 bays and (west half) Y = 3 bays: three 区画 of
  // 3640 x 2730, 3640 x 2730 and 3640 x 5460 mm.
  void house(const char* type = "mat") {
    const json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2},
                         {"interior_sills", json::array({{{"from", {4, 0}}, {"to", {4, 6}}}, {{"from", {0, 3}}, {"to", {4, 3}}}})}};
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const auto level = [&](const char* key) {
      for (const auto& l : m.levels())
        if (l.id == first.at("levels").at(key).get<std::string>()) return l.elevation;
      return 0.0;
    };
    const double fl1 = level("first_fl"), fl2 = level("second_fl"), eave = level("eave_top");
    const json outline = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}});
    const std::string roof =
        ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    const json made = ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}, {"type", type}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  void loads() {
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                      {"floor", {{"row", "floor_board"}}},
                                      {"floor_upper", {{"row", "floor_board"}}},
                                      {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kTest}}}}}});
    // Lane link1: with the 地震力 built in, the roof frame's weight is asked for too. 0 here: the weights by hand below leave it out.
    // Lane structaudit2: not a 多雪区域, told: not known, nothing is within.
    ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 0}, {"source", kTest}}}}}, {"heavy_snow", {{"is", false}, {"source", kTest}}}});
  }
};
}  // namespace


// By hand, W = 400 kN on 8 m x 5 m (A = 40): the middle third, a lifted edge, the turn.
TEST(Ground3Formula, OverturningByHand) {
  const Overturning a = overturning(300, 400, 0, 8, 40);  // e 0.75 < 8/6: alpha 1 + 6 x 0.75/8 = 1.5625, x 10
  EXPECT_NEAR(a.eM, 0.75, 1e-12);
  EXPECT_NEAR(a.maxKnM2, 15.625, 1e-9);
  EXPECT_FALSE(a.turns);
  const Overturning b = overturning(800, 400, 0, 8, 40);  // e 2 > 8/6: the triangle is 3 x (4 - 2) = 6 m long
  EXPECT_NEAR(b.contactM, 6, 1e-12);
  EXPECT_NEAR(b.maxKnM2, 400.0 / (0.5 * 6 * 5), 1e-9);  // its volume carries the weight
  EXPECT_FALSE(b.turns);
  EXPECT_NEAR(overturning(400.0 * 8 / 6, 400, 0, 8, 40).alpha, 2, 1e-9);           // both forms meet at the core's edge
  EXPECT_NEAR(overturning(400.0 * 8 / 6 + 1e-7, 400, 0, 8, 40).alpha, 2, 1e-6);
  EXPECT_NEAR(overturning(300, 400, -0.25, 8, 40).eM, 1.0, 1e-12);                 // the offset always to the worse side
  EXPECT_TRUE(overturning(1600, 400, 0, 8, 40).turns);
  EXPECT_FALSE(overturning(1599, 400, 0, 8, 40).turns);
}

TEST(Ground3Formula, AreaInsideByHand) {
  const auto box = [](double x0, double y0, double x1, double y1) { return std::vector<geom::PlanPoint>{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; };
  const std::vector<geom::PlanPoint> ell{{0, 0}, {4, 0}, {4, 2}, {2, 2}, {2, 4}, {0, 4}};
  EXPECT_NEAR(planAreaInside({box(1, 1, 5, 5)}, {ell}), 3 * 1 + 1 * 2, 1e-9);
  auto back = ell;
  std::reverse(back.begin(), back.end());
  EXPECT_NEAR(planAreaInside({box(1, 1, 5, 5)}, {back}), 5, 1e-9);  // whichever way round
  EXPECT_NEAR(planAreaInside({ell}, {box(1, 1, 5, 5)}), 5, 1e-9);   // and either way about
  EXPECT_NEAR(planAreaInside({box(0, 0, 4, 4), box(1, 1, 2, 2)}, {ell}), 12 - 1, 1e-9);
  EXPECT_NEAR(planAreaInside({box(0, 0, 4, 4)}, {box(0, 0, 4, 4), box(1, 1, 3, 3)}), 12, 1e-9);
  EXPECT_NEAR(planAreaInside({box(10, 10, 11, 11)}, {ell}), 0, 1e-12);
}

TEST_F(Ground3, LongTermPressureOfEachRegionByHand) {
  house();
  loads();
  ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"source", kTest}});
  ok("set_foundation_pressure", {{"concrete_unit", {{"kn_m3", 23}, {"source", kTest}}}});
  const json r = ok("foundation_pressure");
  ASSERT_EQ(r.at("regions").size(), 3u) << r.dump().substr(0, 1500);
  // Everything over a square metre of the plan: 1st floor 150 + 1300 + ceiling 150, 2nd floor 150 + 床ばり 170 + 1300 + ceiling 150.
  const double each = 3.37, big = 3.64 * 5.46;
  double long_ = 0, sums = 0, rest = 0;  // rest: roof, もや, walls: alike on both halves of the house
  for (const auto& w : r.at("weights")) {
    long_ += w.at("long_kn").get<double>();
    const std::string part = w.at("part");
    if (part == "屋根" || part == "もや" || part == "壁") rest += w.at("long_kn").get<double>();
  }
  for (const auto& region : r.at("regions")) sums += region.at("building_kn").get<double>();
  EXPECT_NEAR(sums, long_, 1e-6);  // nothing lost, the eaves too
  const json& second = r.at("regions")[1];
  EXPECT_NEAR(second.at("area_m2").get<double>(), big, 1e-6);
  EXPECT_NEAR(second.at("building_kn").get<double>(), each * big + rest / 2, 0.02);
  // The corner regions: a quarter of the floors and the roof; of the walls half of one gable's and half of one side's.
  const json &first = r.at("regions")[0], &third = r.at("regions")[2];
  EXPECT_NEAR(first.at("building_kn").get<double>(), each * big / 2 + rest / 4, 0.02);
  EXPECT_NEAR(first.at("building_kn").get<double>(), third.at("building_kn").get<double>(), 0.02);
  const double stem = second.at("stem_kn"), below = second.at("below_kn");
  EXPECT_NEAR(second.at("pressure_kn_m2").get<double>(), (second.at("building_kn").get<double>() + stem) / big, 1e-9);
  EXPECT_NEAR(second.at("effective_kn_m2").get<double>(), 30 - 23 * 0.15 - below / big, 1e-9);
  EXPECT_NEAR(second.at("ratio").get<double>(), second.at("pressure_kn_m2").get<double>() / second.at("effective_kn_m2").get<double>(), 1e-12);
  EXPECT_EQ(second.at("status"), "within");
  // Every m3 of the concrete once: 立上り, what is below, the slab to its outer face (75 out of the sills' centres).
  double parts = (7.28 + 0.15) * (5.46 + 0.15) * 0.15;
  for (const auto& region : r.at("regions")) parts += region.at("stem_m3").get<double>() + region.at("below_m3").get<double>();
  EXPECT_NEAR(parts, r.at("whole").at("concrete_m3").get<double>(), 1e-6);
  EXPECT_EQ(r.at("status"), "not_evaluated");  // no storey's shear force yet
  // The ground is not enough: over, never hidden.
  ok("set_foundation_ground", {{"allowable_kn_m2", 10}, {"source", kTest}});
  const json weak = ok("foundation_pressure");
  EXPECT_EQ(weak.at("status"), "over");
  EXPECT_EQ(weak.at("regions")[0].at("status"), "over");
  EXPECT_NE(weak.at("notice").get<std::string>().find("適合を確かめたものではありません"), std::string::npos);
}

// The roof, もや, 床ばり and both walls as the storeys' table (lane lw1) has them: no second way of weighing.
TEST_F(Ground3, WeightsAreTheStoreysTables) {
  house();
  loads();
  const json r = ok("foundation_pressure");
  std::vector<SeismicStorey> storeys;
  for (const auto& s : r.at("storeys")) storeys.push_back({s.at("name"), s.at("name"), s.at("elevation_mm"), 7.28 * 5.46});
  const json table = json::parse(seismicStoreyLoads(m.document(), storeys));
  const auto sum = [](const json& list, const char* key, const std::string& part) {
    double v = 0;
    for (const auto& p : list)
      if (p.at("part") == part) v += p.at(key).get<double>();
    return v;
  };
  for (const char* part : {"屋根", "もや", "床ばり"}) {
    double there = 0;
    for (const auto& s : table.at("storeys")) there += sum(s.at("parts"), "kn", part);
    EXPECT_GT(there, 0) << part;
    EXPECT_NEAR(sum(r.at("weights"), "seismic_kn", part), there, 0.002) << part;  // the table is rounded to 0.001 kN
  }
  // The storeys leave out the lower half of the 1st storey's walls: the whole house on its foundation has it.
  double walls = 0;
  for (const auto& s : table.at("storeys")) walls += sum(s.at("parts"), "kn", "壁");
  const double all = sum(r.at("weights"), "seismic_kn", "壁");
  EXPECT_GT(all, walls);
  EXPECT_LT(all, walls * 1.6);
}

TEST_F(Ground3, OverturningOfTheHouseByHand) {
  house();
  loads();
  ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"source", kTest}});
  const json names = ok("foundation_pressure").at("storeys");
  const std::string one = names[0].at("name"), two = names[1].at("name");
  ok("set_foundation_pressure", {{"concrete_unit", {{"kn_m3", 23}, {"source", kTest}}}, {"qa_short", {{"kn_m2", 60}, {"source", kTest}}}, {"snow", {{"kn", 30}, {"source", kTest}}},
                                 {"wind_lift", {{"kn", 0}, {"source", kTest}}}, {"wind_low_x", {{"kn", 0}, {"source", kTest}}}, {"wind_low_y", {{"kn", 0}, {"source", kTest}}},
                                 {"storeys", {{one, {{"q_earthquake_kn", 60}, {"q_wind_x_kn", 40}, {"q_wind_y_kn", 55}, {"source", kTest}}},
                                              {two, {{"q_earthquake_kn", 25}, {"q_wind_x_kn", 15}, {"q_wind_y_kn", 20}, {"source", kTest}}}}}});
  json r = ok("foundation_pressure");
  EXPECT_EQ(r.at("missing").size(), 0u) << r.at("missing").dump();
  EXPECT_EQ(r.at("status"), "within");
  ASSERT_EQ(r.at("overturning").size(), 4u);
  // The upper storey to the eaves' beam, the 1st from the bottom of the foundation: its storey + the floor over GL + the depth.
  const double h1 = r.at("storeys")[0].at("arm_m"), h2 = r.at("storeys")[1].at("arm_m");
  const double up = (r.at("storeys")[1].at("elevation_mm").get<double>() - r.at("storeys")[0].at("elevation_mm").get<double>()) / 1000;
  EXPECT_NEAR(h1, up + r.at("whole").at("floor_over_ground_m").get<double>() + r.at("whole").at("depth_m").get<double>(), 1e-9);
  const double light = r.at("whole").at("total_kn"), bare = r.at("whole").at("total_without_live_kn"), a = 7.28 * 5.46;
  EXPECT_NEAR(light - bare, 2 * 0.6 * a, 1e-6);  // （は）600 on both floors
  const double w = r.at("whole").at("total_full_live_kn"), offY = std::abs(r.at("whole").at("offset_full_live_y_m").get<double>());
  EXPECT_NEAR(w - bare, 2 * 1.3 * a, 1e-6);  // （ろ）1300, a foundation's row: the greater pressure
  const json& quake = r.at("overturning")[2];
  ASSERT_EQ(quake.at("direction").get<std::string>() + quake.at("cause").get<std::string>(), "Yearthquake");
  const double moment = 60 * h1 + 25 * h2, e = moment / w + offY;
  EXPECT_NEAR(quake.at("moment_knm").get<double>(), moment, 1e-9);
  EXPECT_NEAR(quake.at("eccentricity_m").get<double>(), e, 1e-9);
  ASSERT_LT(e, 5.46 / 6);
  EXPECT_NEAR(quake.at("pressure_kn_m2").get<double>(), (1 + 6 * e / 5.46) * w / a, 1e-9);
  EXPECT_NEAR(quake.at("ratio").get<double>(), (1 + 6 * e / 5.46) * w / a / 60, 1e-9);
  EXPECT_GE(quake.at("lines").size(), 5u);  // the steps are there to follow
  // The wind: with the live load and without it, the worse; the eccentricity without it is said either way.
  const json& wind = r.at("overturning")[3];
  EXPECT_NEAR(wind.at("eccentricity_without_live_m").get<double>(), (55 * h1 + 20 * h2) / bare, 0.01);
  // docs/406 その 41: the wind on the 1st storey's lower half, at the middle of its height, over the bottom of the foundation.
  const double floor = r.at("whole").at("floor_over_ground_m"), depth = r.at("whole").at("depth_m");
  ok("set_foundation_pressure", {{"wind_low_y", {{"kn", 12}, {"source", kTest}}}});
  EXPECT_NEAR(ok("foundation_pressure").at("overturning")[3].at("moment_knm").get<double>(), wind.at("moment_knm").get<double>() + 12 * ((floor + up / 2) / 2 + depth), 0.02);
  ok("set_foundation_pressure", {{"wind_low_y", {{"kn", 0}, {"source", kTest}}}});

  const json& summary = r.at("rows")[0];
  EXPECT_EQ(summary.at("part"), "まとめ");
  EXPECT_EQ(summary.at("state"), "参考値内");

  // Forces that turn it over.
  ok("set_foundation_pressure", {{"storeys", {{one, {{"q_earthquake_kn", 600}, {"q_wind_x_kn", 40}, {"q_wind_y_kn", 55}, {"source", kTest}}}}}});
  r = ok("foundation_pressure");
  EXPECT_EQ(r.at("status"), "over");
  EXPECT_TRUE(r.at("overturning")[2].at("turns").get<bool>());
  EXPECT_NE(r.at("rows")[0].at("value").get<std::string>().find("転倒を止められません"), std::string::npos);
  EXPECT_EQ(r.at("storeys").size(), 2u);
  EXPECT_TRUE(r.at("inputs").at("storeys").contains(two));  // the storey not named stays
}

// Lane structverify1 (the owner's choice): the short term's pressure by the live load of 令第85条 (ろ) and of (は), with the wind by none too:
// the greatest pressure, while the lightest tells whether it turns; and the most uneven of them goes on to the foundation beams.
TEST_F(Ground3, TheShortTermTakesTheGreaterOfTheLiveLoads) {
  house();
  loads();
  ok("set_seismic_inputs", {{"heavy_snow", {{"is", false}, {"source", kTest}}}});
  ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"source", kTest}});
  const json names = ok("foundation_pressure").at("storeys");
  const auto run = [&](double windKn, double quakeKn) {
    json storeys = json::object();
    for (const auto& s : names) storeys[s.at("name").get<std::string>()] = {{"q_earthquake_kn", quakeKn}, {"q_wind_x_kn", windKn}, {"q_wind_y_kn", windKn}, {"source", kTest}};
    ok("set_foundation_pressure", {{"concrete_unit", {{"kn_m3", 24}, {"source", kTest}}}, {"qa_short", {{"kn_m2", 60}, {"source", kTest}}}, {"storeys", storeys},
                                   {"wind_lift", {{"kn", 0}, {"source", kTest}}}, {"wind_low_x", {{"kn", 0}, {"source", kTest}}}, {"wind_low_y", {{"kn", 0}, {"source", kTest}}}});
    return ok("foundation_pressure");
  };
  const double a = 7.28 * 5.46;
  json r = run(25, 25);
  const json whole = r.at("whole");
  const double light = whole.at("total_kn"), bare = whole.at("total_without_live_kn"), full = whole.at("total_full_live_kn");
  EXPECT_NEAR(full - light, 2 * (1.3 - 0.6) * a, 1e-6);
  ASSERT_EQ(r.at("overturning").size(), 4u);
  for (const auto& o : r.at("overturning")) {
    const bool x = o.at("direction") == "X";
    const double width = x ? 7.28 : 5.46, moment = o.at("moment_knm");
    const Overturning quake = overturning(moment, light, whole.at(x ? "offset_x_m" : "offset_y_m"), width, a), more = overturning(moment, full, whole.at(x ? "offset_full_live_x_m" : "offset_full_live_y_m"), width, a);
    EXPECT_GT(more.maxKnM2, 1.05 * quake.maxKnM2);
    EXPECT_NEAR(o.at("pressure_kn_m2").get<double>(), more.maxKnM2, 1e-9);
    EXPECT_NEAR(o.at("weight_kn").get<double>(), full, 1e-9);
    // What the weights' tilt adds over the mean is never less than any one of them tells.
    EXPECT_GE(o.at("rise_kn_m2").get<double>(), quake.maxKnM2 - quake.meanKnM2 - 1e-9);
    EXPECT_GE(o.at("rise_kn_m2").get<double>(), more.maxKnM2 - more.meanKnM2 - 1e-9);
    EXPECT_NE(o.at("lines").dump().find("（ろ）と見て"), std::string::npos);
  }
  // The heavier live load must not hold the house down: a push between what the light and the heavy weights stand turns it over.
  const double arms = names[0].at("arm_m").get<double>() + names[1].at("arm_m").get<double>();
  for (const bool wind : {false, true}) {
    const double kn = ((wind ? bare : light) + 0.4 * (full - (wind ? bare : light))) * 5.46 / 2 / arms;
    r = wind ? run(kn, 1) : run(1, kn);
    const json& o = r.at("overturning")[wind ? 3 : 2];
    ASSERT_LT(o.at("moment_knm").get<double>() / full, 5.46 / 2);
    EXPECT_TRUE(o.at("turns").get<bool>()) << o.dump();
    EXPECT_EQ(o.at("status"), "over");
  }
}

// The other lanes' answers come in by PressureAnswers; the person's own value for a storey wins.
TEST_F(Ground3, OtherCalculationsAnswersAreTaken) {
  house();
  loads();
  const json names = ok("foundation_pressure").at("storeys");
  PressureAnswers a;
  for (const auto& s : names) a.storeys.push_back({s.at("name"), 30.0, 20.0, 25.0, "t", "t", {}});
  a.groundKnown = true, a.qaLong = 25, a.qaShort = 50, a.groundText = "別の計算の値";
  a.concreteUnit = 23, a.concreteFrom = kTest;
  a.others.push_back({"太陽光", 5, 5});
  a.heavySnow = false;
  a.lift.emplace(), a.low.emplace();  // no wind lifts, none on the lower half
  const json snow = {{"kn", 30}, {"source", kTest}};  // lane structfig1: S, for the snow's short term
  const std::string none = json{{"snow", snow}}.dump();
  json r = json::parse(foundationPressureReport(m.document(), &none, &a));
  EXPECT_EQ(r.at("missing").size(), 0u) << r.at("missing").dump();
  EXPECT_EQ(r.at("ground").at("short_kn_m2"), 50.0);
  double extra = 0;
  for (const auto& region : r.at("regions"))
    for (const auto& p : region.at("parts"))
      if (p.at("name") == "太陽光") extra += p.at("kn").get<double>();
  EXPECT_NEAR(extra, 5, 1e-9);
  const std::string own = json{{"snow", snow}, {"storeys", {{names[0].at("name").get<std::string>(), {{"q_earthquake_kn", 99}, {"source", kTest}}}}}}.dump();
  r = json::parse(foundationPressureReport(m.document(), &own, &a));
  EXPECT_NE(r.at("overturning")[0].at("lines")[0].get<std::string>().find("99 ×"), std::string::npos);
  EXPECT_NE(r.at("overturning")[1].at("lines")[0].get<std::string>().find("20 ×"), std::string::npos);
  // The wind's calculation calls the storeys 1階, 2階: found by the floor's level.
  a.storeys.clear();
  for (const auto& s : names) {
    a.storeys.push_back({s.at("name"), 30.0, {}, {}, "t", "t", {}});
    a.storeys.push_back({std::to_string(a.storeys.size()) + "階", {}, 21.0, 26.0, "t", "t", s.at("elevation_mm").get<double>()});
  }
  r = json::parse(foundationPressureReport(m.document(), &none, &a));
  EXPECT_EQ(r.at("missing").size(), 0u) << r.at("missing").dump();
  EXPECT_NE(r.at("overturning")[3].at("lines")[0].get<std::string>().find("26 ×"), std::string::npos);
  a.othersMissing.push_back("太陽光の重さ");
  a.heavySnow = true;
  const std::string noSnow = "{}";
  r = json::parse(foundationPressureReport(m.document(), &noSnow, &a));
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("太陽光の重さ"), std::string::npos);
  EXPECT_NE(r.at("missing").dump().find("多雪区域"), std::string::npos);
  EXPECT_TRUE(r.at("regions")[0].at("building_kn").is_null());  // no total from a part of the weights
}

TEST_F(Ground3, ExtrasAndSnowGoWhereTheyAre) {
  house();
  loads();
  ok("set_foundation_pressure", {{"concrete_unit", {{"kn_m3", 23}, {"source", kTest}}}});
  const json before = ok("foundation_pressure");
  ok("set_foundation_pressure", {{"extras", json::array({{{"name", "浴槽と水"}, {"kn", 6}, {"at", {1000, 1000}}, {"source", kTest}}})},
                                 {"snow", {{"kn", 40}, {"source", kTest}}}});
  ok("set_seismic_inputs", {{"heavy_snow", {{"is", true}, {"source", kTest}}}});  // lane structfig1: only there is S in the long term
  const json after = ok("foundation_pressure");
  const auto kn = [](const json& r, int i) { return r.at("regions")[static_cast<std::size_t>(i)].at("building_kn").get<double>(); };
  EXPECT_NEAR(kn(after, 0) - kn(before, 0), 0.7 * 40 / 4, 0.02);  // the upper left: snow only
  EXPECT_NEAR(kn(after, 1) - kn(before, 1), 0.7 * 40 / 2, 0.02);
  EXPECT_NEAR(kn(after, 2) - kn(before, 2), 0.7 * 40 / 4 + 6, 0.02);
  EXPECT_NEAR(after.at("whole").at("total_kn").get<double>() - before.at("whole").at("total_kn").get<double>(), 0.35 * 40 + 6, 1e-6);
  EXPECT_LT(after.at("whole").at("offset_x_m").get<double>(), before.at("whole").at("offset_x_m").get<double>());
}

TEST_F(Ground3, WhatIsMissingIsNamedAndNothingIsMadeUp) {
  EXPECT_EQ(ok("foundation_pressure").at("status"), "none");
  house();
  json r = ok("foundation_pressure");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  const std::string missing = r.at("missing").dump();
  for (const char* word : {"天井", "1階の床", "2階より上の床", "壁の重さ", "鉄筋コンクリートの単位の重さ", "長期許容応力度", "短期許容応力度", "地震の層せん断力", "風の層せん断力 X", "風の層せん断力 Y"})
    EXPECT_NE(missing.find(word), std::string::npos) << word << " " << missing;
  for (const auto& region : r.at("regions")) EXPECT_TRUE(region.at("pressure_kn_m2").is_null());
  EXPECT_TRUE(r.at("whole").value("total_kn", json()).is_null());
  EXPECT_GT(r.at("spec").size(), 3u);  // 平12建告1347号 beside it, by the check the foundation has
  // The house changed after its foundation was made: no answer from an old foundation.
  loads();
  std::string sill;
  for (const auto& o : m.document().objects())
    if (sill.empty() && o.attributes.count("foundation_plan"))
      sill = json::parse(*construction::checkFoundation(m.document(), json{{"foundation", o.id}}.dump())).at("plans").at(0).at("sources").at(0).at("id");
  ASSERT_FALSE(sill.empty());
  ok("delete", {{"ids", json::array({sill})}});
  r = ok("foundation_pressure");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_EQ(r.at("regions").size(), 0u);
  EXPECT_NE(r.at("missing").dump().find("合っていません"), std::string::npos) << r.at("missing").dump();
}

// Lane structcalc1: a 布基礎 is this calculation too (tests/test_structcalc1.cpp); with nothing given it is open, never within.
TEST_F(Ground3, StripFoundationIsOpenUntilItsInputsAreThere) {
  house("strip");
  const json r = ok("foundation_pressure");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("布基礎"), std::string::npos);
  EXPECT_GT(r.at("spec").size(), 3u);
}

TEST_F(Ground3, InputsAreCheckedKeptAndTakenBack) {
  const auto refused = [&](const json& args) {
    const json r = run("set_foundation_pressure", args);
    EXPECT_FALSE(r.value("ok", true)) << r.dump();
    return r.dump();
  };
  EXPECT_NE(refused({{"concrete_unit", {{"kn_m3", 23}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"qa_short", {{"kn_m2", -3}, {"source", "x"}}}}).find("0 より大きく"), std::string::npos);
  EXPECT_NE(refused({{"qa_short", {{"kn_m2", "六十"}, {"source", "x"}}}}).find("数で"), std::string::npos);
  EXPECT_NE(refused({{"storeys", {{"1FL", {{"q_kn", 3}, {"source", "x"}}}}}}).find("q_earthquake_kn"), std::string::npos);
  EXPECT_NE(refused({{"extras", json::array({{{"name", "a"}, {"kn", 1}, {"at", {1}}, {"source", "x"}}})}}).find("[x, y]"), std::string::npos);
  EXPECT_EQ(foundationPressureInputs(m.document()), "{}");
  const auto steps = m.history().undoCount();
  ok("set_foundation_pressure", {{"concrete_unit", {{"kn_m3", 23}, {"source", kTest}}}, {"live", {{"n_m2", 1800}, {"source", kTest}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  ok("set_foundation_pressure", {{"live", nullptr}});
  json kept = json::parse(foundationPressureInputs(m.document()));
  EXPECT_TRUE(kept.contains("concrete_unit"));
  EXPECT_FALSE(kept.contains("live"));
  const std::string path = testing::TempDir() + "/ground3_inputs.sbr";
  ASSERT_TRUE(m.save(path));
  Modeler other;
  ASSERT_TRUE(other.load(path));
  EXPECT_EQ(json::parse(foundationPressureInputs(other.document())), kept);
  std::remove(path.c_str());
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(foundationPressureInputs(m.document()), "{}");
}

// A plan that is no rectangle: its regions' area, and the rectangle of that width and that area in its place.
TEST_F(Ground3, AnEllShapedSlabIsMeasured) {
  json ids = json::array();
  const gp_Pnt p[] = {{0, 0, 540}, {6000, 0, 540}, {6000, 3000, 540}, {3000, 3000, 540}, {3000, 5000, 540}, {0, 5000, 540}};
  for (int i = 0; i < 6; ++i) {
    Modeler::MemberSpec s;
    s.start = p[i], s.end = p[(i + 1) % 6], s.section.width = s.section.depth = 120, s.up = gp::DZ(), s.anchor.up = 1, s.role = "sill", s.materialClass = "timber";
    ids.push_back(*m.createMember(s));
  }
  ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"type", "mat"}, {"sources", ids}}}}.dump()));
  const json r = ok("foundation_pressure");
  ASSERT_EQ(r.at("regions").size(), 1u) << r.dump().substr(0, 800);
  EXPECT_NEAR(r.at("regions")[0].at("area_m2").get<double>(), 6 * 3 + 3 * 2, 1e-6);
  EXPECT_NEAR(r.at("whole").at("width_x_m").get<double>(), 6, 1e-9);
  EXPECT_NEAR(r.at("whole").at("width_y_m").get<double>(), 5, 1e-9);
  EXPECT_NE(r.at("missing").dump().find("階（"), std::string::npos) << r.at("missing").dump();
}
