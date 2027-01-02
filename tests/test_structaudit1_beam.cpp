// Lane structaudit1 (beam): the 横架材 checks looked at by another pair of eyes. The house is made up here; the expected numbers come from
// formulas of 材料力学 written out here, or from a separate numeric working (the net section in strips, the beam cut by cut).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructAudit1Beam : testing::Test {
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
  void timber() {
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "細則の例"}}}});
  }
  json beam(const json& result, const std::string& list, const std::string& ids, const std::string& id) {
    for (const auto& b : result.at(list))
      if (std::find(b.at(ids).begin(), b.at(ids).end(), json(id)) != b.at(ids).end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  json checked(const std::string& id) { return beam(json::parse(allBeamChecks(m.document())), "beams", "beams", id); }
  json detail(const std::string& id) { return beam(json::parse(beamDetailChecks(m.document())), "beams", "ids", id); }
  json inMembers(const std::string& id) { return beam(json::parse(memberChecks(m.document())), "members", "ids", id); }
  static double row(const char* id) { return loadTableRow(id)->value; }
  // Two beams along X (y 0 and 2000) on posts at x 0 and 4000, going on to x 4900; on their two ends the posts of the floor above.
  ObjectId lower, upper;
  void overhangHouse(double depth) {
    for (double y : {0.0, 2000.0}) {
      for (double x : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 3000 - depth});
      const auto low = member("floor_beam", {0, y, 3000}, {4900, y, 3000}, 120, depth);
      for (double x : {0.0, 4900.0}) member("column", {x, y, 3000}, {x, y, 5700});
      const auto high = member("floor_beam", {0, y, 6000}, {4900, y, 6000}, 120, 300);
      if (y == 0) lower = low, upper = high;
    }
    timber();
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
  }
  double postLoad() const { return (row("floor_tatami") + row("floor_beam_6m") + row("ceiling_board") + 1800) * 1000 / 1e6 * 4900 / 2; }  // N
  double floorLoad() const { return (row("floor_tatami") + row("floor_beam_4m") + row("ceiling_board") + 1800) * 1000 / 1e6; }                // N/mm (the 1st storey's ceiling under it: structaudit2)
};
}  // namespace

// The post of the floor above on a beam's end past its last support: that load was dropped (the beam was told to be light).
TEST_F(StructAudit1Beam, APostOnAnEndPastTheSupportBendsTheBeamThere) {
  overhangHouse(300);
  const double z = 120.0 * 300 * 300 / 6, a = 900, span = 4000;
  const double atSupport = postLoad() * a + floorLoad() * a * a / 2;
  ASSERT_GT(atSupport, floorLoad() * span * span / 8);
  const json b = checked(lower);
  ASSERT_TRUE(b.contains("worst_span")) << b.dump();
  EXPECT_NEAR(b.at("worst_span").at("bending").at("stress").get<double>(), atSupport / z, 0.02);
  // docs/406 その 32 (lane structbase2): the larger of the two sides of the last support: the span's own with M / L, the end's load
  const double q = std::max(floorLoad() * span / 2 + atSupport / span, postLoad() + floorLoad() * a);
  EXPECT_NEAR(b.at("worst_span").at("shear").at("stress").get<double>(), 1.5 * q / (120 * 300), 0.01);
  EXPECT_NE(b.at("text").get<std::string>().find("持ち出した所"), std::string::npos);
  const json members = inMembers(lower);
  for (const auto& c : members.at("cases"))
    if (c.at("case") == "long_always") { EXPECT_NEAR(c.at("bending").at("m_knm").get<double>(), atSupport / 1e6, 0.02); }
  // the check with the cuts: the same moment, and never within while the cuts there are not looked at
  const json d = detail(lower);
  bool seen = false;
  for (const auto& c : d.at("spans")[0].at("checks"))
    if (c.at("what") == "bending" && c.at("case") == "long_always" && c.at("where") == "欠き取りの無い断面") {
      seen = true;
      EXPECT_NEAR(c.at("value").get<double>(), atSupport / z, 0.02);
    }
  EXPECT_TRUE(seen);
  // lane structbase2: the last support is right over a post: its joint takes the beam's own shear, the larger side
  for (const auto& c : d.at("spans")[0].at("checks"))
    if (c.at("what") == "shear" && c.at("case") == "long_always" && c.at("where") == "終端") { EXPECT_NEAR(c.at("value").get<double>(), q / 1000, 0.01) << c; }
  EXPECT_NE(d.at("missing").dump().find("欠き取り"), std::string::npos) << d.at("missing");  // (what is cut over that post: lane structfig1)
}

