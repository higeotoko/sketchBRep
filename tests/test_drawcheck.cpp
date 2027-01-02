// Lane drawcheck (docs/lanes/drawcheck.md): the drawing set's check finds what the two drafting reviews of the week found
// by eye (the structural sheets: the review's 11 high ones were not found by the words-on-words check), without saying
// so of a set that is right:
// - the marks a structural sheet draws have a sample of the same shape in its legend (A-5: the 小屋束 sample was an oblong);
// - the 基礎・土台伏図 draws the columns and the anchor bolts (A-1), an upper 床伏図 the columns below and the beams'
//   depths (A-2・A-3), the 小屋伏図 the roofs' falls and pitches (C-4), the 矩計図 the ground line and the foundation (A-7);
// - the statements the 施行規則 第1条の3 asks the plans and sections for (住宅用防災機器, 階段・手すり, 床高・防湿・換気孔);
// - the lines inside the paper, one kind of drawing at one scale (the elevations: review 1 A-1), the words' heights.
// Sheets made by hand here (not an example's), and a small house of the tests' own for the set as the app makes it.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
using draw::Item;
using draw::Pen;

namespace {

// A sheet of A3 at 1:`scale`: its frame, a legend's heading when asked (the samples added by the test).
draw::Sheet paper(double scale = 50) {
  draw::Sheet s;
  s.scale = scale;
  s.paper = "A3";
  Item frame;
  frame.kind = Item::Kind::Polyline;
  frame.pen = Pen::Frame;
  frame.closed = true;
  frame.points = {{10 * scale, 10 * scale}, {410 * scale, 10 * scale}, {410 * scale, 287 * scale}, {10 * scale, 287 * scale}};
  s.items.push_back(frame);
  return s;
}
Item words(const std::string& text, double x, double y, double scale, double height = 2.5, Pen pen = Pen::Text) {
  Item t;
  t.kind = Item::Kind::Text;
  t.pen = pen;
  t.text = text;
  t.height = height;
  t.points = {{x * scale, y * scale}};
  return t;
}
// A closed outline on paper (mm), as a mark is drawn: a ring of 24 points, a triangle, a square, an oblong.
Item mark(const std::string& form, double x, double y, double scale, double size = 1.6) {
  Item i;
  i.kind = Item::Kind::Polyline;
  i.pen = Pen::Visible;
  i.closed = true;
  const double r = size / 2;
  if (form == "ring")
    for (int k = 0; k < 24; ++k) i.points.push_back({(x + r * std::cos(k * M_PI / 12)) * scale, (y + r * std::sin(k * M_PI / 12)) * scale});
  else if (form == "triangle")
    i.points = {{x * scale, (y + r) * scale}, {(x - r * 0.87) * scale, (y - r / 2) * scale}, {(x + r * 0.87) * scale, (y - r / 2) * scale}};
  else if (form == "square")
    i.points = {{(x - r) * scale, (y - r) * scale}, {(x + r) * scale, (y - r) * scale}, {(x + r) * scale, (y + r) * scale}, {(x - r) * scale, (y + r) * scale}};
  else  // oblong
    i.points = {{(x - r) * scale, (y - r / 3) * scale}, {(x + r) * scale, (y - r / 3) * scale}, {(x + r) * scale, (y + r / 3) * scale}, {(x - r) * scale, (y + r / 3) * scale}};
  return i;
}
// The legend as appendLegend lays it: the heading, then rows of a sample and words; then the frame's title block.
void legend(draw::Sheet& s, const std::vector<std::pair<std::string, std::string>>& rows) {
  const double sc = s.scale;
  s.items.push_back(words("凡例", 30, 60, sc, 3.0));
  double y = 55;
  for (const auto& [form, name] : rows) {
    s.items.push_back(mark(form, 37, y, sc));
    s.items.push_back(words(name, 46, y, sc));
    y -= 5;
  }
  Item block;
  block.kind = Item::Kind::Line;
  block.pen = Pen::TitleBlock;
  block.points = {{300 * sc, 10 * sc}, {300 * sc, 60 * sc}};
  s.items.push_back(block);
}

std::vector<DrawingSetFinding> found(const DrawingSet& set, const std::string& kind, std::size_t sheet = DrawingSetFinding::kWholeSet) {
  Modeler m;
  std::vector<DrawingSetFinding> out;
  for (const auto& f : checkDrawingSetContents(m.document(), set))
    if (f.kind == kind && (sheet == DrawingSetFinding::kWholeSet || f.sheet == sheet)) out.push_back(f);
  return out;
}

void put(DrawingSet& set, const std::string& name, draw::Sheet sheet) {
  set.numbers.push_back("A-" + std::to_string(set.sheets.size()));
  set.names.push_back(name);
  set.sheets.push_back(std::move(sheet));
}

}  // namespace

// base506: a filled strip as thin as a line (a board's cut face between two posts) is no mark; a real filled oblong is.
TEST(DrawCheck, ABoardsCutFaceIsNoMark) {
  const auto told = [](double wide) {
    DrawingSet set;
    draw::Sheet plan = paper();
    Item strip = mark("oblong", 150, 200, 50, 1.0);
    strip.kind = Item::Kind::Fill;
    strip.points = {{150 * 50.0, 200 * 50.0}, {(150 + wide) * 50, 200 * 50.0}, {(150 + wide) * 50, 201.4 * 50}, {150 * 50.0, 201.4 * 50}};
    plan.items.push_back(strip);
    legend(plan, {{"ring", "換気扇"}});
    put(set, "1FL 天井伏図", plan);
    return found(set, "mark_not_in_legend").size();
  };
  EXPECT_EQ(told(0.17), 0u);
  EXPECT_EQ(told(0.5), 1u);
}

