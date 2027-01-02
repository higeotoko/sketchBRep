// Lane plainframe1 (docs/lanes/plainframe1.md): the structure's drawings as they are ordinarily drawn, on a small house of these
// tests' own:
// - a 軸組図 draws the brace through and cuts the studs at it (令45条4項: a brace is not notched);
// - a 床伏図 draws the 根太 thin and solid, the 大引 under them dashed;
// - the concrete and the sills are two sheets; the bolts on the first, the columns on the second;
// - no 部材符号 on the drawings; what is open or for the check is not on the paper but in leftOutWords;
// - the heights are from the 設計GL, and the set's check knows it.
#include <gtest/gtest.h>

#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "../src/core/src/PlainFraming.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/ConstructionSet.h"
#include "sbr/doc/DrawingSetCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;
using draw::Item;
using draw::Pen;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct House {
  Modeler m;
  api::CommandApi api{m};
  std::map<std::string, DrawingSet> made;
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json applied(const std::string& command, json args) {
    args["expected_revision"] = ok(command, args).value("revision", -1);
    args["preview"] = false;
    return ok(command, args);
  }
  House() {
    const json outline = json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}});
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {M, M, M, M, M, M}}, {"y_spacings", {M, M, M, M}}});
    const json outer = ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"}, {"height", PLATE},
                       {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    const json frame = applied("generate_frame", {{"from_walls", true}});
    ok("generate_foundation", {{"inputs", {{"frame", frame.value("frame", std::string())}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
    const json outerIds = outer.at("ids");
    south = outerIds.at(3).get<std::string>();
    const auto floor = [](const char* id) {
      return json{{"id", id}, {"name", std::string(id) + "階"}, {"area_m2", 19.87}, {"weight_kn", 30}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
                  {"walls_complete", true}, {"plan", {{"x", {0, 6 * M}}, {"y", {0, 4 * M}}}}};
    };
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                            {"floors", {floor("1"), floor("2")}}, {"walls", json::array()}}}});
    applied("add_bearing_wall", {{"wall", south}, {"from", "X1/Y1"}, {"to", "X2/Y1"}, {"kind", "brace_45x90"}, {"verified", true}});
    applied("add_bearing_wall", {{"wall", south}, {"from", "X6/Y1"}, {"to", "X7/Y1"}, {"kind", "brace_cross_45x90"}, {"verified", true}});
    // the site's datum (KBM) half a metre over the 設計GL
    const auto polygon = [&](json points) { return ok("create_polygon", {{"points", points}}).value("id", std::string()); };
    const std::string site = polygon(json::array({{-3000, -3000, 0}, {9000, -3000, 0}, {9000, 7000, 0}, {-3000, 7000, 0}}));
    const std::string foot = polygon(json::array({{0, 0, 0}, {6 * M, 0, 0}, {6 * M, 4 * M, 0}, {0, 4 * M, 0}}));
    ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
    ok("set_site_ground", {{"outline", foot}, {"datum", "架空の KBM"}, {"source", "架空の測量図"}, {"datum_z", 500},
                           {"samples", {{0, 0, -85}, {6 * M, 0, -85}, {6 * M, 4 * M, 0}, {0, 4 * M, 0}}}});
  }
  std::string south;
  const DrawingSet& set(const std::string& purpose) {
    if (const auto it = made.find(purpose); it != made.end()) return it->second;
    DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.paper = "A3";
    const auto drawn = drawingSet(m.document(), spec);
    EXPECT_TRUE(drawn) << drawn.error();
    return made[purpose] = drawn ? *drawn : DrawingSet{};
  }
};

struct PlainFrame : testing::Test {
  static inline std::unique_ptr<House> house;
  static void SetUpTestSuite() { house = std::make_unique<House>(); }
  static void TearDownTestSuite() { house.reset(); }
  static draw::View south() {  // the Y1 line as the set makes it: seen from outside, 150 either side
    draw::ViewSpec s = draw::sectionView(gp_Pnt(0, -150, 0), gp_Dir(0, -1, 0));
    s.sectionDepth = 300;
    s.memberLabels = true;
    s.fill = false;
    s.title = "Y1通り軸組図";
    const auto v = draw::makeView(house->m.document(), s);
    EXPECT_TRUE(v) << v.error();
    return v ? *v : draw::View{};
  }
  static draw::View plan(const std::string& preset) {
    auto spec = *draw::framingView(house->m.document(), preset, "", false, {});
    spec.paperScale = 50;
    const auto v = draw::makeView(house->m.document(), spec);
    EXPECT_TRUE(v) << v.error();
    return v ? *v : draw::View{};
  }
  static const draw::Sheet* sheet(const DrawingSet& set, const std::string& name) {
    for (std::size_t k = 0; k < set.names.size(); ++k)
      if (set.names[k].rfind(name, 0) == 0) return &set.sheets[k];
    return nullptr;
  }
  static std::string words(const draw::Sheet& s) {
    std::string out;
    for (const Item& i : s.items)
      if (i.kind == Item::Kind::Text) out += i.text + "\n";
    return out;
  }
};
struct Side {
  gp_Pnt2d a, b;
  double at(double x) const { return a.Y() + (b.Y() - a.Y()) * (x - a.X()) / (b.X() - a.X()); }
};
// The seen lines that run on a slope up a storey.
std::vector<Side> slopes(const draw::View& v) {
  std::vector<Side> out;
  for (const Item& i : v.items)
    if (i.kind == Item::Kind::Line && i.pen == Pen::Visible && i.points.size() == 2) {
      const double dx = i.points[1].X() - i.points[0].X(), dy = i.points[1].Y() - i.points[0].Y();
      if (std::abs(dx) > 400 && std::abs(dy) > 1500) out.push_back({i.points[0], i.points[1]});
    }
  return out;
}
}  // namespace

