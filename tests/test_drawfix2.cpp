// Lane drawfix2 (docs/453 §4.2 D-8〜D-11, docs/lanes/drawfix2.md): how the plans, elevations and sections show the storeys,
// as rules that hold for any house (a small house of its own here, not an example's).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct DrawFix2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  json opening(double x, double y, double z, json normal, double w, double h, double sill, const std::string& type) {
    return ok("place_openings", {{"at", {x, y, z}}, {"face_normal", normal}, {"width", w}, {"height", h}, {"sill", sill},
                                 {"fitting", {{"type", type}}}});
  }
  // Two storeys (1FL 0, 2FL 2900), 7,280 × 5,460. The south wall of the ground floor: a door (sill 0), a window cut by the
  // plan (sill 900), a 腰高窓 over the cut (sill 1200) and a 高窓 (sill 1800); its north wall a 地窓 (sill 100, 600 high:
  // under the cut). The upper floor: a 腰高窓 (sill 1200) on the south.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 2900}, {"height", 2700}});
    opening(900, 0, 1000, {0, -1, 0}, 800, 2000, 0, "swing_single");
    opening(2400, 0, 1000, {0, -1, 0}, 1600, 1100, 900, "sliding_double");
    opening(4200, 0, 1500, {0, -1, 0}, 1200, 900, 1200, "sliding_double");
    opening(6200, 0, 2000, {0, -1, 0}, 800, 400, 1800, "window");
    opening(3640, 5460, 300, {0, 1, 0}, 1600, 600, 100, "sliding_double");
    opening(3640, 0, 4300, {0, -1, 0}, 1600, 900, 1200, "sliding_double");
  }
  // The drawing set's plan of a storey (as Schedules.cpp makes it).
  draw::ViewSpec plan(double floor) {
    draw::ViewSpec view = draw::planView(floor + 1100.0);
    view.depth = 1500.0;
    view.wallsBelow = floor;
    view.paperScale = 100;
    return view;
  }
};

std::map<std::string, int> marksOn(const draw::View& v) {
  std::map<std::string, int> out;
  for (const auto& b : v.bracingMarks) ++out[b.text];
  return out;
}

}  // namespace

// D-8: every opening of a storey is on its plan with its mark, as many as the door and window schedule has on that storey:
// those the cut (FL+1100) passes as before, the ones over it (腰高窓・高窓) and under it (地窓) in the hidden pen with a
// legend row of their own. The storey above's openings are not on the ground floor's plan.
TEST_F(DrawFix2, EveryOpeningOfTheStoreyIsOnItsPlan) {
  house();
  const auto schedule = openingSchedule(m.document());
  std::map<std::string, int> ground, upper;
  for (const OpeningRow& r : schedule.rows) ++(r.bottom < 2900 - 1 ? ground : upper)[r.mark];
  ASSERT_EQ(schedule.rows.size(), 6u);

  for (const auto& [floor, wanted] : {std::pair<double, std::map<std::string, int>*>{0.0, &ground}, {2900.0, &upper}}) {
    const auto view = draw::makeView(m.document(), plan(floor));
    ASSERT_TRUE(view) << view.error();
    const auto marks = marksOn(*view);
    for (const auto& [mark, n] : *wanted) EXPECT_EQ(marks.count(mark) ? marks.at(mark) : 0, n) << "FL " << floor << " mark " << mark;
    if (floor == 0.0)
      for (const auto& [mark, n] : upper)
        if (!ground.count(mark)) EXPECT_EQ(marks.count(mark), 0u) << "the upper floor's " << mark << " on the ground floor's plan";
    // The openings beyond the cut: lane draw3 (製図レビュー その3 N-1) drawn as the others, in the plan's pen with their
    // walls cut open (tests/test_draw3.cpp), no longer in the hidden pen with a legend row of their own. Ground floor: the
    // 腰高窓 (its glass lines), the 高窓 and the 地窓; upper floor: its 腰高窓.
    double xMin = 1e9, xMax = -1e9;
    for (const draw::Item& i : view->items) {
      EXPECT_TRUE(i.legend.find("切断位置より上・下の建具") == std::string::npos) << "FL " << floor;
      if (i.pen == draw::Pen::Visible && i.kind == draw::Item::Kind::Line && i.points.size() == 2 &&
          std::abs(i.points[0].Y() - i.points[1].Y()) < 1 && (std::abs(i.points[0].Y()) < 80 || std::abs(i.points[0].Y() - 5460) < 80))
        for (const auto& p : i.points) xMin = std::min(xMin, p.X()), xMax = std::max(xMax, p.X());
    }
    if (floor == 0.0) {
      EXPECT_LT(xMin, 3640 - 600 + 50) << "the 地窓 (x 2840..4440) and the 腰高窓 (x 3600..4800)";
      EXPECT_GT(xMax, 6200 + 400 - 50) << "the 高窓 (x 5800..6600)";
    }
  }
}

