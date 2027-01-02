// Lane plandetail (docs/lanes/plandetail.md): the construction set's plan details (平面詳細図).
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <set>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BuildUps.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PlanDetails.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
namespace api = sbr::api;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct PlanDetail : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::shared_ptr<doc::DrawingSetCache> cache = doc::newDrawingSetCache();
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  void levels(int storeys) {
    json l = json::array({{{"name", "GL"}, {"elevation", -600}}, {{"name", "1FL"}, {"elevation", 0}}});
    if (storeys > 1) l.push_back({{"name", "2FL"}, {"elevation", 2900}});
    ok("set_levels", {{"levels", l}});
  }
  void grid() { ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {1820, 1820, 1820, 1820}}, {"y_spacings", {1820, 1820}}}); }
  void column(double x, double y, double z) {
    ok("create_member", {{"section", {{"kind", "rectangle"}, {"width", 105}, {"depth", 105}}}, {"start", {x, y, z}}, {"length", 2700}, {"role", "column"}});
  }
  void room(double x, double y, double z, const std::string& name, const std::string& floorFinish, std::optional<double> offset = {}) {
    const std::string id = ok("create_room", {{"at", {x, y}}, {"base", z}, {"name", name}}).at("id");
    doc::RoomFinish f;
    f.floor = floorFinish;
    f.ceilingHeight = 2400;
    f.floorOffset = offset;
    ASSERT_TRUE(m.setRoomFinish(id, f));
  }
  // A storey 7,280 x 3,640 on the grid (X1..X5, Y1..Y3), an inner wall on X3 with a door, a window in the south wall 500 off X2.
  void storey(double z) {
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"type", "exterior_siding"}, {"height", 2700}, {"base", z}});
    ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2700}, {"base", z}});
    ok("place_openings", {{"at", {2820, 0, z + 1000}}, {"width", 1000}, {"height", 1100}, {"sill", 800}});
    ok("place_openings", {{"at", {3640, 2700, z + 1000}}, {"width", 780}, {"height", 2000}, {"sill", 0}});
    column(0, 0, z), column(3640, 0, z), column(3640, 1000, z), column(5000, 3640, z);
    room(1800, 1800, z, "居間", "フローリング t12");
    room(5400, 1800, z, "納戸", "合板 t12", -100.0);
  }
  doc::DrawingSet set(const std::string& purpose) {
    doc::DrawingSetSpec spec;
    spec.purpose = purpose;
    spec.paper = "A3";
    spec.cache = cache;
    const auto made = doc::drawingSet(m.document(), spec);
    EXPECT_TRUE(made) << made.error();
    return made ? *made : doc::DrawingSet{};
  }
  static std::vector<const draw::Sheet*> details(const doc::DrawingSet& s) {
    std::vector<const draw::Sheet*> out;
    for (std::size_t k = 0; k < s.names.size(); ++k)
      if (has(s.names[k], "平面詳細図")) out.push_back(&s.sheets[k]);
    return out;
  }
  static int count(const draw::Sheet& sheet, const std::string& text, std::optional<draw::Pen> pen = {}) {
    return static_cast<int>(std::count_if(sheet.items.begin(), sheet.items.end(), [&](const draw::Item& i) {
      return i.kind == draw::Item::Kind::Text && i.text == text && (!pen || i.pen == *pen);
    }));
  }
  static bool says(const draw::Sheet& sheet, const std::string& part) {
    return std::any_of(sheet.items.begin(), sheet.items.end(), [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && has(i.text, part); });
  }
  static std::string findings(const draw::Sheet& sheet) {
    std::string out;
    for (const draw::SheetFinding& f : draw::checkSheet(sheet)) out += f.kind + "「" + f.text + "」/「" + f.other + "」 ";
    return out;
  }
  std::vector<doc::PlanDetailSheet> made(const std::string& paper = "A3") {
    draw::ViewSpec plan = draw::planView(1100);
    plan.depth = 1500;
    plan.excludeTags = doc::planExcludedTags();
    return doc::planDetailSheets(m.document(), plan, "1FL 平面詳細図", 50, paper);
  }
  static draw::Sheet laid(const doc::PlanDetailSheet& d, const std::string& paper = "A3") {
    draw::SheetSpec spec;
    spec.scale = 50;
    spec.paper = d.paper.empty() ? paper : d.paper;
    spec.title.drawing = d.name;
    const auto sheet = draw::layoutSheetWithTables(d.view, {}, spec);
    EXPECT_TRUE(sheet) << sheet.error();
    return sheet ? *sheet : draw::Sheet{};
  }
  static bool noted(const draw::View& v, const std::string& part) {
    return std::any_of(v.calculationNotes.begin(), v.calculationNotes.end(), [&](const std::string& n) { return has(n, part); });
  }
};
}  // namespace

