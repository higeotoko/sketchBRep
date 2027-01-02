// The third look at the ground, the contact pressure, the overturning and the foundation beams: a force left out, a value of another unit or
// a check not made must not be answered with 「参考値内」. The figures are my own, worked out apart from this program. All inputs are made up.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationBeam.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kTest = "計算テストの仮の値";
json value(const char* key, double v) { return {{key, v}, {"source", kTest}}; }

struct StructAudit2Found : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  static bool says(const json& list, const char* words) { return list.dump().find(words) != std::string::npos; }
  static json barsOf() {
    return {{"top", {{"bar", "D13"}, {"count", 2}}}, {"bottom", {{"bar", "D13"}, {"count", 2}}}, {"vertical", {{"bar", "D10"}, {"pitch", 200}, {"hook", true}}},
            {"slab", {{"bar", "D13"}, {"pitch", 200}}}, {"grade", "SD295A"}, {"concrete_fc", 21}, {"cover_stem", 40}, {"cover_base", 60}};
  }
  void ring(double w, double h) {
    json ids = json::array();
    const gp_Pnt p[] = {{0, 0, 540}, {w, 0, 540}, {w, h, 540}, {0, h, 540}};
    for (int i = 0; i < 4; ++i) {
      Modeler::MemberSpec s;
      s.start = p[i], s.end = p[(i + 1) % 4], s.section.width = s.section.depth = 120, s.up = gp::DZ(), s.anchor.up = 1, s.role = "sill", s.materialClass = "timber";
      const auto id = m.createMember(s);
      ASSERT_TRUE(id);
      ids.push_back(*id);
    }
    const json inputs = {{"type", "mat"}, {"sources", ids}, {"rebar", barsOf()}, {"passages_auto", false}};
    const auto made = m.generateFoundation(json{{"inputs", inputs}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  void wallAt(double y) {
    const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 40}, {"weight_kn", 60}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 7280}}, {"y", {0, 5460}}}}};
    const json wall = {{"id", "A"}, {"floor", "1"}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {1000, y}}, {"end", {2000, y}}, {"verified", true}, {"height_mm", 2800}};
    const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                               {"floors", json::array({floor})}, {"walls", json::array({wall})}}.dump());
    ASSERT_TRUE(set) << set.message();
  }
  json beams() {
    const FoundationBeamAnswers none;
    return json::parse(foundationBeamReport(m.document(), nullptr, &none));
  }
  static json pick(const json& list, const char* key, const std::string& want) {
    for (const auto& one : list)
      if (one.at(key) == want) return one;
    ADD_FAILURE() << want << " " << list.dump().substr(0, 1500);
    return json();
  }
  static double number(const json& of, const char* key) {
    if (of.is_object() && of.contains(key) && of.at(key).is_number()) return of.at(key).get<double>();
    ADD_FAILURE() << key << " " << of.dump().substr(0, 600);
    return std::nan("");
  }
  // Two storeys on a べた基礎 of 7280 x 5460 mm in three 区画, one 立上り of them with a 人通口.
  void house(const json& rebar = json::object()) {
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
    const std::string roof = ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    json loop = outline;
    loop.push_back({0, 0});
    ok("create_wall", {{"points", loop}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", loop}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    const json made = ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    json base = {{"frame", made.at("frame")}, {"type", "mat"}};
    if (!rebar.empty()) base["rebar"] = rebar;
    ok("generate_foundation", {{"inputs", base}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  // The house with its weights, the ground's values and both storeys' forces.
  void pressures() {
    house();
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}, {"floor_upper", {{"row", "floor_board"}}},
                                      {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kTest}}}}}});
    ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 0}, {"source", kTest}}}}}, {"heavy_snow", {{"is", false}, {"source", kTest}}}});
    ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"source", kTest}});
    json storeys = json::object();
    const json before = ok("foundation_pressure");  // kept: a range-for over a temporary's part would read what is gone
    for (const auto& s : before.at("storeys")) storeys[s.at("name").get<std::string>()] = {{"q_earthquake_kn", 30}, {"q_wind_x_kn", 20}, {"q_wind_y_kn", 20}, {"source", kTest}};
    ok("set_foundation_pressure", {{"concrete_unit", value("kn_m3", 24)}, {"qa_short", value("kn_m2", 100)}, {"storeys", storeys}, {"snow", value("kn", 30)},
                                   {"wind_lift", value("kn", 0)}, {"wind_low_x", value("kn", 0)}, {"wind_low_y", value("kn", 0)}});
  }
};
}  // namespace

