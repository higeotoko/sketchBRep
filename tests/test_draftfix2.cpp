// Lane draftfix2 (docs/lanes/draftfix2.md): the drafting review's middle and low findings (製図レビュー A-7〜A-15, C), as
// rules of the drawings for any house:
// - the words read on a sheet are 2.5 mm at least (notes, marks, levels' heights);
// - the tables have no blank cell, no column empty on every row, the 仕上げ表 its 下地・巾木・廻り縁, the 面積の表 the site;
// - a 求積図 has its parts' factors as dimensions and each part's area beside its code;
// - an elevation names its openings (the 建具表's marks) and its outside finishes, and has the openings' heights;
// - the air's way on a plan is a short arrow, not a line across the room.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/DraftTables.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct DraftFix2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  // A house 5,460 x 3,640 on a grid of 910; a window 1,690 wide in the south wall (sill 900).
  std::string house(double height = 2700) {
    ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 910, 910, 910, 910}}, {"y_spacings", {910, 910, 910, 910}}});
    const json walls = ok("create_wall", {{"points", json::array({{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}, {0, 0}})},
                                          {"thickness", 120}, {"height", height}});
    ok("place_openings", {{"host", walls["ids"][0]}, {"face_normal", {0, -1, 0}}, {"at", {2275, -60, 900}}, {"width", 1690},
                          {"height", 1100}, {"sill", 900}});
    return walls["ids"][0];
  }
  static draw::Sheet laid(const draw::View& view) {
    draw::SheetSpec spec;
    spec.scale = 100;
    auto sheet = draw::layoutSheet(view, spec);
    EXPECT_TRUE(sheet) << sheet.error();
    return sheet ? *sheet : draw::Sheet{};
  }
  static bool hasText(const draw::Sheet& sheet, const std::string& part) {
    return std::any_of(sheet.items.begin(), sheet.items.end(), [&](const draw::Item& i) {
      return i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos;
    });
  }
};
}  // namespace

TEST_F(DraftFix2, TheWordsReadOnASheetAreTwoAndAHalfMillimetresAtLeast) {
  const TextHeights h;
  for (const double v : {h.room, h.level, h.levelValue, h.dimension, h.note, h.mark}) EXPECT_GE(v, kReadableTextHeight);
  // The marks' height is the person's to choose as the others'.
  const json r = ok("set_text_heights", {{"heights", {{"mark", 3.0}}}});
  bool seen = false;
  for (const auto& k : r.value("heights", json::array()))
    if (k.value("kind", std::string()) == "mark") {
      seen = true;
      EXPECT_DOUBLE_EQ(k.value("height", 0.0), 3.0);
    }
  EXPECT_TRUE(seen) << r.dump();
  EXPECT_DOUBLE_EQ(textHeights(m.document()).mark, 3.0);
}

TEST_F(DraftFix2, ATableHasNoBlankCellAndNoColumnEmptyOnEveryRow) {
  draw::Table t;
  t.headers = {"符号", "品番", "防火設備", "注", "幅"};
  t.rows = {{"AW1", "", "", "", "740"}, {"AW2", "", "", "", ""}, {"合計", "", "", "", ""}};
  tidyTableCells(t, {"防火設備"}, {"幅"});
  EXPECT_EQ(t.headers, (std::vector<std::string>{"符号", "防火設備", "幅"}));
  for (const auto& row : t.rows) {
    ASSERT_EQ(row.size(), 3u);
    for (const std::string& cell : row) EXPECT_FALSE(cell.empty());
  }
  // 該当なし 「―」, 未入力 「未入力」 (a total's row: 「―」), each said in the notes.
  EXPECT_EQ(t.rows[1][1], "―");
  EXPECT_EQ(t.rows[1][2], "未入力");
  EXPECT_EQ(t.rows[2][2], "―");
  ASSERT_EQ(t.notes.size(), 2u);
  EXPECT_EQ(t.notes[0], "―：該当なし。");
  EXPECT_EQ(t.notes[1], "未入力：値をまだ入れていない。");
}

