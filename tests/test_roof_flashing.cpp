// C1-1 (docs/lanes/roof.md): the flashing where a roof ends against a wall standing higher
// (雨押さえ): a strip lying on the roof and an upstand at the wall's line, along the roof's sides
// against walls and round its holes; an object of its own that follows the roof.
#include <cmath>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <BRepCheck_Analyzer.hxx>
#include <Bnd_Box.hxx>
#include <TopExp_Explorer.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Operations.h"
#include "sbr/geom/Roof.h"
#include "sbr/geom/RoofFlashing.h"
#include "sbr/geom/RoofJoin.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::geom::makeRoof;
using sbr::geom::makeRoofFlashing;
using sbr::geom::RoofFlashingSpec;
using sbr::geom::RoofSpec;

namespace {
const double kSlope = std::sqrt(1.0 + 0.4 * 0.4);  // length along a slope of pitch 4 per 1 in plan
const double kRise = 100.0 * kSlope;               // a 100 roof of pitch 4 measured upright

RoofSpec roof(const std::string& kind, std::vector<gp_Pnt> outline, std::vector<int> wallSides) {
  RoofSpec s;
  s.kind = kind;
  s.outline = std::move(outline);
  s.height = 3000.0;
  s.wallSides = std::move(wallSides);
  return s;  // pitch 4, eave 600, gable eave 300, thickness 100
}

TopoDS_Shape solid(const RoofSpec& spec) {
  const auto made = makeRoof(spec);
  EXPECT_TRUE(made) << made.error();
  return made ? made->solid : TopoDS_Shape();
}

int solids(const TopoDS_Shape& shape) {
  int n = 0;
  for (TopExp_Explorer e(shape, TopAbs_SOLID); e.More(); e.Next()) ++n;
  return n;
}

// What two shapes share (mm3); 0 when they only touch.
double shared(const TopoDS_Shape& a, const TopoDS_Shape& b) {
  const auto common = sbr::geom::booleanCombine(sbr::geom::BooleanOp::Intersect, {a, b});
  return common ? sbr::geom::volume(common.value()) : 0.0;
}

// A sheet of plan area `strip` (the strip on the roof) and `upstand` (under the upstand, part of
// the strip): the strip 3 thick, the upstand `rise` high from the roof.
double sheetVolume(double strip, double upstand, double rise) { return strip * 3.0 + upstand * (rise - 3.0); }

// The command's answer ("ok", and "result" or "error").
json run(CommandApi& api, const std::string& name, const json& args) { return json::parse(api.execute(json{{"command", name}, {"args", args}}.dump())); }

json call(CommandApi& api, const std::string& name, const json& args) {
  const json r = run(api, name, args);
  EXPECT_TRUE(r.value("ok", false)) << name << ": " << r.dump();
  return r.value("result", json::object());
}

bool refused(CommandApi& api, const std::string& name, const json& args) { return !run(api, name, args).value("ok", false); }
}  // namespace