// ---- The walls' feet ----
// A wall inside with no 立上り under it: its push and pull were in no beam, and the beams were 「参考値内」.
TEST_F(StructAudit2Found, AWallsEndOnNoBeamIsNotWithin) {
  ring(4000, 3000);
  wallAt(1500);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 1)}}}});
  json r = beams();
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(says(r.at("missing"), "端の下の基礎梁")) << r.at("missing").dump();
  // Looked at apart, and said so.
  ok("set_foundation_beams", {{"walls", {{"A", {{"plus_kn", 0}, {"minus_kn", 0}, {"source", kTest}}}}}});
  r = beams();
  EXPECT_FALSE(says(r.at("missing"), "端の下の基礎梁")) << r.at("missing").dump();
  EXPECT_EQ(r.at("status"), "within") << r.at("missing").dump();
}

// ---- The slab's shear ----
TEST_F(StructAudit2Found, TheSlabsShearByHand) {
  ring(4000, 3000);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  json s = beams().at("slabs")[0], shear = pick(s.at("checks"), "id", "shear");
  EXPECT_NEAR(number(shear, "value"), 0.5 * 10 * 3, 1e-9);
  EXPECT_NEAR(number(shear, "limit"), 7.0 / 8 * 66.5 * 0.7, 1e-9);  // one layer of bars, 66.5 mm to the nearer face's; fs of Fc 21 is 0.7
  // Bars enough for the bending; 45 kN/m of shear against 7/8 x 70.5 x 0.7 = 43.2: before, within.
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 30)}}}, {"slabs", {{"0,0/4000,3000", {{"bar", "D13"}, {"pitch", 50}, {"layers", 2}, {"source", kTest}}}}}});
  s = beams().at("slabs")[0], shear = pick(s.at("checks"), "id", "shear");
  EXPECT_EQ(pick(s.at("checks"), "id", "x_middle").at("status"), "within") << s.dump();
  EXPECT_NEAR(number(shear, "value"), 45, 1e-9);
  EXPECT_NEAR(number(shear, "limit"), 7.0 / 8 * 70.5 * 0.7, 1e-9);
  EXPECT_EQ(shear.at("status"), "over");
  EXPECT_EQ(s.at("status"), "over");
}

// ---- The beam's load ----
TEST_F(StructAudit2Found, NoLoadOnABeamIsNotWithin) {
  ring(4000, 3000);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 1)}}}, {"beams", {{"0,0/4000,0", {{"w_kn_m", 0}, {"source", kTest}}}}}});
  const json r = beams();
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(says(r.at("missing"), "等分布荷重")) << r.at("missing").dump();
}

// ---- The 人通口 ----
// α from the beam's greatest M and Q: where M is small α was 2, the concrete's shear strength twice too much.
TEST_F(StructAudit2Found, APassagesShearSpanIsTheBeams) {
  house(barsOf());
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 12)}}}});
  const std::string beamKey = "0,2730/3640,2730";
  const std::string key = pick(beams().at("beams"), "key", beamKey).at("openings").at(0).at("key");
  ok("set_foundation_beams", {{"openings", {{key, {{"depth_mm", 450}, {"width_mm", 300}, {"top", {{"bar", "D13"}, {"count", 3}}}, {"bottom", {{"bar", "D13"}, {"count", 3}}}, {"top_face_mm", 80}, {"bottom_face_mm", 80}, {"source", kTest}}}}}});
  const json b = pick(beams().at("beams"), "key", beamKey), shear = pick(b.at("openings").at(0).at("checks"), "id", "long_shear");
  const double most = std::max(number(pick(b.at("checks"), "id", "long_top"), "value"), number(pick(b.at("checks"), "id", "long_bottom"), "value")), q = number(pick(b.at("checks"), "id", "long_shear"), "value");
  const double alpha = std::clamp(4 / (most / (q * 0.370) + 1), 1.0, 2.0);
  EXPECT_LE(number(shear, "limit"), 300 * 7.0 / 8 * 370 * alpha * 0.7 / 1000 + 1e-6) << shear.dump();
}

