// C1-1 (docs/lanes/roof.md): a lower roof drawn under the upper storey is cut by that storey's
// shape. The sizes are checked against hand calculations: seen from above a roof covers its
// outline grown by the overhangs of the sides that are not against a wall.
#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <BRepCheck_Analyzer.hxx>
#include <TopExp_Explorer.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/geom/Roof.h"
#include "sbr/geom/RoofCut.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::geom::cutRoofOutline;
using sbr::geom::makeRoof;
using sbr::geom::RoofSpec;

namespace {
const double kRise = 100.0 * std::sqrt(1.0 + 0.4 * 0.4);  // a 100 roof of pitch 4 measured upright

using Outline = std::vector<gp_Pnt>;

Outline box(double x0, double y0, double x1, double y1) {
  return {gp_Pnt(x0, y0, 0), gp_Pnt(x1, y0, 0), gp_Pnt(x1, y1, 0), gp_Pnt(x0, y1, 0)};
}

// The ground floor 12000 x 8000, its roof bearing at 3000.
RoofSpec lower(const std::string& kind) {
  RoofSpec s;
  s.kind = kind;
  s.outline = box(0, 0, 12000, 8000);
  s.height = 3000;
  return s;  // pitch 4, eave 600, gable eave 300, thickness 100
}

void expectOutline(const RoofSpec& s, const std::vector<std::pair<double, double>>& want) {
  ASSERT_EQ(s.outline.size(), want.size());
  for (std::size_t i = 0; i < want.size(); ++i) {
    EXPECT_NEAR(s.outline[i].X(), want[i].first, 1e-3) << "corner " << i;
    EXPECT_NEAR(s.outline[i].Y(), want[i].second, 1e-3) << "corner " << i;
  }
}

int solids(const TopoDS_Shape& shape) {
  int n = 0;
  for (TopExp_Explorer e(shape, TopAbs_SOLID); e.More(); e.Next()) ++n;
  return n;
}

struct Box {
  double x0, y0, z0, x1, y1, z1;
};
Box bounds(const TopoDS_Shape& solid) {
  const auto b = sbr::geom::exactBounds(solid);
  return {b.CornerMin().X(), b.CornerMin().Y(), b.CornerMin().Z(), b.CornerMax().X(), b.CornerMax().Y(), b.CornerMax().Z()};
}
}  // namespace

TEST(RoofCut, AHipRoofUnderTheUpperStoreyEndsAtItsWall) {
  // The upper storey over the west 8000: on the roof's own lines, and reaching beyond them.
  for (const Outline& storey : {box(0, 0, 8000, 8000), box(-60, -60, 8000, 8060)}) {
    const auto cut = cutRoofOutline(lower("hip"), {storey});
    ASSERT_TRUE(cut) << cut.error();
    ASSERT_EQ(cut->pieces.size(), 1u);
    EXPECT_NEAR(cut->removed, 8000.0 * 8000.0, 1.0);
    EXPECT_EQ(cut->dropped, 0);
    const RoofSpec& piece = cut->pieces.front();
    // Numbered from what is left of the roof's first side; the cut is the last side.
    expectOutline(piece, {{8000, 0}, {12000, 0}, {12000, 8000}, {8000, 8000}});
    EXPECT_EQ(piece.wallSides, std::vector<int>({3}));
    EXPECT_TRUE(piece.gableSides.empty());
    EXPECT_DOUBLE_EQ(piece.height, 3000);
    const auto roof = makeRoof(piece);
    ASSERT_TRUE(roof) << roof.error();
    EXPECT_TRUE(BRepCheck_Analyzer(roof->solid).IsValid());
    EXPECT_EQ(solids(roof->solid), 1);
    // Eaves 600 on three sides, none at the wall.
    EXPECT_NEAR(roof->planArea, 4600.0 * 9200.0, 1.0);
    const Box b = bounds(roof->solid);
    EXPECT_NEAR(b.x0, 8000, 1e-4);  // upright at the wall
    EXPECT_NEAR(b.x1, 12600, 1e-4);
    EXPECT_NEAR(b.y0, -600, 1e-4);
    EXPECT_NEAR(b.y1, 8600, 1e-4);
    // The east plane rises 4000 to the wall, the north and south planes 4000 to the ridge that
    // runs into the wall: the faces meet there at 3000 + 0.4 x 4000.
    EXPECT_NEAR(roof->ridgeHeight, 4600 + kRise, 1e-4);
    EXPECT_NEAR(roof->eaveHeight, 3000 - 240, 1e-4);
  }
}

TEST(RoofCut, TheOtherPlanesRiseToTheWallWhereTheFarEaveWasCutAway) {
  // A narrow upper storey along the west: 2000 of a roof 12000 wide. As drawn, the west plane
  // would fall towards the storey's wall from the ridge. Cut, there is no west plane: the east
  // plane and the ridge run on up to the wall.
  const auto cut = cutRoofOutline(lower("hip"), {box(-60, -60, 2000, 8060)});
  ASSERT_TRUE(cut) << cut.error();
  ASSERT_EQ(cut->pieces.size(), 1u);
  const auto roof = makeRoof(cut->pieces.front());
  ASSERT_TRUE(roof) << roof.error();
  EXPECT_NEAR(roof->planArea, 10600.0 * 9200.0, 1.0);
  // The ridge at y 4000 (3000 + 1600) all the way from the east hips to the wall.
  EXPECT_NEAR(roof->ridgeHeight, 4600 + kRise, 1e-4);
  EXPECT_NEAR(bounds(roof->solid).x0, 2000, 1e-4);
}