TEST(RoofFlashing, AlongTheTopOfAShedRoofAtTheWall) {
  // 6000 x 2000, falling south, its north side at the upper storey's wall.
  const RoofSpec spec = roof("shed", {gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0), gp_Pnt(6000, 2000, 0), gp_Pnt(0, 2000, 0)}, {2});
  const TopoDS_Shape slab = solid(spec);
  const auto made = makeRoofFlashing(spec, slab);
  ASSERT_TRUE(made) << made.error();
  EXPECT_TRUE(BRepCheck_Analyzer(made->solid).IsValid());
  EXPECT_EQ(solids(made->solid), 1);
  // Along the wall from corner to corner, level: the top of the slope.
  EXPECT_EQ(made->sides, 1);
  EXPECT_NEAR(made->length, 6000.0, 1e-3);
  EXPECT_NEAR(made->levelLength, 6000.0, 1e-3);
  EXPECT_NEAR(made->slopingLength, 0.0, 1e-3);
  // A strip 150 wide on the roof and an upstand 120 high, 3 thick.
  EXPECT_NEAR(sbr::geom::volume(made->solid), sheetVolume(6000.0 * 150.0, 6000.0 * 3.0, 120.0), 1.0);
  const Bnd_Box box = sbr::geom::exactBounds(made->solid);
  EXPECT_NEAR(box.CornerMin().X(), 0.0, 1e-3);
  EXPECT_NEAR(box.CornerMax().X(), 6000.0, 1e-3);
  EXPECT_NEAR(box.CornerMin().Y(), 1850.0, 1e-3);
  EXPECT_NEAR(box.CornerMax().Y(), 2000.0, 1e-3);
  const double top = 3000.0 + 0.4 * 2000.0 + kRise;  // the roof's upper edge at the wall
  EXPECT_NEAR(box.CornerMax().Z(), top + 120.0, 1e-3);
  EXPECT_NEAR(box.CornerMin().Z(), top - 0.4 * 150.0, 1e-3);  // the strip runs down the slope
  // It lies on the roof, not in it.
  EXPECT_NEAR(shared(made->solid, slab), 0.0, 1.0);

  // Other sizes.
  RoofFlashingSpec sizes;
  sizes.rise = 250.0;
  sizes.width = 90.0;
  const auto other = makeRoofFlashing(spec, slab, sizes);
  ASSERT_TRUE(other) << other.error();
  EXPECT_NEAR(sbr::geom::volume(other->solid), sheetVolume(6000.0 * 90.0, 6000.0 * 3.0, 250.0), 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(other->solid).CornerMax().Z(), top + 250.0, 1e-3);
  EXPECT_EQ(solids(other->solid), 1);
}

TEST(RoofFlashing, UpTheSlopeBesideAWall) {
  // The same roof with its east side at a wall: the flashing runs up the slope.
  const RoofSpec spec = roof("shed", {gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0), gp_Pnt(6000, 2000, 0), gp_Pnt(0, 2000, 0)}, {1});
  const TopoDS_Shape slab = solid(spec);
  const auto made = makeRoofFlashing(spec, slab);
  ASSERT_TRUE(made) << made.error();
  EXPECT_TRUE(BRepCheck_Analyzer(made->solid).IsValid());
  EXPECT_EQ(solids(made->solid), 1);
  EXPECT_NEAR(made->length, 2000.0 * kSlope, 1e-3);  // from corner to corner (the eave beyond the corner is not at the wall)
  EXPECT_NEAR(made->levelLength, 0.0, 1e-3);
  EXPECT_NEAR(sbr::geom::volume(made->solid), sheetVolume(2000.0 * 150.0, 2000.0 * 3.0, 120.0), 1.0);
  const Bnd_Box box = sbr::geom::exactBounds(made->solid);
  EXPECT_NEAR(box.CornerMin().X(), 5850.0, 1e-3);
  EXPECT_NEAR(box.CornerMax().X(), 6000.0, 1e-3);
  EXPECT_NEAR(box.CornerMin().Y(), 0.0, 1e-3);
  EXPECT_NEAR(box.CornerMax().Y(), 2000.0, 1e-3);
  EXPECT_NEAR(box.CornerMin().Z(), 3000.0 + kRise, 1e-3);
  EXPECT_NEAR(box.CornerMax().Z(), 3000.0 + 0.4 * 2000.0 + kRise + 120.0, 1e-3);
  EXPECT_NEAR(shared(made->solid, slab), 0.0, 1.0);
}

