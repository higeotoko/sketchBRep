// Lane fbeam1 (docs/lanes/structurecalc.md): the foundation beams and the slab: the formulas and houses made here against hand calculations,
// what is missing named, never a pass.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationBeam.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double kPi = 3.14159265358979323846;
const char* kTest = "計算テストの仮の値";

json value(const char* key, double v) { return {{key, v}, {"source", kTest}}; }
json barsOf() {  // D13 x 2 above and below, D10 @200 hooked, D13 @200 in the slab
  return {{"top", {{"bar", "D13"}, {"count", 2}}}, {"bottom", {{"bar", "D13"}, {"count", 2}}}, {"vertical", {{"bar", "D10"}, {"pitch", 200}, {"hook", true}}},
          {"slab", {{"bar", "D13"}, {"pitch", 200}}}, {"grade", "SD295A"}, {"concrete_fc", 21}, {"cover_stem", 40}, {"cover_base", 60}};
}
json wall(const char* id, const char* floor, const char* direction, std::vector<double> a, std::vector<double> b, double height, const char* spec = "plywood_n50_150") {
  json w = {{"id", id}, {"floor", floor}, {"direction", direction}, {"spec", spec}, {"start", a}, {"end", b}, {"verified", true}};
  if (height > 0) w["height_mm"] = height;
  return w;
}

struct Fbeam1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // A foundation on sills alone (no post stands on it): a ring w x h and, when asked, one across at x = `across`.
  void ring(double w, double h, double across = 0, const char* type = "mat", json rebar = barsOf(), json more = json::object(), double stub = 0) {
    json ids = json::array();
    const auto sill = [&](gp_Pnt a, gp_Pnt b) {
      Modeler::MemberSpec s;
      s.start = a, s.end = b, s.section.width = s.section.depth = 120, s.up = gp::DZ(), s.anchor.up = 1, s.role = "sill", s.materialClass = "timber";
      ids.push_back(*m.createMember(s));
    };
    sill({0, 0, 540}, {w, 0, 540}), sill({w, 0, 540}, {w, h, 540}), sill({w, h, 540}, {0, h, 540}), sill({0, h, 540}, {0, 0, 540});
    if (across > 0) sill({across, 0, 540}, {across, h, 540});
    if (stub > 0) sill({w / 2, 0, 540}, {w / 2, stub, 540});
    json inputs = {{"type", type}, {"sources", ids}, {"rebar", rebar}, {"passages_auto", false}};
    inputs.update(more);
    const auto made = m.generateFoundation(json{{"inputs", inputs}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  void walls(json list, bool complete = true) {
    const auto floor = [&](const char* id) {
      return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 40}, {"weight_kn", 60}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", complete}, {"plan", {{"x", {0, 7280}}, {"y", {0, 5460}}}}};
    };
    const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                               {"floors", {floor("1"), floor("2")}}, {"walls", list}}.dump());
    ASSERT_TRUE(set) << set.message();
  }
  // This chapter alone, without the ones before it (they are joined on by StructuralChain.h: tests/test_link1.cpp).
  json report() {
    const FoundationBeamAnswers none;
    return json::parse(foundationBeamReport(m.document(), nullptr, &none));
  }
  static json beam(const json& r, const std::string& key) {
    for (const auto& b : r.at("beams"))
      if (b.at("key") == key) return b;
    ADD_FAILURE() << key << " " << r.dump().substr(0, 1500);
    return json();
  }
  static json check(const json& of, const std::string& id) {
    for (const auto& c : of.at("checks"))
      if (c.at("id") == id) return c;
    ADD_FAILURE() << id << " " << of.dump().substr(0, 1500);
    return json();
  }
  static double number(const json& check, const char* key = "value") {
    if (check.is_object() && check.contains(key) && check.at(key).is_number()) return check.at(key).get<double>();
    ADD_FAILURE() << key << " " << check.dump();
    return std::nan("");
  }
};
const double kD13 = kPi * 12.7 * 12.7 / 4, kD10 = kPi * 9.53 * 9.53 / 4;
}  // namespace

// ---- The formulas ----
TEST(Fbeam1Formula, TheLawsStresses) {
  const auto a = rebarStress("sd295a", true, 13);
  ASSERT_TRUE(a);
  EXPECT_EQ(a->grade, "SD295A");
  EXPECT_NEAR(a->longTension, 295 / 1.5, 1e-9);
  EXPECT_NEAR(a->shortTension, 295, 1e-9);
  EXPECT_NEAR(a->longShear, 195, 1e-9);
  const auto b = rebarStress("SD345", true, 32), c = rebarStress("SD345", true, 25), r = rebarStress("SR295", false, 9);
  ASSERT_TRUE(b && c && r);
  EXPECT_NEAR(b->longTension, 195, 1e-9);  // over 28 mm
  EXPECT_NEAR(c->longTension, 215, 1e-9);
  EXPECT_NEAR(r->longTension, 155, 1e-9);
  EXPECT_NEAR(r->shortShear, 295, 1e-9);
  ASSERT_TRUE(rebarStress("SD295", true, 13));  // docs/406 その 41: today's name, as 295
  EXPECT_NEAR(rebarStress("SD295", true, 13)->longTension, 295 / 1.5, 1e-9);
  EXPECT_FALSE(rebarStress("SD345", false, 13));
  EXPECT_NEAR(concreteShearStress(18, false), 0.6, 1e-12);
  EXPECT_NEAR(concreteShearStress(24, false), 0.73, 1e-12);
  EXPECT_NEAR(concreteShearStress(24, true), 1.46, 1e-12);
  EXPECT_NEAR(*barAreaMm2(true, 13), kD13, 1e-9);
  EXPECT_FALSE(barAreaMm2(true, 14));
}

