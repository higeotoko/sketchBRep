// Lane ground2 (docs/lanes/ground2.md): the allowable stresses of the ground (令93条・平13国交告1113号 第2), the rebar (令90条・平12建告2464号)
// and the concrete (令91条・平12建告1450号), and the contact pressure compared with the ground's. The expected figures are worked out by
// hand from the text of the law; the soil and the weights are made up for these tests.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/GroundStress.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr const char* kSource = "テスト用の仮の資料（架空の数値）";
struct Ground2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& c, json a = json::object()) { return json::parse(api.execute(json{{"command", c}, {"args", a}}.dump())); }
  json ok(const std::string& c, json a = json::object()) {
    const json r = run(c, a);
    EXPECT_TRUE(r.value("ok", false)) << c << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  std::string refused(const json& a) {
    const std::string before = serializeDocument(m.document());
    const json r = run("set_ground_stress", a);
    EXPECT_FALSE(r.value("ok", true)) << a.dump();
    EXPECT_EQ(serializeDocument(m.document()), before);
    return r.dump();
  }
  json method(const json& report, const std::string& id) {
    for (const auto& x : report.at("ground").at("methods"))
      if (x.at("id") == id) return x;
    return json();
  }
  json row(const json& report, const std::string& part, const std::string& item) {
    for (const auto& x : report.at("rows"))
      if (x.at("part") == part && x.at("item") == item) return x;
    return json();
  }
  json soil(double c, double phi, double b, double l, double theta = 0, const char* shape = "other") {
    return {{"c_kn_m2", c}, {"phi_deg", phi}, {"gamma1_kn_m3", 16}, {"gamma2_kn_m3", 18}, {"df_m", 0.5}, {"b_m", b}, {"l_m", l}, {"shape", shape},
            {"theta_long_deg", 0}, {"theta_short_deg", theta}, {"source", kSource}};
  }
  json soilReport(const json& test) { return method(ok("set_ground_stress", {{"ground", {{"soil_test", test}}}}), "soil_test"); }
  // The 12 readings of 25 cm to 3 m, each `na` half turns under 1 kN; the base at 0.5 m.
  void sws(int na, double w = 1.0) {
    json rows = json::array();
    for (int i = 1; i <= 24; ++i) rows.push_back({{"depth_mm", 250 * i}, {"wsw_kn", w}, {"half_turns", na}});
    ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"source", kSource}, {"sws", {{"rows", rows}, {"base_depth_mm", 500}}}});
  }
  // A ring of sills 3 m x 2 m and the foundation under it.
  void foundation(json inputs) {
    json ids = json::array();
    const gp_Pnt p[] = {{0, 0, 540}, {3000, 0, 540}, {3000, 2000, 540}, {0, 2000, 540}};
    for (int i = 0; i < 4; ++i) {
      Modeler::MemberSpec s;
      s.start = p[i], s.end = p[(i + 1) % 4];
      s.section.width = s.section.depth = 120, s.up = gp::DZ(), s.anchor.up = 1, s.role = "sill", s.materialClass = "timber";
      const auto id = m.createMember(s);
      ASSERT_TRUE(id);
      ids.push_back(*id);
    }
    inputs["sources"] = ids;
    const auto made = m.generateFoundation(json{{"inputs", inputs}}.dump());
    ASSERT_TRUE(made) << made.error();
    if (json::parse(*made).value("preview", false)) FAIL() << "a preview only";
  }
};
}  // namespace

// ---- 令93条の表 ----
TEST_F(Ground2, TheTableOfArticle93LongAndShort) {
  const std::vector<std::pair<std::string, double>> rows = {{"bedrock", 1000}, {"cemented_sand", 500}, {"mudstone", 300}, {"dense_gravel", 300},
                                                            {"dense_sand", 200}, {"stiff_clay", 100}, {"clay", 20}, {"stiff_loam", 100}, {"loam", 50}};
  for (const auto& [id, q] : rows) {
    const json t = method(ok("set_ground_stress", {{"ground", {{"table", {{"row", id}, {"source", kSource}}}}}}), "table");
    EXPECT_EQ(t.at("long_kn_m2"), q) << id;
    EXPECT_EQ(t.at("short_kn_m2"), 2 * q) << id;
  }
}
TEST_F(Ground2, TheSandRowNeedsTheLiquefactionAnswered) {
  const json table = {{"row", "sand"}, {"source", kSource}};
  EXPECT_EQ(method(ok("set_ground_stress", {{"ground", {{"table", table}}}}), "table").at("status"), "undecided");
  EXPECT_EQ(method(ok("set_ground_stress", {{"ground", {{"liquefaction", "possible"}, {"liquefaction_source", kSource}}}}), "table").at("status"), "undecided");
  const json t = method(ok("set_ground_stress", {{"ground", {{"liquefaction", "none"}, {"liquefaction_source", kSource}}}}), "table");
  EXPECT_EQ(t.at("status"), "ok");
  EXPECT_EQ(t.at("long_kn_m2"), 50);
}

