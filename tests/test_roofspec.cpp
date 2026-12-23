// docs/lanes/roofspec.md: the construction set's 屋根伏図 (and the 特記仕様書).
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <map>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofPlan.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::geom::RoofSpec;
namespace doc = sbr::doc;
namespace draw = sbr::draw;
using Kind = doc::RoofLineKind;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct RoofSheets : testing::Test {
  doc::Modeler m;
  CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  }
  void walls(double x0, double y0, double x1, double y1, double base, double height) {
    ok("create_wall", {{"points", {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {x0, y0}}}, {"thickness", 120}, {"height", height}, {"base", base}});
  }
  static RoofSpec over(const std::string& kind, double x0, double y0, double x1, double y1, double height) {
    RoofSpec s;
    s.kind = kind;
    s.outline = {gp_Pnt(x0, y0, 0), gp_Pnt(x1, y0, 0), gp_Pnt(x1, y1, 0), gp_Pnt(x0, y1, 0)};
    s.height = height;
    return s;  // pitch 4, eave 600, gable eave 300
  }
  std::string roof(const RoofSpec& s) {
    const auto id = m.createRoof(s);
    EXPECT_TRUE(id) << id.error();
    return id ? *id : std::string();
  }
  struct Sum {
    int runs = 0;
    double length = 0;  // in plan
  };
  std::map<Kind, Sum> sums(bool covered = false) const {
    std::map<Kind, Sum> out;
    for (const auto& l : doc::roofLines(m.document()))
      if (l.covered == covered) ++out[l.kind].runs, out[l.kind].length += std::hypot(l.b.X() - l.a.X(), l.b.Y() - l.a.Y());
    return out;
  }
  draw::View view() const {
    auto spec = doc::roofPlanSpec(m.document());
    spec.paperScale = 100;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    return v ? *v : draw::View{};
  }
  static int words(const draw::View& v, const std::string& text) {
    int n = 0;
    for (const auto& i : v.items) n += i.kind == draw::Item::Kind::Text && i.text == text;
    for (const auto& b : v.bracingMarks) n += b.text == text;
    return n;
  }
  static std::multiset<std::string> overhangs(const draw::View& v) {
    std::multiset<std::string> out;
    for (const auto& d : v.dimensions) out.insert(d.text);
    return out;
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static const draw::Sheet* sheet(const doc::DrawingSet& s, const std::string& name) {
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (s.names[k] == name) return &s.sheets[k];
    return nullptr;
  }
};
using Texts = std::multiset<std::string>;
}  // namespace

TEST_F(RoofSheets, AGableHasItsRidgeEavesAndVerges) {
  levels();
  walls(0, 0, 8000, 6000, 0, 2700);
  roof(over("gable", 0, 0, 8000, 6000, 2700));
  auto s = sums();
  EXPECT_EQ(s[Kind::Ridge].runs, 1);
  EXPECT_NEAR(s[Kind::Ridge].length, 8600, 1);
  EXPECT_EQ(s[Kind::Eave].runs, 2);
  EXPECT_NEAR(s[Kind::Eave].length, 2 * 8600, 1);
  EXPECT_NEAR(s[Kind::Verge].length, 2 * 7200, 1);
  EXPECT_EQ(s.size(), 3u);
  EXPECT_TRUE(sums(true).empty());
  const auto v = view();
  EXPECT_EQ(overhangs(v), (Texts{"300", "300", "600", "600"}));
  EXPECT_EQ(words(v, "4/10"), 2);
  EXPECT_EQ(words(v, "構成 未入力"), 1);
  EXPECT_EQ(doc::outerWallLines(m.document()).size(), 4u);
}

TEST_F(RoofSheets, AHipHasFourHipsAndAShedNone) {
  roof(over("hip", 0, 0, 8000, 6000, 2700));
  auto s = sums();
  EXPECT_EQ(s[Kind::Ridge].runs, 1);
  EXPECT_NEAR(s[Kind::Ridge].length, 2000, 1);
  EXPECT_EQ(s[Kind::Hip].runs, 4);
  EXPECT_EQ(s[Kind::Eave].runs, 4);
  EXPECT_EQ(s.size(), 3u);
  EXPECT_EQ(words(view(), "4/10"), 4);
  RoofSpec shed = over("shed", 20000, 0, 24000, 6000, 2700);
  shed.pitch = 1.5;
  roof(shed);
  s = sums();
  EXPECT_EQ(s[Kind::High].runs, 1);
  EXPECT_NEAR(s[Kind::High].length, 4600, 1);
  EXPECT_EQ(s[Kind::Verge].runs, 2);
  EXPECT_EQ(s[Kind::Eave].runs, 5);
  EXPECT_EQ(words(view(), "1.5/10"), 1);
}

