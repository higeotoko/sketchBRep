// Stairs along a walking line (docs/90 G-09, docs/103). Sizes are checked against hand
// calculations: treads share the plan of the line's width out among them; a block stair's
// tread stands on (riser + thickness) of solid, the first one on the floor.
#include <cmath>
#include <filesystem>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <BRepAlgoAPI_Common.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <TopExp_Explorer.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/geom/Measure.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Stair.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::geom::makeStair;
using sbr::geom::StairSpec;

namespace {
StairSpec along(std::vector<gp_Pnt> path) {
  StairSpec s;
  s.path = std::move(path);
  return s;  // width 800, rise 2800, risers automatic (limit 200), turns 3, block, 30
}

double area(const std::vector<gp_Pnt>& p) {
  double twice = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const gp_Pnt &a = p[i], &b = p[(i + 1) % p.size()];
    twice += a.X() * b.Y() - b.X() * a.Y();
  }
  return std::abs(twice) / 2;
}

int solids(const TopoDS_Shape& s) {
  int n = 0;
  for (TopExp_Explorer e(s, TopAbs_SOLID); e.More(); e.Next()) ++n;
  return n;
}

std::string state(const sbr::geom::StairShape& s, const std::string& item) {
  for (const auto& c : s.checks)
    if (c.item == item) return c.state;
  return "";
}
}  // namespace

TEST(Stair, AStraightStairSharesItsLineOutInEvenTreads) {
  const auto made = makeStair(along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)}));
  ASSERT_TRUE(made) << made.error();
  EXPECT_EQ(made->risers, 14);  // 2800 / 200
  EXPECT_NEAR(made->riser, 200, 1e-9);
  ASSERT_EQ(made->treads.size(), 13u);  // the upper floor is the last riser's tread
  EXPECT_NEAR(made->goingMin, 210, 1e-9);
  EXPECT_NEAR(made->goingMax, 210, 1e-9);
  EXPECT_EQ(solids(made->solid), 1);
  EXPECT_TRUE(BRepCheck_Analyzer(made->solid).IsValid());
  // The first tread stands on the floor (200), the others on riser + thickness (230).
  EXPECT_NEAR(sbr::geom::volume(made->solid), 210.0 * 800 * (200 + 12 * 230), 1.0);
  const auto b = sbr::geom::exactBounds(made->solid);
  EXPECT_NEAR(b.CornerMin().X(), 0, 1e-6);
  EXPECT_NEAR(b.CornerMax().X(), 2730, 1e-6);
  EXPECT_NEAR(b.CornerMin().Y(), -400, 1e-6);
  EXPECT_NEAR(b.CornerMax().Y(), 400, 1e-6);
  EXPECT_NEAR(b.CornerMin().Z(), 0, 1e-6);
  EXPECT_NEAR(b.CornerMax().Z(), 2600, 1e-6);  // the top tread, one riser under the upper floor
  EXPECT_NEAR(made->treads[4].outline.front().Z(), 1000, 1e-9);
  EXPECT_EQ(state(*made, "riser"), "ok");
  EXPECT_EQ(state(*made, "going"), "ok");
  EXPECT_EQ(state(*made, "width"), "ok");
  EXPECT_EQ(state(*made, "landing"), "ok");
  EXPECT_EQ(state(*made, "handrail"), "not_evaluated");  // not made here: never a pass
  EXPECT_EQ(state(*made, "winder_going"), "");            // no winders

  // A number of risers given: the riser follows the rise.
  StairSpec fixed = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  fixed.risers = 12;
  const auto steep = makeStair(fixed);
  ASSERT_TRUE(steep);
  EXPECT_NEAR(steep->riser, 2800.0 / 12, 1e-9);
  EXPECT_EQ(state(*steep, "riser"), "ng");  // 233.3 > 230
  // Boards only: 13 boards of 30.
  fixed.risers = 0;
  fixed.style = "boards";
  const auto boards = makeStair(fixed);
  ASSERT_TRUE(boards);
  EXPECT_EQ(solids(boards->solid), 13);
  EXPECT_NEAR(sbr::geom::volume(boards->solid), 2730.0 * 800 * 30, 1.0);
}

// Lane blankwalk1: 折り返しの回り段 on a 910 module, 796 wide: 114 is left between its two turns. No tread of it: the winders reach over it.
TEST(Stair, WindersOfAUTurnReachOverTheWallBetweenTheFlights) {
  StairSpec spec = along({gp_Pnt(0, 0, 0), gp_Pnt(0, 2275, 0), gp_Pnt(-910, 2275, 0), gp_Pnt(-910, 0, 0)});
  spec.width = 796, spec.rise = 2900;
  for (const auto& turns : {std::vector<int>{3, 3}, std::vector<int>{2, 3}, std::vector<int>{3, 1}, std::vector<int>{1, 3}}) {
    spec.turns = turns;
    const auto made = makeStair(spec);
    ASSERT_TRUE(made) << made.error();
    EXPECT_EQ(made->flights, 2);
    EXPECT_GE(made->goingMin, 150.0) << turns[0] << turns[1];
    EXPECT_TRUE(BRepCheck_Analyzer(made->solid).IsValid());
    EXPECT_EQ(solids(made->solid), 1);
    // Every part of the plan is covered once: the two flights, and across them.
    double covered = 0;
    for (const auto& t : made->treads) covered += area(t.outline);
    EXPECT_NEAR(covered, 796.0 * (2 * (2275 - 398)) + (910 + 796.0) * 796, 1.0);
  }
  // 150 and over is a tread, as before.
  spec.turns = {3, 3}, spec.width = 750;
  EXPECT_EQ(makeStair(spec)->flights, 3);
}

