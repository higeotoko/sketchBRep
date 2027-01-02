// C1-1 (docs/lanes/roof.md): roofs that run into each other (ridges at different heights, a
// lower wing into a higher roof's slope) are joined: none passes through another, what is hidden
// under another is left out, and seen from above nothing is missing.
#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp_Face.hxx>
#include <BRepTools.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/Roof.h"
#include "sbr/geom/RoofJoin.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::geom::joinRoofs;
using sbr::geom::makeRoof;
using sbr::geom::RoofSpec;

namespace {
const double kRise = 100.0 * std::sqrt(1.0 + 0.4 * 0.4);  // a 100 roof of pitch 4 measured upright

RoofSpec roof(const std::string& kind, double x0, double y0, double x1, double y1, double height) {
  RoofSpec s;
  s.kind = kind;
  s.outline = {gp_Pnt(x0, y0, 0), gp_Pnt(x1, y0, 0), gp_Pnt(x1, y1, 0), gp_Pnt(x0, y1, 0)};
  s.height = height;
  return s;  // pitch 4, eave 600, gable eave 300, thickness 100
}

TopoDS_Shape solid(const RoofSpec& spec) {
  const auto made = makeRoof(spec);
  EXPECT_TRUE(made) << made.error();
  return made ? made->solid : TopoDS_Shape();
}

// What is seen of it from above, were nothing over it: its faces that look up, in plan (mm2).
double lookingUp(const TopoDS_Shape& shape) {
  double plan = 0.0;
  for (TopExp_Explorer e(shape, TopAbs_FACE); e.More(); e.Next()) {
    const TopoDS_Face face = TopoDS::Face(e.Current());
    double u0, u1, v0, v1;
    BRepTools::UVBounds(face, u0, u1, v0, v1);
    BRepGProp_Face props(face);
    gp_Pnt at;
    gp_Vec normal;
    props.Normal((u0 + u1) / 2, (v0 + v1) / 2, at, normal);
    if (normal.Magnitude() < 1e-12) continue;
    const double up = normal.Z() / normal.Magnitude();
    if (up > 1e-6) plan += sbr::geom::area(face) * up;
  }
  return plan;
}

double shared(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  const auto common = sbr::geom::booleanCombine(sbr::geom::BooleanOp::Intersect, {a, b});
  return common ? sbr::geom::volume(common.value()) : 0.0;
}

int solids(const TopoDS_Shape& shape) {
  int n = 0;
  for (TopExp_Explorer e(shape, TopAbs_SOLID); e.More(); e.Next()) ++n;
  return n;
}

// The main roof: a gable over 10000 x 6000 bearing at 5600, its ridge east-west at y 3000.
RoofSpec mainRoof() { return roof("gable", 0, 0, 10000, 6000, 5600); }
// A lower wing to the south: a gable over 4000 x 7000 bearing at 5000, its ridge north-south at
// x 5000, drawn up to under the main roof's ridge.
RoofSpec wing() { return roof("gable", 3000, -4000, 7000, 3000, 5000); }
}  // namespace