TEST(Fbeam1Formula, SectionsByHand) {
  // 200 x 500, 400 mm2 50 from the face: 400 x 200 x 7/8 x 450 = 31.5 kN·m.
  EXPECT_NEAR(bendingCapacityKnm(200, 500, {400, 50}, 200), 31.5, 1e-9);
  // With n = 15: k = 30, x = -30 + sqrt(900 + 60 x 450) = 137.03; b x fc/2 (d − x/3) at fc 4: 22.16 kN·m, the smaller.
  const double x = -30 + std::sqrt(900.0 + 27000);
  EXPECT_NEAR(bendingCapacityKnm(200, 500, {400, 50}, 200, 15, 4), 200 * x * 2 * (450 - x / 3) / 1e6, 1e-9);
  EXPECT_NEAR(bendingCapacityKnm(200, 500, {400, 50}, 200, 15, 40), 31.5, 1e-9);
  EXPECT_NEAR(shearSpanFactor(10, 20, 500), 2, 1e-12);        // M / Qd = 1
  EXPECT_NEAR(shearSpanFactor(20, 20, 500), 4.0 / 3, 1e-12);  // 2
  EXPECT_NEAR(shearSpanFactor(100, 20, 500), 1, 1e-12);
  EXPECT_NEAR(shearSpanFactor(0, 20, 500), 2, 1e-12);
  EXPECT_NEAR(shearCapacityKn(200, 400, 1.5, 0.7, 195, 0.004, false), 200 * 400 * (1.05 + 0.5 * 195 * 0.002) / 1000, 1e-9);
  EXPECT_NEAR(shearCapacityKn(200, 400, 1, 0.7, 195, 0.001, false), 56, 1e-9);  // under 0.2%: the concrete alone
  EXPECT_NEAR(shearCapacityKn(200, 400, 1, 0.7, 195, 0.02, false), 200 * 400 * (0.7 + 0.5 * 195 * 0.004) / 1000, 1e-9);
  EXPECT_NEAR(shearCapacityKn(200, 400, 1, 1.4, 295, 0.02, true), 200 * 400 * (1.4 + 0.5 * 295 * 0.010) / 1000, 1e-9);
}

TEST(Fbeam1Formula, BeamsByHand) {
  const SpanForces even = spanForces(4, std::vector<double>(48, 3));
  EXPECT_NEAR(even.load, 12, 1e-9);
  EXPECT_NEAR(even.start, 6, 1e-9);
  EXPECT_NEAR(even.middle, 6, 1e-9);         // w L²/8
  EXPECT_NEAR(even.fixedStart, 4, 1e-9);     // w L²/12
  EXPECT_NEAR(even.shear.back(), -6, 1e-9);
  // Two feet, 10 up at 1 and 10 down at 2 on 4 m: the ends −2.5 and +2.5, M −2.5 at 1, +5 at 2.
  const FeetForces f = feetForces(4, {{1, 10}, {2, -10}});
  EXPECT_NEAR(f.startReaction, -2.5, 1e-12);
  EXPECT_NEAR(f.endReaction, 2.5, 1e-12);
  EXPECT_NEAR(f.momentAt(1), -2.5, 1e-12);
  EXPECT_NEAR(f.momentAt(2), 5, 1e-12);
  EXPECT_NEAR(f.momentAt(4), 0, 1e-12);
  EXPECT_NEAR(f.shearAfter(1.5), 7.5, 1e-12);
}

// The plate against the textbooks' elastic plate (Timoshenko): a square on four pins 0.0479 (ν 0.3), clamped 0.0513 at the edges.
TEST(Fbeam1Formula, PlateAgainstTheKnownOnes) {
  const auto pinned = plateMoments(1, {false, false, false, false}, 0.3), clamped = plateMoments(1, {true, true, true, true}, 0.3);
  EXPECT_NEAR(pinned.xMiddle, 0.0479, 0.0003);
  EXPECT_NEAR(pinned.xMiddle, pinned.yMiddle, 1e-6);
  EXPECT_NEAR(pinned.xEnd, 0, 1e-9);
  EXPECT_NEAR(clamped.xStart, 0.0513, 0.0005);
  EXPECT_NEAR(clamped.xMiddle, 0.0229, 0.0003);
  const auto strip = plateMoments(8, {true, true, false, false}, 0);  // very long: a fixed strip, 1/12 and 1/24
  EXPECT_NEAR(strip.xStart, 1.0 / 12, 0.001);
  EXPECT_NEAR(strip.xMiddle, 1.0 / 24, 0.001);
  const auto one = plateMoments(1.5, {true, false, false, false}, 0.2), other = plateMoments(1.5, {false, true, false, false}, 0.2);
  EXPECT_NEAR(one.xStart, other.xEnd, 1e-6);  // the same turned about
  EXPECT_NEAR(one.xEnd, 0, 1e-9);
}