// A-5: a mark whose shape no legend sample has (the 小屋束 ○ with an oblong sample), and the oblong sample drawn nowhere.
TEST(DrawCheck, AMarkTheLegendHasNoSampleOfIsFound) {
  DrawingSet set;
  draw::Sheet roof = paper();
  for (int k = 0; k < 4; ++k) roof.items.push_back(mark("ring", 120 + 20 * k, 200, 50, 1.2));
  legend(roof, {{"oblong", "小屋束"}});
  put(set, "小屋伏図", roof);
  const auto marks = found(set, "mark_not_in_legend");
  ASSERT_EQ(marks.size(), 1u);
  EXPECT_EQ(marks[0].severity, "error");
  EXPECT_NE(marks[0].text.find("4 か所"), std::string::npos) << marks[0].text;
  EXPECT_EQ(found(set, "legend_sample_unused").size(), 1u) << "the oblong sample";
  // The legend drawn as the marks: nothing found.
  DrawingSet right;
  draw::Sheet same = paper();
  for (int k = 0; k < 4; ++k) same.items.push_back(mark("ring", 120 + 20 * k, 200, 50, 1.2));
  legend(same, {{"ring", "小屋束"}});
  put(right, "小屋伏図", same);
  EXPECT_TRUE(found(right, "mark_not_in_legend").empty());
  EXPECT_TRUE(found(right, "legend_sample_unused").empty());
  // A structural sheet with marks and no legend at all.
  DrawingSet none;
  draw::Sheet bare = paper();
  bare.items.push_back(mark("triangle", 120, 200, 50));
  put(none, "基礎・土台伏図", bare);
  const auto noLegend = found(none, "mark_not_in_legend");
  ASSERT_EQ(noLegend.size(), 1u);
  EXPECT_NE(noLegend[0].text.find("凡例がありません"), std::string::npos);
  // A plan's fixtures are not asked for a legend (only the structural sheets' marks).
  DrawingSet plan;
  draw::Sheet p = paper(100);
  p.items.push_back(mark("square", 120, 200, 100));
  put(plan, "1FL 平面図", p);
  EXPECT_TRUE(found(plan, "mark_not_in_legend").empty());
}

// A-1・A-2・A-3・C-4・A-7: each structural sheet without what it must show, and with it.
TEST(DrawCheck, TheStructuralSheetsShowWhatTheyMust) {
  DrawingSet set;
  put(set, "基礎・土台伏図（1/2：Y1～Y6）", paper());
  put(set, "基礎・土台伏図（2/2：Y6～Y11）", paper());
  draw::Sheet floor2 = paper();
  floor2.items.push_back(words("G06", 100, 100, 50));
  floor2.items.push_back(words("B02 150", 120, 100, 50));
  put(set, "2階床伏図", floor2);
  put(set, "小屋伏図", paper());
  put(set, "矩計図", paper(30));
  const auto missing = found(set, "structure_missing");
  const auto on = [&](std::size_t sheet, const std::string& what) {
    return std::count_if(missing.begin(), missing.end(), [&](const DrawingSetFinding& f) { return f.sheet == sheet && f.other.find(what) != std::string::npos; });
  };
  EXPECT_EQ(on(0, "柱"), 1) << "the columns, once for the two pages";
  EXPECT_EQ(on(0, "M12"), 1);
  EXPECT_EQ(on(0, "M16"), 1);
  EXPECT_EQ(on(1, "柱"), 0) << "said on the first page only";
  EXPECT_EQ(on(2, "下の階の柱"), 1);
  EXPECT_EQ(on(2, "G06"), 1) << "the beam with no depth";
  EXPECT_EQ(on(2, "B02"), 0) << "the beam with its depth";
  EXPECT_EQ(on(3, "流れの矢印"), 1);
  EXPECT_EQ(on(4, "地盤面"), 1);
  EXPECT_EQ(on(4, "基礎の高さ"), 1);
  for (const auto& f : missing) EXPECT_EQ(f.severity, "error") << f.text;

  // The same sheets drawing it all: nothing found.
  DrawingSet right;
  draw::Sheet found1 = paper();
  found1.symbols = {"frame_column", "anchor_bolt"};
  found1.items.push_back(words("ホールダウン用アンカーボルト：1階の柱脚に引き寄せ金物（（へ）〜（ぬ））の要る柱はありません（柱頭柱脚金物算定表）。", 30, 270, 50));
  put(right, "基礎・土台伏図", found1);
  draw::Sheet upper = paper();
  upper.symbols = {"lower_column"};
  upper.items.push_back(words("G06 240", 100, 100, 50));
  put(right, "2階床伏図", upper);
  draw::Sheet roofs = paper();
  roofs.symbols = {"roof_fall"};
  roofs.items.push_back(words("4/10", 100, 100, 50));
  put(right, "小屋伏図（1/2：Y1～Y6）", roofs);
  put(right, "小屋伏図（2/2：Y6～Y11）", paper());  // read with its first page
  draw::Sheet kana = paper(30);
  Item ground;
  ground.kind = Item::Kind::Line;
  ground.pen = Pen::Ground;
  ground.points = {{1500, 3000}, {9000, 3000}};
  kana.items.push_back(ground);
  kana.items.push_back(words("▽GL", 20, 100, 30, 2.5, Pen::Level));
  kana.items.push_back(words("▽基礎天端", 20, 115, 30, 2.5, Pen::Level));
  put(right, "矩計図", kana);
  for (const auto& f : found(right, "structure_missing")) ADD_FAILURE() << right.names[f.sheet] << ": " << f.text;
  // The N値 not worked out: the anchors' absence 未評価, a warning.
  DrawingSet unknown;
  draw::Sheet f2 = paper();
  f2.symbols = {"frame_column", "anchor_bolt"};
  f2.items.push_back(words("ホールダウン用アンカーボルト：N値計算の結果が無いので描いていません（柱頭柱脚金物算定表）。", 30, 270, 50));
  put(unknown, "基礎・土台伏図", f2);
  const auto notEvaluated = found(unknown, "structure_missing");
  ASSERT_EQ(notEvaluated.size(), 1u);
  EXPECT_EQ(notEvaluated[0].severity, "warning");
  EXPECT_NE(notEvaluated[0].text.find("未評価"), std::string::npos);
}