// ---- The ground ----
TEST_F(StructAudit2Found, ALayerThatSankIsMissingUntilItIsLookedAt) {
  json rows = json::array();
  for (int i = 1; i <= 24; ++i) rows.push_back({{"depth_mm", 250 * i}, {"wsw_kn", 1.0}, {"half_turns", 10}});
  rows[4]["half_turns"] = 0, rows[4]["wsw_kn"] = 0.75;
  ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"survey_method", "スクリューウエイト貫入試験"}, {"source", kTest}, {"sws", {{"rows", rows}, {"base_depth_mm", 500}}}});
  json r = ok("ground_stress");
  EXPECT_EQ(r.at("ground").at("settlement"), "undecided");
  EXPECT_TRUE(says(r.at("missing"), "自沈層")) << r.at("missing").dump();
  ok("set_foundation_ground", {{"source", kTest}, {"settlement_review", {{"text", "沈下量を計算"}, {"source", kTest}}}});
  EXPECT_TRUE(ok("ground_stress").at("missing").empty());
}

TEST_F(StructAudit2Found, AnSwsValueWithoutItsTableSaysSo) {
  ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"survey_method", "スクリューウエイト貫入試験"}, {"source", kTest}});
  const json r = pick(ok("ground_stress").at("rows"), "item", "自沈層と沈下の検討");
  EXPECT_EQ(r.at("state"), "要確認");
}

// No way of the notice gives a short-term value over twice the long-term one: 1000 for 100.
TEST_F(StructAudit2Found, AShortTermValueOverTwiceTheLongIsNotUsed) {
  ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"source", kTest}});
  EXPECT_TRUE(ok("set_ground_stress", {{"ground", {{"given_short", value("kn_m2", 1000)}}}}).at("ground").at("short_kn_m2").is_null());
  EXPECT_EQ(ok("set_ground_stress", {{"ground", {{"given_short", value("kn_m2", 100)}}}}).at("ground").at("short_kn_m2"), 100);
}

// ---- The contact pressure and the overturning ----
TEST_F(StructAudit2Found, ValuesOfAnotherUnitAndNoForceAreNotWithin) {
  pressures();
  json r = ok("foundation_pressure");
  ASSERT_EQ(r.at("status"), "within") << r.at("missing").dump();
  ok("set_foundation_pressure", {{"qa_short", value("kn_m2", 1000)}});
  r = ok("foundation_pressure");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(says(r.at("missing"), "2 倍を超えています")) << r.at("missing").dump();
  ok("set_foundation_pressure", {{"qa_short", value("kn_m2", 100)}});

  const std::string first = r.at("storeys")[0].at("name");
  ok("set_foundation_pressure", {{"storeys", {{first, {{"q_earthquake_kn", 0}, {"q_wind_x_kn", 20}, {"q_wind_y_kn", 20}, {"source", kTest}}}}}});
  r = ok("foundation_pressure");
  EXPECT_EQ(r.at("overturning")[0].at("status"), "not_evaluated");
  EXPECT_TRUE(says(r.at("missing"), "力の無い階はありません")) << r.at("missing").dump();
}

// The gables' triangles over walls drawn to the eaves only: as heavy here as in the 地震力.
TEST_F(StructAudit2Found, TheWallsUnderTheRoofAreWeighedAsTheSeismicLoadDoes) {
  pressures();
  const json r = ok("foundation_pressure");
  std::vector<SeismicStorey> storeys;
  for (const auto& s : r.at("storeys")) storeys.push_back({s.at("name"), s.at("name"), s.at("elevation_mm"), 7.28 * 5.46});
  const auto sum = [](const json& list, const char* key) {
    double kn = 0;
    for (const auto& p : list)
      if (p.at("name").get<std::string>().find("描いていない妻") != std::string::npos) kn += p.at(key).get<double>();
    return kn;
  };
  double there = 0;
  const json table = json::parse(seismicStoreyLoads(m.document(), storeys));
  for (const auto& s : table.at("storeys")) there += sum(s.at("parts"), "kn");
  EXPECT_GT(there, 0) << table.dump().substr(0, 1500);
  for (const char* key : {"long_kn", "seismic_kn", "dead_kn"}) EXPECT_NEAR(sum(r.at("weights"), key), there, 0.002) << key;
}