TEST(RoofJoin, ALowerWingRunsIntoTheSlopeOfAHigherRoof) {
  const TopoDS_Shape a = solid(mainRoof()), b = solid(wing());
  EXPECT_GT(shared(a, b), 1e6);  // as drawn they pass through each other
  const auto joined = joinRoofs({mainRoof(), wing()});
  ASSERT_TRUE(joined) << joined.error();
  ASSERT_EQ(joined->roofs.size(), 2u);
  EXPECT_TRUE(joined->changed[0]);
  EXPECT_TRUE(joined->changed[1]);
  const TopoDS_Shape &main = joined->roofs[0], &low = joined->roofs[1];
  EXPECT_TRUE(BRepCheck_Analyzer(main).IsValid());
  EXPECT_TRUE(BRepCheck_Analyzer(low).IsValid());
  EXPECT_EQ(solids(main), 1);
  EXPECT_EQ(solids(low), 1);
  // None passes through the other any more.
  EXPECT_LT(shared(main, low), 1.0);
  // The wing ends where its ridge meets the main roof's slope: 5800 = 5600 + 0.4 y at y 500.
  const auto lowBox = sbr::geom::exactBounds(low);
  EXPECT_NEAR(lowBox.CornerMax().Y(), 500, 1.0);
  EXPECT_NEAR(lowBox.CornerMin().Y(), -4300, 1e-4);        // its south verge as drawn
  EXPECT_NEAR(lowBox.CornerMax().Z(), 5800 + kRise, 1e-4);  // its ridge as high as drawn
  // The main roof keeps its size; it loses its eave under the wing (between the valleys: at the
  // eave's end the wing's underside is above it from x 3900 to 6100, up to the point at y 500).
  const auto mainBox = sbr::geom::exactBounds(main), wasBox = sbr::geom::exactBounds(a);
  EXPECT_LT(mainBox.CornerMin().Distance(wasBox.CornerMin()), 1e-4);
  EXPECT_LT(mainBox.CornerMax().Distance(wasBox.CornerMax()), 1e-4);
  const double triangle = 0.5 * 2200.0 * 1100.0;
  EXPECT_LT(sbr::geom::volume(main), sbr::geom::volume(a) - 0.5 * triangle * kRise);
  EXPECT_GT(sbr::geom::volume(main), sbr::geom::volume(a) - 1.5 * triangle * kRise);
  // Seen from above nothing is missing: both roofs' plans together (the main roof 10600 x 7200,
  // the wing 5200 wide for 3700 south of it). Little is there twice: the wing's low slopes under
  // the main roof's eave up to its wall line (2 x 1500 x 600), and along the valleys.
  const double plan = 10600.0 * 7200.0 + 5200.0 * 3700.0;
  const double seen = lookingUp(main) + lookingUp(low);
  EXPECT_GT(seen, plan - 10.0);
  EXPECT_LT(seen, plan + 1.8e6 + 1.5e6);
  // Under the main roof's eave the wing's low slopes run on to the wall line (y 0), no further.
  {
    // A block over the wing's plan north of the wall line, from the ground up.
    RoofSpec strip = roof("shed", 2400, 0, 7600, 3300, 0);
    strip.eave = strip.gableEave = 0;
    strip.thickness = 20000;
    strip.pitch = 0.001;
    // What of the wing lies north of the wall line: only its ridge above the main roof's slope.
    const double north = shared(low, solid(strip));
    EXPECT_GT(north, 1.0);
    EXPECT_LT(north, 0.05 * sbr::geom::volume(b));
  }
  // In the other order: the same two roofs.
  const auto other = joinRoofs({wing(), mainRoof()});
  ASSERT_TRUE(other) << other.error();
  EXPECT_NEAR(sbr::geom::volume(other->roofs[1]), sbr::geom::volume(main), 1.0);
  EXPECT_NEAR(sbr::geom::volume(other->roofs[0]), sbr::geom::volume(low), 1.0);
}

TEST(RoofJoin, UnderAnEaveWithoutTouchingNothingChanges) {
  // A lower roof whose high end passes under the main roof's south eave (the eave's underside at
  // 5360, the lower roof's top at most 3000 + 0.4 x 3000 + rise): apart.
  const TopoDS_Shape a = solid(mainRoof());
  RoofSpec lean = roof("shed", 2000, -3000, 8000, 0, 3000);
  lean.wallSides = {2};  // its north side against the wall under the main roof
  const TopoDS_Shape b = solid(lean);
  const auto joined = joinRoofs({mainRoof(), lean});
  ASSERT_TRUE(joined) << joined.error();
  EXPECT_FALSE(joined->changed[0]);
  EXPECT_FALSE(joined->changed[1]);
  EXPECT_NEAR(sbr::geom::volume(joined->roofs[0]), sbr::geom::volume(a), 1e-6);
  EXPECT_NEAR(sbr::geom::volume(joined->roofs[1]), sbr::geom::volume(b), 1e-6);
  // Drawn on into the building under the main roof (to y 2000): it ends at the wall line.
  RoofSpec deep = roof("shed", 2000, -3000, 8000, 2000, 3000);
  const auto cut = joinRoofs({mainRoof(), deep});
  ASSERT_TRUE(cut) << cut.error();
  EXPECT_FALSE(cut->changed[0]);
  EXPECT_TRUE(cut->changed[1]);
  EXPECT_NEAR(sbr::geom::exactBounds(cut->roofs[1]).CornerMax().Y(), 0, 1e-3);
  // Far apart, and one roof alone: as given.
  const auto apart = joinRoofs({mainRoof(), roof("hip", 30000, 0, 36000, 5000, 3000)});
  ASSERT_TRUE(apart) << apart.error();
  EXPECT_FALSE(apart->changed[0] || apart->changed[1]);
  const auto alone = joinRoofs({mainRoof()});
  ASSERT_TRUE(alone) << alone.error();
  EXPECT_FALSE(alone->changed[0]);
}