TEST(Stair, ATurnIsCutIntoTriangularWindersFromItsInnerCorner) {
  // East 2000, then north 1500: flights of 1600 and 1100 either side of an 800 square.
  StairSpec spec = along({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1500, 0)});
  const auto made = makeStair(spec);
  ASSERT_TRUE(made) << made.error();
  EXPECT_EQ(made->risers, 14);
  EXPECT_EQ(made->winders, 3);
  EXPECT_EQ(made->flights, 2);
  // 10 straight treads: 6 on 1600 and 4 on 1100 (the evenest the line allows).
  EXPECT_NEAR(made->goingMin, 1600.0 / 6, 1e-9);
  EXPECT_NEAR(made->goingMax, 1100.0 / 4, 1e-9);
  // The three winders (30 degrees each): triangle, kite, triangle, about the inner corner.
  ASSERT_EQ(made->treads.size(), 13u);
  const auto &w1 = made->treads[6], &w2 = made->treads[7], &w3 = made->treads[8];
  EXPECT_EQ(w1.kind, "winder");
  EXPECT_EQ(w3.kind, "winder");
  EXPECT_EQ(made->treads[5].kind, "tread");
  EXPECT_EQ(made->treads[9].kind, "tread");
  EXPECT_EQ(w1.outline.size(), 3u);
  EXPECT_EQ(w2.outline.size(), 4u);
  EXPECT_EQ(w3.outline.size(), 3u);
  const double triangle = 800.0 * 800 * std::tan(std::acos(-1.0) / 6) / 2;
  EXPECT_NEAR(area(w1.outline), triangle, 1e-6);
  EXPECT_NEAR(area(w2.outline), 800.0 * 800 - 2 * triangle, 1e-6);
  EXPECT_NEAR(area(w3.outline), triangle, 1e-6);
  for (const auto* w : {&w1, &w2, &w3}) {  // all start at the inner corner (1600, 400)
    EXPECT_NEAR(w->outline.front().X(), 1600, 1e-9);
    EXPECT_NEAR(w->outline.front().Y(), 400, 1e-9);
  }
  EXPECT_NEAR(w2.outline[2].X(), 2400, 1e-9);  // the kite holds the outer corner
  EXPECT_NEAR(w2.outline[2].Y(), -400, 1e-9);
  EXPECT_NEAR(w2.outline.front().Z() - w1.outline.front().Z(), 200, 1e-9);  // each a riser higher
  // 300 from the narrow end: the chord of 30 degrees.
  EXPECT_NEAR(made->winderGoing, 600 * std::sin(std::acos(-1.0) / 12), 1e-9);
  EXPECT_EQ(state(*made, "winder_going"), "ok");  // 155.3 >= 150
  EXPECT_EQ(solids(made->solid), 1);
  EXPECT_TRUE(BRepCheck_Analyzer(made->solid).IsValid());
  // As boards: the whole plan of the line's width, 30 thick.
  spec.style = "boards";
  const auto boards = makeStair(spec);
  ASSERT_TRUE(boards);
  EXPECT_NEAR(sbr::geom::volume(boards->solid), (1600.0 * 800 + 800.0 * 800 + 1100.0 * 800) * 30, 1.0);

  // Two winders (45 degrees): two triangles; four (22.5 degrees): too narrow at 300.
  spec.turns = {2};
  const auto two = makeStair(spec);
  ASSERT_TRUE(two);
  EXPECT_EQ(two->winders, 2);
  EXPECT_EQ(two->treads[7].outline.size(), 3u);
  EXPECT_NEAR(area(two->treads[7].outline), 320000, 1e-6);
  spec.turns = {4};
  const auto four = makeStair(spec);
  ASSERT_TRUE(four);
  EXPECT_NEAR(four->winderGoing, 600 * std::sin(std::acos(-1.0) / 16), 1e-9);
  EXPECT_EQ(state(*four, "winder_going"), "ng");  // 117 < 150
  // A landing instead: one flat tread over the square.
  spec.turns = {1};
  const auto landing = makeStair(spec);
  ASSERT_TRUE(landing);
  EXPECT_EQ(landing->landings, 1);
  EXPECT_EQ(landing->winders, 0);
  EXPECT_EQ(state(*landing, "winder_going"), "");
  // A left turn and a right turn are mirror images.
  spec.turns = {3};
  spec.path = {gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, -1500, 0)};
  const auto right = makeStair(spec);
  ASSERT_TRUE(right);
  EXPECT_NEAR(right->treads[6].outline.front().Y(), -400, 1e-9);
  EXPECT_NEAR(sbr::geom::volume(right->solid), sbr::geom::volume(boards->solid), 1.0);
}

TEST(Stair, AUTurnIsTwoTurnsAboutOnePointOrAHalfLanding) {
  // Up 1500, across by the width, back 1500: the two corner squares touch.
  StairSpec spec = along({gp_Pnt(0, 0, 0), gp_Pnt(1500, 0, 0), gp_Pnt(1500, 800, 0), gp_Pnt(0, 800, 0)});
  const auto winders = makeStair(spec);
  ASSERT_TRUE(winders) << winders.error();
  EXPECT_EQ(winders->winders, 6);  // six triangles about (1100, 400)
  EXPECT_EQ(winders->flights, 2);
  EXPECT_EQ(winders->risers, 14);
  ASSERT_EQ(winders->treads.size(), 13u);  // 4 + 6 + 3
  EXPECT_NEAR(winders->goingMin, 1100.0 / 4, 1e-9);
  EXPECT_NEAR(winders->goingMax, 1100.0 / 3, 1e-9);
  for (int i = 4; i < 10; ++i) {
    EXPECT_EQ(winders->treads[i].kind, "winder");
    EXPECT_NEAR(winders->treads[i].outline.front().X(), 1100, 1e-9);
    EXPECT_NEAR(winders->treads[i].outline.front().Y(), 400, 1e-9);
  }
  EXPECT_EQ(solids(winders->solid), 1);
  EXPECT_TRUE(BRepCheck_Analyzer(winders->solid).IsValid());
  const auto b = sbr::geom::exactBounds(winders->solid);
  EXPECT_NEAR(b.CornerMax().X(), 1900, 1e-6);
  EXPECT_NEAR(b.CornerMax().Y(), 1200, 1e-6);
  EXPECT_NEAR(b.CornerMin().Y(), -400, 1e-6);

  // Landings at both turns with nothing between: one half landing, 800 x 1600.
  spec.turns = {1};
  const auto half = makeStair(spec);
  ASSERT_TRUE(half) << half.error();
  EXPECT_EQ(half->landings, 1);
  ASSERT_EQ(half->treads.size(), 13u);  // 6 + 1 + 6
  EXPECT_EQ(half->treads[6].kind, "landing");
  EXPECT_NEAR(area(half->treads[6].outline), 800.0 * 1600, 1e-6);
  EXPECT_NEAR(half->goingMin, 1100.0 / 6, 1e-9);
  EXPECT_EQ(solids(half->solid), 1);
  // A landing, then winders; and a longer middle part with treads of its own.
  spec.turns = {1, 3};
  const auto mixed = makeStair(spec);
  ASSERT_TRUE(mixed);
  EXPECT_EQ(mixed->landings, 1);
  EXPECT_EQ(mixed->winders, 3);
  spec.turns = {3};
  spec.path = {gp_Pnt(0, 0, 0), gp_Pnt(1500, 0, 0), gp_Pnt(1500, 1800, 0), gp_Pnt(0, 1800, 0)};
  const auto wide = makeStair(spec);
  ASSERT_TRUE(wide);
  EXPECT_EQ(wide->flights, 3);
  EXPECT_EQ(solids(wide->solid), 1);
}

