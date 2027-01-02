// docs/lanes/kanabakari.md (A6-6, stage 2): the 展開図 of the drawing set.
// The four walls of a room seen from inside it (a, b, c, d: looking at the plan's top, right, bottom, left), drawn from
// the model for the rooms the person names: the walls' openings with their sizes, the ceiling height, the room's width,
// the finishes in a table, the 展開記号 on the storey's plan. None by itself (no room named: no sheet, no mark).
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SectionDetails.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using sbr::draw::Item;

namespace {

// Two storeys 7280 x 5460 with a partition at x = 3640; the west rooms 居間 (1FL, a window in the south wall, a door in
// the partition) and 寝室 (2FL).
struct Tenkaizu : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string south1, partition, living, bedroom;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string wallAt(const json& ids, double x, double y) {
    std::string best;
    double nearest = 1e300;
    for (const auto& id : ids) {
      const auto* o = modeler.document().find(id.get<std::string>());
      if (!o) continue;
      double x0, y0, z0, x1, y1, z1;
      modeler.document().worldBounds(*o).Get(x0, y0, z0, x1, y1, z1);
      const double d = std::hypot((x0 + x1) / 2 - x, (y0 + y1) / 2 - y);
      if (d < nearest) {
        nearest = d;
        best = id.get<std::string>();
      }
    }
    return best;
  }
  void SetUp() override {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 500}}, {{"name", "2FL"}, {"elevation", 3300}}}}});
    const json outline = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}};
    const json w1 = ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"height", 2800}, {"base", 500}})["ids"];
    south1 = wallAt(w1, 3640, 0);
    ok("create_wall", {{"points", outline}, {"type", "exterior_siding"}, {"height", 2600}, {"base", 3300}});
    partition = ok("create_wall", {{"points", {{3640, 0}, {3640, 5460}}}, {"type", "interior_board"}, {"height", 2800}, {"base", 500}})["ids"][0];
    ok("create_wall", {{"points", {{3640, 0}, {3640, 5460}}}, {"type", "interior_board"}, {"height", 2600}, {"base", 3300}});
    ok("place_openings", {{"host", south1}, {"face_normal", {0, -1, 0}}, {"at", {1820, 0, 1950}}, {"sill", 900}, {"width", 1650}, {"height", 1100}});
    ok("place_openings", {{"host", partition}, {"face_normal", {-1, 0, 0}}, {"at", {3640, 2730, 1500}}, {"sill", 0}, {"width", 800}, {"height", 2000}});
    const json plan = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}};
    ok("create_slab", {{"outline", plan}, {"top", 500}, {"thickness", 150}});
    ok("create_slab", {{"outline", plan}, {"top", 3300}, {"thickness", 250}});
    living = ok("create_room", {{"at", {1800, 2700}}, {"base", 500}, {"name", "居間"}})["id"];
    bedroom = ok("create_room", {{"at", {1800, 2700}}, {"base", 3300}, {"name", "寝室"}})["id"];
    ok("create_room", {{"at", {5400, 2700}}, {"base", 500}, {"name", "台所"}});
    ok("set_room_finish", {{"id", living}, {"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}});
    ok("make_ceilings", {{"rooms", {living}}});
  }
  static int dimensions(const sbr::draw::View& view, const std::string& text) {
    return static_cast<int>(std::count_if(view.dimensions.begin(), view.dimensions.end(), [&](const auto& d) { return d.text == text; }));
  }
  static int words(const std::vector<Item>& items, const std::string& text) {
    return static_cast<int>(std::count_if(items.begin(), items.end(), [&](const Item& i) { return i.kind == Item::Kind::Text && i.text == text; }));
  }
  static const std::vector<std::string>* row(const sbr::draw::Table& t, const std::string& first) {
    for (const auto& r : t.rows)
      if (!r.empty() && r[0] == first) return &r;
    return nullptr;
  }
  static std::string grouped(double v) {
    char text[32];
    std::snprintf(text, sizeof text, "%.0f", v);
    std::string s = text;
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
    return s;
  }
  // For looking at a sheet while working on the drawing: SBR_KANABAKARI_DUMP=<folder> writes it as JSON.
  static void dump(const sbr::draw::Sheet& sheet, const std::string& name) {
    const char* folder = std::getenv("SBR_KANABAKARI_DUMP");
    if (!folder || !*folder) return;
    json items = json::array();
    for (const Item& i : sheet.items) {
      json points = json::array();
      for (const auto& p : i.points) points.push_back({p.X(), p.Y()});
      items.push_back({{"kind", static_cast<int>(i.kind)}, {"pen", static_cast<int>(i.pen)}, {"points", points}, {"closed", i.closed},
                       {"text", i.text}, {"height", i.height}, {"angle", i.angle}, {"h", i.hAlign}, {"v", i.vAlign},
                       {"centre", {i.centre.X(), i.centre.Y()}}, {"radius", i.radius}, {"start", i.start}, {"sweep", i.sweep}});
    }
    std::ofstream(std::filesystem::u8path(std::string(folder)) / (name + ".json"), std::ios::binary)
        << json{{"scale", sheet.scale}, {"width", sheet.paperWidth}, {"height", sheet.paperHeight}, {"items", items}}.dump();
  }
};

// With no room named: no 展開図, no mark on the plans.
TEST_F(Tenkaizu, NoneUntilARoomIsNamed) {
  EXPECT_TRUE(sbr::doc::interiorElevationDrawings(modeler.document()).empty());
  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set) << set.error();
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    EXPECT_NE(set->names[i].rfind("展開図", 0), 0u) << set->names[i];
    if (set->names[i] == "1FL 平面図") EXPECT_EQ(words(set->sheets[i].items, "a"), 0);
  }
  const json report = ok("detail_drawings");
  EXPECT_TRUE(report["interior_elevations"]["rooms"].empty());
  EXPECT_EQ(report["interior_elevations"]["candidates"].size(), 3u);
}