// A house with a 下屋 (lean-to) to the east, as the examples F and N have it: the ground floor 10,920 long, the upper storey
// over its west 7,280 with its floor (2FL 2900); the lean-to's shed roof drawn over the whole ground floor and cut by the
// storey above (its top against the upper wall at about 4,350, over the plan's cut at 4,000), the ground floor's walls
// fitted up to it.
void leanToHouse(DrawFix2& t) {
  t.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  t.ok("create_wall", {{"points", {{0, 0}, {10920, 0}, {10920, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
  t.ok("create_wall", {{"points", {{7280, 0}, {7280, 5460}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
  t.ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 2900}, {"height", 2700}});
  t.ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"top", 2900}, {"thickness", 24}});
  t.ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "gable"}, {"height", 5600}, {"pitch", 4}, {"eave", 600}});
  const std::string lean = t.ok("create_roof", {{"outline", {{0, 0}, {10920, 0}, {10920, 5460}, {0, 5460}}}, {"kind", "shed"}, {"height", 2900},
                                                {"pitch", 4}, {"eave", 600}, {"fall", {1, 0}}})["id"];
  t.ok("cut_roof_by_upper_storey", {{"id", lean}});
  t.ok("fit_walls_to_roof", {{"roof", lean}});
}

// D-9: the upper storey's plan does not cut the storey below where it has no floor: the lean-to's walls (fitted up past the
// cut) are not drawn, its roof is seen from above whole in thin lines (not the cut's pen) with its fall and pitch.
TEST_F(DrawFix2, UpperPlanSeesTheLeanToFromAbove) {
  leanToHouse(*this);
  const auto view = draw::makeView(m.document(), plan(2900));
  ASSERT_TRUE(view) << view.error();
  int cutEast = 0, seenEast = 0;
  for (const draw::Item& i : view->items) {
    if (i.points.empty()) continue;
    double x = -1e9;
    for (const auto& p : i.points) x = std::max(x, p.X());
    if (x < 7400) continue;  // the upper storey's east wall's face is at 7,340
    if (i.pen == draw::Pen::Cut) ++cutEast;
    if (i.pen == draw::Pen::Visible && i.kind == draw::Item::Kind::Line && x > 10920 + 300) ++seenEast;  // the eaves (11,520)
  }
  EXPECT_EQ(cutEast, 0) << "no cut of the ground floor's walls nor of the lean-to's roof on the upper plan";
  EXPECT_GT(seenEast, 0) << "the lean-to's roof seen from above";
  EXPECT_TRUE(std::any_of(view->bracingMarks.begin(), view->bracingMarks.end(), [](const auto& b) { return b.text == "勾配 4/10"; }));
  // The ground floor's plan as before: the lean-to's walls cut (and walls standing from the 土台 under the 1FL, as the frame's
  // walls do: the storey's own, not a storey below's).
  {
    // The ground floor's boards between the walls (their centres outside it), 180 over the walls' foot.
    ok("create_slab", {{"outline", {{60, 60}, {10860, 60}, {10860, 5400}, {60, 5400}}}, {"top", 180}, {"thickness", 24}});
    draw::ViewSpec raised = plan(180);
    const auto view = draw::makeView(m.document(), raised);
    ASSERT_TRUE(view);
    EXPECT_TRUE(std::any_of(view->items.begin(), view->items.end(), [](const draw::Item& i) {
      return i.pen == draw::Pen::Cut && !i.points.empty() && i.points[0].X() > 10800;
    })) << "walls from 180 under the floor are cut on its plan";
  }
  const auto ground = draw::makeView(m.document(), plan(0));
  ASSERT_TRUE(ground);
  EXPECT_TRUE(std::any_of(ground->items.begin(), ground->items.end(), [](const draw::Item& i) {
    return i.pen == draw::Pen::Cut && !i.points.empty() && i.points[0].X() > 10800;
  }));
}

