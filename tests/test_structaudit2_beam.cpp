// Lane structaudit2 (beam): loads that never reached the 横架材 (told "within" without them), and the 継手 inside a span. The houses are made
// up here; the expected numbers are formulas of 材料力学 written out here with the rows of 令第84条・第85条.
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
#include "sbr/doc/BeamDetailCheck.h"
#include "sbr/doc/Loads.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructAudit2Beam : testing::Test {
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
  static json own(double value) { return {{"n_m2", value}, {"source", "計算テストの仮の値"}}; }
  json parts = {{"ceiling", {{"row", "ceiling_board"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", "計算テストの仮の値"}}}};
  void loads() { ok("set_load_inputs", {{"parts", parts}}); }
  void inputs() {
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "細則の例"}}}});
    loads();
  }
  json find(const json& result, const std::string& ids, const std::string& id) {
    for (const auto& b : result.at("beams"))
      if (std::find(b.at(ids).begin(), b.at(ids).end(), json(id)) != b.at(ids).end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  json checked(const std::string& id) { return find(json::parse(allBeamChecks(m.document())), "beams", id); }
  json detail(const std::string& id) { return find(json::parse(beamDetailChecks(m.document())), "ids", id); }
  double stress(const std::string& id) {
    const json b = checked(id);
    return b.contains("worst_span") ? b.at("worst_span").at("bending").at("stress").get<double>() : -1;
  }
  static bool says(const json& b, const char* words) { return b.at("missing").dump().find(words) != std::string::npos; }
  static double row(const char* id) { return loadTableRow(id)->value; }
  // The second floor's beams (top 3000) along X, 4000 long, at y 0, 2000 and 4000, on posts at their ends.
  ObjectId beams[3];
  void floor() {
    for (int i = 0; i < 3; ++i) {
      for (double x : {0.0, 4000.0}) member("column", {x, i * 2000.0, 540}, {x, i * 2000.0, 2700});
      beams[i] = member("floor_beam", {0, i * 2000.0, 3000}, {4000, i * 2000.0, 3000}, 120, 300);
    }
    inputs();
  }
  static constexpr double kZ = 120.0 * 300 * 300 / 6, kSpan = 4000;
  double floorStress(double floorRow, double beamRow) const { return (floorRow + beamRow + row("ceiling_board") + 1800) * 2000 / 1e6 * kSpan * kSpan / 8 / kZ; }
  void wall(json from, json to, double base = 3000, double height = 2700) {
    ok("create_wall", {{"points", json::array({from, to})}, {"type", "exterior_lath_mortar"}, {"height", height}, {"base", base}});
  }
};
}  // namespace

// The upper floors' own row and the chosen 床ばり row were not taken (the columns' check took them), nor the ceiling under the lowest beams.
TEST_F(StructAudit2Beam, TheUpperFloorsOwnLoadsAreOnItsBeams) {
  floor();
  EXPECT_NEAR(stress(beams[1]), floorStress(row("floor_tatami"), row("floor_beam_4m")), 0.02);
  parts["floor"] = {{"row", "floor_board"}}, parts["floor_upper"] = own(1500);
  loads();
  EXPECT_NEAR(stress(beams[1]), floorStress(1500, row("floor_beam_4m")), 0.02);
  parts["floor_beam_upper"] = own(700);
  loads();
  EXPECT_NEAR(stress(beams[1]), floorStress(1500, 700), 0.02);
}

// A もや row the person chose was not taken by the 母屋.
TEST_F(StructAudit2Beam, TheChosenPurlinLoadIsOnThePurlin) {
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000},
                                       {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  for (double y : {0.0, 4000.0}) {
    for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760});
    member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
  }
  const auto purlin = member("purlin", {0, 2000, 3500}, {6000, 2000, 3500}, 105, 105);
  for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, 2000, 540}, {x, 2000, 3395}, 105);
  parts["purlin"] = own(100);
  inputs();
  const double before = stress(purlin);
  parts["purlin"] = own(1100);
  loads();
  // 1000 N/m2 more of the roof's surface, 2000 of plan wide less what the 400 of the two eaves lift (400^2 / 2 / 2000 each), on spans of 3000
  const double more = 1000 * std::sqrt(1 + 0.3 * 0.3) * 2000 / 1e6 * 0.96 * 3000 * 3000 / 8 / (105.0 * 105 * 105 / 6);
  ASSERT_GT(before, 0);
  EXPECT_NEAR(stress(purlin) - before, more, more * 0.03);
}

