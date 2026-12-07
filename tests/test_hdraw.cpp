// Lane hdraw (例題H の最後の比べ, docs/lanes/hdraw.md): the app's fixes of the differences the last comparison of example H
// with 熊本の作成例 found: the wall quantity tables per wall symbol (耐力壁 A, B …, 準耐力壁等 a, b …), the sheet notes kept on
// the sheets of the set, the sections' ceiling heights and room names, the site plan's distances on their dimension lines.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct HDraw : testing::Test {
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
};

bool hasText(const draw::Sheet& sheet, const std::string& part) {
  return std::any_of(sheet.items.begin(), sheet.items.end(),
                     [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text.find(part) != std::string::npos; });
}

// The 準耐力壁等 of 熊本の作成例 0-10 (せっこうボード 12 片面, 2400 high, clear height 2786): its own 'spec' given as the braced
// bay's, as example H gives it.
json gridframeInputs() {
  const json semi = {{"clear_height_mm", 2786},
                     {"layers", json::array({{{"material", "board"}, {"table2_item", "12"}, {"base_ratio", 0.9},
                                              {"base_source", "告示1100号 別表第二(十二)"}, {"faces", 1}, {"heights_mm", {2400}}}})}};
  const auto wall = [&](std::string id, std::string dir, json start, json end, bool board) {
    json w{{"id", id}, {"floor", "1"}, {"direction", dir}, {"spec", "brace_45x90"}, {"start", start}, {"end", end}, {"height_mm", 2786}, {"verified", true}};
    if (board) w["semi"] = semi;
    return w;
  };
  return json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
              {"floors", {{{"id", "1"}, {"name", "1階"}, {"area_m2", 20.0}, {"lw_cm_m2", 35}, {"lw_source", "テスト"}, {"wind_x_m2", 1}, {"wind_y_m2", 1},
                           {"walls_complete", true}}}},
              {"walls", {wall("A1", "X", {0, 0}, {1820, 0}, false), wall("a1", "X", {0, 0}, {1820, 0}, true), wall("A2", "X", {3640, 0}, {5460, 0}, false),
                         wall("a2", "X", {6000, 0}, {6910, 0}, true), wall("A3", "Y", {0, 0}, {0, 1820}, false)}}};
}

}  // namespace

// #1・#2: a 準耐力壁等 is its own symbol (small letter) even when its 'spec' is the braced bay's; the spec list has a row for
// each kind with the ratio worked out; the existing wall quantity a row per symbol with 壁倍率 × 壁長 ＝ 存在壁量.
TEST_F(HDraw, WallSymbolsKeepBearingAndSemiWallsApart) {
  ASSERT_TRUE(m.setWallCalculation(gridframeInputs().dump()));
  const auto made = construction::checkWallQuantity(m.document());
  ASSERT_TRUE(made);
  const json report = json::parse(*made);
  const auto symbols = construction::wallSymbols(*made);
  ASSERT_EQ(symbols.size(), 2u);
  for (const auto& w : report["walls"]) {
    const std::string key = construction::wallSymbolKey(report, w);
    ASSERT_TRUE(symbols.count(key)) << key;
    EXPECT_EQ(symbols.at(key), w.value("kind", std::string()) == "semi" ? "a" : "A") << w.dump();
  }

  const auto specs = scheduleTable(m.document(), 12);
  ASSERT_EQ(specs.rows.size(), 2u);
  EXPECT_EQ(specs.rows[0][0], "耐力壁");
  EXPECT_EQ(specs.rows[0][1], "A");
  EXPECT_EQ(specs.rows[0][2].find("brace_45x90"), std::string::npos) << specs.rows[0][2];  // the table's name, not the key
  EXPECT_EQ(specs.rows[0][3], "2.00");
  EXPECT_EQ(specs.rows[0][7], "2.00");
  EXPECT_EQ(specs.rows[1][0], "準耐力壁等");
  EXPECT_EQ(specs.rows[1][1], "a");
  EXPECT_NE(specs.rows[1][2].find("せっこうボード"), std::string::npos) << specs.rows[1][2];
  EXPECT_NE(specs.rows[1][2].find("片面"), std::string::npos);
  EXPECT_EQ(specs.rows[1][3], "0.9");
  EXPECT_EQ(specs.rows[1][4], "0.6");
  EXPECT_EQ(specs.rows[1][5], "240.00");
  EXPECT_EQ(specs.rows[1][6], "278.60");
  EXPECT_EQ(specs.rows[1][7], "0.47");  // 0.6 × 0.9 × 2400 / 2786 = 0.465

  const auto existing = scheduleTable(m.document(), 13);
  ASSERT_EQ(existing.rows.size(), 3u);  // X: A and a; Y: A
  const auto value = [](const std::string& s) { return std::stod(s); };
  // X, A: 364 cm × 2.00 = 728.00 in the 耐力壁 column.
  EXPECT_EQ(existing.rows[0][0], "1階");
  EXPECT_EQ(existing.rows[0][1], "X");
  EXPECT_EQ(existing.rows[0][2], "A");
  EXPECT_EQ(existing.rows[0][3], "2.00");
  EXPECT_EQ(existing.rows[0][4], "364.00");
  EXPECT_EQ(existing.rows[0][5], "728.00");
  EXPECT_EQ(existing.rows[0][6], "");
  // X, a: 273 cm × 0.465 in the 準耐力壁等 column.
  EXPECT_EQ(existing.rows[1][0], "");
  EXPECT_EQ(existing.rows[1][2], "a");
  EXPECT_EQ(existing.rows[1][4], "273.00");
  EXPECT_EQ(existing.rows[1][5], "");
  EXPECT_NEAR(value(existing.rows[1][6]), 273.0 * 0.6 * 0.9 * 2400 / 2786, 0.01);
  EXPECT_NEAR(value(existing.rows[1][6]), value(existing.rows[1][3]) * value(existing.rows[1][4]), 273.0 * 0.005 + 0.01);
  EXPECT_NEAR(value(existing.rows[0][7]), 728.0 + value(existing.rows[1][6]), 0.011);
  EXPECT_EQ(existing.rows[2][1], "Y");
  EXPECT_EQ(existing.rows[2][7], "364.00");
}