// Lane stairfix2 (例題H): a wall of 130 stands between the two flights: one half landing over both squares and what is between them,
// not a tread of 135 there. A part long enough for a tread (150) is one, as before.
TEST(Stair, AHalfLandingRunsOnPastTheWallBetweenTheFlights) {
  StairSpec spec = along({gp_Pnt(1755, 915, 0), gp_Pnt(0, 915, 0), gp_Pnt(0, 0, 0), gp_Pnt(1755, 0, 0)});
  spec.rise = 2940;
  spec.width = 780;
  spec.risers = 14;
  spec.turns = {1};
  spec.handrail = "both";
  const auto made = makeStair(spec);
  ASSERT_TRUE(made) << made.error();
  EXPECT_EQ(made->landings, 1);
  EXPECT_EQ(made->flights, 2);
  ASSERT_EQ(made->treads.size(), 13u);
  EXPECT_EQ(state(*made, "going"), "ok");
  int found = 0;
  for (const auto& t : made->treads) {
    if (t.kind != "landing") continue;
    ++found;
    double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
    for (const gp_Pnt& p : t.outline) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
    EXPECT_NEAR(x0, -390, 1e-6);
    EXPECT_NEAR(x1, 390, 1e-6);
    EXPECT_NEAR(y0, -390, 1e-6);
    EXPECT_NEAR(y1, 1305, 1e-6);
  }
  EXPECT_EQ(found, 1);
  // The rails go round the wall's end (it is from x 390 on, y 390 to 525), not through it and not in a point.
  EXPECT_TRUE(BRepCheck_Analyzer(made->solid).IsValid());
  const TopoDS_Shape wall = BRepPrimAPI_MakeBox(gp_Pnt(391, 392, 0), gp_Pnt(1755, 523, 4500)).Shape();
  BRepAlgoAPI_Common in(made->solid, wall);
  ASSERT_TRUE(in.IsDone());
  EXPECT_LT(sbr::geom::volume(in.Shape()), 1.0);
  spec.path[0].SetY(930);
  spec.path[1].SetY(930);
  const auto wide = makeStair(spec);
  ASSERT_TRUE(wide) << wide.error();
  EXPECT_EQ(wide->landings, 2);
  EXPECT_EQ(wide->flights, 3);
}

TEST(Stair, WhatCannotBeBuiltIsRefusedWithTheReason) {
  auto error = [](const StairSpec& s) {
    const auto made = makeStair(s);
    return made ? std::string() : made.error();
  };
  EXPECT_NE(error(along({gp_Pnt(0, 0, 0)})).find("needs a line"), std::string::npos);
  EXPECT_NE(error(along({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(3000, 1500, 0)})).find("right angles"), std::string::npos);
  // The part between two turns shorter than the width.
  EXPECT_NE(error(along({gp_Pnt(0, 0, 0), gp_Pnt(1500, 0, 0), gp_Pnt(1500, 500, 0), gp_Pnt(0, 500, 0)})).find("shorter"), std::string::npos);
  StairSpec few = along({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1500, 0)});
  few.risers = 5;  // 3 winders + 2 flights need 6
  EXPECT_NE(error(few).find("at least 6 risers"), std::string::npos);
  StairSpec thick = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  thick.thickness = 250;
  EXPECT_NE(error(thick).find("thickness"), std::string::npos);
  // A point on a straight part is not a turn.
  const auto straight = makeStair(along({gp_Pnt(0, 0, 0), gp_Pnt(1000, 0, 0), gp_Pnt(2730, 0, 0)}));
  ASSERT_TRUE(straight);
  EXPECT_EQ(straight->flights, 1);
  // Taller than 4000 without looking at its landings: not judged.
  StairSpec tall = along({gp_Pnt(0, 0, 0), gp_Pnt(6000, 0, 0)});
  tall.rise = 4500;
  const auto high = makeStair(tall);
  ASSERT_TRUE(high);
  EXPECT_EQ(state(*high, "landing"), "not_evaluated");
}

TEST(Stair, TheFloorIsOpenedWhereTheHeadroomIsShort) {
  const StairSpec spec = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  // Underside at 2600: treads higher than 600 (the 4th to the 13th) have less than 2000.
  const auto hole = sbr::geom::stairOpening(spec, 2600, 2800, 2000);
  ASSERT_TRUE(hole) << hole.error();
  const auto b = sbr::geom::exactBounds(hole.value());
  EXPECT_NEAR(b.CornerMin().X(), 630, 1e-6);
  EXPECT_NEAR(b.CornerMax().X(), 2730, 1e-6);
  EXPECT_NEAR(sbr::geom::volume(hole.value()), 2100.0 * 800 * 220, 1.0);
  EXPECT_FALSE(sbr::geom::stairOpening(spec, 5000, 5200, 2000));  // far above: nothing needs it
}

namespace {
struct Stairs : testing::Test {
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
  bool refused(const std::string& command, json args) { return !call(command, args).value("ok", true); }
  double volume(const std::string& id) { return sbr::geom::volume(modeler.document().find(id)->shape); }
  double top(const std::string& id) {
    return sbr::geom::exactBounds(modeler.document().worldShape(*modeler.document().find(id))).CornerMax().Z();
  }
  std::string slab;
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 2800}}));
    slab = ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}}}, {"top", 2800}, {"thickness", 200}})["id"];
  }
  void raiseSecondFloor(double to) {
    auto levels = modeler.document().settings().levels;
    for (auto& l : levels)
      if (l.name == "2FL") l.elevation = to;
    ASSERT_TRUE(modeler.setLevels(levels));
  }
};
const double kFloor = 6000.0 * 4000;
const double kTread = 210.0 * 800;
}  // namespace