// Lane structfig1: with the cuts told, the beam over the last post is worked out there: the post's ほぞ in its foot, the top pulled.
TEST_F(StructAudit1Beam, TheBeamOverItsLastPostIsLookedAtWithItsMortise) {
  overhangHouse(300);
  const auto src = [](json j) { return j["source"] = "計算テストの仮の値", j; };
  ok("set_beam_detail", {{"notches", {{"beam_side", src({{"across_mm", 15}, {"down_mm", 150}})}, {"post_top", src({{"across_mm", 30}, {"down_mm", 90}})}, {"bolt", src({{"diameter_mm", 0}})}}},
                         {"joints", {{"beam", src({{"hardware_kn", 25}})}, {"through_column", src({{"hardware_kn", 25}})}, {"splice", src({{"hardware_kn", 25}})}, {"corner", src({{"hardware_kn", 25}})}}}});
  const json d = detail(lower);
  EXPECT_EQ(d.at("missing").dump().find("持ち出し"), std::string::npos) << d.at("missing");
  double moment = 0;
  for (const auto& s : beamSpanForces(m.document(), std::nullopt))
    if (s.id == d.at("id")) moment = s.pastMomentNmm[1];
  ASSERT_GT(moment, 1e6);
  // 120 x 300 less 30 x 90 from its foot
  const double a = 120 * 300 - 30 * 90, y = (120 * 300 * 150.0 - 30 * 90 * 255.0) / a;  // from the top
  const double i = 120 * std::pow(300, 3) / 12 + 120 * 300 * std::pow(150 - y, 2) - 30 * std::pow(90, 3) / 12 - 30 * 90 * std::pow(255 - y, 2), z = i / std::max(y, 300 - y);
  bool seen = false;
  for (const auto& c : d.at("spans")[0].at("checks"))
    if (c.at("what") == "bending" && c.at("case") == "long_always" && c.at("where").get<std::string>().find("付け根") != std::string::npos) {
      seen = true;
      EXPECT_NEAR(c.at("value").get<double>(), moment / z, moment / z * 0.002) << c;
    }
  EXPECT_TRUE(seen) << d.dump().substr(0, 1500);
}

// Lane structfig1: a roof on 登り梁 (1,000 apart, on the 桁 and on a 棟木 with its own posts): the level span's bending, and the reactions go to
// the 棟木 as points. What lies on a 登り梁, or a 棟木 with no posts, leaves it open.
TEST_F(StructAudit1Beam, ARoofOnSlopedBeamsGoesDownByTheirReactions) {
  constexpr double rise = 0.4, half = 90;
  const double up = half * std::sqrt(1 + rise * rise);
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "gable"}, {"height", 3000 + 2 * up}, {"pitch", 4}, {"eave", 100}, {"gable_eave", 100}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  std::vector<ObjectId> ridgePosts;
  for (double x : {0.0, 3000.0, 6000.0}) {
    for (double y : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 2760});
    ridgePosts.push_back(member("column", {x, 2000, 540}, {x, 2000, 3560}));
  }
  for (double y : {0.0, 4000.0}) member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
  const auto ridge = member("ridge", {0, 2000, 3800}, {6000, 2000, 3800}, 120, 240);
  ObjectId middle;
  for (int k = 0; k <= 6; ++k) {
    const auto one = member("sloped_beam", {k * 1000.0, 0, 3000 + up}, {k * 1000.0, 2000, 3800 + up}, 120, 2 * half);
    member("sloped_beam", {k * 1000.0, 4000, 3000 + up}, {k * 1000.0, 2000, 3800 + up}, 120, 2 * half);
    if (k == 2) middle = one;
  }
  timber();
  const auto span = [&](const ObjectId& id) {
    for (const auto& s : beamSpanForces(m.document(), std::nullopt))
      if (std::find(s.pieces.begin(), s.pieces.end(), id) != s.pieces.end()) return s;
    return BeamSpanForces{};
  };
  // (and the もや of 令第84条, 100: the 棟木 goes 3,000 from post to post)
  const double w = (loadValueFor(m.document(), "roof:metal_standing_seam").value + 100) * std::sqrt(1 + rise * rise) / 1000;  // N/mm of plan, 1 m wide
  const auto s = span(middle);
  ASSERT_TRUE(s.known) << json(s.missing).dump();
  EXPECT_NEAR(s.rise, rise, 1e-6);
  EXPECT_NEAR(s.depthMm, 180, 0.01);
  EXPECT_NEAR(s.spanMm, 2000, 1);
  EXPECT_NEAR(s.momentNmm, w * 2000 * 2000 / 8, w * 2000 * 2000 / 8 * 0.02);
  const double axial = 2 * s.shearN * rise / std::sqrt(1 + rise * rise) / (120 * 180);
  EXPECT_NEAR(s.slopeStress(s.shearN), axial, axial * 1e-6);
  EXPECT_EQ(checked(middle).at("status"), "within") << checked(middle).dump();
  const auto top = span(ridge);  // posts at 0 and 3000, a pair of 登り梁 at 1000 and at 2000: each pair hands it w x 2000
  ASSERT_TRUE(top.known) << json(top.missing).dump();
  EXPECT_NEAR(top.momentNmm, w * 2000 * 1000, w * 2000 * 1000 * 0.03);
  EXPECT_LT(top.stressLoads.size(), 12U);  // (points, not the roof's cells)
  // a 母屋 on them: it is not read where its load goes
  const auto purlin = member("purlin", {0, 1000, 3400 + 2 * up + 104}, {6000, 1000, 3400 + 2 * up + 104}, 105, 105);
  EXPECT_EQ(checked(middle).at("status"), "not_evaluated");
  EXPECT_NE(checked(ridge).at("status"), "over");
  ok("delete", {{"ids", {purlin}}});
  ASSERT_EQ(checked(middle).at("status"), "within");
  ok("delete", {{"ids", ridgePosts}});
  EXPECT_EQ(checked(middle).at("status"), "not_evaluated");
  EXPECT_EQ(checked(ridge).at("status"), "not_evaluated");
}