TEST(RoofFlashing, RoundTheCornerOfTheUpperStoreyAndRoundAHole) {
  // A hip roof round the corner of the upper storey (x < 7000, y > 2000): sides 3 and 4 at its walls.
  const RoofSpec corner = roof("hip", {gp_Pnt(0, 0, 0), gp_Pnt(9000, 0, 0), gp_Pnt(9000, 6000, 0), gp_Pnt(7000, 6000, 0), gp_Pnt(7000, 2000, 0),
                                       gp_Pnt(0, 2000, 0)},
                               {3, 4});
  const TopoDS_Shape slab = solid(corner);
  const auto made = makeRoofFlashing(corner, slab);
  ASSERT_TRUE(made) << made.error();
  EXPECT_TRUE(BRepCheck_Analyzer(made->solid).IsValid());
  EXPECT_EQ(solids(made->solid), 1);  // one piece round the corner
  EXPECT_EQ(made->sides, 2);
  // Level where the plane from the far eave ends at the wall, sloping where a hip plane does:
  // side 4 (7000 long) slopes for 2000 from the west hip, side 3 (4000) for 2000 from the north end.
  EXPECT_NEAR(made->levelLength, 5000.0 + 2000.0, 1e-3);
  EXPECT_NEAR(made->slopingLength, 2.0 * 2000.0 * kSlope, 1e-3);
  // The strip goes round the corner (a square 150 x 150 more), the upstand too (3 x 3).
  EXPECT_NEAR(sbr::geom::volume(made->solid), sheetVolume(11000.0 * 150.0 + 150.0 * 150.0, 11000.0 * 3.0 + 9.0, 120.0), 1.0);
  EXPECT_NEAR(shared(made->solid, slab), 0.0, 1.0);

  // Roof all round an upper storey standing in the middle: a ring round the hole.
  RoofSpec ring = roof("hip", {gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0), gp_Pnt(10000, 8000, 0), gp_Pnt(0, 8000, 0)}, {});
  ring.holes = {{gp_Pnt(3000, 3000, 0), gp_Pnt(7000, 3000, 0), gp_Pnt(7000, 5000, 0), gp_Pnt(3000, 5000, 0)}};
  const TopoDS_Shape holed = solid(ring);
  const auto round = makeRoofFlashing(ring, holed);
  ASSERT_TRUE(round) << round.error();
  EXPECT_TRUE(BRepCheck_Analyzer(round->solid).IsValid());
  EXPECT_EQ(solids(round->solid), 1);
  EXPECT_EQ(round->sides, 4);
  EXPECT_GE(round->length, 12000.0 - 1e-3);
  EXPECT_NEAR(sbr::geom::volume(round->solid), sheetVolume(4300.0 * 2300.0 - 8.0e6, 4006.0 * 2006.0 - 8.0e6, 120.0), 1.0);
  EXPECT_NEAR(shared(round->solid, holed), 0.0, 1.0);
  // The hole drawn the other way round: the same.
  ring.holes = {{gp_Pnt(3000, 5000, 0), gp_Pnt(7000, 5000, 0), gp_Pnt(7000, 3000, 0), gp_Pnt(3000, 3000, 0)}};
  const auto again = makeRoofFlashing(ring, solid(ring));
  ASSERT_TRUE(again) << again.error();
  EXPECT_NEAR(sbr::geom::volume(again->solid), sbr::geom::volume(round->solid), 1.0);
  // The outline drawn clockwise: the same as anticlockwise.
  const RoofSpec clockwise = roof("shed", {gp_Pnt(0, 2000, 0), gp_Pnt(6000, 2000, 0), gp_Pnt(6000, 0, 0), gp_Pnt(0, 0, 0)}, {0});
  const auto turned = makeRoofFlashing(clockwise, solid(clockwise));
  ASSERT_TRUE(turned) << turned.error();
  EXPECT_NEAR(sbr::geom::volume(turned->solid), sheetVolume(6000.0 * 150.0, 6000.0 * 3.0, 120.0), 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(turned->solid).CornerMin().Y(), 1850.0, 1e-3);
}

TEST(RoofFlashing, WhatIsRefused) {
  const RoofSpec plain = roof("gable", {gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0), gp_Pnt(6000, 4000, 0), gp_Pnt(0, 4000, 0)}, {});
  const auto none = makeRoofFlashing(plain, solid(plain));
  ASSERT_FALSE(none);
  EXPECT_NE(none.error().find("no side against a wall"), std::string::npos) << none.error();
  const RoofSpec spec = roof("shed", {gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0), gp_Pnt(6000, 2000, 0), gp_Pnt(0, 2000, 0)}, {2});
  RoofFlashingSpec sizes;
  sizes.rise = 5.0;
  EXPECT_FALSE(makeRoofFlashing(spec, solid(spec), sizes));
  sizes = RoofFlashingSpec{};
  sizes.width = 5000.0;
  EXPECT_FALSE(makeRoofFlashing(spec, solid(spec), sizes));
  // A roof that is not there at its wall any more.
  const RoofSpec elsewhere = roof("shed", {gp_Pnt(0, 5000, 0), gp_Pnt(6000, 5000, 0), gp_Pnt(6000, 7000, 0), gp_Pnt(0, 7000, 0)}, {});
  const auto gone = makeRoofFlashing(spec, solid(elsewhere));
  ASSERT_FALSE(gone);
  EXPECT_NE(gone.error().find("Nothing of the roof is left"), std::string::npos) << gone.error();
}