// #4: the notes put under a storey's plan (the stair's figures) and under the elevations (the finishes) are on the sheets of
// the set: the second layout (with the sheet numbers) left them off.
TEST_F(HDraw, SheetNotesStayOnTheSheetsOfTheSet) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
  ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}});
  ok("create_stair", {{"path", {{7000, 500}, {7000, 4000}}}, {"rise", 3000}, {"width", 800}});
  ok("set_project_outline", {{"items", {{"ext_soffit", "ケイ酸カルシウム板 t6"}, {"ext_gutter", "塩ビ製 半丸"}}}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const std::size_t plan = index(*set, "1FL 平面図");
  ASSERT_LT(plan, set->names.size());
  EXPECT_TRUE(hasText(set->sheets[plan], "有効幅")) << "the stair's line under the plan";
  const std::size_t south = index(*set, "南立面図");
  ASSERT_LT(south, set->names.size());
  EXPECT_TRUE(hasText(set->sheets[south], "仕上げ")) << "the finishes under the elevation";
}

// #3: a section writes the rooms it cuts, their names and their ceilings' heights from their floors (規則 第1条の3 表一 断面図
// 「各階の床及び天井の高さ」; 熊本の作成例 0-7 "CH=2,400").
TEST_F(HDraw, SectionsWriteTheRoomsAndTheirCeilingHeights) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
  const std::string room = ok("create_room", {{"at", {4000, 3000}}, {"name", "居間"}})["id"];
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const std::size_t section = index(*set, "A-A 断面図");
  ASSERT_LT(section, set->names.size());
  EXPECT_TRUE(hasText(set->sheets[section], "居間"));
  EXPECT_TRUE(hasText(set->sheets[section], "CH=2,400"));
  // Not on the elevations (they cut nothing).
  const std::size_t south = index(*set, "南立面図");
  ASSERT_LT(south, set->names.size());
  EXPECT_FALSE(hasText(set->sheets[south], "CH="));
}

// docs/439: a room that is not a 居室 is put in or left out of 必要換気量の計算（全体） by the person (through the AI's
// set_room_ventilation; the panel's 「全体の換気の計算」 makes the same call), the default from the ventilation paths.
TEST_F(HDraw, WholeHouseVentilationTakesTheRoomsThePersonChose) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2800}});
  ok("create_wall", {{"points", {{5000, 0}, {5000, 6000}}}, {"thickness", 120}, {"height", 2800}});
  const std::string living = ok("create_room", {{"at", {2500, 3000}}, {"name", "居間"}})["id"];
  const std::string store = ok("create_room", {{"at", {6500, 3000}}, {"name", "納戸"}})["id"];
  for (const auto& id : {living, store}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
  ASSERT_TRUE(m.setRoomDaylight(living, "dwelling", "equipment"));
  ASSERT_TRUE(m.setRoomVentilation(living, "", 60.0, std::string("第3種 換気扇")));
  const auto hasRoom = [&](const std::string& name) {
    const auto t = sbr::doc::ventilationVolumeTable(m.document());
    return std::any_of(t.rows.begin(), t.rows.end(), [&](const auto& r) { return r.size() > 1 && r[1].find(name) != std::string::npos; });
  };
  EXPECT_TRUE(hasRoom("居間"));
  EXPECT_FALSE(hasRoom("納戸"));  // not on a way: out by default
  ok("set_room_ventilation", {{"id", store}, {"whole_house", "include"}});
  EXPECT_TRUE(hasRoom("納戸"));
  EXPECT_EQ(ok("room_opening_inputs").dump().find("\"whole_house\":\"include\"") != std::string::npos, true);
  ok("set_room_ventilation", {{"id", store}, {"whole_house", "exclude"}});
  EXPECT_FALSE(hasRoom("納戸"));
  EXPECT_FALSE(call("set_room_ventilation", {{"id", store}, {"whole_house", "maybe"}}).value("ok", true));
  ok("undo");
  EXPECT_TRUE(hasRoom("納戸"));  // one undo step: back to include
}
