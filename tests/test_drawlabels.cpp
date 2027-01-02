// Lane drawlabels (docs/454 §3, docs/453 §4.2 D-19〜D-28, docs/lanes/drawlabels.md): how the drawings write their
// numbers, marks and words, as rules that hold for any house (a small house of these tests' own, not an example's).
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/ConstructionQuantity.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/doc/SheetParts.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
constexpr double FL1 = 600, FL2 = 3500, PLATE = 6200;

bool isNumber(const std::string& s) {
  return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
}

struct DrawLabels : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2500);
    return r.value("result", json::object());
  }
  json frame(json args = {{"from_walls", true}}) {
    const json preview = ok("generate_frame", args);
    args["preview"] = false;
    args["expected_revision"] = preview.value("revision", -1);
    return ok("generate_frame", args);
  }
  // A 2-storey house of 6 × 4 bays (as the framefix tests' own), a gable roof. On the upper storey's south wall a window
  // whose west edge is 300 from the corner: the 窓柱 beside it stands about 250 from the corner's column, closer than
  // two numbers' squares at 1:100 (the 例題F・G・N's 2 階 had such a 窓柱 by a through column).
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                       {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
    ok("create_wall", {{"points", json::array({{3 * M, 0}, {3 * M, 4 * M}})}, {"type", "interior_board"}, {"base", FL1}, {"height", FL2 - FL1}});
    ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                       {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
    // 780 wide from x 300 to 1080, sill 900 over the 2FL; and on the west wall a window from y 300.
    ok("place_openings", {{"at", {690, 0, FL2 + 1450}}, {"face_normal", {0, -1, 0}}, {"width", 780}, {"height", 1100}, {"sill", 900},
                          {"fitting", {{"type", "sliding_double"}}}});
    ok("place_openings", {{"at", {0, 690, FL2 + 1450}}, {"face_normal", {-1, 0, 0}}, {"width", 780}, {"height", 1100}, {"sill", 900},
                          {"fitting", {{"type", "sliding_double"}}}});
    const json made = frame();
    // the 布基礎 (and its 土台) made from the frame
    ok("generate_foundation", {{"inputs", {{"frame", made.value("frame", std::string())}}}, {"preview", false},
                               {"expected_revision", m.history().revision()}});
  }
  // The columns standing at the height z (as the bracing plan finds them).
  int columnsAt(double z) {
    int n = 0;
    for (const auto& o : m.document().objects()) {
      const auto k = o.attributes.find("kind");
      if (k == o.attributes.end() || (k->second != "column" && k->second != "through_column") || o.shape.IsNull()) continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      if (z >= z0 && z <= z1) ++n;
    }
    return n;
  }
};

}  // namespace

// docs/454 §3: the 耐力壁配置図's column numbers. Each column has its number once; no number is written on another or has
// a line through it (the sheet check), however close the columns stand; a 窓柱 by the corner's column has its number taken
// out on a leader (and the legend says so).
TEST_F(DrawLabels, ColumnNumbersKeepClearOfEachOtherAndOfTheLines) {
  house();
  bool post = false;
  for (const auto& o : m.document().objects()) post = post || o.attributes.count("opening_post");
  ASSERT_TRUE(post) << "the frame has a 窓柱 by the window";
  for (const bool joints : {false, true}) {
    draw::ViewSpec spec = draw::planView(FL2 + 1100);
    spec.bracingFloor = "2";
    spec.columnJoints = joints;
    spec.paperScale = 100;
    const auto view = draw::makeView(m.document(), spec);
    ASSERT_TRUE(view) << view.error();
    std::multiset<std::string> numbers;
    for (const auto& i : view->items)
      if (i.kind == draw::Item::Kind::Text && isNumber(i.text)) numbers.insert(i.text);
    const int columns = columnsAt(FL2 + 1100);
    EXPECT_EQ(static_cast<int>(numbers.size()), columns);
    for (int k = 1; k <= columns; ++k) EXPECT_EQ(numbers.count(std::to_string(k)), 1u) << k;
    EXPECT_TRUE(view->symbols.count("column_box_leader")) << "the 窓柱's number on a leader";
    // The leader, from the 窓柱 (by its small square) out, 1 mm at least on paper, in a pen that is not cut back at words.
    bool leader = false;
    for (const auto& o : m.document().objects()) {
      if (!o.attributes.count("opening_post")) continue;
      double x0, y0, z0, x1, y1, z1;
      m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
      const gp_Pnt2d c((x0 + x1) / 2, (y0 + y1) / 2);
      for (const auto& i : view->items)
        if (i.kind == draw::Item::Kind::Line && i.pen == draw::Pen::Visible && i.points.size() == 2 &&
            i.points[0].Distance(c) < 80.0 && i.points[0].Distance(i.points[1]) >= 100.0)
          leader = true;
    }
    EXPECT_TRUE(leader);

    const auto sheet = draw::layoutSheet(*view, draw::SheetSpec{});
    ASSERT_TRUE(sheet) << sheet.error();
    for (const auto& f : draw::checkSheet(*sheet, 100000))
      if ((f.kind == "text_on_text" || f.kind == "line_through_text") && (isNumber(f.text) || isNumber(f.other)))
        ADD_FAILURE() << f.kind << " " << f.text << " / " << f.other << " at " << f.at.X() << "," << f.at.Y();
    bool legend = false;
    for (const auto& i : sheet->items) legend = legend || i.text.find("番号は引出線の先") != std::string::npos;
    EXPECT_TRUE(legend);
  }
}