// ---- A slab of 4 x 3 m, no post: the long-term forces ----
TEST_F(Fbeam1, LongTermByHand) {
  ring(4000, 3000);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  const json r = report();
  ASSERT_EQ(r.at("beams").size(), 4u);
  ASSERT_EQ(r.at("slabs").size(), 1u);
  double all = 0;
  for (const auto& b : r.at("beams")) all += b.at("load_kn").get<double>();
  EXPECT_NEAR(all, 10 * 12, 0.02);  // the whole push on the slab, once
  // The 3 m side: a triangle 15 kN/m high. W 22.5, Q 11.25, M = W L/6 = 11.25, fixed ends 5/96 q L² = 7.031.
  const json side = beam(r, "0,0/0,3000");
  EXPECT_EQ(side.at("place"), "外周");
  EXPECT_NEAR(side.at("load_kn").get<double>(), 22.5, 0.01);
  EXPECT_NEAR(number(check(side, "long_shear")), 11.25, 0.01);
  EXPECT_NEAR(number(check(side, "long_top")), 11.25, 0.02);
  EXPECT_NEAR(number(check(side, "long_bottom")), 5.0 / 96 * 15 * 9, 0.01);
  // The 4 m side: 15 kN/m over the middle metre, 1.5 m slopes. W 37.5; M = q (3 L² − 4 a²)/24 = 24.375.
  const json low = beam(r, "0,0/4000,0");
  EXPECT_NEAR(low.at("load_kn").get<double>(), 37.5, 0.01);
  EXPECT_NEAR(number(check(low, "long_top")), 15.0 / 24 * (3 * 16 - 4 * 2.25), 0.03);
  // The section: 立上り 400 + 底盤 150 + the outer beam below; 40 + 10 + 6.5 above, 60 + 10 + 6.5 below.
  const double depth = low.at("section").at("depth_mm"), up = depth - 56.5, down = depth - 76.5, b = low.at("section").at("b_mm");
  EXPECT_NEAR(number(check(low, "long_top"), "limit"), 2 * kD13 * 295 / 1.5 * 7 / 8 * up / 1e6, 1e-6);
  EXPECT_NEAR(number(check(low, "long_bottom"), "limit"), 2 * kD13 * 295 / 1.5 * 7 / 8 * down / 1e6, 1e-6);
  EXPECT_NEAR(number(check(low, "short_bottom"), "limit"), 2 * kD13 * 295 * 7 / 8 * down / 1e6, 1e-6);
  const double pw = kD10 / (b * 200), q = number(check(low, "long_shear")), mo = number(check(low, "long_top"));
  const double alpha = std::min(2.0, std::max(1.0, 4 / (mo / (q * down / 1000) + 1)));
  EXPECT_NEAR(number(check(low, "long_shear"), "limit"), b * 7 / 8 * down * (alpha * 0.7 + 0.5 * 195 * (pw - 0.002)) / 1000, 1e-6);
  EXPECT_NEAR(number(check(low, "long_top"), "ratio"), mo / number(check(low, "long_top"), "limit"), 1e-12);
  EXPECT_NE(check(low, "long_shear").at("text").get<std::string>().find("wft"), std::string::npos);
  // No walls in the wall calculation: the short term is not made up.
  EXPECT_EQ(check(low, "short_shear").at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("耐力壁"), std::string::npos);
}

TEST_F(Fbeam1, VerticalBarsWithoutAHookAreNotCounted) {
  json loose = barsOf();
  loose["vertical"] = {{"bar", "D10"}, {"pitch", 200}};
  ring(4000, 3000, 0, "mat", loose);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  const json low = beam(report(), "0,0/0,3000"), c = check(low, "long_shear");
  const double down = low.at("section").at("depth_mm").get<double>() - 76.5;
  const double alpha = std::min(2.0, std::max(1.0, 4 / (11.25 / (11.25 * down / 1000) + 1)));
  EXPECT_NEAR(number(c, "limit"), low.at("section").at("b_mm").get<double>() * 7 / 8 * down * alpha * 0.7 / 1000, 0.05);
  EXPECT_NE(c.at("text").get<std::string>().find("数えない"), std::string::npos);
}

// The load the person decides: w for Q, w_A for the middle, w_B for the ends.
TEST_F(Fbeam1, TheOwnersLoadIsTakenFirst) {
  ring(4000, 3000);
  ok("set_foundation_beams", {{"beams", {{"0,0/4000,0", {{"w_kn_m", 12}, {"wa_kn_m", 9}, {"wb_kn_m", 6}, {"top", {{"bar", "D16"}, {"count", 1}}}, {"source", kTest}}}}}});
  const json r = report(), b = beam(r, "0,0/4000,0");
  EXPECT_NEAR(number(check(b, "long_shear")), 24, 1e-6);
  EXPECT_NEAR(number(check(b, "long_top")), 9 * 16 / 8.0, 1e-6);
  EXPECT_NEAR(number(check(b, "long_bottom")), 6 * 16 / 12.0, 1e-6);
  EXPECT_EQ(b.at("section").at("top").at("bars"), "1-D16");
  EXPECT_EQ(check(beam(r, "0,0/0,3000"), "long_shear").at("status"), "not_evaluated");  // the others still want the 接地圧
}

// A 立上り that ends free: no share of the push is made up for it; with the person's load it is a cantilever, w L and w L²/2.
TEST_F(Fbeam1, AFreeEndedOneIsACantilever) {
  ring(4000, 3000, 0, "mat", barsOf(), json::object(), 1000);
  walls(json::array({wall("A", "1", "Y", {2000, 0}, {2000, 910}, 2800)}));
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  json r = report();
  ASSERT_EQ(r.at("beams").size(), 5u);  // the side it stands on is still one beam: a free end holds nothing
  json b = beam(r, "2000,0/2000,1000");
  EXPECT_TRUE(b.at("cantilever").get<bool>());
  EXPECT_EQ(check(b, "long_top").at("status"), "not_evaluated");
  double all = 0;
  for (const auto& one : r.at("beams"))
    if (one.at("load_kn").is_number()) all += one.at("load_kn").get<double>();
  EXPECT_NEAR(all, 120, 0.02);  // the whole push on the ring all the same
  ok("set_foundation_beams", {{"beams", {{"2000,0/2000,1000", {{"w_kn_m", 7}, {"source", kTest}}}}}});
  b = beam(report(), "2000,0/2000,1000");
  EXPECT_NEAR(number(check(b, "long_shear")), 7, 1e-6);
  EXPECT_NEAR(number(check(b, "long_top")), 3.5, 1e-6);
  EXPECT_NEAR(number(check(b, "long_bottom")), 3.5, 1e-6);
  EXPECT_EQ(check(b, "short_shear").at("status"), "not_evaluated");  // a wall on it is not worked out
}