TEST(RoofsFlashed, TheFlashingFollowsItsRoof) {
  sbr::doc::Modeler m;
  CommandApi api{m};
  const json outline = json::array({json::array({0, 0}), json::array({6000, 0}), json::array({6000, 2000}), json::array({0, 2000})});
  const std::string id = call(api, "create_roof", {{"kind", "shed"}, {"outline", outline}, {"height", 3000}, {"wall_sides", json::array({2})}})
                             .at("id").get<std::string>();
  const std::string plain =
      call(api, "create_roof", {{"kind", "gable"}, {"outline", json::array({json::array({20000, 0}), json::array({26000, 0}), json::array({26000, 4000}),
                                                                             json::array({20000, 4000})})},
                                {"height", 3000}})
          .at("id").get<std::string>();
  // A roof with no side at a wall: refused, nothing changes.
  const std::size_t before = m.document().objects().size();
  EXPECT_TRUE(refused(api, "flash_roof", {{"id", plain}}));
  EXPECT_TRUE(refused(api, "flash_roof", {{"id", id}, {"remove", true}}));
  EXPECT_EQ(m.document().objects().size(), before);

  const json made = call(api, "flash_roof", {{"id", id}});
  const std::string flashing = made.at("flashing").get<std::string>();
  EXPECT_NEAR(made.at("length").get<double>(), 6.0, 1e-6);
  EXPECT_NEAR(made.at("level_length").get<double>(), 6.0, 1e-6);
  EXPECT_NEAR(made.at("sloping_length").get<double>(), 0.0, 1e-6);
  EXPECT_NEAR(made.at("rise").get<double>(), 120.0, 1e-9);
  EXPECT_NEAR(made.at("width").get<double>(), 150.0, 1e-9);
  EXPECT_EQ(m.document().objects().size(), before + 1);
  const sbr::doc::Object* sheet = m.document().find(flashing);
  ASSERT_NE(sheet, nullptr);
  EXPECT_EQ(sheet->attributes.at("kind"), "roof_flashing");
  EXPECT_EQ(sheet->attributes.at("flashing_of"), id);
  const double top = 3000.0 + 0.4 * 2000.0 + kRise;
  EXPECT_NEAR(m.document().worldBounds(*sheet).CornerMax().Z(), top + 120.0, 1e-3);
  // Said with the roof; the roof is still the roof it was.
  json info = call(api, "roof_info", {{"id", id}});
  EXPECT_EQ(info.at("flashing").at("id").get<std::string>(), flashing);
  EXPECT_NEAR(info.at("flashing").at("length").get<double>(), 6.0, 1e-6);
  EXPECT_FALSE(call(api, "roof_info", {{"id", plain}}).contains("flashing"));
  // One undo step.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().find(flashing), nullptr);
  EXPECT_FALSE(call(api, "roof_info", {{"id", id}}).contains("flashing"));
  ASSERT_TRUE(m.redo());
  ASSERT_NE(m.document().find(flashing), nullptr);

  // Again with other sizes: the same object.
  const json wider = call(api, "flash_roof", {{"id", id}, {"rise", 200}});
  EXPECT_EQ(wider.at("flashing").get<std::string>(), flashing);
  EXPECT_NEAR(wider.at("width").get<double>(), 150.0, 1e-9);
  EXPECT_EQ(m.document().objects().size(), before + 1);
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(flashing)).CornerMax().Z(), top + 200.0, 1e-3);
  EXPECT_TRUE(refused(api, "flash_roof", {{"id", id}, {"rise", 2}}));
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(flashing)).CornerMax().Z(), top + 200.0, 1e-3);

  // The roof steeper: the flashing goes up with it, in the same undo step.
  call(api, "change_roof", {{"id", id}, {"pitch", 5}});
  const double steeper = 3000.0 + 0.5 * 2000.0 + 100.0 * std::sqrt(1.25);
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(flashing)).CornerMax().Z(), steeper + 200.0, 1e-3);
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(flashing)).CornerMax().Z(), top + 200.0, 1e-3);
  // The roof moved: the flashing with it. The flashing moved alone: back on its roof.
  call(api, "move", {{"ids", json::array({id})}, {"vector", json::array({1000, 500, 300})}});
  Bnd_Box box = m.document().worldBounds(*m.document().find(flashing));
  EXPECT_NEAR(box.CornerMin().X(), 1000.0, 1e-3);
  EXPECT_NEAR(box.CornerMax().Y(), 2500.0, 1e-3);
  EXPECT_NEAR(box.CornerMax().Z(), top + 500.0, 1e-3);
  call(api, "move", {{"ids", json::array({flashing})}, {"vector", json::array({0, 0, 900})}});
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(flashing)).CornerMax().Z(), top + 500.0, 1e-3);
  // Another side at a wall too: the flashing runs along both. None: the flashing goes.
  call(api, "change_roof", {{"id", id}, {"wall_sides", json::array({1, 2})}});
  info = call(api, "roof_info", {{"id", id}});
  EXPECT_NEAR(info.at("flashing").at("length").get<double>(), 6.0 + 2.0 * kSlope, 1e-6);
  EXPECT_NEAR(info.at("flashing").at("sloping_length").get<double>(), 2.0 * kSlope, 1e-6);
  call(api, "change_roof", {{"id", id}, {"wall_sides", json::array()}});
  EXPECT_EQ(m.document().find(flashing), nullptr);
  EXPECT_FALSE(call(api, "roof_info", {{"id", id}}).contains("flashing"));
  ASSERT_TRUE(m.undo());
  ASSERT_NE(m.document().find(flashing), nullptr);

  // Erased like any object; taken away by the command; gone with its roof.
  call(api, "delete", {{"ids", json::array({flashing})}});
  EXPECT_FALSE(call(api, "roof_info", {{"id", id}}).contains("flashing"));
  ASSERT_NE(m.document().find(id), nullptr);
  ASSERT_TRUE(m.undo());
  call(api, "flash_roof", {{"id", id}, {"remove", true}});
  EXPECT_EQ(m.document().find(flashing), nullptr);
  ASSERT_TRUE(m.undo());
  call(api, "delete", {{"ids", json::array({id})}});
  EXPECT_EQ(m.document().find(flashing), nullptr);
  EXPECT_EQ(m.document().objects().size(), before - 1);
  ASSERT_TRUE(m.undo());
  ASSERT_NE(m.document().find(flashing), nullptr);

  // Saved and opened: still the roof's flashing, and it still follows.
  const std::string file = testing::TempDir() + "roof_flashing.sbr";
  call(api, "save", {{"replace", true}, {"path", file}});
  sbr::doc::Modeler opened;
  CommandApi again{opened};
  call(again, "open", {{"path", file}});
  info = call(again, "roof_info", {{"id", id}});
  EXPECT_EQ(info.at("flashing").at("id").get<std::string>(), flashing);
  EXPECT_NEAR(info.at("flashing").at("rise").get<double>(), 200.0, 1e-9);
  const double zBefore = opened.document().worldBounds(*opened.document().find(flashing)).CornerMax().Z();
  call(again, "change_roof", {{"id", id}, {"height", info.at("height").get<double>() + 250.0}});
  EXPECT_NEAR(opened.document().worldBounds(*opened.document().find(flashing)).CornerMax().Z(), zBefore + 250.0, 1e-3);
}

