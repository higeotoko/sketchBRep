// structaudit1 (KEY post): the columns' check looked at again by another eye. Every expected number is from a separate hand / Python
// calculation out of 令第43条・第82条・第89条 and 告示第1024号・第1452号, on houses made up here.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/ColumnCheck.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PostCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructAudit1Post : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0, double turn = 0) {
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
    } else if (turn != 0) s.up = gp_Dir(std::cos(turn), std::sin(turn), 0);
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  void levels() { ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3324}}}}}); }
  static json src(json v) {
    v["source"] = "手計算の例";
    return v;
  }
  // everything but the axial force: with it known the column would be judged
  void inputs() {
    ok("set_column_post_check", {{"column_timber", {{"row", "ungraded/sugi"}}}, {"snow", src({{"region", "general"}, {"depth_cm", 30}})},
                                 {"tenon", src({{"area_mm2", 0}})}, {"bearing", {{"sill", src({{"fcv", 7.0}})}, {"beam", src({{"fcv", 7.0}})}}},
                                 {"columns", {{"role:column", src({{"k_kn", 1}, {"w_kn", 1}, {"wind_width_mm", 0}, {"roof_press_kn", 0}})}}}});
  }
  ObjectId corner[4];
  void box() {  // 3600 x 2000: a column at each corner, 胴差 all round, a floor on them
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
    ok("set_seismic_inputs", {{"others", {{"roof_frame", src({{"value", 5000}})}}}});  // lane structverify3: the columns ask for it too
  }
  void roof() {  // over the box, on 桁 of its own
    for (const double y : {0.0, 2000.0}) {
      for (const double x : {0.0, 3600.0}) member("column", {x, y, 3300}, {x, y, 5360}, 105);
      member("eave_beam", {0, y, 5600}, {3600, y, 5600}, 120, 240);
    }
    const auto id = ok("create_roof", {{"outline", json::array({{0, 0}, {3600, 0}, {3600, 2000}, {0, 2000}})}, {"kind", "shed"}, {"height", 5600},
                                       {"pitch", 3}, {"eave", 600}, {"gable_eave", 400}, {"fall", {0, 1}}}).at("id");
    ok("set_roof_type", {{"ids", json::array({id})}, {"type", "metal_standing_seam"}});
  }
  json all(const PostSources& s = {}) { return json::parse(postChecks(m.document(), s)); }
  json members() { return json::parse(memberChecks(m.document())); }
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
};
}  // namespace

// The whole of it known: judged. Then each load that is in the house but on no beam: 未評価, not 「以内」 with too small an N.
TEST_F(StructAudit1Post, ALoadThatReachesNoColumnLeavesThemUnjudged) {
  box();
  inputs();
  json c = of(all().at("columns"), corner[0]);  // no roof in the model
  EXPECT_EQ(c.at("status"), "not_evaluated") << c.at("axial");
  EXPECT_NE(c.at("missing").dump().find("屋根"), std::string::npos) << c.at("missing");
  EXPECT_FALSE(all().at("member_forces").at(c.at("key").get<std::string>()).contains("gp"));  // nor handed on
  roof();
  json r = all();
  c = of(r.at("columns"), corner[0]);
  EXPECT_EQ(c.at("status"), "within") << c.at("missing");
  EXPECT_EQ(of(r.at("bearings"), corner[0]).at("status"), "within");
  // a slanting wall of the house
  ok("create_wall", {{"points", json::array({{300, 300}, {1700, 1700}})}, {"type", "exterior_siding"}, {"height", 2000}, {"base", 3324}});
  r = all();
  c = of(r.at("columns"), corner[0]);
  EXPECT_EQ(caseOf(c, "long_always").at("status"), "not_evaluated");
  EXPECT_NE(c.at("missing").dump().find("平行でない壁"), std::string::npos) << c.at("missing");
  EXPECT_EQ(of(r.at("bearings"), corner[0]).at("status"), "not_evaluated");
  // with the person's own G + P it is judged again
  ok("set_column_post_check", {{"columns", {{"member:" + corner[0], src({{"gp_kn", 9}})}}}});
  EXPECT_EQ(of(all().at("columns"), corner[0]).at("status"), "within");
}

