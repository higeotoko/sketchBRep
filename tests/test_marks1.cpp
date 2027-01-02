// Lane marks1 (docs/lanes/marks1.md): the materials' marks in the cuts, all from one place (MaterialMark.h).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "../src/core/src/FoundationSectionDraw.h"
#include "../src/core/src/MaterialMark.h"
#include "../src/core/src/SectionInk.h"
#include "sbr/OpeningSymbols.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using draw::Item;
using draw::MarkOf;
using draw::Pen;
using nlohmann::json;

namespace {
double toEdge(const std::vector<draw::MarkLoop>& loops, const gp_Pnt2d& p) {
  double best = 1e300;
  for (const auto& l : loops)
    for (std::size_t i = 0; i < l.size(); ++i) {
      const gp_Pnt2d &a = l[i], &b = l[(i + 1) % l.size()];
      const gp_Vec2d d(a, b);
      const double t = std::clamp(gp_Vec2d(a, p).Dot(d) / d.SquareMagnitude(), 0.0, 1.0);
      best = std::min(best, p.Distance(a.Translated(d * t)));
    }
  return best;
}
bool holds(const std::vector<draw::MarkLoop>& loops, const gp_Pnt2d& p) {
  bool in = false;
  for (const auto& l : loops)
    for (std::size_t i = 0, j = l.size() - 1; i < l.size(); j = i++)
      if ((l[i].Y() > p.Y()) != (l[j].Y() > p.Y()) && p.X() < (l[j].X() - l[i].X()) * (p.Y() - l[i].Y()) / (l[j].Y() - l[i].Y()) + l[i].X()) in = !in;
  return in;
}
gp_Pnt2d middle(const std::pair<gp_Pnt2d, gp_Pnt2d>& l) { return {(l.first.X() + l.second.X()) / 2, (l.first.Y() + l.second.Y()) / 2}; }
draw::MarkLoop box(double x0, double y0, double x1, double y1) { return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; }
}  // namespace

TEST(Marks1, ConcretesLinesRunFromEdgeToEdge) {
  // A stem on its slab, with a hole through the stem.
  const std::vector<draw::MarkLoop> part{{{-600, 0}, {600, 0}, {600, 150}, {75, 150}, {75, 600}, {-75, 600}, {-75, 150}, {-600, 150}}, box(-40, 300, 40, 380)};
  const auto lines = draw::materialMark(part, MarkOf::Concrete, 10);
  ASSERT_GT(lines.size(), 12u);
  std::vector<double> at;
  for (const auto& l : lines) {
    EXPECT_LT(toEdge(part, l.first), 1e-6);
    EXPECT_LT(toEdge(part, l.second), 1e-6);
    EXPECT_TRUE(holds(part, middle(l)));
    const gp_Vec2d d(l.first, l.second);
    EXPECT_NEAR(d.X(), d.Y(), 1e-6) << "45 degrees, up to the right";
    at.push_back((l.first.X() - l.first.Y()) / std::sqrt(2.0) / 10);  // paper mm, square to the lines
  }
  // In threes 0.8 apart, a group every 8 from the drawing's origin: a part beside it goes on in the same lines.
  for (const double c : at) {
    const double in = c - 8 * std::floor(c / 8 + 1e-9);
    EXPECT_LT(std::min({std::abs(in), std::abs(in - 0.8), std::abs(in - 1.6)}), 1e-6) << c;
  }
}

TEST(Marks1, ThinConcreteHasItsGroupsCloserAndASmallOneItsOwn) {
  EXPECT_GT(draw::materialMark({box(0, 0, 2000, 30)}, MarkOf::Concrete, 10).size(), draw::materialMark({box(0, 0, 2000, 60)}, MarkOf::Concrete, 10).size());
  EXPECT_FALSE(draw::materialMark({box(23, 0, 45, 22)}, MarkOf::Concrete, 10).empty());
  EXPECT_TRUE(draw::materialMark({box(0, 0, 1000, 50)}, MarkOf::PlainConcrete, 50).empty()) << "too thin on paper: its outline and name";
  EXPECT_FALSE(draw::materialMark({box(0, 0, 1000, 50)}, MarkOf::PlainConcrete, 10).empty());
}

