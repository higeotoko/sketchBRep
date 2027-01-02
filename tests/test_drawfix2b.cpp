// Lane drawfix2 (docs/lanes/drawfix2.md, the part of base514): one hole, one number; what is said twice said once.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PipeSleeves.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteDrainage.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/WorkSetWords.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
struct DrawFix2b : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  void frame() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json f = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    ok("generate_foundation", {{"inputs", {{"type", "strip"}, {"frame", f.at("frame")}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  double top() {
    for (const Object& o : m.document().objects())
      if (const auto it = o.attributes.find("foundation_plan"); it != o.attributes.end()) return json::parse(it->second).at("top_z").get<double>();
    return 0;
  }
  // Across the front stem at `x`.
  std::string pipe(double x, json more = json::object(), const char* system = "drain") {
    const double z = top() - 200;
    json a{{"system", system}, {"points", {{x, -600, z}, {x, 900, z}}}, {"size", "50φ"}};
    a.update(more);
    return ok("set_pipe_run", a).value("id", std::string());
  }
  void levels() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "平均GL"}, {"elevation", -650}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  }
  std::string elevation(int side = 0) {
    draw::ViewSpec spec = draw::elevationView(m.document(), side);
    spec.paperScale = 100, spec.heightDims = true, spec.outerParts = true;
    const auto v = draw::makeView(m.document(), spec);
    EXPECT_TRUE(v) << (v ? "" : v.error());
    std::string s;
    if (v) {
      for (const auto& i : v->items) s += i.text + "\n";
      for (const auto& b : v->bracingMarks) s += b.text + "\n";
      for (const auto& n : v->calculationNotes) s += n + "\n";
    }
    return s;
  }
};
std::string rows(const draw::Table& t) {
  std::string s;
  for (const auto& r : t.rows) {
    for (const auto& c : r) s += c + " | ";
    s += "\n";
  }
  return s;
}
}  // namespace

TEST(DrawFix2bWords, NumbersRunningOnAreOne) {
  EXPECT_EQ(numbersTogether("S", {5, 2, 3, 4, 8, 4}), "S2〜S5・S8");
  EXPECT_EQ(numbersTogether("S", {2, 3}), "S2・S3");
  EXPECT_EQ(numbersTogether("S", {}), "");
  EXPECT_EQ(namesTogether({"S1", "S2", "S3", "玄関", "当4"}), (std::vector<std::string>{"S1〜S3", "玄関", "当4"}));
  EXPECT_EQ(namesTogether({"S-01", "S-02", "S-03"}).size(), 3u);  // the sheets' numbers are not the sleeves'
  EXPECT_EQ(sleevesNamed("S2〜S5・S8・当3"), (std::vector<int>{2, 3, 4, 5, 8}));
}

// 3: the hole through the stem is the foundation's S1: in the list of what meets the structure while something of it is open.
TEST_F(DrawFix2b, AHoleHasOneNumber) {
  frame();
  const std::string a = pipe(1365);
  pipe(1365, {{"size", "40φ"}});  // at the same place
  auto hits = pipeClashes(m.document());
  ASSERT_EQ(hits.size(), 1u) << pipeClashSummary(hits, 20);
  EXPECT_EQ(hits[0].name(), "S1");
  EXPECT_EQ(hits[0].runs.size(), 2u);
  EXPECT_TRUE(has(hits[0].decide, "スリーブの径と補強筋"));
  ASSERT_EQ(pipeClashTable(m.document()).rows.size(), 1u);
  EXPECT_EQ(pipeClashTable(m.document()).rows[0][0], pipeSleeveTable(m.document()).rows[0][0]);
  ok("set_pipe_run", {{"id", a}, {"sleeve", "100φ"}});
  EXPECT_TRUE(has(pipeClashes(m.document()).at(0).decide, "補強筋を"));
  ok("set_pipe_run", {{"id", a}, {"sleeve_bars", "斜め 4-D13"}});
  EXPECT_TRUE(pipeClashes(m.document()).empty());
  EXPECT_EQ(pipeSleeveTable(m.document()).rows.size(), 1u);  // the sleeve's own table has it still
}

// One pipe's are told by the numbers of the sheets.
TEST_F(DrawFix2b, OneRunsHaveTheSheetsNumbers) {
  frame();
  pipe(1365);
  const std::string second = pipe(2275);
  const auto own = pipeClashes(m.document(), second);
  ASSERT_EQ(own.size(), 1u);
  EXPECT_EQ(own[0].name(), "S2");
}

