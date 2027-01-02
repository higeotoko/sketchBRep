// Lane post2 (docs/lanes/structurecalc.md): the columns' axial force from the model, the buckling with the wind on the face, the
// めりこみ (sbr/doc/PostCheck.h), each number against one worked out by hand on a small house made up here.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionRoofFit.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/PostCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Post2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  std::string refused(json args) {
    const std::string before = m.document().settings().projectOutline;
    const json r = run("set_column_post_check", args);
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
    EXPECT_EQ(before, m.document().settings().projectOutline);
    return r.dump();
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth > 0 ? depth : width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) {
      s.up = gp::DZ();
      s.anchor.up = 1;
    }
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void levels() { ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3324}}}}}); }
  // One storey's box, 3600 x 2000: 土台 (top 540), a 105 square column at each corner, 胴差 120 x 240 (top 3300) all round.
  ObjectId corner[4];
  void lower() {
    levels();
    for (int k = 0; k < 2; ++k) {
      const double y = 2000.0 * k, x = 3600.0 * k;
      member("sill", {0, y, 540}, {3600, y, 540});
      member("rim_beam", {0, y, 3300}, {3600, y, 3300}, 120, 240);
      member("rim_beam", {x, 60, 3300}, {x, 1940, 3300}, 120, 240);
      corner[k] = member("column", {0, y, 540}, {0, y, 3060}, 105);
      corner[2 + k] = member("column", {3600, y, 540}, {3600, y, 3060}, 105);
    }
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_tatami"}}}}}});
  }
  // Over it: on each long side an upper column at x 900 (on the 胴差) and one at 3600 (over the corner), a 桁, a 片流れ roof.
  ObjectId upper[2], over[2];
  void upperStorey() {
    for (int k = 0; k < 2; ++k) {
      const double y = 2000.0 * k;
      upper[k] = member("column", {900, y, 3300}, {900, y, 5360}, 105);
      over[k] = member("column", {3600, y, 3300}, {3600, y, 5360}, 105);
      member("eave_beam", {0, y, 5600}, {3600, y, 5600}, 120, 240);
    }
    const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {3600, 0}, {3600, 2000}, {0, 2000}})}, {"kind", "shed"}, {"height", 5600},
                                         {"pitch", 3}, {"eave", 600}, {"gable_eave", 400}, {"fall", {0, 1}}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  }
  json all(const PostSources& s = {}) { return json::parse(postChecks(m.document(), s)); }
  static json of(const json& list, const std::string& id, int storey = 0) {
    for (const auto& c : list)
      if (c.at("id") == id && (!storey || c.at("storey") == storey)) return c;
    ADD_FAILURE() << id << " " << list.dump().substr(0, 400);
    return json();
  }
  static json caseOf(const json& c, const std::string& id) {
    for (const auto& k : c.at("cases"))
      if (k.at("case") == id) return k;
    ADD_FAILURE() << id << " " << c.dump().substr(0, 600);
    return json();
  }
  static json src(json v) {
    v["source"] = "手計算の例";
    return v;
  }
};
constexpr double kFloorG = 340 + 150 + 100, kFloorP = 1300;  // 畳敷 + 合板張の天井 + 床ばり (4 m まで); 令第85条 (ろ)
}  // namespace

TEST_F(Post2, TheFactorsAreTheLaws) {
  EXPECT_DOUBLE_EQ(allowableFactor(false, false), 1.1 / 3);
  EXPECT_DOUBLE_EQ(allowableFactor(false, true), 1.1 / 3 * 1.3);
  EXPECT_DOUBLE_EQ(allowableFactor(true, true), 2.0 / 3 * 0.8);
  EXPECT_DOUBLE_EQ(allowableFactor(true, false, true), 2.0 / 3 * 0.7);
  EXPECT_DOUBLE_EQ(bucklingFactor(30), 1);
  EXPECT_DOUBLE_EQ(bucklingFactor(50), 0.8);
  EXPECT_NEAR(bucklingFactor(100), bucklingFactor(100.0001), 1e-5);
  EXPECT_DOUBLE_EQ(bucklingFactor(150), 3000.0 / 22500);
  EXPECT_DOUBLE_EQ(bearingFactor(true, false, false), 0.5);
  EXPECT_DOUBLE_EQ(bearingFactor(true, false, true), 0.5);
  EXPECT_DOUBLE_EQ(bearingFactor(true, true, true), 2.0 / 3);
  EXPECT_DOUBLE_EQ(bearingFactor(false, false, false), 1.1 / 3);
  EXPECT_DOUBLE_EQ(bearingFactor(false, false, true), 1.43 / 3);
  EXPECT_DOUBLE_EQ(bearingFactor(false, true, true), 1.6 / 3);
  EXPECT_DOUBLE_EQ(bearingFactor(false, true, false, true), 2.0 / 3 * 0.7);
  EXPECT_NEAR(faceWindMomentKnm(800, 1.1, 910, 2700), 0.8 * 1.1 * 0.91 * 2.7 * 2.7 / 8, 1e-12);
}