TEST(RoofJoin, RidgesAtDifferentHeightsSideBySide) {
  // Two gables in one line with the south eave in one line, the east one narrower (its ridge
  // lower): their south slopes lie in one plane; the higher roof's verge (300) hangs over the
  // lower roof, whose own verge (300) lies in the higher roof's slab and building.
  const RoofSpec high = roof("gable", 0, 0, 6000, 6000, 3000);
  RoofSpec low = roof("gable", 6000, 0, 10000, 4000, 3000);
  low.gableSides = {1, 3};
  const TopoDS_Shape a = solid(high), b = solid(low);
  ASSERT_GT(shared(a, b), 1.0);
  const auto joined = joinRoofs({high, low});
  ASSERT_TRUE(joined) << joined.error();
  EXPECT_LT(shared(joined->roofs[0], joined->roofs[1]), 1.0);
  EXPECT_TRUE(joined->changed[1]);
  for (const TopoDS_Shape& s : joined->roofs) EXPECT_TRUE(BRepCheck_Analyzer(s).IsValid());
  // The higher roof whole (the stretch where the slabs cross is its own); the lower roof ends at
  // the higher roof's verge or under it.
  EXPECT_NEAR(sbr::geom::volume(joined->roofs[0]), sbr::geom::volume(a), 1.0);
  EXPECT_LT(sbr::geom::volume(joined->roofs[1]), sbr::geom::volume(b) - 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(joined->roofs[1]).CornerMax().X(), 10300, 1e-4);
  EXPECT_NEAR(sbr::geom::exactBounds(joined->roofs[1]).CornerMin().X(), 6000, 1e-3);  // from the higher roof's wall line (under its verge)
}

TEST(RoofJoin, ThreeRoofsAndWhatIsRefused) {
  // The main roof with a wing to the south and another to the north.
  const auto joined = joinRoofs({wing(), mainRoof(), roof("gable", 3000, 3000, 7000, 10000, 5000)});
  ASSERT_TRUE(joined) << joined.error();
  for (std::size_t i = 0; i < 3; ++i) {
    EXPECT_TRUE(joined->changed[i]) << i;
    EXPECT_TRUE(BRepCheck_Analyzer(joined->roofs[i]).IsValid()) << i;
    for (std::size_t j = i + 1; j < 3; ++j) EXPECT_LT(shared(joined->roofs[i], joined->roofs[j]), 1.0) << i << " " << j;
  }
  EXPECT_NEAR(sbr::geom::exactBounds(joined->roofs[0]).CornerMax().Y(), 500, 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(joined->roofs[2]).CornerMin().Y(), 5500, 1.0);
  // A small roof just under the main roof's south slope, half in its slab and all within its
  // walls: nothing of it would be left.
  RoofSpec small = roof("shed", 4000, 1000, 6000, 2000, 5950);
  const auto inside = joinRoofs({mainRoof(), small});
  ASSERT_FALSE(inside);
  EXPECT_NE(inside.error().find("nothing of it would be left"), std::string::npos) << inside.error();
}