TEST(RoofCut, AGableRoofKeepsItsRidge) {
  // Ridge along the long side (east-west), gables east and west. The west 8000 cut away: what
  // is left is shorter east-west than north-south, but its ridge still runs east-west, into the wall.
  const auto cut = cutRoofOutline(lower("gable"), {box(0, 0, 8000, 8000)});
  ASSERT_TRUE(cut) << cut.error();
  ASSERT_EQ(cut->pieces.size(), 1u);
  const RoofSpec& piece = cut->pieces.front();
  EXPECT_EQ(piece.gableSides, std::vector<int>({1}));  // the east gable
  EXPECT_EQ(piece.wallSides, std::vector<int>({3}));
  const auto roof = makeRoof(piece);
  ASSERT_TRUE(roof) << roof.error();
  const Box b = bounds(roof->solid);
  EXPECT_NEAR(b.x0, 8000, 1e-4);
  EXPECT_NEAR(b.x1, 12300, 1e-4);  // verge 300
  EXPECT_NEAR(b.y0, -600, 1e-4);   // eaves 600
  EXPECT_NEAR(b.y1, 8600, 1e-4);
  EXPECT_NEAR(roof->ridgeHeight, 4600 + kRise, 1e-4);

  // Both gables cut away (the storey over the west, another over the east): no new gables.
  const auto middle = cutRoofOutline(lower("gable"), {box(0, 0, 4000, 8000), box(9000, 0, 12000, 8000)});
  ASSERT_TRUE(middle) << middle.error();
  ASSERT_EQ(middle->pieces.size(), 1u);
  EXPECT_EQ(middle->pieces.front().wallSides, std::vector<int>({1, 3}));
  const auto between = makeRoof(middle->pieces.front());
  ASSERT_TRUE(between) << between.error();
  const Box m = bounds(between->solid);
  EXPECT_NEAR(m.x0, 4000, 1e-4);
  EXPECT_NEAR(m.x1, 9000, 1e-4);
  EXPECT_NEAR(m.y0, -600, 1e-4);
  EXPECT_NEAR(m.y1, 8600, 1e-4);
  EXPECT_NEAR(between->ridgeHeight, 4600 + kRise, 1e-4);

  // The ridge along the short side as drawn: kept that way too.
  RoofSpec across = lower("gable");
  across.ridge = "short";
  const auto other = cutRoofOutline(across, {box(0, 0, 8000, 8000)});
  ASSERT_TRUE(other) << other.error();
  EXPECT_EQ(other->pieces.front().gableSides, std::vector<int>({0, 2}));
  const auto roofAcross = makeRoof(other->pieces.front());
  ASSERT_TRUE(roofAcross) << roofAcross.error();
  EXPECT_NEAR(bounds(roofAcross->solid).y0, -300, 1e-4);  // verges north and south
  EXPECT_NEAR(roofAcross->ridgeHeight, 3000 + 0.4 * 4000 + kRise, 1e-4);  // the one plane from the east eave, up to the wall
}

TEST(RoofCut, AShedRoofStaysInItsPlane) {
  // Falling east (away from the storey): its low side is left; it rises to the wall.
  RoofSpec east = lower("shed");
  east.fallX = 1, east.fallY = 0;
  const auto whole = makeRoof(east);
  ASSERT_TRUE(whole) << whole.error();
  const auto cut = cutRoofOutline(east, {box(0, 0, 8000, 8000)});
  ASSERT_TRUE(cut) << cut.error();
  ASSERT_EQ(cut->pieces.size(), 1u);
  EXPECT_DOUBLE_EQ(cut->pieces.front().height, 3000);
  const auto roof = makeRoof(cut->pieces.front());
  ASSERT_TRUE(roof) << roof.error();
  EXPECT_NEAR(roof->eaveHeight, whole->eaveHeight, 1e-4);
  EXPECT_NEAR(roof->ridgeHeight, 3000 + 0.4 * 4000 + kRise, 1e-4);  // at the wall, no overhang there
  EXPECT_NEAR(roof->planArea, 4600.0 * 8600.0, 1.0);                 // eave 600 east, verges 300

  // Falling west (towards the storey), as drawn: the side it fell to is gone. The same plane:
  // its bearing height is the plane's at the wall.
  RoofSpec west = lower("shed");
  west.fallX = -1, west.fallY = 0;
  const auto wholeWest = makeRoof(west);
  ASSERT_TRUE(wholeWest) << wholeWest.error();
  const auto cutWest = cutRoofOutline(west, {box(0, 0, 8000, 8000)});
  ASSERT_TRUE(cutWest) << cutWest.error();
  EXPECT_NEAR(cutWest->pieces.front().height, 3000 + 0.4 * 8000, 1e-6);
  const auto roofWest = makeRoof(cutWest->pieces.front());
  ASSERT_TRUE(roofWest) << roofWest.error();
  EXPECT_NEAR(roofWest->ridgeHeight, wholeWest->ridgeHeight, 1e-4);  // the high (east) eave where it was
  EXPECT_NEAR(roofWest->eaveHeight, 3000 + 0.4 * 8000, 1e-4);        // lowest at the wall
}