// The floor alone: 3.6 x 2.0 m, spanning the short way, half to each long 胴差, a quarter to each corner column.
TEST_F(Post2, TheUpperFloorGoesOnceToTheColumns) {
  lower();
  const json r = all();
  ASSERT_EQ(r.at("columns").size(), 4u);
  for (const auto& id : corner) {
    const json c = of(r.at("columns"), id);
    EXPECT_NEAR(c.at("axial").at("g_kn").get<double>(), 1.8 * kFloorG / 1000, 2e-3) << c.at("axial");
    EXPECT_NEAR(c.at("axial").at("p_kn").get<double>(), 1.8 * kFloorP / 1000, 2e-3);
    EXPECT_EQ(c.at("storey"), 1);
    EXPECT_EQ(c.at("section"), "105×105");
    EXPECT_NEAR(c.at("length_mm").get<double>(), 2520, 0.5);
  }
  EXPECT_TRUE(r.at("balance").at("ok").get<bool>()) << r.at("balance");
  EXPECT_NEAR(r.at("balance").at("applied_g_kn").get<double>(), 7.2 * kFloorG / 1000, 2e-3);
  // the person's own live load instead
  ok("set_column_post_check", {{"live", src({{"n_m2", 1800}})}});
  EXPECT_NEAR(of(all().at("columns"), corner[0]).at("axial").at("p_kn").get<double>(), 1.8 * 1.8, 2e-3);
}

// A floor board over half of it only: the rest is a void.
TEST_F(Post2, AVoidCarriesNoFloor) {
  lower();
  member("floor_sheathing", {0, 1000, 3324}, {1800, 1000, 3324}, 2000, 24);
  const json r = all();
  EXPECT_NEAR(r.at("balance").at("applied_p_kn").get<double>(), 3.6 * 1.3, 2e-3) << r.at("notes");
  // half of it on each long side; its middle at x 900: 3/4 to x 0
  EXPECT_NEAR(of(r.at("columns"), corner[0]).at("axial").at("p_kn").get<double>(), 1.8 * 1.3 * 0.75, 2e-3);
  EXPECT_NEAR(of(r.at("columns"), corner[2]).at("axial").at("p_kn").get<double>(), 1.8 * 1.3 * 0.25, 2e-3);
}