// ---- 告示1113号 第2 (1)項 ----
TEST_F(Ground2, TheBearingFormulaByHand) {
  // φ 20: Nc 14.8, Nγ 2.9, Nq 6.4; B/L = 0.2: α 1.04, β 0.46.
  const double sum = 1.04 * 10 * 14.8 + 0.46 * 16 * 2 * 2.9 + 18 * 0.5 * 6.4;
  const json s = soilReport(soil(10, 20, 2, 10));
  EXPECT_NEAR(s.at("long_kn_m2").get<double>(), sum / 3, 1e-9);
  EXPECT_NEAR(s.at("short_kn_m2").get<double>(), 2 * sum / 3, 1e-9);
  // φ 22.5 is half way between 20 and 25.
  const json h = soilReport(soil(10, 22.5, 2, 10));
  EXPECT_NEAR(h.at("steps").at("nc").get<double>(), 17.75, 1e-9);
  EXPECT_NEAR(h.at("steps").at("ngamma").get<double>(), 4.85, 1e-9);
  EXPECT_NEAR(h.at("steps").at("nq").get<double>(), 8.55, 1e-9);
  // 40° and over; a circle's α and β, without L.
  json c = soil(0, 45, 1, 1, 0, "circle");
  c.erase("l_m");
  EXPECT_NEAR(soilReport(c).at("long_kn_m2").get<double>(), (0.3 * 16 * 1 * 93.7 + 18 * 0.5 * 64.2) / 3, 1e-9);
}
TEST_F(Ground2, TheLoadsInclination) {
  // θ 10 of φ 20: ic = iq = (1 - 10/90)^2, iγ = (1 - 10/20)^2.
  const double i = std::pow(80.0 / 90, 2);
  EXPECT_NEAR(soilReport(soil(10, 20, 2, 10, 10)).at("short_kn_m2").get<double>(),
              2.0 / 3 * (i * 1.04 * 10 * 14.8 + 0.25 * 0.46 * 16 * 2 * 2.9 + i * 18 * 0.5 * 6.4), 1e-9);
  // θ over φ counts as φ: iγ 0, ic = iq by φ.
  const double at = std::pow(70.0 / 90, 2);
  EXPECT_NEAR(soilReport(soil(10, 20, 2, 10, 30)).at("short_kn_m2").get<double>(), 2.0 / 3 * at * (1.04 * 10 * 14.8 + 18 * 0.5 * 6.4), 1e-9);
  // φ 0 (clay): no division by zero.
  EXPECT_NEAR(soilReport(soil(30, 0, 2, 10, 5)).at("short_kn_m2").get<double>(), 2.0 / 3 * (1.04 * 30 * 5.1 + 18 * 0.5 * 1.0), 1e-9);
}
TEST_F(Ground2, AMissingSoilValueIsNamedAndNothingIsComputed) {
  json s = soil(10, 20, 2, 10);
  s.erase("gamma1_kn_m3"), s.erase("c_kn_m2");
  const json r = soilReport(s);
  EXPECT_EQ(r.at("status"), "undecided");
  EXPECT_TRUE(r.at("long_kn_m2").is_null());
  EXPECT_NE(r.at("text").get<std::string>().find("C・γ1"), std::string::npos) << r;
  json noAngle = soil(10, 20, 2, 10);
  noAngle.erase("theta_short_deg");
  EXPECT_TRUE(soilReport(noAngle).at("short_kn_m2").is_null());
  EXPECT_FALSE(soilReport(noAngle).at("long_kn_m2").is_null());
}

