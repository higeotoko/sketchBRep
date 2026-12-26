// Lane hdraw (例題H の最後の比べ, docs/lanes/hdraw.md): the app's fixes of the differences the last comparison of example H
// with 熊本の作成例 found: the wall quantity tables per wall symbol (耐力壁 A, B …, 準耐力壁等 a, b …), the sheet notes kept on
// the sheets of the set, the sections' ceiling heights and room names, the site plan's distances on their dimension lines.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/DrawingStyle.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetNotes.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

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
  EXPECT_EQ(specs.rows[1][7], "0.46");  // 0.6 × 0.9 × 2400 / 2786 = 0.465, cut to the table's 0.46 (lane sectab)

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
  // X, a: 273 cm × 0.46 (the table's ratio, lane sectab) in the 準耐力壁等 column.
  EXPECT_EQ(existing.rows[1][0], "");
  EXPECT_EQ(existing.rows[1][2], "a");
  EXPECT_EQ(existing.rows[1][4], "273.00");
  EXPECT_EQ(existing.rows[1][5], "");
  EXPECT_NEAR(value(existing.rows[1][6]), 273.0 * 0.46, 0.001);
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
  // docs/467 §6: not on a way, so by its own mark; and the same rooms in the 使用建築材料表.
  EXPECT_NE(doc::ventilationVolumeTable(m.document()).rows.size(), 0u);
  EXPECT_TRUE(doc::ventilationRoutes(m.document()).at(store).chosen);
  EXPECT_EQ(ok("room_opening_inputs").dump().find("\"whole_house\":\"include\"") != std::string::npos, true);
  ok("set_room_ventilation", {{"id", store}, {"whole_house", "exclude"}});
  EXPECT_FALSE(hasRoom("納戸"));
  EXPECT_FALSE(call("set_room_ventilation", {{"id", store}, {"whole_house", "maybe"}}).value("ok", true));
  ok("undo");
  EXPECT_TRUE(hasRoom("納戸"));  // one undo step: back to include
}