// Review 1 A-1: the elevations at two scales (an error); a 断面図 apart (a warning); and the sheets at one scale.
TEST(DrawCheck, OneKindOfDrawingAtOneScale) {
  DrawingSet set;
  put(set, "南立面図", paper(150));
  put(set, "東立面図", paper(100));
  put(set, "北立面図", paper(100));
  put(set, "西立面図", paper(100));
  put(set, "A-A 断面図", paper(100));
  put(set, "B-B 断面図", paper(50));
  put(set, "配置図", paper(200));
  const auto mismatched = found(set, "scale_mismatch");
  ASSERT_EQ(mismatched.size(), 2u);
  EXPECT_EQ(mismatched[0].sheet, 0u);
  EXPECT_EQ(mismatched[0].severity, "error");
  EXPECT_EQ(mismatched[0].other, "1:150");
  EXPECT_EQ(mismatched[1].severity, "warning") << "the sections: as many at each, the larger drawing kept";
}

// The drawing's lines beyond the paper (an error) or the frame (a warning); words under 2.5 mm (a warning), the words of a
// mark inside it left alone.
TEST(DrawCheck, LinesOffThePaperAndSmallWords) {
  DrawingSet set;
  draw::Sheet s = paper(100);
  Item through;
  through.kind = Item::Kind::Line;
  through.points = {{20000, 20000}, {45000, 20000}};  // 450 mm on paper: past the 420 mm sheet
  s.items.push_back(through);
  Item margin;
  margin.kind = Item::Kind::Line;
  margin.points = {{500, 20000}, {3000, 20000}};  // 5 mm from the edge: in the margin
  s.items.push_back(margin);
  s.items.push_back(words("注記の字", 100, 150, 100, 2.0));
  s.items.push_back(words("読める字", 100, 160, 100, 2.5));
  s.items.push_back(mark("ring", 200, 150, 100, 3.4));
  s.items.push_back(words("煙", 200, 150, 100, 1.9));
  put(set, "1FL 平面図", s);
  const auto off = found(set, "drawing_off_paper");
  ASSERT_EQ(off.size(), 1u);
  EXPECT_EQ(off[0].severity, "error");
  ASSERT_EQ(found(set, "drawing_off_frame").size(), 1u);
  const auto small = found(set, "small_text");
  ASSERT_EQ(small.size(), 1u);
  EXPECT_EQ(small[0].other, "注記の字");
  EXPECT_NE(small[0].text.find("1 か所"), std::string::npos) << small[0].text;
  EXPECT_EQ(small[0].severity, "warning");
}