TEST(RoofCut, RoundACornerOfTheUpperStorey) {
  // The storey over the south-west 8000 x 5000: the lower roof goes round its north-east corner.
  const auto cut = cutRoofOutline(lower("hip"), {box(-60, -60, 8000, 5000)});
  ASSERT_TRUE(cut) << cut.error();
  ASSERT_EQ(cut->pieces.size(), 1u);
  const RoofSpec& piece = cut->pieces.front();
  expectOutline(piece, {{8000, 0}, {12000, 0}, {12000, 8000}, {0, 8000}, {0, 5000}, {8000, 5000}});
  EXPECT_EQ(piece.wallSides, std::vector<int>({4, 5}));
  EXPECT_NEAR(cut->removed, 8000.0 * 5000.0, 1.0);
  const auto roof = makeRoof(piece);
  ASSERT_TRUE(roof) << roof.error();
  EXPECT_TRUE(BRepCheck_Analyzer(roof->solid).IsValid());
  EXPECT_EQ(solids(roof->solid), 1);
  // 13200 x 9200 less the storey's 8600 x 5600 (from the eaves' corner to its walls).
  EXPECT_NEAR(roof->planArea, 13200.0 * 9200.0 - 8600.0 * 5600.0, 2.0);
  const Box b = bounds(roof->solid);
  EXPECT_NEAR(b.x0, -600, 1e-4);
  EXPECT_NEAR(b.y0, -600, 1e-4);
  // Highest at the walls: the north strip is 3000 deep, the east strip 4000.
  EXPECT_NEAR(roof->ridgeHeight, 3000 + 0.4 * 4000 + kRise, 1e-4);
}

TEST(RoofCut, AStoreyAcrossTheRoofLeavesTwoRoofs) {
  const auto cut = cutRoofOutline(lower("hip"), {box(4000, -60, 8000, 8060)});
  ASSERT_TRUE(cut) << cut.error();
  ASSERT_EQ(cut->pieces.size(), 2u);
  EXPECT_NEAR(cut->removed, 4000.0 * 8000.0, 1.0);
  bool westSeen = false, eastSeen = false;
  for (const RoofSpec& piece : cut->pieces) {
    ASSERT_EQ(piece.outline.size(), 4u);
    const bool west = piece.outline[0].X() < 1.0;
    (west ? westSeen : eastSeen) = true;
    if (west) {
      expectOutline(piece, {{0, 0}, {4000, 0}, {4000, 8000}, {0, 8000}});
      EXPECT_EQ(piece.wallSides, std::vector<int>({1}));
    } else {
      expectOutline(piece, {{8000, 0}, {12000, 0}, {12000, 8000}, {8000, 8000}});
      EXPECT_EQ(piece.wallSides, std::vector<int>({3}));
    }
    const auto roof = makeRoof(piece);
    ASSERT_TRUE(roof) << roof.error();
    EXPECT_NEAR(roof->planArea, 4600.0 * 9200.0, 1.0);
  }
  EXPECT_TRUE(westSeen && eastSeen);
}

TEST(RoofCut, ANotchWhereTheStoreyStandsAtOneSide) {
  // The storey over the middle of the west side (4000 x 4000): roof on three sides of it.
  const auto cut = cutRoofOutline(lower("hip"), {box(-60, 2000, 4000, 6000)});
  ASSERT_TRUE(cut) << cut.error();
  ASSERT_EQ(cut->pieces.size(), 1u);
  const RoofSpec& piece = cut->pieces.front();
  expectOutline(piece, {{0, 0}, {12000, 0}, {12000, 8000}, {0, 8000}, {0, 6000}, {4000, 6000}, {4000, 2000}, {0, 2000}});
  // The west side is left in two stretches (3 and 7); the three sides of the notch are walls.
  EXPECT_EQ(piece.wallSides, std::vector<int>({4, 5, 6}));
  const auto roof = makeRoof(piece);
  ASSERT_TRUE(roof) << roof.error();
  EXPECT_TRUE(BRepCheck_Analyzer(roof->solid).IsValid());
  EXPECT_EQ(solids(roof->solid), 1);
  EXPECT_NEAR(roof->planArea, 13200.0 * 9200.0 - 4600.0 * 4000.0, 2.0);
}