// codereview2 #23 (tested by codereview3): a flight that starts exactly on a grid line: its treads once, and no size of 0.
TEST_F(PlanDetail, AFlightFromAGridLineIsWrittenOnce) {
  levels(2);
  grid();
  storey(0);
  ok("create_stair", {{"path", {{0, 2900}, {3000, 2900}}}, {"base", 0}, {"top", 2900}, {"width", 780}});
  ok("create_stair", {{"path", {{5460, 900}, {3900, 900}}}, {"base", 0}, {"top", 2900}, {"width", 780}});
  const auto sheets = made();
  ASSERT_FALSE(sheets.empty());
  int treads = 0, zero = 0;
  for (const auto& d : sheets) {
    const draw::Sheet s = laid(d);
    zero += count(s, "0", draw::Pen::Dimension);
    for (const draw::Item& i : s.items) treads += i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Dimension && has(i.text, "踏面");
  }
  EXPECT_EQ(zero, 0);
  EXPECT_EQ(treads, 2);
}

TEST_F(PlanDetail, OneStoreyHouseHasOneAtOneToFiftyInTheConstructionSetOnly) {
  levels(1);
  grid();
  storey(0);
  const doc::DrawingSet built = set("construction");
  const auto sheets = details(built);
  ASSERT_EQ(sheets.size(), 1u);
  const draw::Sheet& s = *sheets[0];
  EXPECT_DOUBLE_EQ(s.scale, 50.0);
  EXPECT_EQ(s.paper, "A3");
  EXPECT_FALSE(s.overflows);
  EXPECT_EQ(findings(s), "");
  // The grid lines' spans by their symbols once each (4 + 2), the wholes once each. Lane sitefix2 (B-15): the tier over the
  // drawing (the north wall's column at 460 from X4) is whole, its three spans with nothing in them too, so it adds up to
  // the 7,280; the right (nothing of its own there) has none.
  EXPECT_EQ(count(s, "1,820", draw::Pen::Dimension), 6 + 3);
  EXPECT_EQ(count(s, "7,280", draw::Pen::Dimension), 1);
  EXPECT_EQ(count(s, "3,640", draw::Pen::Dimension), 1);
  // The openings and columns off the grid lines: the window (500 from X2, 1,000 wide: X3 is 320 on), the door (780 wide, 330
  // from Y2 at 1,820 + 490), the column in the inner wall (820 from Y2), the one in the north wall (460 from X4).
  for (const char* v : {"500", "1,000", "320", "780", "820"}) EXPECT_GE(count(s, v, draw::Pen::Dimension), 1) << v;
  // The clear sizes are between the walls' finished faces, as the rooms' inner outlines have them.
  for (const doc::RoomInfo& r : doc::Modeler::roomsIn(m.document())) {
    ASSERT_TRUE(r.innerKnown);
    double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
    for (const gp_Pnt& p : r.inner) x0 = std::min(x0, p.X()), x1 = std::max(x1, p.X()), y0 = std::min(y0, p.Y()), y1 = std::max(y1, p.Y());
    for (const double size : {x1 - x0, y1 - y0}) {
      std::string v = std::to_string(std::llround(size));
      if (v.size() > 3) v.insert(v.size() - 3, ",");
      EXPECT_GE(count(s, v, draw::Pen::Dimension), 1) << r.name << " " << v;
    }
  }
  // The symbols are the schedules' own.
  for (const auto& row : doc::openingSchedule(m.document()).rows) EXPECT_GE(count(s, row.mark), 1) << row.mark;
  const doc::BuildUps codes = doc::buildUps(m.document());
  std::set<std::string> wallCodes;
  for (const auto& [id, code] : codes.ofObject)
    if (m.document().find(id)->attributes.at("kind") == "wall") wallCodes.insert(code);
  EXPECT_EQ(wallCodes.size(), 2u);
  for (const std::string& code : wallCodes) EXPECT_GE(count(s, code), 1) << code;
  ASSERT_EQ(codes.floorOf.size(), 2u);
  for (const auto& [id, code] : codes.floorOf) EXPECT_TRUE(says(s, code + " CH=2,400")) << code;
  EXPECT_TRUE(says(s, "FL-100"));
  // No build-up written out (the 部位の構成表 has it), none of the application's marks.
  EXPECT_FALSE(says(s, "サイディング"));
  EXPECT_FALSE(says(s, "延焼"));
  EXPECT_FALSE(says(s, "m²)"));

  for (const char* purpose : {"all", "submit"}) EXPECT_TRUE(details(set(purpose)).empty()) << purpose;
}

