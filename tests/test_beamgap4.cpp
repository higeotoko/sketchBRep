// Lane beamgap3, the shear (docs/lanes/beamgap3.md): at a support the shear is that of one side of it, not the whole reaction: what
// stands right over the support goes straight down, and an end past it has its own load on its own side. Statics written out here.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include <gp.hxx>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct BeamShear : testing::Test {
  static constexpr double kSpan = 4000, kArea = 120.0 * 300;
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
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  // Two beams on ground posts at 0 and 4000, going on to `tip`; a floor above on posts at `p0` and `p1` standing on them.
  ObjectId house(double tip, double p0, double p1) {
    ObjectId lower;
    for (const double y : {0.0, 2000.0}) {
      for (const double x : {0.0, kSpan}) member("column", {x, y, 540}, {x, y, 2700});
      const auto low = member("floor_beam", {0, y, 3000}, {tip, y, 3000}, 120, 300);
      if (y == 0) lower = low;
      for (const double x : {p0, p1}) member("column", {x, y, 3000}, {x, y, 5700});
      member("floor_beam", {p0, y, 6000}, {p1, y, 6000}, 120, 300);
    }
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
    return lower;
  }
  static double row(const char* id) { return loadTableRow(id)->value; }
  static double floorLoad() { return (row("floor_tatami") + row("floor_beam_4m") + row("ceiling_board") + 1800) * 1000 / 1e6; }  // N/mm, 1000 wide
  static double post(double p0, double p1) { return floorLoad() * (p1 - p0) / 2; }
  void expectShear(const ObjectId& id, double q) {
    const json all = json::parse(allBeamChecks(m.document()));
    for (const auto& b : all.at("beams")) {
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) == b.at("beams").end()) continue;
      ASSERT_TRUE(b.contains("worst_span")) << b.dump();
      EXPECT_NEAR(b.at("worst_span").at("shear").at("stress").get<double>(), 1.5 * q / kArea, 0.0075) << b.at("text");
    }
    // The check of each member takes the same (its G + P case).
    const json members = json::parse(memberChecks(m.document()));
    for (const auto& b : members.at("members")) {
      if (std::find(b.at("ids").begin(), b.at("ids").end(), json(id)) == b.at("ids").end()) continue;
      ASSERT_TRUE(b.at("cases")[0].at("shear").is_object()) << b.dump();
      EXPECT_NEAR(b.at("cases")[0].at("shear").at("q_kn").get<double>(), q / 1000, 0.03);
    }
  }
};
}  // namespace

// Held at both ends, posts at 1000 and 2000 from the left: that end has the floor's half, 3/4 of the one and half of the other.
TEST_F(BeamShear, HeldAtBothEnds) {
  const auto id = house(kSpan, 1000, 2000);
  expectShear(id, floorLoad() * kSpan / 2 + post(1000, 2000) * (0.75 + 0.5));
}

// The posts of the floor above right over the supports: down the posts under them, no shear in the beam.
TEST_F(BeamShear, APostRightOverASupport) {
  const auto id = house(kSpan, 0, kSpan);
  expectShear(id, floorLoad() * kSpan / 2);
}

// 300 from the support is on the beam: nearly all of it is the shear at that end.
TEST_F(BeamShear, APostNearASupportIsNotOverIt) {
  const auto id = house(kSpan, 300, kSpan);
  expectShear(id, floorLoad() * kSpan / 2 + post(300, kSpan) * 3700 / kSpan);
}

// A post at the tip of an end 900 past the support. On the span's side: its half of the floor and the end's moment over the span; on the
// end's side: the post and the floor of the end. The larger of the two (here the end's), never their sum.
TEST_F(BeamShear, AnEndPastTheSupport) {
  constexpr double a = 900;
  const auto id = house(kSpan + a, 0, kSpan + a);
  const double w = floorLoad(), wPost = (row("floor_tatami") + row("floor_beam_6m") + row("ceiling_board") + 1800) * 1000 / 1e6;
  const double p = wPost * (kSpan + a) / 2, inside = w * kSpan / 2 + (p * a + w * a * a / 2) / kSpan, outside = p + w * a;
  ASSERT_GT(outside, inside);
  expectShear(id, outside);
}