// ---- The walls' feet ----
TEST_F(Fbeam1, ShortTermByHand) {
  ring(4000, 3000);
  // w = 6 kN/m by hand on the 4 m beam; a wall of 2.5 x 1.96 x 1 m = 4.9 kN, 2.8 m high from 1 to 2 m: N = 0.5 x 4.9 x 2.8 = 6.86.
  walls(json::array({wall("A", "1", "X", {1000, 0}, {2000, 0}, 2800)}));
  ok("set_foundation_beams", {{"beams", {{"0,0/4000,0", {{"w_kn_m", 0}, {"source", kTest}}}}}, {"pressure", {{"all", value("kn_m2", 10)}}}});
  json b = beam(report(), "0,0/4000,0");
  const double n = 6.86;
  EXPECT_NEAR(b.at("reactions_kn").at("plus")[0].get<double>(), -n / 4, 1e-9);
  EXPECT_NEAR(number(check(b, "short_shear")), n * 3 / 4, 1e-6);  // between the feet: N − N/4
  // Pushed to +: −N/4 at 1 m, +N/2 at 2 m; to −, the other way: both sides N/2.
  EXPECT_NEAR(number(check(b, "short_top")), n / 2, 1e-6);
  EXPECT_NEAR(number(check(b, "short_bottom")), n / 2, 1e-6);
  // The turning the beam takes itself (ΣNM = (1 − y) Q H / L) and what goes to the crossing beams.
  EXPECT_NEAR(b.at("nm_kn")[0].get<double>(), 0.5 * 4.9 * 2.8 / 4, 1e-9);
  // With the long-term load the beam is one span of 4 m between the crossing ones (docs/406 その 41); the wall's ends hold nothing.
  ok("set_foundation_beams", {{"beams", {{"0,0/4000,0", {{"w_kn_m", 6}, {"source", kTest}}}}}});
  b = beam(report(), "0,0/4000,0");
  ASSERT_EQ(b.at("spans").size(), 1u);
  EXPECT_NEAR(number(check(b, "long_shear")), 12, 1e-6);       // 6 x 4 / 2
  EXPECT_NEAR(number(check(b, "long_top")), 12, 1e-6);         // 6 x 16 / 8
  EXPECT_NEAR(number(check(b, "long_bottom")), 8, 1e-6);       // 6 x 16 / 12
  EXPECT_NEAR(number(check(b, "short_shear")), 12 + n / 4, 1e-4);
  EXPECT_NEAR(number(check(b, "short_bottom")), 8, 1e-4);      // at its ends, where the wall gives none
  EXPECT_NEAR(number(check(b, "short_top")), 12 + n / 2, 1e-4);  // at 2 m, pushed to −
  // A smaller short-term stress of the concrete by the person's book.
  const double twice = number(check(b, "short_shear"), "limit");
  ok("set_foundation_beams", {{"short_shear", value("ratio", 1.25)}});
  const json weaker = check(beam(report(), "0,0/4000,0"), "short_shear"), section = b.at("section");
  const double alpha = b.at("figures").at("short").at("alpha"), bj = section.at("b_mm").get<double>() * 7 / 8 * (section.at("depth_mm").get<double>() - 76.5) / 1000;
  EXPECT_NEAR(twice - number(weaker, "limit"), bj * alpha * 0.7 * 0.75, 1e-6);
  // The person's factor on the walls' shear, their y, and the wall's own two ways.
  ok("set_foundation_beams", {{"shear_factor", value("value", 1.5)}, {"walls", {{"A", {{"plus_kn", 9.8}, {"minus_kn", 0}, {"source", kTest}}}}}});
  b = beam(report(), "0,0/4000,0");
  // (no less than with the wall's ends holding it: there the ground's 6 x 1 / 2 and 6 x 2² / 12 add to the wall's)
  EXPECT_NEAR(number(check(b, "short_shear")), 1.5 * 2 * n * 3 / 4 + 3, 1e-4);
  EXPECT_NEAR(number(check(b, "short_bottom")), n + 2, 1e-4);
}

TEST_F(Fbeam1, ASingleBraceIsTakenAtItsStrongerWay) {
  ring(4000, 3000);
  walls(json::array({wall("A", "1", "X", {1000, 0}, {2000, 0}, 2800, "brace_45x90")}));
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  const json r = report();
  ASSERT_EQ(r.at("walls").size(), 1u);
  EXPECT_NEAR(r.at("walls")[0].at("qa_plus_kn").get<double>(), 2.5 * 1.96, 1e-9);  // 2 and 0.5 more when pushed
  EXPECT_NE(r.at("notes").dump().find("片掛け"), std::string::npos);
}