// The roof through the upper columns, and the one at 900 by the lever of the 胴差 to the corners: 3/4 and 1/4.
TEST_F(Post2, TheRoofComesDownThroughTheUpperStorey) {
  lower();
  upperStorey();
  const json r = all();
  const double slope = std::sqrt(1 + 0.09);
  const double line = 4.4 * 1.6 * slope * 200;  // each 桁: half the roof 4400 x 3200, 薄鉄板ぶき 200
  const double ceiling = 3.6 * 1.0 * 150;
  // moments about the support 3600, the 桁 0..3600 with the roof's 400 past each end at its ends; what is past 900 by the lever too
  const double at900 = line / 4400 * (400 * 3600 + 3600 * 1800) / 2700 + ceiling * 1800 / 2700, at3600 = line + ceiling - at900;
  const json u = of(r.at("columns"), upper[0]), o = of(r.at("columns"), over[0]);
  EXPECT_EQ(u.at("storey"), 2);
  EXPECT_NEAR(u.at("axial").at("g_kn").get<double>(), at900 / 1000, 3e-3) << u.at("axial");
  EXPECT_NEAR(o.at("axial").at("g_kn").get<double>(), at3600 / 1000, 3e-3);
  EXPECT_NEAR(u.at("axial").at("snow_m2").get<double>() + o.at("axial").at("snow_m2").get<double>(), 4.4 * 1.6, 1e-3);
  const double floor = 1.8 * kFloorG;
  const json left = of(r.at("columns"), corner[0]), right = of(r.at("columns"), corner[2]);
  EXPECT_NEAR(left.at("axial").at("g_kn").get<double>(), (floor + 0.75 * at900) / 1000, 3e-3) << left.at("axial");
  EXPECT_NEAR(right.at("axial").at("g_kn").get<double>(), (floor + 0.25 * at900 + at3600) / 1000, 3e-3);
  EXPECT_NEAR(left.at("axial").at("snow_m2").get<double>(), 0.75 * u.at("axial").at("snow_m2").get<double>(), 2e-3);
  EXPECT_TRUE(r.at("balance").at("ok").get<bool>()) << r.at("balance");
  EXPECT_NEAR(r.at("balance").at("arrived_snow_m2").get<double>(), 4.4 * 3.2, 2e-3);
  // the upper column stands on a beam, the corner's on the 土台
  EXPECT_EQ(of(r.at("bearings"), upper[0]).at("on"), "beam");
  EXPECT_EQ(of(r.at("bearings"), corner[0]).at("on"), "sill");
}

// Every combination of one column by hand, with nothing missing; and what is missing is named, never taken as 0.
TEST_F(Post2, TheCombinationsByHand) {
  lower();
  json r = all();
  json c = of(r.at("columns"), corner[0]);
  EXPECT_EQ(c.at("status"), "not_evaluated");
  EXPECT_NE(c.at("missing").dump().find("柱の材"), std::string::npos);
  EXPECT_NE(c.at("missing").dump().find("k_kn"), std::string::npos);
  EXPECT_EQ(r.dump().find("\"適合\""), std::string::npos);
  ok("set_column_post_check",
     {{"column_timber", {{"row", "ungraded/sugi"}}}, {"snow", src({{"region", "heavy"}, {"depth_cm", 100}, {"unit_n_m2_cm", 30}})},
      {"tenon", src({{"area_mm2", 2700}})}, {"bearing", {{"sill", src({{"fcv", 7.0}})}}},
      {"columns", {{"role:column", src({{"gp_kn", 20}, {"s_kn", 10}, {"k_kn", 12}, {"w_kn", 6}, {"k_foot_kn", 9}, {"wind_width_mm", 0}, {"roof_press_kn", 0}})}}}});
  r = all();
  c = of(r.at("columns"), corner[0]);
  const double A = 105.0 * 105, lambda = 2520 / (105 / std::sqrt(12.0)), eta = 1.3 - 0.01 * lambda, fc = 17.7;
  EXPECT_NEAR(c.at("slenderness").get<double>(), lambda, 0.02);
  const auto ratio = [&](const char* k) { return caseOf(c, k).at("ratio").get<double>(); };
  EXPECT_NEAR(ratio("long_always"), 20000 / A / (eta * 1.1 / 3 * fc), 6e-4);
  EXPECT_NEAR(ratio("long_snow"), 27000 / A / (eta * 1.43 / 3 * fc), 6e-4);
  EXPECT_NEAR(ratio("short_snow"), 30000 / A / (eta * 1.6 / 3 * fc), 6e-4);
  EXPECT_NEAR(ratio("short_wind"), 29500 / A / (eta * 2 / 3 * fc), 6e-4);
  EXPECT_NEAR(ratio("short_quake"), 35500 / A / (eta * 2 / 3 * fc), 6e-4);
  EXPECT_EQ(c.at("status"), "within") << c.dump();
  // めりこみ: 105 x 105 less the ほぞ穴; the 土台's 1.5, 1.5, 2, 2, 2 over 3; the earthquake's own force at the foot
  const json b = of(r.at("bearings"), corner[0]);
  const double ae = A - 2700;
  EXPECT_NEAR(b.at("area").at("ae_mm2").get<double>(), ae, 0.5);
  EXPECT_NEAR(caseOf(b, "long_always").at("ratio").get<double>(), 20000 / ae / (0.5 * 7.0), 6e-4);
  EXPECT_NEAR(caseOf(b, "long_snow").at("ratio").get<double>(), 27000 / ae / (0.5 * 7.0), 6e-4);
  EXPECT_NEAR(caseOf(b, "short_quake").at("ratio").get<double>(), 32500 / ae / (2.0 / 3 * 7.0), 6e-4);
  EXPECT_NEAR(caseOf(b, "short_wind").at("ratio").get<double>(), 29500 / ae / (2.0 / 3 * 7.0), 6e-4);
  // the nearest key wins; over even without the load that is not given
  ok("set_column_post_check", {{"columns", {{"role:column", src({{"gp_kn", 20}, {"s_kn", 10}, {"wind_width_mm", 0}})}, {"member:" + corner[0] + "@1", src({{"gp_kn", 80}})}}}});
  r = all();
  c = of(r.at("columns"), corner[0]);
  EXPECT_EQ(caseOf(c, "short_quake").at("status"), "over");
  EXPECT_FALSE(caseOf(c, "short_quake").at("missing").empty());
  EXPECT_EQ(c.at("status"), "over");
  c = of(r.at("columns"), corner[1]);
  EXPECT_EQ(caseOf(c, "short_quake").at("status"), "not_evaluated");
  EXPECT_EQ(caseOf(c, "long_always").at("status"), "within");
  // wet and the notch
  ok("set_column_post_check", {{"columns", {{"member:" + corner[1], src({{"wet", true}, {"section_factor", 0.8}})}}}});
  EXPECT_NEAR(caseOf(of(all().at("columns"), corner[1]), "long_always").at("ratio").get<double>(), 20000 / (0.8 * A) / (eta * 1.1 / 3 * 0.7 * fc), 6e-4);
}

