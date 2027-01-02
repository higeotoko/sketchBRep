// Lane sectab (例題H の 2 回目の比べ, docs/lanes/sectab.md): the sections' and elevations' marks on what the drawing shows, the
// wall quantity tables' ratios as written, the tables' row names on every page, the fences named where they are seen.
// Not example H: a two-storey box with a one-storey wing on its north under a hipped roof cut by the storey above.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct SecTab : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::size_t index(const DrawingSet& set, const std::string& part) {
    for (std::size_t i = 0; i < set.names.size(); ++i)
      if (set.names[i].find(part) != std::string::npos) return i;
    return set.names.size();
  }
  // The house: 2 storeys 6,370 × 4,550 (x 0..6370, y 0..4550), a one-storey wing 3,640 × 2,730 on its north (x 1365..5005,
  // y 4550..7280), hipped roofs 4/10 with 600 eaves; the wing's drawn over the house and cut by the storey above.
  void house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 4550}, {0, 4550}, {0, 0}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
    ok("create_wall", {{"points", {{1365, 4550}, {1365, 7280}, {5005, 7280}, {5005, 4550}}}, {"thickness", 120}, {"base", 0}, {"height", 2900}});
    ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 4550}, {0, 4550}, {0, 0}}}, {"thickness", 120}, {"base", 2900}, {"height", 2800}});
    for (const auto& [at, base, name] : {std::tuple{json{3185, 2275}, 0, "居間"}, {json{3185, 5915}, 0, "納戸"}, {json{3185, 2275}, 2900, "寝室"}}) {
      const std::string id = ok("create_room", {{"at", at}, {"base", base}, {"name", name}})["id"];
      ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    }
    ok("create_roof", {{"outline", {{0, 0}, {6370, 0}, {6370, 4550}, {0, 4550}}}, {"kind", "hip"}, {"height", 5700}, {"pitch", 4}, {"eave", 600}});
    ok("create_roof", {{"outline", {{1365, 0}, {5005, 0}, {5005, 7280}, {1365, 7280}}}, {"kind", "hip"}, {"height", 2900}, {"pitch", 4},
                       {"eave", 600}, {"cut_by_upper_storey", true}});
  }
};

int countText(const draw::Sheet& sheet, const std::string& text) {
  return static_cast<int>(std::count_if(sheet.items.begin(), sheet.items.end(),
                                        [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text == text; }));
}
// Of one drawing on its sheet (lane look3: two elevations share one when both fit): the words nearest its caption.
int countOf(const draw::Sheet& sheet, const std::string& drawing, const std::string& text) {
  std::vector<std::pair<std::string, double>> captions;
  for (const draw::Item& i : sheet.items)
    if (i.kind == draw::Item::Kind::Text && i.height == 5.0 && i.text.find("S=1:") != std::string::npos) captions.push_back({i.text, i.points.front().X()});
  return static_cast<int>(std::count_if(sheet.items.begin(), sheet.items.end(), [&](const draw::Item& i) {
    if (i.kind != draw::Item::Kind::Text || i.text != text || captions.empty()) return false;
    const auto nearest = std::min_element(captions.begin(), captions.end(), [&](const auto& a, const auto& b) {
      return std::abs(a.second - i.points.front().X()) < std::abs(b.second - i.points.front().X());
    });
    return nearest->first.rfind(drawing, 0) == 0;
  }));
}
bool hasText(const draw::Sheet& sheet, const std::string& part) {
  return std::any_of(sheet.items.begin(), sheet.items.end(),
                     [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos; });
}
const draw::Item* textItem(const draw::Sheet& sheet, const std::string& text) {
  for (const draw::Item& i : sheet.items)
    if (i.kind == draw::Item::Kind::Text && i.text == text) return &i;
  return nullptr;
}

}  // namespace

