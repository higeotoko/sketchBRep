// Lane draw3 (製図レビュー その3, draftreview3.md: N-1・N-2・A-5・A-13・N-9・A-11・S-16, docs/lanes/draw3.md): how the
// plans and elevations show the openings, the symbols, the grid lines and the words, as rules that hold for any house (a
// small house of its own here, not an example's).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include <BRepPrimAPI_MakeBox.hxx>
#include <Bnd_Box.hxx>
#include <IntCurvesFace_ShapeIntersector.hxx>
#include <gp_Lin.hxx>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct Draw3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json());
  }
  json opening(double x, double y, double z, json normal, double w, double h, double sill, const std::string& type) {
    return ok("place_openings", {{"at", {x, y, z}}, {"face_normal", normal}, {"width", w}, {"height", h}, {"sill", sill},
                                 {"fitting", {{"type", type}}}});
  }
  // Two storeys (1FL 0, 2FL 2900), 7,280 × 5,460. The ground floor's south wall: a door, a window the plan cuts (sill 900),
  // a 腰高窓 over the cut (sill 1300, x 3,600〜4,800) and a 高窓 (sill 1800, x 5,800〜6,600); its north wall a 地窓 (sill 100,
  // x 2,840〜4,440). The upper floor: a 腰高窓 (sill 1300) on the south.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 2900}, {"height", 2700}});
    opening(900, 0, 1000, {0, -1, 0}, 800, 2000, 0, "swing_single");
    opening(2400, 0, 1000, {0, -1, 0}, 1600, 1100, 900, "sliding_double");
    opening(4200, 0, 1700, {0, -1, 0}, 1200, 750, 1300, "sliding_double");
    opening(6200, 0, 2000, {0, -1, 0}, 800, 400, 1800, "window");
    opening(3640, 5460, 300, {0, 1, 0}, 1600, 600, 100, "sliding_double");
    opening(3640, 0, 4500, {0, -1, 0}, 1600, 750, 1300, "sliding_double");
  }
  draw::ViewSpec plan(double floor) {
    draw::ViewSpec view = draw::planView(floor + 1100.0);
    view.depth = 1500.0;
    view.wallsBelow = floor;
    view.paperScale = 100;
    return view;
  }
};

// The length of the wall's cut lines (Pen::Cut) running along y = `y` (±2) over x in [x0, x1].
double cutAlong(const draw::View& v, double y, double x0, double x1) {
  double run = 0;
  for (const draw::Item& i : v.items) {
    if (i.pen != draw::Pen::Cut || i.kind == draw::Item::Kind::Text || i.points.size() < 2) continue;
    const std::size_t n = i.points.size();
    for (std::size_t k = 0; k + 1 < n + (i.closed ? 1 : 0); ++k) {
      const gp_Pnt2d& a = i.points[k];
      const gp_Pnt2d& b = i.points[(k + 1) % n];
      if (std::abs(a.Y() - y) > 2 || std::abs(b.Y() - y) > 2) continue;
      run += std::max(0.0, std::min(std::max(a.X(), b.X()), x1) - std::max(std::min(a.X(), b.X()), x0));
    }
  }
  return run;
}

// Where the model's (0, 0) is on a sheet: the grid line X1 (x 0) by its bubble under the plan, Y1 (y 0) by its bubble on
// the left.
gp_Vec2d originOn(const draw::Sheet& sheet) {
  double x = 0, y = 0;
  for (const draw::Item& i : sheet.items)
    if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::GridLabel && !i.points.empty()) {
      if (i.text == "X1") x = i.points.front().X();
      if (i.text == "Y1") y = i.points.front().Y();
    }
  return gp_Vec2d(x, y);
}

}  // namespace

