// Lane look3 (docs/lanes/look3.md): the elevations and the site plan read as drafted ones, step 3: the drawing in the middle
// of its paper, the site plan as large as it fits, the materials named on leaders that cross no other, the sashes' frames
// from the catalogue, two elevations on one sheet when both fit. Through CommandApi and the drawing set only, so the file
// builds against the code before the lane too (and fails there).
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Look3 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string south;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // W x D, `storeys` storeys of 2,700, a gable roof; 引違い windows on the south.
  void house(double W, double D, int storeys) {
    json levels = json::array({{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}});
    if (storeys > 1) levels.push_back({{"name", "2FL"}, {"elevation", 3200}});
    ok("set_levels", {{"levels", levels}});
    for (int k = 0; k < storeys; ++k) {
      const double base = 500 + 2700.0 * k;
      const json w = ok("create_wall", {{"points", json::array({{0, 0}, {0, D}, {W, D}, {W, 0}, {0, 0}})}, {"type", "exterior_siding"},
                                        {"thickness", 120}, {"base", base}, {"height", 2700}});
      if (k == 0) south = w.at("ids")[3];
      ok("place_openings", {{"host", w.at("ids")[3]}, {"face_normal", {0, -1, 0}}, {"at", {W / 2, 0, base + 1450}}, {"width", 1650},
                            {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    }
    const json roof = ok("create_roof", {{"outline", json::array({{0, 0}, {W, 0}, {W, D}, {0, D}})}, {"kind", "gable"},
                                         {"height", 500 + 2700.0 * storeys}, {"pitch", 4}, {"eave", 600}});
    ok("set_roof_type", {{"ids", json::array({roof.at("id")})}, {"type", "metal_standing_seam"}});
  }
  // A site round it with a road on the south, and a fence whose words are long.
  void site(double x0, double y0, double x1, double y1) {
    const std::string outline =
        ok("create_polygon", {{"points", json::array({{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}})}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "確認用"}});
    ok("set_site_road", {{"start", {x0, y0, 0}}, {"end", {x1, y0, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 6.0}, {"source", "確認用"}});
    ok("set_site_zone", {{"zone", "residential"}, {"source", "確認用"}});
  }
  void sash() {
    ok("set_opening_sash", {{"host", south}, {"index", 1}, {"product", "lixil-fgh-sliding-zairai-mado-16511"}, {"grade", "網入り"},
                            {"frame", "ブリッジ枠"}, {"glass", 0}});
  }
  DrawingSet set() {
    auto made = drawingSet(m.document(), DrawingSetSpec{});
    EXPECT_TRUE(made.ok()) << (made.ok() ? "" : made.error());
    return made.ok() ? *made : DrawingSet{};
  }
  static std::vector<std::size_t> sheetsWith(const DrawingSet& set, const std::string& part) {
    std::vector<std::size_t> out;
    for (std::size_t k = 0; k < set.names.size(); ++k)
      if (set.names[k].find(part) != std::string::npos && set.names[k].find("道路斜線") == std::string::npos &&
          set.names[k].find("耐力壁") == std::string::npos && set.names[k].find("算定") == std::string::npos)
        out.push_back(k);
    return out;
  }
  static bool isLine(const draw::Item& i) { return i.kind == draw::Item::Kind::Line || i.kind == draw::Item::Kind::Polyline; }
};
}  // namespace

// Roof, outer wall and sash each named once on the elevation, off the building, on leaders that cross none of the others.
TEST_F(Look3, MaterialsAreNamedOffTheBuildingOnUncrossedLeaders) {
  house(9100, 7280, 2);
  site(-3000, -4000, 13000, 11000);
  sash();
  const DrawingSet made = set();
  const auto at = sheetsWith(made, "南立面図");
  ASSERT_EQ(at.size(), 1u);
  const draw::Sheet& sheet = made.sheets[at.front()];
  const double s = sheet.scale;
  // Each elevation on the sheet (one, or two when both fit) names its roof and its outer wall once.
  int each = 0;
  for (std::size_t p = 0; (p = made.names[at.front()].find("立面図", p)) != std::string::npos; ++p) ++each;
  int roof = 0, wall = 0, sashes = 0;
  std::vector<const draw::Item*> words;
  for (const draw::Item& i : sheet.items) {
    if (i.kind != draw::Item::Kind::Text) continue;
    const bool r = i.text.rfind("屋根 ", 0) == 0, w = i.text.rfind("外壁 ", 0) == 0, k = i.text.rfind("サッシ ", 0) == 0;
    roof += r, wall += w, sashes += k;
    if (r || w || k) words.push_back(&i);
  }
  EXPECT_EQ(roof, each);
  EXPECT_EQ(wall, each);
  EXPECT_EQ(sashes, 1) << "the sash's maker and series";
  // Leaders: the lines of the words' pen; none crosses another away from their ends.
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> led;
  for (const draw::Item& i : sheet.items)
    if (i.pen == draw::Pen::Text && i.kind == draw::Item::Kind::Line && i.points.size() == 2 && i.points[0].Distance(i.points[1]) > 0.3 * s)
      led.push_back({i.points[0], i.points[1]});
  EXPECT_GE(led.size(), 6u);
  const auto orient = [](const gp_Pnt2d& a, const gp_Pnt2d& b, const gp_Pnt2d& c) {
    return (b.X() - a.X()) * (c.Y() - a.Y()) - (b.Y() - a.Y()) * (c.X() - a.X());
  };
  int crossed = 0;
  for (std::size_t a = 0; a < led.size(); ++a)
    for (std::size_t b = a + 1; b < led.size(); ++b)
      crossed += orient(led[a].first, led[a].second, led[b].first) * orient(led[a].first, led[a].second, led[b].second) < 0 &&
                 orient(led[b].first, led[b].second, led[a].first) * orient(led[b].first, led[b].second, led[a].second) < 0;
  EXPECT_EQ(crossed, 0);
  // Near the building: every material's words within 60 mm of the sheet's drawing middle's half width, not in a far column.
  double x0 = 1e300, x1 = -1e300;
  for (const draw::Item& i : sheet.items)
    if (isLine(i) && i.pen == draw::Pen::Visible)
      for (const auto& p : i.points) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X());
  for (const draw::Item* w : words) {
    EXPECT_GT(w->points.front().X(), x0 - 45.0 * s) << w->text;
    EXPECT_LT(w->points.front().X(), x1 + 45.0 * s) << w->text;
  }
}