// The statements of 施行規則 第1条の3 (表二 (十六)・(六十五), 表一 (ろ)): asked of a set that has plans; found on any sheet
// counts (第6項); a table's 「未入力」 does not count.
TEST(DrawCheck, TheStatementsTheRulesAskFor) {
  DrawingSet set;
  put(set, "1FL 平面図", paper(100));
  put(set, "南立面図", paper(100));
  put(set, "東立面図", paper(100));
  draw::Sheet aa = paper(100);
  for (const char* w : {"▽GL", "▽1FL", "CH 2400", "軒の出 600", "軒高 6,200"}) aa.items.push_back(words(w, 50, 100, 100));
  put(set, "A-A 断面図", aa);
  put(set, "B-B 断面図", paper(100));
  put(set, "1階床伏図", paper(50));
  draw::Sheet specs = paper(100);
  specs.items.push_back(words("換気孔 4000 mm ごと・300 cm²・ねずみよけ未入力", 50, 100, 100, 3.0));
  put(set, "構造詳細図（仕様）", specs);
  const auto missing = found(set, "statement_missing");
  std::vector<std::string> what;
  for (const auto& f : missing) what.push_back(f.other);
  const auto has = [&](const std::string& w) { return std::find(what.begin(), what.end(), w) != what.end(); };
  EXPECT_TRUE(has("住宅用防災機器"));
  EXPECT_TRUE(has("防湿方法"));
  EXPECT_FALSE(has("換気孔")) << "on the 構造詳細図（仕様）: another drawing counts (第6項)... but the row says ねずみよけ未入力";
  EXPECT_TRUE(has("ねずみよけ")) << "未入力 is not stated";
  EXPECT_FALSE(has("地盤面"));
  EXPECT_FALSE(has("軒の出"));
  EXPECT_FALSE(has("手すり")) << "no stairs in the model: not asked";
  for (const auto& f : missing) {
    if (f.other == "設計者の氏名") continue;  // lane rule13b: the model has no designer given (a warning, its own test)
    EXPECT_EQ(f.severity, "error");
    EXPECT_NE(f.basis.find("施行規則 第1条の3"), std::string::npos) << f.basis;
    EXPECT_NE(f.basis.find("e-Gov"), std::string::npos) << "the law's words read on e-Gov";
  }
  // A table's row whose 内容 is left 未入力: its title does not say it.
  {
    DrawingSet table;
    put(table, "1FL 平面図", paper(100));
    put(table, "1階床伏図", paper(50));
    draw::Sheet rows = paper(100);
    rows.items.push_back(words("床の高さ・防湿方法", 50, 200, 100, 3.0));
    rows.items.push_back(words("未入力", 150, 200, 100, 3.0));
    // the row's rule under it, as drawTable draws every row (lane bugfix2: one table's row is read by its rule)
    Item under;
    under.kind = Item::Kind::Line;
    under.pen = Pen::Visible;
    under.points = {{40 * 100.0, 198 * 100.0}, {200 * 100.0, 198 * 100.0}};
    rows.items.push_back(under);
    put(table, "仕様表（建築基準法関係）", rows);
    bool told = false;
    for (const auto& f : found(table, "statement_missing")) told = told || f.other == "防湿方法";
    EXPECT_TRUE(told) << "the row's title alone";
    table.sheets[2].items[2].text = "木造の床：1FL は GL から 600 mm。防湿フィルム";
    told = false;
    for (const auto& f : found(table, "statement_missing")) told = told || f.other == "防湿方法";
    EXPECT_FALSE(told) << "its 内容 given";
  }
  // A detector drawn on a plan: said.
  set.sheets[0].symbols.insert("device:smoke_detector|");
  set.sheets[5].items.push_back(words("床下防湿：防湿フィルム 0.1 mm", 100, 100, 50));
  set.sheets[6].items.push_back(words("・ねずみの侵入を防ぐ設備あり", 50, 90, 100, 3.0));
  what.clear();
  for (const auto& f : found(set, "statement_missing")) what.push_back(f.other);
  EXPECT_FALSE(has("住宅用防災機器"));
  EXPECT_FALSE(has("防湿方法"));
  EXPECT_FALSE(has("ねずみよけ"));
}

// 模擬審査 S-3: the 矩計図 wrote 「地盤面 −37」 (from the model's 0) where the sections and elevations wrote 「平均地盤面 +63」
// (from the KBM): one level, two heights. A level's name and its height are words of the level's pen on one line; levels
// at one height share it (「GL・基礎天端」). Told on the sheets of the fewer; the same heights everywhere, nothing.
TEST(DrawCheck, OneLevelIsAtOneHeightOnEverySheet) {
  const auto level = [](draw::Sheet& s, const std::string& name, const std::string& height, double y) {
    s.items.push_back(words(name, 40, y, s.scale, 2.5, Pen::Level));
    s.items.push_back(words(height, 60, y, s.scale, 2.5, Pen::Level));
  };
  const auto sheetOf = [&](double scale, const std::string& ground) {
    draw::Sheet s = paper(scale);
    level(s, "平均地盤面", ground, 100);
    level(s, "GL・基礎天端", "+100", 104);
    level(s, "1FL", "+700", 120);
    s.items.push_back(words("+63", 200, 100, scale));  // a dimension's value, not a level's words
    return s;
  };
  DrawingSet set;
  put(set, "A-A 断面図", sheetOf(100, "+63"));
  put(set, "南立面図", sheetOf(100, "+63"));
  put(set, "矩計図", sheetOf(30, "-37"));
  const auto told = found(set, "height_mismatch");
  ASSERT_EQ(told.size(), 1u);
  EXPECT_EQ(told[0].sheet, 2u) << "the 矩計図: the fewer";
  EXPECT_EQ(told[0].severity, "error");
  EXPECT_EQ(told[0].other, "地盤面 −37");
  EXPECT_NE(told[0].text.find("+63"), std::string::npos) << told[0].text;
  EXPECT_NE(told[0].basis.find("第2条第2項"), std::string::npos);
  set.sheets[2] = sheetOf(30, "+63");
  EXPECT_TRUE(found(set, "height_mismatch").empty());
  // A floor at two heights: told as well (the GL and the floors are compared, the 基礎天端 not).
  set.sheets[1].items[6].text = "+600";
  const auto floor = found(set, "height_mismatch");
  ASSERT_EQ(floor.size(), 1u);
  EXPECT_EQ(floor[0].other, "1FL +600");
}