// The other lanes' answers, handed in: the 区画 by its name, the wall by its id, the storeys' ratios for the upper wall.
TEST_F(Fbeam1, OtherCalculationsAnswersAreTakenAndThePersonsFirst) {
  ring(4000, 3000);
  walls({wall("A", "1", "X", {1000, 0}, {2000, 0}, 2800), wall("B", "2", "X", {1000, 0}, {2000, 0}, 2800)});
  FoundationBeamAnswers a;
  a.regionKnM2["(0, 0)〜(4000, 3000)"] = 8, a.pressureFrom = "接地圧の計算";
  a.wallKn["A"] = {3, 5}, a.wallFrom = "鉛直構面";
  a.storeyRatio = {{"1/X", 0.8}, {"2/X", 0.4}};
  a.concreteF = 24, a.concreteFrom = "ほか";
  json r = json::parse(foundationBeamReport(m.document(), nullptr, &a));
  EXPECT_EQ(r.at("regions")[0].at("pressure_kn_m2"), 8);
  EXPECT_EQ(r.at("walls")[0].at("qa_minus_kn"), 5);
  EXPECT_NEAR(r.at("walls")[1].at("factor").get<double>(), 0.5, 1e-12);
  EXPECT_NEAR(r.at("walls")[1].at("n_plus_kn").get<double>(), 0.5 * 4.9 * 2.8 * 0.5, 1e-9);
  EXPECT_EQ(r.at("materials")[0].at("concrete_f_n_mm2"), 24);
  const std::string own = json{{"pressure", {{"0,0/4000,3000", value("kn_m2", 5)}, {"all", value("kn_m2", 6)}}}, {"walls", {{"A", {{"plus_kn", 1}, {"minus_kn", 2}, {"source", kTest}}}}}}.dump();
  r = json::parse(foundationBeamReport(m.document(), &own, &a));
  EXPECT_EQ(r.at("regions")[0].at("pressure_kn_m2"), 5);
  EXPECT_EQ(r.at("walls")[0].at("qa_plus_kn"), 1);
}

// A house of two storeys with its frame: 8 x 6 bays, sills inside at X = 4 and (west) Y = 3 bays.
struct Fbeam1House : Fbeam1 {
  void house(const char* type = "mat", json rebar = barsOf()) {
    const json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}, {"interior_sills", json::array({{{"from", {4, 0}}, {"to", {4, 6}}}, {{"from", {0, 3}}, {"to", {4, 3}}}})}};
    const json frame = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("generate_foundation", {{"inputs", {{"frame", frame.at("frame")}, {"type", type}, {"rebar", rebar}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
};

TEST_F(Fbeam1House, TheWholePushOnceAndOnlyTheCrossingBeamsHold) {
  house();
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 12)}}}});
  const json r = report();
  ASSERT_EQ(r.at("regions").size(), 3u);
  ASSERT_EQ(r.at("beams").size(), 10u);  // the outer ones cut where the inner ones meet them
  double all = 0;
  for (const auto& b : r.at("beams")) all += b.at("load_kn").get<double>();
  EXPECT_NEAR(all, 12 * 7.28 * 5.46, 0.05);
  // The east side, 5.46 m by a slab 3.64 m wide: a trapezoid 1.82 deep; posts at every bay hold nothing (docs/406 その 41):
  // Q = w (L − a)/2, M = w (3L² − 4a²)/24, fixed ends w (L³ − 2a²L + a³)/(12 L).
  const json east = beam(r, "7280,0/7280,5460");
  ASSERT_EQ(east.at("spans").size(), 1u);
  const double w = 12 * 1.82, whole = 5.46, a = 1.82;
  EXPECT_NEAR(number(check(east, "long_top")), w * (3 * whole * whole - 4 * a * a) / 24, 0.15);
  EXPECT_NEAR(number(check(east, "long_shear")), w * (whole - a) / 2, 0.05);
  EXPECT_NEAR(number(check(east, "long_bottom")), w * (whole * whole * whole - 2 * a * a * whole + a * a * a) / 12 / whole, 0.15);
  EXPECT_NEAR(east.at("spans")[0].at("q_kn").get<double>(), w * (whole - a) / 2, 0.05);
  EXPECT_NE(east.at("premise").get<std::string>().find("両端の交わる基礎梁だけ"), std::string::npos);
  EXPECT_NE(r.at("premise").at("text").get<std::string>().find("交わる基礎梁を足して"), std::string::npos);  // and what mends it
  EXPECT_NEAR(r.at("premise").at("longest_m").get<double>(), whole, 1e-6);
  EXPECT_EQ(r.at("rows")[1].at("part"), "前提");
  // The inner one takes both sides' and says so.
  EXPECT_EQ(beam(r, "3640,0/3640,2730").at("place"), "内部");
  EXPECT_EQ(beam(r, "3640,0/3640,2730").at("regions").size(), 2u);
}

TEST_F(Fbeam1House, AnUpperWallComesDownByThePostsBelow) {
  house();
  // On the outer line the posts stand at every 910: an upper wall from 1365 to 2275 has none under its ends.
  walls({wall("U", "2", "X", {1365, 0}, {2275, 0}, 2700), wall("Y", "2", "Y", {0, 910}, {0, 1820}, 2700)});
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 12)}}}});
  const json r = report(), b = beam(r, "0,0/3640,0");
  // N = 0.5 x 2.5 x 1.96 x 2.7 = 6.615; each end halfway between two posts: 0.91 and 1.82 take +N/2, 1.82 and 2.73 −N/2. So N/2 up at 0.91, down at 2.73.
  const double n = 6.615;
  ASSERT_EQ(b.at("feet").size(), 4u);
  const double from = -(n / 2) * (3.64 - 0.91) / 3.64 + (n / 2) * (3.64 - 2.73) / 3.64;
  EXPECT_NEAR(b.at("reactions_kn").at("plus")[0].get<double>(), from, 1e-6);
  EXPECT_EQ(b.at("spans").size(), 1u);
  EXPECT_NE(r.at("notes").dump().find("減らさず"), std::string::npos);
  // Lessened by the storeys' ratios the person gives (the upper over the lower).
  ok("set_foundation_beams", {{"storey_ratio", {{"1", {{"X", 0.9}, {"Y", 0.9}, {"source", kTest}}}, {"2", {{"X", 0.45}, {"Y", 1.8}, {"source", kTest}}}}}});
  const json less = report();
  EXPECT_NEAR(beam(less, "0,0/3640,0").at("reactions_kn").at("plus")[0].get<double>(), from / 2, 1e-6);
  EXPECT_NEAR(beam(less, "0,0/0,2730").at("reactions_kn").at("plus")[0].get<double>(), beam(r, "0,0/0,2730").at("reactions_kn").at("plus")[0].get<double>(), 1e-9);  // never made more
}