TEST(RoofCut, SidesKeepWhatWasSetOnThem) {
  RoofSpec spec = lower("hip");
  spec.sideEave[1] = 900;  // east
  spec.sidePitch[2] = 6;   // north
  spec.sideEave[3] = 450;  // west: cut away
  const auto cut = cutRoofOutline(spec, {box(0, 0, 8000, 8000)});
  ASSERT_TRUE(cut) << cut.error();
  const RoofSpec& piece = cut->pieces.front();
  EXPECT_EQ(piece.sideEave, (std::map<int, double>{{1, 900.0}}));
  EXPECT_EQ(piece.sidePitch, (std::map<int, double>{{2, 6.0}}));
  EXPECT_EQ(piece.wallSides, std::vector<int>({3}));
  const auto roof = makeRoof(piece);
  ASSERT_TRUE(roof) << roof.error();
  EXPECT_NEAR(bounds(roof->solid).x1, 12900, 1e-4);

  // Drawn clockwise: turned the same way, numbered from what is left of its first side.
  RoofSpec clockwise = lower("hip");
  clockwise.outline = {gp_Pnt(0, 0, 0), gp_Pnt(0, 8000, 0), gp_Pnt(12000, 8000, 0), gp_Pnt(12000, 0, 0)};
  clockwise.sideEave[2] = 900;  // east
  const auto turned = cutRoofOutline(clockwise, {box(0, 0, 8000, 8000)});
  ASSERT_TRUE(turned) << turned.error();
  // Side 0 (west) is gone; side 1 (north) is left from x 8000.
  expectOutline(turned->pieces.front(), {{8000, 8000}, {12000, 8000}, {12000, 0}, {8000, 0}});
  EXPECT_EQ(turned->pieces.front().sideEave, (std::map<int, double>{{1, 900.0}}));
  EXPECT_EQ(turned->pieces.front().wallSides, std::vector<int>({3}));

  // A side already against a wall stays one.
  RoofSpec walled = lower("hip");
  walled.wallSides = {2};  // north
  const auto kept = cutRoofOutline(walled, {box(0, 0, 8000, 8000)});
  ASSERT_TRUE(kept) << kept.error();
  EXPECT_EQ(kept->pieces.front().wallSides, std::vector<int>({2, 3}));
}

TEST(RoofCut, WhatIsRefused) {
  const RoofSpec spec = lower("hip");
  // Nothing higher within the outline.
  EXPECT_FALSE(cutRoofOutline(spec, {}));
  EXPECT_FALSE(cutRoofOutline(spec, {box(12000, 0, 15000, 8000)}));  // beside it, on its line
  EXPECT_FALSE(cutRoofOutline(spec, {box(20000, 0, 25000, 8000)}));
  // Everything under the storey.
  const auto all = cutRoofOutline(spec, {box(-100, -100, 12100, 8100)});
  ASSERT_FALSE(all);
  EXPECT_NE(all.error().find("nothing would be left"), std::string::npos) << all.error();
  // Only a strip 100 wide would be left.
  const auto strip = cutRoofOutline(spec, {box(-100, -100, 11900, 8100)});
  ASSERT_FALSE(strip);
  EXPECT_NE(strip.error().find("too narrow"), std::string::npos) << strip.error();
  // A strip beside a real part is left out, the part is kept.
  const auto both = cutRoofOutline(spec, {box(100, -100, 8000, 8100)});
  ASSERT_TRUE(both) << both.error();
  EXPECT_EQ(both->pieces.size(), 1u);
  EXPECT_EQ(both->dropped, 1);
  // A part with none of the roof's sides (the storey's two wings leave a court inside... of walls only).
  const auto court = cutRoofOutline(spec, {box(-100, -100, 12100, 2000), box(-100, 6000, 12100, 8100), box(-100, 1000, 4000, 7000), box(8000, 1000, 12100, 7000)});
  ASSERT_FALSE(court);
  EXPECT_NE(court.error().find("no eaves"), std::string::npos) << court.error();
}

TEST(RoofCut, TheGablesARoofChoosesItself) {
  using sbr::geom::roofGableSides;
  EXPECT_EQ(roofGableSides(lower("gable")), std::vector<int>({1, 3}));
  RoofSpec across = lower("gable");
  across.ridge = "short";
  EXPECT_EQ(roofGableSides(across), std::vector<int>({0, 2}));
  RoofSpec chosen = lower("gable");
  chosen.gableSides = {0};
  EXPECT_EQ(roofGableSides(chosen), std::vector<int>({0}));
  EXPECT_TRUE(roofGableSides(lower("hip")).empty());
  // An L: the ends of its wings (docs/160).
  RoofSpec ell = lower("gable");
  ell.outline = {gp_Pnt(0, 0, 0), gp_Pnt(12000, 0, 0), gp_Pnt(12000, 4000, 0), gp_Pnt(4000, 4000, 0), gp_Pnt(4000, 10000, 0), gp_Pnt(0, 10000, 0)};
  EXPECT_EQ(roofGableSides(ell), std::vector<int>({1, 4}));
}