TEST(Marks1, FibreIsOneZigzagFromFaceToFaceToTheEnds) {
  const auto wall = box(0, 0, 105, 2700);
  const auto lines = draw::materialMark({wall}, MarkOf::Fibre, 50);
  ASSERT_GT(lines.size(), 20u);
  double low = 1e300, high = -1e300;
  for (std::size_t k = 0; k < lines.size(); ++k) {
    if (k) EXPECT_TRUE(lines[k].first.IsEqual(lines[k - 1].second, 1e-6)) << "one line";
    for (const gp_Pnt2d& p : {lines[k].first, lines[k].second}) low = std::min(low, p.Y()), high = std::max(high, p.Y());
    if (k && k + 1 < lines.size()) EXPECT_NEAR(std::abs(lines[k].first.X() - lines[k].second.X()), 105, 1e-6);
  }
  EXPECT_NEAR(low, 0, 1e-6);
  EXPECT_NEAR(high, 2700, 1e-6);
}

TEST(Marks1, WhatIsLaidGoesOnRoundASlope) {
  const std::vector<gp_Pnt2d> under{{0, 0}, {500, 0}, {800, -300}, {1500, -300}};
  const auto band = draw::layerUnder(under, 60);
  ASSERT_EQ(band.size(), 8u);
  const auto lines = draw::layerMark(under, 60, MarkOf::Gravel, 10);
  int level = 0, sloped = 0, lower = 0;
  for (const auto& l : lines) {
    const double x = middle(l).X();
    ++(x < 480 ? level : x < 800 ? sloped : lower);
    EXPECT_TRUE(holds({band}, middle(l)));
  }
  EXPECT_GT(level, 5);
  EXPECT_GT(sloped, 5);
  EXPECT_GT(lower, 5);
}

TEST(Marks1, TheGroundsStrokesAreUnderItsLine) {
  const auto lines = draw::groundMark({{0, 0}, {1000, 0}}, 50);
  int right = 0, left = 0;
  for (const auto& l : lines) {
    EXPECT_NEAR(l.first.Y(), 0, 1e-9);
    EXPECT_GE(l.second.Y(), -100 - 1e-6);
    EXPECT_TRUE(l.second.X() > -1e-6 && l.second.X() < 1000 + 1e-6);
    ++(l.second.X() > l.first.X() ? right : left);
  }
  EXPECT_GE(right, 8);
  EXPECT_GE(left, 8);
}

TEST(Marks1, TheLegendsSampleIsTheDrawingsOwnMark) {
  for (const int pattern : draw::markPatterns()) {
    const MarkOf material = draw::markOfPattern(pattern);
    EXPECT_EQ(draw::patternOf(material), pattern);
    EXPECT_NE(std::string(draw::markName(material)), "");
    const auto sample = draw::markSample(material, 200, 100, 300, 140, 10);
    if (material == MarkOf::Ground) continue;
    const auto outline = std::find_if(sample.begin(), sample.end(), [](const Item& i) { return i.kind == Item::Kind::Polyline; });
    ASSERT_NE(outline, sample.end());
    const auto lines = draw::materialMark({outline->points}, material, 10);
    ASSERT_FALSE(lines.empty()) << pattern;
    ASSERT_EQ(sample.size(), lines.size() + 1);
    for (std::size_t k = 0; k < lines.size(); ++k) EXPECT_TRUE(sample[k].points[0].IsEqual(lines[k].first, 1e-9) && sample[k].pen == Pen::Hatch);
  }
}

TEST(Marks1, TheLegendsStructuralTimberHasNoRing) {
  draw::View view;
  view.spec = draw::sectionView(gp_Pnt(0, 0, 0), gp_Dir(0, -1, 0));
  Item i;
  i.kind = Item::Kind::Polyline, i.pen = Pen::Cut, i.closed = true, i.points = box(0, 0, 3000, 2000);
  view.items = {i};
  view.minU = view.minV = 0, view.maxU = 3000, view.maxV = 2000;
  view.hatchPatterns = {5, 7};
  draw::SheetSpec spec;
  spec.scale = 50;
  const auto sheet = draw::layoutSheet(view, spec);
  ASSERT_TRUE(sheet);
  int named = 0, marks = 0, rings = 0;
  for (const Item& item : sheet->items) {
    named += item.text == draw::markName(MarkOf::Timber) || item.text == draw::markName(MarkOf::Concrete);
    marks += item.pen == Pen::Hatch;
    rings += item.kind == Item::Kind::Arc && item.pen == Pen::Visible;
  }
  EXPECT_EQ(named, 2);
  EXPECT_GT(marks, 4);
  EXPECT_EQ(rings, 0);
}