// 令45条4項: the brace whole from corner to corner, the stud of its bay stopping at it (「間柱を欠く」).
TEST_F(PlainFrame, TheBraceRunsThroughAndTheStudIsCut) {
  const draw::View v = south();
  const std::vector<Side> sides = slopes(v);
  ASSERT_GE(sides.size(), 2u) << "the two long edges of the single brace, each one line";
  const auto x = [](const gp_Pnt2d& p) { return p.X(); };
  // the single brace's: the edges alone in their bay (the crossed pair's are in the other)
  std::vector<std::vector<Side>> bays;
  for (const Side& s : sides) {
    const double middle = (x(s.a) + x(s.b)) / 2;
    auto bay = std::find_if(bays.begin(), bays.end(), [&](const auto& b) { return std::abs((x(b[0].a) + x(b[0].b)) / 2 - middle) < 300; });
    if (bay == bays.end()) bays.push_back({s});
    else bay->push_back(s);
  }
  ASSERT_EQ(bays.size(), 2u);
  for (const auto& bay : bays) {
    const double middle = (x(bay[0].a) + x(bay[0].b)) / 2;
    const Side& one = bay[0];
    const auto pair = std::find_if(bay.begin() + 1, bay.end(), [&](const Side& s) { return (s.b.Y() - s.a.Y()) * (s.b.X() - s.a.X()) * (one.b.Y() - one.a.Y()) * (one.b.X() - one.a.X()) > 0; });
    ASSERT_NE(pair, bay.end());
    int through = 0, cut = 0;
    for (const Item& i : v.items) {
      if (i.kind != Item::Kind::Line || i.pen != Pen::Visible || i.points.size() != 2) continue;
      const gp_Pnt2d &a = i.points[0], &b = i.points[1];
      if (std::abs(a.X() - b.X()) > 0.5 || std::abs(a.X() - middle) > 60 || std::abs(a.Y() - b.Y()) < 50) continue;
      const double low = std::min(one.at(a.X()), pair->at(a.X())), high = std::max(one.at(a.X()), pair->at(a.X()));
      if (std::max(a.Y(), b.Y()) < low - 2000 || std::min(a.Y(), b.Y()) > high + 2000) continue;  // the other storey's
      const double y0 = std::min(a.Y(), b.Y()), y1 = std::max(a.Y(), b.Y());
      through += y0 < high - 2 && y1 > low + 2;
      cut += std::abs(y1 - low) < 2 || std::abs(y0 - high) < 2;
    }
    EXPECT_EQ(through, 0) << "no line of the stud over the brace";
    EXPECT_GE(cut, 2) << "the stud's lines end at the brace";
  }
  // the crossed pair: one whole (two edges), the other cut where the first passes
  EXPECT_EQ(std::min(bays[0].size(), bays[1].size()), 2u);
}

// The lines start at the younger number, whichever side the frame is looked at from.
TEST_F(PlainFrame, TheYoungNumberIsOnTheLeft) {
  const DrawingSet& set = house->set(kConstructionPurpose);
  int elevations = 0;
  for (std::size_t k = 0; k < set.names.size(); ++k) {
    if (!has(set.names[k], "通り軸組図")) continue;
    ++elevations;
    const std::string first = has(set.names[k], "Y1通り") || has(set.names[k], "Y5通り") ? "X1" : "Y1";
    const std::string last = first == "X1" ? "X7" : "Y5";
    double a = 1e9, b = -1e9;
    for (const Item& i : set.sheets[k].items)
      if (i.kind == Item::Kind::Text && !i.points.empty()) {
        if (i.text == first) a = i.points[0].X();
        if (i.text == last) b = i.points[0].X();
      }
    if (a > 1e8 || b < -1e8) continue;
    EXPECT_LT(a, b) << set.names[k];
  }
  EXPECT_GE(elevations, 4);
}