// N-1 (審査で止まる): a storey's plan shows every opening of the storey as an opening, whatever its height: the wall cut
// open where it is and its fitting drawn in the plan's pen, as the openings the cut passes (施行規則第1条の3 表一 平面図
// 「開口部の位置」; the heights are the 建具表's and the elevations'). No hidden-pen fittings with a legend row of their own.
TEST_F(Draw3, EveryOpeningIsCutOpenOnItsPlan) {
  house();
  const auto ground = draw::makeView(m.document(), plan(0));
  ASSERT_TRUE(ground) << ground.error();
  // The 腰高窓 (x 3,600〜4,800) and the 高窓 (x 5,800〜6,600) in the south wall (faces y 0 and 120 or -60 and 60), the 地窓
  // (x 2,840〜4,440) in the north one: the wall's cut lines stop at them.
  double south = 0, north = 0;
  for (const double y : {-60.0, 0.0, 60.0, 120.0}) south += cutAlong(*ground, y, 3700, 4700) + cutAlong(*ground, y, 5900, 6500);
  for (const double y : {5400.0, 5460.0, 5520.0, 5580.0, 5340.0}) north += cutAlong(*ground, y, 2940, 4340);
  EXPECT_LT(south, 1.0) << "the wall is cut open at the 腰高窓 and the 高窓";
  EXPECT_LT(north, 1.0) << "the wall is cut open at the 地窓";
  // Their fittings in the plan's own pen (the glass lines across the opening), not the hidden one.
  int glass = 0;
  for (const draw::Item& i : ground->items) {
    EXPECT_TRUE(i.legend.find("切断位置より上・下の建具") == std::string::npos) << "no hidden-pen fittings";
    if (i.pen == draw::Pen::Visible && i.kind == draw::Item::Kind::Line && i.points.size() == 2 &&
        std::abs(i.points[0].Y() - i.points[1].Y()) < 1 && std::abs(i.points[0].Y()) < 80 &&
        std::min(i.points[0].X(), i.points[1].X()) < 3700 && std::max(i.points[0].X(), i.points[1].X()) > 4700)
      ++glass;
  }
  EXPECT_GE(glass, 2) << "the 腰高窓's glass lines";
  // The storey above's 腰高窓 is not on the ground floor's plan; the upper plan has it cut open.
  const auto upper = draw::makeView(m.document(), plan(2900));
  ASSERT_TRUE(upper) << upper.error();
  double upperSouth = 0;
  for (const double y : {-60.0, 0.0, 60.0, 120.0}) upperSouth += cutAlong(*upper, y, 2940, 4340);
  EXPECT_LT(upperSouth, 1.0) << "the upper 腰高窓 is cut open on its plan";
  // The marks as before: every opening of the storey has its 建具表 mark on its plan.
  const auto schedule = openingSchedule(m.document());
  std::map<std::string, int> wanted, marks;
  for (const OpeningRow& r : schedule.rows)
    if (r.bottom < 2900 - 1) ++wanted[r.mark];
  for (const auto& b : ground->bracingMarks) ++marks[b.text];
  for (const auto& [mark, n] : wanted) EXPECT_EQ(marks[mark], n) << mark;
}

// N-2: one sign for one thing on a plan. The 床下点検口 is not the 管柱's crossed square: a square in the hidden pen (a
// lid in the floor), with no cross.
TEST(Draw3Symbols, TheFloorHatchIsNotTheColumnsSign) {
  const auto hatch = draw::deviceSymbol("floor_hatch", gp_Pnt2d(0, 0), gp_Vec2d(1, 0), 100.0);
  ASSERT_FALSE(hatch.empty());
  for (const draw::Item& i : hatch) {
    EXPECT_EQ(i.pen, draw::Pen::Hidden) << "drawn in the hidden pen (破線)";
    if (i.kind == draw::Item::Kind::Line && i.points.size() == 2) {
      const double dx = std::abs(i.points[0].X() - i.points[1].X()), dy = std::abs(i.points[0].Y() - i.points[1].Y());
      EXPECT_TRUE(dx < 1e-6 || dy < 1e-6) << "no diagonal (the 管柱's ⊠ has two)";
    }
  }
}

// N-2: a floor plan marks the columns and studs it cuts by their plan symbols (管柱 ⊠, 間柱 the diagonal) only: their cut
// is not also crossed by the members' cut patterns (構造材・補助構造材の切り口), so the legend has one row for each.
TEST_F(Draw3, ThePlanMarksTheColumnsOnce) {
  constexpr double M = 910, FL1 = 600, FL2 = 3500, PLATE = 6200;
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                     {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})}, {"type", "exterior_siding"},
                     {"base", FL2}, {"height", PLATE - FL2}});
  ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", PLATE},
                     {"pitch", 4}, {"eave", 600}});
  json args = {{"from_walls", true}};
  const json preview = ok("generate_frame", args);
  args["preview"] = false;
  args["expected_revision"] = preview.value("revision", -1);
  ok("generate_frame", args);
  // The drawing set's plan (as it draws the storeys' plans).
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  bool seen = false;
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    if (set->names[i].find("1FL 平面図") == std::string::npos) continue;
    seen = true;
    const draw::Sheet& sheet = set->sheets[i];
    EXPECT_TRUE(sheet.symbols.count("column_cut")) << "the columns marked by their symbol";
    EXPECT_FALSE(sheet.hatchPatterns.count(5)) << "and not crossed again as 構造材の切り口";
    EXPECT_FALSE(sheet.hatchPatterns.count(4)) << "nor the studs as 補助構造材の切り口";
    int columns = 0, members = 0;
    for (const draw::Item& item : sheet.items)
      if (item.kind == draw::Item::Kind::Text) {
        columns += item.text == "管柱";
        members += item.text.find("構造材の切り口") != std::string::npos;
      }
    EXPECT_EQ(columns, 1) << "one legend row for the 管柱";
    EXPECT_EQ(members, 0) << "no row of the members' cut beside it";
  }
  EXPECT_TRUE(seen);
}