// 模擬審査 S-5: the elevations wrote the 外壁 in the 延焼のおそれのある部分 and not the 軒裏 over it (施行規則 表一（ろ）
// 立面図「延焼のおそれのある部分の外壁及び軒裏の構造」): an error; written 未入力: a warning (input still to come).
TEST(DrawCheck, TheElevationsStateTheEaves) {
  DrawingSet set;
  put(set, "1FL 平面図", paper(100));
  draw::Sheet south = paper(100);
  south.items.push_back(words("延焼のおそれのある部分の外壁：防火構造 （告示1359号 第1第1号ホ(3)(i)(ロ)・(ii)(ト)）", 100, 150, 100));
  put(set, "南立面図", south);
  put(set, "北立面図", paper(100));
  const auto eaves = [&]() {
    std::vector<DrawingSetFinding> out;
    for (const auto& f : found(set, "statement_missing"))
      if (f.other == "軒裏の構造") out.push_back(f);
    return out;
  };
  ASSERT_EQ(eaves().size(), 1u);
  EXPECT_EQ(eaves()[0].severity, "error");
  EXPECT_NE(eaves()[0].basis.find("立面図"), std::string::npos);
  set.sheets[1].items.push_back(words("延焼のおそれのある部分の軒裏の構造：未入力", 100, 180, 100));
  ASSERT_EQ(eaves().size(), 1u);
  EXPECT_EQ(eaves()[0].severity, "warning");
  EXPECT_NE(eaves()[0].text.find("未入力"), std::string::npos);
  set.sheets[1].items.back().text = "延焼のおそれのある部分の軒裏：防火構造 （告示1359号 第2第3号（ホ(3)(ii)(ロ)））";
  EXPECT_TRUE(eaves().empty());
}

// The page's name: 「基礎・土台伏図（1/2：Y1～Y6）」 is the 基礎・土台伏図; 「小屋伏図（桁の高さ）」 keeps its words.
TEST(DrawCheck, SheetBaseNames) {
  EXPECT_EQ(sheetBaseName("基礎・土台伏図（1/2：Y1～Y6）"), "基礎・土台伏図");
  EXPECT_EQ(sheetBaseName("仕様表（建築基準法関係）（1/2）"), "仕様表（建築基準法関係）");
  EXPECT_EQ(sheetBaseName("小屋伏図（桁の高さ）"), "小屋伏図（桁の高さ）");
  EXPECT_EQ(sheetBaseName("南立面図"), "南立面図");
}

// The command: every finding has a severity; the counts of errors and warnings; content false leaves the new kinds out.
TEST(DrawCheck, TheCommandTellsTheSeverities) {
  Modeler m;
  api::CommandApi api{m};
  const auto run = [&](const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  };
  run("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}}}});
  run("create_wall", {{"points", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}})}, {"base", 500}, {"height", 2500}});
  run("create_slab", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"top", 500}, {"thickness", 200}});
  const json r = run("check_drawing_set");
  ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 500);
  const json& res = r.at("result");
  int errors = 0, warnings = 0, statements = 0;
  for (const auto& s : res.at("sheets"))
    for (const auto& f : s.at("findings")) {
      const std::string sev = f.value("severity", std::string());
      EXPECT_TRUE(sev == "error" || sev == "warning") << f.dump();
      errors += sev == "error";
      warnings += sev == "warning";
      statements += f.value("kind", std::string()) == "statement_missing";
    }
  for (const auto& f : res.at("model")) {
    errors += f.value("severity", std::string()) == "error";
    warnings += f.value("severity", std::string()) == "warning";
  }
  EXPECT_EQ(res.value("errors", -1), errors);
  EXPECT_EQ(res.value("warnings", -1), warnings);
  EXPECT_GE(statements, 1) << "no 住宅用防災機器 on the plan";
  const json words = run("check_drawing_set", {{"content", false}});
  for (const auto& s : words.at("result").at("sheets"))
    for (const auto& f : s.at("findings")) EXPECT_NE(f.value("kind", std::string()), "statement_missing");
}

// Lane drawcheck §11 (small_text: 例題E〜I の 455・455、170 by 448): the grid's spans narrower than their values, side by side,
// keep their values at the readable height (beside their span, else on the other side of the line), on no other word and
// across no line; the sheet check then finds no small word among them.
TEST(DrawCheck, NarrowSpansSideBySideKeepTheReadableHeight) {
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  };
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 455, 455, 455, 455, 910}}, {"y_spacings", {910, 455, 455, 910}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {3640, 0}, {3640, 2730}, {0, 2730}, {0, 0}})}, {"thickness", 120}, {"height", 2700}});
  draw::ViewSpec spec = draw::planView(1100);
  spec.paperScale = 100;
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  draw::SheetSpec sheetSpec;
  sheetSpec.scale = 100;
  const auto sheet = draw::layoutSheet(*view, sheetSpec);
  ASSERT_TRUE(sheet) << sheet.error();
  int narrow = 0;
  for (const Item& i : sheet->items)
    if (i.kind == Item::Kind::Text && i.pen == Pen::Dimension) {
      EXPECT_GE(i.height, 2.5 - 1e-6) << i.text;
      narrow += i.text == "455";
    }
  EXPECT_GE(narrow, 6);  // 4 across and 2 up the sheet, at least on one side each
  for (const auto& f : draw::checkSheet(*sheet, 100000))
    if (f.kind == "text_on_text" || f.kind == "line_through_text") EXPECT_NE(f.text, "455") << f.kind << " " << f.other;
  DrawingSet set;
  put(set, "1FL 平面図", *sheet);
  EXPECT_TRUE(found(set, "small_text").empty());
}