// The end's load small: the span's side rules.
TEST_F(BeamShear, AShortEndLeavesTheSpansSide) {
  constexpr double a = 400;
  const auto id = house(kSpan + a, 1000, 2000);
  const double w = floorLoad(), p = post(1000, 2000);
  const double left = w * kSpan / 2 + p * 1.25, right = w * kSpan / 2 + p * 0.75 + w * a * a / 2 / kSpan;
  expectShear(id, std::max(left, right));
}

// The check of the beams under the upper columns: a wall across the 胴差 right over its post is on that
// post, and brings the beam no shear.
TEST_F(BeamShear, TheBeamsUnderTheUpperColumnsToo) {
  ObjectId rim;
  for (const double y : {0.0, 3000.0}) {
    const auto sill = member("sill", {0, y, 540}, {6000, y, 540});
    ASSERT_TRUE(m.generateFoundation(json{{"inputs", {{"sources", {sill}}}}}.dump()));
    for (const double x : {1000.0, 5000.0}) member("column", {x, y, 540}, {x, y, 2700}, 105);
    const auto id = member("rim_beam", {0, y, 3000}, {6000, y, 3000}, 120, 300);
    if (y == 0) rim = id;
  }
  member("column", {3000, 0, 3000}, {3000, 0, 5600}, 105);
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 3000}, {0, 3000}})}, {"kind", "shed"}, {"height", 5600}, {"pitch", 3}, {"eave", 600}, {"gable_eave", 400}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}, {"e", 6900}, {"e_source", "試験の例"}}}}}});
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                    {"wall_out:interior_board", {{"n_m2", 100}, {"source", "試験の例"}}}, {"wall_in:interior_board", {{"n_m2", 100}, {"source", "試験の例"}}}}}});
  const auto q = [&](double* walls) {
    const json all = json::parse(upperColumnBeamChecks(m.document()));
    for (const auto& b : all.at("beams")) {
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(rim)) == b.at("beams").end()) continue;
      EXPECT_TRUE(b.at("shear").is_object()) << b.at("text");
      if (!b.at("shear").is_object()) return -1.0;
      *walls = b.at("loads").at("walls_kn");
      return b.at("shear").at("q_kn").get<double>();
    }
    return -1.0;
  };
  double w0 = 0, w1 = 0;
  const double before = q(&w0);
  ok("create_wall", {{"points", json::array({{1000, 100}, {1000, 2900}})}, {"base", 3000}, {"height", 2500}, {"thickness", 120}, {"justification", "center"}, {"type", "interior_board"}});
  const double after = q(&w1);
  EXPECT_NEAR(w1 - w0, (150 + 100 + 100) * 2.5 * 2.8 / 2 / 1000, 0.03);
  EXPECT_NEAR(after, before, 0.02);
}

// With snow (0.35 S and S of 令第82条) the same: under a roof even along it, a 桁 500 past its last post has a shear w (L / 2 + a a / 2 L)
// and a moment w L L / 8 in every case, whatever w is.
TEST_F(BeamShear, TheSameWithSnow) {
  constexpr double a = 500;
  for (const double y : {0.0, 3000.0}) {
    const double top = 3000 + 0.3 * (3000 - y);  // (it falls to +Y)
    for (const double x : {0.0, kSpan}) member("column", {x, y, 540}, {x, y, top - 240}, 105);
    member("eave_beam", {0, y, top}, {kSpan + a, y, top}, 120, 240);
  }
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {kSpan + a, 0}, {kSpan + a, 3000}, {0, 3000}})}, {"kind", "shed"}, {"height", 3000}, {"pitch", 3}, {"eave", 300}, {"gable_eave", 0}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"purlin", {{"n_m2", 100}, {"source", "計算テストの仮の値"}}}}}});  // docs/406 その 46 A: a roof on no 母屋 asks for its timbers' weight
  ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "計算テストの仮の値"}}}});
  const json all = json::parse(memberChecks(m.document()));
  int seen = 0;
  for (const auto& b : all.at("members")) {
    if (b.at("kind") != "eave_beam") continue;
    for (const auto& c : b.at("cases")) {
      if (c.at("case") != "long_always" && c.at("case") != "short_snow") continue;
      ASSERT_TRUE(c.at("shear").is_object()) << b.at("place") << c.dump();
      const double q = c.at("shear").at("q_kn"), moment = c.at("bending").at("m_knm");
      EXPECT_NEAR(q / moment, (kSpan / 2 + a * a / 2 / kSpan) / (kSpan * kSpan / 8) * 1000, 0.02) << b.at("place") << c.dump();
      ++seen;
    }
  }
  EXPECT_EQ(seen, 4);
}