TEST(RoofsFlashed, OnARoofCutByTheUpperStoreyAndOnJoinedRoofs) {
  sbr::doc::Modeler m;
  CommandApi api{m};
  // A hip roof over the whole ground floor, an upper storey standing in its middle.
  const std::string id =
      call(api, "create_roof", {{"kind", "hip"}, {"outline", json::array({json::array({0, 0}), json::array({10000, 0}), json::array({10000, 8000}),
                                                                           json::array({0, 8000})})},
                                {"height", 3000}})
          .at("id").get<std::string>();
  call(api, "create_wall", {{"points", {{3000, 3000}, {7000, 3000}, {7000, 5000}, {3000, 5000}, {3000, 3000}}}, {"thickness", 120}, {"height", 2700},
                            {"base", 3000}});
  EXPECT_TRUE(refused(api, "flash_roof", {{"id", id}}));  // not cut yet: no side at a wall
  call(api, "cut_roof_by_upper_storey", {{"id", id}});
  const json made = call(api, "flash_roof", {{"id", id}});
  const std::string flashing = made.at("flashing").get<std::string>();
  EXPECT_GE(made.at("length").get<double>(), 12.0 - 1e-6);
  const sbr::doc::Object* sheet = m.document().find(flashing);
  ASSERT_NE(sheet, nullptr);
  EXPECT_NEAR(sbr::geom::volume(sheet->shape), sheetVolume(4300.0 * 2300.0 - 8.0e6, 4006.0 * 2006.0 - 8.0e6, 120.0), 1.0);
  // The hole filled again: no side at a wall, the flashing goes with it (one undo step brings both back).
  call(api, "change_roof", {{"id", id}, {"holes", json::array()}});
  EXPECT_EQ(m.document().find(flashing), nullptr);
  ASSERT_TRUE(m.undo());
  ASSERT_NE(m.document().find(flashing), nullptr);
}