// ---- (2)項・(3)項 ----
TEST_F(Ground2, ThePlateTestAndTheSwsLongAndShort) {
  json p = {{"yield_kn_m2", 200}, {"ultimate_kn_m2", 270}, {"soil", "clay"}, {"gamma2_kn_m3", 18}, {"df_m", 0.5}, {"source", kSource}};
  json r = method(ok("set_ground_stress", {{"ground", {{"plate_test", p}}}}), "plate_test");  // qt = min(100, 90); 3·18·0.5/3 = 9
  EXPECT_NEAR(r.at("long_kn_m2").get<double>(), 99, 1e-9);
  EXPECT_NEAR(r.at("short_kn_m2").get<double>(), 189, 1e-9);  // not twice the long one
  p.erase("yield_kn_m2");
  EXPECT_EQ(method(ok("set_ground_stress", {{"ground", {{"plate_test", p}}}}), "plate_test").at("status"), "undecided");
  sws(20);  // 80 half turns a metre
  r = method(ok("ground_stress"), "sws");
  EXPECT_NEAR(r.at("long_kn_m2").get<double>(), 30 + 0.6 * 80, 1e-9);
  EXPECT_NEAR(r.at("short_kn_m2").get<double>(), 60 + 1.2 * 80, 1e-9);
}

// ---- Which value is used ----
TEST_F(Ground2, TheGivenValueFirstThenTheOnlyOneNeverAGuessBetweenTwo) {
  EXPECT_TRUE(ok("ground_stress").at("ground").at("used").is_null());
  json r = ok("set_ground_stress", {{"ground", {{"table", {{"row", "loam"}, {"source", kSource}}}}}});
  EXPECT_EQ(r.at("ground").at("used"), "table");
  sws(20);
  r = ok("ground_stress");
  EXPECT_TRUE(r.at("ground").at("used").is_null());
  EXPECT_EQ(row(r, "地盤", "比べる許容応力度").at("state"), "要確認");
  EXPECT_EQ(ok("set_ground_stress", {{"ground", {{"use", "sws"}}}}).at("ground").at("used"), "sws");  // the table's group is kept
  EXPECT_FALSE(ok("ground_stress").at("inputs").at("ground").at("table").is_null());
  ok("set_ground_stress", {{"ground", {{"use", ""}}}});
  ok("set_foundation_ground", {{"allowable_kn_m2", 45}, {"source", kSource}});
  r = ok("ground_stress");
  EXPECT_EQ(r.at("ground").at("used"), "given");
  EXPECT_EQ(r.at("ground").at("long_kn_m2"), 45);
  EXPECT_TRUE(r.at("ground").at("short_kn_m2").is_null());  // not made up as twice the long one
  r = ok("set_ground_stress", {{"ground", {{"given_short", {{"kn_m2", 90}, {"source", kSource}}}}}});
  EXPECT_EQ(r.at("ground").at("short_kn_m2"), 90);
}
TEST_F(Ground2, ImprovedGroundTakesOnlyItsOwnValue) {
  ok("set_ground_stress", {{"ground", {{"table", {{"row", "loam"}, {"source", kSource}}}}}});
  ok("set_foundation_ground", {{"improvement", "柱状改良"}, {"source", kSource}});
  EXPECT_TRUE(ok("ground_stress").at("ground").at("used").is_null());
  ok("set_foundation_ground", {{"improvement", "柱状改良"}, {"allowable_kn_m2", 50}, {"source", kSource}});
  EXPECT_EQ(ok("ground_stress").at("ground").at("used"), "given");
}
TEST_F(Ground2, ASunkenLayerAsksForTheSettlement) {
  sws(0, 0.75);
  json r = ok("ground_stress");
  EXPECT_EQ(r.at("ground").at("settlement"), "undecided");
  ok("set_foundation_ground", {{"source", kSource}, {"settlement_review", {{"text", "沈下量を計算"}, {"source", kSource}}}});
  EXPECT_EQ(ok("ground_stress").at("ground").at("settlement"), "recorded");
  sws(20);
  EXPECT_EQ(ok("ground_stress").at("ground").at("settlement"), "not_needed");
  // Liquefiable ground without a SWS table: whether a layer sank is not known.
  ok("set_foundation_ground", {{"allowable_kn_m2", 45}, {"source", kSource}, {"sws", json::object()}, {"settlement_review", json::object()}});
  EXPECT_EQ(ok("set_ground_stress", {{"ground", {{"liquefaction", "possible"}, {"liquefaction_source", kSource}}}}).at("ground").at("settlement"), "undecided");
}