// A-5: a storey's plan draws the grid lines that storey stands on (its walls on them or by them), not the lines of a storey
// below that runs further (the upper floor over the south half: the north half's lines are the ground floor's).
TEST_F(Draw3, AnUpperPlanDrawsItsOwnGridLines) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910, 910, 910, 910, 910}},
                     {"y_spacings", {910, 910, 910, 910, 910, 910, 910, 910, 910, 910, 910, 910}}});
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 10920}, {0, 10920}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 2900}, {"height", 2700}});
  ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"top", 2900}, {"thickness", 24}});
  ok("create_roof", {{"outline", {{0, 5460}, {7280, 5460}, {7280, 10920}, {0, 10920}}}, {"kind", "shed"}, {"height", 2900},
                     {"pitch", 4}, {"eave", 600}, {"fall", {0, 1}}});
  ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "gable"}, {"height", 5600}, {"pitch", 4}, {"eave", 600}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  std::map<std::string, std::set<std::string>> names;  // sheet -> grid names
  for (std::size_t i = 0; i < set->names.size(); ++i)
    for (const draw::Item& item : set->sheets[i].items)
      if (item.kind == draw::Item::Kind::Text && item.pen == draw::Pen::GridLabel) names[set->names[i]].insert(item.text);
  const std::set<std::string>* ground = nullptr;
  const std::set<std::string>* upper = nullptr;
  for (const auto& [sheet, n] : names) {
    if (sheet.find("1FL 平面図") != std::string::npos) ground = &n;
    if (sheet.find("2FL 平面図") != std::string::npos) upper = &n;
  }
  ASSERT_TRUE(ground && upper);
  for (const char* y : {"Y8", "Y9", "Y10", "Y11", "Y12", "Y13"}) {
    EXPECT_TRUE(ground->count(y)) << y << " on the ground floor's plan";
    EXPECT_FALSE(upper->count(y)) << y << " (the ground floor's only) on the upper plan";
  }
  for (const char* y : {"Y1", "Y4", "Y7", "X1", "X9"}) EXPECT_TRUE(upper->count(y)) << y << " on the upper plan";
}

// A-13: an elevation marks each window and door seen in it with its 建具表 mark, also where an outside thing of the
// building stands before the wall lower down (a porch, a canopy): only what hides the opening hides its mark.
TEST_F(Draw3, TheElevationMarksTheOpeningsSeen) {
  house();
  const auto schedule = openingSchedule(m.document());
  std::set<std::string> south;
  for (const OpeningRow& r : schedule.rows)
    if (r.normal.Y() < -0.7) south.insert(r.mark);
  ASSERT_FALSE(south.empty());
  // As the drawing set draws its elevations: the heights (docs/296) and the road's slant of the height study (docs/317),
  // as 例題H's south elevation (its road side) has it.
  draw::ViewSpec spec = draw::elevationView(m.document(), 0);  // from the south
  spec.title = "南立面図";
  spec.paperScale = 100;
  spec.heightDims = true;
  spec.roadSlant = draw::ViewSpec::RoadSlant{0.0, 1.25, 4000.0, 0.0, 20000.0};
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  std::set<std::string> marked;
  for (const auto& b : view->bracingMarks) marked.insert(b.text);
  for (const std::string& mark : south) EXPECT_TRUE(marked.count(mark)) << mark;
}