// 大引 under the 根太 dashed, the 根太 a thin solid line; a floor with none has its 大引 as they are seen.
TEST_F(PlainFrame, TheGirdersAreHiddenUnderTheJoists) {
  const draw::View v = plan("first_floor");
  bool joists = false;
  for (const auto& o : house->m.document().objects()) {
    const auto k = o.attributes.find("kind");
    joists = joists || (k != o.attributes.end() && k->second == "joist" && !o.shape.IsNull());
  }
  int dashed = 0, thin = 0;
  for (const Item& i : v.items) {
    dashed += i.pen == Pen::Hidden && i.kind == Item::Kind::Line;
    thin += i.pen == Pen::Visible && i.width > 0 && i.width < 0.13;
  }
  if (joists) {
    EXPECT_GT(dashed, 0);
    EXPECT_GT(thin, 0);
  } else {
    EXPECT_EQ(thin, 0);
    EXPECT_TRUE(v.symbols.count("frame_column"));
  }
}

// 6: two sheets: the concrete with its bolts, the sills with the columns on them.
TEST_F(PlainFrame, TheConcreteAndTheSillsAreTwoSheets) {
  const DrawingSet& set = house->set(kConstructionPurpose);
  const draw::Sheet *concrete = sheet(set, "基礎伏図"), *sills = sheet(set, "土台伏図");
  ASSERT_TRUE(concrete);
  ASSERT_TRUE(sills);
  EXPECT_FALSE(sheet(set, "基礎・土台伏図"));
  EXPECT_TRUE(concrete->symbols.count("anchor_bolt"));
  EXPECT_FALSE(concrete->symbols.count("frame_column")) << "the columns stand on the sills";
  EXPECT_TRUE(sills->symbols.count("frame_column") || sills->symbols.count("frame_through"));
  int apart = 0;  // the distance that is the rule's own (200) is a note, not a dimension at each bolt
  for (const Item& i : concrete->items) apart += i.kind == Item::Kind::Text && i.text == "200";
  EXPECT_EQ(apart, 0);
}

// 3・10: no symbol of a member, no word of the screen or for the check on these sheets; what was open is in leftOutWords.
TEST_F(PlainFrame, WhatIsForTheCheckIsNotOnThePaperButIsTold) {
  for (const std::string purpose : {std::string("submit"), std::string(kConstructionPurpose)}) {
    const DrawingSet& set = house->set(purpose);
    std::size_t told = 0;
    for (std::size_t k = 0; k < set.names.size(); ++k) {
      const std::string& name = set.names[k];
      if (!(has(name, "床伏図") || has(name, "小屋伏図") || has(name, "土台伏図") || has(name, "基礎伏図") || has(name, "軸組図") || name.rfind("構造詳細図", 0) == 0)) continue;
      const std::string w = words(set.sheets[k]);
      for (const char* no : {"未入力", "要確認", "モデルにありません", "標準の例で描いた", "http", "概略検討用"}) EXPECT_FALSE(has(w, no)) << purpose << " " << name << ": " << no << "\n" << (has(w, no) ? w.substr(w.rfind("\n", w.find(no)) + 1, 200) : "");
      for (const char* mark : {"DD01", "C01", "S01", "OB01", "R01", "G01"})
        if (!has(name, "構造詳細図")) { EXPECT_FALSE(has(w, mark)) << purpose << " " << name << ": " << mark; }
      for (const std::string& left : set.sheets[k].leftOutWords) told += has(left, "未入力");
    }
    EXPECT_GT(told, 0u) << purpose << ": what is open stays for check_drawing_set";
  }
}

// The bolts of the hold-downs: drawn, or the plan says that no column asks for one (or the check says it is not worked out).
TEST_F(PlainFrame, TheFoundationPlanSaysWhyThereIsNoHoldDown) {
  const DrawingSet& set = house->set(kConstructionPurpose);
  for (const auto& f : checkDrawingSetContents(house->m.document(), set)) EXPECT_FALSE(f.kind == "structure_missing" && f.severity == "error") << f.text;
  EXPECT_FALSE(draw::detail::forTheCheckOnly("ホールダウン用アンカーボルト：1階の柱脚に引き寄せ金物（（へ）〜（ぬ））の要る柱はありません（柱頭柱脚金物算定表）"));
  EXPECT_TRUE(draw::detail::forTheCheckOnly("ホールダウン用アンカーボルト：N値計算の結果が無いので描いていません（柱頭柱脚金物算定表）"));
}