// Lane drawcheck §12 (ペルソナ 2 G-02): a part past the site's boundary: on the road's side an error (法第44条第1項), on a
// neighbour's a warning, with how far; in stage 6 too; nothing when within.
TEST(DrawCheck, PartsPastTheSiteBoundaryAreTold) {
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  };
  const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {10000, 0, 0}, {10000, 12000, 0}, {0, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {10000, 0, 0}}, {"source", "道路台帳"}, {"width_m", 6}});
  ok("create_wall", {{"points", {{2000, 3000}, {8000, 3000}}}, {"thickness", 120}, {"height", 2700}});
  EXPECT_TRUE(siteOverhangs(m.document()).empty());
  ok("create_wall", {{"points", {{-400, 6000}, {3000, 6000}}}, {"thickness", 120}, {"height", 2700}});  // 400 past the west side
  ok("create_wall", {{"points", {{5000, -300}, {5000, 2000}}}, {"thickness", 120}, {"height", 2700}});  // 300 into the road
  const auto over = siteOverhangs(m.document());
  ASSERT_EQ(over.size(), 2u);
  int road = 0, neighbour = 0;
  for (const auto& o : over) {
    if (o.road) {
      ++road;
      EXPECT_NEAR(o.overMm, 300, 1.0);
      EXPECT_NE(siteOverhangText(o).find("第44条"), std::string::npos);
    } else {
      ++neighbour;
      EXPECT_NEAR(o.overMm, 400, 1.0);
    }
  }
  EXPECT_EQ(road, 1);
  EXPECT_EQ(neighbour, 1);
  int inStage6 = 0;
  const json stage6 = ok("permit_checks", {{"stage", 6}});
  for (const auto& r : stage6["rows"])
    if (r.value("item", std::string()).rfind("敷地境界を越える部分", 0) == 0) {
      ++inStage6;
      EXPECT_TRUE(r["state"] == "規定外" || r["state"] == "要確認") << r.dump();
    }
  EXPECT_EQ(inStage6, 2);
  EXPECT_EQ(drawingFindingSeverity("over_site_boundary"), "error");
}

// ---- Lane bugfix2 (コードレビュー 1220) ----

namespace {
Item rule(double x0, double x1, double y, double scale) {
  Item l;
  l.kind = Item::Kind::Line;
  l.pen = Pen::Visible;
  l.points = {{x0 * scale, y * scale}, {x1 * scale, y * scale}};
  return l;
}
Item level(const std::string& text, double x, double y, double scale) { return words(text, x, y, scale, 2.5, Pen::Level); }
}  // namespace

// 17: a roof framing plan's pitch is not read off the title block's date (「2026/10/05」) nor a date-like 「12/10」.
TEST(DrawCheck, ADateIsNotARoofsPitch) {
  DrawingSet set;
  draw::Sheet roof = paper();
  roof.symbols.insert("roof_fall");
  roof.items.push_back(words("2026/10/05", 350, 20, 50, 2.5, Pen::TitleBlock));
  put(set, "小屋伏図", roof);
  ASSERT_EQ(found(set, "structure_missing").size(), 1u);
  set.sheets[0].items.push_back(words("4/10", 200, 150, 50));
  EXPECT_TRUE(found(set, "structure_missing").empty());
}

// 22: a 「未入力」 of another table beside it (no rule of one table under both) does not make a section's 「GL」 a blank row.
TEST(DrawCheck, ABlankOfTheTableBesideIsNotThisRows) {
  const auto set = [](bool oneTable) {
    DrawingSet s;
    put(s, "1FL 平面図", paper(100));
    draw::Sheet sec = paper(100);
    sec.items.push_back(words("GL", 50, 150, 100));
    sec.items.push_back(words("未入力", 300, 150, 100));
    if (oneTable) sec.items.push_back(rule(40, 320, 148, 100));
    for (const char* w : {"1FL", "CH2400", "軒の出 600", "軒高 6,000"}) sec.items.push_back(words(w, 50, 120 - 10.0 * sec.items.size(), 100));
    put(s, "A-A 断面図", sec);
    put(s, "B-B 断面図", sec);
    return s;
  };
  const auto groundMissing = [](const DrawingSet& s) {
    for (const auto& f : found(s, "statement_missing"))
      if (f.other == "地盤面") return true;
    return false;
  };
  EXPECT_FALSE(groundMissing(set(false)));
  EXPECT_TRUE(groundMissing(set(true)));  // one table's row: its blank is the GL's
}

// 25: one level at two heights on as many sheets each (a section and a 矩計図): both told, neither taken as right.
TEST(DrawCheck, AHeightTieIsToldOnBothSides) {
  DrawingSet set;
  draw::Sheet sec = paper(100), kana = paper(30);
  sec.items.push_back(level("平均地盤面", 50, 100, 100));
  sec.items.push_back(level("+63", 70, 100, 100));
  kana.items.push_back(level("地盤面", 50, 100, 30));
  kana.items.push_back(level("−37", 70, 100, 30));
  put(set, "A-A 断面図", sec);
  put(set, "矩計図", kana);
  EXPECT_EQ(found(set, "height_mismatch", 0).size(), 1u);
  EXPECT_EQ(found(set, "height_mismatch", 1).size(), 1u);
}