// A 母屋 going 900 past its last 束, and the roof 300 past the 母屋: G + P and S both bend it over the 束, more than in the span.
TEST_F(StructAudit1Beam, TheRoofAndItsSnowPastTheLastPostBendThePurlinThere) {
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000},
                                       {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  for (double y : {0.0, 4000.0}) {
    for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760});
    member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
  }
  const auto purlin = member("purlin", {0, 2000, 3500}, {6000, 2000, 3500}, 105, 105);
  for (double x : {900.0, 3000.0, 5100.0}) member("roof_post", {x, 2000, 3000}, {x, 2000, 3395}, 105);
  timber();
  json always, snow;
  const json r = inMembers(purlin);
  for (const auto& c : r.at("cases")) {
    if (c.at("case") == "long_always") always = c;
    if (c.at("case") == "short_snow") snow = c;
  }
  ASSERT_TRUE(always.at("bending").is_object() && snow.at("bending").is_object()) << r.dump();
  const double w = 30 * 20 * 1920 / 1e6;  // N/mm: 30 cm x 20 N/m2 on 1 m of plan each side, less what the two eaves of 400 lift (400^2 / 2 / 2000 each)
  const double turn = w * 900 * 900 / 2 + w * 300 * 900;
  ASSERT_GT(turn, w * 2100 * 2100 / 8);
  EXPECT_NEAR(snow.at("bending").at("m_knm").get<double>() - always.at("bending").at("m_knm").get<double>(), turn / 1e6, turn / 1e6 * 0.02);
}

// A beam held at one end only does not tell what it hands down: the beam under that end was told without it.
TEST_F(StructAudit1Beam, ABeamHeldAtOneEndLeavesTheOneUnderItOpen) {
  ObjectId girder;
  for (double y : {0.0, 2000.0}) {
    for (double x : {0.0, 3000.0}) member("column", {x, y, 540}, {x, y, 2700});
    const auto id = member("floor_beam", {0, y, 3000}, {3000, y, 3000}, 120, 300);
    if (y == 0) girder = id;
  }
  timber();
  EXPECT_EQ(checked(girder).at("status"), "within") << checked(girder).dump();
  member("floor_beam", {1500, -60, 3000}, {1500, -1500, 3000}, 120, 240);
  EXPECT_EQ(checked(girder).at("status"), "not_evaluated") << checked(girder).dump();
  EXPECT_NE(checked(girder).at("reason").get<std::string>().find("載る柱・梁の荷重"), std::string::npos);
}

// The box of a slanted beam is not its section: 1,000 mm and more of "width" made it pass.
TEST_F(StructAudit1Beam, ASlantedBeamIsNotReadAsItsBox) {
  member("column", {0, 0, 540}, {0, 0, 2760});
  member("column", {4000, 2500, 540}, {4000, 2500, 2760});
  const auto across = member("floor_beam", {0, 0, 3000}, {4000, 2500, 3000}, 120, 240);
  const auto up = member("roof_beam", {0, 8000, 3000}, {4000, 8000, 4200}, 120, 240);
  const auto straight = member("floor_beam", {0, 5000, 3000}, {4000, 5000, 3000}, 120, 240);
  timber();
  for (const auto& id : {across, up}) {
    const json b = checked(id);
    EXPECT_EQ(b.at("status"), "not_evaluated");
    EXPECT_NE(b.at("reason").get<std::string>().find("まっすぐでない"), std::string::npos) << b.at("reason");
    EXPECT_EQ(detail(id).at("status"), "not_evaluated");
  }
  EXPECT_EQ(checked(straight).at("reason").get<std::string>().find("まっすぐでない"), std::string::npos);
}

