// docs/lanes/drawsmall.md: two kinds of lines on the permit drawings.
// - A2-2: the 空気の流れ arrows on the plans, from the supply vent across each room of the ventilation path table's ways
//   to the exhaust (豊中市 シックハウス平面図記載例), movable by hand as the drawings' words are.
// - A6-2: the 断熱ライン on the 断熱範囲図, one thick line along the insulation, unbroken (熊本県 省エネ仕様基準適合説明図
//   の記載例), in the pen the project sets.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::draw::Item;
using sbr::draw::Pen;

namespace {

// An 8000 x 6000 storey cut in two at x = 4000: 居間 (west, a 居室) and 洗面 (east), walls 3000 high, 2FL at 3000.
struct DrawSmall : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string south, east, north, west, living, wash;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    const json walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}},
                                          {"thickness", 200}, {"height", 3000}})["ids"];
    south = walls[0];
    east = walls[1];
    north = walls[2];
    west = walls[3];
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}});
    living = ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}})["id"];
    wash = ok("create_room", {{"at", {6000, 3000}}, {"name", "洗面"}})["id"];
    ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}});
  }
  // The supply vent in 居間's west wall, the exhaust fan in 洗面's east wall and, with `undercut`, the door's undercut
  // in the partition, the air going east.
  std::string ventilate(bool undercut = true) {
    ok("place_device", {{"kind", "supply_vent"}, {"position", {200, 3000, 2100}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "exhaust_fan"}, {"position", {7800, 3000, 2100}}, {"airflow", {1, 0}}});
    if (!undercut) return {};
    return ok("place_device", {{"kind", "undercut"}, {"position", {4000, 3000, 300}}, {"airflow", {1, 0}}})["id"];
  }
  sbr::draw::View plan(double cut, bool insulation = false) {
    sbr::draw::ViewSpec spec = sbr::draw::planView(cut);
    spec.depth = 1500.0;
    spec.insulation = insulation;
    if (insulation) spec.fill = false;
    spec.title = "テスト平面図";
    auto view = sbr::draw::makeView(modeler.document(), spec);
    EXPECT_TRUE(view) << (view ? "" : view.error());
    return view ? *view : sbr::draw::View{};
  }
  static std::vector<const Item*> withPen(const std::vector<Item>& items, Pen pen) {
    std::vector<const Item*> out;
    for (const Item& i : items)
      if (i.pen == pen) out.push_back(&i);
    return out;
  }
  static std::vector<const Item*> airflowLines(const sbr::draw::Sheet& sheet) {
    std::vector<const Item*> out;
    for (const Item& i : sheet.items)
      if (i.labelKey.find("|airflow|") != std::string::npos) out.push_back(&i);
    return out;
  }
};

