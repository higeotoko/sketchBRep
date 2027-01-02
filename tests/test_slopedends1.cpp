// Lane base522 (docs/lanes/base522.md, 例題N): what a 登り梁 puts on the beams under it. On a 桁 whose posts stand closer than the 登り梁 the roof
// comes at their ends; a 小屋梁 along one, touched only at the 桁 over its own support, gets none of it. What is not read stays 未評価.
#include <gtest/gtest.h>
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <gp.hxx>
#include <gp_Pnt.hxx>
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"
using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
namespace {
struct SlopedEnds1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  ObjectId low, high;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double depth = 120) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = 120, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::hypot(a.X() - b.X(), a.Y() - b.Y()) > 1) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json checked(const std::string& id) {
    const json all = json::parse(allBeamChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  // A 片流れ roof over 4,000 x 4,000, its eaves 400 out, on 登り梁 every 2,000 from the low 桁 (y 0) to the high one (y 4000); the posts
  // of the 桁 at 0, 1000, 3000 and 4000, so that the 登り梁 at x 2000 comes at the middle of a span of 2,000.
  static constexpr double kPitch = 0.3;
  void house(bool upper = true) {
    for (const double x : {0.0, 1000.0, 3000.0, 4000.0}) {
      member("column", {x, 0, 540}, {x, 0, 2760});
      if (upper) member("column", {x, 4000, 540}, {x, 4000, 3960});
    }
    low = member("eave_beam", {0, 0, 3000}, {4000, 0, 3000}, 240);
    if (upper) high = member("eave_beam", {0, 4000, 4200}, {4000, 4000, 4200}, 240);
    const double deep = 240 * std::sqrt(1 + kPitch * kPitch);
    for (const double x : {0.0, 2000.0, 4000.0}) member("sloped_beam", {x, -400, 3000 + deep - 400 * kPitch}, {x, 4000, 3000 + deep + 4000 * kPitch}, 240);
    const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {4000, 0}, {4000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3250}, {"pitch", 3}, {"eave", 400},
                                         {"gable_eave", 0}, {"fall", {0, -1}}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"purlin", {{"n_m2", 50}, {"source", "試験の例"}}}}}});
  }
};
}  // namespace

TEST_F(SlopedEnds1, TheRoofComesAtTheEndsOfTheSlopedBeams) {
  house();
  const json b = checked(low);
  ASSERT_EQ(b.at("status"), "within") << b.at("missing").dump();
  // By hand: the 登り梁 at x 2000 takes 2,000 of the roof; on the low 桁 half of the 4,000 to the other and the eaves of 400, those by the
  // lever rule (400 x (1 + 200 / 4000)). The ceiling, all 4,000 of it on this beam (the other 桁 is well over it), evenly.
  const double roof = (loadValueFor(m.document(), "roof:metal_standing_seam").value + 50) * std::sqrt(1 + kPitch * kPitch) / 1e6;
  const double end = roof * 2000 * (2000 + 400 * (1 + 200.0 / 4000)), even = loadTableRow("ceiling_board")->value / 1e6 * 4000;
  const double most = end * 2000 / 4 + even * 2000 * 2000 / 8;
  const double stress = b.at("worst_span").at("bending").at("stress").get<double>();
  EXPECT_NEAR(stress, most / (120.0 * 240 * 240 / 6), 0.03 * stress + 0.005) << b.dump();
  const std::string told = json::parse(allBeamChecks(m.document())).at("assumptions").dump();  // worked out as a beam, or put at its ends: told either way
  EXPECT_TRUE(told.find("登り梁の付く所に集めて") != std::string::npos || told.find("登り梁は、水平に測った支えの間") != std::string::npos);
}

// Its other end on nothing that is read: how much comes at this one is not known.
TEST_F(SlopedEnds1, WithTheOtherEndNotReadItStaysOpen) {
  house(false);
  EXPECT_EQ(checked(low).at("status"), "not_evaluated") << checked(low).dump();
}

TEST_F(SlopedEnds1, ATieTouchedOnlyOverItsSupportIsRead) {
  house();
  member("column", {2000, 0, 540}, {2000, 0, 2760});
  member("column", {2000, 4000, 540}, {2000, 4000, 2760});
  const auto tie = member("roof_beam", {2000, 0, 3000}, {2000, 4000, 3000}, 240);
  const json b = checked(tie);
  EXPECT_NE(b.at("status"), "not_evaluated") << b.at("missing").dump();
}

// A 登り梁 that lies on the 小屋梁 away from its supports puts its load there: not read as nothing.
TEST_F(SlopedEnds1, ATieTouchedBetweenItsSupportsStaysOpen) {
  house();
  member("column", {2000, -400, 540}, {2000, -400, 2760});
  member("column", {2000, 4000, 540}, {2000, 4000, 2760});
  const auto tie = member("roof_beam", {2000, -1500, 3000}, {2000, 4000, 3000}, 240);
  member("column", {2000, -1500, 540}, {2000, -1500, 2760});
  const json b = checked(tie);
  EXPECT_EQ(b.at("status"), "not_evaluated") << b.dump();
}

// The two ways the load of a 登り梁 is read (worked out as a beam; where that cannot be, at its ends by the lever) are one number: a 垂木 in the roof's
// plane keeps the 登り梁 from being worked out, and the 桁 has the same.
TEST_F(SlopedEnds1, TheTwoReadingsAreOneNumber) {
  house();
  const json worked = checked(low);
  ASSERT_EQ(worked.at("status"), "within") << worked.at("missing").dump();
  const double deep = 240 * std::sqrt(1 + kPitch * kPitch);
  member("common_rafter", {1000, 1000, 3000 + deep + 1000 * kPitch + 30}, {1000, 3000, 3000 + deep + 3000 * kPitch + 30}, 45);
  const json read = checked(low);
  ASSERT_EQ(read.at("status"), "within") << read.at("missing").dump();
  const auto of = [](const json& b) { return b.at("worst_span").at("bending").at("stress").get<double>(); };
  EXPECT_NEAR(of(read), of(worked), 0.03 * of(worked)) << read.dump();
}