// A wall between two beams, one across them and one askew stood on nobody.
TEST_F(StructAudit2Beam, AWallOffTheBeamsLinesIsOnTheFloorsBeams) {
  floor();
  const double before = stress(beams[1]);
  wall({0, 2600}, {4000, 2600});
  const double perMm = (150 + row("wall_lath_mortar") + 100) * 2700 / 1e6;
  const double more = stress(beams[1]) - before;
  // (lane structbase2: by the lever between the beams at 2000 and 4000, as the public side has it (beamgap2): 0.7 of it here)
  EXPECT_NEAR(more, 0.7 * perMm * kSpan * kSpan / 8 / kZ, perMm * kSpan * kSpan / 8 / kZ * 0.05);
  wall({2000, 1200}, {2000, 2400});  // across, on the middle of the span: 800 mm x 0.8 + 400 mm x 0.9 = 1000 of its 1200
  const double across = stress(beams[1]) - before - more;
  EXPECT_NEAR(across, perMm * 1000 * kSpan / 4 / kZ, perMm * 1000 * kSpan / 4 / kZ * 0.08);
  const double both = stress(beams[1]);
  wall({500, 1200}, {1700, 2400});
  EXPECT_GT(stress(beams[1]), both + 0.05);
}

// One wall two storeys high: what is over the beam was not on it.
TEST_F(StructAudit2Beam, AWallGoingOnPastTheBeamIsOnItAboveItsTop) {
  floor();
  const double before = stress(beams[1]);
  wall({0, 2000}, {4000, 2000}, 600, 5100);  // up to 5700
  const double want = (150 + row("wall_lath_mortar") + 100) * 2700 / 1e6 * kSpan * kSpan / 8 / kZ;
  EXPECT_NEAR(stress(beams[1]) - before, want, want * 0.02);
}

// An upper post that stands on no beam: its load went to the ground, and the beams beside it were within.
TEST_F(StructAudit2Beam, APostOnNoBeamLeavesTheBeamsBesideItOpen) {
  floor();
  ASSERT_EQ(checked(beams[1]).at("status"), "within") << checked(beams[1]).at("text");
  for (double x : {0.0, 4000.0}) member("column", {x, 1400, 3000}, {x, 1400, 5760});
  const auto high = member("floor_beam", {0, 1400, 6000}, {4000, 1400, 6000}, 120, 240);
  EXPECT_EQ(checked(high).at("axis"), "x");
  EXPECT_EQ(checked(beams[1]).at("status"), "not_evaluated") << checked(beams[1]).at("text");
  EXPECT_TRUE(says(checked(beams[1]), "真下に梁も柱も無い"));
}

// Two short beams beside a long one, each under half of its span: no floor was taken on that side.
TEST_F(StructAudit2Beam, ShortBeamsBesideALongOneStillShareTheFloor) {
  for (double y : {0.0, 2000.0}) {
    for (double x : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 2700});
  }
  const auto edge = member("floor_beam", {0, 0, 3000}, {4000, 0, 3000}, 120, 300);
  const auto middle = member("floor_beam", {0, 2000, 3000}, {4000, 2000, 3000}, 120, 300);
  for (double x : {0.0, 1800.0}) member("column", {x, 4000, 540}, {x, 4000, 2700});
  member("floor_beam", {0, 4000, 3000}, {1800, 4000, 3000}, 120, 300);
  inputs();
  EXPECT_NEAR(stress(middle), floorStress(row("floor_tatami"), row("floor_beam_4m")), 0.02);
  EXPECT_NEAR(stress(edge), floorStress(row("floor_tatami"), row("floor_beam_4m")) / 2, 0.02);
}

