// docs/lanes/roofspec.md: the construction set's 屋根伏図 (and the 特記仕様書).
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <map>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RoofPlan.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/SpecSheet.h"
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
  // What is left of one inside the other's boards is not drawn; each eave is in what is seen of it.
  EXPECT_NEAR(s[Kind::Eave].length, 10600 + 2700 + 2700 + 3700 + 3700, 5);
  for (const auto& l : doc::roofLines(m.document()))
    EXPECT_FALSE(l.covered) << doc::roofLineWord(l.kind) << " " << l.a.X() << "," << l.a.Y() << "," << l.a.Z() << " - " << l.b.X() << "," << l.b.Y() << "," << l.b.Z();
}

// A roof that has been moved is read as it stands.
TEST_F(RoofSheets, AMovedRoofIsReadWhereItIs) {
  const std::string id = roof(over("gable", 0, 0, 8000, 6000, 2700));
  gp_Trsf by;
  by.SetTranslation(gp_Vec(1000, 2000, 300));
  ASSERT_TRUE(m.transform({id}, by));
  auto s = sums();
  EXPECT_EQ(s[Kind::Ridge].runs, 1);
  EXPECT_EQ(s[Kind::Eave].runs, 2);
  EXPECT_EQ(s.size(), 3u);
  EXPECT_EQ(overhangs(view()), (Texts{"300", "300", "600", "600"}));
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
  // Lane workfix1: the fall's sample in the legend has the drawing's head: two short lines from one tip.
  const draw::Item* row = nullptr;
  for (const auto& i : s->items)
    if (i.kind == draw::Item::Kind::Text && has(i.text, "矢印の先が低い")) row = &i;
  ASSERT_TRUE(row);
  int heads = 0;
  for (const auto& i : s->items)
    if (i.kind == draw::Item::Kind::Line && i.points.size() == 2 && std::abs(i.points[0].Distance(i.points[1]) - 2.2 * s->scale) < 0.1 * s->scale &&
        std::abs(i.points[0].Y() - row->points[0].Y()) < 0.1 * s->scale && row->points[0].X() - i.points[0].X() > 0 &&
        row->points[0].X() - i.points[0].X() < 6 * s->scale)
      ++heads;
  EXPECT_EQ(heads, 2);
}

// ---- the 特記仕様書

namespace {
struct SpecWords : RoofSheets {
  static std::string cell(const draw::Table& t, const std::string& work, const std::string& item, std::size_t column = 2) {
    std::string out;
    for (const auto& r : t.rows)
      if (r[0] == work && r[1] == item) out += (out.empty() ? "" : "\n") + r[column];
    return out;
  }
  draw::Table table(const std::vector<std::string>& sheets = {}) const { return doc::specSheetTable(m.document(), sheets); }
};
}  // namespace

TEST_F(SpecWords, AnEmptyModelHasNoneAndAnUntouchedHouseSaysNotGiven) {
  EXPECT_TRUE(table().rows.empty());
  levels();
  walls(0, 0, 8000, 6000, 0, 2700);
  roof(over("gable", 0, 0, 8000, 6000, 2700));
  const auto t = table({"屋根伏図", "計画概要"});
  std::vector<std::string> works;
  for (const auto& r : t.rows) {
    ASSERT_EQ(r.size(), 4u);
    EXPECT_FALSE(r[2].empty()) << r[1];
    if (works.empty() || works.back() != r[0]) works.push_back(r[0]);
  }
  EXPECT_EQ(works, (std::vector<std::string>{"一般", "仮設工事", "基礎工事", "木工事", "屋根工事", "外装工事", "断熱工事", "設備工事"}));
  for (const auto& [work, item] : std::vector<std::pair<std::string, std::string>>{
           {"仮設工事", "足場"}, {"仮設工事", "養生"}, {"仮設工事", "仮設の電気"}, {"仮設工事", "仮設の水"}, {"基礎工事", "基礎"}, {"木工事", "構造の部材"}, {"木工事", "継手・仕口"}, {"屋根工事", "屋根の構成"},
           {"屋根工事", "雨樋"}, {"外装工事", "外壁の構成"}, {"断熱工事", "断熱材"}, {"設備工事", "換気設備"}, {"設備工事", "給水管"}})
    EXPECT_EQ(cell(t, work, item), "未入力") << work << item;
  // Points only to sheets the set has.
  EXPECT_EQ(cell(t, "一般", "工期（予定）", 3), "計画概要");
  EXPECT_EQ(cell(t, "基礎工事", "地盤の調査", 3), "");
}

