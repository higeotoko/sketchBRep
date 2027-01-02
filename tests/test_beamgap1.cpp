// Lane beamgap1 (docs/lanes/beamgap1.md): the loads on a beam's end past its last support, and the ceiling under an upper floor that has
// the lowest beams, were left out of check_beams. The house is made up here; the numbers are statics written out here.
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
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct BeamGap1 : testing::Test {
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
  json checked(const std::string& id) {
    const json all = json::parse(allBeamChecks(m.document()));
    for (const auto& b : all.at("beams"))
      if (std::find(b.at("beams").begin(), b.at("beams").end(), json(id)) != b.at("beams").end()) return b;
    ADD_FAILURE() << "no beam " << id;
    return json::object();
  }
  static double row(const char* id) { return loadTableRow(id)->value; }
  void inputs(bool ceiling) {
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    if (ceiling) ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
  }
  // Two beams along X (y 0 and 2000) on posts at `near` and `far`, going on to `tip`; with `upstairs`, a floor above on posts at 0 / tip.
  ObjectId house(double near, double far, double start, double tip, bool upstairs) {
    ObjectId lower;
    for (const double y : {0.0, 2000.0}) {
      for (const double x : {near, far}) member("column", {x, y, 540}, {x, y, 2700});
      const auto low = member("floor_beam", {start, y, 3000}, {tip, y, 3000}, 120, 300);
      if (y == 0) lower = low;
      if (!upstairs) continue;
      for (const double x : {start, tip}) member("column", {x, y, 3000}, {x, y, 5700});
      member("floor_beam", {start, y, 6000}, {tip, y, 6000}, 120, 300);
    }
    return lower;
  }
  double postLoad() const { return (row("floor_tatami") + row("floor_beam_6m") + row("ceiling_board") + 1800) * 1000 / 1e6 * 4900 / 2; }  // N
  double floorLoad() const { return (row("floor_tatami") + row("floor_beam_4m") + row("ceiling_board") + 1800) * 1000 / 1e6; }             // N/mm
  void expectEnd(const json& b) const {
    constexpr double a = 900, span = 4000, z = 120.0 * 300 * 300 / 6;
    const double atSupport = postLoad() * a + floorLoad() * a * a / 2;
    ASSERT_GT(atSupport, floorLoad() * span * span / 8);
    ASSERT_TRUE(b.contains("worst_span")) << b.dump();
    EXPECT_NEAR(b.at("worst_span").at("bending").at("stress").get<double>(), atSupport / z, 0.02);
    // Lane beamgap3: the larger of the two sides of the support, not their sum (that is the support's reaction).
    const double q = std::max(floorLoad() * span / 2 + atSupport / span, postLoad() + floorLoad() * a);
    EXPECT_NEAR(b.at("worst_span").at("shear").at("stress").get<double>(), 1.5 * q / (120 * 300), 0.01);
    EXPECT_NE(b.at("text").get<std::string>().find("持ち出した所"), std::string::npos) << b.at("text");
  }
};
}  // namespace

// The post of the floor above on the end past the last support (例題E's X7 and X10): its load was dropped.
TEST_F(BeamGap1, APostOnTheEndPastTheLastSupport) {
  const auto id = house(0, 4000, 0, 4900, true);
  inputs(true);
  expectEnd(checked(id));
}

// The same end before the first support.
TEST_F(BeamGap1, APostOnTheEndBeforeTheFirstSupport) {
  const auto id = house(900, 4900, 0, 4900, true);
  inputs(true);
  expectEnd(checked(id));
}

// A wall over the whole beam: 900 mm of it is past the support, and gives its moment there.
TEST_F(BeamGap1, AWallOnTheEnd) {
  const auto id = house(0, 4000, 0, 4900, false);
  inputs(true);
  const json before = checked(id);
  ok("create_wall", {{"points", json::array({{0, 0}, {4900, 0}})}, {"base", 3000}, {"height", 2700}, {"thickness", 120}, {"justification", "center"}, {"type", "interior_board"}});
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}},
                                    {"wall_out:interior_board", {{"n_m2", 100}, {"source", "試験の例"}}}, {"wall_in:interior_board", {{"n_m2", 100}, {"source", "試験の例"}}}}}});
  const json after = checked(id);
  const double w = (150 + 100 + 100) * 2700 / 1e6;  // N/mm
  EXPECT_NEAR(after.at("worst_span").at("load_kn").get<double>() - before.at("worst_span").at("load_kn").get<double>(), w * 4900 / 1000, 0.01);
  const double q = w * 4000 / 2 + w * 900 * 450 / 4000;  // (the span's side of the support, the larger)
  EXPECT_NEAR(after.at("worst_span").at("shear").at("stress").get<double>() - before.at("worst_span").at("shear").at("stress").get<double>(), 1.5 * q / (120 * 300), 0.011);
}

