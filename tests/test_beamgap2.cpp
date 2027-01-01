// Lane beamgap2 (docs/lanes/beamgap2.md): walls whose weight went to no beam in check_beams, and the もや / 床ばり rows a person chose.
// The house is made up here; the numbers are statics written out here.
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
struct BeamGap2 : testing::Test {
  static constexpr double kSpan = 4000, kZ = 120.0 * 300 * 300 / 6, kWall = 150 + 100 + 100;  // N/m2 of wall
  Modeler m;
  api::CommandApi api{m};
  ObjectId beams[3];
  json parts = {{"ceiling", {{"row", "ceiling_board"}}}, {"wall_out:interior_board", own(100)}, {"wall_in:interior_board", own(100)},
                {"wall_out:exterior_siding", own(100)}, {"wall_in:exterior_siding", own(100)}};
  static json own(double value) { return {{"n_m2", value}, {"source", "計算テストの仮の値"}}; }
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
  double worst(const std::string& id, const char* what) {
    const json b = checked(id);
    EXPECT_TRUE(b.contains("worst_span")) << b.dump();
    if (!b.contains("worst_span")) return -1;
    return std::string(what) == "load" ? b.at("worst_span").at("load_kn").get<double>() : b.at("worst_span").at("bending").at("stress").get<double>();
  }
  static double row(const char* id) { return loadTableRow(id)->value; }
  // The second floor's beams (top 3000) along X, 4000 long, at y 0, 2000 and 4000, on posts at their ends.
  void floor() {
    for (int i = 0; i < 3; ++i) {
      for (const double x : {0.0, kSpan}) member("column", {x, i * 2000.0, 540}, {x, i * 2000.0, 2700});
      beams[i] = member("floor_beam", {0, i * 2000.0, 3000}, {kSpan, i * 2000.0, 3000}, 120, 300);
    }
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "machine/sugi/E70"}}}}}});
    loads();
  }
  void loads() { ok("set_load_inputs", {{"parts", parts}}); }
  void wall(double x0, double y0, double x1, double y1, double base, double height, const char* type = "interior_board") {
    ok("create_wall", {{"points", json::array({{x0, y0}, {x1, y1}})}, {"base", base}, {"height", height}, {"thickness", 120}, {"justification", "center"}, {"type", type}});
  }
};
}  // namespace

// A partition between two beams, 500 from one and 1500 from the other: three quarters and a quarter of it.
TEST_F(BeamGap2, APartitionBetweenTwoBeamsIsOnBoth) {
  floor();
  const double before[2] = {worst(beams[0], "load"), worst(beams[1], "load")};
  wall(0, 1500, kSpan, 1500, 3000, 2500);
  const double whole = kWall * 2.5 * 4.0 / 1000;  // kN
  EXPECT_NEAR(worst(beams[1], "load") - before[1], whole * 0.75, 0.02);
  EXPECT_NEAR(worst(beams[0], "load") - before[0], whole * 0.25, 0.02);
}

// A partition across the beams: the middle beam has half of each side, at one place.
TEST_F(BeamGap2, APartitionAcrossTheBeamsIsAPointOnEach) {
  floor();
  const double before = worst(beams[1], "stress");
  wall(2000, 0, 2000, 4000, 3000, 2500);
  const double p = kWall * 2.5 * 2.0;  // N
  EXPECT_NEAR(worst(beams[1], "stress") - before, p * kSpan / 4 / kZ, 0.06);
}

// A partition askew in plan was left out altogether.
TEST_F(BeamGap2, AnAskewWallIsOnTheBeamsBesideIt) {
  floor();
  const double before = worst(beams[0], "load") + worst(beams[1], "load");
  wall(500, 200, 2100, 1800, 3000, 2500);
  const double whole = kWall * 2.5 * 1.6 * std::sqrt(2.0) / 1000;
  EXPECT_NEAR(worst(beams[0], "load") + worst(beams[1], "load") - before, whole, whole * 0.1);
}

// A wall outside the last beam, on nothing: the beam beside it was within without a word.
TEST_F(BeamGap2, AWallNoBeamHoldsIsTold) {
  floor();
  ASSERT_EQ(checked(beams[2]).at("status"), "within");
  wall(0, 4600, kSpan, 4600, 3000, 2500);
  const json b = checked(beams[2]);
  EXPECT_EQ(b.at("status"), "not_evaluated") << b.at("text");
  EXPECT_NE(b.at("missing").dump().find("荷重を受ける梁が読めません"), std::string::npos);
  EXPECT_EQ(checked(beams[0]).at("status"), "within");
  EXPECT_NE(allBeamChecks(m.document()).find("受ける梁が読めなかった上の階の壁"), std::string::npos);
}

