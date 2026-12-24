// Lane drawpolish2 (docs/lanes/drawpolish2.md): a room with a wall ending in it keeps its name; the notes' lines start and
// end as Japanese is set; an upper storey's plans have its own grid lines; values stay by their lines; the ceiling tables
// of the storeys in one; the leaders' check knows a narrow member's inside.
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
constexpr double M = 910.0;
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
std::string bare(std::string s) {  // without the hanging indent
  const std::string wide = "　";
  while (!s.empty())
    if (s.front() == ' ') s.erase(0, 1);
    else if (s.rfind(wide, 0) == 0) s.erase(0, wide.size());
    else break;
  return s;
}
std::size_t characters(const std::string& s) {
  return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](unsigned char c) { return (c & 0xC0) != 0x80; }));
}
draw::Item line(draw::Pen pen, const gp_Pnt2d& a, const gp_Pnt2d& b) {
  draw::Item i;
  i.kind = draw::Item::Kind::Line;
  i.pen = pen;
  i.points = {a, b};
  return i;
}

struct Polish2 : testing::Test {
  doc::Modeler m;
  sbr::api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    return r.value("result", json());
  }
  // Two storeys, the upper one over the left half (X1..X5 of X1..X9).
  void house() {
    ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}})}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", std::vector<double>(8, M)}, {"y_spacings", std::vector<double>(6, M)}});
    ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
    ok("create_wall", {{"points", {{0, 0}, {4 * M, 0}, {4 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 2900}, {"height", 2700}});
    ok("create_slab", {{"outline", {{0, 0}, {4 * M, 0}, {4 * M, 6 * M}, {0, 6 * M}}}, {"top", 2900}, {"thickness", 24}});
    ok("create_room", {{"at", {3000, 2700}}, {"base", 0}, {"name", "居間"}});
    ok("create_room", {{"at", {2000, 2700}}, {"base", 2900}, {"name", "寝室"}});
  }
  doc::DrawingSet set() {
    doc::DrawingSetSpec spec;
    spec.purpose = "construction";
    spec.paper = "A3";
    spec.scale = 100;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << (made ? std::string() : made.error());
    return made ? *made : doc::DrawingSet{};
  }
  static const draw::Sheet* sheet(const doc::DrawingSet& s, const std::string& name) {
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (has(s.names[k], name)) return &s.sheets[k];
    return nullptr;
  }
  static bool said(const draw::Sheet& s, const std::string& words) {
    return std::any_of(s.items.begin(), s.items.end(), [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text == words; });
  }
};
}  // namespace

TEST(NoteLines, NoLineStartsWithAClosingMarkNorEndsWithAnOpeningOne) {
  draw::View view;
  view.spec.title = "伏図";
  view.items.push_back(line(draw::Pen::Cut, gp_Pnt2d(0, 0), gp_Pnt2d(14000, 0)));
  view.items.push_back(line(draw::Pen::Cut, gp_Pnt2d(0, 0), gp_Pnt2d(0, 9000)));
  // the same words pushed along one character at a time: each mark comes to every place of a line
  std::string push;
  for (int k = 0; k < 40; ++k) {
    view.calculationNotes = {"一つ目の注。", push + "継手（▽）の位置：近い通り芯から +150（＋は図の右・上）。継手の形は「部材符号表（S-26〜）」に書きました（柱脚金物用）。、」）の並び、"
                                                    "天端の高さ（図に書いてある所のほか）：大引 1FL−40、桁 +3,600（X1 通り）。"};
    draw::SheetSpec spec;
    spec.scale = 100;
    spec.paper = "A3";
    const auto laid = draw::layoutSheet(view, spec);
    ASSERT_TRUE(laid) << laid.error();
    int lines = 0;
    for (const auto& i : laid->items) {
      if (i.kind != draw::Item::Kind::Text || i.text.empty()) continue;
      const std::string words = bare(i.text);
      ++lines;
      for (const char* mark : {"。", "、", "）", "」", "・"}) EXPECT_NE(words.rfind(mark, 0), 0u) << k << ": " << words;
      for (const std::string mark : {"（", "「"})
        EXPECT_FALSE(words.size() >= mark.size() && words.compare(words.size() - mark.size(), mark.size(), mark) == 0) << k << ": " << words;
    }
    EXPECT_GT(lines, 2);
    push += "あ";
  }
}

