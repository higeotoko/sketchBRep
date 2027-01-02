// Lane draftfix (docs/lanes/draftfix.md): the drafting review's high findings (製図レビュー A-1〜A-6, B-1・B-2), as rules of
// the drawings for any house:
// - a floor plan has the three tiers of dimensions on its sides (openings, grid spans, whole), of its own storey;
// - its grid lines and an elevation's stop a set length past the building (not over the whole paper);
// - an elevation's whole width is under it, by the ground, not over the roof;
// - the outline's coverage and floor area ratios: the plan's beside the designated one.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct DraftFix : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // A house 5,460 x 3,640 on a grid of 910 (X1..X7, Y1..Y5); a window 1,690 wide in the south wall.
  void house(double height = 2700) {
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910, 910, 910}}, {"y_spacings", {910, 910, 910, 910}}});
    const json walls = ok("create_wall", {{"points", json::array({{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}})},
                                          {"thickness", 120}, {"height", height}});
    ok("place_openings", {{"host", walls["ids"][0]}, {"face_normal", {0, -1, 0}}, {"at", {2275, -60, 900}}, {"width", 1690},
                          {"height", 1100}, {"sill", 900}});
  }
  static draw::Sheet laid(const draw::View& view) {
    draw::SheetSpec spec;
    spec.scale = 100;
    auto sheet = draw::layoutSheet(view, spec);
    EXPECT_TRUE(sheet) << sheet.error();
    return sheet ? *sheet : draw::Sheet{};
  }
  // The words of a pen on the sheet.
  static std::vector<const draw::Item*> words(const draw::Sheet& sheet, draw::Pen pen, const std::string& text) {
    std::vector<const draw::Item*> out;
    for (const draw::Item& i : sheet.items)
      if (i.kind == draw::Item::Kind::Text && i.pen == pen && i.text == text) out.push_back(&i);
    return out;
  }
};
}  // namespace

TEST_F(DraftFix, AFloorPlanHasThreeTiersAndItsGridLinesStopByTheBuilding) {
  house();
  draw::ViewSpec spec = draw::planView(1100);
  spec.title = "1FL 平面図";
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  EXPECT_TRUE(view->floorPlan);
  ASSERT_FALSE(view->outerOpenings.empty());
  const draw::Sheet sheet = laid(*view);
  // The openings' tier: the window's width and the lengths from the grid lines to it.
  EXPECT_FALSE(words(sheet, draw::Pen::Dimension, "1,690").empty());
  // The whole on two sides each way; the spans on all four sides (6 + 6 on X, 4 + 4 on Y).
  EXPECT_EQ(words(sheet, draw::Pen::Dimension, "5,460").size(), 2u);
  EXPECT_EQ(words(sheet, draw::Pen::Dimension, "3,640").size(), 2u);
  // Under the plan, three rows of dimension lines one below another (openings, spans, whole).
  double wallBottom = 1e300;
  for (const draw::Item& i : sheet.items)
    if (i.pen == draw::Pen::Cut)
      for (const gp_Pnt2d& p : i.points) wallBottom = std::min(wallBottom, p.Y());
  std::set<long> rows;
  for (const draw::Item& i : sheet.items)
    if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Dimension && i.points.size() == 2 &&
        std::abs(i.points[0].Y() - i.points[1].Y()) < 1e-6 && std::abs(i.points[0].X() - i.points[1].X()) > 300.0 &&
        i.points[0].Y() < wallBottom)
      rows.insert(std::lround(i.points[0].Y() * 10));
  EXPECT_EQ(rows.size(), 3u);
  // The grid lines: from the bubbles under the three tiers to past the two tiers over the plan (36.4 mm + the walls
  // + 18 mm + 15.5 mm; the sheet's units are the model's mm, 100 to a paper mm at 1:100), not across the paper.
  // (A line is in pieces where it stops short of words: its reach is from its lowest piece to its highest.)
  std::map<long, std::pair<double, double>> reach;
  for (const draw::Item& i : sheet.items)
    if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Grid && i.points.size() == 2 &&
        std::abs(i.points[0].X() - i.points[1].X()) < 1e-6) {
      auto [it, made] = reach.try_emplace(std::lround(i.points[0].X()), 1e300, -1e300);
      it->second.first = std::min({it->second.first, i.points[0].Y(), i.points[1].Y()});
      it->second.second = std::max({it->second.second, i.points[0].Y(), i.points[1].Y()});
    }
  EXPECT_EQ(reach.size(), 7u);
  for (const auto& [x, r] : reach) {
    EXPECT_GT(r.second - r.first, 6000.0);
    EXPECT_LT(r.second - r.first, 7500.0);
  }
}

