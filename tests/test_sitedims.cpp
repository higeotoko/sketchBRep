// Lane sitedims (docs/lanes/sitedims.md, docs/406 その 24): the site plan's dimensions on tiers by kind, their values kept
// on their own tier's side of the site's edge, taken out on a leader where they cannot sit over their lines. The sites here
// are of none of the examples' shapes: a flag lot (旗竿) with its pole to the road, a corner site with roads on the north and
// the west, and an irregular five-sided site with the road on a slant side; the house an L of two storeys.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct SiteDims : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // An L: 9100 x 4550 below, 6370 x 7280 on the west; the upper storey over the west part; a gable and a lean-to.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3300}}}}});
    ok("create_wall", {{"points", {{0, 0}, {9100, 0}, {9100, 4550}, {6370, 4550}, {6370, 7280}, {0, 7280}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 500},
                       {"height", 2800}});
    ok("create_wall", {{"points", {{0, 3640}, {6370, 3640}}}, {"type", "interior_board"}, {"base", 500}, {"height", 2800}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 7280}, {0, 7280}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 3300}, {"height", 2700}});
    ok("create_roof", {{"outline", {{0, 0}, {6370, 0}, {6370, 7280}, {0, 7280}}}, {"kind", "gable"}, {"height", 6000}, {"pitch", 4},
                       {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    ok("create_roof", {{"outline", {{6370, 0}, {9100, 0}, {9100, 4550}, {6370, 4550}}}, {"kind", "shed"}, {"height", 3300}, {"pitch", 4},
                       {"eave", 600}, {"fall", {1, 0}}});
    ok("create_room", {{"at", {3000, 1800}}, {"base", 500}, {"name", "LDK"}});
  }
  // `roads`: each {x0, y0, x1, y1}, the first the 前面道路.
  void site(const std::vector<std::array<double, 2>>& points, const std::vector<std::array<double, 4>>& roads) {
    json pts = json::array();
    for (const auto& p : points) pts.push_back({p[0], p[1], 0});
    const std::string id = ok("create_polygon", {{"points", pts}})["id"];
    ok("set_site_boundary", {{"outline", id}, {"source", "確認用"}});
    for (std::size_t i = 0; i < roads.size(); ++i) {
      json a{{"start", {roads[i][0], roads[i][1], 0}}, {"end", {roads[i][2], roads[i][3], 0}},
             {"kind", "法42条1項1号道路"}, {"width_m", 4.5}, {"source", "確認用"}};
      if (i > 0) a["another"] = true;
      ok("set_site_road", a);
    }
  }
  draw::Sheet sitePlan() {
    auto set = drawingSet(m.document(), DrawingSetSpec{});
    EXPECT_TRUE(set) << set.error();
    for (std::size_t i = 0; set && i < set->names.size(); ++i)
      if (set->names[i].find("配置図") != std::string::npos) return set->sheets[i];
    ADD_FAILURE() << "no site plan";
    return {};
  }
};

bool figure(const std::string& t) {
  return !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return (c >= '0' && c <= '9') || c == ','; });
}

// Every dimension's value on the site plan clear of every line and word (the sheet check's words).
void expectValuesClear(const draw::Sheet& s) {
  for (const auto& f : draw::checkSheet(s))
    if (f.kind == "line_through_text" || f.kind == "text_on_text")
      EXPECT_FALSE(figure(f.text) || figure(f.other)) << f.kind << " " << f.text << " / " << f.other;
}

}  // namespace

TEST_F(SiteDims, FlagLotValuesStayOnTheirTiers) {
  house();
  site({{-1500, -1500}, {1000, -1500}, {1000, -16000}, {3500, -16000}, {3500, -1500}, {10800, -1500}, {10800, 9000}, {-1500, 9000}},
       {{1000, -16000, 3500, -16000}});
  expectValuesClear(sitePlan());
}

TEST_F(SiteDims, CornerSiteValuesStayOnTheirTiers) {
  house();
  site({{-2000, -1200}, {11000, -1200}, {11000, 9500}, {-2000, 9500}}, {{11000, 9500, -2000, 9500}, {-2000, 9500, -2000, -1200}});
  expectValuesClear(sitePlan());
}

// The road on the slant south side: the outer sizes (6,370 and 2,730 of the L) stand beyond the north, not across the road.
TEST_F(SiteDims, IrregularSiteKeepsTheOuterSizesOffTheRoad) {
  house();
  site({{-2500, -3500}, {11500, -1800}, {13000, 7800}, {4000, 11000}, {-3000, 8200}}, {{-2500, -3500, 11500, -1800}});
  const draw::Sheet s = sitePlan();
  expectValuesClear(s);
  double top = -1e300;
  for (const draw::Item& i : s.items)
    if (i.pen == draw::Pen::Boundary)
      for (const gp_Pnt2d& p : i.points) top = std::max(top, p.Y());
  int beyondNorth = 0;
  for (const draw::Item& i : s.items)
    if (i.kind == draw::Item::Kind::Text && i.text == "6,370" && !i.points.empty() && i.points.front().Y() > top) ++beyondNorth;
  EXPECT_GE(beyondNorth, 1) << "the chain on the north, the side that is not the road's";
}

// The tiers on the view: the distances and a road's side inside the site (+1), the sides' lengths and the outer sizes
// outside it (-1), and the site's outline given.
TEST_F(SiteDims, DimensionsCarryTheirTier) {
  house();
  site({{-2000, -1200}, {11000, -1200}, {11000, 9500}, {-2000, 9500}}, {{11000, 9500, -2000, 9500}});
  draw::ViewSpec spec = draw::sitePlanView();
  spec.paperScale = 200;
  auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  EXPECT_EQ(view->dimensionZone.size(), 4u);
  EXPECT_FALSE(view->dimensionKeepOut.empty());
  int inside = 0, outside = 0;
  for (const draw::DimensionMark& d : view->dimensions) inside += d.keep > 0, outside += d.keep < 0;
  // Lane siteplan1: the distances to the walls are in the outer chains, once (they were inside the site too).
  EXPECT_GE(inside, 1) << "the road's side";
  EXPECT_GE(outside, 5) << "three sides' lengths and the outer sizes";
}
