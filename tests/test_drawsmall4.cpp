// Lane drawsmall4 (docs/lanes/drawsmall4.md): what a reader of the sheets could take for something else, each on a house of the
// test's own.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include <Bnd_Box.hxx>

#include "../src/core/src/FoundationSectionDraw.h"  // lane plainelev1
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;

struct DrawSmall4 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  static bool has(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  std::array<double, 6> box(const std::string& id) const {
    std::array<double, 6> a{};
    m.document().worldBounds(*m.document().find(id)).Get(a[0], a[1], a[2], a[3], a[4], a[5]);
    return a;
  }
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  }
  std::string site(double x0, double y0, double x1, double y1, double z = 0) {
    const std::string id = ok("create_polygon", {{"points", {{x0, y0, z}, {x1, y0, z}, {x1, y1, z}, {x0, y1, z}}}})["id"];
    ok("set_site_boundary", {{"outline", id}, {"source", "架空の測量図"}});
    return id;
  }
  // The house over a floor let down (X4–X6), the foundation dug down as much or not; the 矩計図 through its east wall.
  KanabakariDrawing dugHouse(const json& dig, bool works) {
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false},
                                         {"expected_revision", m.history().revision()}});
    double fl = 0;
    for (const auto& l : m.levels())
      if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
    ok("create_wall", {{"points", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}, {0, 0}})}, {"type", "exterior_siding"}, {"height", 2700}, {"base", fl}});
    ok("create_slab", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"top", fl}, {"thickness", 24}});
    ok("create_room", {{"at", {M, M}}, {"base", fl}, {"name", "LIVING"}});
    const std::string sunk = ok("divide_room", {{"points", json::array({{4 * M, 0}, {4 * M, 4 * M}})}, {"base", fl}, {"name", "PIT"}, {"at", {5 * M, 2 * M}}}).at("room");
    ok("set_room_finish", {{"id", sunk}, {"ceiling_height", 2400}});
    ok("generate_foundation", {{"inputs", {{"type", "mat"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    json args{{"room", sunk}, {"drop", 250}};
    if (!dig.is_null()) args["dig"] = dig;
    ok("lower_floor", args);
    std::string east;
    for (const auto& o : m.document().objects())
      if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall")
        if (const auto b = box(o.id); b[0] > 6 * M - 300 && b[4] - b[1] > 2 * M) east = o.id;
    ok("set_detail_drawings", {{"kanabakari_walls", {east}}});
    const auto drawings = kanabakariDrawings(m.document(), "A3", works);
    EXPECT_EQ(drawings.size(), 1u);
    return drawings.empty() ? KanabakariDrawing{} : drawings.front();
  }
  static std::string members(const KanabakariDrawing& d) {
    std::string out;
    for (const auto& i : d.view.members) out += i.text + "\n";
    for (const auto& i : d.view.items)  // lane plainelev1: the layers' and the foundation's words are a list beside the drawing
      if (i.kind == draw::Item::Kind::Text) out += i.text + "\n";
    return out;
  }
  std::string sitePlan() {
    DrawingSetSpec spec;
    const auto made = drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    std::string out;
    for (std::size_t i = 0; made && i < made->names.size(); ++i)
      if (has(made->names[i], "配置図") && !has(made->names[i], "耐力壁"))
        for (const auto& t : made->sheets[i].items)
          if (t.kind == draw::Item::Kind::Text) out += t.text + "\n";
    return out;
  }
};
}  // namespace

// 例題E・N 北立面図: the front wall stops at the inner side of the side wall, whose end is the building's corner: with the site's
// line square to the front there, the range of 3 m reached less than that end and was not drawn.
TEST_F(DrawSmall4, TheFireRangeGoesToTheBuildingsCornerOverTheOtherWallsEnd) {
  int stopped = 0;
  for (const bool sideFirst : {true, false}) {  // which of the two stops at the other
    levels();
    json points = {{0, 0}, {6000, 0}, {6000, 6000}};
    if (!sideFirst) std::reverse(points.begin(), points.end());
    const json ids = ok("create_wall", {{"points", points}, {"base", 0}, {"height", 2700}, {"type", "exterior_siding"}, {"outside", sideFirst ? "right" : "left"}, {"mitre", false}})["ids"];
    const std::string front = ids[sideFirst ? 1 : 0], side = ids[sideFirst ? 0 : 1];
    const double own = box(front)[1], corner = std::min(own, box(side)[1]);
    if (own < corner + 1.0) {
      ok("delete", {{"ids", {front, side}}});
      continue;
    }
    ++stopped;
    // the road's centre 2,950 beyond the front wall's own end
    site(-20000, own - 950, 30000, 30000);
    ok("set_site_road", {{"start", {-20000, own - 950, 0}}, {"end", {30000, own - 950, 0}}, {"source", "道路台帳"}, {"width_m", 4}});
    ok("set_fire_spread_conditions", {{"boundaries", json::array()}, {"parallel_road_confirmed", true}, {"source", "調査票"}});
    const auto low = [&] {
      double v = 1e300;
      for (const auto& a : fireSpreadAreas(m.document(), gp_Dir(1, 0, 0)))
        for (const auto& p : a.corners) v = std::min(v, p.Y());
      return v;
    };
    EXPECT_NEAR(low(), corner, 0.5);
    ok("hide", {{"ids", {side}}});  // without the side wall the front's own end
    EXPECT_NEAR(low(), own, 0.5);
    break;
  }
  EXPECT_GT(stopped, 0);
}

// 掘り下げた例題N 矩計図: 「高さ 600」 at a stem 900 high, 「根入れ深さ 374」 at one 674 deep, 「床（1FL）」 led to where no floor is.
TEST_F(DrawSmall4, TheSectionThroughAPlaceDugDownHasItsOwnHeights) {
  const auto drawing = dugHouse(true, true);
  const std::string words = members(drawing);
  EXPECT_TRUE(has(words, "・高さ 650")) << words;  // 400 and the 250 dug
  EXPECT_TRUE(has(words, "ここは耐圧盤を 250 下げる")) << words;
  EXPECT_FALSE(has("\n" + words, "\n床（")) << words;
  EXPECT_TRUE(has(words, "1FL-250）")) << words;
  double lowest = 1e300;
  for (const auto& i : drawing.view.items)
    if (i.pen == draw::Pen::Cut)
      for (const auto& p : i.points) lowest = std::min(lowest, p.Y());
  const auto mark = std::find_if(drawing.view.levels.begin(), drawing.view.levels.end(), [](const auto& l) { return has(l.name, "基礎の下端"); });
  ASSERT_NE(mark, drawing.view.levels.end());
  EXPECT_EQ(mark->name, "基礎の下端（掘り下げた所）");
  // (lane plainelev1: the 捨てコンクリート and the 砕石 are drawn under it now)
  EXPECT_NEAR(mark->v, lowest + layersDepth(groundLayers(m.document(), 30.0)), 1.0);
}

TEST_F(DrawSmall4, WhereNothingIsDugTheUsualHeightsStay) {
  const auto drawing = dugHouse(nullptr, true);
  const std::string words = members(drawing);
  EXPECT_TRUE(has(words, "・高さ 400")) << words;
  EXPECT_FALSE(has(words, "下げる）")) << words;
  EXPECT_FALSE(has("\n" + words, "\n床（")) << words;  // the floor is let down there all the same
}

// 例題E・F・G・N 矩計図: 「地盤 +31」 right beside the footing, read as its level.
TEST_F(DrawSmall4, TheGroundsHeightOnAShortPieceIsAtTheDrawingsEdge) {
  levels();
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
  site(-5000, -5000, 11000, 11000, -500);
  const std::string foot = ok("create_polygon", {{"points", {{0, 0, -500}, {6000, 0, -500}, {6000, 6000, -500}, {0, 6000, -500}}}})["id"];
  ok("set_site_ground", {{"outline", foot}, {"datum", "架空の KBM"}, {"source", "架空の測量図"}, {"datum_z", -500},
                         {"samples", {{0, 0, -400}, {6000, 0, -400}, {6000, 6000, -500}, {0, 6000, -500}}}});
  draw::ViewSpec spec = draw::sectionView(gp_Pnt(3000, 3000, 0), gp_Dir(1, 0, 0));
  spec.paperScale = 30;
  spec.window = std::array<double, 4>{-3700, -1e7, -1300, 1e7};  // as the 矩計図's strip: 700 outside the wall
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  const auto mark = std::find_if(view->bracingMarks.begin(), view->bracingMarks.end(), [](const auto& b) { return b.text.rfind("地盤", 0) == 0; });
  ASSERT_NE(mark, view->bracingMarks.end());
  EXPECT_NEAR(mark->at.X(), -3700 + 8 * 30, 1.0);
  EXPECT_LT(mark->target->Y() - mark->at.Y(), 3 * 30.0);
}

// 例題E・N 配置図: a basin of the site's named in the road. Lane siteplan1: never there; its name alone (its sign says the kind).
TEST_F(DrawSmall4, ABasinsNameIsNotInTheRoad) {
  levels();
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
  const auto plan = [&](double front, double y) {
    site(-2000, -front, 10000, 8000, -500);
    ok("set_site_road", {{"start", {-2000, -front, -500}}, {"end", {10000, -front, -500}}, {"source", "架空の道路台帳"}, {"width_m", 6}});
    json points = json::array({{{"kind", "public_basin"}, {"at", {9500, y}}, {"name", "公共汚水桝"}}});
    for (int i = 0; i < 9; ++i)  // a row of them: not all find a place in the site
      points.push_back({{"kind", "rain_basin"}, {"at", {500 + 1000 * i, y}}, {"name", "雨水浸透桝" + std::to_string(i + 1)}});
    ok("set_site_drainage", {{"points", points}, {"source", "架空の台帳"}});
    return sitePlan();
  };
  const std::string narrow = plan(700, -350);  // little room between the house and the road
  EXPECT_TRUE(has(narrow, "雨水浸透桝9")) << narrow;
  EXPECT_FALSE(has(narrow, "雨 雨水")) << narrow;
  EXPECT_FALSE(has(narrow, "（敷地内）")) << narrow;
  const std::string wide = plan(12000, -5000);
  EXPECT_TRUE(has(wide, "雨水浸透桝1")) << wide;
  EXPECT_FALSE(has(wide, "（敷地内）")) << wide;
}