// The 人通口 the foundation has cut in its inner 立上り: what is left is the slab alone there.
TEST_F(Fbeam1House, APassageLeavesTheSlabAndMayBeReinforced) {
  house();
  walls(json::array({wall("A", "1", "X", {0, 0}, {910, 0}, 2800)}));
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 12)}}}});
  json r = report(), b = beam(r, "0,2730/3640,2730");
  ASSERT_EQ(b.at("openings").size(), 1u) << b.dump();
  json o = b.at("openings")[0];
  EXPECT_EQ(o.at("kind"), "passage");
  EXPECT_NEAR(o.at("depth_mm").get<double>(), 150, 1e-9);
  EXPECT_LT(number(check(o, "long_top"), "limit"), number(check(b, "long_top"), "limit") / 4);
  EXPECT_LE(number(check(o, "long_top")), number(check(b, "long_top")) + 1e-9);  // the forces of that place only
  EXPECT_EQ(o.at("status"), "over");
  const std::string key = o.at("key");
  ok("set_foundation_beams", {{"openings", {{key, {{"depth_mm", 450}, {"width_mm", 300}, {"top", {{"bar", "D13"}, {"count", 3}}}, {"bottom", {{"bar", "D13"}, {"count", 3}}}, {"top_face_mm", 80}, {"bottom_face_mm", 80}, {"source", kTest}}}}}});
  r = report(), b = beam(r, "0,2730/3640,2730"), o = b.at("openings")[0];
  EXPECT_NEAR(number(check(o, "long_top"), "limit"), 3 * kD13 * 295 / 1.5 * 7 / 8 * 370 / 1e6, 1e-6);
  EXPECT_NEAR(number(check(o, "long_bottom"), "limit"), 3 * kD13 * 295 / 1.5 * 7 / 8 * 370 / 1e6, 1e-6);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 4)}}}});
  r = report(), b = beam(r, "0,2730/3640,2730"), o = b.at("openings")[0];
  EXPECT_EQ(o.at("status"), "within") << o.dump();
}

TEST_F(Fbeam1, AnEntranceLowersTheSection) {
  const json made = [&] {
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"base", 600}, {"height", 2400}});
    std::string north;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("kind") || o.attributes.at("kind") != "wall") continue;
      if (m.document().worldBounds(o).CornerMin().Y() > 4 * M - 300) north = o.id;
    }
    ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {5 * M, 4 * M, 1600}}, {"width", 900}, {"height", 2000}, {"sill", 0}});
    const auto frame = [&](json args) {
      args["preview"] = false, args["expected_revision"] = m.history().revision();
      return ok("generate_frame", args);
    };
    const std::string id = frame({{"from_walls", true}}).at("frame");
    return frame({{"replace", id}, {"inputs", {{"earth_floors", json::array({{{"x", {4, 6}}, {"y", {3, 4}}}})}}}});
  }();
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == made.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  const json f = ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}, {"type", "mat"}, {"rebar", barsOf()}, {"earth_floors", json::array({{{"outline", json::array({{4 * M, 3 * M}, {6 * M, 3 * M}, {6 * M, 4 * M}, {4 * M, 4 * M}})}, {"top_z", fl - 180}}})}}},
                                            {"preview", false}, {"expected_revision", m.history().revision()}});
  ASSERT_EQ(f.at("entrances").size(), 1u);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  const json r = report();
  const json north = beam(r, "3640,3640/5460,3640");  // from the earth floor's own 立上り, on through the doorway
  ASSERT_EQ(north.at("openings").size(), 1u);
  const json& o = north.at("openings")[0];
  EXPECT_EQ(o.at("kind"), "entrance");
  EXPECT_NEAR(o.at("depth_mm").get<double>(), north.at("section").at("depth_mm").get<double>() - (f.at("top_z").get<double>() - f.at("entrances")[0].at("stem_top_z").get<double>()), 1e-6);
}

// ---- The slab ----
TEST_F(Fbeam1, TheSlabsEdgesAndItsBars) {
  ring(7000, 4000, 3000);  // 3 x 4 and 4 x 4 m, one edge of each goes on
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  json r = report();
  ASSERT_EQ(r.at("slabs").size(), 2u);
  const json& a = r.at("slabs")[0];
  EXPECT_EQ(a.at("key"), "0,0/3000,4000");
  EXPECT_NEAR(a.at("lx_m").get<double>(), 3, 1e-9);
  EXPECT_EQ(a.at("supports")[0].at("held"), "ピン");
  EXPECT_EQ(a.at("supports")[1].at("held"), "固定");
  const auto plate = plateMoments(4.0 / 3, {false, true, false, false}, 0.2);
  EXPECT_NEAR(number(check(a, "x_end")), plate.xEnd * 90, 1e-9);
  EXPECT_NEAR(number(check(a, "x_middle")), plate.xMiddle * 90, 1e-9);
  EXPECT_NEAR(number(check(a, "y_end")), 0, 1e-9);
  // One layer near the bottom: below 60 + 1.5 x 13 = 79.5, above 150 − 60 − 6.5 (its middle 66.5 from the under side).
  const double at = kD13 * 5, ft = 295 / 1.5;
  EXPECT_NEAR(number(check(a, "x_end"), "limit"), at * ft * 7 / 8 * (150 - 79.5) / 1e6, 1e-6);
  EXPECT_NEAR(number(check(a, "x_middle"), "limit"), at * ft * 7 / 8 * 66.5 / 1e6, 1e-6);
  // A table of coefficients the person puts in (made up here): M = σ Lx² / n, across the short side with the share Ly⁴/(Lx⁴+Ly⁴).
  const auto row = [](double a1, double b, double c, double d) { return json{{"x_end", a1}, {"x_mid", b}, {"y_end", c}, {"y_mid", d}}; };
  ok("set_foundation_beams", {{"slab_table", {{"fixed4", row(20, 30, 40, 50)}, {"pin1", row(21, 31, 41, 51)}, {"pin2", row(22, 32, 42, 52)}, {"pin4", row(0, 10, 0, 25)}, {"source", kTest}}}});
  r = report();
  const double share = 256.0 / (81 + 256);
  EXPECT_NEAR(number(check(r.at("slabs")[0], "x_end")), share * 90 / 22, 1e-9);  // three pinned: the ends as two pinned, the middle as four
  EXPECT_NEAR(number(check(r.at("slabs")[0], "x_middle")), share * 90 / 10, 1e-9);
  EXPECT_NEAR(number(check(r.at("slabs")[1], "x_middle")), number(check(r.at("slabs")[1], "y_middle")), 1e-9);  // a square: one value for both ways
  EXPECT_NEAR(number(check(r.at("slabs")[1], "x_middle")), 0.5 * 160 / 10, 1e-9);
  // The 区画's own bars; a slab too thin for its span is not called within.
  ok("set_foundation_beams", {{"slabs", {{"0,0/3000,4000", {{"bar", "D13"}, {"pitch", 100}, {"layers", 2}, {"source", kTest}}}}}});
  r = report();
  EXPECT_NEAR(number(check(r.at("slabs")[0], "x_middle"), "limit"), 2 * at * ft * 7 / 8 * (150 - 79.5) / 1e6, 1e-6);
  EXPECT_FALSE(r.at("slabs")[0].at("thin").get<bool>());
}