TEST(Marks1, WhatIsInFrontAndTheWordsStopTheMarks) {
  draw::SectionInk ink(10);
  ink.hide(box(400, 40, 440, 80));  // a bar in front
  ink.words({200, 75}, "基礎");
  ink.body(box(0, 0, 1000, 150), MarkOf::Concrete);
  EXPECT_EQ(ink.patterns(), std::set<int>{7});
  for (const Item& i : ink.take()) {
    EXPECT_NE(i.kind, Item::Kind::Fill) << "nothing painted over";
    if (i.pen != Pen::Hatch) continue;
    const gp_Pnt2d m = middle({i.points[0], i.points[1]});
    EXPECT_FALSE(holds({box(400, 40, 440, 80)}, m));
    EXPECT_FALSE(holds({box(201, 65, 245, 85)}, m));
  }
}

// Its foot lies along the wall (the joints' figure from the side): across the stem its end is seen, a circle on the shaft's line,
// clear of the bars and their cover.
TEST(Marks1, TheSillsBoltIsDrawnToItsBentEnd) {
  draw::SectionInk ink(10);
  doc::drawAnchorBolt(ink, 0, {12, 100, 700}, 600);
  double out = 0, low = 1e300;
  bool foot = false;
  for (const Item& i : ink.take()) {
    if (i.pen != Pen::Visible) continue;
    double high = -1e300;
    for (const gp_Pnt2d& p : i.points) {
      low = std::min(low, p.Y()), high = std::max(high, p.Y());
      if (p.Y() < 590) out = std::max(out, std::abs(p.X()));
    }
    foot = foot || (i.closed && high < 112);
  }
  EXPECT_NEAR(low, 100, 1e-6);
  EXPECT_LE(out, 6 + 1e-6);
  EXPECT_TRUE(foot);
}