// D-9: the east elevation draws where the lean-to's roofing runs into the upper storey's wall, across the wall (two bodies
// meeting make no edge of either, so it was drawn only past the wall's ends), and the upper wall's foot stays hidden.
TEST_F(DrawFix2, ElevationDrawsWhereTheLeanToMeetsTheWall) {
  leanToHouse(*this);
  draw::ViewSpec spec = draw::elevationView(m.document(), 1);  // from the east
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  double covered = 0;
  bool foot = false;
  for (const draw::Item& i : view->items) {
    if (i.kind != draw::Item::Kind::Line || i.points.size() != 2 || i.pen != draw::Pen::Visible) continue;
    const auto &a = i.points[0], &b = i.points[1];
    if (std::abs(a.Y() - b.Y()) > 1.0) continue;
    if (a.Y() > 3900 && a.Y() < 4500) covered += std::max(0.0, std::min(std::max(a.X(), b.X()), 2000.0) - std::max(std::min(a.X(), b.X()), -2000.0));
    if (std::abs(a.Y() - 2900) < 1.0 && std::abs(a.X() - b.X()) > 1000) foot = true;
  }
  EXPECT_GT(covered, 3900) << "the meeting line across the middle of the wall";
  EXPECT_FALSE(foot) << "the upper wall's foot is behind the lean-to's roof";
}

// D-10: one stair, the same on both storeys' plans: the storey it starts on draws it up to the break line and past it (over
// the cut) in the hidden pen, to its top, as the storey above draws it whole; its 「上」 stays by it.
TEST_F(DrawFix2, StairIsTheSameOnBothPlans) {
  house();
  ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"top", 2900}, {"thickness", 24}});
  const std::string stair = ok("create_stair", {{"path", {{1000, 4500}, {4500, 4500}}}, {"rise", 2900}, {"width", 780}})["id"];
  call("open_floor_for_stair", {{"id", stair}});
  const auto ground = draw::makeView(m.document(), plan(0));
  ASSERT_TRUE(ground) << ground.error();
  double over = -1e9;
  for (const draw::Item& i : ground->items)
    if (i.legend == "切断位置より上の階段") {
      EXPECT_EQ(i.pen, draw::Pen::Hidden);
      for (const auto& p : i.points) over = std::max(over, p.X());
    }
  EXPECT_NEAR(over, 4500, 30) << "the stair over the cut drawn to its top (x 4,500)";
  bool up = false;
  for (const auto& b : ground->bracingMarks)
    if (b.text == "上") {
      up = true;
      EXPECT_TRUE(b.within && b.nearOnly);
      EXPECT_LE(b.lo.X(), 1000 - 500);
      EXPECT_GE(b.hi.X(), 4500 + 500);
      EXPECT_LE(b.lo.Y(), 4500 - 390 - 500);
      EXPECT_GE(b.hi.Y(), 4500 + 390 + 500);
    }
  EXPECT_TRUE(up);
  // The storey above: the same stair (no part of it over its cut), its 「下」.
  const auto upper = draw::makeView(m.document(), plan(2900));
  ASSERT_TRUE(upper);
  EXPECT_TRUE(std::none_of(upper->items.begin(), upper->items.end(), [](const draw::Item& i) { return i.legend == "切断位置より上の階段"; }));
}

// D-11: the 矩計図 takes the 軒高 and the 軒の出 as the elevations do: the 軒高 to the eave beam's top over its wall (令2条1項7号,
// as lane nobori6 records it), not where a roof raised over it bears; the 軒の出 from the wall's centre line (the roof's
// outline on the walls' lines, eaves 600: 600, not 540 from the outer face). The elevation says how they are taken.
TEST_F(DrawFix2, KanabakariTakesHeightsAndOverhangsAsTheElevations) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
  opening(3640, 0, 1000, {0, -1, 0}, 1600, 1100, 900, "sliding_double");
  ok("create_roof", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"kind", "gable"}, {"height", 3100}, {"pitch", 4}, {"eave", 600}});
  // An eave beam (軒桁) over each long wall, its top at 2,800 (the roof stands raised over it).
  for (const double y : {0.0, 5460.0}) {
    const std::string beam = ok("create_box", {{"origin", {-60, y - 60, 2560}}, {"width", 7400}, {"depth", 120}, {"height", 240}})["id"];
    ok("set_attribute", {{"ids", {beam}}, {"key", "kind"}, {"value", "eave_beam"}});
  }
  const auto drawings = kanabakariDrawings(m.document());
  ASSERT_FALSE(drawings.empty());
  const auto& k = drawings.front();
  std::string eave, overhang;
  for (const auto& d : k.view.dimensions)
    if (d.text.rfind("軒高 ", 0) == 0) eave = d.text;
  for (const auto& row : k.table.rows)
    if (!row.empty() && row[0] == "軒の出") overhang = row[1] + " " + row[3];
  EXPECT_EQ(eave, "軒高 3,250") << "2,800 over GL -450 (the beam's top), not the wall's top where the roof bears";
  EXPECT_EQ(overhang, "600 外壁の通り芯（屋根が載る線）から");
  // The south elevation: the same 軒の高さ and the words how the heights and overhangs are taken.
  draw::ViewSpec spec = draw::elevationView(m.document(), 0);
  spec.heightDims = true;
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  bool same = false, words = false;
  for (const auto& d : view->dimensions) same |= d.text == "軒の高さ 3,250";
  for (const auto& n : view->calculationNotes) words |= n.find("軒の高さは軒桁の上端（令2条1項7号）、軒の出は壁芯から") != std::string::npos;
  EXPECT_TRUE(same);
  EXPECT_TRUE(words);
}