TEST_F(Stairs, AStairOpensTheFloorOverItAndBothStayWhatTheyAre) {
  const auto steps = modeler.history().undoCount();
  const json made = ok("create_stair", {{"path", {{1000, 1000}, {3730, 1000}}}, {"rise", 2800}, {"open_floor", true}});
  const std::string id = made["id"];
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);  // the stair and its opening: one step
  EXPECT_EQ(made["risers"], 14);
  EXPECT_TRUE(made["risers_automatic"].get<bool>());
  EXPECT_NEAR(made["riser"].get<double>(), 200, 1e-9);
  EXPECT_NEAR(made["going_min"].get<double>(), 210, 1e-9);
  EXPECT_FALSE(made["checks_all_ok"].get<bool>());  // the handrail is not looked at: never all ok
  EXPECT_FALSE(made["base_level"].get<std::string>().empty());
  EXPECT_FALSE(made["top_level"].get<std::string>().empty());
  ASSERT_EQ(made["opened_slabs"].size(), 1u);
  EXPECT_EQ(made["opened_slabs"][0], slab);
  EXPECT_EQ(modeler.document().find(id)->attributes.at("kind"), "stair");
  // Open over the 4th to the 13th tread (less than 2000 under the slab's underside at 2600).
  EXPECT_NEAR(volume(slab), (kFloor - 10 * kTread) * 200, 10.0);

  // Still a slab: thicker (top kept), and the opening is made again for the lower underside.
  const json info = ok("member_info", {{"id", slab}});
  ASSERT_TRUE(info.contains("fields")) << info.dump();
  ok("change_member", {{"id", slab}, {"thickness", 250}});
  EXPECT_NEAR(top(slab), 2800, 1e-6);
  EXPECT_NEAR(volume(slab), (kFloor - 11 * kTread) * 250, 10.0);  // underside 2550: from the 3rd tread
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(volume(slab), (kFloor - 10 * kTread) * 200, 10.0);

  // The stair wider, turned into an L with winders, moved: the opening follows each time.
  auto before = modeler.history().undoCount();
  ok("change_stair", {{"id", id}, {"width", 900}});
  EXPECT_EQ(modeler.history().undoCount(), before + 1);
  EXPECT_NEAR(volume(slab), (kFloor - 10 * 210.0 * 900) * 200, 10.0);
  ASSERT_TRUE(modeler.undo());
  ok("move", {{"ids", {id}}, {"vector", {500, 700, 0}}});
  EXPECT_NEAR(volume(slab), (kFloor - 10 * kTread) * 200, 10.0);
  EXPECT_NEAR(ok("stair_info", {{"id", id}})["path"][0][1].get<double>(), 1700, 1e-6);  // its line went with it
  ASSERT_TRUE(modeler.undo());
  const json turned = ok("change_stair", {{"id", id}, {"path", {{1000, 1000}, {3000, 1000}, {3000, 2500}}}});
  EXPECT_EQ(turned["winders"], 3);
  EXPECT_NEAR(turned["winder_going"].get<double>(), 600 * std::sin(std::acos(-1.0) / 12), 1e-9);
  EXPECT_LT(volume(slab), kFloor * 200 - 1e6);
  ASSERT_TRUE(modeler.undo());

  // Closed and opened again by hand; a taller headroom opens more.
  ok("close_floor_for_stair", {{"stair", id}});
  EXPECT_NEAR(volume(slab), kFloor * 200, 1.0);
  EXPECT_TRUE(ok("stair_info", {{"id", id}})["opened_slabs"].empty());
  EXPECT_TRUE(refused("close_floor_for_stair", {{"stair", id}}));
  ok("open_floor_for_stair", {{"stair", id}, {"headroom", 2200}});
  EXPECT_NEAR(volume(slab), (kFloor - 11 * kTread) * 200, 10.0);  // treads above 400: from the 3rd

  // The stair deleted: the floor closes in the same step, and comes back with it.
  before = modeler.history().undoCount();
  ok("delete", {{"ids", {id}}});
  EXPECT_EQ(modeler.history().undoCount(), before + 1);
  EXPECT_NEAR(volume(slab), kFloor * 200, 1.0);
  EXPECT_TRUE(ok("member_info", {{"id", slab}}).contains("fields"));
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(volume(slab), (kFloor - 11 * kTread) * 200, 10.0);
}

TEST_F(Stairs, TheRisersAreWorkedOutAgainWhenTheStoreyHeightChanges) {
  const std::string id = ok("create_stair", {{"path", {{1000, 1000}, {3730, 1000}}}, {"rise", 2800}, {"open_floor", true}})["id"];
  const std::string fixed = ok("create_stair", {{"path", {{1000, 3000}, {3730, 3000}}}, {"rise", 2800}, {"risers", 14}})["id"];
  const auto steps = modeler.history().undoCount();
  raiseSecondFloor(3000);
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  // Automatic: 15 risers of 200, 14 treads of 195; the top tread one riser under the floor.
  json info = ok("stair_info", {{"id", id}});
  EXPECT_EQ(info["risers"], 15);
  EXPECT_NEAR(info["riser"].get<double>(), 200, 1e-9);
  EXPECT_NEAR(info["going_min"].get<double>(), 195, 1e-9);
  EXPECT_NEAR(info["rise"].get<double>(), 3000, 1e-9);
  EXPECT_NEAR(top(id), 2800, 1e-6);
  // A number given: the same 14, each higher.
  info = ok("stair_info", {{"id", fixed}});
  EXPECT_EQ(info["risers"], 14);
  EXPECT_NEAR(info["riser"].get<double>(), 3000.0 / 14, 1e-9);
  EXPECT_NEAR(top(fixed), 3000 - 3000.0 / 14, 1e-6);
  // The floor went up with its level and is open for the new treads (underside 2800: from the 5th).
  EXPECT_NEAR(top(slab), 3000, 1e-6);
  EXPECT_NEAR(volume(slab), (kFloor - 10 * 195.0 * 800) * 200, 10.0);
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(ok("stair_info", {{"id", id}})["risers"], 14);
  EXPECT_NEAR(volume(slab), (kFloor - 10 * kTread) * 200, 10.0);

  // The first floor raised: the foot goes up, the stair gets shorter.
  auto levels = modeler.document().settings().levels;
  for (auto& l : levels)
    if (l.name == "1FL") l.elevation = 300;
  ASSERT_TRUE(modeler.setLevels(levels));
  info = ok("stair_info", {{"id", id}});
  EXPECT_NEAR(info["base"].get<double>(), 300, 1e-9);
  EXPECT_NEAR(info["rise"].get<double>(), 2500, 1e-9);
  EXPECT_EQ(info["risers"], 13);
  ASSERT_TRUE(modeler.undo());

  // Saved and opened: the stair and the opened floor are what they were.
  const auto file = std::filesystem::temp_directory_path() / "sbr_stair_test.sbr";
  ASSERT_TRUE(modeler.save(file.string()));
  sbr::doc::Modeler other;
  ASSERT_TRUE(other.load(file.string()));
  const auto again = other.stairInfo(id);
  ASSERT_TRUE(again) << again.error();
  EXPECT_EQ(again->risers, 14);
  ASSERT_EQ(again->openedSlabs.size(), 1u);
  EXPECT_NEAR(sbr::geom::volume(other.document().find(slab)->shape), (kFloor - 10 * kTread) * 200, 10.0);
}