// --- through the model ---------------------------------------------------------------------
namespace {
struct RoofsJoined : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string refusal(const std::string& command, json args) {
    const json r = call(command, args);
    return r.value("ok", true) ? std::string() : r.dump();
  }
  TopoDS_Shape shape(const std::string& id) { return modeler.document().worldShape(*modeler.document().find(id)); }
  double volume(const std::string& id) { return sbr::geom::volume(shape(id)); }
  std::string make(const std::string& kind, double x0, double y0, double x1, double y1, double height) {
    return ok("create_roof", {{"outline", {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}}, {"kind", kind}, {"height", height}})["id"];
  }
};
}  // namespace

TEST_F(RoofsJoined, JoinedRoofsStayRoofsAndAreJoinedAgainWhenOneChanges) {
  const std::string main = make("gable", 0, 0, 10000, 6000, 5600), low = make("gable", 3000, -4000, 7000, 3000, 5000);
  const double mainWhole = volume(main), lowWhole = volume(low);
  const auto steps = modeler.history().undoCount();
  // One roof named: with the roof that runs into it.
  const json joined = ok("join_roofs", {{"ids", {low}}});
  EXPECT_EQ(joined["roofs"].size(), 2u);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_LT(volume(main), mainWhole - 1.0);
  EXPECT_LT(volume(low), lowWhole - 1.0);
  EXPECT_LT(shared(shape(main), shape(low)), 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(shape(low)).CornerMax().Y(), 500, 1.0);
  // Still roofs: read as before, each naming the other.
  json info = ok("roof_info", {{"id", low}});
  EXPECT_EQ(info["joined_with"], json({main}));
  EXPECT_EQ(info["kind"], "gable");
  // Its areas are of what is left of it: all of it south of the main roof's eave (y -4300 to
  // -600), less than the whole roof, every face at the roof's pitch.
  EXPECT_GT(info["plan_area"].get<double>(), 5.2 * 3.7);
  EXPECT_LT(info["plan_area"].get<double>(), 5.2 * 7.6 - 1.0);
  EXPECT_NEAR(info["slope_area"].get<double>(), info["plan_area"].get<double>() * std::sqrt(1.16), 1e-6);
  EXPECT_EQ(ok("roof_info", {{"id", main}})["joined_with"], json({low}));
  // Again: nothing more to join. Roofs that do not touch: refused.
  const std::string far = make("hip", 30000, 0, 36000, 5000, 3000);
  EXPECT_NE(refusal("join_roofs", {{"ids", {far}}}).find("nothing to join"), std::string::npos);
  EXPECT_NE(refusal("join_roofs", {{"ids", {far, main}}}).find("nothing to join"), std::string::npos);
  EXPECT_FALSE(ok("roof_info", {{"id", far}}).contains("joined_with"));
  // The wing lower (its ridge 5400, under the main eave): joined again, it ends at the main roof's wall line.
  ok("change_roof", {{"id", low}, {"height", 4600}});
  EXPECT_NEAR(sbr::geom::exactBounds(shape(low)).CornerMax().Y(), 0, 1.0);
  EXPECT_LT(shared(shape(main), shape(low)), 1.0);
  EXPECT_EQ(ok("roof_info", {{"id", low}})["joined_with"], json({main}));
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(sbr::geom::exactBounds(shape(low)).CornerMax().Y(), 500, 1.0);
  // The wing moved 1000 east: joined again there.
  ok("move", {{"ids", {low}}, {"vector", {1000, 0, 0}}});
  EXPECT_LT(shared(shape(main), shape(low)), 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(shape(low)).CornerMax().Y(), 500, 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(shape(low)).CornerMin().X(), 3400, 1e-4);
  ASSERT_TRUE(modeler.undo());
  // Moved away altogether: both whole, still naming each other; back: joined.
  ok("move", {{"ids", {low}}, {"vector", {0, -20000, 0}}});
  EXPECT_NEAR(volume(main), mainWhole, 1.0);
  EXPECT_NEAR(volume(low), lowWhole, 1.0);
  ok("move", {{"ids", {low}}, {"vector", {0, 20000, 0}}});
  EXPECT_LT(volume(main), mainWhole - 1.0);
  // Released: whole again, in one step; and back.
  const auto before = modeler.history().undoCount();
  ok("join_roofs", {{"ids", {low}}, {"release", true}});
  EXPECT_EQ(modeler.history().undoCount(), before + 1);
  EXPECT_NEAR(volume(main), mainWhole, 1.0);
  EXPECT_NEAR(volume(low), lowWhole, 1.0);
  EXPECT_FALSE(ok("roof_info", {{"id", main}}).contains("joined_with"));
  EXPECT_FALSE(refusal("join_roofs", {{"ids", {low}}, {"release", true}}).empty());
  ASSERT_TRUE(modeler.undo());
  EXPECT_LT(volume(main), mainWhole - 1.0);
  EXPECT_EQ(ok("roof_info", {{"id", main}})["joined_with"], json({low}));
  // The wing deleted: the main roof is whole again.
  ok("delete", {{"ids", {low}}});
  EXPECT_NEAR(volume(main), mainWhole, 1.0);
  EXPECT_FALSE(ok("roof_info", {{"id", main}}).contains("joined_with"));
  ASSERT_TRUE(modeler.undo());
  EXPECT_LT(volume(main), mainWhole - 1.0);
  // Not roofs.
  EXPECT_FALSE(refusal("join_roofs", {{"ids", {"nothing"}}}).empty());
  EXPECT_FALSE(refusal("join_roofs", {{"ids", json::array()}}).empty());
}