// S = 3 is the load of a square metre, not of the roof (54 m2 and more).
TEST_F(StructAudit2Found, SnowOfASquareMetreIsNotTheRoofs) {
  pressures();
  ok("set_seismic_inputs", {{"heavy_snow", {{"is", true}, {"source", kTest}}}});
  ok("set_foundation_pressure", {{"snow", value("kn", 3)}});
  json r = ok("foundation_pressure");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(says(r.at("missing"), "多雪区域には小さすぎます")) << r.at("missing").dump();
  ok("set_foundation_pressure", {{"snow", value("kn", 180)}});
  EXPECT_FALSE(says(ok("foundation_pressure").at("missing"), "多雪区域には小さすぎます"));
}

// Lane structfig1: 令第82条の表: outside a 多雪区域 S is in the short term only, G + P + S against the ground's short-term value.
TEST_F(StructAudit2Found, TheSnowsShortTermPressesOnTheGround) {
  pressures();
  const json r = ok("foundation_pressure");
  const auto long_ = [](const json& of, std::size_t i) { return of.at("regions")[i].at("pressure_kn_m2").get<double>(); };
  ASSERT_EQ(r.at("snow").at("status"), "within") << r.at("missing").dump();
  EXPECT_DOUBLE_EQ(r.at("snow").at("snow_kn").get<double>(), 30);
  double snow = 0;
  for (std::size_t i = 0; i < r.at("regions").size(); ++i) {
    const json s = r.at("snow").at("regions")[i];
    EXPECT_NEAR(number(s, "pressure_kn_m2"), long_(r, i) + number(s, "snow_kn") / r.at("regions")[i].at("base_m2").get<double>(), 1e-6);
    EXPECT_NEAR(number(s, "effective_kn_m2") - r.at("regions")[i].at("effective_kn_m2").get<double>(), 100 - 50, 1e-6);
    snow += number(s, "snow_kn");
  }
  EXPECT_NEAR(snow, 30, 1e-6);
  EXPECT_NEAR(number(r.at("snow").at("whole"), "total_kn"), number(r.at("whole_long"), "total_kn") + 30, 1e-6);
  // Without S typed: none of it was in the long term; the depth is asked for, then 30 cm x 20 N over the roof's plan.
  ok("set_foundation_pressure", {{"snow", nullptr}});
  json w = ok("foundation_pressure");
  for (std::size_t i = 0; i < r.at("regions").size(); ++i) EXPECT_NEAR(long_(w, i), long_(r, i), 1e-9);
  EXPECT_EQ(w.at("snow").at("status"), "not_evaluated");
  EXPECT_EQ(w.at("status"), "not_evaluated");
  EXPECT_TRUE(says(w.at("missing"), "積雪時の短期")) << w.at("missing").dump();
  ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", kTest}}}});
  w = ok("foundation_pressure");
  EXPECT_EQ(w.at("snow").at("status"), "within") << w.at("missing").dump();
  EXPECT_GT(w.at("snow").at("snow_kn").get<double>(), 0.6 * 7.28 * 5.46);  // the roof's plan is over the house's
  // Over: the short-term value just under what presses.
  double most = 0;
  for (const auto& s : w.at("snow").at("regions")) most = std::max(most, number(s, "pressure_kn_m2") + 100 - number(s, "effective_kn_m2"));
  ok("set_foundation_pressure", {{"qa_short", value("kn_m2", most - 0.01)}});
  EXPECT_EQ(ok("foundation_pressure").at("snow").at("status"), "over");
}