// --- roof all round an upper storey (a hole in the outline) ----------------------------------
TEST(RoofCut, ARoofAllRoundTheUpperStorey) {
  const Outline storey = box(4000, 3000, 8000, 5000);
  for (const std::string kind : {"hip", "gable", "shed"}) {
    RoofSpec spec = lower(kind);
    spec.holes = {storey};
    const auto roof = makeRoof(spec);
    ASSERT_TRUE(roof) << kind << ": " << roof.error();
    EXPECT_TRUE(BRepCheck_Analyzer(roof->solid).IsValid()) << kind;
    EXPECT_EQ(solids(roof->solid), 1) << kind;
    // The outline grown by its overhangs, less the hole (upright at the storey's walls).
    const double grown = kind == "hip" ? 13200.0 * 9200.0 : 12600.0 * 9200.0;  // gable and shed: verges 300 east and west
    EXPECT_NEAR(roof->planArea, grown - 4000.0 * 2000.0, 2.0) << kind;
    EXPECT_NEAR(sbr::geom::volume(roof->solid), (grown - 4000.0 * 2000.0) * kRise, 500.0) << kind;
    // The same roof without the hole, with the hole taken out: as high, as low.
    const auto whole = makeRoof(lower(kind));
    ASSERT_TRUE(whole) << kind;
    EXPECT_NEAR(roof->eaveHeight, whole->eaveHeight, 1e-4) << kind;
    if (kind == "shed") EXPECT_NEAR(roof->ridgeHeight, whole->ridgeHeight, 1e-4);  // its high eave
    else EXPECT_NEAR(roof->ridgeHeight, 3000 + 0.4 * 4000 + kRise, 1e-4) << kind;   // the ridge west and east of the storey
    // What walls under it lose reaches up through the same plan.
    const auto above = sbr::geom::roofSpaceAbove(spec, 5000.0);
    ASSERT_TRUE(above) << kind << ": " << above.error();
    EXPECT_NEAR(sbr::geom::volume(above.value()), (grown - 4000.0 * 2000.0) * 5000.0, 5000.0) << kind;
  }
  // Drawn the other way round, the hole too: the same roof.
  RoofSpec turned = lower("hip");
  std::reverse(turned.outline.begin(), turned.outline.end());
  turned.holes = {Outline(storey.rbegin(), storey.rend())};
  const auto same = makeRoof(turned);
  ASSERT_TRUE(same) << same.error();
  EXPECT_NEAR(same->planArea, 13200.0 * 9200.0 - 8e6, 2.0);

  // Sides with pitches and overhangs of their own, and two holes: the planes as without the holes.
  RoofSpec pitched = lower("hip");
  pitched.sidePitch[0] = 6;
  pitched.sideEave[1] = 900;
  const auto plain = makeRoof(pitched);
  ASSERT_TRUE(plain) << plain.error();
  pitched.holes = {storey, box(1000, 1000, 2500, 2000)};
  const auto steep = makeRoof(pitched);
  ASSERT_TRUE(steep) << steep.error();
  EXPECT_EQ(solids(steep->solid), 1);
  EXPECT_NEAR(steep->planArea, plain->planArea - 8e6 - 1.5e6, 5.0);
  EXPECT_LE(steep->ridgeHeight, plain->ridgeHeight + 1e-4);  // the storey stands where the roof was highest
  EXPECT_NEAR(steep->eaveHeight, plain->eaveHeight, 1e-4);

  // Refused: a hole outside the outline, a hole of two corners.
  RoofSpec outside = lower("hip");
  outside.holes = {box(11000, 3000, 13000, 5000)};
  EXPECT_FALSE(makeRoof(outside));
  RoofSpec thin = lower("hip");
  thin.holes = {{gp_Pnt(4000, 3000, 0), gp_Pnt(8000, 3000, 0)}};
  EXPECT_FALSE(makeRoof(thin));
}

TEST(RoofCut, HolesOfOtherShapesAndPlaces) {
  struct Case {
    const char* what;
    std::string kind;
    Outline outline;
    Outline hole;
    double grown;  // the outline grown by its overhangs (mm2)
    double holeArea;
  };
  const Outline rect = box(0, 0, 12000, 8000);
  const Outline ell = {gp_Pnt(0, 0, 0), gp_Pnt(12000, 0, 0), gp_Pnt(12000, 5000, 0), gp_Pnt(6000, 5000, 0), gp_Pnt(6000, 10000, 0), gp_Pnt(0, 10000, 0)};
  const double ellGrown = 13200.0 * 6200.0 + 7200.0 * 5000.0;  // eaves 600 all round
  const Case cases[] = {
      {"a square on its corner", "hip", rect, {gp_Pnt(6000, 2500, 0), gp_Pnt(7500, 4000, 0), gp_Pnt(6000, 5500, 0), gp_Pnt(4500, 4000, 0)}, 13200.0 * 9200.0, 4.5e6},
      {"a turned rectangle near a corner", "hip", rect, {gp_Pnt(2000, 1500, 0), gp_Pnt(4000, 2500, 0), gp_Pnt(3500, 3500, 0), gp_Pnt(1500, 2500, 0)}, 13200.0 * 9200.0, 2.5e6},
      {"an L-shaped storey", "hip", rect, {gp_Pnt(3000, 2000, 0), gp_Pnt(8000, 2000, 0), gp_Pnt(8000, 4000, 0), gp_Pnt(5000, 4000, 0), gp_Pnt(5000, 6000, 0), gp_Pnt(3000, 6000, 0)}, 13200.0 * 9200.0, 14e6},
      {"close to the eave", "hip", rect, box(5000, 200, 7000, 1500), 13200.0 * 9200.0, 2.6e6},
      {"a small one on the ridge", "gable", rect, box(5800, 3900, 6200, 4100), 12600.0 * 9200.0, 0.08e6},
      {"in the corner of an L", "hip", ell, box(1500, 1500, 4500, 3500), ellGrown, 6e6},
      {"in the wing of an L", "hip", ell, box(2000, 6000, 4000, 8500), ellGrown, 5e6},
      {"at the valley of an L", "hip", ell, box(4000, 3000, 7500, 4500), ellGrown, 5.25e6},
  };
  for (const Case& c : cases) {
    RoofSpec spec = lower(c.kind);
    spec.outline = c.outline;
    spec.holes = {c.hole};
    const auto roof = makeRoof(spec);
    ASSERT_TRUE(roof) << c.what << ": " << roof.error();
    EXPECT_TRUE(BRepCheck_Analyzer(roof->solid).IsValid()) << c.what;
    EXPECT_EQ(solids(roof->solid), 1) << c.what;
    EXPECT_NEAR(roof->planArea, c.grown - c.holeArea, 5.0) << c.what;
    EXPECT_NEAR(roof->slopeArea, roof->planArea * std::sqrt(1.16), 5.0) << c.what;
    // No higher than the same roof without the hole, and as low.
    RoofSpec plain = spec;
    plain.holes.clear();
    const auto whole = makeRoof(plain);
    ASSERT_TRUE(whole) << c.what << ": " << whole.error();
    EXPECT_LE(roof->ridgeHeight, whole->ridgeHeight + 1e-4) << c.what;
    EXPECT_NEAR(roof->eaveHeight, whole->eaveHeight, 1e-4) << c.what;
    EXPECT_NEAR(sbr::geom::volume(roof->solid), sbr::geom::volume(whole->solid) * (c.grown - c.holeArea) / c.grown, 1e-6 * sbr::geom::volume(whole->solid)) << c.what;
  }
}

