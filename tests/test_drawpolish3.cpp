// Lane drawpolish3 (docs/lanes/drawpolish3.md): small tables on one sheet; a column's joint written by its own column; no
// leader hidden along a line; an elevation's window heights of one window; what does not fit, and what is 規定外, in the
// 着工前に確かめる事.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SiteFit.h"
#include "sbr/doc/WorkSetWords.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
constexpr double M = 910.0;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
draw::Item line(draw::Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  draw::Item i;
  i.kind = draw::Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}
draw::Table small(const std::string& title) {
  draw::Table t;
  t.title = title;
  t.headers = {"項目", "内容"};
  t.rows = {{"一", title + "の値"}, {"二", "値"}};
  return t;
}
const draw::Item* words(const draw::Sheet& s, const std::string& text) {
  for (const draw::Item& i : s.items)
    if (i.kind == draw::Item::Kind::Text && i.text == text) return &i;
  return nullptr;
}
gp_Pnt2d at(const draw::Sheet& s, const std::string& text) {
  const draw::Item* i = words(s, text);
  EXPECT_NE(i, nullptr) << text;
  return i ? i->points.front() : gp_Pnt2d(1e9, 1e9);
}
}  // namespace

TEST(SmallTables, StandOnOneSheetOneUnderTheOther) {
  draw::SheetSpec spec;
  spec.paper = "A3";
  std::vector<draw::Table> tables;
  tables.push_back(small("造作表"));
  tables.push_back(small("手すり表"));
  const auto laid = draw::tablesSheet(tables, spec);
  ASSERT_TRUE(laid) << laid.error();
  EXPECT_GT(at(*laid, "造作表の値").Y(), at(*laid, "手すり表の値").Y());
  std::vector<draw::Table> one;
  one.push_back(tables.front());
  const auto alone = draw::tableSheet(tables.front(), spec), same = draw::tablesSheet(one, spec);
  ASSERT_TRUE(alone && same);
  EXPECT_EQ(alone->items.size(), same->items.size());
}

// Lane examplefix4 (例題N の 仕様表（4/4）): a page fitted to the paper with room for sheet numbers still fits when they are written
// and its cells are narrower: its notes are not put in more lines for that.
TEST(SmallTables, APageFittedStaysOnItsPaperWithNarrowerCells) {
  draw::SheetSpec spec;
  spec.paper = "A3";
  std::string wide, narrow, note;
  for (int i = 0; i < 52; ++i) wide += "図";
  for (int i = 0; i < 44; ++i) narrow += "図";
  for (int i = 0; i < 400; ++i) note += "注";
  draw::Table t = small("仕様表");
  t.rows.front()[1] = wide;
  t.notes = {note};
  std::vector<draw::Table> page = draw::fitTable(t, spec);
  ASSERT_EQ(page.size(), 1u);
  for (;;) {  // as many rows as the paper holds
    t.rows.push_back({"三", "値"});
    auto more = draw::fitTable(t, spec);
    if (more.size() != 1) break;
    page = std::move(more);
  }
  const auto before = draw::tablesSheet(page, spec);
  ASSERT_TRUE(before) << before.error();
  EXPECT_FALSE(before->overflows);
  page.front().rows.front()[1] = narrow;
  const auto after = draw::tablesSheet(page, spec);
  ASSERT_TRUE(after) << after.error();
  EXPECT_FALSE(after->overflows);
  EXPECT_TRUE(after->notes.empty());
}