TEST(NoteLines, ATablesNoteIsNeverLongerThanADxfText) {
  draw::Table table;
  table.title = "開口部仕様表";
  for (int c = 0; c < 8; ++c) table.headers.push_back("とても長い見出しの列の名前");
  table.rows.push_back(std::vector<std::string>(8, "値"));
  std::string note;
  for (int k = 0; k < 30; ++k) note += "ひさし・軒等はモデルの形から照らす。";
  table.notes = {note};
  draw::SheetSpec spec;
  spec.paper = "A2";
  const auto laid = draw::tableSheet(table, spec);
  ASSERT_TRUE(laid) << laid.error();
  std::size_t longest = 0;
  for (const auto& i : laid->items)
    if (i.kind == draw::Item::Kind::Text) longest = std::max(longest, characters(i.text));
  EXPECT_GT(longest, 90u);
  EXPECT_LE(longest * 2, 255u);
}

// A door's height at the end of a wall, its middle taken on both sides: the value along the line, not past its ends.
TEST(DimensionValue, StaysByItsLine) {
  draw::View view;
  view.spec.title = "展開図";
  view.items.push_back(line(draw::Pen::Cut, gp_Pnt2d(-3000, 0), gp_Pnt2d(3000, 0)));
  for (const double u : {-150.0, 150.0}) view.items.push_back(line(draw::Pen::Cut, gp_Pnt2d(u, 800), gp_Pnt2d(u, 1200)));
  view.dimensions.push_back({gp_Pnt2d(0, 0), gp_Pnt2d(0, 2000), gp_Vec2d(0, 0), "2,000"});
  draw::SheetSpec spec;
  spec.scale = 50;
  spec.paper = "A3";
  const auto laid = draw::layoutSheet(view, spec);
  ASSERT_TRUE(laid) << laid.error();
  double foot = 1e300;
  for (const auto& i : laid->items)
    if (i.pen == draw::Pen::Cut)
      for (const auto& p : i.points) foot = std::min(foot, p.Y());
  bool found = false;
  for (const auto& i : laid->items)
    if (i.kind == draw::Item::Kind::Text && i.text == "2,000") {
      found = true;
      EXPECT_GT(i.points.front().Y(), foot + 200.0);
      EXPECT_LT(i.points.front().Y(), foot + 1900.0);
    }
  EXPECT_TRUE(found);
}

TEST(LeaderTip2, InsideANarrowMemberIsOnIt) {
  draw::Sheet sheet;
  sheet.scale = 50;
  draw::Item tip;
  tip.kind = draw::Item::Kind::Arc;
  tip.pen = draw::Pen::Text;
  tip.radius = 20;
  tip.sweep = 360;
  tip.leaderTip = true;
  tip.text = "鼻先の梁";
  tip.centre = gp_Pnt2d(1000, 60);
  const auto off = [&](double width, const std::string& legend) {
    sheet.items = {line(draw::Pen::Visible, gp_Pnt2d(0, 60 - width / 2), gp_Pnt2d(3000, 60 - width / 2)),
                   line(draw::Pen::Visible, gp_Pnt2d(0, 60 + width / 2), gp_Pnt2d(3000, 60 + width / 2)), tip};
    for (int k = 0; k < 2; ++k) sheet.items[static_cast<std::size_t>(k)].legend = legend;
    const auto found = draw::checkSheet(sheet);
    return std::any_of(found.begin(), found.end(), [](const auto& f) { return f.kind == "leader_off_target"; });
  };
  EXPECT_FALSE(off(120, ""));       // a beam 120 wide at 1:50
  EXPECT_TRUE(off(500, ""));        // between two lines 10 mm apart: on nothing
  EXPECT_FALSE(off(500, "通路"));  // in an area with its own name
}