// A room named: its four walls, each with the room's width and the ceiling height; the window in c (the south wall,
// looking at the plan's bottom) and the door in b (the partition, on the right), with their sizes; the finishes.
TEST_F(Tenkaizu, TheFourWallsOfTheRoomFromTheModel) {
  const json set = ok("set_detail_drawings", {{"elevation_rooms", {living}}});
  ASSERT_EQ(set["interior_elevations"]["rooms"].size(), 1u);
  EXPECT_EQ(set["interior_elevations"]["drawings"][0]["name"], "展開図（居間）");
  const auto drawings = sbr::doc::interiorElevationDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 1u);
  const auto& d = drawings[0];
  EXPECT_EQ(d.name, "展開図（居間）");
  EXPECT_EQ(d.room, living);
  EXPECT_TRUE(d.view.notes.empty()) << (d.view.notes.empty() ? "" : d.view.notes[0]);
  EXPECT_TRUE(d.scale == 30.0 || d.scale == 50.0);
  for (const char* letter : {"a", "b", "c", "d"}) EXPECT_EQ(words(d.view.items, std::string("居間　") + letter), 1) << letter;
  EXPECT_EQ(dimensions(d.view, "CH=2,400"), 4);
  // The room's size within the wall faces, as the room schedule has it.
  const auto rooms = sbr::doc::Modeler::roomsIn(modeler.document());
  const auto info = std::find_if(rooms.begin(), rooms.end(), [&](const auto& r) { return r.id == living; });
  ASSERT_NE(info, rooms.end());
  ASSERT_GE(info->inner.size(), 3u);
  double x0 = 1e300, x1 = -1e300, y0 = 1e300, y1 = -1e300;
  for (const auto& p : info->inner) {
    x0 = std::min(x0, p.X());
    x1 = std::max(x1, p.X());
    y0 = std::min(y0, p.Y());
    y1 = std::max(y1, p.Y());
  }
  EXPECT_EQ(dimensions(d.view, grouped(x1 - x0)), 2) << grouped(x1 - x0);  // a and c
  EXPECT_EQ(dimensions(d.view, grouped(y1 - y0)), 2) << grouped(y1 - y0);  // b and d
  // The window (c) and the door (b).
  EXPECT_EQ(dimensions(d.view, "1,650"), 1);
  EXPECT_EQ(dimensions(d.view, "1,100"), 1);
  EXPECT_EQ(dimensions(d.view, "900"), 1);
  EXPECT_EQ(dimensions(d.view, "800"), 1);
  EXPECT_EQ(dimensions(d.view, "2,000"), 1);
  // Lines of the model are drawn (the walls cut at the sides, the floor, the ceiling, the openings' edges).
  EXPECT_GT(std::count_if(d.view.items.begin(), d.view.items.end(), [](const Item& i) { return i.kind != Item::Kind::Text; }), 20);

  const auto& t = d.table;
  ASSERT_NE(row(t, "室名"), nullptr);
  EXPECT_EQ((*row(t, "室名"))[1], "居間（1FL）");
  EXPECT_EQ((*row(t, "床"))[1], "フローリング");
  EXPECT_EQ((*row(t, "壁"))[1], "ビニルクロス");
  EXPECT_EQ((*row(t, "天井"))[1], "ビニルクロス");
  EXPECT_EQ((*row(t, "天井高"))[1], "2,400");
  ASSERT_NE(row(t, "大きさ（内法）"), nullptr);
  EXPECT_EQ((*row(t, "大きさ（内法）"))[1], grouped(x1 - x0) + " × " + grouped(y1 - y0));
  EXPECT_EQ((*row(t, "a の開口部"))[1], "なし");
  EXPECT_NE((*row(t, "b の開口部"))[1].find("幅 800 × 高さ 2,000"), std::string::npos) << (*row(t, "b の開口部"))[1];
  EXPECT_EQ((*row(t, "b の開口部"))[1].find("床から"), std::string::npos);
  EXPECT_NE((*row(t, "c の開口部"))[1].find("幅 1,650 × 高さ 1,100（床から 900）"), std::string::npos) << (*row(t, "c の開口部"))[1];
  EXPECT_EQ((*row(t, "d の開口部"))[1], "なし");
}