TEST(RoofCut, AStoreyFreeInsideTheOutlineBecomesAHole) {
  const auto cut = cutRoofOutline(lower("hip"), {box(4000, 3000, 8000, 5000)});
  ASSERT_TRUE(cut) << cut.error();
  ASSERT_EQ(cut->pieces.size(), 1u);
  EXPECT_NEAR(cut->removed, 4000.0 * 2000.0, 1.0);
  const RoofSpec& piece = cut->pieces.front();
  expectOutline(piece, {{0, 0}, {12000, 0}, {12000, 8000}, {0, 8000}});  // the outline as drawn
  EXPECT_TRUE(piece.wallSides.empty());
  ASSERT_EQ(piece.holes.size(), 1u);
  EXPECT_EQ(piece.holes.front().size(), 4u);
  const auto roof = makeRoof(piece);
  ASSERT_TRUE(roof) << roof.error();
  EXPECT_NEAR(roof->planArea, 13200.0 * 9200.0 - 8e6, 2.0);
  // Cut again by the same storey: nothing more to cut. By another: the first hole stays.
  EXPECT_FALSE(cutRoofOutline(piece, {box(4000, 3000, 8000, 5000)}));
  const auto more = cutRoofOutline(piece, {box(9000, -100, 12100, 8100)});
  ASSERT_TRUE(more) << more.error();
  ASSERT_EQ(more->pieces.size(), 1u);
  EXPECT_EQ(more->pieces.front().holes.size(), 1u);
  EXPECT_EQ(more->pieces.front().wallSides, std::vector<int>({1}));
  EXPECT_NEAR(more->removed, 3000.0 * 8000.0, 1.0);
  const auto both = makeRoof(more->pieces.front());
  ASSERT_TRUE(both) << both.error();
  EXPECT_NEAR(both->planArea, 9600.0 * 9200.0 - 8e6, 2.0);
}

// --- through the model ---------------------------------------------------------------------
namespace {
struct RoofsCut : testing::Test {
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
  int roofs() {
    int n = 0;
    for (const auto& o : modeler.document().objects()) {
      const auto kind = o.attributes.find("kind");
      n += kind != o.attributes.end() && kind->second == "roof";
    }
    return n;
  }
  // The house of example F in round numbers: the ground floor 10920 x 7280, the upper storey over
  // the west 7280, its walls standing from 2900.
  void house() {
    ok("create_wall", {{"points", {{0, 0}, {10920, 0}, {10920, 7280}, {0, 7280}, {0, 0}}}, {"thickness", 120}, {"height", 2900}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 7280}, {0, 7280}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 2900}});
    ok("create_wall", {{"points", {{3640, 0}, {3640, 7280}}}, {"thickness", 120}, {"height", 2700}, {"base", 2900}});  // a partition upstairs
  }
};
}  // namespace