// A window with a product: its frame between the catalogue's outer (1,690 x 1,170) and inner (1,650 x 1,100) sizes, one
// meeting line in the middle, no stiles. Lane sashmodel1: put together from the sash's section now, with each leaf's stiles:
// its outer ones inside the frame's 20, the two meeting ones (36 wide together) in the middle.
TEST_F(Look3, ASashIsDrawnWithTheCataloguesFrameAndItsMeetingLine) {
  house(9100, 7280, 1);
  sash();
  draw::ViewSpec spec = draw::elevationView(m.document(), 0);
  spec.title = "南立面図";
  std::map<int, std::vector<double>> found;
  for (const int scale : {20, 50, 100}) {
    spec.paperScale = scale;
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view) << view.error();
    // The upright lines over the window's height: their distances from its middle (the house's, the eaves alike).
    double x0 = 1e300, x1 = -1e300;
    for (const draw::Item& i : view->items)
      if (isLine(i) && i.pen == draw::Pen::Visible)
        for (const auto& p : i.points) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X());
    const double middle = (x0 + x1) / 2;
    std::vector<double> at;
    for (const draw::Item& i : view->items)
      if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Visible && std::abs(i.points[0].X() - i.points[1].X()) < 0.5 &&
          std::abs(i.points[0].X() - middle) < 1000.0 && std::abs(i.points[0].Y() - i.points[1].Y()) > 900.0 &&
          std::abs(i.points[0].Y() - i.points[1].Y()) < 1300.0)
        at.push_back(std::round(i.points[0].X() - middle));
    std::sort(at.begin(), at.end());
    at.erase(std::unique(at.begin(), at.end()), at.end());
    found[scale] = at;
  }
  EXPECT_EQ(found[20], (std::vector<double>{-845.0, -825.0, -805.0, -18.0, 18.0, 805.0, 825.0, 845.0}));
  // Lane plainelev1 (the owner: an elevation's windows as drawings have them): at 1:50 and 1:100 the general look of the kind of
  // window (the frame in two lines, the leaves' meeting), by the opening's own size, whatever the product: draw::openingFront.
  for (const int scale : {50, 100}) EXPECT_EQ(found[scale], (std::vector<double>{-825.0, -805.0, -18.0, 18.0, 805.0, 825.0})) << scale;
}