// 250 kN on one corner: every 区画's mean is within, the corner of the whole base is not.
TEST_F(StructAudit2Found, AWeightOnOneCornerIsNotHiddenByTheMeans) {
  pressures();
  ok("set_foundation_pressure", {{"extras", json::array({json{{"name", "重い物"}, {"kn", 250}, {"at", {600, 600}}, {"source", kTest}}})}});
  const json r = ok("foundation_pressure"), whole = r.at("whole_long");
  for (const auto& region : r.at("regions")) EXPECT_EQ(region.at("status"), "within") << region.dump();
  double kn = 24 * r.at("whole").at("concrete_m3").get<double>();
  for (const auto& w : r.at("weights")) kn += w.at("long_kn").get<double>();
  const double x = std::abs(number(whole, "offset_x_m")), y = std::abs(number(whole, "offset_y_m"));
  EXPECT_NEAR(number(whole, "total_kn"), kn, 1e-6);
  ASSERT_LT(x, 7.28 / 6);
  ASSERT_LT(y, 5.46 / 6);
  EXPECT_GT(x, 0.5);
  EXPECT_NEAR(number(whole, "pressure_kn_m2"), (1 + 6 * x / 7.28) * (1 + 6 * y / 5.46) * kn / (7.28 * 5.46), 1e-6);
  EXPECT_EQ(whole.at("status"), "over");
  EXPECT_EQ(r.at("status"), "over");
  EXPECT_TRUE(says(r.at("missing"), "底盤全体の偏り")) << r.at("missing").dump();  // so that no reader of the 区画 alone calls it within
  // The short term: the corner the two offsets press, beside the end's own.
  for (const auto& o : r.at("overturning")) EXPECT_GT(number(o, "corner_kn_m2"), 1.05 * number(o, "pressure_kn_m2")) << o.dump();
}

// Whether it is a 多雪区域 not known: before, a note, and within.
TEST_F(StructAudit2Found, NotKnowingTheSnowIsNotWithin) {
  pressures();
  EXPECT_EQ(ok("foundation_pressure").at("status"), "within");
  ok("set_seismic_inputs", {{"heavy_snow", nullptr}});
  ok("set_foundation_pressure", {{"snow", nullptr}});  // (an S of the person's own is taken as a 多雪区域's while it is not known)
  const json r = ok("foundation_pressure");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(says(r.at("missing"), "多雪区域")) << r.at("missing").dump();
}

// ---- The overturning's pressure on the beams and the slab ----
// Long term 10; the corner's 18, 9 over the mean: 10 + 9 = 19 is the greater. The wall's own strength 0: only the ground pushes.
TEST_F(StructAudit2Found, TheOverturningsPressureIsInTheShortTerm) {
  ring(4000, 3000);
  wallAt(0);
  const auto wallKn = [&](double kn) { ok("set_foundation_beams", {{"walls", {{"A", {{"plus_kn", kn}, {"minus_kn", kn}, {"source", kTest}}}}}}); };
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  wallKn(0);
  FoundationBeamAnswers a;
  a.linked = true;
  const auto read = [&] { return json::parse(foundationBeamReport(m.document(), nullptr, &a)); };
  // The chapter before has none: 未評価, not as the long term.
  json r = read(), slab = r.at("slabs")[0], b = pick(r.at("beams"), "key", "0,0/4000,0");
  EXPECT_TRUE(says(r.at("missing"), "短期の端の接地圧")) << r.at("missing").dump();
  EXPECT_EQ(pick(slab.at("checks"), "id", "short_shear").at("status"), "not_evaluated");
  EXPECT_EQ(pick(b.at("checks"), "id", "short_top").at("status"), "not_evaluated");
  EXPECT_NE(pick(b.at("checks"), "id", "long_top").at("status"), "not_evaluated");

  a.shortNetKnM2 = 18, a.shortRiseKnM2 = 9;
  r = read(), slab = r.at("slabs")[0], b = pick(r.at("beams"), "key", "0,0/4000,0");
  EXPECT_FALSE(says(r.at("missing"), "短期の端の接地圧")) << r.at("missing").dump();
  EXPECT_NEAR(number(pick(slab.at("checks"), "id", "short_shear"), "value"), 0.5 * 19 * 3, 1e-9);
  EXPECT_NEAR(number(pick(slab.at("checks"), "id", "short_shear"), "limit"), 7.0 / 8 * 66.5 * 1.4, 1e-9);
  const json slabLong = pick(slab.at("checks"), "id", "x_middle"), slabShort = pick(slab.at("checks"), "id", "short_x_middle");
  EXPECT_NEAR(number(slabShort, "value"), 1.9 * number(slabLong, "value"), 1e-9);
  EXPECT_NEAR(number(slabShort, "limit"), 1.5 * number(slabLong, "limit"), 1e-9);
  for (const char* id : {"_shear", "_top", "_bottom"})
    EXPECT_NEAR(number(pick(b.at("checks"), "id", std::string("short") + id), "value"), 1.9 * number(pick(b.at("checks"), "id", std::string("long") + id), "value"), 1e-6) << id;
  // The wall's feet come on top of it.
  const double alone = number(pick(b.at("checks"), "id", "short_top"), "value"), below = number(pick(b.at("checks"), "id", "short_bottom"), "value");
  wallKn(4.9);
  b = pick(read().at("beams"), "key", "0,0/4000,0");
  EXPECT_GT(number(pick(b.at("checks"), "id", "short_top"), "value"), alone + 1);
  EXPECT_GE(number(pick(b.at("checks"), "id", "short_bottom"), "value"), below - 1e-9);  // (one span: the ground's own is the greatest at its ends, where the feet give none)

  // A slab within in the long term, over in the short.
  a.shortNetKnM2 = 90, a.shortRiseKnM2 = 80;
  slab = read().at("slabs")[0];
  EXPECT_EQ(pick(slab.at("checks"), "id", "shear").at("status"), "within");
  EXPECT_EQ(pick(slab.at("checks"), "id", "short_shear").at("status"), "over");
  EXPECT_EQ(slab.at("status"), "over");

  // The person's own value stands in the chapter's place only where that has none.
  a.shortNetKnM2 = 18, a.shortRiseKnM2 = 9;
  ok("set_foundation_beams", {{"short_pressure", value("kn_m2", 25)}});
  r = read();
  EXPECT_NEAR(number(r.at("slabs")[0], "short_pressure_kn_m2"), 19, 1e-9);
  EXPECT_TRUE(says(r.at("notes"), "短期の端の接地圧")) << r.at("notes").dump();
  a.shortNetKnM2.reset(), a.shortRiseKnM2.reset();
  EXPECT_NEAR(number(read().at("slabs")[0], "short_pressure_kn_m2"), 25, 1e-9);
  ok("set_foundation_beams", {{"short_pressure", value("kn_m2", 19)}});
  EXPECT_NEAR(number(pick(read().at("slabs")[0].at("checks"), "id", "short_shear"), "value"), 0.5 * 19 * 3, 1e-9);
}