TEST_F(DraftFix2, TheFinishScheduleAndTheAreaTableAreFilledIn) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}}));
  house();
  ok("create_slab", {{"outline", {{0, 0}, {5460, 0}, {5460, 3640}, {0, 3640}}}, {"top", 0}, {"thickness", 150}});
  ok("create_room", {{"at", {2730, 1820}}, {"name", "居間"}});
  const draw::Table finish = scheduleTable(m.document(), 3);
  for (const char* column : {"床の下地", "巾木", "壁の下地", "天井の下地", "廻り縁"})
    EXPECT_NE(std::find(finish.headers.begin(), finish.headers.end(), column), finish.headers.end()) << column;
  for (const auto& row : finish.rows)
    for (const std::string& cell : row) EXPECT_FALSE(cell.empty());
  // The area table: the site's area, the plan's ratios against the designated ones, one unit (m²).
  const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {8000, -2000, 0}, {8000, 6000, 0}, {-2000, 6000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  // Lane lawsafe1: 「≦ 200 %」 only with the road's limit known (法第52条第2項): 8 m × 4/10 = 320 %, the 指定 is the smaller.
  ok("set_site_road", {{"start", {-2000, -2000, 0}}, {"end", {8000, -2000, 0}}, {"width_m", 8.0}, {"frontage_m", 10.0}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  ok("set_site_height_conditions", {{"zone", "residential_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  ok("set_project_outline", {{"items", {{"designated_coverage", "60"}, {"designated_far", "200"}}}});
  const draw::Table areas = scheduleTable(m.document(), 2);
  const auto row = [&](const std::string& label) -> std::vector<std::string> {
    for (const auto& r : areas.rows)
      if (!r.empty() && r[0].rfind(label, 0) == 0) return r;
    return {};
  };
  ASSERT_FALSE(row("敷地面積").empty());
  EXPECT_EQ(row("敷地面積").back(), "80.00");
  ASSERT_FALSE(row("建蔽率").empty());
  EXPECT_NE(row("建蔽率").back().find("≦ 60 %"), std::string::npos) << row("建蔽率").back();
  const auto exact = [&](const std::string& label) -> std::vector<std::string> {
    for (const auto& r : areas.rows)
      if (!r.empty() && r[0] == label) return r;
    return {};
  };
  ASSERT_FALSE(exact("容積率").empty());
  EXPECT_NE(exact("容積率").back().find("≦ 200 %"), std::string::npos) << exact("容積率").back();
  for (const std::string& h : areas.headers) EXPECT_EQ(h.find("m2"), std::string::npos) << h;
  for (const auto& r : areas.rows)
    for (const std::string& cell : r) EXPECT_FALSE(cell.empty());
}

TEST_F(DraftFix2, AnAreaDrawingHasItsFormulasFactorsAndEachPartsArea) {
  ASSERT_TRUE(m.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  const json rect = json::array({{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}});
  ok("create_wall", {{"points", rect}, {"thickness", 120}, {"height", 3000}});
  ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 150}});
  const auto sheets = areaEvidenceSheets(m.document());
  ASSERT_TRUE(sheets) << sheets.error();
  ASSERT_FALSE(sheets->empty());
  const draw::Sheet& floor = sheets->front();
  int widths = 0, depths = 0;
  for (const draw::Item& i : floor.items)
    if (i.kind == draw::Item::Kind::Text && i.pen == draw::Pen::Dimension) {
      widths += i.text == "8000";
      depths += i.text == "6000";
    }
  EXPECT_EQ(widths, 1);  // the formula's 8000 × 6000 as dimensions in the part
  EXPECT_EQ(depths, 1);
  EXPECT_TRUE(hasText(floor, "F1 48.000 m²"));
}

TEST_F(DraftFix2, AnElevationNamesItsOpeningsAndHasTheirHeights) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  house(3000);
  draw::ViewSpec spec = draw::elevationView(m.document(), 0);  // the south
  spec.heightDims = true;  // as the drawing set draws its elevations (docs/296)
  const auto view = draw::makeView(m.document(), spec);
  ASSERT_TRUE(view) << view.error();
  const auto openings = openingSchedule(m.document()).rows;
  ASSERT_EQ(openings.size(), 1u);
  const std::string given = openings.front().mark;  // as the 建具表 and the plans name it
  ASSERT_FALSE(given.empty());
  bool mark = false;
  for (const auto& b : view->bracingMarks) mark |= b.text == given;
  EXPECT_TRUE(mark) << given;
  // The opening's sill and head from the FL: 900 and 1,100.
  std::set<std::string> values;
  for (const auto& d : view->dimensions) values.insert(d.text);
  EXPECT_TRUE(values.count("900")) << values.size();
  EXPECT_TRUE(values.count("1,100"));
  const draw::Sheet sheet = laid(*view);
  EXPECT_TRUE(hasText(sheet, given));
}