TEST(DrawSmallLines, InsulationPiecesMeetAndRunOnAcrossGaps) {
  using sbr::draw::InsulationPiece;
  // A rectangle's sides whose marks stop short of the corners (a section's walls under a roof's band), the south side
  // in two pieces of one wall (broken at a window).
  const std::vector<InsulationPiece> pieces = {{{0, 100}, {0, 2900}, "west"},
                                               {{100, 3050}, {7900, 3050}, "roof"},
                                               {{8000, 2900}, {8000, 100}, "east"},
                                               {{7900, -50}, {5000, -50}, "floor"},
                                               {{3000, -50}, {100, -50}, "floor"}};
  const auto lines = sbr::draw::insulationLines(pieces, 600.0);
  ASSERT_EQ(lines.size(), 1u);
  const auto& loop = lines.front();
  ASSERT_EQ(loop.size(), 5u);  // closed: back to its first point
  EXPECT_LT(loop.front().Distance(loop.back()), 0.5);
  // The corners where the lines meet.
  for (const gp_Pnt2d& corner : {gp_Pnt2d(0, 3050), gp_Pnt2d(8000, 3050), gp_Pnt2d(8000, -50), gp_Pnt2d(0, -50)})
    EXPECT_TRUE(std::any_of(loop.begin(), loop.end(), [&](const gp_Pnt2d& p) { return p.Distance(corner) < 1e-6; }))
        << corner.X() << ", " << corner.Y();
  // Far apart: not joined.
  const auto apart = sbr::draw::insulationLines({{{0, 0}, {0, 1000}, "a"}, {{2000, 2000}, {3000, 2000}, "b"}}, 600.0);
  EXPECT_EQ(apart.size(), 2u);
  // A wall standing up to a ceiling's band within reach meets it (a T: the ceiling goes on).
  const auto tee = sbr::draw::insulationLines({{{0, 0}, {0, 2500}, "wall"}, {{-1000, 2700}, {3000, 2700}, "ceiling"}}, 600.0);
  ASSERT_EQ(tee.size(), 2u);
  bool met = false;
  for (const auto& l : tee)
    for (const gp_Pnt2d& p : l) met = met || p.Distance(gp_Pnt2d(0, 2700)) < 1e-6;
  EXPECT_TRUE(met);
  // Two storeys' walls one over the other (parallel, a floor between): joined straight.
  const auto stacked = sbr::draw::insulationLines({{{0, 0}, {0, 2800}, "1F"}, {{0, 3200}, {0, 5800}, "2F"}}, 600.0);
  ASSERT_EQ(stacked.size(), 1u);
  EXPECT_EQ(stacked.front().size(), 4u);
}

TEST(DrawSmallLines, AirflowArrowHasAFilledHead) {
  const auto arrow = sbr::draw::airflowArrow(gp_Pnt2d(0, 0), gp_Pnt2d(1000, 0), 100.0);
  ASSERT_EQ(arrow.size(), 2u);
  EXPECT_EQ(arrow[0].kind, Item::Kind::Line);
  EXPECT_NEAR(arrow[0].points[1].X(), 750.0, 1e-6);  // the line stops at the head (2.5 mm at 1:100)
  EXPECT_EQ(arrow[1].kind, Item::Kind::Fill);
  EXPECT_EQ(arrow[1].pen, Pen::Visible);
  EXPECT_NEAR(arrow[1].points[0].X(), 1000.0, 1e-6);
}