// The outer wall's column: the wind on half the way to each neighbour, together with G + P.
TEST_F(Post2, TheWindOnTheFaceWithTheAxialForce) {
  lower();
  const auto mid = member("column", {1500, 0, 540}, {1500, 0, 3060}, 105);
  const auto inner = member("column", {1500, 1000, 540}, {1500, 1000, 3060}, 105);
  ok("create_wall", {{"points", json::array({{0, 0}, {3600, 0}, {3600, 2000}, {0, 2000}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2600}, {"base", 600}});
  ok("set_column_post_check", {{"column_timber", {{"row", "ungraded/sugi"}}}, {"snow", {{"region", "general"}}}, {"columns", {{"role:column", src({{"gp_kn", 15}})}}}});
  json c = of(all().at("columns"), mid);
  ASSERT_EQ(c.at("face").size(), 1u) << c.dump();
  EXPECT_EQ(c.at("face")[0].at("wind"), "Y");
  EXPECT_NEAR(c.at("face")[0].at("width_mm").get<double>(), 750 + 1050, 0.5);
  EXPECT_EQ(caseOf(c, "face_wind_y").at("status"), "not_evaluated");  // no 速度圧
  ok("set_column_post_check", {{"wind", src({{"q_n_m2", 900}})}});
  const json r = all();
  c = of(r.at("columns"), mid);
  const double M = 900 * 1.0 * 1.8 * 2.52 * 2.52 / 8 * 1000, Z = 105.0 * 105 * 105 / 6, A = 105.0 * 105, eta = 1.3 - 0.01 * 2520 / (105 / std::sqrt(12.0));
  const double bend = M / Z / (2.0 / 3 * 22.2), press = 15000 / A / (eta * 2 / 3 * 17.7);
  const json w = caseOf(c, "face_wind_y");
  EXPECT_NEAR(w.at("m_knm").get<double>(), M / 1e6, 1e-3);
  EXPECT_NEAR(w.at("bending").at("ratio").get<double>(), bend, 6e-4);
  EXPECT_NEAR(w.at("compression").at("ratio").get<double>(), press, 6e-4);
  EXPECT_NEAR(w.at("combined").get<double>(), bend + press, 1e-3);
  EXPECT_EQ(of(r.at("columns"), corner[0]).at("face").size(), 2u);  // a corner: each way
  EXPECT_NEAR(of(r.at("columns"), corner[0]).at("face")[0].at("width_mm").get<double>(), 1000, 0.5);
  EXPECT_TRUE(of(r.at("columns"), inner).at("face").empty());
  // the wall's weight comes in too, and what stands on the 土台 is told apart
  EXPECT_GT(r.at("balance").at("straight_kn").get<double>(), 0);
  // what the lanes for the wind and the walls give comes in by the port; the person's own stays before it
  PostSources s;
  s.windQNm2 = 500, s.windSource = "wind1";
  s.lateral = {{"member:" + mid + "@1", {4.0, 3.0, {}, {}}}}, s.lateralSource = "joint1";
  c = of(all(s).at("columns"), mid);
  EXPECT_NEAR(caseOf(c, "short_quake").at("n_kn").get<double>(), 19, 1e-6);
  EXPECT_NEAR(caseOf(c, "face_wind_y").at("m_knm").get<double>(), M / 1e6, 1e-3);
}

// A through column past a floor that holds it only along X: free over its whole length along Y.
TEST_F(Post2, AThroughColumnBesideAVoidIsLonger) {
  levels();
  const auto id = member("through_column", {0, 0, 540}, {0, 0, 5600}, 120);
  member("column", {3600, 0, 540}, {3600, 0, 3060}, 105);
  member("sill", {0, 0, 540}, {3600, 0, 540});
  member("rim_beam", {60, 0, 3300}, {3600, 0, 3300}, 120, 240);
  json c = of(all().at("columns"), id, 1);
  EXPECT_LT(c.at("free_x_mm").get<double>(), 2800);
  EXPECT_NEAR(c.at("free_y_mm").get<double>(), 5060, 1);
  EXPECT_NEAR(c.at("slenderness").get<double>(), 5060 / (120 / std::sqrt(12.0)), 0.1);
  EXPECT_EQ(of(all().at("columns"), id, 2).at("storey"), 2);
  ok("set_column_post_check", {{"columns", {{"member:" + id + "@1", src({{"length_y_mm", 2700}})}}}});
  EXPECT_NEAR(of(all().at("columns"), id, 1).at("free_y_mm").get<double>(), 2700, 1e-6);
  ok("set_column_post_check", {{"columns", {{"member:" + id + "@1", src({{"length_y_mm", 5500}})}}}});
  EXPECT_EQ(caseOf(of(all().at("columns"), id, 1), "slenderness").at("status"), "over");  // 158.8 > 150
}

// The wind on it over both storeys: the wider of the two storeys' faces.
TEST_F(Post2, AColumnFreePastAFloorTakesTheWiderFace) {
  levels();
  ObjectId id;
  for (const double y : {0.0, 2000.0}) {
    for (const double x : {0.0, 3600.0}) {
      const auto c = member("through_column", {x, y, 540}, {x, y, 5360}, 120);
      if (x == 0 && y == 0) id = c;
    }
    member("rim_beam", {60, y, 3300}, {3540, y, 3300}, 120, 240);
  }
  member("column", {900, 0, 540}, {900, 0, 3060}, 105);  // a nearer neighbour on the ground storey alone
  for (const double base : {600.0, 3324.0})
    ok("create_wall", {{"points", json::array({{0, 0}, {3600, 0}, {3600, 2000}, {0, 2000}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2000}, {"base", base}});
  const json r = all();
  for (const int storey : {1, 2}) {
    const json c = of(r.at("columns"), id, storey);
    double y = 0;
    for (const auto& f : c.at("face"))
      if (f.at("wind") == "Y") y = f.at("width_mm");
    EXPECT_NEAR(y, 1800, 0.5) << storey << c.at("face");
    EXPECT_NEAR(c.at("free_y_mm").get<double>(), 4820, 1);
  }
}

TEST_F(Post2, WhatHasNoSourceIsRefusedAndNothingChanges) {
  lower();
  EXPECT_NE(refused({{"live", {{"n_m2", 1300}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"wind", {{"q_n_m2", 900}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"bearing", {{"sill", {{"fcv", 7.0}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"columns", {{"member:nobody", src({{"gp_kn", 3}})}}}}).find("nobody"), std::string::npos);
  EXPECT_NE(refused({{"columns", {{"role:column", src({{"gp_kn", -3}})}}}}).find("0〜"), std::string::npos);
  EXPECT_NE(refused({{"columns", {{"role:column", src({{"gp", 3}})}}}}).find("という項目"), std::string::npos);
  EXPECT_NE(refused({{"column_timber", {{"row", "nothing"}}}}).find("行ではありません"), std::string::npos);
  EXPECT_NE(refused({{"snow", src({{"region", "general"}, {"unit_n_m2_cm", 10}})}}).find("20"), std::string::npos);
  // kept, one undo, taken away by null
  ok("set_column_post_check", {{"wind", src({{"q_n_m2", 900}})}, {"columns", {{"role:column@1", src({{"gp_kn", 3}})}}}});
  EXPECT_EQ(all().at("input").at("wind").at("q_n_m2"), 900);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(all().at("input").empty());
  ASSERT_TRUE(m.redo());
  ok("set_column_post_check", {{"wind", nullptr}, {"columns", {{"role:column@1", nullptr}}}});
  EXPECT_TRUE(all().at("input").empty()) << all().at("input");
}

// joint1's column_joint_checks: what presses is the pull turned round, with the storeys over it.
TEST_F(Post2, TheWallsCompressionIsReadFromTheJointChecks) {
  const auto r = lateralFromJointChecks(R"({"columns":[{"storey":1,"column":"c1","cases":[
    {"own_foot_kn":5,"upper":[{"kn":2}]},{"own_foot_kn":-4,"upper":[{"kn":-1.5},{"kn":0.5}]}]}]})");
  ASSERT_EQ(r.count("member:c1@1"), 1u);
  EXPECT_DOUBLE_EQ(*r.at("member:c1@1").kKn, 5);
  EXPECT_TRUE(lateralFromJointChecks("{}").empty());
}

// Two beams that meet at a corner with no column and are read as each other's support: the way round is cut, nothing is lost.
TEST_F(Post2, BeamsThatHoldEachOtherLoseNothing) {
  levels();
  member("column", {0, 0, 540}, {0, 0, 3060}, 105);
  member("column", {2000, 2000, 540}, {2000, 2000, 3060}, 105);
  member("rim_beam", {0, 0, 3300}, {1940, 0, 3300}, 120, 240);
  member("rim_beam", {2000, 0, 3300}, {2000, 2000, 3300}, 120, 240);
  ok("set_load_inputs", {{"parts", {{"wall_in:exterior_lath_mortar", {{"row", "wall_board"}}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {2000, 0}})}, {"type", "exterior_lath_mortar"}, {"height", 2600}, {"base", 3300}});
  const json r = all();
  EXPECT_GT(r.at("balance").at("applied_g_kn").get<double>(), 1);
  EXPECT_TRUE(r.at("balance").at("ok").get<bool>()) << r.at("balance") << r.at("notes");
}

// By the command, on a whole frame: every column is there once per storey, nothing is lost on the way, the filters work.
TEST_F(Post2, AWholeFrameLosesNothing) {
  const auto made = m.generateFrame(json{{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}}.dump());
  ASSERT_TRUE(made) << made.error();
  const json r = ok("column_post_checks");
  EXPECT_FALSE(r.at("columns").empty());
  EXPECT_TRUE(r.at("balance").at("ok").get<bool>()) << r.at("balance") << r.at("notes");
  EXPECT_GT(r.at("balance").at("applied_p_kn").get<double>(), 0);
  EXPECT_EQ(r.at("member_forces").size(), r.at("columns").size());
  const json first = ok("column_post_checks", {{"storey", 1}});
  EXPECT_LT(first.at("columns").size(), r.at("columns").size());
  for (const auto& c : first.at("columns")) EXPECT_EQ(c.at("storey"), 1);
  EXPECT_TRUE(ok("column_post_checks", {{"status", "within"}}).at("columns").empty());  // nothing given: nothing passes
}