// ---- 令90条 表二・告示2464号 ----
TEST_F(Ground2, TheRebarsAllowableStresses) {
  const auto grade = [&](const std::string& g) { return ok("set_ground_stress", {{"rebar", {{"grade", g}, {"source", kSource}}}}).at("rebar"); };
  json r = grade("SD295A");
  EXPECT_EQ(r.at("f_n_mm2"), 295);
  EXPECT_NEAR(r.at("rows").at(0).at("long").at("tension").get<double>(), 295 / 1.5, 1e-9);
  EXPECT_NEAR(r.at("rows").at(0).at("long").at("shear_reinforcement").get<double>(), 195, 1e-9);
  EXPECT_NEAR(r.at("rows").at(1).at("long").at("tension").get<double>(), 195, 1e-9);  // over 28 mm
  EXPECT_EQ(r.at("rows").at(0).at("short").at("tension"), 295);
  r = grade("SD345");
  EXPECT_NEAR(r.at("rows").at(0).at("long").at("compression").get<double>(), 215, 1e-9);  // 230 → 215
  EXPECT_EQ(r.at("rows").at(0).at("short").at("shear_reinforcement"), 345);
  EXPECT_NEAR(grade("SR295").at("rows").at(0).at("long").at("tension").get<double>(), 155, 1e-9);
  EXPECT_NEAR(grade("SR235").at("rows").at(0).at("long").at("shear_reinforcement").get<double>(), 235 / 1.5, 1e-9);
  r = grade("溶接金網");
  EXPECT_TRUE(r.at("rows").at(0).at("long").at("compression").is_null());
  EXPECT_NEAR(r.at("rows").at(0).at("long").at("shear_reinforcement").get<double>(), 295 / 1.5, 1e-9);  // no cap in the table
}
TEST_F(Ground2, AGradeTheNoticeDoesNotNameIsNotEvaluated) {
  // (SD295 is worked out as 295: docs/406 その 41, test_decided1.cpp)
  const json r = ok("set_ground_stress", {{"rebar", {{"grade", "SD490"}, {"source", kSource}}}});
  EXPECT_TRUE(r.at("rebar").at("f_n_mm2").is_null());
  EXPECT_EQ(row(r, "鉄筋", "種類").at("state"), "未評価");
  EXPECT_NE(row(r, "鉄筋", "種類").at("value").get<std::string>().find("SD295A"), std::string::npos);
}

// ---- 令91条・告示1450号 ----
TEST_F(Ground2, TheConcretesAllowableStresses) {
  const auto fc = [&](json c) {
    c["source"] = kSource;
    return ok("set_ground_stress", {{"concrete", c}}).at("concrete");
  };
  json c = fc({{"fc_n_mm2", 21}});
  EXPECT_NEAR(c.at("compression").at("long").get<double>(), 7, 1e-9);
  EXPECT_NEAR(c.at("compression").at("short").get<double>(), 14, 1e-9);
  EXPECT_NEAR(c.at("tension").at("long").get<double>(), 0.7, 1e-9);
  EXPECT_NEAR(c.at("shear").at("long").get<double>(), 0.7, 1e-9);  // F/30, the cell it shares with the tension
  EXPECT_NEAR(c.at("bond_round").at("long").get<double>(), 0.7, 1e-9);
  EXPECT_NEAR(c.at("bond_deformed_beam_top").at("long").get<double>(), 1.4, 1e-9);
  EXPECT_NEAR(c.at("bond_deformed_other").at("long").get<double>(), 2.1, 1e-9);
  c = fc({{"fc_n_mm2", 18}});
  EXPECT_NEAR(c.at("shear").at("long").get<double>(), 0.6, 1e-9);
  EXPECT_NEAR(c.at("bond_round").at("long").get<double>(), 0.7, 1e-9);
  c = fc({{"fc_n_mm2", 24}});
  EXPECT_NEAR(c.at("shear").at("long").get<double>(), 0.73, 1e-9);
  EXPECT_NEAR(c.at("shear").at("short").get<double>(), 1.46, 1e-9);
  EXPECT_NEAR(c.at("bond_deformed_beam_top").at("long").get<double>(), 1.54, 1e-9);
  EXPECT_NEAR(c.at("bond_deformed_other").at("long").get<double>(), 2.31, 1e-9);
  EXPECT_NEAR(fc({{"fc_n_mm2", 24}, {"fc_cap_n_mm2", 21}}).at("compression").at("long").get<double>(), 7, 1e-9);
  EXPECT_NEAR(fc({{"fc_n_mm2", 18}, {"lightweight", true}}).at("bond_round").at("long").get<double>(), 0.6, 1e-9);
}