// 申3: a roof's pitch (the 「10」 under each triangle) on the slopes the drawing shows: the wing behind the house is not marked
// on the south elevation (it was written on the walls in front of it), but is on the north (seen). A section marks the roofs
// it cuts only (the wing, past the cut behind the rooms, not).
TEST_F(SecTab, PitchMarksAreOnTheRoofsSeen) {
  house();
  ok("set_section", {{"origin", {0, 2275, 0}}, {"normal", {0, -1, 0}}, {"name", "A-A"}, {"drawing", true}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const std::size_t south = index(*set, "南立面図"), north = index(*set, "北立面図"), section = index(*set, "A-A 断面図");
  ASSERT_LT(south, set->names.size());
  ASSERT_LT(north, set->names.size());
  ASSERT_LT(section, set->names.size());
  // The house's roof: its east and west hips seen sideways from the south and the north, one mark each.
  EXPECT_EQ(countOf(set->sheets[south], "南立面図", "10"), 2);
  EXPECT_EQ(countOf(set->sheets[north], "北立面図", "10"), 4);  // and the wing's two before it
  EXPECT_EQ(countText(set->sheets[section], "10"), 2);
}

// 申2: a room's name on a section stays within the room as cut (its storey's floor to its ceiling): the upper room's name
// over the lower room's, under the roof's ridge.
TEST_F(SecTab, SectionRoomNamesStayInTheirRooms) {
  house();
  ok("set_section", {{"origin", {0, 2275, 0}}, {"normal", {0, -1, 0}}, {"name", "A-A"}, {"drawing", true}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const auto& sheet = set->sheets[index(*set, "A-A 断面図")];
  const draw::Item* lower = textItem(sheet, "居間");
  const draw::Item* upper = textItem(sheet, "寝室");
  ASSERT_TRUE(lower && upper);
  // Sheet units are the model's mm: 2,900 between the floors, each name within its room (2,400 to the ceiling).
  const double apart = upper->points.front().Y() - lower->points.front().Y();
  EXPECT_GT(apart, 2900.0 - 2400.0);
  EXPECT_LT(apart, 2900.0 + 2400.0);
}

// 申1: the effective ratios as the tables write them (2 decimals: cut by default, rounded when chosen), multiplied so that
// 壁長 × 倍率 ＝ 存在壁量 on every row; the choice kept with the inputs, an unknown one refused.
TEST_F(SecTab, WallRatiosAreCutToTheTablesDigits) {
  const json semi = {{"clear_height_mm", 2730},
                     {"layers", json::array({{{"material", "board"}, {"table2_item", "12"}, {"base_ratio", 0.9},
                                              {"base_source", "告示1100号 別表第二(十二)"}, {"faces", 1}, {"heights_mm", {2440}}}})}};
  json in{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
          {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 20.0}, {"lw_cm_m2", 35}, {"lw_source", "テスト"}, {"wind_x_m2", 1}, {"wind_y_m2", 1},
                       {"walls_complete", true}}}},
          {"walls", {{{"id", "A1"}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}}, {"end", {2730, 0}}, {"height_mm", 2730}, {"verified", true}},
                     {{"id", "a1"}, {"floor", "1"}, {"direction", "X"}, {"spec", "brace_45x90"}, {"start", {0, 0}}, {"end", {2730, 0}}, {"height_mm", 2730}, {"verified", true}, {"semi", semi}}}}};
  // 0.6 × 0.9 × 2410 / 2730 = 0.4767…: cut 0.47, rounded 0.48.
  in["walls"][1]["semi"]["layers"][0]["heights_mm"] = {2410};
  const auto rowOf = [&](const char* symbol) {
    for (const auto& r : scheduleTable(m.document(), 13).rows)
      if (r.size() > 6 && r[2] == symbol) return r;
    return std::vector<std::string>{};
  };
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  auto a = rowOf("a");
  ASSERT_FALSE(a.empty());
  EXPECT_EQ(a[3], "0.47");
  EXPECT_EQ(a[4], "273.00");
  EXPECT_EQ(a[6], "128.31");  // 273 × 0.47
  const auto specs = scheduleTable(m.document(), 12);
  EXPECT_TRUE(std::any_of(specs.notes.begin(), specs.notes.end(), [](const std::string& n) { return n.find("切り捨て") != std::string::npos; }));
  in["ratio_rounding"] = "round";
  ASSERT_TRUE(m.setWallCalculation(in.dump()));
  a = rowOf("a");
  EXPECT_EQ(a[3], "0.48");
  EXPECT_EQ(a[6], "131.04");  // 273 × 0.48
  in["ratio_rounding"] = "ceil";
  EXPECT_FALSE(m.setWallCalculation(in.dump()));
  // The AI's way keeps it too.
  in["ratio_rounding"] = "round";
  ok("set_wall_calculation", {{"inputs", in}});
  EXPECT_EQ(rowOf("a")[3], "0.48");
}

// 申5: a table too wide for its paper split by columns keeps the columns that name a row (区分 and 事項) on every page.
TEST_F(SecTab, SplitTablesKeepTheRowNamesOnEveryPage) {
  draw::Table t;
  t.title = "仕様表";
  t.headers = {"区分", "事項", "内容", "状態", "詳しくは"};
  t.keyColumns = 2;
  const std::string wide(300, 'x');
  for (int i = 0; i < 4; ++i) t.rows.push_back({"基礎の構造方法・寸法・材料", "立上りの厚さ " + std::to_string(i), wide, "参考値内", wide});
  // Lane readfix: two long cells a row are broken into lines and the rows kept whole; the columns are split only when there
  // are too many of them to be read so.
  for (int c = 0; c < 12; ++c) {
    t.headers.push_back("項目 " + std::to_string(c));
    for (auto& row : t.rows) row.push_back(wide);
  }
  draw::SheetSpec spec;
  spec.paper = "A3";
  const auto pages = draw::fitTable(t, spec);
  ASSERT_GE(pages.size(), 2u);
  for (const auto& page : pages) {
    ASSERT_GE(page.headers.size(), 3u);
    EXPECT_EQ(page.headers[0], "区分");
    EXPECT_EQ(page.headers[1], "事項");
    EXPECT_EQ(page.rows.front()[1].rfind("立上りの厚さ", 0), 0u);
  }
}

// 見8: a fence's words on the elevation it is seen before the building from, not on the one it stands behind.
TEST_F(SecTab, FencesAreNamedWhereTheyAreSeen) {
  house();
  const std::string site = ok("create_polygon", {{"points", {{-3000, -3000, 0}, {9370, -3000, 0}, {9370, 10280, 0}, {-3000, 10280, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
  ok("set_site_fences", {{"fences", {{{"points", {{-3000, 10280}, {9370, 10280}}}, {"structure", "fence"}, {"status", "new"},
                                      {"fence_height_mm", 1200}, {"name", "裏の柵"}}}}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  EXPECT_TRUE(hasText(set->sheets[index(*set, "北立面図")], "裏の柵"));
  EXPECT_FALSE(hasText(set->sheets[index(*set, "南立面図")], "裏の柵"));
}