// A2-2: the arrows follow the ventilation path table's way (docs/338, docs/384), room by room.
TEST_F(DrawSmall, AirflowArrowsFollowTheVentilationPath) {
  EXPECT_TRUE(plan(1100).airflows.empty());  // no devices
  const std::string cut = ventilate();
  const auto rows = sbr::doc::ventilationPaths(modeler.document());
  // docs/467 §5: a room on a 居室's way that is not one itself is in the interior's table as （経路）, as the volume counts it.
  {
    const auto routes = sbr::doc::ventilationRoutes(modeler.document());
    for (const auto& r : sbr::doc::roomSchedule(modeler.document()).rows)
      if (routes.count(r.id)) {
        EXPECT_FALSE(sbr::doc::requiredAirflow(r)) << r.name;
        EXPECT_GT(routes.at(r.id).rate, 0) << r.name;
      }
  }
  const auto row = std::find_if(rows.begin(), rows.end(), [](const auto& r) { return r.name == "居間"; });
  ASSERT_NE(row, rows.end());
  ASSERT_EQ(row->path.size(), 2u);
  ASSERT_EQ(row->steps.size(), 2u);  // the same way as the table: 居間 → 洗面
  EXPECT_EQ(row->steps[0].room, "居間");
  EXPECT_NEAR(row->steps[0].from.X(), 200, 1e-6);   // the supply vent
  EXPECT_NEAR(row->steps[0].to.X(), 4000, 1e-6);    // the undercut
  EXPECT_EQ(row->steps[1].room, "洗面");
  EXPECT_NEAR(row->steps[1].from.X(), 4000, 1e-6);
  EXPECT_NEAR(row->steps[1].to.X(), 7800, 1e-6);    // the exhaust fan
  const auto view = plan(1100);
  ASSERT_EQ(view.airflows.size(), 2u);  // once each, though 洗面 has a way of its own too
  EXPECT_TRUE(view.symbols.count("airflow"));
  EXPECT_TRUE(plan(4100).airflows.empty());  // not on the storey above
  EXPECT_TRUE(plan(1100, true).airflows.empty());  // nor on the insulation plan
  // On the sheet: an arrow per room, clear of the symbols at its ends, a filled head, and the legend.
  sbr::draw::SheetSpec sheetSpec;
  sheetSpec.scale = 100;
  sheetSpec.paper = "A3";
  auto sheet = sbr::draw::layoutSheet(view, sheetSpec);
  ASSERT_TRUE(sheet);
  const auto lines = airflowLines(*sheet);
  ASSERT_EQ(lines.size(), 2u);
  for (const Item* l : lines) {
    EXPECT_EQ(l->kind, Item::Kind::Line);
    // Lane draftfix2 (製図レビュー A-12): a short arrow into where the air leaves the room (12 mm on paper at most), not a line
    // across the room (it was most of the 3.8 m).
    EXPECT_GT(l->points[0].Distance(l->points[1]), 5.0 * 100);
    EXPECT_LE(l->points[0].Distance(l->points[1]), 12.0 * 100 + 1e-6);
    // The vents are on the rooms' middle line (y 3000), where their names are: the arrow goes aside or (docs/467) turns about
    // where the air goes out, clear of them.
    EXPECT_GE(std::max(std::abs(l->points[0].Y() - l->labelAnchor.Y()), std::abs(l->points[0].Y() - l->points[1].Y())), 2.0 * 100);
    for (const Item& i : sheet->items) {
      if (i.kind != Item::Kind::Text || (i.text != "居間" && i.text != "洗面")) continue;
      for (int k = 0; k <= 20; ++k) {
        const gp_Pnt2d q(l->points[0].XY() + (l->points[1].XY() - l->points[0].XY()) * (k / 20.0));
        EXPECT_GT(q.Distance(i.points[0]), 100.0) << "the arrow through " << i.text;
      }
    }
  }
  bool legend = false;
  for (const Item& i : sheet->items) legend = legend || i.text.find("空気の流れ") == 0;
  EXPECT_TRUE(legend);
  // Moved by hand (docs/365): the whole arrow goes, kept with the project, one undo step.
  const std::string key = lines[0]->labelKey;
  EXPECT_NE(key.find("空気の流れ"), std::string::npos);
  const gp_Pnt2d before = lines[0]->points[0];
  ASSERT_TRUE(modeler.setLabelPlacement(key, std::make_pair(5.0, 8.0)));
  sheetSpec.labelPlacements = sbr::doc::labelPlacementsOf(modeler.document());
  auto moved = sbr::draw::layoutSheet(plan(1100), sheetSpec);
  ASSERT_TRUE(moved);
  const Item* again = nullptr;
  for (const Item* l : airflowLines(*moved))
    if (l->labelKey == key) again = l;
  ASSERT_NE(again, nullptr);
  EXPECT_NEAR(again->points[0].X() - again->labelAnchor.X(), 5.0 * 100, 1e-6);
  EXPECT_NEAR(again->points[0].Y() - again->labelAnchor.Y(), 8.0 * 100, 1e-6);
  EXPECT_NEAR(again->points[1].Y() - again->points[0].Y(), lines[0]->points[1].Y() - lines[0]->points[0].Y(), 1e-6);
  ASSERT_TRUE(modeler.undo());
  EXPECT_TRUE(sbr::doc::labelPlacementsOf(modeler.document()).empty());
  (void)before;
  // The undercut the other way: no way to the exhaust, no arrow for 居間.
  ok("delete", {{"ids", {cut}}});
  ok("place_device", {{"kind", "undercut"}, {"position", {4000, 3000, 300}}, {"airflow", {-1, 0}}});
  for (const auto& a : plan(1100).airflows) EXPECT_NE(a.room, "居間");
}