TEST(RoofFlashing, InTheValleysWhereAWingRunsIntoASlope) {
  // A gable roof with its ridge east-west (bearing at 5600), a lower wing (5000) from the south.
  RoofSpec main = roof("gable", {gp_Pnt(0, 0, 0), gp_Pnt(10000, 0, 0), gp_Pnt(10000, 6000, 0), gp_Pnt(0, 6000, 0)}, {});
  main.height = 5600.0;
  RoofSpec wing = roof("gable", {gp_Pnt(3000, -4000, 0), gp_Pnt(7000, -4000, 0), gp_Pnt(7000, 3000, 0), gp_Pnt(3000, 3000, 0)}, {});
  wing.height = 5000.0;
  const auto joined = sbr::geom::joinRoofs({main, wing});
  ASSERT_TRUE(joined) << joined.error();
  const TopoDS_Shape& high = joined->roofs[0];
  const TopoDS_Shape& low = joined->roofs[1];
  // Not joined: no valley, and no side at a wall.
  EXPECT_FALSE(makeRoofFlashing(wing, solid(wing)));
  // The wing's two valleys: its planes (5000 + 0.4 from its eave lines x 3000 / 7000) meet the
  // main roof's south plane (5600 + 0.4 y) on y = x - 4500 and y = 5500 - x, from the main roof's
  // eave edge (y -600, x 3900 / 6100) up to the wing's ridge (x 5000, y 500): 1100 each way in
  // plan, 440 up.
  const auto made = makeRoofFlashing(wing, low, {}, {high});
  ASSERT_TRUE(made) << made.error();
  EXPECT_TRUE(BRepCheck_Analyzer(made->solid).IsValid());
  EXPECT_NEAR(made->valleyLength, 2.0 * std::sqrt(2.0 * 1100.0 * 1100.0 + 440.0 * 440.0), 0.01);
  EXPECT_NEAR(made->length, 0.0, 1e-9);
  EXPECT_EQ(made->sides, 0);
  EXPECT_EQ(solids(made->solid), 1);  // one sheet, the two valleys meeting at the wing's ridge
  // It lies on both roofs, in neither, 150 to either side of the valleys' lines.
  EXPECT_NEAR(shared(made->solid, low), 0.0, 1.0);
  EXPECT_NEAR(shared(made->solid, high), 0.0, 1.0);
  const Bnd_Box box = sbr::geom::exactBounds(made->solid);
  const double reach = 150.0 / std::sqrt(2.0);
  EXPECT_NEAR(box.CornerMin().X(), 3900.0 - reach, 1e-3);
  EXPECT_NEAR(box.CornerMax().X(), 6100.0 + reach, 1e-3);
  EXPECT_NEAR(box.CornerMax().Y(), 500.0 + 150.0 / std::sqrt(2.0), 1e-3);
  EXPECT_GT(sbr::geom::volume(made->solid), 2.0 * 1100.0 * std::sqrt(2.0) * 300.0 * 3.0 * 0.8);
  EXPECT_LT(sbr::geom::volume(made->solid), 2.0 * 1100.0 * std::sqrt(2.0) * 300.0 * 3.0 * 1.3);
  // The main roof has no valley of its own (they are the wing's): refused.
  EXPECT_FALSE(makeRoofFlashing(main, high, {}, {low}));
}