TEST_F(RoofSheets, AnLShapeHasItsValleyWhicheverWayItIsTurned) {
  for (const double turn : {0.0, 90.0, 33.0}) {
    doc::Modeler fresh;
    RoofSpec s;
    s.kind = "hip";
    s.height = 2700;
    const double c = std::cos(turn * M_PI / 180), n = std::sin(turn * M_PI / 180);
    for (const auto& [x, y] : std::vector<std::pair<double, double>>{{0, 0}, {8000, 0}, {8000, 4000}, {4000, 4000}, {4000, 7000}, {0, 7000}})
      s.outline.emplace_back(c * x - n * y, n * x + c * y, 0);
    ASSERT_TRUE(fresh.createRoof(s));
    std::map<Kind, int> count;
    for (const auto& l : doc::roofLines(fresh.document())) ++count[l.kind];
    EXPECT_EQ(count[Kind::Valley], 1) << turn;
    EXPECT_EQ(count[Kind::Hip], 5) << turn;  // the outer corners
    EXPECT_EQ(count[Kind::Ridge], 2) << turn;
    EXPECT_EQ(count[Kind::Eave], 6) << turn;
  }
}

// A ground floor 12000 x 8000 with a storey over its west 8000: the 下屋 ends at the upper storey's wall, under its eaves.
TEST_F(RoofSheets, ALowerRoofEndsAtTheUpperStoreysWall) {
  levels();
  walls(0, 0, 12000, 8000, 0, 2700);
  walls(0, 0, 8000, 8000, 2900, 2700);
  const std::string low = roof(over("hip", 0, 0, 12000, 8000, 2700));
  const auto cut = m.cutRoofByUpperStorey(low);
  ASSERT_TRUE(cut) << cut.error();
  RoofSpec upper = over("gable", 0, 0, 8000, 8000, 5600);
  upper.pitch = 5;
  const std::string high = roof(upper);
  double wall = 0;
  for (const auto& l : doc::roofLines(m.document())) {
    if (l.roof == high) EXPECT_FALSE(l.covered);
    if (l.kind != Kind::Wall) continue;
    EXPECT_EQ(l.roof, low);
    EXPECT_TRUE(l.covered);  // under the upper roof's verge or eave
    wall += l.a.Distance(l.b);
  }
  EXPECT_GT(wall, 8000);
  const auto v = view();
  EXPECT_GE(words(v, "4/10"), 1);
  EXPECT_EQ(words(v, "5/10"), 2);
  // The outer walls: the ground floor's four, and the upper storey's east one.
  EXPECT_EQ(doc::outerWallLines(m.document()).size(), 5u);
  const auto laid = draw::layoutSheet(v, draw::SheetSpec{});
  ASSERT_TRUE(laid) << laid.error();
  for (const auto& f : draw::checkSheet(*laid)) EXPECT_NE(f.kind, "text_on_text") << f.text << " / " << f.other;
}

// A wing's lower ridge running into the main roof's slope: joined, the two meet in valleys, each drawn once.
TEST_F(RoofSheets, JoinedRoofsMeetInValleys) {
  const std::string main = roof(over("gable", 0, 0, 10000, 8000, 2700));
  RoofSpec wing = over("gable", 3000, -4000, 7000, 4000, 2700);
  const std::string other = roof(wing);
  EXPECT_FALSE(sums(true).empty());  // one over the other
  const auto joined = m.joinRoofs({main, other});
  ASSERT_TRUE(joined) << joined.error();
  auto s = sums();
  EXPECT_EQ(s[Kind::Valley].runs, 2);
  EXPECT_EQ(s[Kind::Ridge].runs, 2);
  EXPECT_TRUE(sums(true).empty());
}

TEST_F(RoofSheets, TheRoofPlanIsOfTheConstructionSetAlone) {
  levels();
  walls(0, 0, 8000, 6000, 0, 2700);
  roof(over("gable", 0, 0, 8000, 6000, 2700));
  ok("set_site_drainage", {{"points", {{{"kind", "downspout"}, {"at", {0, -100}}, {"name", "D1"}}}}, {"source", "入力"}});
  EXPECT_EQ(words(view(), "竪樋 D1"), 1);
  const auto work = set("construction");
  const draw::Sheet* s = sheet(work, "屋根伏図");
  ASSERT_TRUE(s);
  EXPECT_FALSE(s->overflows);
  for (const auto& i : s->items) EXPECT_FALSE(has(i.text, "概略検討用")) << i.text;
  // After the plans, before the elevations.
  const auto at = [&](const std::string& part) {
    return std::find_if(work.names.begin(), work.names.end(), [&](const auto& n) { return has(n, part); }) - work.names.begin();
  };
  EXPECT_LT(at("天井伏図"), at("屋根伏図"));
  EXPECT_LT(at("屋根伏図"), at("立面図"));
  EXPECT_FALSE(sheet(set("all"), "屋根伏図"));
}