TEST_F(Polish2, ARoomWithAWallEndingInItHasItsNameInIt) {
  ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}})}});
  ok("create_wall", {{"points", {{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
  ok("create_wall", {{"points", {{4 * M, 0}, {4 * M, 6 * M}}}, {"type", "interior_board"}, {"base", 0}, {"height", 2700}});
  ok("create_wall", {{"points", {{4 * M, 3 * M}, {6 * M, 3 * M}}}, {"type", "interior_board"}, {"base", 0}, {"height", 2700}});  // ends in the room
  ok("create_room", {{"at", {2000, 2700}}, {"base", 0}, {"name", "居間"}});
  ok("create_room", {{"at", {5500, 1200}}, {"base", 0}, {"name", "キッチン"}});
  const auto made = set();
  const draw::Sheet* s = sheet(made, "1FL 平面図");
  if (!s) s = sheet(made, "平面図");
  ASSERT_TRUE(s);
  double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
  for (const auto& i : s->items)
    if (i.pen == draw::Pen::Cut && i.kind != draw::Item::Kind::Text)
      for (const auto& p : i.points) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
  int inside = 0;
  for (const auto& i : s->items)
    if (i.kind == draw::Item::Kind::Text && i.text == "キッチン") {
      const auto& p = i.points.front();
      inside += p.X() > (x0 + x1) / 2 && p.X() < x1 && p.Y() > y0 && p.Y() < y1;
    }
  EXPECT_EQ(inside, 1);
}

TEST_F(Polish2, AnUpperStoreysPlansHaveItsOwnGridLines) {
  house();
  ok("place_openings", {{"face_normal", {0, -1, 0}}, {"at", {2 * M, 0, 2900 + 1450}}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
  const auto made = set();
  int seen = 0;
  for (const char* name : {"2FL 天井伏図", "2FL 建具キープラン"}) {
    const draw::Sheet* s = sheet(made, name);
    if (!s) continue;
    ++seen;
    EXPECT_TRUE(said(*s, "X5")) << name;
    EXPECT_FALSE(said(*s, "X6")) << name;
    EXPECT_FALSE(said(*s, "X9")) << name;
    EXPECT_TRUE(said(*s, "3,640")) << name;
  }
  EXPECT_GE(seen, 1);
  const draw::Sheet* first = sheet(made, "1FL 天井伏図");
  ASSERT_TRUE(first);
  EXPECT_TRUE(said(*first, "X9"));
}

TEST_F(Polish2, TheCeilingTablesOfTheStoreysAreOne) {
  house();
  for (const auto& o : std::vector<doc::Object>(m.document().objects().begin(), m.document().objects().end()))
    if (o.attributes.count("kind") && o.attributes.at("kind") == "room") ok("set_room_finish", {{"id", o.id}, {"ceiling", "ビニルクロス"}});
  const auto made = set();
  std::vector<std::string> ceilings;
  for (const std::string& n : made.names)
    if (has(n, "天井")) ceilings.push_back(n);
  const auto at = [&](const std::string& n) { return std::find(ceilings.begin(), ceilings.end(), n) - ceilings.begin(); };
  EXPECT_EQ(std::count_if(ceilings.begin(), ceilings.end(), [](const std::string& n) { return has(n, "天井仕上表"); }) <= 1, true) << json(ceilings).dump();
  EXPECT_EQ(at("2FL 天井伏図"), at("1FL 天井伏図") + 1) << json(ceilings).dump();
}

// 例題G's 2FL 天井伏図: the upper storey away from X1: the names of Y1.. by the storey, not where X1 was.
TEST_F(Polish2, TheOtherWaysNamesComeWithTheStorey) {
  ok("set_levels", {{"levels", json::array({{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}})}});
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", std::vector<double>(12, M)}, {"y_spacings", std::vector<double>(6, M)}});
  ok("create_wall", {{"points", {{0, 0}, {12 * M, 0}, {12 * M, 6 * M}, {0, 6 * M}, {0, 0}}}, {"type", "exterior_siding"}, {"base", 0}, {"height", 2700}});
  ok("create_wall", {{"points", {{8 * M, 0}, {12 * M, 0}, {12 * M, 6 * M}, {8 * M, 6 * M}, {8 * M, 0}}}, {"type", "exterior_siding"}, {"base", 2900}, {"height", 2700}});
  ok("create_slab", {{"outline", {{8 * M, 0}, {12 * M, 0}, {12 * M, 6 * M}, {8 * M, 6 * M}}}, {"top", 2900}, {"thickness", 24}});
  ok("create_room", {{"at", {3000, 2700}}, {"base", 0}, {"name", "居間"}});
  ok("create_room", {{"at", {9000, 2700}}, {"base", 2900}, {"name", "寝室"}});
  const auto made = set();
  const draw::Sheet* s = sheet(made, "2FL 天井伏図");
  ASSERT_TRUE(s);
  EXPECT_FALSE(said(*s, "X1"));
  const auto at = [&](const std::string& words) {
    for (const auto& i : s->items)
      if (i.kind == draw::Item::Kind::Text && i.text == words) return i.points.front().X();
    ADD_FAILURE() << words;
    return 0.0;
  };
  EXPECT_LT(at("X9") - at("Y3"), 30.0 * s->scale);  // 30 mm on the paper; 8 grid spaces are 7,280
}