// A2-2: the AI lists the arrows with the words and moves them (drawing_labels / set_label_position).
TEST_F(DrawSmall, AirflowArrowsAreListedForTheAi) {
  ventilate();
  const json labels = ok("drawing_labels", json::object());
  std::string key;
  for (const auto& sheet : labels["sheets"])
    for (const auto& l : sheet["labels"])
      if (l["text"] == "空気の流れ 居間") key = l["key"];
  ASSERT_FALSE(key.empty()) << labels.dump().substr(0, 2000);
  ok("set_label_position", {{"key", key}, {"by", {0, 6}}});
  EXPECT_EQ(sbr::doc::labelPlacementsOf(modeler.document()).count(key), 1u);
  ok("set_label_position", {{"key", key}, {"auto", true}});
  EXPECT_TRUE(sbr::doc::labelPlacementsOf(modeler.document()).empty());
}

// A6-2: the 断熱ライン on the insulation plan: one closed line round the insulated walls, across the window.
TEST_F(DrawSmall, InsulationLineGoesRoundUnbroken) {
  EXPECT_TRUE(withPen(plan(1100, true).items, Pen::Insulation).empty());  // no insulation given
  ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 1}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
  ok("set_insulation", {{"ids", {south, east, north, west}}, {"material", "グラスウール 16K"}, {"thickness_mm", 100},
                        {"conductivity", 0.038}, {"placement", "fill"}, {"source", "架空のカタログ"}});
  ASSERT_GE(sbr::doc::Modeler::insulationRuns(modeler.document(), 1100).size(), 5u);  // broken at the window
  const auto view = plan(1100, true);
  const auto lines = withPen(view.items, Pen::Insulation);
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_EQ(lines[0]->kind, Item::Kind::Polyline);
  EXPECT_TRUE(lines[0]->closed);
  EXPECT_EQ(lines[0]->points.size(), 4u);
  EXPECT_EQ(lines[0]->rgb, sbr::doc::kInsulationLineRgb);
  EXPECT_DOUBLE_EQ(lines[0]->width, sbr::doc::kInsulationLineWidth);
  EXPECT_EQ(&view.items.front(), lines[0]);  // under the marks and the walls
  EXPECT_TRUE(std::find(view.calculationNotes.begin(), view.calculationNotes.end(),
                        "太線：断熱ライン（断熱材の位置を一続きに。色・太さは図面のペンの設定）") != view.calculationNotes.end());
  // The ordinary plan has none.
  EXPECT_TRUE(withPen(plan(1100).items, Pen::Insulation).empty());
  // On the drawing set's insulation sheet, with the legend's sample in the same pen.
  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set);
  bool sheetFound = false;
  for (std::size_t i = 0; i < set->sheets.size(); ++i) {
    if (set->names[i].find("断熱範囲図（1FL）") == std::string::npos) continue;
    sheetFound = true;
    bool legend = false;
    for (const Item& item : set->sheets[i].items) legend = legend || item.text == "断熱ライン（断熱材の位置）";
    EXPECT_TRUE(legend);
    EXPECT_GE(withPen(set->sheets[i].items, Pen::Insulation).size(), 2u);  // the line and the legend's sample
  }
  EXPECT_TRUE(sheetFound);
}