TEST_F(StructAudit1Post, AFloorPastTheBeamsIsNotLostInSilence) {
  box();
  roof();
  inputs();
  member("floor_sheathing", {0, 1000, 3324}, {3600, 1000, 3324}, 2120, 24);  // to the 胴差's outer faces: nothing to tell
  json r = all();
  EXPECT_EQ(of(r.at("columns"), corner[0]).at("status"), "within") << of(r.at("columns"), corner[0]).at("missing");
  member("floor_sheathing", {0, 2510, 3324}, {3600, 2510, 3324}, 900, 24);  // 900 further out
  r = all();
  const json c = of(r.at("columns"), corner[0]);
  EXPECT_EQ(c.at("status"), "not_evaluated");
  EXPECT_NE(c.at("missing").dump().find("3.24 ㎡"), std::string::npos) << c.at("missing");
}

TEST_F(StructAudit1Post, AColumnWithNothingOnItIsNotWithin) {
  box();
  roof();
  inputs();
  const auto alone = member("column", {1800, 1000, 540}, {1800, 1000, 2900}, 105);
  const json c = of(all().at("columns"), alone);
  EXPECT_EQ(c.at("status"), "not_evaluated") << c.at("axial");
  EXPECT_NE(c.at("missing").dump().find("柱に載る梁"), std::string::npos) << c.at("missing");
}

// The far support of a beam with its load past the near one is lifted: that is no 圧縮 with a ratio under 1.
TEST_F(StructAudit1Post, ALiftedColumnIsNotWithin) {
  box();
  roof();
  inputs();
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor_upper", {{"row", "floor_tatami"}}}, {"wall_in:exterior_lath_mortar", {{"row", "wall_board"}}}}}});
  member("rim_beam", {6000, 0, 3300}, {9600, 0, 3300}, 120, 240);
  member("column", {8700, 0, 540}, {8700, 0, 3060}, 105);
  const auto lifted = member("column", {9540, 0, 540}, {9540, 0, 3060}, 105);
  ok("create_wall", {{"points", json::array({{6000, 0}, {8000, 0}})}, {"type", "exterior_lath_mortar"}, {"height", 2600}, {"base", 3300}});
  const json r = all(), c = of(r.at("columns"), lifted);
  ASSERT_LT(c.at("axial").at("gp_kn").get<double>(), -0.5) << c.at("axial") << r.at("notes");
  EXPECT_EQ(caseOf(c, "long_always").at("status"), "not_evaluated") << c.dump();
  EXPECT_NE(c.at("missing").dump().find("引き上げる"), std::string::npos) << c.at("missing");
  EXPECT_NE(c.at("status"), "within");
  // lane structfig1: no ratio of 圧縮 under 0 anywhere, and nothing pressed under its foot
  for (const auto& k : c.at("cases")) EXPECT_TRUE(k.at("ratio").is_null() || k.at("ratio").get<double>() >= 0) << k.dump();
  const json always = caseOf(c, "long_always");
  EXPECT_EQ(always.at("kind"), "tension");
  EXPECT_NEAR(always.at("pull_kn").get<double>(), -c.at("axial").at("gp_kn").get<double>(), 0.002);
  EXPECT_FALSE(always.contains("compression"));
  EXPECT_NE(always.at("text").get<std::string>().find("圧縮の検定は無し"), std::string::npos);
  // with the walls' push 0: a pull there too, which the 引抜き's chapters have in their T; with a great one: 圧縮
  ok("set_column_post_check", {{"columns", {{"role:column", src({{"k_kn", 0}, {"w_kn", 50}, {"wind_width_mm", 0}})}}}});
  json known = of(all().at("columns"), lifted);
  EXPECT_EQ(caseOf(known, "short_quake").at("status"), "not_needed");
  EXPECT_EQ(caseOf(known, "short_quake").at("kind"), "tension");
  EXPECT_GT(caseOf(known, "short_wind").at("ratio").get<double>(), 0);
  EXPECT_EQ(known.at("status"), "not_evaluated");
  // 令第89条: the timber's own 引張り, 1.1 x 13.5 / 3 = 4.95 N/mm² (告示1452号, すぎ 無等級材); the metals' long-term capacity still waits
  ok("set_column_post_check", {{"columns", {{"role:column", src({{"k_kn", 0}, {"w_kn", 50}, {"wind_width_mm", 0}, {"section_factor", 0.8}})}}}});
  const json timber = caseOf(of(all().at("columns"), lifted), "long_always");
  EXPECT_NEAR(timber.at("tension").at("allowable").get<double>(), 4.95, 1e-3) << timber.dump();
  EXPECT_NEAR(timber.at("ratio").get<double>(), timber.at("pull_kn").get<double>() * 1000 / (105 * 105 * 0.8) / 4.95, 1e-3);
  EXPECT_EQ(timber.at("status"), "not_evaluated");
  EXPECT_EQ(timber.at("missing").size(), 1u) << timber.at("missing");
  EXPECT_EQ(timber.at("lift_kn"), timber.at("pull_kn"));
  EXPECT_NE(always.at("missing").dump().find("section_factor"), std::string::npos);
  // with the wind on its face: T/(A ft) + M/(Z fb), and every part known: judged
  ok("set_column_post_check", {{"wind", src({{"q_n_m2", 800}})}, {"columns", {{"role:column", src({{"k_kn", 0}, {"w_kn", 0}, {"wind_width_mm", 900}, {"section_factor", 1}})}}}});
  const json bent = of(all().at("columns"), lifted);
  for (const auto& k : bent.at("cases")) {
    if (k.at("case").get<std::string>().rfind("face_wind", 0) != 0) continue;
    ASSERT_TRUE(k.contains("combined")) << k.dump();
    EXPECT_NEAR(k.at("ratio").get<double>(), k.at("tension").at("ratio").get<double>() + k.at("bending").at("ratio").get<double>(), 2e-3);
    EXPECT_NEAR(k.at("tension").at("allowable").get<double>(), 9.0, 1e-3);
    EXPECT_NE(k.at("status"), "not_evaluated") << k.dump();
  }
  // a strength of the person's own with no Ft: named, and no ratio
  ok("set_column_post_check", {{"column_timber", src({{"fc", 17.7}, {"fb", 22.2}})}});
  const json own = caseOf(of(all().at("columns"), lifted), "long_always");
  EXPECT_TRUE(own.at("ratio").is_null());
  EXPECT_NE(own.at("missing").dump().find("Ft"), std::string::npos);
  ok("set_column_post_check", {{"column_timber", {{"row", "ungraded/sugi"}}}});
  // the walls' push not known: it may press the column down again, so neither is said
  ok("set_column_post_check", {{"columns", {{"role:column", src({{"w_kn", 50}, {"wind_width_mm", 0}})}}}});
  known = of(all().at("columns"), lifted);
  EXPECT_EQ(caseOf(known, "short_quake").at("status"), "not_evaluated");
  EXPECT_FALSE(caseOf(known, "short_quake").contains("kind")) << caseOf(known, "short_quake").dump();
}