TEST_F(RoofsJoined, WhenALevelMovesTheRoofsOnItAreJoinedAgain) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "翼の軒", 5000}, {"", "軒", 5600}}));
  const std::string main = make("gable", 0, 0, 10000, 6000, 5600), low = make("gable", 3000, -4000, 7000, 3000, 5000);
  ok("join_roofs", {{"ids", {main, low}}});
  EXPECT_NEAR(sbr::geom::exactBounds(shape(low)).CornerMax().Y(), 500, 1.0);
  // The wing's eaves' level 200 higher: its ridge 6000 meets the main roof's slope at y 1000.
  auto levels = modeler.document().settings().levels;
  for (auto& level : levels)
    if (level.name == "翼の軒") level.elevation = 5200;
  ASSERT_TRUE(modeler.setLevels(levels));
  EXPECT_NEAR(ok("roof_info", {{"id", low}})["height"].get<double>(), 5200, 1e-6);
  EXPECT_NEAR(sbr::geom::exactBounds(shape(low)).CornerMax().Y(), 1000, 1.0);
  EXPECT_LT(shared(shape(main), shape(low)), 1.0);
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(sbr::geom::exactBounds(shape(low)).CornerMax().Y(), 500, 1.0);
}

TEST_F(RoofsJoined, SavedAndOpenedTheyAreStillJoined) {
  const std::string main = make("gable", 0, 0, 10000, 6000, 5600), low = make("gable", 3000, -4000, 7000, 3000, 5000);
  ok("join_roofs", {{"ids", {main, low}}});
  const double mainJoined = volume(main), lowJoined = volume(low);
  const std::string path = testing::TempDir() + "roof_join.sbr";
  ok("save", {{"replace", true}, {"path", path}});
  sbr::doc::Modeler opened;
  CommandApi other{opened};
  const json r = json::parse(other.execute(json{{"command", "open"}, {"args", {{"path", path}}}}.dump()));
  ASSERT_TRUE(r.value("ok", false)) << r.dump();
  const auto* m = opened.document().find(main);
  const auto* l = opened.document().find(low);
  ASSERT_NE(m, nullptr);
  ASSERT_NE(l, nullptr);
  EXPECT_NEAR(sbr::geom::volume(opened.document().worldShape(*m)), mainJoined, 1.0);
  EXPECT_NEAR(sbr::geom::volume(opened.document().worldShape(*l)), lowJoined, 1.0);
  const auto info = opened.roofInfo(low);
  ASSERT_TRUE(info) << info.error();
  EXPECT_EQ(info->joins, std::vector<std::string>({main}));
  // Changed there: joined again.
  sbr::geom::RoofSpec spec = info->spec;
  spec.height = 4600;
  ASSERT_TRUE(opened.changeRoof(low, spec));
  EXPECT_NEAR(sbr::geom::exactBounds(opened.document().worldShape(*opened.document().find(low))).CornerMax().Y(), 0, 1.0);
}