// No load found is not a load of 0: a beam alone with no other beside it was within at 0 %.
TEST_F(StructAudit1Beam, ABeamWithNoLoadFoundIsNotWithin) {
  for (double x : {0.0, 3000.0}) member("column", {x, 0, 540}, {x, 0, 2760});
  const auto id = member("floor_beam", {0, 0, 3000}, {3000, 0, 3000}, 120, 240);
  timber();
  const json b = checked(id);
  EXPECT_EQ(b.at("status"), "not_evaluated") << b.dump();
  EXPECT_NE(b.at("reason").get<std::string>().find("1 つも読めません"), std::string::npos);
  EXPECT_NE(json::parse(allBeamChecks(m.document())).at("assumptions").dump().find("床を受けると読めなかった"), std::string::npos);
}

// A bearing wall on an end past the last support is named: its pair of forces was cut off at the support.
TEST_F(StructAudit1Beam, AWallOnAnEndPastTheSupportIsNamed) {
  overhangHouse(300);
  ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 540}, {"", "2FL", 3000}}));
  const auto storey = [](const char* id) {
    return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 10}, {"weight_kn", 40}, {"wind_x_m2", 8}, {"wind_y_m2", 8}, {"walls_complete", true}, {"plan", {{"x", {0, 4900}}, {"y", {0, 2000}}}}};
  };
  const auto walls = [&](double from, double to) {
    const json w = {{"id", "a"}, {"floor", "2"}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {from, 0}}, {"end", {to, 0}}, {"height_mm", 2800}, {"verified", true}};
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                            {"floors", json::array({storey("1"), storey("2")})}, {"walls", json::array({w})}}}});
  };
  walls(4000, 4900);
  EXPECT_NE(detail(lower).at("missing").dump().find("持ち出した所に載る耐力壁"), std::string::npos) << detail(lower).at("missing");
  walls(3000, 4000);
  EXPECT_EQ(detail(lower).at("missing").dump().find("持ち出した所に載る耐力壁"), std::string::npos) << detail(lower).at("missing");
}

// A cut given off the beam (the distance from its end in place of the model's X) was dropped, and the beam stayed within.
TEST_F(StructAudit1Beam, ACutGivenOffTheBeamIsNotDropped) {
  ObjectId id;
  for (double y : {0.0, 1820.0}) {
    for (double x : {5000.0, 8640.0}) member("column", {x, y, 540}, {x, y, 2580});
    const auto made = member("floor_beam", {5000, y, 3000}, {8640, y, 3000}, 120, 420);
    if (y == 0) id = made;
  }
  timber();
  const auto cutAt = [&](double at) {
    ok("set_beam_detail", {{"places", {{"member:" + id, json::array({{{"at_mm", at}, {"along_mm", 105}, {"cuts", json::array({{{"face", "bottom"}, {"across_mm", 120}, {"down_mm", 300}}})}}})}}}});
    return detail(id);
  };
  EXPECT_EQ(detail(id).at("long_status"), "within") << detail(id).at("missing");
  EXPECT_EQ(cutAt(6500).at("long_status"), "over");
  const json off = cutAt(1500);
  EXPECT_EQ(off.at("long_status"), "not_evaluated");
  EXPECT_NE(off.at("missing").dump().find("の外です"), std::string::npos) << off.at("missing");
}

// Numbers of a separate working (Python: the beam looked at every half mm, the section in 27,000 strips).
TEST_F(StructAudit1Beam, TheMechanicsAgreeWithASeparateWorking) {
  const std::vector<BeamPanel> walls = {{0, 900, 4.2, 2750}, {900, 2100, 1.1, 2750}, {2700, 3600, 6.3, 2750}};
  std::vector<BeamPanel> back = walls;
  for (auto& w : back) w.shearKnM = -w.shearKnM;
  for (const auto& list : {walls, back}) {
    const PanelEffect f = panelsOnBeam(3600, list);
    EXPECT_NEAR(f.momentKnm, 8.188125, 1e-3);
    EXPECT_NEAR(f.shearKn, 9.097917, 1e-3);
    EXPECT_NEAR(f.startKn, 3.322917, 1e-3);
    EXPECT_NEAR(f.endKn, 9.097917, 1e-3);
  }
  const NetSection n = netSection(105, 270, {{80, 105, 0, 160}, {37.5, 67.5, 0, 100}, {0, 105, 250, 270}});
  EXPECT_NEAR(n.area, 19250, 1);
  EXPECT_NEAR(n.inertia, 92189637.0, 92189637.0 * 1e-5);
  EXPECT_NEAR(n.modulus, 631267.4, 631267.4 * 1e-5);
}