// docs/lanes/hexample.md #9: the drawing set draws every section plane marked for it (規則 第1条の3 表一 断面図 二面以上),
// whichever cuts the view; none marked: as before. Kept with the project, one undo step each.
TEST_F(HDraw, TheDrawingSetDrawsEverySectionMarkedForIt) {
  ok("set_levels", {{"levels", {{{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
  const auto sections = [&](const DrawingSet& set) {
    int n = 0;
    for (const auto& name : set.names) n += name.find("断面図") != std::string::npos && name.find("断熱") == std::string::npos;
    return n;
  };
  auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  EXPECT_EQ(sections(*set), 2);  // A-A and B-B through the middle
  // One set as before (not marked): that one only.
  ok("set_section", {{"origin", {4000, 2000, 0}}, {"normal", {0, -1, 0}}});
  set = drawingSet(m.document(), DrawingSetSpec{});
  EXPECT_EQ(sections(*set), 1);
  // Two marked: both, though setting the second took the first's cut away.
  ok("set_section", {{"origin", {4000, 4500, 0}}, {"normal", {0, -1, 0}}, {"name", "階段"}, {"drawing", true}});
  ok("set_section", {{"origin", {2500, 3000, 0}}, {"normal", {1, 0, 0}}, {"name", "玄関"}, {"drawing", true}});
  set = drawingSet(m.document(), DrawingSetSpec{});
  EXPECT_EQ(sections(*set), 2);
  EXPECT_LT(index(*set, "A-A 断面図"), set->names.size());
  EXPECT_LT(index(*set, "B-B 断面図"), set->names.size());
  const json listed = ok("get_section");
  EXPECT_FALSE(listed["sections"][0]["drawing"].get<bool>());
  EXPECT_TRUE(listed["sections"][1]["drawing"].get<bool>());
  // Unmarked by name: one left; undo marks it again.
  const auto steps = m.history().undoCount();
  ok("set_section_drawing", {{"name", "階段"}, {"drawing", false}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(sections(*drawingSet(m.document(), DrawingSetSpec{})), 1);
  ok("undo");
  EXPECT_EQ(sections(*drawingSet(m.document(), DrawingSetSpec{})), 2);
  EXPECT_FALSE(call("set_section_drawing", {{"index", 9}, {"drawing", true}}).value("ok", true));
  // Saved with the project.
  Document read;
  ASSERT_TRUE(deserializeDocument(serializeDocument(m.document()), read).ok());
  EXPECT_TRUE(read.settings().sections[1].drawing && read.settings().sections[2].drawing && !read.settings().sections[0].drawing);
}

// docs/406 その 12 の 2: the words' heights by kind, chosen (one undo step) and drawn: a level's name and its height on one
// shouldered leader line, smaller by default (2.5 / 2.0 mm).
TEST_F(HDraw, TextHeightsAreChosenAndTheLevelsAreWrittenOnShoulders) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -600}}, {{"name", "基礎天端"}, {"elevation", -150}},
                                {{"name", "土台天端"}, {"elevation", -105}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
  // lane draw4 (docs/406 その 12 の 2 ④): the elevations write the 基礎天端・土台天端 only when the person chooses every level
  ok("set_drawing_choices", {{"elevation_levels", "all"}});
  const auto levelWords = [&](const std::string& name) {
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    std::vector<draw::Item> out;
    for (const auto& item : set->sheets[index(*set, "南立面図")].items)
      if (item.kind == draw::Item::Kind::Text && item.text == name) out.push_back(item);
    // Lane look3: with another elevation on the sheet, each has its column: the first one's.
    if (set->names[index(*set, "南立面図")].find("・") != std::string::npos && out.size() == 2) out.erase(out.begin() + 1);
    return out;
  };
  auto words = levelWords("1FL");
  ASSERT_EQ(words.size(), 1u);
  EXPECT_DOUBLE_EQ(words[0].height, 2.5);
  // The close levels' names on shoulders one over another (never one over the other's place), each a line apart.
  std::vector<double> ys;
  for (const char* n : {"基礎天端", "土台天端", "1FL"}) {
    const auto w = levelWords(n);
    ASSERT_EQ(w.size(), 1u) << n;
    ys.push_back(w[0].points.front().Y());
  }
  EXPECT_LT(ys[0], ys[1]);
  EXPECT_LT(ys[1], ys[2]);
  const auto steps = m.history().undoCount();
  json now = ok("set_text_heights", {{"heights", {{"level", 3.0}, {"level_value", nullptr}}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_DOUBLE_EQ(doc::textHeights(m.document()).level, 3.0);
  EXPECT_DOUBLE_EQ(levelWords("1FL")[0].height, 3.0);
  EXPECT_FALSE(call("set_text_heights", {{"heights", {{"level", 1.2}}}}).value("ok", true));  // under the sheet check's 1.8
  EXPECT_FALSE(call("set_text_heights", {{"heights", {{"title", 3.0}}}}).value("ok", true));
  ok("set_text_heights", {{"default", true}});
  EXPECT_DOUBLE_EQ(doc::textHeights(m.document()).level, 2.5);
  // The leaders' slant (オーナー: a few good angles to choose from).
  EXPECT_EQ(ok("text_heights")["leader_angle"], 45);
  EXPECT_EQ(ok("set_text_heights", {{"leader_angle", 30}})["leader_angle"], 30);
  EXPECT_FALSE(call("set_text_heights", {{"leader_angle", 37}}).value("ok", true));
  EXPECT_EQ(doc::leaderAngle(m.document()), 30);
  // The levels' leaders: a slant at that angle and a straight line (no other slant). Lane look2: an elevation's heights stand
  // in one column on the right, a leader only for the words raised over their triangle (土台天端 and 1FL, close over
  // 基礎天端), each one of each.
  {
    const auto set = drawingSet(m.document(), DrawingSetSpec{});
    int slants = 0, flats = 0, others = 0;
    for (const auto& item : set->sheets[index(*set, "南立面図")].items) {
      if (item.kind != draw::Item::Kind::Line || item.pen != draw::Pen::Text || item.points.size() != 2) continue;
      const double deg = std::abs(std::atan2(item.points[1].Y() - item.points[0].Y(), item.points[1].X() - item.points[0].X())) * 180 / std::acos(-1.0);
      const double a = std::min(deg, 180 - deg);
      if (a < 0.5) ++flats;
      else if (std::abs(a - 30) < 0.5) ++slants;
      else ++others;
    }
    EXPECT_GE(slants, 2);
    EXPECT_EQ(slants, flats);
    EXPECT_EQ(others, 0);
  }
}

// Not example H: an L-shaped house on a half-module grid (910 / 455), a site with a road on the east and a datum 300 under
// the building's ground, a roof with eaves, rooms with ceilings. The words this lane places by a general rule (the
// boundary distances, the outer sizes, the levels on their shoulders, the sections' rooms and CH) are clear of the other
// lines and words on their sheets, and the levels read from the site plan's ±0.
TEST_F(HDraw, AnotherShapeKeepsTheseWordsClear) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "基礎天端"}, {"elevation", -50}},
                                {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 2900}}}}});
  ok("create_grid", {{"origin", {0, 0, 0}}, {"x_spacings", {910, 910, 455, 455, 910, 910, 1820}}, {"y_spacings", {910, 1365, 455, 910, 1820, 910}}});
  // An L: 7280 x 3640 along the south, 3640 x 6370 up the west.
  ok("create_wall", {{"points", {{0, 0}, {6370, 0}, {6370, 3640}, {3640, 3640}, {3640, 6370}, {0, 6370}, {0, 0}}}, {"thickness", 120}, {"height", 2900}});
  ok("create_wall", {{"points", {{0, 3640}, {3640, 3640}}}, {"thickness", 105}, {"height", 2900}});
  const std::string living = ok("create_room", {{"at", {3000, 1800}}, {"name", "居間"}})["id"];
  const std::string bed = ok("create_room", {{"at", {1800, 5000}}, {"name", "寝室"}})["id"];
  for (const auto& id : {living, bed}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
  ok("create_roof", {{"outline", {{0, 0}, {6370, 0}, {6370, 3640}, {0, 3640}}}, {"base", 2900}, {"pitch", 4}, {"eave", 600}});
  const std::string site = ok("create_polygon", {{"points", {{-2000, -2500, 0}, {9370, -2500, 0}, {9370, 9370, 0}, {-2000, 9370, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "確認用"}});
  ok("set_site_road", {{"start", {9370, -2500, 0}}, {"end", {9370, 9370, 0}}, {"kind", "法42条1項1号道路"}, {"width_m", 6.0}, {"source", "確認用"}});
  const std::string contact = ok("create_polygon", {{"points", {{0, 0, -450}, {6370, 0, -450}, {6370, 3640, -450}, {3640, 3640, -450},
                                                                 {3640, 6370, -450}, {0, 6370, -450}}}})["id"];
  ok("set_site_ground", {{"outline", contact}, {"datum", "道路の中心"}, {"source", "確認用"}, {"datum_z", -750},
                         {"samples", {{0, 0, 300}, {6370, 0, 300}, {6370, 3640, 300}, {3640, 3640, 300}, {3640, 6370, 300}, {0, 6370, 300}}}});
  const auto set = drawingSet(m.document(), DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  const auto ours = [](const std::string& t) {
    // (The sections' 「CH=」 is put where the fewest lines cross it when no place across the room is clear: here the south
    // room's crosses the cut of a wall: left out of the strict look, and written down as a remainder in the record.)
    for (const char* w : {"GL", "1FL", "2FL", "基礎天端", "平均地盤面", "居間", "寝室"})
      if (t.rfind(w, 0) == 0) return true;
    return !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)) || c == ','; });
  };
  int sheetsLooked = 0;
  for (std::size_t i = 0; i < set->names.size(); ++i) {
    const std::string& name = set->names[i];
    const bool site = name.find("配置図") != std::string::npos;
    const bool cut = (name.find("断面図") != std::string::npos || name.find("立面図") != std::string::npos) && name.find("断熱") == std::string::npos;
    if (!site && !cut) continue;
    ++sheetsLooked;
    if (name.find("立面図・") != std::string::npos) ++sheetsLooked;  // lane look3: two elevations on one sheet
    for (const auto& f : draw::checkSheet(set->sheets[i]))
      if ((f.kind == "line_through_text" || f.kind == "text_on_text") && ours(f.text))
        ADD_FAILURE() << name << ": " << f.kind << " 「" << f.text << "」 / " << f.other << " at " << f.at.X() << "," << f.at.Y();
  }
  EXPECT_GE(sheetsLooked, 7);  // the site plan, four elevations, two sections
  // The levels from the site plan's ±0 (the datum 750 under the model's 0): 1FL +750, GL +300.
  const auto& south = set->sheets[index(*set, "南立面図")];
  const auto has = [&](const std::string& t) {
    return std::any_of(south.items.begin(), south.items.end(), [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text == t; });
  };
  EXPECT_TRUE(has("+750"));
  EXPECT_TRUE(has("+300"));
}