// 6: many side by side: each number is on the plan, by itself or in a range.
TEST_F(DrawFix2b, CrowdedSleevesAllHaveTheirNumbers) {
  frame();
  for (int k = 0; k < 14; ++k) pipe(1100.0 + 70.0 * k);
  const auto sleeves = pipeSleeves(m.document()).sleeves;
  ASSERT_EQ(sleeves.size(), 14u);
  auto spec = *draw::framingView(m.document(), "foundation", "", false, {});
  spec.paperScale = 50, spec.workInFull = true;
  const auto v = draw::makeView(m.document(), spec);
  ASSERT_TRUE(v);
  std::set<int> named;
  for (const auto& i : v->items) {
    const auto n = sleevesNamed(i.text);
    if (!n.empty()) EXPECT_GE(i.height, 2.5);
    named.insert(n.begin(), n.end());
  }
  EXPECT_EQ(named.size(), 14u);
  for (const auto& n : v->calculationNotes) EXPECT_FALSE(has(n, kSleevesNotNamed)) << n;
}

// ... and one that is not is found by the check.
TEST_F(DrawFix2b, ANumberNotOnThePlanIsFound) {
  DrawingSet set;
  set.purpose = "construction";
  draw::Sheet sheet;
  sheet.title = "基礎・土台伏図", sheet.scale = 50, sheet.paperWidth = 594, sheet.paperHeight = 420;
  draw::Item note;
  note.kind = draw::Item::Kind::Text;
  note.points = {{1000, 1000}}, note.height = 2.5;
  note.text = "注3　S1〜：配管が基礎を貫く所（22 か所）。" + std::string(kSleevesNotNamed) + "S2・S5。";
  sheet.items = {note};
  set.sheets = {sheet}, set.names = {"基礎・土台伏図"}, set.numbers = {"S-02"};
  int found = 0;
  for (const auto& f : checkDrawingSetContents(m.document(), set))
    if (f.kind == "sleeve_not_on_plan") {
      ++found;
      EXPECT_EQ(f.other, "S2・S5");
      EXPECT_EQ(f.severity, "warning");
    }
  EXPECT_EQ(found, 1);
}

// 4: the sleeves of one kind are one row with their numbers and the sheet their table is on.
TEST_F(DrawFix2b, SleevesOfOneKindAreOneRow) {
  std::vector<SiteFit> fits;
  for (int k = 1; k <= 5; ++k) {
    SiteFit f;
    f.kind = "sleeve_near", f.text = "基礎を貫く配管 S" + std::to_string(k), f.name = "S" + std::to_string(k), f.table = kSleeveTableTitle;
    f.kinds = {"スリーブ：柱の脇に近い"};
    if (k == 5) f.kinds.push_back("スリーブ：アンカーボルトに近い");
    fits.push_back(f);
  }
  SiteFit alone;
  alone.kind = "joint_in_cantilever", alone.text = "跳ね出しの中に継手がある";
  fits.push_back(alone);
  draw::Table sleeves;
  sleeves.title = kSleeveTableTitle, sleeves.headers = {"番号", "管"}, sleeves.rows = {{"S1", "排水"}};
  const draw::Table t = beforeWorkTable({{"S-02", "基礎・土台伏図", {&sleeves}, nullptr}, {"S-04", "2階床伏図", {}, nullptr}}, fits);
  ASSERT_EQ(t.rows.size(), 3u) << rows(t);
  EXPECT_EQ(t.rows[0][2], "S1〜S5");
  EXPECT_EQ(t.rows[0][3], "S-02");
  EXPECT_EQ(t.rows[1][2], "S5");
  EXPECT_EQ(t.rows[2][3], "S-04");  // no sheet says its words: the ones of its kind
}
TEST_F(DrawFix2b, EveryRowHasItsSheet) {
  frame();
  for (int k = 0; k < 6; ++k) pipe(1100.0 + 150.0 * k);
  DrawingSetSpec spec;
  spec.purpose = "construction";
  const auto set = drawingSet(m.document(), spec);
  ASSERT_TRUE(set) << (set ? "" : set.error());
  std::string all;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (has(set->names[i], "着工前に"))
      for (const auto& t : set->sheets[i].items) all += t.text + "\n";
  EXPECT_TRUE(has(all, "基礎を貫くスリーブ"));
  EXPECT_FALSE(has(all, "基礎を貫く配管 S1")) << all;
}

// 5: what only the construction set says is not counted for the application's.
TEST_F(DrawFix2b, TheApplicationsCheckCountsItsOwn) {
  frame();
  pipe(960);
  const auto fits = siteFits(m.document());
  ASSERT_TRUE(std::any_of(fits.begin(), fits.end(), [](const SiteFit& f) { return f.kind == "sleeve_near" && f.workOnly; }));
  const auto count = [&](const char* purpose) {
    int n = 0;
    const json checked = ok("check_drawing_set", {{"purpose", purpose}});
    for (const json& f : checked.at("model")) n += f.value("kind", "") == "sleeve_near";
    return n;
  };
  EXPECT_EQ(count("submit"), 0);
  EXPECT_EQ(count("keep"), 0);
  EXPECT_EQ(count("construction"), 1);
  EXPECT_EQ(count("all"), 1);  // the whole house's
}