// D-19: the members' marks. Each role has letters of its own (a 土台 is not a B like the beams, a 小屋束 not a C like the
// columns); the 「@」 only on members set out in rows (not on columns, nor on a 胴差・土台 laid in pieces end to end: one
// member, one mark); a column's mark is not put in the band of a level member (a through column's middle is at the 2FL,
// where the 胴差's mark is); the 部材符号表 has a row per symbol with its name and material.
TEST_F(DrawLabels, EachMemberHasOneMarkOfItsOwnLetters) {
  house();
  const auto taken = construction::takeOff(m.document(), "{}");
  ASSERT_TRUE(taken) << taken.error();
  std::map<std::string, std::set<std::string>> rolesOfLetters;
  std::map<std::string, std::string> lettersOfRole;
  const json report = json::parse(*taken);
  for (const auto& part : report.at("parts")) {
    std::string letters = part.at("mark").get<std::string>();
    while (!letters.empty() && std::isdigit(static_cast<unsigned char>(letters.back()))) letters.pop_back();
    rolesOfLetters[letters].insert(part.at("role").get<std::string>());
    lettersOfRole[part.at("role").get<std::string>()] = letters;
  }
  // lane ownerans1 (the owner: 「慣習的なわかりやすいものを」): G is the structural drawings' 梁 for every beam (床梁・小屋梁・
  // 登り梁); every other letter is one role's
  for (const auto& [letters, roles] : rolesOfLetters) {
    if (letters == "G") {
      for (const auto& r : roles) EXPECT_TRUE(r == "floor_beam" || r == "roof_beam" || r == "sloped_beam") << r;
      continue;
    }
    EXPECT_EQ(roles.size(), 1u) << letters << " for " << json(roles).dump();
  }
  ASSERT_TRUE(lettersOfRole.count("sill")) << json(lettersOfRole).dump();
  EXPECT_EQ(lettersOfRole.at("sill"), "DD");
  if (lettersOfRole.count("roof_post")) EXPECT_EQ(lettersOfRole.at("roof_post"), "KT");
  if (lettersOfRole.count("rim_beam")) EXPECT_EQ(lettersOfRole.at("rim_beam"), "DS");

  // The south wall's 軸組図 (as the drawing set makes it: seen from the south, 150 either side, at 1:50).
  draw::ViewSpec s = draw::sectionView(gp_Pnt(0, -150, 0), gp_Dir(0, -1, 0));
  s.sectionDepth = 300;
  s.memberLabels = true;
  s.fill = false;
  s.title = "Y1通り軸組図";
  auto view = draw::makeView(m.document(), s);
  ASSERT_TRUE(view) << view.error();
  ASSERT_FALSE(view->members.empty());
  static const std::set<std::string> inRows = {"joist", "rafter", "stud", "floor_girder", "floor_post", "purlin", "roof_post",
                                               "sloped_beam", "blocking", "floor_sheathing"};
  std::map<std::string, int> perText;
  std::vector<std::pair<double, double>> levelBands;  // the v range of the level members (土台・胴差・桁 ...)
  for (const auto& mk : view->members) {
    ++perText[mk.text];
    if (!inRows.count(mk.role)) EXPECT_EQ(mk.text.find('@'), std::string::npos) << mk.role << " " << mk.text;
    EXPECT_FALSE(mk.name.empty()) << mk.text;
    if (mk.role == "sill" || mk.role == "rim_beam" || mk.role == "eave_beam" || mk.role == "floor_beam") {
      double v0 = 1e300, v1 = -1e300;
      for (const auto& p : mk.body) v0 = std::min(v0, p.Y()), v1 = std::max(v1, p.Y());
      levelBands.push_back({v0, v1});
    }
  }
  // 1 本物 in pieces: a sill's or a 胴差's words once on the drawing. Lane plainframe1: a beam's are its section alone, so the
  // 胴差's and the 桁's may read alike: once for each role (and height).
  std::map<std::string, int> perPiece;
  const auto piece = [](const auto& mk) {
    double low = 1e300;
    for (const auto& p : mk.body) low = std::min(low, p.Y());
    return mk.role + " " + mk.text + " " + std::to_string(std::llround(low));
  };
  for (const auto& mk : view->members) ++perPiece[piece(mk)];
  for (const auto& mk : view->members)
    if (mk.role == "sill" || mk.role == "rim_beam" || mk.role == "eave_beam") EXPECT_EQ(perPiece[piece(mk)], 1) << mk.text;
  for (const auto& mk : view->members)
    if (mk.role == "through_column" || mk.role == "column")
      for (const auto& [v0, v1] : levelBands) EXPECT_FALSE(mk.at.Y() > v0 && mk.at.Y() < v1) << mk.text << " in a level member's band";

  draw::View copy = *view;
  const draw::Table t = doc::memberMarkTable(copy);
  ASSERT_GE(t.headers.size(), 5u);
  EXPECT_EQ(t.headers[1], "名称");
  EXPECT_EQ(t.headers[5], "樹種等");  // lane structdraw (C-2): after 長さ・本数
  std::set<std::string> symbols;
  for (const auto& row : t.rows) {
    EXPECT_TRUE(symbols.insert(row[0]).second) << "two rows of " << row[0];
    EXPECT_FALSE(row[1].empty()) << row[0];
  }
}