// ---- 接地圧 ----
TEST_F(Ground2, TheMatsContactPressureAgainstTheGround) {
  foundation({{"type", "mat"}});
  ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"source", kSource}});
  json r = ok("ground_stress");
  // The edge footing (300 wide on the 3000 x 2000 centre line) is the outermost: 3.3 x 2.3.
  EXPECT_NEAR(r.at("contact").at("area_m2").get<double>(), 3.3 * 2.3, 1e-6);
  EXPECT_TRUE(r.at("contact").at("long").is_null());
  EXPECT_EQ(row(r, "接地圧", "全体の平均（長期）").at("state"), "未入力");
  // The weight of the building alone makes no sum: the foundation's own is named.
  r = ok("set_ground_stress", {{"loads", {{"building_long_kn", 60}, {"source", kSource}}}});
  EXPECT_NE(row(r, "接地圧", "全体の平均（長期）").at("value").get<std::string>().find("基礎の重さ"), std::string::npos);
  r = ok("set_ground_stress", {{"loads", {{"building_long_kn", 60}, {"building_short_kn", 80}, {"foundation_kn", 40}, {"source", kSource}}}});
  EXPECT_NEAR(r.at("contact").at("long").at("pressure_kn_m2").get<double>(), 100 / 7.59, 1e-6);
  EXPECT_EQ(r.at("contact").at("long").at("state"), "参考値内");
  EXPECT_EQ(r.at("contact").at("short").at("state"), "未入力");  // the short-term value is not given
  r = ok("set_ground_stress", {{"loads", {{"building_long_kn", 260}, {"concrete_unit_kn_m3", 24}, {"source", kSource}}}});
  EXPECT_EQ(r.at("contact").at("long").at("state"), "参考値を超える");
  EXPECT_NEAR(r.at("contact").at("long").at("total_kn").get<double>(), 260 + 24 * r.at("contact").at("concrete_volume_m3").get<double>(), 1e-6);
}
TEST_F(Ground2, TheStripsFootingsAreCountedOnceWhereTheyMeet) {
  foundation({{"type", "strip"}, {"footing_width", 450}});
  ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"source", kSource}});
  json r = ok("set_ground_stress", {{"loads", {{"building_long_kn", 60}, {"foundation_kn", 40}, {"source", kSource}}}});
  EXPECT_NEAR(r.at("contact").at("area_m2").get<double>(), 3.45 * 2.45 - 2.55 * 1.55, 1e-6);
  EXPECT_NE(row(r, "接地圧", "全体の平均（長期）").at("value").get<std::string>().find("土の重さ"), std::string::npos);
  r = ok("set_ground_stress", {{"loads", {{"building_long_kn", 60}, {"foundation_kn", 40}, {"soil_kn", 10}, {"source", kSource}}}});
  EXPECT_NEAR(r.at("contact").at("long").at("pressure_kn_m2").get<double>(), 110 / 4.5, 1e-6);
}
TEST_F(Ground2, APartOfTheFoundationAndTheHandedWeight) {
  ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"source", kSource}});
  json parts = json::array({{{"name", "X1 通り 1 m"}, {"area_m2", 0.45}, {"long_kn", 18}, {"source", kSource}}});
  json r = ok("set_ground_stress", {{"loads", {{"parts", parts}}}});
  EXPECT_NEAR(r.at("contact").at("parts").at(0).at("long").at("pressure_kn_m2").get<double>(), 40, 1e-9);
  EXPECT_NEAR(r.at("contact").at("parts").at(0).at("long").at("ratio").get<double>(), 0.8, 1e-9);
  foundation({{"type", "mat"}});
  ok("set_ground_stress", {{"loads", {{"foundation_kn", 40}, {"source", kSource}}}});
  BuildingWeight weight{70.0, std::nullopt, "地震のレーンの答え"};
  r = json::parse(groundStressReport(m.document(), nullptr, nullptr, &weight));
  EXPECT_NEAR(r.at("contact").at("long").at("total_kn").get<double>(), 110, 1e-9);
  ok("set_ground_stress", {{"loads", {{"building_long_kn", 60}, {"foundation_kn", 40}, {"source", kSource}}}});  // the person's own first
  r = json::parse(groundStressReport(m.document(), nullptr, nullptr, &weight));
  EXPECT_NEAR(r.at("contact").at("long").at("total_kn").get<double>(), 100, 1e-9);
}