TEST_F(Fbeam1, ASlabThinnerThanAThirtiethIsNotCalledWithin) {
  ring(6000, 5000);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 0.01)}}}});
  const json r = report(), s = r.at("slabs")[0];
  EXPECT_TRUE(s.at("thin").get<bool>());  // 150 / 5000
  EXPECT_EQ(s.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("たわみ"), std::string::npos);
}

TEST_F(Fbeam1, AStripFoundationsFooting) {
  json rebar = barsOf();
  rebar.erase("slab");
  rebar["footing"] = {{"bar", "D10"}, {"pitch", 250}};
  ring(4000, 3000, 0, "strip", rebar, {{"footing_width", 450}, {"footing_thickness", 150}, {"stem_width", 150}});
  json r = report();
  EXPECT_NE(r.at("missing").dump().find("布基礎の接地圧"), std::string::npos);
  EXPECT_TRUE(r.at("slabs").empty());
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 30)}, {"0,0/4000,0", value("kn_m2", 40)}}}});
  r = report();
  ASSERT_EQ(r.at("footings").size(), 4u);
  for (const auto& f : r.at("footings")) {
    const double sigma = f.at("key") == "0,0/4000,0" ? 40 : 30;  // stands out 150 mm
    EXPECT_NEAR(number(check(f, "bending")), sigma * 0.15 * 0.15 / 2, 1e-9);
    EXPECT_NEAR(number(check(f, "shear")), sigma * 0.15, 1e-9);
    EXPECT_NEAR(number(check(f, "bending"), "limit"), kD10 * 4 * 295 / 1.5 * 7 / 8 * (150 - 65) / 1e6, 1e-6);
    EXPECT_NEAR(number(check(f, "shear"), "limit"), 1000 * 7.0 / 8 * 85 * 0.7 / 1000, 1e-6);
  }
  EXPECT_NEAR(beam(r, "0,0/4000,0").at("load_kn").get<double>(), 40 * 0.45 * 4, 1e-6);
}

// ---- What is not there ----
TEST_F(Fbeam1, WhatIsMissingIsNamedAndNothingIsMadeUp) {
  EXPECT_EQ(report().at("status"), "none");
  ring(4000, 3000, 0, "mat", json::object());
  json r = report();
  EXPECT_EQ(r.at("status"), "not_evaluated");
  std::string missing = r.at("missing").dump();
  for (const char* word : {"上端主筋", "下端主筋", "鉄筋の種類", "設計基準強度", "かぶり", "接地圧", "底盤の補強筋", "耐力壁"}) EXPECT_NE(missing.find(word), std::string::npos) << word << " " << missing;
  for (const auto& b : r.at("beams"))
    for (const auto& c : b.at("checks")) EXPECT_EQ(c.at("status"), "not_evaluated");
}

TEST_F(Fbeam1, TheShortTermWantsEveryWallAndItsHeight) {
  ring(4000, 3000);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  walls(json::array({wall("A", "1", "X", {1000, 0}, {2000, 0}, 0)}));
  json r = report();
  EXPECT_EQ(check(beam(r, "0,0/4000,0"), "short_shear").at("status"), "not_evaluated");  // its height is not known
  EXPECT_NE(check(beam(r, "0,3000/4000,3000"), "short_shear").at("status"), "not_evaluated");  // no wall on this one
  EXPECT_NE(r.at("missing").dump().find("壁 Aの高さ"), std::string::npos) << r.at("missing").dump();
  walls(json::array({wall("A", "1", "X", {1000, 0}, {2000, 0}, 2800)}), false);
  r = report();
  EXPECT_EQ(check(beam(r, "0,3000/4000,3000"), "short_shear").at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("全部入れたという印"), std::string::npos);
  EXPECT_NE(check(beam(r, "0,0/4000,0"), "long_shear").at("status"), "not_evaluated");  // the long term does not wait for them
}