// D-22: the 2階床伏図 marks the stairwell as a hole: crossed (×) with 「階段」 at its middle, the crossing lines stopping
// at the word; its legend row.
TEST_F(DrawLabels, StairwellIsCrossedAndNamedOnTheFloorFramingPlan) {
  house();
  ok("create_stair", {{"path", {{2 * M, 3 * M + 455}, {5 * M, 3 * M + 455}}}, {"base", FL1}, {"rise", FL2 - FL1}, {"width", 780}});
  const auto spec = draw::framingView(m.document(), "second_floor");
  ASSERT_TRUE(spec) << spec.error();
  draw::ViewSpec at = *spec;
  at.paperScale = 50;
  const auto view = draw::makeView(m.document(), at);
  ASSERT_TRUE(view) << view.error();
  const draw::Item* word = nullptr;
  for (const auto& i : view->items)
    if (i.kind == draw::Item::Kind::Text && i.text == "階段") word = &i;
  ASSERT_NE(word, nullptr) << "「階段」 in the stairwell";
  EXPECT_GT(word->points[0].X(), 2 * M);
  EXPECT_LT(word->points[0].X(), 5 * M);
  EXPECT_TRUE(view->symbols.count("floor_hole_stair"));
  draw::SheetSpec sheetSpec;
  sheetSpec.scale = 50;
  const auto sheet = draw::layoutSheet(*view, sheetSpec);
  ASSERT_TRUE(sheet) << sheet.error();
  for (const auto& f : draw::checkSheet(*sheet, 100000))
    if (f.kind == "line_through_text" && f.text == "階段") ADD_FAILURE() << "a line through 階段: " << f.other;
}