// Lane drawreview7 (例題E〜N): what another sheet says is not asked for here: a void's floor, the frame's rafter ties and the
// balconies' own 防水.
TEST_F(SpecWords, WhatTheOtherSheetsSayIsNotAskedForHere) {
  const auto f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl = 0;
  for (const auto& l : m.levels())
    if (l.id == f.at("levels").at("first_fl").get<std::string>()) fl = l.elevation;
  walls(0, 0, 5460, 3640, fl, 2700);
  ok("create_room", {{"at", {2730, 1820}}, {"base", fl}, {"name", "吹抜け"}});
  const auto t = table();
  EXPECT_EQ(cell(t, "内装工事", "床").find("吹抜け"), std::string::npos) << cell(t, "内装工事", "床");
  const auto ties = doc::rafterTieRows(m.document());
  ASSERT_EQ(ties.size(), 1u);
  EXPECT_EQ(cell(t, "木工事", "垂木と軒桁の留め付け"), "ひねり金物等 " + ties[0][2] + "（製品未選定）");
}

TEST_F(SpecWords, WhatIsGivenIsReadFromWhereItIsAndTheBuildUpsByTheirSymbols) {
  levels();
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", 0}});
  roof(over("gable", 0, 0, 8000, 6000, 2700));
  ok("create_room", {{"at", {4000, 3000}}, {"name", "居間"}});
  const auto rooms = doc::roomSchedule(m.document()).rows;
  ASSERT_EQ(rooms.size(), 1u);
  ok("set_room_finish", {{"id", rooms[0].id}, {"floor", "フローリング t12"}, {"wall", "ビニルクロス"}, {"skirting", "木製 H60"}});
  ok("set_project_outline", {{"items", {{"ext_gutter", "塩化ビニル製 半丸 105"}, {"work_kind", "new"}, {"start_date", "2027-04-01"}}}});
  ok("set_equipment", {{"items", {{{"kind", "hot_water"}, {"name", "ガス給湯器"}, {"count", 1}}}}});
  ok("set_pipe_materials", {{"rows", {{{"system", "water"}, {"material", "架橋ポリエチレン管"}, {"diameter", "13"}, {"place", "床下"}}}}});
  std::vector<std::string> walls;
  for (const auto& o : m.document().objects())
    if (const auto k = o.attributes.find("kind"); k != o.attributes.end() && k->second == "wall") walls.push_back(o.id);
  ok("set_insulation", {{"ids", walls}, {"material", "グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038}, {"placement", "fill"}, {"source", "入力"}});
  const auto t = table({"部位の構成表", "仕上げ表"});
  EXPECT_EQ(cell(t, "一般", "工期（予定）"), "2027-04-01 〜 未入力");
  EXPECT_EQ(cell(t, "屋根工事", "雨樋"), "塩化ビニル製 半丸 105");
  EXPECT_EQ(cell(t, "外装工事", "外壁の構成"), "記号 W1");
  EXPECT_EQ(cell(t, "外装工事", "外壁の構成", 3), "部位の構成表");
  EXPECT_EQ(cell(t, "断熱工事", "壁"), "記号 W1　R=2.76 m2K/W");
  EXPECT_EQ(cell(t, "内装工事", "床"), "記号 FF1");
  EXPECT_EQ(cell(t, "内装工事", "壁"), "記号 WF1");  // lane detailrest2
  EXPECT_EQ(cell(t, "内装工事", "天井"), "未入力：居間");
  EXPECT_EQ(cell(t, "内装工事", "巾木", 3), "仕上げ表");
  EXPECT_EQ(cell(t, "設備工事", "給水管"), "床下：架橋ポリエチレン管 13");
  EXPECT_TRUE(has(cell(t, "設備工事", "給湯設備"), "型番 未入力"));
  // What the 部位の構成表 says is not said again.
  for (const auto& b : doc::buildUps(m.document()).list)
    for (const auto& r : t.rows) EXPECT_FALSE(has(r[2], b.layers)) << b.code;
  // A value changed where it is given is changed here.
  ok("set_project_outline", {{"items", {{"ext_gutter", "ガルバリウム鋼板 角"}}}});
  EXPECT_EQ(cell(table(), "屋根工事", "雨樋"), "ガルバリウム鋼板 角");
}

TEST_F(SpecWords, ItIsOfTheConstructionSetAloneAfterTheOutline) {
  levels();
  walls(0, 0, 8000, 6000, 0, 2700);
  roof(over("shed", 0, 0, 8000, 6000, 2700));
  const auto work = set("construction");
  const auto at = [&](const std::string& part) {
    return std::find_if(work.names.begin(), work.names.end(), [&](const auto& n) { return has(n, part); }) - work.names.begin();
  };
  ASSERT_LT(at("特記仕様書"), static_cast<long>(work.names.size()));
  EXPECT_LT(at("計画概要"), at("特記仕様書"));
  EXPECT_LT(at("特記仕様書"), at("平面図"));
  for (std::size_t k = 0; k < work.names.size(); ++k)
    if (has(work.names[k], "特記仕様書")) EXPECT_FALSE(work.sheets[k].overflows) << work.names[k];
  for (const char* other : {"all", "submit", "keep"})
    for (const auto& n : set(other).names) EXPECT_FALSE(has(n, "特記仕様書") || has(n, "屋根伏図")) << other << n;
}