// N-9: a floor plan's tiers of dimensions carry the dimensions only: a porch's 「上」 by its steps and the openings' marks
// are not put between the values of a tier (例題H A-08 「448 上 924」). (This small house does not crowd its porch as
// 例題H does: the test passes before the rule too; the example's sheet is where it was seen and checked, docs/lanes/draw3.md.)
TEST_F(Draw3, NoOtherWordsInTheTiersOfDimensions) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910, 910, 910, 910, 910}}, {"y_spacings", {910, 910, 910, 910, 910, 910}}});
  const json walls = ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2800}});
  opening(1365, 5460, 1000, {0, 1, 0}, 800, 2000, 0, "swing_single");
  opening(2730, 5460, 1000, {0, 1, 0}, 600, 600, 1400, "sliding_double");
  opening(4550, 5460, 1000, {0, 1, 0}, 1600, 1100, 900, "sliding_double");
  opening(6370, 5460, 1000, {0, 1, 0}, 600, 600, 1400, "sliding_double");
  ok("make_porch", {{"at", {1365, 5460}}, {"type", "canopy"}, {"width", 1365}, {"depth", 910}, {"top", -180}, {"ground", -450}, {"steps", 1}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  bool seen = false;
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    if (set->names[i].find("1FL 平面図") == std::string::npos) continue;
    const draw::Sheet& sheet = set->sheets[i];
    const gp_Vec2d o = originOn(sheet);
    // The tiers over the plan: the horizontal dimension lines over the walls' north face (and the porch's steps).
    double top = -1e300, bottom = 1e300, x0 = 1e300, x1 = -1e300;
    for (const draw::Item& item : sheet.items)
      if (item.pen == draw::Pen::Dimension && item.kind == draw::Item::Kind::Line && item.points.size() == 2 &&
          std::abs(item.points[0].Y() - item.points[1].Y()) < 1e-6 && std::abs(item.points[0].X() - item.points[1].X()) > 300 &&
          item.points[0].Y() > o.Y() + 5460 + 1300) {
        top = std::max(top, item.points[0].Y());
        bottom = std::min(bottom, item.points[0].Y());
        x0 = std::min({x0, item.points[0].X(), item.points[1].X()});
        x1 = std::max({x1, item.points[0].X(), item.points[1].X()});
      }
    ASSERT_LT(bottom, top) << "two tiers over the plan at least";
    for (const draw::Item& item : sheet.items) {
      if (item.kind != draw::Item::Kind::Text || item.pen == draw::Pen::Dimension || item.points.empty()) continue;
      const gp_Pnt2d& at = item.points.front();
      if (at.X() > x0 && at.X() < x1 && at.Y() > bottom && at.Y() < top) ADD_FAILURE() << "「" << item.text << "」 in the tiers at " << at.X() << ", " << at.Y() << " (tiers " << bottom << ".." << top << ", " << x0 << ".." << x1 << ")";
      seen = seen || item.text == "上";
    }
  }
  EXPECT_TRUE(seen) << "the porch's 「上」 on the plan";
  (void)walls;
}

// A-11: a small room's name (a トイレ full of its 便器 and its door's swing) is written in its room, over the thin lines
// there (which stop short of it), not far off in the margin on a long leader; a room too small for its name alone goes
// to the margin as before.
TEST_F(Draw3, ASmallRoomsNameIsInItsRoom) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910, 910, 910, 910, 910}}, {"y_spacings", {910, 910, 910, 910, 910, 910}}});
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2800}});
  // The トイレ: 1,365 × 1,820 in the middle of the north side, its door on the south.
  ok("create_wall", {{"points", {{3640, 5460}, {3640, 3640}, {5005, 3640}, {5005, 5460}}}, {"thickness", 105}, {"base", 0}, {"height", 2400},
                     {"type", "interior_board"}});
  opening(4320, 3640, 1000, {0, -1, 0}, 700, 2000, 0, "swing_single");
  ok("create_room", {{"at", {4320, 4550}}, {"name", "トイレ"}});
  // A 床の間 910 wide (too narrow for its name across): its name turned along it, in it.
  ok("create_wall", {{"points", {{910, 5460}, {910, 3640}, {0, 3640}}}, {"thickness", 105}, {"base", 0}, {"height", 2400}, {"type", "interior_board"}});
  ok("create_room", {{"at", {455, 4550}}, {"name", "床の間"}});
  ok("create_room", {{"at", {2730, 2730}}, {"name", "居間"}});
  ok("place_fixture", {{"product", "amage-tank"}, {"position", {4320, 4900, 0}}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  bool seen = false, seenAlcove = false;
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    if (set->names[i].find("1FL 平面図") == std::string::npos) continue;
    const gp_Vec2d o = originOn(set->sheets[i]);
    for (const draw::Item& item : set->sheets[i].items) {
      if (item.kind == draw::Item::Kind::Text && item.text.find("床の間") == 0 && !item.points.empty()) {
        const gp_Pnt2d at(item.points.front().X() - o.X(), item.points.front().Y() - o.Y());
        EXPECT_TRUE(at.X() > 0 && at.X() < 910 && at.Y() > 3640 && at.Y() < 5460) << "「" << item.text << "」 at " << at.X() << ", " << at.Y();
        EXPECT_NEAR(item.angle, 1.5707963267948966, 1e-9) << "turned along the narrow room";
        seenAlcove = true;
      }
      if (item.kind != draw::Item::Kind::Text || item.text.find("トイレ") != 0 || item.points.empty()) continue;
      seen = true;
      const gp_Pnt2d at(item.points.front().X() - o.X(), item.points.front().Y() - o.Y());
      EXPECT_TRUE(at.X() > 3640 && at.X() < 5005 && at.Y() > 3640 && at.Y() < 5460) << "「" << item.text << "」 at " << at.X() << ", " << at.Y();
    }
  }
  EXPECT_TRUE(seen);
  EXPECT_TRUE(seenAlcove);
}