// 1 and 2: a thing's height from its own storey's FL, under every FL from the GL; the 竪樋 as the finishes have it.
TEST_F(DrawFix2b, HeightsAreOfTheStoreyAThingIsIn) {
  levels();
  ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 5600}});
  ok("place_device", {{"kind", "supply_vent"}, {"position", {4000, 60, 2060}}, {"airflow", {0, 1}}});
  ok("place_device", {{"kind", "power_meter"}, {"position", {6000, -80, -150}}});
  const std::string s = elevation();
  EXPECT_TRUE(has(s, "1FL+2,060")) << s;
  EXPECT_FALSE(has(s, "2FL−")) << s;
  EXPECT_TRUE(has(s, "GL+450")) << s;
}
TEST_F(DrawFix2b, TheDownspoutsSizeIsTheFinishes) {
  levels();
  ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 5600}});
  ok("set_site_drainage", {{"points", {{{"kind", "downspout"}, {"at", {300, -80}}}}}, {"source", "架空"}});
  EXPECT_TRUE(has(elevation(), "竪樋（太さ・上の端 未入力）"));
  const auto size = [&](const std::string& words) {
    ok("set_project_outline", {{"items", {{"ext_gutter", words}}}});
    return downspoutSize(m.document(), siteDrainageOf(m.document()).points.at(0));
  };
  EXPECT_EQ(size("軒樋 塩ビ製 120角、縦樋 塩ビ製 φ60（架空）"), "φ60");
  EXPECT_TRUE(has(elevation(), "竪樋 φ60（上の端 未入力）")) << elevation();
  EXPECT_EQ(size("竪樋 60角／軒樋 半丸 φ105"), "60角");
  EXPECT_EQ(size("軒樋 φ105"), "");             // the other gutter's
  EXPECT_EQ(size("縦樋 φ60（南）・縦樋 φ75"), "");  // two: not decided by the program
}

// 4: a legend's or a note's piece is no row; what a table has open is not a row again from the drawings beside it.
TEST(DrawFix2bWords, WhatIsLeftIsSaidOnceAndWhole) {
  const auto sheetOf = [](const std::vector<std::string>& texts) {
    draw::Sheet s;
    s.scale = 1;
    double y = 400;
    for (const auto& t : texts) {
      draw::Item i;
      i.kind = draw::Item::Kind::Text, i.text = t, i.height = 2.5, i.points = {gp_Pnt2d(10, y -= 5)};
      s.items.push_back(i);
    }
    return s;
  };
  const draw::Table fittings{"建具表", {"符号", "材質", "品番"}, {{"AW1", "未入力", "未入力"}}, {"品番は未入力です。"}};
  const draw::Sheet pictures = sheetOf({"AW1", "未入力　材質・色・引手の高さ・", "錠", "品番　未入力"});
  const draw::Sheet south = sheetOf({"竪樋（太さ・上の端 未入力）（2 か所）", "注1　丸は換気の穴の径。四角の中に字の物は大きさが未入力で、記号の大きさは実寸ではありません。"});
  const draw::Sheet north = sheetOf({"竪樋（太さ・上の端 未入力）", "注1　未入力：厚さ・基礎。"});
  const draw::Table t = beforeWorkTable({{"A-61", "建具表", {&fittings}, nullptr}, {"A-62", "建具の姿図 2", {}, &pictures}, {"A-28", "南立面図", {}, &south}, {"A-30", "北立面図", {}, &north}}, {});
  using Row = std::vector<std::string>;
  EXPECT_EQ(t.rows, (std::vector<Row>{{"未入力", "建具表の「材質・品番」", "AW1", "A-61・A-62"},
                                      {"未入力", "建具の姿図に書いてある項目", "色・引手の高さ・錠", "A-62"},
                                      {"未入力", "竪樋の太さ・上の端", "南立面図・北立面図", "A-28・A-30"},
                                      {"未入力", "厚さ・基礎", "北立面図", "A-30"}}))
      << rows(t);
}

// 7: two tables that stay left of the title block go down beside it, on one sheet.
TEST(DrawFix2bWords, NarrowTablesGoDownBesideTheTitleBlock) {
  const auto table = [](const std::string& title, int n) {
    draw::Table t;
    t.title = title, t.headers = {"所", "高さ"};
    for (int k = 0; k < n; ++k) t.rows.push_back({"所 " + std::to_string(k), "+100"});
    return t;
  };
  draw::SheetSpec spec;
  spec.scale = 1, spec.paper = "A3", spec.frame = true;
  int two = 0, fits = 0;
  for (int n = 8; n < 24; ++n) {
    const auto one = draw::tablesSheet({table("高さの一覧", n), table("床の見切りの表", n)}, spec);
    ASSERT_TRUE(one);
    if (one->overflows) continue;
    ++fits;
    double least = 1e300;
    for (const auto& i : one->items)
      if (i.kind == draw::Item::Kind::Text && i.text.rfind("所 ", 0) == 0) least = std::min(least, i.points[0].Y());
    EXPECT_GT(least, 10.0);
    two += least < 42.0;  // lower than the title block's top
  }
  EXPECT_GT(fits, 0);
  EXPECT_GT(two, 0);
}