TEST_F(PlanDetail, TheWallsLayersAreThinLinesInAThinnerCut) {
  levels(1);
  grid();
  storey(0);
  const auto sheets = made();
  ASSERT_EQ(sheets.size(), 1u);
  int layers = 0;
  for (const draw::Item& i : sheets[0].view.items) {
    if (i.pen == draw::Pen::Cut) {
      EXPECT_LT(i.width, 0.5) << "a 9 mm layer is 0.18 mm on paper";
    }
    if (i.pen == draw::Pen::Visible && i.kind == draw::Item::Kind::Line && std::abs(i.width - 0.13) < 1e-9) ++layers;
  }
  EXPECT_GE(layers, 4 * 3) << "the outer walls' siding, cavity, sheathing and board";
}

TEST_F(PlanDetail, TwoStoreysHaveOneEachWithTheirOwnRooms) {
  levels(2);
  grid();
  storey(0);
  storey(2900);
  const doc::DrawingSet built = set("construction");
  const auto sheets = details(built);
  ASSERT_EQ(sheets.size(), 2u);
  for (const draw::Sheet* s : sheets) {
    EXPECT_EQ(findings(*s), "");
    EXPECT_EQ(count(*s, "居間"), 1);
    EXPECT_EQ(count(*s, "納戸"), 1);
  }
  // After the floor plans, before the ceiling plans.
  std::vector<std::size_t> plans, detail, ceilings;
  for (std::size_t k = 0; k < built.names.size(); ++k) {
    if (has(built.names[k], "平面詳細図")) detail.push_back(k);
    else if (has(built.names[k], "FL 平面図")) plans.push_back(k);
    else if (has(built.names[k], "天井伏図")) ceilings.push_back(k);
  }
  ASSERT_FALSE(plans.empty());
  ASSERT_FALSE(ceilings.empty());
  EXPECT_LT(plans.back(), detail.front());
  EXPECT_LT(detail.back(), ceilings.front());
}