// A 桁 with nothing but its own weight read (the roof over it is not drawn) was within at 0 %.
TEST_F(StructAudit2Beam, ItsOwnWeightAloneIsNotALoadRead) {
  for (double x : {0.0, 3000.0}) member("column", {x, 0, 540}, {x, 0, 2760});
  const auto eave = member("eave_beam", {0, 0, 3000}, {3000, 0, 3000}, 120, 240);
  inputs();
  ok("set_seismic_inputs", {{"others", {{"roof_frame", {{"value", 5000}, {"source", "計算テストの仮の値"}}}}}});
  EXPECT_EQ(checked(eave).at("status"), "not_evaluated") << checked(eave).at("text");
  EXPECT_TRUE(says(checked(eave), "1 つも読めません"));
}

// The upper end of a 下屋's rafters is held at the upper storey's wall: the beam under that wall had none of the roof.
TEST_F(StructAudit2Beam, ALeanToRoofIsAlsoOnTheBeamUnderTheUpperWall) {
  parts["purlin"] = own(100);  // (a roof on no 母屋 asks for its timbers' weight)
  floor();
  loads();
  const double before = stress(beams[2]);
  for (double x : {0.0, 4000.0}) member("column", {x, 7000, 540}, {x, 7000, 2760});
  member("eave_beam", {0, 7000, 3000}, {4000, 7000, 3000}, 120, 240);
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 4000}, {4000, 4000}, {4000, 7000}, {0, 7000}})}, {"kind", "shed"}, {"height", 3000}, {"pitch", 3}, {"eave", 400},
                                       {"gable_eave", 300}, {"fall", {0, 1}}, {"wall_sides", json::array({0})}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  const double unit = loadValueFor(m.document(), "roof:metal_standing_seam").value;
  const double want = (unit + 100) * std::sqrt(1 + 0.3 * 0.3) * 1500 / 1e6 * kSpan * kSpan / 8 / kZ;  // half of the 3000 between them
  EXPECT_NEAR(stress(beams[2]) - before, want, want * 0.1);
}

// A 登り梁 is not worked out: it was not even in the list. A 母屋 resting on it only, its load goes nowhere: the 桁 under it is open.
TEST_F(StructAudit2Beam, ASlopedBeamIsNamedAndWhatRestsOnItIsNotLost) {
  floor();
  ASSERT_EQ(checked(beams[0]).at("status"), "within");
  const auto sloped = member("sloped_beam", {2000, 0, 3200}, {2000, 4000, 4400}, 120, 240);
  EXPECT_EQ(checked(sloped).at("status"), "not_evaluated");
  EXPECT_EQ(checked(sloped).at("name"), "登り梁");
  // it meets the first beam only: it goes on over the other two (its box does not tell)
  EXPECT_TRUE(says(checked(beams[0]), "登り梁")) << checked(beams[0]).at("missing");
  for (const int k : {1, 2}) EXPECT_EQ(checked(beams[k]).at("status"), "within") << checked(beams[k]).at("missing");
  member("purlin", {1000, 2000, 3905}, {3000, 2000, 3905}, 105, 105);
  EXPECT_EQ(checked(beams[0]).at("status"), "not_evaluated") << checked(beams[0]).at("text");
  EXPECT_TRUE(says(checked(beams[0]), "登り梁"));
}

// A 継手 in the middle of a span with nothing going on past the supports: a mechanism, and it was within (its shear alone was looked at).
TEST_F(StructAudit2Beam, AJointInsideASpanCarriesNoBending) {
  for (double y : {0.0, 2000.0})
    for (double x : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 2700});
  const auto left = member("floor_beam", {0, 0, 3000}, {2000, 0, 3000}, 120, 300);
  member("floor_beam", {2000, 0, 3000}, {4000, 0, 3000}, 120, 300);
  member("floor_beam", {0, 2000, 3000}, {4000, 2000, 3000}, 120, 300);
  inputs();
  ok("set_beam_detail", {{"joints", {{"splice", {{"hardware_kn", 25}, {"source", "計算テストの仮の値"}}}}}});
  const json b = detail(left);
  EXPECT_NE(b.at("status"), "within");
  EXPECT_TRUE(says(b, "継手は曲げを受けない")) << b.at("missing");
}