TEST_F(Stairs, WhatCannotBeDoneIsRefusedAndNothingChanges) {
  const auto steps = modeler.history().undoCount();
  // No floor over it at its top: with open_floor nothing is made.
  EXPECT_TRUE(refused("create_stair", {{"path", {{8000, 1000}, {10730, 1000}}}, {"rise", 2800}, {"open_floor", true}}));
  EXPECT_TRUE(refused("create_stair", {{"path", {{1000, 1000}, {3000, 1000}, {4000, 2500}}}, {"rise", 2800}}));
  EXPECT_EQ(modeler.history().undoCount(), steps);
  EXPECT_EQ(modeler.document().objects().size(), 1u);
  const std::string id = ok("create_stair", {{"path", {{1000, 1000}, {3730, 1000}}}, {"rise", 2800}, {"turns", "landing"}})["id"];
  EXPECT_TRUE(refused("change_stair", {{"id", id}, {"width", 100}}));
  EXPECT_TRUE(refused("stair_info", {{"id", slab}}));
  EXPECT_TRUE(refused("open_floor_for_stair", {{"stair", slab}}));
  // A stair reshaped by hand keeps its shape; its sizes can no longer be read.
  ok("push_pull", {{"id", id}, {"face", {{"normal", {0, -1, 0}}}}, {"distance", 100}});
  EXPECT_TRUE(refused("stair_info", {{"id", id}}));
}

// docs/112: the marks a plan draws on a stair.
TEST(Stair, APlanDrawsTheWalkingLineUpToTheCutAndABreakThere) {
  const StairSpec straight = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  // Cut at 1100: treads 1..5 are below it (top 200..1000), the 6th (1200) starts at 5 x 210.
  const auto marks = sbr::geom::stairPlanMarks(straight, 1100);
  ASSERT_TRUE(marks) << marks.error();
  EXPECT_TRUE(marks->cut);
  ASSERT_EQ(marks->walk.size(), 2u);
  EXPECT_NEAR(marks->walk.front().X(), 0, 1e-9);
  EXPECT_NEAR(marks->walk.back().X(), 1050, 1e-6);
  EXPECT_NEAR(marks->walk.back().Y(), 0, 1e-6);
  ASSERT_EQ(marks->arrow.size(), 2u);
  for (const auto& [a, b] : marks->arrow) {
    EXPECT_NEAR(a.X(), 1050, 1e-6);
    EXPECT_LT(b.X(), 1050);  // pointing up the stair
  }
  ASSERT_GE(marks->breakLine.size(), 2u);
  // Across the whole width (800) and a little more.
  EXPECT_LT(marks->breakLine.front().Y(), -400);
  EXPECT_GT(marks->breakLine.back().Y(), 400);
  EXPECT_LT(marks->label.X(), 0);  // "上" just before the foot
  // Seen from above the top (the floor above): the whole line, no break.
  const auto above = sbr::geom::stairPlanMarks(straight, 4000);
  ASSERT_TRUE(above);
  EXPECT_FALSE(above->cut);
  EXPECT_TRUE(above->breakLine.empty());
  EXPECT_NEAR(above->walk.back().X(), 2730, 1e-6);
  // Below the foot: nothing.
  EXPECT_FALSE(sbr::geom::stairPlanMarks(straight, -10));
  // An L with winders cut on its second flight: the line turns the corner.
  const StairSpec l = along({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1500, 0)});
  const auto turned = sbr::geom::stairPlanMarks(l, 2300);  // 11 treads (top 2200) are below
  ASSERT_TRUE(turned);
  EXPECT_TRUE(turned->cut);
  EXPECT_EQ(turned->walk.size(), 3u);
  EXPECT_NEAR(turned->walk.back().X(), 2000, 1e-6);
  EXPECT_GT(turned->walk.back().Y(), 400);
}

TEST_F(Stairs, APlanDrawingCarriesTheStairMarks) {
  ok("create_stair", {{"path", {{1000, 1000}, {3730, 1000}}}, {"rise", 2800}});
  auto count = [&](double cut) {
    const auto view = sbr::draw::makeView(modeler.document(), sbr::draw::planView(cut));
    int up = 0, slanted = 0;
    if (view) {
      // docs/369: the stair's words are placed where clear on the sheet (bracing marks)
      for (const auto& mark : view->bracingMarks) up += mark.text == "上";
      for (const auto& item : view->items) {
        if (item.kind == sbr::draw::Item::Kind::Text && item.text == "上") ++up;
        if (item.kind == sbr::draw::Item::Kind::Line && item.points.size() == 2 &&
            std::abs(item.points[0].X() - item.points[1].X()) > 1e-6 && std::abs(item.points[0].Y() - item.points[1].Y()) > 1e-6)
          ++slanted;  // arrow strokes and the break line
      }
    }
    return std::make_pair(up, slanted);
  };
  const auto low = count(1100);
  EXPECT_EQ(low.first, 1);
  EXPECT_GE(low.second, 4);
  EXPECT_EQ(count(-500).first, 0);  // below the foot
}

// docs/116: handrails along the stair, and the check they settle.
TEST(Stair, AHandrailRunsOverTheNosingsAndSettlesTheCheck) {
  StairSpec spec = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  const auto bare = makeStair(spec);
  ASSERT_TRUE(bare);
  EXPECT_EQ(state(*bare, "handrail"), "not_evaluated");
  spec.handrail = "right";
  const auto railed = makeStair(spec);
  ASSERT_TRUE(railed) << railed.error();
  // 13 rises of 210 along, 200 up (front corners of the 13 treads, then the top edge).
  EXPECT_NEAR(railed->handrailLength, 13 * std::hypot(210.0, 200.0), 1e-6);
  EXPECT_EQ(solids(railed->solid), 1 + 13);
  EXPECT_NEAR(sbr::geom::volume(railed->solid) - sbr::geom::volume(bare->solid),
              std::acos(-1.0) * 17.5 * 17.5 * railed->handrailLength, 50.0);
  EXPECT_EQ(state(*railed, "handrail"), "ok");
  // On the right (looking up the +x stair: -y), 60 in from the side, 850 over the nosings.
  const auto b = sbr::geom::exactBounds(railed->solid);
  EXPECT_NEAR(b.CornerMin().Y(), -400, 1e-6);  // the stair itself
  EXPECT_NEAR(b.CornerMax().Z(), 2800 + 850 + 17.5, 15.0);  // the rail's top end
  // Both sides: twice as long.
  spec.handrail = "both";
  const auto both = makeStair(spec);
  ASSERT_TRUE(both);
  EXPECT_NEAR(both->handrailLength, 2 * railed->handrailLength, 1e-6);
  // Around a winder turn, on its inner side, the rail goes up at the corner.
  StairSpec turn = along({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1500, 0)});
  turn.handrail = "left";
  const auto inner = makeStair(turn);
  ASSERT_TRUE(inner) << inner.error();
  EXPECT_GT(inner->handrailLength, 2000.0);
  turn.handrail = "right";
  ASSERT_TRUE(makeStair(turn));
  // Refused: an unknown side, a height out of range.
  spec.handrail = "middle";
  EXPECT_FALSE(makeStair(spec));
  spec.handrail = "left";
  spec.handrailHeight = 300;
  EXPECT_FALSE(makeStair(spec));
}