TEST_F(DraftFix, AnUpperStoreyIsDimensionedAsItIsNotAsTheStoreyUnderIt) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  house(2700);
  // The upper storey over X4..X7 only (2,730 x 3,640).
  ok("create_wall", {{"points", json::array({{2730, 0}, {5460, 0}, {5460, 3640}, {2730, 3640}, {2730, 0}})}, {"thickness", 120},
                     {"height", 2700}, {"base", 3000}});
  draw::ViewSpec spec = draw::planView(4100);
  spec.depth = 1000;
  spec.title = "2FL 平面図";
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  const draw::Sheet sheet = laid(*view);
  EXPECT_EQ(words(sheet, draw::Pen::Dimension, "2,730").size(), 2u);  // its whole, under and over it
  EXPECT_TRUE(words(sheet, draw::Pen::Dimension, "5,460").empty());   // not the storey under it
  EXPECT_EQ(words(sheet, draw::Pen::Dimension, "910").size(), 3u * 2u + 4u * 2u);  // X4..X7 and Y1..Y5, both sides
}

TEST_F(DraftFix, AnElevationsGridLinesStopOverTheRoofAndItsWholeIsUnderIt) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}}}});
  house(6000);
  const auto view = draw::makeView(m.document(), draw::elevationView(m.document(), 0));
  ASSERT_TRUE(view) << view.error();
  EXPECT_FALSE(view->floorPlan);
  const draw::Sheet sheet = laid(*view);
  double top = -1e300;
  for (const draw::Item& i : sheet.items)
    if (i.kind != draw::Item::Kind::Text && (i.pen == draw::Pen::Visible || i.pen == draw::Pen::Cut))
      for (const gp_Pnt2d& p : i.points) top = std::max(top, p.Y());
  for (const draw::Item& i : sheet.items)
    if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Grid && i.points.size() == 2)
      EXPECT_LE(std::max(i.points[0].Y(), i.points[1].Y()), top + 400.0 + 1e-6);  // 4 mm on paper over the building at most
  const auto whole = words(sheet, draw::Pen::Dimension, "5,460");
  const auto spans = words(sheet, draw::Pen::Dimension, "910");
  ASSERT_EQ(whole.size(), 1u);
  ASSERT_FALSE(spans.empty());
  for (const draw::Item* s : spans) EXPECT_LT(whole.front()->points.front().Y(), s->points.front().Y());  // under the spans
}

TEST_F(DraftFix, TheOutlineGivesThePlansRatioBesideTheDesignatedOne) {
  house();
  const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {8000, -2000, 0}, {8000, 6000, 0}, {-2000, 6000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  const auto cell = [&](const std::string& item, std::size_t column) {
    for (const auto& r : scheduleTable(m.document(), 10).rows)
      if (!r.empty() && r[0] == item) return r.at(column);
    return std::string("(no row)");
  };
  const std::string row = "建蔽率／容積率（計画と指定）";
  EXPECT_NE(cell(row, 1).find("（指定 未入力）"), std::string::npos) << cell(row, 1);
  EXPECT_NE(cell(row, 2).find("計画概要に入れる"), std::string::npos);  // lane persona4 (U-05): the place, not the AI's tool (it was 「（set_project_outline）」)
  ok("set_project_outline", {{"items", {{"designated_coverage", "60"}, {"designated_far", "200"}}}});
  EXPECT_NE(cell(row, 1).find("60 %"), std::string::npos) << cell(row, 1);
  EXPECT_NE(cell(row, 1).find("200 %"), std::string::npos);
  EXPECT_EQ(cell(row, 1).find("未入力"), std::string::npos);
  EXPECT_EQ(cell(row, 2).find("未入力"), std::string::npos);
}