// 26: a ◎ (a ring in a ring) whose legend has only a ○ is not the ○: the sample differs.
TEST(DrawCheck, ARingInARingIsNotARing) {
  DrawingSet set;
  draw::Sheet plan = paper();
  plan.items.push_back(mark("ring", 150, 150, 50, 2.4));
  plan.items.push_back(mark("ring", 150, 150, 50, 1.2));
  legend(plan, {{"ring", "アンカーボルト"}});
  put(set, "基礎・土台伏図", plan);
  EXPECT_EQ(found(set, "legend_sample_differs").size(), 1u);
}

// Lane drawfix 2026-12-20 (S3 日本住宅・木材技術センター「確認申請図書の作成例（構造図）」p.4 小屋伏図: the 小屋束's small ○
// drawn over the 下階柱's ×, and the legend's rows each alone): a 小屋束 over a 通し柱 (its small ring in the column's
// large one) is read as the two samples drawn over each other. Rings of one size at one point, and a ring with a △ (an
// M12 and an M16 at one point), are told as before.
TEST(DrawCheck, ARoofPostOverAThroughColumnIsTheTwoSamplesDrawnOver) {
  const auto sheetWith = [](const std::vector<std::pair<std::string, double>>& drawn,
                            const std::vector<std::tuple<std::string, std::string, double>>& rows) {
    DrawingSet set;
    draw::Sheet roof = paper();
    for (const auto& [form, size] : drawn) roof.items.push_back(mark(form, 150, 150, 50, size));
    roof.items.push_back(words("凡例", 30, 60, 50, 3.0));
    double y = 55;
    for (const auto& [form, name, size] : rows) {
      roof.items.push_back(mark(form, 37, y, 50, size));
      roof.items.push_back(words(name, 46, y, 50));
      y -= 5;
    }
    Item block;
    block.kind = Item::Kind::Line;
    block.pen = Pen::TitleBlock;
    block.points = {{300 * 50.0, 10 * 50.0}, {300 * 50.0, 60 * 50.0}};
    roof.items.push_back(block);
    put(set, "小屋伏図", roof);
    return set;
  };
  const auto quiet = [](const DrawingSet& set) {
    return found(set, "legend_sample_differs").empty() && found(set, "mark_not_in_legend").empty() &&
           found(set, "legend_sample_unused").empty();
  };
  // the 通し柱's large ○ (3.0) and the 小屋束's small ○ (1.2), each a row of the legend
  EXPECT_TRUE(quiet(sheetWith({{"ring", 3.0}, {"ring", 1.2}}, {{"ring", "通し柱", 3.0}, {"ring", "小屋束", 1.2}})));
  // the 通し柱 at 1:50 with a larger ring than its sample (3.9): still its sample
  EXPECT_TRUE(quiet(sheetWith({{"ring", 3.9}, {"ring", 1.2}}, {{"ring", "通し柱", 3.0}, {"ring", "小屋束", 1.2}})));
  // the marks drawn for 1:100 on a 1:50 sheet (both twice their samples): the same proportion, still the two samples
  EXPECT_TRUE(quiet(sheetWith({{"ring", 6.0}, {"ring", 2.4}}, {{"ring", "通し柱", 3.0}, {"ring", "小屋束", 1.2}})));
  // only the small sample: the large ring is in no row
  EXPECT_EQ(found(sheetWith({{"ring", 3.0}, {"ring", 1.2}}, {{"ring", "小屋束", 1.2}}), "legend_sample_differs").size(), 1u);
  // two rings of one size at one point (two marks of one kind, or one drawn twice): told as before
  EXPECT_EQ(found(sheetWith({{"ring", 1.2}, {"ring", 1.3}}, {{"ring", "アンカーボルト M12", 1.2}, {"ring", "小屋束", 1.3}}),
                  "legend_sample_differs").size(),
            1u);
  // an M12's ○ and an M16's △ at one point: told as before
  EXPECT_EQ(found(sheetWith({{"triangle", 2.4}, {"ring", 1.2}}, {{"ring", "アンカーボルト M12", 1.2}, {"triangle", "アンカーボルト M16", 2.4}}),
                  "legend_sample_differs").size(),
            1u);
}

// 7・8・24: the parts past the site, measured as the boundary is: a 2項 road's setback line (2 m from the road's centre),
// a corner's two edges alike (the road's among them), an edge across a 旗竿地's inner corner.
TEST(DrawCheck, PartsPastTheSetbackCornerAndInnerCornerAreTold) {
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  };
  {  // 7: a 2項 road 3.6 m wide on the south: its setback line 200 mm in; a wall's end 150 mm from the edge is 50 mm over it
    const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {10000, 0, 0}, {10000, 12000, 0}, {0, 12000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
    ok("set_site_road", {{"start", {0, 0, 0}}, {"end", {10000, 0, 0}}, {"source", "道路台帳"}, {"width_m", 3.6}, {"kind", "法第42条第2項道路"}});
    ok("create_wall", {{"points", {{5000, 150}, {5000, 3000}}}, {"thickness", 120}, {"height", 2700}});
    const auto over = siteOverhangs(m.document());
    ASSERT_EQ(over.size(), 1u);
    EXPECT_TRUE(over.front().road);
    EXPECT_NEAR(over.front().overMm, 50, 2.0);
  }
}