// docs/128: side boards (ささら桁・側板) just outside the width, 50 over the nosings, deep enough
// to hold the treads, stopped at the floor at the foot.
TEST(Stair, SideBoardsRunAlongBothSidesOverTheNosings) {
  StairSpec spec = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  const auto bare = makeStair(spec);
  ASSERT_TRUE(bare);
  EXPECT_EQ(bare->stringerDepth, 0.0);
  spec.stringer = "both";
  const auto boarded = makeStair(spec);
  ASSERT_TRUE(boarded) << boarded->riser;
  const double riser = boarded->riser;  // 2800 / 14 = 200
  EXPECT_NEAR(riser, 200, 1e-9);
  // Deep enough for a riser, a tread and 100: 200 + 30 + 100.
  EXPECT_NEAR(boarded->stringerDepth, riser + spec.thickness + 100, 1e-9);
  // Its side in elevation: the top from 250 (the first nosing + 50) to 2850 over the 2730 of the
  // treads, the bottom 330 under it but not under the floor.
  const double depth = boarded->stringerDepth, k = 13 * riser / 2730.0, top0 = riser + 50;
  const double clipped = (depth - top0) / k;  // where the bottom leaves the floor
  const double area = top0 * clipped + k * clipped * clipped / 2 + (2730 - clipped) * depth;
  EXPECT_NEAR(boarded->stringerVolume, 2 * 36 * area, 1.0);
  EXPECT_NEAR(sbr::geom::volume(boarded->solid) - sbr::geom::volume(bare->solid), boarded->stringerVolume, 1.0);
  const auto b = sbr::geom::exactBounds(boarded->solid);
  EXPECT_NEAR(b.CornerMin().Y(), -400 - 36, 1e-6);
  EXPECT_NEAR(b.CornerMax().Y(), 400 + 36, 1e-6);
  EXPECT_NEAR(b.CornerMin().Z(), 0, 1e-6);
  EXPECT_NEAR(b.CornerMax().Z(), 2800 + 50, 1e-6);
  // One side only: half.
  spec.stringer = "left";
  const auto left = makeStair(spec);
  ASSERT_TRUE(left);
  EXPECT_NEAR(left->stringerVolume, boarded->stringerVolume / 2, 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(left->solid).CornerMax().Y(), 400 + 36, 1e-6);
  EXPECT_NEAR(sbr::geom::exactBounds(left->solid).CornerMin().Y(), -400, 1e-6);
  // With handrails too: both in one compound.
  spec.handrail = "right";
  const auto railed = makeStair(spec);
  ASSERT_TRUE(railed);
  EXPECT_GT(railed->handrailLength, 2000.0);
  EXPECT_NEAR(railed->stringerVolume, left->stringerVolume, 1e-6);
  // Around winders and a landing: the outer board turns the corner (its corner filled), the inner one
  // stops at the corner.
  for (int turns : {3, 1}) {
    StairSpec turn = along({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1500, 0)});
    turn.turns = {turns};
    turn.stringer = "both";
    const auto around = makeStair(turn);
    ASSERT_TRUE(around) << around.error();
    const auto box = sbr::geom::exactBounds(around->solid);
    EXPECT_NEAR(box.CornerMax().X(), 2000 + 400 + 36, 1e-6) << turns;
    EXPECT_NEAR(box.CornerMin().Y(), -400 - 36, 1e-6) << turns;
    EXPECT_GT(around->stringerVolume, 0.0);
  }
  // Refused: an unknown side, a board too thin.
  spec.stringer = "middle";
  EXPECT_FALSE(makeStair(spec));
  spec.stringer = "both";
  spec.stringerThickness = 5;
  EXPECT_FALSE(makeStair(spec));
}

// docs/135: a cut stringer under the treads, riser boards, newel posts.
TEST(Stair, CutStringersRiserBoardsAndNewels) {
  StairSpec spec = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  spec.style = "boards";
  const auto bare = makeStair(spec);
  ASSERT_TRUE(bare) << bare.error();
  // Cut: inside the width (nothing outside it), nothing over the treads (the top is the last tread).
  spec.stringer = "both";
  spec.stringerStyle = "cut";
  const auto cut = makeStair(spec);
  ASSERT_TRUE(cut) << cut.error();
  const auto b = sbr::geom::exactBounds(cut->solid);
  EXPECT_NEAR(b.CornerMin().Y(), -400, 1e-6);
  EXPECT_NEAR(b.CornerMax().Y(), 400, 1e-6);
  EXPECT_NEAR(b.CornerMax().Z(), sbr::geom::exactBounds(bare->solid).CornerMax().Z(), 1e-6);  // the last tread
  EXPECT_NEAR(b.CornerMin().Z(), 0, 1e-6);
  EXPECT_GT(cut->stringerVolume, 0.0);
  // Its pieces under the treads, not into them: the stair's volume is the treads' and the boards'.
  EXPECT_NEAR(sbr::geom::volume(cut->solid), sbr::geom::volume(bare->solid) + cut->stringerVolume, 1.0);
  // Riser boards: one per tread, 800 wide, 15 thick, from the tread below to this one's underside.
  spec.stringer = "none";
  spec.stringerStyle = "side";
  spec.riserBoards = true;
  const auto risers = makeStair(spec);
  ASSERT_TRUE(risers) << risers.error();
  EXPECT_EQ(risers->riserBoards, 13);
  EXPECT_NEAR(sbr::geom::volume(risers->solid) - sbr::geom::volume(bare->solid), 13 * 800.0 * 15 * (200 - 30), 1.0);
  // Newels with side boards: one at the foot of each board.
  spec.riserBoards = false;
  spec.stringer = "both";
  spec.newels = true;
  const auto posts = makeStair(spec);
  ASSERT_TRUE(posts) << posts.error();
  EXPECT_EQ(posts->newels, 2);
  // Around a turn (winders, then a landing): one more where the inside board stops.
  for (int turns : {3, 1}) {
    StairSpec turn = along({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1500, 0)});
    turn.turns = {turns};
    turn.stringer = "both";
    turn.newels = true;
    const auto around = makeStair(turn);
    ASSERT_TRUE(around) << around.error();
    EXPECT_EQ(around->newels, 3) << turns;
  }
  // Refused: riser boards on a block stair, newels without boards, sizes out of range, an unknown style.
  StairSpec wrong = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  wrong.riserBoards = true;
  EXPECT_FALSE(makeStair(wrong));  // block
  wrong = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  wrong.newels = true;
  EXPECT_FALSE(makeStair(wrong));  // no boards
  wrong.stringer = "both";
  wrong.newelSize = 20;
  EXPECT_FALSE(makeStair(wrong));
  wrong.newelSize = 105;
  wrong.stringerStyle = "zigzag";
  EXPECT_FALSE(makeStair(wrong));
}