// base502: the far wall's window keeps its panes, which stand past the depth the view sees (just past the wall's face): the
// stiles where a 引違い's two panes meet, in the window's middle.
TEST_F(Tenkaizu, TheFarWallsWindowKeepsItsPanes) {
  ok("set_opening_fittings", {{"host", south1}, {"fitting", {{"type", "sliding_double"}}}});
  ok("set_detail_drawings", {{"elevation_rooms", {living}}});
  const auto drawings = sbr::doc::interiorElevationDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 1u);
  std::vector<double> uprights;
  for (const Item& i : drawings[0].view.items) {
    if (i.pen != sbr::draw::Pen::Visible || i.points.size() != 2 || std::abs(i.points[0].X() - i.points[1].X()) > 0.1) continue;
    const double length = std::abs(i.points[0].Y() - i.points[1].Y());
    if (length > 800.0 && length < 1101.0) uprights.push_back(i.points[0].X());
  }
  // The window by its frame's two sides, 1650 apart; between them, in the middle, the panes'.
  int windows = 0;
  bool meet = false;
  for (const double left : uprights)
    for (const double right : uprights) {
      if (std::abs(right - left - 1650.0) > 1.0) continue;
      ++windows;
      for (const double x : uprights) meet = meet || std::abs(x - (left + right) / 2) < 60.0;
    }
  EXPECT_GT(windows, 0);
  EXPECT_TRUE(meet);
}