// Columns a bay (910) apart on their grid lines, at 1:100: each one's (と) nearer to it than to the next.
TEST(JointMarks, EachStandsByItsOwnColumn) {
  draw::View view;
  view.spec.title = "柱頭柱脚金物算定平面図";
  view.spec.kind = draw::ViewKind::Plan;
  view.spec.workInFull = view.spec.forWork = true;
  const std::vector<std::string> marks = {"(い)", "(ろ)", "(は)", "(に)", "(ほ)", "(へ)"};
  view.items.push_back(line(draw::Pen::Cut, gp_Pnt2d(0, 0), gp_Pnt2d(5 * M, 0)));
  for (int k = 0; k < 6; ++k) {
    view.items.push_back(line(draw::Pen::Grid, gp_Pnt2d(k * M, -1500), gp_Pnt2d(k * M, 4000)));
    view.bracingMarks.push_back(draw::View::BracingMark::led(gp_Pnt2d(k * M - 150, 200), gp_Pnt2d(k * M, 0), marks[static_cast<std::size_t>(k)], 2.5));
  }
  draw::SheetSpec spec;
  spec.scale = 100;
  spec.paper = "A3";
  const auto laid = draw::layoutSheet(view, spec);
  ASSERT_TRUE(laid) << laid.error();
  const double first = at(*laid, "(い)").X();
  for (int k = 0; k < 6; ++k) EXPECT_NEAR(at(*laid, marks[static_cast<std::size_t>(k)]).X() - first, k * M, 60.0) << k;
}

TEST(BeforeWork, WhatDoesNotFitAndWhatIsOutsideTheRuleAreRows) {
  draw::Table ground = small("基礎・地盤説明書");
  ground.headers = {"項目", "値", "照合"};
  ground.rows = {{"根入れの深さ", "174", "規定外"}, {"底盤の厚さ", "150", "規定内"}};
  ground.notes = {"要確認（このままでは納まりません）：床下点検口の真下に大引が通っている（X3 通り）。", "天井付け 未入力。", "未入力"};
  doc::WorkPaper paper;
  paper.number = "S-07", paper.name = ground.title;
  paper.tables.push_back(&ground);
  std::vector<doc::WorkPaper> papers;
  papers.push_back(paper);
  const draw::Table t = doc::beforeWorkTable(papers, {});
  bool outside = false, fit = false;
  for (const auto& r : t.rows) {
    outside = outside || (r[0] == "要確認" && has(r[1], "規定外") && has(r[2], "根入れの深さ") && r[3] == "S-07");
    fit = fit || (r[0] == "要確認" && has(r[1], "床下点検口の真下に大引") && r[3] == "S-07");
    EXPECT_NE(r[1], "未入力");
  }
  EXPECT_TRUE(outside);
  EXPECT_TRUE(fit);
}

struct Polish3 : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
};

// Four windows of the south wall: the commonest sill (900) and the commonest head (2,200) are of no one window.
TEST_F(Polish3, AnElevationsWindowHeightsAreOfOneWindow) {
  ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}})}});
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", std::vector<double>(10, M)}, {"y_spacings", std::vector<double>(6, M)}});
  const json wall = ok("create_wall", {{"points", {{0, 0}, {0, 6 * M}, {10 * M, 6 * M}, {10 * M, 0}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
  const std::vector<std::pair<double, double>> windows = {{900, 1800}, {700, 2200}, {900, 2000}, {800, 2200}};  // sill, head
  double x = 1.5 * M;
  for (const auto& [sill, head] : windows) {
    ok("place_openings", {{"host", wall.at("ids")[3]}, {"face_normal", {0, -1, 0}}, {"at", {x, 0, (sill + head) / 2}}, {"width", 700}, {"height", head - sill}, {"sill", sill}});
    x += 2 * M;
  }
  ok("create_room", {{"at", {3000, 2700}}, {"base", 0}, {"name", "居間"}});
  doc::DrawingSetSpec spec;
  spec.purpose = "construction";
  spec.paper = "A3";
  const auto made = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(made) << made.error();
  const draw::Sheet* south = nullptr;
  for (std::size_t k = 0; k < made->names.size(); ++k)
    if (has(made->names[k], "南立面図")) south = &made->sheets[k];
  ASSERT_NE(south, nullptr);
  EXPECT_EQ(words(*south, "1,300"), nullptr);  // 2,200 less 900
  bool one = false;
  for (const auto& [sill, head] : windows) {
    const auto of = [](double v) {
      std::string s = std::to_string(static_cast<int>(v));
      if (s.size() > 3) s.insert(s.size() - 3, ",");
      return s;
    };
    one = one || (words(*south, of(sill)) && words(*south, of(head - sill)));
  }
  EXPECT_TRUE(one);
}
