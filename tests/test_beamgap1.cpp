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
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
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
    const double q = floorLoad() * span / 2 + postLoad() + floorLoad() * a + atSupport / span;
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
  const double q = w * 4000 / 2 + w * 900 + w * 900 * 450 / 4000;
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