// docs/406 その 41: SD295, the name of today, is 295 in every chapter, and that the notice has the former names is said once.
TEST_F(Fbeam1, TheNameSD295IsTakenAs295AndSaidOnce) {
  json rebar = barsOf();
  rebar["grade"] = "SD295";
  ring(4000, 3000, 0, "mat", rebar);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  const json now = report();
  EXPECT_NE(check(beam(now, "0,0/4000,0"), "long_top").at("status"), "not_evaluated");
  EXPECT_EQ(now.dump().find("前の名前"), std::string::npos);
  const auto told = [&] {
    int n = 0;
    const json stress = ok("ground_stress");
    for (const auto& line : stress.at("rows")) n += line.at("value").get<std::string>().find("前の名前（SD295A・SD295B）") != std::string::npos;
    return n;
  };
  EXPECT_EQ(told(), 1);
  EXPECT_NEAR(ok("ground_stress").at("rebar").at("f_n_mm2").get<double>(), 295, 1e-9);
  ok("set_foundation_beams", {{"steel", {{"grade", "SD295A"}, {"source", kTest}}}});
  EXPECT_NEAR(number(check(beam(report(), "0,0/4000,0"), "long_top")), number(check(beam(now, "0,0/4000,0"), "long_top")), 1e-12);
  EXPECT_NEAR(number(check(beam(report(), "0,0/4000,0"), "long_top"), "limit"), number(check(beam(now, "0,0/4000,0"), "long_top"), "limit"), 1e-12);
  ok("set_ground_stress", {{"rebar", {{"grade", "SD345"}, {"source", kTest}}}});
  EXPECT_EQ(told(), 0);
}

TEST_F(Fbeam1, AFoundationTheModelHasLeftBehindIsNotAnswered) {
  ring(4000, 3000);
  std::string sill;
  for (const auto& o : m.document().objects())
    if (sill.empty() && o.attributes.count("foundation_plan")) sill = json::parse(*construction::checkFoundation(m.document(), json{{"foundation", o.id}}.dump())).at("plans").at(0).at("sources").at(0).at("id");
  ok("delete", {{"ids", json::array({sill})}});
  const json r = report();
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(r.at("beams").empty());
  EXPECT_NE(r.at("missing").dump().find("合っていません"), std::string::npos);
}

TEST_F(Fbeam1, InputsAreCheckedKeptAndTakenBack) {
  const auto refused = [&](const json& args) {
    const json r = run("set_foundation_beams", args);
    EXPECT_FALSE(r.value("ok", true)) << r.dump();
    return r.dump();
  };
  EXPECT_NE(refused({{"concrete", {{"fc_n_mm2", 21}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"concrete", {{"fc_n_mm2", "二一"}, {"source", "x"}}}}).find("数で"), std::string::npos);
  EXPECT_NE(refused({{"steel", {{"grade", "SD296"}, {"source", "x"}}}}).find("SD295・SD295A"), std::string::npos);
  EXPECT_NE(refused({{"shear_factor", {{"value", 0.5}, {"source", "x"}}}}).find("1 以上"), std::string::npos);
  EXPECT_NE(refused({{"pressure", {{"all", {{"kn_m2", 0}, {"source", "x"}}}}}}).find("0 より大きく"), std::string::npos);
  EXPECT_NE(refused({{"walls", {{"A", {{"plus_kn", 1}, {"source", "x"}}}}}}).find("両方"), std::string::npos);
  EXPECT_NE(refused({{"beams", {{"a", {{"top", {{"bar", "13"}, {"count", 2}}}, {"source", "x"}}}}}}).find("D13"), std::string::npos);
  EXPECT_NE(refused({{"slab_table", {{"fixed4", {{"x_end", 1}}}, {"source", "x"}}}}).find("4 つ"), std::string::npos);
  EXPECT_NE(refused({{"slab_table", {{"source", "x"}}}}).find("pin1"), std::string::npos);
  EXPECT_NE(refused({{"nothing", 1}}).find("ありません"), std::string::npos);
  EXPECT_EQ(foundationBeamInputs(m.document()), "{}");
  const auto steps = m.history().undoCount();
  ok("set_foundation_beams", {{"concrete", value("fc_n_mm2", 21)}, {"pressure", {{"all", value("kn_m2", 9)}, {"0,0/1,1", value("kn_m2", 8)}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  ok("set_foundation_beams", {{"concrete", nullptr}, {"pressure", {{"all", nullptr}}}});
  json kept = json::parse(foundationBeamInputs(m.document()));
  EXPECT_FALSE(kept.contains("concrete"));
  EXPECT_EQ(kept.at("pressure").size(), 1u);
  const std::string path = testing::TempDir() + "/fbeam1_inputs.sbr";
  ASSERT_TRUE(m.save(path));
  Modeler other;
  ASSERT_TRUE(other.load(path));
  EXPECT_EQ(json::parse(foundationBeamInputs(other.document())), kept);
  std::remove(path.c_str());
  ASSERT_TRUE(m.undo());
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(foundationBeamInputs(m.document()), "{}");
  // An entry whose place the model has not is said, not used.
  ring(4000, 3000);
  ok("set_foundation_beams", {{"pressure", {{"0,0/1,1", value("kn_m2", 8)}}}});
  EXPECT_NE(report().at("notes").dump().find("0,0/1,1"), std::string::npos);
}

TEST_F(Fbeam1, NeverCalledAPass) {
  ring(4000, 3000);
  walls(json::array({wall("A", "1", "X", {1000, 0}, {2000, 0}, 2800)}));
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 1)}}}});
  const json r = report();
  EXPECT_EQ(r.at("status"), "within") << r.at("missing").dump();
  EXPECT_NE(r.at("notice").get<std::string>().find("参考値"), std::string::npos);
  EXPECT_EQ(r.at("rows").dump().find("適合"), std::string::npos);
  EXPECT_EQ(r.at("rows").dump().find("合格"), std::string::npos);
}