// A wall of the 1st floor on the ground is not a load of any beam.
TEST_F(BeamGap2, AWallOnTheGroundIsNoLoad) {
  floor();
  const double before = worst(beams[1], "load");
  wall(0, 1500, kSpan, 1500, 500, 2200);
  EXPECT_NEAR(worst(beams[1], "load"), before, 1e-6);
  EXPECT_EQ(allBeamChecks(m.document()).find("受ける梁が読めなかった上の階の壁"), std::string::npos);
}

// One wall drawn through two storeys: the part above the beam is on the beam.
TEST_F(BeamGap2, AWallThroughTwoStoreysIsOnTheBeamItPasses) {
  floor();
  const double before = worst(beams[0], "load");
  wall(0, 0, kSpan, 0, 500, 5000);
  EXPECT_NEAR(worst(beams[0], "load") - before, kWall * 2.5 * 4.0 / 1000, 0.02);
}

// 妻の三角 and the high side of a 片流れ: walls drawn to the plates only.
TEST_F(BeamGap2, TheUndrawnWallUpToTheRoof) {
  floor();
  wall(0, 0, kSpan, 0, 3000, 2700, "exterior_siding");
  const double before = worst(beams[0], "load");
  EXPECT_GT(before, 0);
  // Falls to +Y: the wall at y 0 is on the high side, 4000 x 0.3 = 1200 over the plates.
  ok("create_roof", {{"outline", json::array({{0, 0}, {4000, 0}, {4000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 5700}, {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}});
  EXPECT_NEAR(worst(beams[0], "load") - before, kWall * 1.2 * 4.0 / 1000, 0.03);
}

// With a beam on the wall's head, that beam has the wall over it, and the one under the wall does not.
TEST_F(BeamGap2, TheUndrawnWallIsOnTheBeamAtItsHead) {
  floor();
  for (const double x : {0.0, kSpan})
    for (const double y : {0.0, 4000.0}) member("column", {x, y, 540}, {x, y, 5700});  // through: nothing of the heads goes to the floor beams
  const auto head = member("eave_beam", {0, 0, 5940}, {kSpan, 0, 5940}, 120, 240);
  member("eave_beam", {0, 4000, 5940}, {kSpan, 4000, 5940}, 120, 240);
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {4000, 0}, {4000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 5940}, {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  parts["purlin"] = own(100);  // docs/406 その 46 A: a roof on no 母屋 asks for it
  loads();
  const double under = worst(beams[0], "load"), over = worst(head, "load");
  wall(0, 0, kSpan, 0, 3000, 2700, "exterior_siding");
  EXPECT_NEAR(worst(head, "load") - over, kWall * 1.2 * 4.0 / 1000, 0.03);
  EXPECT_NEAR(worst(beams[0], "load") - under, kWall * 2.7 * 4.0 / 1000, 0.03);
}

// The rows a person chose go before the reading by the span.
TEST_F(BeamGap2, TheChosenFloorBeamRow) {
  floor();
  const double before = worst(beams[1], "stress");
  parts["floor_beam_upper"] = {{"row", "floor_beam_8m"}};
  loads();
  EXPECT_NEAR(worst(beams[1], "stress") - before, (row("floor_beam_8m") - row("floor_beam_4m")) * 2000 / 1e6 * kSpan * kSpan / 8 / kZ, 0.02);
}

TEST_F(BeamGap2, TheChosenPurlinRow) {
  floor();
  for (const double x : {0.0, kSpan})
    for (const double y : {0.0, 4000.0}) member("column", {x, y, 3000}, {x, y, 5700});
  const auto eave = member("eave_beam", {0, 0, 5940}, {kSpan, 0, 5940}, 120, 240);
  member("eave_beam", {0, 4000, 5940}, {kSpan, 4000, 5940}, 120, 240);
  const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {4000, 0}, {4000, 4000}, {0, 4000}})}, {"kind", "gable"}, {"height", 5940}, {"pitch", 3}, {"eave", 300}, {"gable_eave", 0}, {"ridge", "long"}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  parts["purlin"] = own(100);  // a roof on no 母屋 with no weight for its timbers is not evaluated (docs/406 その 46 A)
  loads();
  const double before = worst(eave, "load");
  parts["purlin"] = own(500);
  loads();
  EXPECT_NEAR(worst(eave, "load") - before, 400 * std::sqrt(1.09) * 2.3 * 4.0 / 1000, 0.1);
}