// The drawing itself in the middle of its room (not the drawing with its words), an elevation and a site plan; the site
// plan at the largest scale it fits at: a long word on one side does not put it smaller.
TEST_F(Look3, TheDrawingStandsInTheMiddleAtTheLargestScaleItFits) {
  house(9100, 7280, 2);
  site(-3000, -4000, 13000, 11000);
  ok("set_site_fences", {{"fences", json::array({{{"points", {{13000, -4000}, {13000, 11000}}}, {"structure", "reinforced_cb"}, {"status", "existing"},
                                                  {"wall_height_mm", 1200}, {"thickness_mm", 120}, {"name", "東 既存 CB 6 段"},
                                                  {"note", "控え壁の位置と基礎の根入れは現地で確かめる（境界の内側に全部ある）"}}})}, {"source", "確認用"}});
  const DrawingSet made = set();
  const auto at = sheetsWith(made, "配置図");
  ASSERT_GE(at.size(), 1u);
  const draw::Sheet& sheet = made.sheets[at.front()];
  EXPECT_LE(sheet.scale, 150.0);
  double x0 = 1e300, x1 = -1e300, notes = 1e300;
  for (const draw::Item& i : sheet.items) {
    if (i.kind == draw::Item::Kind::Text && i.text.rfind("注1　", 0) == 0) notes = i.points.front().X();
    if (isLine(i) && (i.pen == draw::Pen::Visible || i.pen == draw::Pen::Dimension) && i.points.front().Y() > 50.0 * sheet.scale)
      for (const auto& p : i.points) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X());
  }
  ASSERT_LT(notes, 1e299);
  EXPECT_NEAR((x0 + x1) / 2 / sheet.scale, (20.0 + notes / sheet.scale - 6.0) / 2, 12.0) << "mm on paper";
}

// A one-storey house: 南・東 on one sheet, 北・西 on the next, in the 図面リスト by both names; a house too wide and too tall
// for two to an A3 at 1:100 keeps one a sheet.
TEST_F(Look3, TwoElevationsShareASheetWhenBothFit) {
  house(7280, 5460, 1);
  const DrawingSet low = set();
  std::vector<std::string> names;
  for (const std::size_t k : sheetsWith(low, "立面図")) names.push_back(low.names[k]);
  ASSERT_EQ(names, (std::vector<std::string>{"南立面図・東立面図", "北立面図・西立面図"}));
  for (const std::size_t k : sheetsWith(low, "立面図")) {
    EXPECT_DOUBLE_EQ(low.sheets[k].scale, 100.0);
    EXPECT_FALSE(low.sheets[k].overflows);
    int captions = 0, listed = 0;
    for (const draw::Item& i : low.sheets[k].items)
      captions += i.kind == draw::Item::Kind::Text && i.height == 5.0 && i.text.find("立面図  S=1:100") != std::string::npos;
    EXPECT_EQ(captions, 2);
    for (std::size_t l = 0; l < low.sheets.size(); ++l)
      if (low.names[l].find("リスト") != std::string::npos)
        for (const draw::Item& i : low.sheets[l].items) listed += i.kind == draw::Item::Kind::Text && i.text == low.names[k];
    EXPECT_EQ(listed, 1) << low.names[k];
  }
}

TEST_F(Look3, ElevationsTooLargeForTwoKeepTheirOwnSheets) {
  house(18200, 14560, 2);
  const DrawingSet large = set();
  std::vector<std::string> names;
  for (const std::size_t k : sheetsWith(large, "立面図")) names.push_back(large.names[k]);
  EXPECT_EQ(names, (std::vector<std::string>{"南立面図", "東立面図", "北立面図", "西立面図"}));
}