// The 1st floor on 大引 has no beam here: the 2nd floor's beams are the lowest, and the ceiling under them was not counted.
TEST_F(BeamGap1, TheCeilingUnderTheUpperFloor) {
  const auto id = house(0, 4000, 0, 4000, false);
  inputs(false);
  const double without = checked(id).at("worst_span").at("load_kn").get<double>();
  EXPECT_NE(allBeamChecks(m.document()).find("天井の行を選んでいない"), std::string::npos);
  inputs(true);
  EXPECT_NEAR(checked(id).at("worst_span").at("load_kn").get<double>() - without, row("ceiling_board") * 1.0 * 4.0 / 1000, 0.002);
  EXPECT_EQ(allBeamChecks(m.document()).find("天井の行を選んでいない"), std::string::npos);
}

// ---- §3 of the note: loads that went to nobody without a word
namespace {
struct BeamGap1Lost : BeamGap1 {
  static json own(double value) { return {{"n_m2", value}, {"source", "計算テストの仮の値"}}; }
  json parts = {{"ceiling", {{"row", "ceiling_board"}}}};
  void loads() { ok("set_load_inputs", {{"parts", parts}}); }
  double stress(const std::string& id) {
    const json b = checked(id);
    return b.contains("worst_span") ? b.at("worst_span").at("bending").at("stress").get<double>() : -1;
  }
  static bool says(const json& b, const char* words) { return b.at("missing").dump().find(words) != std::string::npos; }
  // The second floor's beams (top 3000) along X, 4000 long, at y 0, 2000 and 4000, on posts at their ends.
  ObjectId beams[3];
  void floor() {
    for (int i = 0; i < 3; ++i) {
      for (const double x : {0.0, 4000.0}) member("column", {x, i * 2000.0, 540}, {x, i * 2000.0, 2700});
      beams[i] = member("floor_beam", {0, i * 2000.0, 3000}, {4000, i * 2000.0, 3000}, 120, 300);
    }
    inputs(true);
  }
  static constexpr double kZ = 120.0 * 300 * 300 / 6, kSpan = 4000;
  double floorStress(double floorRow, double width) const { return (floorRow + row("floor_beam_4m") + row("ceiling_board") + 1800) * width / 1e6 * kSpan * kSpan / 8 / kZ; }
};
}  // namespace

// The upper floors' own row was not taken: the 1st floor's was, for every floor.
TEST_F(BeamGap1Lost, TheUpperFloorsOwnRowIsOnItsBeams) {
  floor();
  EXPECT_NEAR(stress(beams[1]), floorStress(row("floor_tatami"), 2000), 0.02);
  parts["floor"] = {{"row", "floor_board"}}, parts["floor_upper"] = own(1500);
  loads();
  EXPECT_NEAR(stress(beams[1]), floorStress(1500, 2000), 0.02);
}

// An upper post that stands on no beam: its load went to the ground, and the beams beside it were within.
TEST_F(BeamGap1Lost, APostOnNoBeamLeavesTheBeamsBesideItOpen) {
  floor();
  ASSERT_EQ(checked(beams[1]).at("status"), "within") << checked(beams[1]).at("text");
  for (const double x : {0.0, 4000.0}) member("column", {x, 1400, 3000}, {x, 1400, 5760});
  member("floor_beam", {0, 1400, 6000}, {4000, 1400, 6000}, 120, 240);
  EXPECT_EQ(checked(beams[1]).at("status"), "not_evaluated") << checked(beams[1]).at("text");
  EXPECT_TRUE(says(checked(beams[1]), "真下に梁も柱も無い"));
}

// An upper post right on a lower post's head is held: nothing is open for it.
TEST_F(BeamGap1Lost, APostOnAPostIsHeld) {
  floor();
  for (const double x : {0.0, 4000.0}) {
    member("column", {x, 1400, 540}, {x, 1400, 3000});
    member("column", {x, 1400, 3000}, {x, 1400, 5760});
  }
  member("floor_beam", {0, 1400, 6000}, {4000, 1400, 6000}, 120, 240);
  EXPECT_EQ(checked(beams[1]).at("status"), "within") << checked(beams[1]).at("missing");
}