// 7: GL ±0 on the structure's sheets, the datum's difference in a note; the check does not take the two ±0 for a mismatch.
TEST_F(PlainFrame, TheHeightsAreFromTheDesignGL) {
  const DrawingSet& set = house->set(kConstructionPurpose);
  const draw::Sheet* s = sheet(set, "Y1通り軸組図");
  ASSERT_TRUE(s);
  const std::string w = words(*s);
  EXPECT_TRUE(has(w, "設計GL＝架空の KBM－500")) << w;
  EXPECT_TRUE(has(w, "+600")) << w;
  if (has(w, "地盤 ")) EXPECT_FALSE(has(w, "地盤 -585") || has(w, "地盤 −585")) << "the ground's height too" << w;
  EXPECT_TRUE(has(w, "軒高")) << w;
  EXPECT_TRUE(has(w, "最高の高さ")) << w;
  for (const auto& f : checkDrawingSetContents(house->m.document(), set)) EXPECT_NE(f.kind, "height_mismatch") << f.text;
  // (a wrong height is still told)
  DrawingSet wrong = set;
  for (std::size_t k = 0; k < wrong.names.size(); ++k)
    if (wrong.names[k].rfind("Y1通り軸組図", 0) == 0)
      for (Item& i : wrong.sheets[k].items)
        if (i.kind == Item::Kind::Text && i.text == "+600") i.text = "+650";
  const auto found = checkDrawingSetContents(house->m.document(), wrong);
  EXPECT_TRUE(std::any_of(found.begin(), found.end(), [](const auto& f) { return f.kind == "height_mismatch"; }));
}

// An L-shaped house's foundation is one body: on the 軸組図 of its short side, the line behind does not run on past the end.
TEST(PlainFrameFoundation, TheLineBehindIsNotDrawnPastTheEndOfThisOne) {
  Modeler m;
  doc::Object o;
  o.id = "stem", o.name = "布基礎の立上り";
  o.attributes["kind"] = "foundation_stem";
  o.shape = BRepAlgoAPI_Fuse(BRepPrimAPI_MakeBox(gp_Pnt(0, -75, 0), gp_Pnt(3000, 4075, 400)).Shape(),
                             BRepPrimAPI_MakeBox(gp_Pnt(0, 3925, 0), gp_Pnt(8000, 4075, 400)).Shape()).Shape();
  m.document().insert(o);
  draw::ViewSpec s = draw::sectionView(gp_Pnt(0, -150, 0), gp_Dir(0, -1, 0));
  s.sectionDepth = 300;
  const auto widest = [&] {
    const auto v = draw::makeView(m.document(), s);
    EXPECT_TRUE(v) << v.error();
    double u0 = 1e300, u1 = -1e300;
    if (v)
      for (const Item& i : v->items)
        if (i.pen == Pen::Visible || i.pen == Pen::Cut)
          for (const gp_Pnt2d& p : i.points) u0 = std::min(u0, p.X()), u1 = std::max(u1, p.X());
    return u1 - u0;
  };
  EXPECT_NEAR(widest(), 8000, 1) << "a plain section sees the whole body";
  s.memberLabels = true;
  EXPECT_NEAR(widest(), 3000, 1);
}

TEST(PlainFrameWords, ASentenceForTheCheckIsLeftOutWholeAndKept) {
  std::vector<std::string> left;
  EXPECT_EQ(draw::detail::paperWords("土台 120×120（未入力のため標準の例）。継手の形は 未入力", left), "土台 120×120。継手の形は 未定");
  EXPECT_EQ(left.size(), 2u);
  left.clear();
  EXPECT_EQ(draw::detail::paperWords("要確認（このままでは納まりません）：柱が人通口の中", left), "");
  ASSERT_EQ(left.size(), 1u);
  EXPECT_TRUE(has(left[0], "柱が人通口の中"));
  draw::Table t{"構造詳細図（仕様）", {"事項", "内容", "条文", "状態"}, {{"継手", "腰掛け鎌継ぎ。未入力：首", "令第47条", "未入力"}, {"屋根", "瓦", "令第39条", "入力済み"}}, {}};
  draw::detail::plainDetail(t);
  EXPECT_EQ(t.headers.size(), 3u) << "no column of the program's states";
  EXPECT_EQ(t.rows[0][1], "腰掛け鎌継ぎ");
  ASSERT_FALSE(t.leftOutWords.empty());
  EXPECT_TRUE(has(t.leftOutWords[0], "未入力：首"));
  draw::Table judged{"構造詳細図（仕様）", {"事項", "内容", "状態"}, {{"柱の有効細長比", "最大 151", "規定外"}, {"屋根", "瓦", "入力済み"}}, {}};
  draw::detail::plainDetail(judged);
  ASSERT_EQ(judged.headers.size(), 3u);
  EXPECT_EQ(judged.rows[0][2], "規定外") << "a failing one is not taken away";
}