TEST_F(RoofsCut, TheLowerRoofIsCutByTheUpperStoreysWalls) {
  house();
  const json whole = {{0, 0}, {10920, 0}, {10920, 7280}, {0, 7280}};
  const json made = ok("create_roof", {{"outline", whole}, {"kind", "hip"}, {"height", 2900}});
  const std::string id = made["id"];
  EXPECT_NEAR(made["plan_area"].get<double>(), 12.12 * 8.48, 1e-6);
  const auto steps = modeler.history().undoCount();

  const json cut = ok("cut_roof_by_upper_storey", {{"id", id}});
  ASSERT_EQ(cut["roofs"].size(), 1u) << cut.dump();
  const json& roof = cut["roofs"][0];
  EXPECT_EQ(roof["id"], id);
  EXPECT_EQ(roof["wall_sides"], json({3}));
  EXPECT_EQ(roof["outline"], json({{7280.0, 0.0}, {10920.0, 0.0}, {10920.0, 7280.0}, {7280.0, 7280.0}})) << roof.dump();
  // Eaves 600 east, north and south; none at the upper storey's wall line.
  EXPECT_NEAR(roof["plan_area"].get<double>(), 4.24 * 8.48, 1e-6);
  // The planes meet the wall at 2900 + 0.4 x 3640 (the east plane all along it, the ridge at its middle).
  EXPECT_NEAR(roof["ridge_height"].get<double>(), 2900 + 0.4 * 3640 + kRise, 1e-4);
  const auto b = sbr::geom::exactBounds(modeler.document().worldShape(*modeler.document().find(id)));
  EXPECT_NEAR(b.CornerMin().X(), 7280, 1e-4);
  EXPECT_NEAR(b.CornerMax().X(), 11520, 1e-4);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(roofs(), 1);
  // Again: nothing is left to cut.
  EXPECT_NE(refusal("cut_roof_by_upper_storey", {{"id", id}}).find("nothing to cut"), std::string::npos);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  // One step back: the roof as drawn.
  ASSERT_TRUE(modeler.undo());
  const json back = ok("roof_info", {{"id", id}});
  EXPECT_TRUE(back["wall_sides"].empty());
  EXPECT_NEAR(back["plan_area"].get<double>(), 12.12 * 8.48, 1e-6);
  ASSERT_TRUE(modeler.redo());
  EXPECT_EQ(ok("roof_info", {{"id", id}})["wall_sides"], json({3}));

  // The roof over the upper storey has nothing standing higher.
  const json top = ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 7280}, {0, 7280}}}, {"kind", "gable"}, {"height", 5600}});
  EXPECT_FALSE(refusal("cut_roof_by_upper_storey", {{"id", top["id"]}}).empty());
  // Not a roof.
  EXPECT_FALSE(refusal("cut_roof_by_upper_storey", {{"id", "nothing"}}).empty());
}