TEST(DrawCheck, ACornerPartIsToldOnBothEdges) {
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  };
  // 8: the road on the last edge (v3 -> v0, the west); a wall out past the south-west corner, diagonally
  const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {10000, 0, 0}, {10000, 12000, 0}, {0, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {0, 12000, 0}}, {"end", {0, 0, 0}}, {"source", "道路台帳"}, {"width_m", 6}});
  ok("create_wall", {{"points", {{-400, -400}, {2000, 2000}}}, {"thickness", 120}, {"height", 2700}});
  bool road = false, south = false;
  for (const auto& o : siteOverhangs(m.document())) {
    road = road || o.road;
    south = south || (!o.road && o.edge == 0);
  }
  EXPECT_TRUE(road) << "the road's edge (the last one) is told";
  EXPECT_TRUE(south);
}

TEST(DrawCheck, AnEdgeAcrossAnInnerCornerIsTold) {
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  };
  // 24: an L-shaped site; a wall from one arm to the other across the notch, its corners all on the site
  const std::string site = ok("create_polygon", {{"points", {{0, 0, 0}, {10000, 0, 0}, {10000, 5000, 0}, {5000, 5000, 0}, {5000, 12000, 0},
                                                             {0, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("create_wall", {{"points", {{4000, 8000}, {8000, 4000}}}, {"thickness", 120}, {"height", 2700}});
  EXPECT_FALSE(siteOverhangs(m.document()).empty());
}

// 15・6: 「1階」「1F」 are storeys as 「1FL」 is; a level whose name says none is told once for the set (not lost: no sheet).
TEST(DrawCheck, StoreyNamesAreReadAlikeAndTheUnreadAreTold) {
  EXPECT_EQ(floorLevelStorey("1FL"), 1);  // lane bugfix4: the one reading (was storeyOfLevelName; the same values)
  EXPECT_EQ(floorLevelStorey("2F"), 2);
  EXPECT_EQ(floorLevelStorey("1階"), 1);
  EXPECT_EQ(floorLevelStorey("１階"), 1);
  EXPECT_EQ(floorLevelStorey("木造架構 1 2FL"), 2);
  EXPECT_EQ(floorLevelStorey("GL"), 0);
  EXPECT_EQ(floorLevelStorey("RFL"), 0);
  EXPECT_EQ(floorLevelStorey("基礎天端"), 0);
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  };
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "床"}, {"elevation", 3400}}}}});
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}, {"base", 500}});
  const json r = ok("check_drawing_set", {{"limit", 1}});
  bool told = false;
  for (const auto& f : r.at("model")) told = told || f.at("kind") == "height_unchecked";
  EXPECT_TRUE(told) << r.at("model").dump().substr(0, 800);
}

// 5: every finding counted whatever 'limit' is; only the list is cut, the errors first.
TEST(DrawCheck, TheLimitCutsTheListNotTheCount) {
  Modeler m;
  api::CommandApi api{m};
  const auto ok = [&](const std::string& command, json args) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  };
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  const json one = ok("check_drawing_set", {{"limit", 1}}), all = ok("check_drawing_set", {{"limit", 100000}});
  EXPECT_EQ(one.at("total"), all.at("total"));
  EXPECT_EQ(one.at("errors"), all.at("errors"));
  EXPECT_EQ(one.at("warnings"), all.at("warnings"));
  for (std::size_t i = 0; i < one.at("sheets").size(); ++i) {
    const json& s = one.at("sheets")[i];
    EXPECT_LE(s.at("findings").size(), 1u);
    const json& whole = all.at("sheets")[i].at("findings");
    if (!whole.empty() && std::any_of(whole.begin(), whole.end(), [](const json& f) { return f.at("severity") == "error"; }))
      EXPECT_EQ(s.at("findings")[0].at("severity"), "error") << s.at("name");
  }
}

// 23: the 令第22条 ただし書 only when one text says it (「令第22条ただし書」), not the two words apart in the set.
TEST(DrawCheck, TheProvisoIsReadInOnePlace) {
  const auto set = [](const std::vector<std::string>& notes) {
    DrawingSet s;
    put(s, "1FL 平面図", paper(100));
    draw::Sheet sec = paper(100);
    double y = 200;
    for (const char* w : {"GL", "1FL", "CH2400", "軒の出 600", "軒高 6,000", "防湿フィルム"}) sec.items.push_back(words(w, 50, y -= 10, 100));
    for (const auto& n : notes) sec.items.push_back(words(n, 50, y -= 10, 100));
    put(s, "A-A 断面図", sec);
    put(s, "B-B 断面図", sec);
    put(s, "1階床伏図", paper(50));
    return s;
  };
  const auto ventMissing = [](const DrawingSet& s) {
    for (const auto& f : found(s, "statement_missing"))
      if (f.other == "換気孔") return true;
    return false;
  };
  EXPECT_TRUE(ventMissing(set({"階段は令第23条のただし書", "床の高さは令第22条"})));
  EXPECT_FALSE(ventMissing(set({"床下はコンクリートで覆う（令第22条ただし書）"})));
}