// A 105 square column turned 45°: its box is 148.5 square, twice the section's area.
TEST_F(StructAudit1Post, ATurnedColumnKeepsItsOwnSection) {
  levels();
  const auto id = member("column", {0, 0, 540}, {0, 0, 3060}, 105, 105, 3.14159265358979 / 4);
  ok("set_column_post_check", {{"column_timber", {{"row", "ungraded/sugi"}}}, {"columns", {{"role:column", src({{"gp_kn", 20}})}}}});
  const json c = of(all().at("columns"), id);
  EXPECT_NEAR(c.at("slenderness").get<double>(), 83.14, 0.01);  // 2520 / (105/√12)
  // 20 kN / 11025 mm² = 1.814; (1.3 − 0.8314) × 1.1/3 × 17.7 = 3.041
  EXPECT_NEAR(caseOf(c, "long_always").at("ratio").get<double>(), 0.596, 1e-3) << c.dump();
}

// 告示1024号 第三 表一: 集成材's Fb is lower 幅方向 (21.6) than 積層方向 (30.0); which way a column's laminae lie is not in the model.
TEST_F(StructAudit1Post, AGlulamColumnBendsTheWeakerWayOfItsLaminae) {
  levels();
  const auto id = member("column", {0, 0, 540}, {0, 0, 3060}, 120);
  ok("create_wall", {{"points", json::array({{0, -2000}, {0, 2000}, {3600, 2000}, {3600, -2000}, {0, -2000}})}, {"type", "exterior_siding"}, {"height", 2600}, {"base", 600}});
  ok("set_column_post_check", {{"column_timber", {{"row", "glulam/sym/E105-F300"}}}, {"snow", {{"region", "general"}}}, {"wind", src({{"q_n_m2", 1000}})},
                               {"columns", {{"role:column", src({{"gp_kn", 20}, {"wind_width_mm", 1000}})}}}});
  const json w = caseOf(of(all().at("columns"), id), "face_wind_x");
  // M = 1000·1.0·1.0·2.52²/8 = 0.7938 kN·m; Z = 288000 mm³; σb = 2.756; fb = 2/3·21.6 = 14.4
  EXPECT_NEAR(w.at("bending").at("allowable").get<double>(), 14.4, 1e-3) << w;
  EXPECT_NEAR(w.at("bending").at("ratio").get<double>(), 0.191, 1e-3);
  // λ = 72.746, η = 0.57254; σc = 1.3889, fk = 0.57254·2/3·23.2 = 8.8553: 0.1568 + 0.1914
  EXPECT_NEAR(w.at("combined").get<double>(), 0.348, 1e-3);
  const auto force = [](double n, double mk, double q) { return json{{"n_kn", n}, {"m_knm", mk}, {"q_kn", q}}; };
  ok("set_member_check", {{"column_timber", {{"row", "glulam/sym/E105-F300"}}}, {"forces", {{"role:column", {{"gp", force(0, 1, 0)}, {"source", "手計算の例"}}}}}});
  const json b = caseOf(of(members().at("members"), id), "long_always").at("bending");
  EXPECT_NEAR(b.at("allowable").get<double>(), 1.1 / 3 * 21.6, 1e-3) << b;
}