// Example F (docs/369) draws its lower roof by hand: the outline from the upper storey's wall
// line, the side there found as a side against a wall. Drawn over the whole ground floor and
// cut, the roof is the same roof.
TEST_F(RoofsCut, TheCutRoofIsTheRoofDrawnByHandAtTheWall) {
  house();
  for (const std::string kind : {"shed", "hip", "gable"}) {
    json args = {{"kind", kind}, {"height", 2900}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", {1, 0}}};
    json byHand = args;
    byHand["outline"] = {{7280, 0}, {10920, 0}, {10920, 7280}, {7280, 7280}};
    byHand["wall_sides"] = "auto";
    if (kind == "gable") byHand["gable_sides"] = {1};  // the ridge east-west, as over the whole floor
    const json hand = ok("create_roof", byHand);
    EXPECT_EQ(hand["wall_sides"], json({3})) << kind;
    json whole = args;
    whole["outline"] = {{0, 0}, {10920, 0}, {10920, 7280}, {0, 7280}};
    const json drawn = ok("create_roof", whole);
    const json cut = ok("cut_roof_by_upper_storey", {{"id", drawn["id"]}});
    ASSERT_EQ(cut["roofs"].size(), 1u) << kind;
    const json& roof = cut["roofs"][0];
    EXPECT_EQ(roof["outline"], hand["outline"]) << kind;
    EXPECT_EQ(roof["wall_sides"], hand["wall_sides"]) << kind;
    EXPECT_NEAR(roof["plan_area"].get<double>(), hand["plan_area"].get<double>(), 1e-6) << kind;
    EXPECT_NEAR(roof["slope_area"].get<double>(), hand["slope_area"].get<double>(), 1e-6) << kind;
    EXPECT_NEAR(roof["ridge_height"].get<double>(), hand["ridge_height"].get<double>(), 1e-4) << kind;
    EXPECT_NEAR(roof["eave_height"].get<double>(), hand["eave_height"].get<double>(), 1e-4) << kind;
    const auto& doc = modeler.document();
    const TopoDS_Shape a = doc.worldShape(*doc.find(hand["id"].get<std::string>()));
    const TopoDS_Shape b = doc.worldShape(*doc.find(drawn["id"].get<std::string>()));
    EXPECT_NEAR(sbr::geom::volume(a), sbr::geom::volume(b), 1e-6 * sbr::geom::volume(a)) << kind;
    const auto ba = sbr::geom::exactBounds(a), bb = sbr::geom::exactBounds(b);
    EXPECT_LT(ba.CornerMin().Distance(bb.CornerMin()), 1e-4) << kind;
    EXPECT_LT(ba.CornerMax().Distance(bb.CornerMax()), 1e-4) << kind;
    ok("delete", {{"ids", {hand["id"], drawn["id"]}}});
  }
}

TEST_F(RoofsCut, AMovedRoofAndARoofLeftInTwo) {
  // The upper storey across the middle of the ground floor (3640 .. 7280).
  ok("create_wall", {{"points", {{3640, 0}, {7280, 0}, {7280, 7280}, {3640, 7280}, {3640, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 2900}});
  // The roof drawn elsewhere and moved into place: its sizes are kept in its own coordinates.
  const json made = ok("create_roof", {{"outline", {{0, 20000}, {10920, 20000}, {10920, 27280}, {0, 27280}}}, {"kind", "hip"}, {"height", 2900}});
  const std::string id = made["id"];
  ok("move", {{"ids", {id}}, {"vector", {0, -20000, 0}}});
  ok("set_attribute", {{"ids", {id}}, {"key", "type_name"}, {"value", "下屋の屋根"}});
  const auto steps = modeler.history().undoCount();
  const json cut = ok("cut_roof_by_upper_storey", {{"id", id}});
  ASSERT_EQ(cut["roofs"].size(), 2u) << cut.dump();
  EXPECT_EQ(cut["roofs"][0]["id"], id);
  EXPECT_EQ(roofs(), 2);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  double west = 0, east = 0;
  for (const json& roof : cut["roofs"]) {
    EXPECT_NEAR(roof["plan_area"].get<double>(), 4.24 * 8.48, 1e-6);
    ASSERT_EQ(roof["wall_sides"].size(), 1u);
    const auto* o = modeler.document().find(roof["id"].get<std::string>());
    ASSERT_NE(o, nullptr);
    EXPECT_EQ(o->attributes.at("type_name"), "下屋の屋根");  // the further part is like the first
    const auto b = sbr::geom::exactBounds(modeler.document().worldShape(*o));
    EXPECT_NEAR(b.CornerMin().Y(), -600, 1e-4);  // where the roof was moved to
    if (b.CornerMin().X() < 0) {
      west += 1;
      EXPECT_NEAR(b.CornerMax().X(), 3640, 1e-4);
    } else {
      east += 1;
      EXPECT_NEAR(b.CornerMin().X(), 7280, 1e-4);
    }
  }
  EXPECT_EQ(west, 1);
  EXPECT_EQ(east, 1);
  EXPECT_NE(modeler.document().find(cut["roofs"][0]["id"].get<std::string>())->name, modeler.document().find(cut["roofs"][1]["id"].get<std::string>())->name);
  // One step back: one roof again.
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(roofs(), 1);
  EXPECT_NEAR(ok("roof_info", {{"id", id}})["plan_area"].get<double>(), 12.12 * 8.48, 1e-6);
}

TEST_F(RoofsCut, TheRoofAllRoundAnUpperStoreyKeepsItsHole) {
  // The upper storey in the middle of the ground floor: roof on all four sides of it.
  ok("create_wall", {{"points", {{3640, 1820}, {7280, 1820}, {7280, 5460}, {3640, 5460}, {3640, 1820}}}, {"thickness", 120}, {"height", 2700}, {"base", 2900}});
  const json made = ok("create_roof", {{"outline", {{0, 0}, {10920, 0}, {10920, 7280}, {0, 7280}}}, {"kind", "hip"}, {"height", 2900}});
  const std::string id = made["id"];
  EXPECT_FALSE(made.contains("holes"));
  const auto steps = modeler.history().undoCount();
  const json cut = ok("cut_roof_by_upper_storey", {{"id", id}});
  ASSERT_EQ(cut["roofs"].size(), 1u) << cut.dump();
  const json& roof = cut["roofs"][0];
  ASSERT_EQ(roof["holes"].size(), 1u) << roof.dump();
  EXPECT_EQ(roof["holes"][0].size(), 4u);
  EXPECT_TRUE(roof["wall_sides"].empty());
  const double area = 12.12 * 8.48 - 3.64 * 3.64;
  EXPECT_NEAR(roof["plan_area"].get<double>(), area, 1e-6);
  EXPECT_NE(modeler.document().find(id)->attributes.at("roof_spec").find("\"holes\""), std::string::npos);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  // Another size: the hole stays. Moved: it goes with the roof.
  json changed = ok("change_roof", {{"id", id}, {"eave", 900}});
  EXPECT_EQ(changed["holes"].size(), 1u);
  EXPECT_NEAR(changed["plan_area"].get<double>(), 12.72 * 9.08 - 3.64 * 3.64, 1e-6);
  ok("move", {{"ids", {id}}, {"vector", {1000, 0, 0}}});
  const json moved = ok("roof_info", {{"id", id}});
  double left = 1e300;
  for (const json& p : moved["holes"][0]) left = std::min(left, p[0].get<double>());
  EXPECT_NEAR(left, 4640, 1e-6);
  ok("move", {{"ids", {id}}, {"vector", {-1000, 0, 0}}});
  // Given by hand, and taken away.
  changed = ok("change_roof", {{"id", id}, {"holes", json::array()}});
  EXPECT_FALSE(changed.contains("holes"));
  EXPECT_NEAR(changed["plan_area"].get<double>(), 12.72 * 9.08, 1e-6);
  changed = ok("change_roof", {{"id", id}, {"holes", {{{3640, 1820}, {7280, 1820}, {7280, 5460}, {3640, 5460}}}}});
  EXPECT_NEAR(changed["plan_area"].get<double>(), 12.72 * 9.08 - 3.64 * 3.64, 1e-6);
  EXPECT_FALSE(refusal("change_roof", {{"id", id}, {"holes", {{{3640, 1820}, {20000, 1820}, {20000, 5460}}}}}).empty());
  EXPECT_FALSE(refusal("change_roof", {{"id", id}, {"holes", 3}}).empty());
}

TEST_F(RoofsCut, WallsStandingUpToTheRoofAreNotTheUpperStorey) {
  // A lower roof alone, its own walls standing up to it (their tops reach its ridge): they
  // enclose nothing "higher".
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2900}});
  const json made = ok("create_roof", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"kind", "gable"}, {"height", 2900}, {"pitch", 10}});
  const std::string id = made["id"];
  ok("fit_walls_to_roof", {{"roof", id}});
  EXPECT_NE(refusal("cut_roof_by_upper_storey", {{"id", id}}).find("nothing to cut it by"), std::string::npos);
}