// A6-2: the pen is the project's: set (one undo step), refused when wrong, saved, and written to DXF.
TEST_F(DrawSmall, InsulationLinePenIsTheProjects) {
  ok("set_insulation", {{"ids", {south, east, north, west}}, {"material", "グラスウール 16K"}, {"thickness_mm", 100},
                        {"conductivity", 0.038}, {"placement", "fill"}, {"source", "架空のカタログ"}});
  const json now = ok("set_drawing_pen", {{"line", "insulation"}});
  EXPECT_EQ(now["color"], "#0000FF");
  EXPECT_DOUBLE_EQ(now["width"].get<double>(), 1.0);
  const json set = ok("set_drawing_pen", {{"line", "insulation"}, {"color", "#e60012"}, {"width", 0.7}});
  EXPECT_EQ(set["color"], "#E60012");
  const auto drawn = plan(1100, true);  // kept: the lines point into it
  auto lines = withPen(drawn.items, Pen::Insulation);
  ASSERT_EQ(lines.size(), 1u);
  EXPECT_EQ(lines[0]->rgb, 0xE60012);
  EXPECT_DOUBLE_EQ(lines[0]->width, 0.7);
  // Refused, nothing changed.
  EXPECT_FALSE(call("set_drawing_pen", {{"line", "insulation"}, {"color", "#GG0012"}}).value("ok", true));
  EXPECT_FALSE(call("set_drawing_pen", {{"line", "insulation"}, {"width", 5}}).value("ok", true));
  EXPECT_FALSE(modeler.setInsulationLinePen(std::make_pair(0x1000000, 1.0)));
  EXPECT_EQ(sbr::doc::insulationLinePen(modeler.document()).rgb, 0xE60012);
  // Saved and read back.
  const std::string file = (std::filesystem::path(::testing::TempDir()) / "drawsmall_pen.sbr").u8string();
  ASSERT_TRUE(modeler.save(file));
  sbr::doc::Modeler loaded;
  ASSERT_TRUE(loaded.load(file));
  EXPECT_EQ(sbr::doc::insulationLinePen(loaded.document()).rgb, 0xE60012);
  EXPECT_DOUBLE_EQ(sbr::doc::insulationLinePen(loaded.document()).width, 0.7);
  // DXF: its own layer, the nearest colour of R12's (red).
  sbr::draw::SheetSpec sheetSpec;
  sheetSpec.scale = 100;
  auto sheet = sbr::draw::layoutSheet(plan(1100, true), sheetSpec);
  ASSERT_TRUE(sheet);
  const std::string dxf = (std::filesystem::path(::testing::TempDir()) / "drawsmall_insulation.dxf").u8string();
  ASSERT_TRUE(sbr::draw::writeDxf(*sheet, dxf));
  std::ifstream in(std::filesystem::u8path(dxf), std::ios::binary);
  std::stringstream text;
  text << in.rdbuf();
  EXPECT_NE(text.str().find("POLYLINE\n8\nINSULATION\n62\n1\n"), std::string::npos);
  // Undo: the pen before; back to the default.
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(sbr::doc::insulationLinePen(modeler.document()).rgb, sbr::doc::kInsulationLineRgb);
  ok("set_drawing_pen", {{"line", "insulation"}, {"width", 1.5}});
  ok("set_drawing_pen", {{"line", "insulation"}, {"default", true}});
  EXPECT_DOUBLE_EQ(sbr::doc::insulationLinePen(modeler.document()).width, sbr::doc::kInsulationLineWidth);
}

// A6-2: the section: the walls' line goes on up to the roof's and along it (one line where they meet).
TEST_F(DrawSmall, InsulationLineInTheSectionMeetsTheRoof) {
  const std::string roof = ok("create_roof", {{"outline", {{-500, -500}, {8500, -500}, {8500, 6500}, {-500, 6500}}}, {"kind", "gable"},
                                              {"height", 3000}})["id"];
  ok("set_insulation", {{"ids", {south, east, north, west}}, {"material", "グラスウール 16K"}, {"thickness_mm", 100},
                        {"conductivity", 0.038}, {"placement", "fill"}, {"source", "架空のカタログ"}});
  ok("set_insulation", {{"ids", {roof}}, {"material", "フェノールフォーム"}, {"thickness_mm", 60}, {"placement", "outside"},
                        {"source", "架空のカタログ"}});
  sbr::draw::ViewSpec spec = sbr::draw::sectionView(gp_Pnt(2000, 3000, 0), gp_Dir(1, 0, 0));
  spec.insulation = true;
  spec.fill = false;
  const auto view = sbr::draw::makeView(modeler.document(), spec);
  ASSERT_TRUE(view) << view.error();
  const auto lines = withPen(view->items, Pen::Insulation);
  ASSERT_FALSE(lines.empty());
  // The longest one runs from a wall up over the roof (a corner where they meet): more than two points.
  std::size_t most = 0;
  for (const Item* l : lines) most = std::max(most, l->points.size());
  EXPECT_GE(most, 3u);
}

}  // namespace