// docs/137: the nosing: each tread board runs on past its front edge; goings as before.
TEST(Stair, ANosingRunsOnPastTheFrontEdge) {
  StairSpec spec = along({gp_Pnt(0, 0, 0), gp_Pnt(2730, 0, 0)});
  spec.style = "boards";
  const auto bare = makeStair(spec);
  ASSERT_TRUE(bare);
  spec.nosing = 20;
  const auto nosed = makeStair(spec);
  ASSERT_TRUE(nosed) << nosed.error();
  // 13 boards, each 20 more along by 800 wide by 30 thick.
  EXPECT_NEAR(sbr::geom::volume(nosed->solid) - sbr::geom::volume(bare->solid), 13 * 20.0 * 800 * 30, 1.0);
  EXPECT_NEAR(sbr::geom::exactBounds(nosed->solid).CornerMin().X(), -20, 1e-6);  // the first one past the foot
  EXPECT_NEAR(nosed->goingMin, bare->goingMin, 1e-9);
  EXPECT_NEAR(nosed->goingMax, bare->goingMax, 1e-9);
  // With riser boards: they stay at the front edge (the nosing over them).
  spec.riserBoards = true;
  const auto both = makeStair(spec);
  ASSERT_TRUE(both);
  EXPECT_EQ(both->riserBoards, 13);
  // A block stair and winders too.
  StairSpec turn = along({gp_Pnt(0, 0, 0), gp_Pnt(2000, 0, 0), gp_Pnt(2000, 1500, 0)});
  turn.nosing = 25;
  ASSERT_TRUE(makeStair(turn));
  // Out of range: refused.
  spec.nosing = 80;
  EXPECT_FALSE(makeStair(spec));
  spec.nosing = -1;
  EXPECT_FALSE(makeStair(spec));
}

// docs/139: a spiral stair: equal wedges about a centre, a round post, goings 300 from the narrow end.
TEST(Stair, ASpiralStairTurnsAboutItsPost) {
  StairSpec spec;
  spec.shape = "spiral";
  spec.path = {gp_Pnt(0, 0, 0), gp_Pnt(900, 0, 0)};  // centre, foot of the walking line (radius 900)
  spec.rise = 2800;
  spec.width = 800;
  spec.sweep = 270;
  const auto made = makeStair(spec);
  ASSERT_TRUE(made) << made.error();
  EXPECT_EQ(made->risers, 14);
  EXPECT_EQ(made->winders, 13);
  EXPECT_NEAR(made->walkLength, 900 * 1.5 * std::acos(-1.0), 1e-6);
  EXPECT_NEAR(made->postRadius, 500, 1e-9);
  // The going: the chord of one wedge 300 out from the inside (radius 800).
  const double wedge = 1.5 * std::acos(-1.0) / 13;
  EXPECT_NEAR(made->winderGoing, 2 * 800 * std::sin(wedge / 2), 1e-6);
  EXPECT_EQ(state(*made, "winder_going"), "ok");
  // Within the outside radius; the post up the whole rise.
  const auto b = sbr::geom::exactBounds(made->solid);
  EXPECT_LE(b.CornerMax().X(), 1300 + 1e-6);
  EXPECT_GE(b.CornerMin().Y(), -1300 - 1e-6);
  EXPECT_NEAR(b.CornerMax().Z(), 2800, 1e-6);
  // Every tread's corners at the inside or the outside radius.
  for (const auto& t : made->treads)
    for (const auto& p : t.outline) {
      const double r = std::hypot(p.X(), p.Y());
      EXPECT_TRUE(std::abs(r - 500) < 1e-6 || std::abs(r - 1300) < 1e-6) << r;
    }
  // A tight one: the goings too short (said, not built otherwise).
  StairSpec tight = spec;
  tight.path[1] = gp_Pnt(450, 0, 0);
  const auto narrow = makeStair(tight);
  ASSERT_TRUE(narrow) << narrow.error();
  EXPECT_EQ(state(*narrow, "winder_going"), "ng");
  // Plan marks along the arc; a floor opening; handrails, side boards, riser boards and a nosing.
  const auto marks = sbr::geom::stairPlanMarks(spec, 1100);
  ASSERT_TRUE(marks) << marks.error();
  for (const auto& p : marks->walk) EXPECT_NEAR(std::hypot(p.X(), p.Y()), 900, 1.0);
  EXPECT_TRUE(marks->cut);
  EXPECT_TRUE(sbr::geom::stairOpening(spec, 2600, 2800, 2000));
  StairSpec dressed = spec;
  dressed.style = "boards";
  dressed.handrail = "both";
  dressed.stringer = "both";
  dressed.riserBoards = true;
  dressed.nosing = 20;
  const auto full = makeStair(dressed);
  ASSERT_TRUE(full) << full.error();
  EXPECT_EQ(full->riserBoards, 13);
  EXPECT_GT(full->handrailLength, 2 * 900 * 1.5 * std::acos(-1.0) * 0.8);
  EXPECT_GT(full->stringerVolume, 0.0);
  // Refused: the inside under 50, too little a turn, an unknown shape.
  StairSpec wrong = spec;
  wrong.path[1] = gp_Pnt(420, 0, 0);
  EXPECT_FALSE(makeStair(wrong));
  wrong = spec;
  wrong.sweep = 60;
  EXPECT_FALSE(makeStair(wrong));
  wrong = spec;
  wrong.shape = "zigzag";
  EXPECT_FALSE(makeStair(wrong));
}

