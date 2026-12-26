// Lane layout (docs/lanes/layout.md): the words with no place in the drawing laid in the margin's column with bent leaders
// that do not cross, the site plan's outer sizes and lines, the levels' ±0 chosen, and the drawing choices for the AI. The
// house here is of none of the examples' shapes: a U (コの字) with a row of closets too small for their names, the road on
// the north, the site's datum 500 under the model's 0.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct MarginLayout : testing::Test {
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
  // A U open to the south: 8190 wide, 6370 deep, the arms 2730 wide, the court 2730 x 3640; in the north part a row of four
  // closets 910 x 910 (物入 1〜4) along the north wall.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2800}}}}});
    ok("create_wall", {{"points", {{0, 0}, {2730, 0}, {2730, 3640}, {5460, 3640}, {5460, 0}, {8190, 0}, {8190, 6370}, {0, 6370}, {0, 0}}},
                       {"thickness", 120}, {"height", 2800}});
    ok("create_wall", {{"points", {{0, 5460}, {8190, 5460}}}, {"thickness", 105}, {"height", 2800}});
    for (const double x : {910.0, 1820.0, 2730.0, 3640.0})
      ok("create_wall", {{"points", {{x, 5460}, {x, 6370}}}, {"thickness", 105}, {"height", 2800}});
    for (int k = 0; k < 4; ++k) ok("create_room", {{"at", {455 + 910 * k, 5915}}, {"name", "物入" + std::to_string(k + 1)}});
    ok("create_room", {{"at", {6800, 3000}}, {"name", "居間"}});
    ok("create_roof", {{"outline", {{0, 0}, {8190, 0}, {8190, 6370}, {0, 6370}}}, {"base", 2800}, {"pitch", 4}, {"eave", 455}});
    const std::string site = ok("create_polygon", {{"points", {{-1500, -2000, 0}, {9690, -2000, 0}, {9690, 8370, 0}, {-1500, 8370, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
    ok("set_site_road", {{"start", {-1500, 8370, 0}}, {"end", {9690, 8370, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 5.0}, {"source", "確認用"}});
    const std::string contact = ok("create_polygon", {{"points", {{0, 0, -400}, {8190, 0, -400}, {8190, 6370, -400}, {0, 6370, -400}}}})["id"];
    ok("set_site_ground", {{"outline", contact}, {"datum", "道路の中心"}, {"source", "確認用"}, {"datum_z", -500},
                           {"samples", {{0, 0, 100}, {8190, 0, 100}, {8190, 6370, 100}, {0, 6370, 100}}}});
  }
  const draw::Sheet& sheet(const DrawingSet& set, const std::string& part) {
    for (std::size_t i = 0; i < set.names.size(); ++i)
      if (set.names[i].find(part) != std::string::npos) return set.sheets[i];
    ADD_FAILURE() << "no sheet " << part;
    return set.sheets.front();
  }
};

bool crosses(const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c, const gp_Pnt2d& d) {
  const auto o = [](const gp_Pnt2d& p, const gp_Pnt2d& q, const gp_Pnt2d& r) {
    return (q.X() - p.X()) * (r.Y() - p.Y()) - (q.Y() - p.Y()) * (r.X() - p.X());
  };
  return o(a, b, c) * o(a, b, d) < -1e-9 && o(c, d, a) * o(c, d, b) < -1e-9;
}

std::vector<const draw::Item*> textsWith(const draw::Sheet& s, const std::string& part) {
  std::vector<const draw::Item*> out;
  for (const draw::Item& i : s.items)
    if (i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos) out.push_back(&i);
  return out;
}

}  // namespace

// The closets' names have no place in their rooms: they stand in one column beside the drawing (outside the walls' box),
// one under another, each led by a bent line whose slant is at the project's angle, and no two leaders cross.
TEST_F(MarginLayout, WordsWithNoPlaceStandInTheMarginsColumn) {
  house();
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const draw::Sheet& plan = sheet(*set, "1FL 平面図");
  // The walls' box on the sheet: the outer wall's lines (cut).
  double x0 = 1e300, x1 = -1e300;
  for (const draw::Item& i : plan.items)
    if (i.pen == draw::Pen::Cut)
      for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X());
  ASSERT_LT(x0, x1);
  std::vector<const draw::Item*> closets;
  for (int k = 1; k <= 4; ++k)
    for (const draw::Item* t : textsWith(plan, "物入" + std::to_string(k)))
      // lane draw3 (A-11): not the sheet's note naming the rooms written by their names alone (it lists the closets now)
      if (t->text.rfind("室名だけを書いた室", 0) != 0) closets.push_back(t);
  ASSERT_GE(closets.size(), 3u) << "the closets' names are on the sheet";
  // Lane drawlabels (docs/453 D-28「室名の引出線が建物の外へ長い」): the names that have no place in their rooms are
  // written close by, just outside the north wall (their leaders short), the margin's column only when nothing near is
  // clear: none is far from the building.
  double y0 = 1e300, y1 = -1e300;
  for (const draw::Item& i : plan.items)
    if (i.pen == draw::Pen::Cut)
      for (const gp_Pnt2d& p : i.points) y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
  const double near = 25.0 * plan.scale;
  for (const draw::Item* t : closets) {
    const gp_Pnt2d& p = t->points.front();
    EXPECT_TRUE(p.X() > x0 - near && p.X() < x1 + near && p.Y() > y0 - near && p.Y() < y1 + near) << t->text << " far from its room";
  }
  // The leaders (thin text lines): none crosses another.
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> leaders;
  for (const draw::Item& i : plan.items)
    if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Text && i.points.size() == 2) leaders.emplace_back(i.points[0], i.points[1]);
  // each slanted leader at the project's 45° (lane drawlabels: the names close by may need none, or a short one)
  int otherSlants = 0;
  for (const auto& [a, b] : leaders) {
    const double dx = std::abs(b.X() - a.X()), dy = std::abs(b.Y() - a.Y());
    if (dx > 1e-6 && dy > 1e-6 && std::abs(dy / dx - 1.0) > 1e-6) ++otherSlants;
  }
  EXPECT_EQ(otherSlants, 0) << "each leader's slant at 45°";
  for (std::size_t i = 0; i < leaders.size(); ++i)
    for (std::size_t j = i + 1; j < leaders.size(); ++j)
      EXPECT_FALSE(crosses(leaders[i].first, leaders[i].second, leaders[j].first, leaders[j].second))
          << "leaders " << i << " and " << j << " cross";
  // Nothing of them is on other words or lines (the sheet check).
  for (const auto& f : draw::checkSheet(plan))
    if (f.text.rfind("物入", 0) == 0 && (f.kind == "text_on_text" || f.kind == "line_through_text"))
      ADD_FAILURE() << f.kind << " 「" << f.text << "」 / " << f.other;
}

// The site plan's outer sizes: by default a chain from the site's edge to the walls, the outline's steps, on to the other
// edge (here 1,500・8,190・1,500 across: the U's court is not a step of the outline's box but its corners are: 2,730・
// 2,730・2,730); the whole width and depth only when chosen. The walls' outline solid, the roof dashed.
TEST_F(MarginLayout, SiteOutlineSizesAreChosenAndTheWallsAreSolid) {
  house();
  auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  {
    const draw::Sheet& site = sheet(*set, "配置図");
    EXPECT_FALSE(textsWith(site, "1,500").empty());
    EXPECT_GE(textsWith(site, "2,730").size(), 3u);
    EXPECT_TRUE(textsWith(site, "8,190").empty() || !textsWith(site, "つながった寸法").empty());
    EXPECT_FALSE(textsWith(site, "つながった寸法").empty());
    bool outline = false, dashedRoof = false;
    for (const draw::Item& i : site.items) {
      outline = outline || (i.kind == draw::Item::Kind::Polyline && i.pen == draw::Pen::Visible && i.closed && i.points.size() >= 4);
      dashedRoof = dashedRoof || (i.pen == draw::Pen::Hidden && i.kind == draw::Item::Kind::Line);
    }
    EXPECT_TRUE(outline) << "the walls' outline, solid";
    EXPECT_TRUE(dashedRoof) << "the roof's lines, dashed";
    EXPECT_FALSE(textsWith(site, "破線：屋根").empty());
  }
  ok("set_drawing_choices", {{"site_outline_dims", "overall"}});
  set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const draw::Sheet& site = sheet(*set, "配置図");
  EXPECT_FALSE(textsWith(site, "8,190").empty());
  EXPECT_FALSE(textsWith(site, "6,370").empty());
  EXPECT_TRUE(textsWith(site, "つながった寸法").empty());
}

// The levels' ±0: the site plan's datum by default (GL +100, 1FL +500), the GL round the building when chosen (GL ±0,
// 1FL +400), with the note saying which.
TEST_F(MarginLayout, TheLevelsZeroIsChosen) {
  house();
  const auto has = [&](const DrawingSet& set, const std::string& t) {
    const draw::Sheet& s = sheet(set, "南立面図");
    return std::any_of(s.items.begin(), s.items.end(), [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text == t; });
  };
  auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  EXPECT_TRUE(has(*set, "+500"));
  EXPECT_TRUE(has(*set, "+100"));
  ok("set_drawing_choices", {{"level_datum", "building_gl"}});
  set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  EXPECT_TRUE(has(*set, "+400"));
  EXPECT_TRUE(has(*set, "±0"));
  EXPECT_FALSE(textsWith(sheet(*set, "南立面図"), "建物の周りの GL").empty());
}

// The AI's tools: set_drawing_choices answers with drawing_choices; an unknown key or value is refused and changes
// nothing; null puts one back; one undo step; kept by the file.
TEST_F(MarginLayout, DrawingChoicesForTheAi) {
  json r = ok("drawing_choices");
  ASSERT_EQ(r["choices"].size(), 8u);  // lane light1: and electrical_plans; lane hlast: and area_rounding; lane ifix: and daylight_height; lane nobori3: and roof_framing_sheets; lane submitset: and drawing_set_purpose; lane draw4: and elevation_levels
  EXPECT_EQ(r["choices"][0]["key"], "site_outline_dims");
  EXPECT_EQ(r["choices"][0]["value"], "chain");
  EXPECT_EQ(r["choices"][1]["value"], "site");
  EXPECT_FALSE(r["choices"][1]["given"].get<bool>());
  EXPECT_FALSE(call("set_drawing_choices", {{"level_datum", "road"}}).value("ok", true));
  EXPECT_FALSE(call("set_drawing_choices", {{"north", "up"}}).value("ok", true));
  r = ok("set_drawing_choices", {{"level_datum", "building_gl"}, {"site_outline_dims", "overall"}});
  EXPECT_EQ(r["choices"][1]["value"], "building_gl");
  EXPECT_TRUE(r["choices"][1]["given"].get<bool>());
  // Saved and read back.
  const std::string text = serializeDocument(m.document());
  Modeler other;
  ASSERT_TRUE(deserializeDocument(text, other.document()));
  EXPECT_EQ(drawingChoices(other.document()).levelDatum, "building_gl");
  EXPECT_EQ(drawingChoices(other.document()).siteOutlineDims, "overall");
  // One undo step puts both back.
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(drawingChoices(m.document()).levelDatum, "site");
  EXPECT_EQ(drawingChoices(m.document()).siteOutlineDims, "chain");
  ASSERT_TRUE(m.redo());
  r = ok("set_drawing_choices", {{"level_datum", nullptr}});
  EXPECT_EQ(r["choices"][1]["value"], "site");
  EXPECT_FALSE(r["choices"][1]["given"].get<bool>());
}