// In the drawing set after the 矩計図, on A3, nothing in the way of anything; the 展開記号 on that storey's plan only.
TEST_F(Tenkaizu, InTheDrawingSetWithItsMarkOnThePlan) {
  ok("set_detail_drawings", {{"elevation_rooms", {living, bedroom}}});
  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set) << set.error();
  const auto at = std::find(set->names.begin(), set->names.end(), std::string("展開図（居間）"));
  ASSERT_NE(at, set->names.end());
  const std::size_t i = static_cast<std::size_t>(at - set->names.begin());
  ASSERT_GT(i, 0u);
  // (lane drawlabels D-20: the 矩計図 names its members and layers, and its table may go on a sheet of its own after it)
  EXPECT_TRUE(set->names[i - 1] == "矩計図" || (i > 1 && set->names[i - 2] == "矩計図" && set->names[i - 1] == "矩計図　各部の構成・仕上げ"))
      << set->names[i - 1];
  ASSERT_LT(i + 1, set->names.size());
  EXPECT_EQ(set->names[i + 1], "展開図（寝室）");
  for (std::size_t k : {i, i + 1}) {
    const auto& sheet = set->sheets[k];
    dump(sheet, k == i ? "tenkaizu" : "tenkaizu2");
    EXPECT_EQ(sheet.paper, "A3");
    EXPECT_FALSE(sheet.overflows);
    EXPECT_TRUE(sheet.scale == 30.0 || sheet.scale == 50.0) << sheet.scale;
    for (const auto& f : sbr::draw::checkSheet(sheet)) ADD_FAILURE() << set->names[k] << ": " << f.kind << " " << f.text << " / " << f.other;
  }
  // 寝室 has no ceiling and no ceiling height in the model: said so (未入力), drawn to the walls' top, no CH figure.
  const auto drawings = sbr::doc::interiorElevationDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 2u);
  EXPECT_EQ(dimensions(drawings[1].view, "CH=2,400"), 0);
  EXPECT_NE((*row(drawings[1].table, "天井高"))[1].find("未入力"), std::string::npos);
  EXPECT_EQ((*row(drawings[1].table, "床"))[1], "未入力");
  // The marks: a, b, c, d once each on each storey's plan.
  for (const char* plan : {"1FL 平面図", "2FL 平面図"}) {
    const auto p = std::find(set->names.begin(), set->names.end(), std::string(plan));
    ASSERT_NE(p, set->names.end()) << plan;
    const auto& sheet = set->sheets[static_cast<std::size_t>(p - set->names.begin())];
    dump(sheet, std::string("tenkaizu_plan_") + plan[0]);
    for (const char* letter : {"a", "b", "c", "d"}) EXPECT_EQ(words(sheet.items, letter), 1) << plan << " " << letter;
    for (const auto& f : sbr::draw::checkSheet(sheet)) ADD_FAILURE() << plan << ": " << f.kind << " " << f.text << " / " << f.other;
  }
  // Only 居間 asked for: no mark on the second storey's plan.
  ok("set_detail_drawings", {{"elevation_rooms", {living}}});
  const auto one = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(one);
  const auto p2 = std::find(one->names.begin(), one->names.end(), std::string("2FL 平面図"));
  ASSERT_NE(p2, one->names.end());
  EXPECT_EQ(words(one->sheets[static_cast<std::size_t>(p2 - one->names.begin())].items, "a"), 0);
}

// Kept with the project, one undo step; what is not a room is refused; a room deleted is left out.
TEST_F(Tenkaizu, TheRoomsAskedForAreKeptWithTheProject) {
  ok("set_detail_drawings", {{"elevation_rooms", {bedroom, living}}});
  auto drawings = sbr::doc::interiorElevationDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 2u);
  EXPECT_EQ(drawings[0].name, "展開図（寝室）");
  EXPECT_EQ(drawings[1].name, "展開図（居間）");
  // The 矩計図's choice is not touched by it.
  EXPECT_TRUE(sbr::doc::detailDrawingsOf(modeler.document()).kanabakari);
  EXPECT_TRUE(sbr::doc::detailDrawingsOf(modeler.document()).kanabakariWalls.empty());

  const std::string file = (std::filesystem::path(::testing::TempDir()) / "tenkaizu_rooms.sbr").u8string();
  ASSERT_TRUE(modeler.save(file));
  sbr::doc::Modeler again;
  ASSERT_TRUE(again.load(file));
  EXPECT_EQ(sbr::doc::detailDrawingsOf(again.document()).elevationRooms, (std::vector<std::string>{bedroom, living}));

  ASSERT_TRUE(modeler.undo());
  EXPECT_TRUE(sbr::doc::detailDrawingsOf(modeler.document()).elevationRooms.empty());
  ASSERT_TRUE(modeler.redo());

  EXPECT_FALSE(call("set_detail_drawings", {{"elevation_rooms", {south1}}})["ok"].get<bool>());
  EXPECT_FALSE(call("set_detail_drawings", {{"elevation_rooms", {living, living}}})["ok"].get<bool>());
  EXPECT_EQ(sbr::doc::detailDrawingsOf(modeler.document()).elevationRooms, (std::vector<std::string>{bedroom, living}));

  ok("delete", {{"ids", {bedroom}}});
  drawings = sbr::doc::interiorElevationDrawings(modeler.document());
  ASSERT_EQ(drawings.size(), 1u);
  EXPECT_EQ(drawings[0].room, living);
  ok("set_detail_drawings", {{"elevation_rooms", json::array()}});
  EXPECT_TRUE(sbr::doc::interiorElevationDrawings(modeler.document()).empty());
}

}  // namespace