TEST_F(Stairs, AHandrailIsChangedOnTheStairAndKept) {
  const std::string id = ok("create_stair", {{"path", {{1000, 1000}, {3730, 1000}}}, {"rise", 2800}, {"handrail", "right"}})["id"];
  json info = ok("stair_info", {{"id", id}});
  EXPECT_EQ(info["handrail"], "right");
  bool settled = false;
  for (const json& c : info["checks"])
    if (c["item"] == "handrail") settled = c["state"] == "ok";
  EXPECT_TRUE(settled);
  ok("change_stair", {{"id", id}, {"handrail", "both"}, {"handrail_height", 900}});
  info = ok("stair_info", {{"id", id}});
  EXPECT_EQ(info["handrail"], "both");
  EXPECT_NEAR(info["handrail_height"].get<double>(), 900, 1e-9);
  // Saved and opened again; and a stair with no handrail key reads as none.
  const auto file = std::filesystem::temp_directory_path() / "sbr_stair_rail.sbr";
  ASSERT_TRUE(modeler.save(file.string()));
  sbr::doc::Modeler other;
  ASSERT_TRUE(other.load(file.string()));
  EXPECT_EQ(other.stairInfo(id)->spec.handrail, "both");
  // docs/128: side boards, changed and kept the same way.
  ok("change_stair", {{"id", id}, {"stringer", "both"}, {"stringer_thickness", 45}});
  info = ok("stair_info", {{"id", id}});
  EXPECT_EQ(info["stringer"], "both");
  EXPECT_NEAR(info["stringer_thickness"].get<double>(), 45, 1e-9);
  ASSERT_TRUE(modeler.save(file.string()));
  sbr::doc::Modeler third;
  ASSERT_TRUE(third.load(file.string()));
  EXPECT_EQ(third.stairInfo(id)->spec.stringer, "both");
  EXPECT_NEAR(third.stairInfo(id)->spec.stringerThickness, 45, 1e-9);
  EXPECT_EQ(other.stairInfo(id)->spec.stringer, "none");  // saved before: none
  EXPECT_FALSE(call("change_stair", {{"id", id}, {"stringer_thickness", 500}}).value("ok", true));
  // docs/135: the cut stringer and newels, kept the same way.
  ok("change_stair", {{"id", id}, {"stringer_style", "cut"}, {"newels", true}});
  info = ok("stair_info", {{"id", id}});
  EXPECT_EQ(info["stringer_style"], "cut");
  EXPECT_EQ(info["newels"], true);
  ASSERT_TRUE(modeler.save(file.string()));
  sbr::doc::Modeler fourth;
  ASSERT_TRUE(fourth.load(file.string()));
  EXPECT_EQ(fourth.stairInfo(id)->spec.stringerStyle, "cut");
  EXPECT_TRUE(fourth.stairInfo(id)->spec.newels);
  EXPECT_EQ(third.stairInfo(id)->spec.stringerStyle, "side");  // saved before: side
  EXPECT_FALSE(call("change_stair", {{"id", id}, {"riser_boards", true}}).value("ok", true));  // a block stair
  ok("change_stair", {{"id", id}, {"nosing", 20}});
  EXPECT_NEAR(ok("stair_info", {{"id", id}})["nosing"].get<double>(), 20, 1e-9);
  // docs/139: a spiral one by the API, kept in the file.
  const std::string spiral = ok("create_stair", {{"path", {{6000, 6000}, {6900, 6000}}}, {"rise", 2800}, {"shape", "spiral"}, {"sweep", 360}})["id"];
  info = ok("stair_info", {{"id", spiral}});
  EXPECT_EQ(info["shape"], "spiral");
  EXPECT_NEAR(info["sweep"].get<double>(), 360, 1e-9);
  ok("change_stair", {{"id", spiral}, {"sweep", 300}});
  ASSERT_TRUE(modeler.save(file.string()));
  sbr::doc::Modeler fifth;
  ASSERT_TRUE(fifth.load(file.string()));
  EXPECT_EQ(fifth.stairInfo(spiral)->spec.shape, "spiral");
  EXPECT_NEAR(fifth.stairInfo(spiral)->spec.sweep, 300, 1e-9);
  EXPECT_EQ(fifth.stairInfo(id)->spec.shape, "line");
  EXPECT_FALSE(call("change_stair", {{"id", id}, {"handrail_height", 2000}}).value("ok", true));
}

// docs/351: under a slab too (open_floor_for_stair), the plan of the floor the stair comes up to shows it only through
// the opening, with neither "下" (lane marks1) nor "上".
TEST_F(Stairs, UpperPlanShowsTheStairThroughTheSlabOpeningOnly) {
  ok("create_stair", {{"path", {{1000, 1000}, {3730, 1000}}}, {"rise", 2800}, {"open_floor", true}});
  sbr::draw::ViewSpec view = sbr::draw::planView(2800 + 1100);
  view.depth = 4000;
  const auto plan = sbr::draw::makeView(modeler.document(), view);
  ASSERT_TRUE(plan) << plan.error();
  int underSlab = 0, inOpening = 0;
  bool down = false, up = false;
  for (const auto& mark : plan->bracingMarks) {  // docs/369: placed where clear on the sheet
    down = down || mark.text == "下";
    up = up || mark.text == "上";
  }
  for (const auto& i : plan->items) {
    down = down || (i.kind == sbr::draw::Item::Kind::Text && i.text == "下");
    up = up || (i.kind == sbr::draw::Item::Kind::Text && i.text == "上");
    if (i.kind != sbr::draw::Item::Kind::Line || i.points.size() != 2) continue;
    const auto inside = [&](double x0, double x1) {
      for (const auto& p : i.points)
        if (!(p.X() > x0 && p.X() < x1 && p.Y() > 550 && p.Y() < 1450)) return false;
      return true;
    };
    underSlab += inside(1050, 1580);  // treads 1-3: more than 2000 under the slab, left under it
    inOpening += inside(2000, 3700);
  }
  EXPECT_EQ(underSlab, 0);
  EXPECT_GT(inOpening, 0);
  EXPECT_FALSE(down);  // lane marks1: the arrow runs up on every floor, so no "下"
  EXPECT_FALSE(up);
}