// Two short beams beside a long one, each under half of its span: no floor was taken on that side.
TEST_F(BeamGap1Lost, ShortBeamsBesideALongOneStillShareTheFloor) {
  for (const double y : {0.0, 2000.0})
    for (const double x : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 2700});
  member("floor_beam", {0, 0, 3000}, {4000, 0, 3000}, 120, 300);
  const auto middle = member("floor_beam", {0, 2000, 3000}, {4000, 2000, 3000}, 120, 300);
  for (const double x : {0.0, 1800.0}) member("column", {x, 4000, 540}, {x, 4000, 2700});
  member("floor_beam", {0, 4000, 3000}, {1800, 4000, 3000}, 120, 300);
  inputs(true);
  EXPECT_NEAR(stress(middle), floorStress(row("floor_tatami"), 2000), 0.02);
}

// A floor on a beam's side with no beam to share it with: its width is not known, and the beam was within without it.
TEST_F(BeamGap1Lost, AFloorWithNoBeamAcrossItIsTold) {
  floor();
  ASSERT_EQ(checked(beams[2]).at("status"), "within");
  ok("create_slab", {{"outline", json::array({{0, 4000}, {4000, 4000}, {4000, 5500}, {0, 5500}})}, {"top", 3024}, {"thickness", 24}});
  EXPECT_EQ(checked(beams[2]).at("status"), "not_evaluated") << checked(beams[2]).at("text");
  EXPECT_TRUE(says(checked(beams[2]), "側に床がありますが"));
  EXPECT_EQ(checked(beams[1]).at("status"), "within");
}

// A beam with nothing read on it was within at 0 %.
TEST_F(BeamGap1Lost, ABeamWithNoLoadReadIsNotWithin) {
  for (const double x : {0.0, 4000.0}) member("column", {x, 0, 540}, {x, 0, 2700});
  const auto alone = member("floor_beam", {0, 0, 3000}, {4000, 0, 3000}, 120, 300);
  inputs(true);
  EXPECT_EQ(checked(alone).at("status"), "not_evaluated") << checked(alone).at("text");
  EXPECT_NE(allBeamChecks(m.document()).find("床を受けると読めなかった"), std::string::npos);
}

// The upper end of a 下屋's rafters is held at the upper storey's wall: the beam under that wall had none of the roof.
TEST_F(BeamGap1Lost, ALeanToRoofIsAlsoOnTheBeamUnderTheUpperWall) {
  parts["purlin"] = own(100);  // docs/406 その 46 A: a roof on no 母屋 asks for its timbers' weight
  floor();
  loads();
  const double before = stress(beams[2]);
  for (const double x : {0.0, 4000.0}) member("column", {x, 7000, 540}, {x, 7000, 2760});
  member("eave_beam", {0, 7000, 3000}, {4000, 7000, 3000}, 120, 240);
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 4000}, {4000, 4000}, {4000, 7000}, {0, 7000}})}, {"kind", "shed"}, {"height", 3000}, {"pitch", 3}, {"eave", 400},
                                       {"gable_eave", 300}, {"fall", {0, 1}}, {"wall_sides", json::array({0})}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  const double unit = loadValueFor(m.document(), "roof:metal_standing_seam").value;
  const double want = (unit + 100) * std::sqrt(1 + 0.3 * 0.3) * 1500 / 1e6 * kSpan * kSpan / 8 / kZ;  // half of the 3000 between them
  EXPECT_NEAR(stress(beams[2]) - before, want, want * 0.1);
}

// A 登り梁 was not even in the list, and what it puts on a beam was dropped.
TEST_F(BeamGap1Lost, ASlopedBeamIsNamedAndTheBeamUnderItIsOpen) {
  floor();
  ASSERT_EQ(checked(beams[0]).at("status"), "within");
  const auto sloped = member("sloped_beam", {2000, 0, 3200}, {2000, 4000, 4400}, 120, 240);
  EXPECT_EQ(checked(sloped).at("status"), "not_evaluated");
  EXPECT_EQ(checked(sloped).at("name"), "登り梁");
  EXPECT_EQ(checked(beams[0]).at("status"), "not_evaluated") << checked(beams[0]).at("text");
  EXPECT_TRUE(says(checked(beams[0]), "登り梁"));
  EXPECT_EQ(checked(beams[1]).at("status"), "within") << checked(beams[1]).at("missing");  // (it goes on over that one)
}

// A 床梁 askew in plan: its box was read as its section, wide and strong.
TEST_F(BeamGap1Lost, ABeamAskewIsNotReadByItsBox) {
  floor();
  member("column", {6000, 0, 540}, {6000, 0, 2700});
  member("column", {9000, 1500, 540}, {9000, 1500, 2700});
  const auto askew = member("floor_beam", {6000, 0, 3000}, {9000, 1500, 3000}, 120, 300);
  EXPECT_EQ(checked(askew).at("status"), "not_evaluated") << checked(askew).at("text");
  EXPECT_TRUE(says(checked(askew), "まっすぐでない"));
}