TEST(Marks1, ACutAtOneToFiftyIsMarkedAndAtOneToAHundredOnlyOutlined) {
  doc::Modeler m;
  api::CommandApi api{m};
  const auto call = [&](const std::string& name, const json& args) {
    const json r = json::parse(api.execute(json{{"command", name}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << name << ": " << r.dump();
    return r.value("result", json::object());
  };
  const std::string id = call("create_box", {{"origin", {0, 0, -300}}, {"width", 150}, {"depth", 3000}, {"height", 700}}).value("id", std::string());
  ASSERT_FALSE(id.empty());
  call("set_attribute", {{"ids", json::array({id})}, {"key", "kind"}, {"value", "foundation_stem"}});
  for (const double scale : {50.0, 100.0}) {
    draw::ViewSpec spec = draw::sectionView(gp_Pnt(0, 1500, 0), gp_Dir(0, -1, 0));
    spec.paperScale = spec.hatchScale = scale;
    spec.fill = true;
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view);
    int fills = 0, marks = 0;
    for (const Item& i : view->items) fills += i.kind == Item::Kind::Fill, marks += i.pen == Pen::Hatch;
    if (scale > 50) {
      EXPECT_EQ(marks, 0);
      EXPECT_EQ(fills, 1);
      EXPECT_TRUE(view->hatchPatterns.empty());
    } else {
      EXPECT_GT(marks, 5);
      EXPECT_EQ(fills, 0);
      EXPECT_EQ(view->hatchPatterns, std::set<int>{17});  // codereview17: no foundation tells its bars
    }
  }
}

namespace {
struct Marks1Model : testing::Test {
  doc::Modeler modeler;
  sbr::api::CommandApi api{modeler};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
};
// The closed squares `side` wide round `c`, and the rings of `r` there.
int squares(const std::vector<Item>& items, double side) {
  return static_cast<int>(std::count_if(items.begin(), items.end(), [&](const Item& i) {
    return i.kind == Item::Kind::Polyline && i.closed && i.points.size() == 4 && std::abs(i.points[0].Distance(i.points[1]) - side) < 1e-6 &&
           std::abs(i.points[1].Distance(i.points[2]) - side) < 1e-6;
  }));
}
int rings(const std::vector<Item>& items, double r) {
  return static_cast<int>(std::count_if(items.begin(), items.end(), [&](const Item& i) { return i.kind == Item::Kind::Arc && std::abs(i.radius - r) < 1e-6; }));
}
int texts(const std::vector<Item>& items, const std::string& words) {
  return static_cast<int>(std::count_if(items.begin(), items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == words; }));
}
}  // namespace

TEST(Marks1, EachPipeHasItsOwnLine) {
  const auto of = [](const char* system, double mm = 40) { return draw::pipeLine(draw::pipeStyle(system), {0, 0}, {mm * 50, 0}, 50); };
  EXPECT_EQ(draw::itemDashes(draw::pipeStyle("water")).size(), 4u) << "a chain line";
  EXPECT_TRUE(draw::itemDashes(draw::pipeStyle("hot_water")).empty()) << "unbroken";
  EXPECT_EQ(draw::itemDashes(draw::pipeStyle("vent")).size(), 2u);
  int strokes = 0;
  for (const Item& i : of("hot_water")) strokes += std::abs(i.points[0].X() - i.points[1].X()) < 1e-6 && std::abs(i.points[0].Distance(i.points[1]) - 1.6 * 50) < 1e-6;
  EXPECT_EQ(strokes, 3) << "one about every 12 mm";
  EXPECT_EQ(texts(of("vent"), "V"), 1);
  EXPECT_EQ(texts(of("gas"), "G"), 1);
  EXPECT_EQ(texts(of("service"), "M"), 1);
  EXPECT_EQ(of("vent", 5).size(), 1u) << "no room for its letter";
  // The line is open round the letter: nothing white is laid over it.
  for (const Item& i : of("gas"))
    if (i.kind == Item::Kind::Line) EXPECT_FALSE(i.points[0].X() < 800 && i.points[1].X() > 800);
}

TEST_F(Marks1Model, ABasinIsTheSameOnEverySheet) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ok("place_fixture", {{"product", "amage-tank"}, {"position", {600, 500, 0}}});
  const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {11000, -3000, 0}, {11000, 9000, 0}, {-3000, 9000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空"}});
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {-600, 300}}, {"name", "No.1"}}, {{"kind", "rain_basin"}, {"at", {500, 6500}}},
                                       {{"kind", "public_basin"}, {"at", {7800, -1500}}}, {{"kind", "downspout"}, {"at", {-200, 5400}}}}},
                           {"source", "架空（例題）"}});
  draw::ViewSpec spec = draw::sitePlanView();
  spec.paperScale = 100;
  const auto plan = draw::makeView(modeler.document(), spec);
  ASSERT_TRUE(plan) << plan.error();
  EXPECT_EQ(squares(plan->items, 320), 3);
  EXPECT_EQ(rings(plan->items, 160), 1) << "the 汚水ます's alone";
  EXPECT_EQ(rings(plan->items, 80), 1) << "the 竪樋";
  EXPECT_EQ(texts(plan->items, "公"), 1);
  for (const char* kind : {"sewage_basin", "rain_basin", "public_basin", "downspout"}) EXPECT_TRUE(plan->symbols.count("mep_mark:" + std::string(kind))) << kind;
  const auto system = doc::plumbingSystemView(modeler.document(), 1);
  EXPECT_EQ(squares(system.items, 3.2), 2) << "the 汚水ます and the 公共ます";
  EXPECT_EQ(rings(system.items, 1.6), 1);
  EXPECT_EQ(texts(system.items, "公"), 1);
  EXPECT_TRUE(std::none_of(system.items.begin(), system.items.end(), [](const Item& i) { return i.pen == Pen::Hidden; })) << "no pipe is a hidden line";
}