TEST(RoofsFlashed, TheValleySheetFollowsTheJoinedRoofs) {
  sbr::doc::Modeler m;
  CommandApi api{m};
  const auto make = [&](double x0, double y0, double x1, double y1, double height) {
    return call(api, "create_roof", {{"kind", "gable"}, {"outline", {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}}, {"height", height}}).at("id").get<std::string>();
  };
  const std::string main = make(0, 0, 10000, 6000, 5600);
  const std::string wing = make(3000, -4000, 7000, 3000, 5000);
  const double valley = 2.0 * std::sqrt(2.0 * 1100.0 * 1100.0 + 440.0 * 440.0) / 1000.0;
  // Not joined yet: nowhere to put one.
  EXPECT_TRUE(refused(api, "flash_roof", {{"id", wing}}));
  call(api, "join_roofs", {{"ids", json::array({wing})}});
  EXPECT_TRUE(refused(api, "flash_roof", {{"id", main}}));  // the valleys are the lower roof's
  const json made = call(api, "flash_roof", {{"id", wing}});
  const std::string flashing = made.at("flashing").get<std::string>();
  EXPECT_NEAR(made.at("valley_length").get<double>(), valley, 1e-5);
  EXPECT_NEAR(made.at("length").get<double>(), 0.0, 1e-9);
  EXPECT_NEAR(call(api, "roof_info", {{"id", wing}}).at("flashing").at("valley_length").get<double>(), valley, 1e-5);
  // The wing's eave 200 higher: its ridge meets the slope 500 further in, the valleys are longer; one undo step.
  call(api, "change_roof", {{"id", wing}, {"height", 5200}});
  // Now on y = x - 4000, from the main roof's eave edge (x 3400) to the wing's ridge (y 1000): 1600 each way, 640 up.
  const double longer = 2.0 * std::sqrt(2.0 * 1600.0 * 1600.0 + 640.0 * 640.0) / 1000.0;
  const json now = call(api, "roof_info", {{"id", wing}}).at("flashing");
  EXPECT_EQ(now.at("id").get<std::string>(), flashing);
  EXPECT_NEAR(now.at("valley_length").get<double>(), longer, 1e-5);
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(flashing)).CornerMax().Y(), 1000.0 + 150.0 / std::sqrt(2.0), 1e-3);
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(m.document().worldBounds(*m.document().find(flashing)).CornerMax().Y(), 500.0 + 150.0 / std::sqrt(2.0), 1e-3);
  // The main roof moved east by 500: the wing is joined again and its valleys with it (still the same length).
  call(api, "move", {{"ids", json::array({main})}, {"vector", json::array({500, 0, 0})}});
  EXPECT_NEAR(call(api, "roof_info", {{"id", wing}}).at("flashing").at("valley_length").get<double>(), valley, 1e-5);
  ASSERT_TRUE(m.undo());
  // Released: no valley any more, the sheet goes; undone, it is back.
  call(api, "join_roofs", {{"ids", json::array({wing})}, {"release", true}});
  EXPECT_EQ(m.document().find(flashing), nullptr);
  ASSERT_TRUE(m.undo());
  ASSERT_NE(m.document().find(flashing), nullptr);
  // Joined after the flashing was asked for at a wall: the valleys come with the join.
  call(api, "join_roofs", {{"ids", json::array({wing})}, {"release", true}});
  call(api, "change_roof", {{"id", wing}, {"wall_sides", json::array({0})}});  // its south end at a wall
  const std::string again = call(api, "flash_roof", {{"id", wing}}).at("flashing").get<std::string>();
  EXPECT_NEAR(call(api, "roof_info", {{"id", wing}}).at("flashing").at("valley_length").get<double>(), 0.0, 1e-9);
  call(api, "join_roofs", {{"ids", json::array({wing})}});
  const json both = call(api, "roof_info", {{"id", wing}}).at("flashing");
  EXPECT_EQ(both.at("id").get<std::string>(), again);
  EXPECT_NEAR(both.at("valley_length").get<double>(), valley, 1e-5);
  EXPECT_GT(both.at("length").get<double>(), 4.0);
}