// The usual 継手 a little past a column: the piece going on over that column holds the rest of the span up, bent upward over it.
TEST_F(StructAudit2Beam, AJointPastAColumnBendsTheBeamOverIt) {
  for (double y : {0.0, 2000.0})
    for (double x : {0.0, 4000.0, 8000.0}) member("column", {x, y, 540}, {x, y, 2700});
  const auto first = member("floor_beam", {0, 0, 3000}, {4500, 0, 3000}, 120, 300);
  member("floor_beam", {4500, 0, 3000}, {8000, 0, 3000}, 120, 300);
  member("floor_beam", {0, 2000, 3000}, {8000, 2000, 3000}, 120, 300);
  inputs();
  ok("set_beam_detail", {{"joints", {{"splice", {{"hardware_kn", 25}, {"source", "計算テストの仮の値"}}}}}});
  const json b = detail(first);
  EXPECT_FALSE(says(b, "継手は曲げを受けない")) << b.at("missing");
  // the end past the column: w a^2 / 2 and what the hanging 3500 puts on its tip, w 3500 / 2 x a
  const double w = (row("floor_tatami") + row("floor_beam_4m") + row("ceiling_board") + 1800) * 1000 / 1e6, a = 500;
  const double want = (w * a * a / 2 + w * 3500 / 2 * a) / kZ;
  bool seen = false;
  for (const auto& c : b.at("spans").at(1).at("checks"))
    if (c.at("where") == "継手の近くの支え" && c.at("case") == "long_always") {
      seen = true;
      EXPECT_NEAR(c.at("value").get<double>(), want, want * 0.04);
    }
  EXPECT_TRUE(seen) << b.dump().substr(0, 3000);
  // the same place for the 耐風梁 and the axial force (G + P: no snow at that time here)
  seen = false;
  const json level = b.at("spans").at(1).at("level_time");
  for (const auto& p : level.at("places"))
    if (p.at("where") == "継手の近くの支え") {
      seen = true;
      EXPECT_NEAR(p.at("moment_knm").get<double>(), want * kZ / 1e6, want * kZ / 1e6 * 0.04);
      EXPECT_NEAR(p.at("from_mm").get<double>(), 4000, 1);
      EXPECT_TRUE(p.at("upward").get<bool>());
    }
  EXPECT_TRUE(seen) << level.dump();
  EXPECT_NEAR(level.at("shear_start_kn").get<double>() - level.at("shear_end_kn").get<double>(), want * kZ / 4000 / 1000, 0.05);  // even load: only the 継手's
}

// The high side of a 片流れ between the drawn wall's head and the roof: on the 桁 at the wall's head.
TEST_F(StructAudit2Beam, TheWallNotDrawnUnderTheRoofIsOnTheBeamAtItsFoot) {
  parts["purlin"] = own(100);  // (a roof on no 母屋 asks for its timbers' weight)
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000},
                                       {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  ObjectId high;
  for (double y : {0.0, 4000.0}) {
    for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760});
    const auto made = member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
    if (y == 0) high = made;
  }
  inputs(), loads();
  const double before = stress(high);
  ASSERT_GT(before, 0);
  wall({0, 0}, {6000, 0}, 540, 2460);  // its head at 3000; the roof 4000 x 0.3 over it
  const double want = (150 + row("wall_lath_mortar") + 100) * 1200 / 1e6 * 3000 * 3000 / 8 / (120.0 * 240 * 240 / 6);
  EXPECT_NEAR(stress(high) - before, want, want * 0.03);
}

// A 妻 one beam wide: a triangle of wall over it, w at the ridge: M = w L^2 / 12 (even along the beam it was w L^2 / 16).
TEST_F(StructAudit2Beam, TheGablesTriangleBendsItsBeamAsATriangle) {
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "gable"}, {"height", 3000},
                                       {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  for (double y : {0.0, 4000.0}) {
    for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760});
    member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
  }
  const auto gable = member("roof_beam", {0, 0, 3000}, {0, 4000, 3000}, 120, 240);
  inputs();
  const double before = stress(gable);
  ASSERT_GT(before, 0) << checked(gable).at("text");
  wall({0, 0}, {0, 4000}, 540, 2460);  // up to the eaves; the ridge is 2000 x 0.3 over them
  const double w = (150 + row("wall_lath_mortar") + 100) * 600 / 1e6;  // N/mm at the ridge
  const double want = w * kSpan * kSpan / 12 / (120.0 * 240 * 240 / 6);
  EXPECT_NEAR(stress(gable) - before, want, want * 0.03);
}