// D-25 and D-19「表は 1 枚に」 on the drawing set of a long house: a ground floor of 22 bays (too long for A3 at 1:50 with
// its grid), its upper storey over 6 of them. A framing plan is cut into parts only when its own members do not fit (the
// 2階床伏図 is one sheet); a part's note says the scale it is drawn at; the 部材符号表 that do not fit beside their drawings
// are one table of the set, not a sheet each.
TEST_F(DrawLabels, FramingPlansAreSplitOnlyWhenTheyDoNotFitAndSayTheirScale) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", FL1}}, {{"name", "2FL"}, {"elevation", FL2}}}}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {22 * M, 4 * M}, {22 * M, 0}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", FL1}, {"height", FL2 - FL1}});
  ok("create_wall", {{"points", json::array({{0, 0}, {0, 4 * M}, {6 * M, 4 * M}, {6 * M, 0}, {0, 0}})},
                     {"type", "exterior_siding"}, {"base", FL2}, {"height", PLATE - FL2}});
  ok("create_roof", {{"outline", json::array({{0, 0}, {6 * M, 0}, {6 * M, 4 * M}, {0, 4 * M}})}, {"kind", "gable"},
                     {"height", PLATE}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  ok("create_roof", {{"outline", json::array({{6 * M, 0}, {22 * M, 0}, {22 * M, 4 * M}, {6 * M, 4 * M}})}, {"kind", "gable"},
                     {"height", FL2}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"gable_sides", {1, 3}}});
  frame();
  doc::DrawingSetSpec spec;
  const auto set = doc::drawingSet(m.document(), spec);
  ASSERT_TRUE(set) << set.error();
  int markTables = 0;
  bool groundSplit = false;
  for (std::size_t k = 0; k < set->sheets.size(); ++k) {
    const std::string& name = set->names[k];
    if (name.rfind("2階床伏図", 0) == 0) EXPECT_EQ(name.find("（1/"), std::string::npos) << name << ": its own members fit";
    if (name.rfind("1階床伏図（1/", 0) == 0 || name.rfind("基礎伏図（1/", 0) == 0) groundSplit = true;
    if (name.rfind("部材符号表（", 0) == 0 && name.find("/") == std::string::npos)
      ADD_FAILURE() << name << ": a 部材符号表 of one drawing on a sheet of its own";
    if (name.rfind("部材符号表", 0) == 0) ++markTables;
    for (const auto& item : set->sheets[k].items) {
      const auto at = item.text.find("縮尺を下げずに");
      if (item.kind != draw::Item::Kind::Text || at == std::string::npos || item.text.rfind("1:", 0) != 0) continue;
      EXPECT_NEAR(std::atof(item.text.c_str() + 2), set->sheets[k].scale, 0.5) << name << ": " << item.text;
    }
  }
  EXPECT_TRUE(groundSplit) << "the ground floor's plans (22 bays at 1:50) in parts";
  EXPECT_LE(markTables, 2) << "one 部材符号表 of the set (in pages at most)";
}

// D-20: the 矩計図 names the frame's members by the wall (土台・胴差・桁 ...) with their sections and the cut window's
// sash; 内法高 is floor to head (the window's own height is 窓高); the walls' and the roof's callouts say their insulation,
// 防湿 and 通気層 (or that they are not given); the sheet says how its dimensions are taken.
TEST_F(DrawLabels, KanabakariNamesTheMembersTheSashAndItsBases) {
  house();
  const auto drawings = doc::kanabakariDrawings(m.document());
  ASSERT_FALSE(drawings.empty());
  const auto& k = drawings.front();
  std::set<std::string> words;
  for (const auto& mk : k.view.members) words.insert(mk.text);
  // Lane plainelev1: the walls', the roof's and the floors' layers are lists beside the drawing, one under another from the outside in.
  for (const auto& i : k.view.items)
    if (i.kind == draw::Item::Kind::Text) words.insert(i.text);
  const auto has = [&](const std::string& head) {
    return std::any_of(words.begin(), words.end(), [&](const std::string& w) { return w.rfind(head, 0) == 0; });
  };
  EXPECT_TRUE(has("土台 ")) << json(words).dump();
  EXPECT_TRUE(has("桁 ") || has("軒桁 ")) << json(words).dump();
  EXPECT_TRUE(has("外壁")) << json(words).dump();
  EXPECT_TRUE(has("柱") || has("構成 未入力")) << json(words).dump() << ": the wall's layers, or that they are not given";
  bool windowHeight = false, head = false;
  for (const auto& d : k.view.dimensions) {
    windowHeight |= d.text.rfind("窓高 ", 0) == 0;
    if (d.text.rfind("内法高 ", 0) == 0) head = true;
  }
  if (k.cut.throughWindow) {
    EXPECT_TRUE(windowHeight);
    EXPECT_TRUE(has("サッシ ")) << json(words).dump();
  }
  EXPECT_TRUE(head);
  bool basis = false;
  for (const auto& n : k.view.calculationNotes) basis |= n.rfind("寸法の基準：", 0) == 0;
  EXPECT_TRUE(basis);
}