TEST_F(Marks1Model, AWallAtOneToAHundredIsItsTwoLines) {
  ok("create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"type", "exterior_siding"}, {"height", 2700}});
  draw::ViewSpec spec = draw::planView(1100);
  spec.fill = true;
  const auto lines = [&](double scale) {
    spec.hatchScale = spec.paperScale = scale;
    const auto v = draw::makeView(modeler.document(), spec);
    EXPECT_TRUE(v) << v.error();
    if (scale > 50) {
      EXPECT_TRUE(v->hatchPatterns.empty());
      EXPECT_TRUE(std::none_of(v->items.begin(), v->items.end(), [](const Item& i) { return i.kind == Item::Kind::Fill || i.pen == Pen::Hatch; }));
    }
    return std::count_if(v->items.begin(), v->items.end(), [](const Item& i) { return i.kind == Item::Kind::Line && std::abs(i.points[0].X() - i.points[1].X()) > 5000; });
  };
  const auto detail = lines(50), small = lines(100);
  EXPECT_EQ(small, 2);
  EXPECT_GT(detail, small);
}

TEST_F(Marks1Model, TheStairIsWalkedUpOnBothPlans) {
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 5600}});
  ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"top", 2900}, {"thickness", 24}});
  const std::string stair = ok("create_stair", {{"path", {{1000, 4500}, {4500, 4500}}}, {"rise", 2900}, {"width", 780}})["id"];
  ok("open_floor_for_stair", {{"stair", stair}});
  for (const double floor : {0.0, 2900.0}) {
    draw::ViewSpec spec = draw::planView(floor + 1100);
    spec.depth = 1500, spec.paperScale = 100;
    const auto v = draw::makeView(modeler.document(), spec);
    ASSERT_TRUE(v) << v.error();
    const auto ring = std::find_if(v->items.begin(), v->items.end(), [](const Item& i) { return i.kind == Item::Kind::Arc && std::abs(i.radius - 75) < 1e-6; });
    if (floor == 0.0) {
      ASSERT_NE(ring, v->items.end());
      EXPECT_NEAR(ring->centre.X(), 1000, 1.0) << "where it begins";
    } else {
      EXPECT_EQ(ring, v->items.end()) << "its foot is under this floor's boards";
    }
    // The head's two strokes run back from its tip, towards the foot.
    int head = 0;
    for (const Item& i : v->items)
      if (i.kind == Item::Kind::Line && std::abs(i.points[0].Distance(i.points[1]) - 200) < 1e-6 && std::abs(i.points[0].Y() - 4500) < 1.0) head += i.points[1].X() < i.points[0].X() - 100;
    EXPECT_EQ(head, 2) << floor;
    for (const auto& m : v->bracingMarks) EXPECT_NE(m.text, "下");
  }
}

TEST_F(Marks1Model, ASlidingPairHasNoArrows) {
  const std::string wall = ok("create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"thickness", 120}, {"height", 2700}})["ids"][0];
  ok("place_openings", {{"host", wall}, {"at", {2700, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
  draw::SymbolOptions o;
  o.z = 1100;
  EXPECT_EQ(draw::openingSymbols(modeler.document(), o).size(), 9u) << "two leaves and the short line where they meet";
}

TEST(Marks1, AFinishIsKnownByItsName) {
  for (const auto& [words, mark] : {std::pair{"モルタル塗り", MarkOf::Plaster}, std::pair{"漆喰", MarkOf::Plaster}, std::pair{"磁器質タイル", MarkOf::Tile}, std::pair{"フロアタイル", MarkOf::None},
                                    std::pair{"石膏ボード", MarkOf::None}, std::pair{"畳", MarkOf::Tatami}, std::pair{"FRP防水", MarkOf::Sheet}, std::pair{"防湿コンクリート", MarkOf::None},
                                    std::pair{"フローリング", MarkOf::TimberFinish}})
    EXPECT_EQ(draw::finishMarkOf(words), mark) << words;
  for (const MarkOf m : {MarkOf::Plaster, MarkOf::Tile, MarkOf::Tatami, MarkOf::Sheet, MarkOf::TimberFinish}) {
    EXPECT_FALSE(draw::materialMark({box(0, 0, 1000, 60)}, m, 10).empty()) << draw::markName(m);
    EXPECT_EQ(draw::markOfPattern(draw::patternOf(m)), m);
  }
}