// Lane drawreview5 (例題K): a roof that is not a rectangle: the 矩計図 through the recessed south wall reads that wall's 軒の出
// (600), not the gable wing's けらば (450) further out; the one through the wing's own wall says けらばの出.
TEST_F(DrawFix2, KanabakariReadsTheRoofOverItsOwnWall) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  const json plan = {{0, 0}, {3640, 0}, {3640, 3640}, {7280, 3640}, {7280, 10010}, {0, 10010}};
  json line = plan;
  line.push_back(plan[0]);
  const json walls = ok("create_wall", {{"points", line}, {"thickness", 120}, {"base", 0}, {"height", 2900}})["ids"];
  ok("create_roof", {{"outline", plan}, {"kind", "gable"}, {"height", 2900}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {0, 3}}});
  const auto southAt = [&](double y) {
    for (const auto& id : walls) {
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(*m.document().find(id.get<std::string>())).Get(x0, y0, z0, x1, y1, z1);
      if (x1 - x0 > 2000 && std::abs((y0 + y1) / 2 - y) < 10) return id.get<std::string>();
    }
    return std::string();
  };
  opening(1000, 0, 1000, {0, -1, 0}, 800, 1100, 900, "sliding_double");  // off the ridge over the middle
  ok("set_detail_drawings", {{"kanabakari_walls", {southAt(3640), southAt(0)}}});
  const auto drawings = kanabakariDrawings(m.document());
  ASSERT_EQ(drawings.size(), 2u);
  const auto cell = [](const KanabakariDrawing& d, const std::string& part) {
    for (const auto& row : d.table.rows)
      if (!row.empty() && row[0] == part) return row[1];
    return std::string();
  };
  EXPECT_EQ(cell(drawings[0], "軒の出"), "600");
  EXPECT_EQ(cell(drawings[0], "けらばの出"), "");
  EXPECT_TRUE(std::any_of(drawings[0].view.dimensions.begin(), drawings[0].view.dimensions.end(), [](const auto& d) { return d.text == "600"; }));
  EXPECT_EQ(cell(drawings[1], "けらばの出"), "450");
  EXPECT_EQ(cell(drawings[1], "軒の出"), "");
}

// The marks reach the drawing set's sheet (the stair's 「上」 kept by its stair does not take the openings' marks away).
TEST_F(DrawFix2, MarksAreOnTheSheetWithAStair) {
  house();
  ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"top", 2900}, {"thickness", 24}});
  const std::string stair = ok("create_stair", {{"path", {{1000, 4500}, {4500, 4500}}}, {"rise", 2900}, {"width", 780}})["id"];
  call("open_floor_for_stair", {{"id", stair}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    if (set->names[i].find("1FL 平面図") == std::string::npos) continue;
    std::map<std::string, int> texts;
    for (const draw::Item& item : set->sheets[i].items)
      if (item.kind == draw::Item::Kind::Text) ++texts[item.text];
    std::string all;
    for (const auto& [t, n] : texts) all += t + "×" + std::to_string(n) + " ";
    const auto schedule = openingSchedule(m.document());
    for (const OpeningRow& r : schedule.rows)
      if (r.bottom < 2900 - 1) EXPECT_GT(texts[r.mark], 0) << r.mark << " | " << all;
    EXPECT_GT(texts["上"], 0) << all;
  }
}