// Not a test of the rules: looks at an example (SBR_DRAW3_EXAMPLE, a copy of a .sbr) and says why an elevation's opening
// is taken as not seen (what the ray from it towards the viewer meets).
TEST(Draw3Probe, WhyAnOpeningIsNotMarked) {
  const char* path = std::getenv("SBR_DRAW3_EXAMPLE");
  if (!path) GTEST_SKIP() << "SBR_DRAW3_EXAMPLE";
  Modeler m;
  ASSERT_TRUE(m.load(path));
  const Document& d = m.document();
  for (const OpeningRow& r : openingSchedule(d).rows) {
    if (r.inner || r.normal.Y() > -0.7) continue;
    const gp_Pnt middle(r.center.X(), r.center.Y(), r.bottom + r.height / 2);
    const gp_Dir viewer(0, -1, 0);
    const gp_Lin ray(middle.Translated(gp_Vec(viewer) * 20.0), viewer);
    std::cout << r.mark << " at " << r.center.X() << "," << r.center.Y() << "," << r.bottom << " host " << r.hostName << ":";
    for (const Object& o : d.objects()) {
      if (o.id == r.host || o.shape.IsNull() || !d.isVisible(o.id) || o.isContainer()) continue;
      Bnd_Box box = d.worldBounds(o);
      if (box.IsVoid()) continue;
      box.Enlarge(1.0);
      if (box.IsOut(ray)) continue;
      IntCurvesFace_ShapeIntersector hits;
      hits.Load(d.worldShape(o), 1e-7);
      hits.Perform(ray, 0.0, 1e7);
      if (hits.IsDone() && hits.NbPnt() > 0)
        std::cout << " [" << o.name << " kind=" << (o.attributes.count("kind") ? o.attributes.at("kind") : "") << "]";
    }
    std::cout << "\n";
  }
  // The plan of the ground floor (as the set: FL+1100): its cut patterns, and the frame members across the cut.
  const double fl = std::getenv("SBR_DRAW3_FL") ? std::atof(std::getenv("SBR_DRAW3_FL")) : 0.0;
  draw::ViewSpec spec = draw::planView(fl + 1100.0);
  spec.depth = 1500.0;
  spec.wallsBelow = fl;
  spec.paperScale = 100;
  const auto view = draw::makeView(d, spec);
  ASSERT_TRUE(view) << view.error();
  std::cout << "patterns:";
  for (int p : view->hatchPatterns) std::cout << " " << p;
  std::cout << "\nsymbols:";
  for (const auto& sy : view->symbols) std::cout << " " << sy;
  std::map<std::string, int> across;
  for (const Object& o : d.objects()) {
    if (o.shape.IsNull() || !o.attributes.count("frame_key")) continue;
    const Bnd_Box b = d.worldBounds(o);
    if (b.IsVoid()) continue;
    double x0, y0, z0, x1, y1, z1;
    b.Get(x0, y0, z0, x1, y1, z1);
    if (z0 < fl + 1100 && z1 > fl + 1100)
      ++across[(o.attributes.count("kind") ? o.attributes.at("kind") : "?") + (o.attributes.count("display_only") ? "(display)" : "") +
               (d.isVisible(o.id) ? "" : "(hidden)") + " tag=" + o.layer];
  }
  std::cout << "\nacross:";
  for (const auto& [k, n] : across) std::cout << " " << k << "x" << n;
  std::cout << "\n";
}