TEST_F(PlanDetail, ASlantedWallIsDimensionedAlongItself) {
  levels(1);
  // No grid; the north-east corner cut by a wall at 45 degrees (3,640,3,640) - (5,460, 1,820), a window in it.
  const json walls = ok("create_wall", {{"points", {{0, 0}, {5460, 0}, {5460, 1820}, {3640, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  const std::string slanted = walls["ids"][2];
  ok("place_openings", {{"host", slanted}, {"face_normal", {std::sqrt(0.5), std::sqrt(0.5), 0}}, {"at", {4550, 2730, 1000}}, {"width", 900}, {"height", 1000}, {"sill", 900}});
  room(2000, 1800, 0, "居間", "フローリング t12");
  const auto sheets = made();
  ASSERT_EQ(sheets.size(), 1u);
  const draw::Sheet s = laid(sheets[0]);
  EXPECT_EQ(findings(s), "");
  int along = 0;
  for (const draw::Item& i : s.items)
    if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Dimension && std::abs(std::abs(i.angle) - M_PI / 4) < 1e-6) {
      ++along;
      EXPECT_TRUE(i.text == "900" || i.text == "837" || i.text == "2,574") << i.text;  // 1,820 x sqrt 2 = 2,574
    }
  EXPECT_GE(along, 3);
  // Its width is not written again, shortened, in the square tiers (900 x cos 45 = 636).
  EXPECT_EQ(count(s, "636", draw::Pen::Dimension), 0);
  // The walls' centre lines stand for the grid lines the model has not, with no bubbles of names it has not.
  EXPECT_TRUE(noted(sheets[0].view, "通り芯がモデルに無い"));
  EXPECT_EQ(std::count_if(s.items.begin(), s.items.end(), [](const draw::Item& i) { return i.pen == draw::Pen::GridLabel; }), 0);
  EXPECT_EQ(count(s, "5,460", draw::Pen::Dimension), 1);
  // Where the building turns: 3,640 along the north side, 1,820 up the east one, with the rests.
  EXPECT_EQ(count(s, "3,640", draw::Pen::Dimension), 2) << "the west side's whole and the north wall";
  EXPECT_EQ(count(s, "1,820", draw::Pen::Dimension), 3);
}

TEST_F(PlanDetail, ACurvedWallSaysItsRadius) {
  levels(1);
  grid();
  storey(0);
  // A quarter round wall outside, r 2,000 to 2,120 about (7,280, 0): turned from an upright strip.
  sbr::geom::SketchPlane upright = sbr::geom::SketchPlane::ground();
  upright.origin = gp_Pnt(9280, 0, 0);
  upright.normal = gp_Dir(0, -1, 0);
  upright.xDir = gp_Dir(1, 0, 0);
  const auto strip = m.createRectangle(upright, 120, 2700);
  ASSERT_TRUE(strip) << strip.error();
  const auto round = m.revolveObject(*strip, gp_Ax1(gp_Pnt(7280, 0, 0), gp_Dir(0, 0, 1)), M_PI / 2);
  ASSERT_TRUE(round) << round.error();
  ASSERT_TRUE(m.setAttribute({*round}, "kind", "wall"));
  const auto sheets = made();
  ASSERT_EQ(sheets.size(), 1u);
  const draw::Sheet s = laid(sheets[0]);
  EXPECT_EQ(findings(s), "");
  EXPECT_EQ(count(s, "R2,000", draw::Pen::Dimension), 1);
  EXPECT_TRUE(noted(sheets[0].view, "R2,000・R2,120"));
  EXPECT_TRUE(noted(sheets[0].view, "X5 通り上・Y1 通り上"));
}

TEST_F(PlanDetail, ALargerPaperThenPartsAtGridLines) {
  levels(1);
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", json::array({3640, 3640, 3640, 3640, 3640, 3640, 3640, 3640})}, {"y_spacings", {3640, 3640}}});
  const auto house = [&](double length) {
    ok("create_wall", {{"points", {{0, 0}, {length, 0}, {length, 7280}, {0, 7280}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
    room(1800, 1800, 0, "広間", "フローリング t12");
  };
  house(29120);
  // 29.12 m at 1:50 is 582 mm: over A2 (594) with its dimensions, so in parts on A2.
  const auto parts = made();
  ASSERT_EQ(parts.size(), 2u);
  int whole = 0;
  for (const auto& p : parts) {
    EXPECT_EQ(p.paper, "A2");
    EXPECT_TRUE(has(p.name, "/2：")) << p.name;
    EXPECT_FALSE(p.view.keyPlan.empty());
    EXPECT_TRUE(noted(p.view, "区画に分けました"));
    const draw::Sheet s = laid(p);
    EXPECT_FALSE(s.overflows);
    EXPECT_EQ(findings(s), "");
    EXPECT_GE(count(s, "3,640", draw::Pen::Dimension), 4) << "each part has its grid lines' spans";
    whole += count(s, "広間");
  }
  EXPECT_EQ(whole, 1) << "a room is named in one of the parts";
}

TEST_F(PlanDetail, AHouseTooLongForA3GoesOnA2Whole) {
  levels(1);
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", json::array({3640, 3640, 3640, 3640, 3640})}, {"y_spacings", {3640, 3640}}});
  ok("create_wall", {{"points", {{0, 0}, {18200, 0}, {18200, 7280}, {0, 7280}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  const auto one = made();
  ASSERT_EQ(one.size(), 1u);
  EXPECT_EQ(one[0].paper, "A2");
  EXPECT_FALSE(one[0].view.spec.window);
}

TEST_F(PlanDetail, WhatTheModelLacksIsSaidNotDrawn) {
  levels(1);
  grid();
  ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 3640}, {0, 3640}, {0, 0}}}, {"thickness", 120}, {"height", 2700}});
  ok("create_room", {{"at", {1800, 1800}}, {"name", "居間"}});
  ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"thickness", 120}, {"height", 2700}});
  ok("create_room", {{"at", {5400, 1800}}, {"name", "吹抜け"}});
  const auto sheets = made();
  ASSERT_EQ(sheets.size(), 1u);
  const draw::View& v = sheets[0].view;
  EXPECT_TRUE(noted(v, "構成が未入力の内壁・外壁"));
  EXPECT_TRUE(noted(v, "床の仕上げが未入力の室：居間"));
  EXPECT_FALSE(noted(v, "吹抜け"));  // lane drawreview7: a void has no floor to give
  EXPECT_FALSE(noted(v, "建具表"));
  const draw::Sheet s = laid(sheets[0]);
  EXPECT_FALSE(says(s, "CH="));
  EXPECT_EQ(findings(s), "");
}