// Through the chain: the four pushes' worst corner, less the slab's own weight; and the book tells the whole base's tilt.
TEST_F(StructAudit2Found, TheChainHandsTheCornersPressureOn) {
  const test::LinkCall call = [this](const std::string& command, json args) { return ok(command, args); };
  test::linkHouse(m, call);
  test::linkLoads(call);
  ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"source", kTest}});
  ok("set_foundation_pressure", {{"concrete_unit", value("kn_m3", 24)}, {"qa_short", value("kn_m2", 100)}});
  const json pressure = json::parse(chainAnswer(m.document(), "pressure")), beamsThere = json::parse(chainAnswer(m.document(), "foundation_beams"));
  ASSERT_TRUE(pressure.at("missing").empty()) << pressure.at("missing").dump();
  double self = 1e9, corner = 0, rise = 0;
  for (const auto& r : pressure.at("regions")) self = std::min(self, 50 - number(r, "effective_kn_m2"));
  for (const auto& o : pressure.at("overturning")) corner = std::max(corner, number(o, "corner_kn_m2")), rise = std::max(rise, number(o, "rise_kn_m2"));
  ASSERT_EQ(beamsThere.at("slabs").size(), pressure.at("regions").size());
  for (const auto& s : beamsThere.at("slabs")) {
    const double sigma = number(s, "pressure_kn_m2");
    EXPECT_NEAR(number(s, "short_pressure_kn_m2"), std::max({sigma, corner - self, sigma + rise}), 1e-6);
    EXPECT_GT(number(s, "short_pressure_kn_m2"), 1.2 * sigma);
  }
  // Each 区画 and the tilt, in the long term and with the snow, and the four pushes.
  const json chapter = pick(ok("structural_checks").at("chapters"), "id", "pressure");
  EXPECT_EQ(chapter.at("counts").at("以内").get<int>(), 2 * (static_cast<int>(pressure.at("regions").size()) + 1) + 4) << chapter.dump();
}