// 構造材料: ひのき columns and すぎ through columns: each its own Fc; an entry that names no row is not the other's Fc.
TEST_F(StructAudit1Post, AThroughColumnHasItsOwnTimber) {
  levels();
  const auto post = member("column", {0, 0, 540}, {0, 0, 3060}, 120);
  const auto through = member("through_column", {3600, 0, 540}, {3600, 0, 5360}, 120);
  const auto give = [&](const char* species, const char* grade) {
    ok("set_structural_materials", {{"items", json::array({{{"role", "column"}, {"material", "ひのき"}, {"grade", "無等級"}}, {{"role", "through_column"}, {"material", species}, {"grade", grade}}})}});
  };
  ok("set_column_post_check", {{"columns", {{"role:column", src({{"gp_kn", 10}})}, {"role:through_column", src({{"gp_kn", 10}})}}}});
  give("すぎ", "無等級");
  // (the 構造材料 stand for the columns once the 柱の小径 of the wall calculation is there)
  ok("set_wall_calculation", {{"inputs", {{"height_m", 6}, {"input_basis", "確認用"}, {"walls", json::array()}, {"column_size", {{"route", "actual_load"}}}}}});
  json r = all();
  const auto fk = [&](const std::string& id) {
    const json c = of(r.at("columns"), id, 1);
    return caseOf(c, "long_always").at("compression").at("allowable").get<double>() / c.at("buckling_factor").get<double>() / (1.1 / 3);
  };
  EXPECT_NEAR(fk(post), 20.7, 0.02);
  EXPECT_NEAR(fk(through), 17.7, 0.02);
  EXPECT_EQ(columnSizeRouteOf(m.document()).fcRow, "ungraded/sugi");  // 柱の小径 (第2項) has one Fc: the lower
  give("何かの木", "");
  r = all();
  EXPECT_NEAR(fk(post), 20.7, 0.02);
  EXPECT_NE(of(r.at("columns"), through, 1).at("missing").dump().find("柱の材"), std::string::npos);
  const json mine = of(members().at("members"), through);
  EXPECT_EQ(mine.at("status"), "not_evaluated");
}

// 令第82条第二号: 多雪区域 has G＋P＋0.7S among the long-term forces: with the region not known the long term is open.
TEST_F(StructAudit1Post, TheLongTermIsOpenWithoutTheRegion) {
  levels();
  const auto id = member("column", {0, 0, 540}, {0, 0, 3060}, 105);
  const json f = {{"n_kn", 5}, {"m_knm", 0}, {"q_kn", 0}};
  ok("set_member_check", {{"column_timber", {{"row", "ungraded/sugi"}}}, {"forces", {{"role:column", {{"gp", f}, {"s", f}, {"w", f}, {"k", f}, {"source", "手計算の例"}}}}}});
  EXPECT_EQ(of(members().at("members"), id).at("long_status"), "not_evaluated");
  ok("set_member_check", {{"snow", {{"region", "general"}}}});
  EXPECT_EQ(of(members().at("members"), id).at("long_status"), "within");
}