// D-28: a room's name with no place in its room is written close by (just outside its wall, its leader short), not in
// the margin's column with a leader across the drawing; and nothing of it is on other words or lines.
TEST_F(DrawLabels, RoomNameWithNoPlaceInItsRoomStaysCloseBy) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -400}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2800}}}}});
  ok("create_wall", {{"points", {{0, 0}, {8190, 0}, {8190, 6370}, {0, 6370}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ok("create_wall", {{"points", {{0, 5460}, {8190, 5460}}}, {"thickness", 105}, {"height", 2800}});
  for (const double x : {910.0, 1820.0, 2730.0, 3640.0}) ok("create_wall", {{"points", {{x, 5460}, {x, 6370}}}, {"thickness", 105}, {"height", 2800}});
  for (int k = 0; k < 4; ++k) ok("create_room", {{"at", {455 + 910 * k, 5915}}, {"name", "物入" + std::to_string(k + 1)}});
  ok("create_room", {{"at", {4000, 2500}}, {"name", "居間"}});
  ok("create_roof", {{"outline", {{0, 0}, {8190, 0}, {8190, 6370}, {0, 6370}}}, {"base", 2800}, {"pitch", 4}, {"eave", 455}});
  const auto set = doc::drawingSet(m.document(), doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const draw::Sheet* plan = nullptr;
  for (std::size_t i = 0; i < set->names.size(); ++i)
    if (set->names[i].find("1FL 平面図") != std::string::npos) plan = &set->sheets[i];
  ASSERT_NE(plan, nullptr);
  double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
  for (const draw::Item& i : plan->items)
    if (i.pen == draw::Pen::Cut)
      for (const gp_Pnt2d& p : i.points) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
  ASSERT_LT(x0, x1);
  const double near = 25.0 * plan->scale;  // paper mm from the building's walls
  int found = 0;
  for (const draw::Item& i : plan->items) {
    if (i.kind != draw::Item::Kind::Text || i.text.rfind("物入", 0) != 0) continue;
    ++found;
    const gp_Pnt2d& p = i.points.front();
    EXPECT_TRUE(p.X() > x0 - near && p.X() < x1 + near && p.Y() > y0 - near && p.Y() < y1 + near)
        << i.text << " far from the building (" << p.X() << ", " << p.Y() << ")";
  }
  EXPECT_GE(found, 4);
  for (const auto& f : draw::checkSheet(*plan))
    if (f.text.rfind("物入", 0) == 0 && (f.kind == "text_on_text" || f.kind == "line_through_text"))
      ADD_FAILURE() << f.kind << " 「" << f.text << "」 / " << f.other;
}

// D-28: the 壁量計算表's 「理由」 says what its 照合 is when no reason was given (it was empty on a row that passed).
TEST_F(DrawLabels, WallQuantityTableSaysItsReasonOnEveryRow) {
  const auto wall = [](std::string id, std::string direction, json start, json end) {
    return json{{"id", id}, {"floor", "1"}, {"direction", direction}, {"spec", "brace_45x90"},
                {"start", start}, {"end", end}, {"height_mm", 3000}, {"verified", true}};
  };
  const json in = {{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                   {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 20}, {"weight_kn", 40}, {"wind_x_m2", 6}, {"wind_y_m2", 6},
                                {"walls_complete", true}, {"plan", {{"x", {0, 5000}}, {"y", {0, 4000}}}}}}},
                   {"walls", {wall("a", "X", {0, 0}, {4000, 0}), wall("b", "X", {0, 4000}, {4000, 4000}), wall("c", "Y", {0, 0}, {0, 4000}),
                              wall("d", "Y", {5000, 0}, {5000, 4000})}}};
  ok("set_wall_calculation", {{"inputs", in}});
  const auto t = doc::scheduleTable(m.document(), 7);
  ASSERT_FALSE(t.rows.empty());
  ASSERT_EQ(t.headers.back(), "理由");
  for (const auto& row : t.rows) EXPECT_FALSE(row.back().empty()) << row[0] << " " << row[1];
}