TEST_F(Ground2, AFoundationOnPilesIsNotCompared) {
  json at = json::array({json::array({0, 0}), json::array({3000, 0})});
  foundation({{"type", "mat"}, {"piles", {{"spec", json::object()}, {"at", at}}}});
  ok("set_foundation_ground", {{"allowable_kn_m2", 30}, {"source", kSource}});
  const json r = ok("set_ground_stress", {{"loads", {{"building_long_kn", 60}, {"foundation_kn", 40}, {"source", kSource}}}});
  EXPECT_EQ(row(r, "接地圧", "全体の平均（長期）").at("state"), "対象外");
}
TEST_F(Ground2, TheModelsOwnRebarAndConcreteStandInWhereNoneIsGiven) {
  foundation({{"type", "mat"}, {"rebar", {{"grade", "SD295A"}, {"concrete_fc", 24}, {"source", kSource}}}});
  json r = ok("ground_stress");
  EXPECT_EQ(r.at("rebar").at("f_n_mm2"), 295);
  EXPECT_EQ(r.at("concrete").at("f_n_mm2"), 24);
  r = ok("set_ground_stress", {{"concrete", {{"fc_n_mm2", 21}, {"source", kSource}}}});
  EXPECT_EQ(r.at("concrete").at("f_n_mm2"), 21);
}

// ---- The input ----
TEST_F(Ground2, WhatCannotBeTakenIsRefusedWithWords) {
  EXPECT_NE(refused({{"ground", {{"table", {{"row", "loam"}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"ground", {{"table", {{"row", "rock"}, {"source", "x"}}}}}}).find("loam"), std::string::npos);
  EXPECT_NE(refused({{"ground", {{"soil_test", {{"phi_deg", -3}, {"source", "x"}}}}}}).find("φ"), std::string::npos);
  EXPECT_NE(refused({{"ground", {{"soil_test", {{"b_m", 3}, {"l_m", 2}, {"source", "x"}}}}}}).find("短辺"), std::string::npos);
  EXPECT_NE(refused({{"ground", {{"liquefaction", "none"}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"loads", {{"foundation_kn", 3}, {"concrete_unit_kn_m3", 24}, {"source", "x"}}}}).find("どちらか"), std::string::npos);
  EXPECT_NE(refused({{"loads", {{"weight", 3}}}}).find("weight"), std::string::npos);
  EXPECT_NE(refused({{"concrete", {{"fc_n_mm2", "21"}, {"source", "x"}}}}).find("数"), std::string::npos);
  EXPECT_NE(refused({{"concrete", 21}}).find("object"), std::string::npos);
}
TEST_F(Ground2, SavedUndoneAndTakenAway) {
  const std::string empty = serializeDocument(m.document());
  EXPECT_EQ(empty.find("groundStress"), std::string::npos);  // a model without it is written as before
  const auto steps = m.history().undoCount();
  ok("set_ground_stress", {{"concrete", {{"fc_n_mm2", 21}, {"source", kSource}}}, {"rebar", {{"grade", "SD345"}, {"source", kSource}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  Document again;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), again));
  EXPECT_EQ(again.settings().groundStress, m.document().settings().groundStress);
  json r = ok("set_ground_stress", {{"rebar", nullptr}});
  EXPECT_FALSE(r.at("inputs").contains("rebar"));
  EXPECT_TRUE(r.at("inputs").contains("concrete"));
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().settings().groundStress, "{}");
}