// One 多雪区域 column, 120 x 150 with two free lengths, worked out apart from the app (Python): λ, η, every combination, both めりこみ rows.
TEST_F(StructAudit1Post, EveryCombinationAsWorkedOutApart) {
  levels();
  member("sill", {-1000, 0, 540}, {1000, 0, 540}, 105);
  const auto id = member("column", {0, 0, 540}, {0, 0, 3060}, 120, 150);
  json r0 = of(all().at("columns"), id);
  const bool wideX = r0.at("section") == "150×120";
  ok("set_column_post_check",
     {{"column_timber", {{"row", "machine/hinoki/E90"}}}, {"snow", src({{"region", "heavy"}, {"depth_cm", 150}, {"unit_n_m2_cm", 30}})},
      {"tenon", src({{"area_mm2", 2700}})}, {"bearing", {{"sill", src({{"fcv", 7.0}})}}},
      {"columns", {{"role:column", src({{"gp_kn", 41}, {"s_kn", 17}, {"k_kn", 23}, {"w_kn", 11}, {"wind_width_mm", 0},
                                        {wideX ? "length_y_mm" : "length_x_mm", 3700}, {wideX ? "length_x_mm" : "length_y_mm", 4000}})}}}});
  const json r = all(), c = of(r.at("columns"), id), b = of(r.at("bearings"), id);
  EXPECT_NEAR(c.at("slenderness").get<double>(), 106.81, 0.005);    // 3700 / (120/√12), not 4000 / (150/√12) = 92.4
  EXPECT_NEAR(c.at("buckling_factor").get<double>(), 0.26297, 1e-4);  // 3000 / λ²
  const std::vector<std::pair<const char*, double>> want = {{"long_always", 0.960}, {"long_snow", 0.953}, {"short_snow", 0.934}, {"short_wind", 0.7465}, {"short_quake", 0.9011}};
  for (const auto& [k, v] : want) EXPECT_NEAR(caseOf(c, k).at("ratio").get<double>(), v, 1.1e-3) << k;
  // the 土台 is 105 wide and runs along X: Ae = the side along it × 105 − 2700
  const double ae = (wideX ? 150 : 120) * 105 - 2700;
  EXPECT_NEAR(b.at("area").at("ae_mm2").get<double>(), ae, 1);
  EXPECT_NEAR(caseOf(b, "long_snow").at("ratio").get<double>(), (41 + 0.7 * 17) * 1000 / ae / 3.5, 1e-3);
  EXPECT_NEAR(caseOf(b, "short_snow").at("ratio").get<double>(), 58000 / ae / (14.0 / 3), 1e-3);
}

// Statics apart from the app: a floor on the half y 0..1000 of the box with a 床梁 at x 1000. Bay 0..1000 spans along X (1000 < 2000),
// bay 1000..3600 along Y (2000 < 2600). m² to the corners: (0,0) 1.58472, (3600,0) 1.76528, (0,2000) 0.21528, (3600,2000) 0.03472.
TEST_F(StructAudit1Post, TheFloorComesToTheCornersByStatics) {
  box();
  member("floor_beam", {1000, 60, 3300}, {1000, 1940, 3300}, 120, 240);
  member("floor_sheathing", {0, 500, 3324}, {3600, 500, 3324}, 1000, 24);
  const json r = all();
  const auto p = [&](int k) { return of(r.at("columns"), corner[k]).at("axial").at("p_kn").get<double>(); };
  EXPECT_NEAR(p(0), 2.0601, 2e-3);
  EXPECT_NEAR(p(2), 2.2949, 2e-3);
  EXPECT_NEAR(p(1), 0.2799, 2e-3);
  EXPECT_NEAR(p(3), 0.0451, 2e-3);
}

// 1.5 for a depth of 1.5 m: the snow's load would be a hundredth of it.
TEST_F(StructAudit1Post, ASnowDepthInMetresIsRefused) {
  for (const char* tool : {"set_column_post_check", "set_member_check"}) {
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", {{"snow", {{"region", "general"}, {"depth_cm", 1.5}, {"source", "仮"}}}}}}.dump()));
    EXPECT_FALSE(r.value("ok", true)) << tool;
    EXPECT_NE(r.dump().find("cm で入れます"), std::string::npos) << r;
  }
}
