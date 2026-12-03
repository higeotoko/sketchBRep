// docs/lanes/intake.md (lane intake): A5-3 the intake forms (横浜市: 受付チェックシート 様式1-2・様式2, 手数料算定表 様式3)
// filled in from the case and compared with the application form and the drawings, each row saying where to put it
// right; A6-4 the vicinity map (names that do not touch, roads' names along the road, the map as a BMP beside DXF and
// JWW, the site moved onto the right place); A3-5 the daylight kind guessed from the room's kind.
#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <algorithm>
#include <memory>
#include <string>

#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/IntakeSheets.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VicinityMap.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct IntakeLane : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // Two storeys of 8000 x 6000 (96 ㎡ in all).
  void house() {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    const json rect = {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}};
    ok("create_wall", {{"points", rect}, {"thickness", 120}, {"height", 3000}});
    ok("create_wall", {{"points", rect}, {"thickness", 120}, {"height", 3000}, {"base", 3000}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 150}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 3000}, {"thickness", 150}});
  }
  static json entry(const json& sheets, const std::string& form, const std::string& check) {
    for (const auto& e : sheets["entries"])
      if (e["form"] == form && e["field"].get<std::string>().find(check) != std::string::npos) return e;
    ADD_FAILURE() << form << " " << check << " " << sheets.dump();
    return json();
  }
};
}  // namespace

// A5-3: 横浜市's forms filled in step by step; each row that is not there yet says where to put it right.
TEST_F(IntakeLane, YokohamaFormsAreFilledAndComparedWithWhereToFix) {
  house();
  // No region: one row, put right in the outline's 地域のデータ.
  json s = ok("intake_sheets");
  EXPECT_FALSE(s["forms"].get<bool>());
  ASSERT_EQ(s["entries"].size(), 1u);
  EXPECT_EQ(s["entries"][0]["state"], "要確認");
  EXPECT_EQ(s["entries"][0]["fix"]["command"], "set_site_region");

  ASSERT_TRUE(modeler.setProjectOutline({{"address", "横浜市架空区1-2-3"}}));
  s = ok("intake_sheets");
  EXPECT_TRUE(s["forms"].get<bool>());
  EXPECT_NE(s["source"].get<std::string>().find("2026-10-29"), std::string::npos);
  // The work kind first.
  json e = entry(s, "様式3", "工事種別");
  EXPECT_EQ(e["state"], "未記入");
  EXPECT_EQ(e["fix"]["screen"], "outline");
  EXPECT_EQ(e["fix"]["key"], "work_kind");
  EXPECT_EQ(e["fix"]["command"], "set_project_outline");
  EXPECT_FALSE(e["line"].get<std::string>().empty());
  ok("set_project_outline", {{"items", {{"work_kind", "new"}}}});
  s = ok("intake_sheets");
  e = entry(s, "様式3", "工事種別");
  EXPECT_EQ(e["state"], "一致");
  EXPECT_NE(e["value"].get<std::string>().find("□新築、増築、改築"), std::string::npos);
  // The application area waits for the choice that the whole floor area is the application part.
  e = entry(s, "様式3", "申請部分の床面積");
  EXPECT_EQ(e["state"], "要確認");
  EXPECT_EQ(e["fix"]["screen"], "fee_scope");

  s = ok("intake_sheets", {{"whole_floor_for_fee", true}});
  e = entry(s, "様式3", "申請部分の床面積");
  EXPECT_EQ(e["value"], "96.00 ㎡");
  EXPECT_NE(e["against"].get<std::string>().find("申請書 第三面"), std::string::npos);
  // Each storey's 床面積求積図 writes its storey's 48.000 ㎡.
  EXPECT_EQ(e["state"], "一致") << e.dump();
  EXPECT_NE(e["against"].get<std::string>().find("2FL 48.000㎡"), std::string::npos) << e.dump();
  EXPECT_EQ(entry(s, "様式3", "手数料算定基準床面積区分")["value"], "□30㎡を超え100㎡以下 にレ");
  // ① is the fee permit_intake_review gives (the region's table).
  const json review = ok("permit_intake_review", {{"whole_floor_for_fee", true}});
  EXPECT_EQ(review["fee"]["fee_yen"], 28000);
  EXPECT_EQ(entry(s, "様式3", "①")["value"], "28,000 円");
  EXPECT_EQ(entry(s, "様式3", "①")["state"], "一致");
  // ② waits for 第四面 11 イ.
  e = entry(s, "様式3", "②");
  EXPECT_EQ(e["state"], "未記入");
  EXPECT_EQ(e["fix"]["key"], "review_exception");
  EXPECT_EQ(entry(s, "様式3", "①＋②")["state"], "未記入");
  ok("set_project_outline", {{"items", {{"review_exception", "no"}}}});
  s = ok("intake_sheets", {{"whole_floor_for_fee", true}});
  EXPECT_EQ(entry(s, "様式3", "②")["value"], "0 円");
  EXPECT_EQ(entry(s, "様式3", "①＋②")["value"], "28,000 円");
  EXPECT_EQ(entry(s, "様式3", "①＋②")["state"], "一致");
  EXPECT_EQ(entry(s, "様式1-2", "ルート２")["value"], "無");
  EXPECT_EQ(entry(s, "様式1-2", "延べ面積」と様式３")["state"], "一致");
  // With the review's exception: the form's own table (～1,000㎡: 156,000), for the person to confirm the count.
  ok("set_project_outline", {{"items", {{"review_exception", "yes"}}}});
  s = ok("intake_sheets", {{"whole_floor_for_fee", true}});
  EXPECT_NE(entry(s, "様式3", "②")["value"].get<std::string>().find("156,000 円"), std::string::npos);
  EXPECT_EQ(entry(s, "様式3", "①＋②")["value"], "184,000 円");
  EXPECT_EQ(entry(s, "様式3", "①＋②")["state"], "要確認");

  // The designer: missing, then on every sheet's title block.
  e = entry(s, "様式2", "正本");
  EXPECT_EQ(e["state"], "未記入");
  EXPECT_EQ(e["fix"]["key"], "form_designer_name");
  ok("set_project_outline", {{"items", {{"form_designer_name", "試験 設計子"}, {"form_designer_grade", "first"}}}});
  s = ok("intake_sheets", {{"whole_floor_for_fee", true}});
  EXPECT_EQ(entry(s, "様式2", "正本")["state"], "一致");
  EXPECT_EQ(entry(s, "様式1-2", "設計者又は代理人氏名")["value"], "試験 設計子");
  EXPECT_EQ(entry(s, "様式1-2", "設計者又は代理人氏名")["state"], "一致");
  // The kinds of documents: the rows of permit_intake_review, put right there.
  e = entry(s, "様式1-2", "図書の種類");
  EXPECT_EQ(e["fix"]["screen"], "intake_rows");
  EXPECT_NE(e["value"].get<std::string>().find("図面あり"), std::string::npos);
  // Counts as the rows say.
  int mismatches = 0;
  for (const auto& x : s["entries"]) mismatches += x["state"] == "食い違い";
  EXPECT_EQ(s["mismatches"], mismatches);
}

// A5-3: a drawing that does not carry the designer's name is a mismatch, and the row names it.
TEST_F(IntakeLane, ASheetWithoutTheDesignerIsAMismatch) {
  house();
  ASSERT_TRUE(modeler.setProjectOutline({{"address", "横浜市架空区1-2-3"}, {"form_designer_name", "試験 設計子"}}));
  sbr::doc::DrawingSet set;
  set.sheets.resize(2);
  set.numbers = {"A-01", "A-02"};
  set.names = {"図面リスト", "1FL 平面図"};
  sbr::draw::Item named;
  named.kind = sbr::draw::Item::Kind::Text;
  named.text = "試験 設計子";
  set.sheets[0].items.push_back(named);
  const auto sheets = sbr::doc::intakeSheets(modeler.document(), &set, {}, false);
  bool found = false;
  for (const auto& e : sheets.entries)
    if (e.form == "様式2" && e.field.find("正本") != std::string::npos) {
      found = true;
      EXPECT_EQ(e.state, "食い違い");
      EXPECT_NE(e.note.find("A-02"), std::string::npos);
      EXPECT_EQ(e.note.find("A-01"), std::string::npos);
    }
  EXPECT_TRUE(found);
  EXPECT_GE(sheets.mismatches, 1);
}

// A5-3: a region without the forms in its data (世田谷区) says so and still fills the fee from its table.
TEST_F(IntakeLane, ARegionWithoutTheFormsSaysSo) {
  house();
  ASSERT_TRUE(modeler.setProjectOutline({{"address", "東京都世田谷区架空町1-2"}, {"work_kind", "new"}}));
  const json s = ok("intake_sheets", {{"whole_floor_for_fee", true}});
  EXPECT_FALSE(s["forms"].get<bool>());
  EXPECT_EQ(s["region"], "世田谷区");
  ASSERT_GE(s["entries"].size(), 2u);
  EXPECT_EQ(s["entries"][0]["state"], "要確認");
  EXPECT_NE(s["entries"][0]["note"].get<std::string>().find("未確認"), std::string::npos);
  const json fee = entry(s, "（様式未確認）", "確認申請の手数料");
  const json review = ok("permit_intake_review", {{"whole_floor_for_fee", true}});
  ASSERT_TRUE(review["fee"].contains("fee_yen"));
  std::string expected = std::to_string(review["fee"]["fee_yen"].get<int>());
  if (expected.size() > 3) expected.insert(expected.size() - 3, ",");
  EXPECT_EQ(fee["value"], expected + " 円");
}

// A6-4: names on the vicinity map do not sit on each other or on the rings; a road's name runs along the road.
TEST_F(IntakeLane, VicinityNamesDoNotTouchAndRoadsRunAlong) {
  json marks = json::array();
  for (int i = 0; i < 5; ++i)
    marks.push_back({{"name", "架空の目標物" + std::to_string(i)}, {"lat", 35.0 + 0.00005 * i}, {"lon", 135.0005 + 0.00004 * i}});
  marks.push_back({{"name", "架空通り"}, {"lat", 34.999}, {"lon", 134.998}, {"lat2", 34.999}, {"lon2", 135.002}});
  marks.push_back({{"name", "架空坂"}, {"lat", 34.998}, {"lon", 135.001}, {"lat2", 35.002}, {"lon2", 135.001}});
  ok("set_vicinity_map", {{"lat", 35.0}, {"lon", 135.0}, {"zoom", 17}, {"marks", marks}});
  // Read back: the roads keep their second point.
  const json info = ok("site_info");
  ASSERT_EQ(info["vicinity_map"]["marks"].size(), 7u);
  EXPECT_NEAR(info["vicinity_map"]["marks"][5]["lon2"].get<double>(), 135.002, 1e-9);
  EXPECT_FALSE(info["vicinity_map"]["marks"][0].contains("lat2"));
  // A road's second point must be another place.
  EXPECT_FALSE(call("set_vicinity_map", {{"lat", 35.0}, {"lon", 135.0},
                                         {"marks", {{{"name", "x"}, {"lat", 35.0}, {"lon", 135.0}, {"lat2", 35.0}, {"lon2", 135.0}}}}})
                   .value("ok", true));

  const auto set = sbr::doc::drawingSet(modeler.document(), {});
  ASSERT_TRUE(set) << set.error();
  const auto at = std::find(set->names.begin(), set->names.end(), "付近見取図");
  ASSERT_NE(at, set->names.end());
  const auto& sheet = set->sheets[static_cast<std::size_t>(at - set->names.begin())];
  int names = 0;
  double eastWest = 99, northSouth = 99;
  for (const auto& item : sheet.items) {
    if (item.kind != sbr::draw::Item::Kind::Text) continue;
    if (item.text.find("架空の目標物") == 0) ++names;
    if (item.text == "架空通り") eastWest = item.angle;
    if (item.text == "架空坂") northSouth = item.angle;
  }
  EXPECT_EQ(names, 5);
  EXPECT_NEAR(eastWest, 0.0, 0.02);                  // along an east-west road
  EXPECT_NEAR(std::abs(northSouth), 1.5707963, 0.02);  // along a north-south road
  for (const auto& f : sbr::draw::checkSheet(sheet))
    EXPECT_NE(f.kind, "text_on_text") << f.text << " / " << f.other;
}

// A6-4: the site moved onto the right place on the map moves the position (the AI's move_site_m and vicinityMoved).
TEST_F(IntakeLane, TheSiteMovedOntoTheMap) {
  sbr::doc::VicinityMap map;
  map.lat = 35.0;
  map.lon = 135.0;
  map.zoom = 16;
  const auto moved = sbr::doc::vicinityMoved(map, 100.0, -50.0);
  // Where the old position is from the new one: 100 m west, 50 m north.
  const auto [e, n] = sbr::doc::vicinityOffset(moved, map.lat, map.lon);
  EXPECT_NEAR(e, -100000.0, 50.0);
  EXPECT_NEAR(n, 50000.0, 50.0);
  EXPECT_FALSE(call("set_vicinity_map", {{"move_site_m", {10, 0}}}).value("ok", true));  // nothing to move yet
  ok("set_vicinity_map", {{"lat", 35.0}, {"lon", 135.0}, {"zoom", 16}, {"layer", "pale"},
                          {"marks", {{{"name", "架空駅"}, {"lat", 35.001}, {"lon", 135.0}}}}});
  ok("set_vicinity_map", {{"move_site_m", {100.0, -50.0}}});
  const json info = ok("site_info")["vicinity_map"];
  EXPECT_NEAR(info["lat"].get<double>(), moved.lat, 1e-9);
  EXPECT_NEAR(info["lon"].get<double>(), moved.lon, 1e-9);
  EXPECT_EQ(info["layer"], "pale");  // the rest stays
  EXPECT_EQ(info["marks"].size(), 1u);
  ok("undo");
  EXPECT_NEAR(ok("site_info")["vicinity_map"]["lat"].get<double>(), 35.0, 1e-12);
}

// A6-4: DXF and JWW carry the map as a BMP beside them, with a note on the drawing saying where it goes.
TEST(IntakeLanePicture, DxfAndJwwWriteTheMapBesideThem) {
  sbr::draw::Sheet sheet;
  sheet.scale = 1000;
  sheet.paperWidth = 420;
  sheet.paperHeight = 297;
  sbr::draw::Item image;
  image.kind = sbr::draw::Item::Kind::Image;
  image.points = {gp_Pnt2d(10000, 20000), gp_Pnt2d(210000, 160000)};
  image.imageWidth = 3;
  image.imageHeight = 2;
  auto px = std::make_shared<std::vector<unsigned char>>(3 * 2 * 4, 255);
  (*px)[0] = 200;  // the top left pixel: red 200
  (*px)[1] = 10;
  (*px)[2] = 20;
  image.rgba = px;
  sheet.items.push_back(image);
  const auto dir = std::filesystem::temp_directory_path() / "sbr_intake_lane_picture";
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  for (const char* ext : {"dxf", "jww"}) {
    const std::string path = (dir / std::filesystem::u8path(std::string("付近見取図の紙.") + ext)).u8string();
    ASSERT_TRUE(std::string(ext) == "dxf" ? sbr::draw::writeDxf(sheet, path) : sbr::draw::writeJww(sheet, path)) << ext;
    const auto bmp = dir / std::filesystem::u8path("付近見取図の紙_付近見取図.bmp");
    ASSERT_TRUE(std::filesystem::exists(bmp)) << ext;
    std::string bytes;
    {
      std::ifstream f(bmp, std::ios::binary);
      bytes.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    ASSERT_EQ(bytes.size(), 54u + 12u * 2u);  // rows of 9 bytes padded to 12
    EXPECT_EQ(bytes.substr(0, 2), "BM");
    // The bottom row is written first: the top left pixel is the second row's first, as BGR.
    EXPECT_EQ(static_cast<unsigned char>(bytes[54 + 12]), 20);
    EXPECT_EQ(static_cast<unsigned char>(bytes[54 + 12 + 2]), 200);
    std::filesystem::remove(bmp);
  }
  // The DXF names the file (Shift_JIS: look for the part in ASCII).
  std::string text;
  {
    std::ifstream dxf(dir / std::filesystem::u8path("付近見取図の紙.dxf"), std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(dxf), std::istreambuf_iterator<char>());
  }
  EXPECT_NE(text.find(".bmp"), std::string::npos);
  std::filesystem::remove_all(dir);
}

// A3-5: the daylight kind guessed from the room's kind and the main use; the person's choice wins; "" goes back.
TEST_F(IntakeLane, DaylightKindIsGuessedFromTheRoomKind) {
  EXPECT_EQ(sbr::doc::guessDaylightKind("bedroom", "一戸建ての住宅"), "dwelling");
  EXPECT_EQ(sbr::doc::guessDaylightKind("kitchen", "長屋"), "dwelling");
  EXPECT_EQ(sbr::doc::guessDaylightKind("toilet", "一戸建ての住宅"), "none");
  EXPECT_EQ(sbr::doc::guessDaylightKind("storage", ""), "none");
  EXPECT_EQ(sbr::doc::guessDaylightKind("bedroom", ""), "");          // no main use: not guessed
  EXPECT_EQ(sbr::doc::guessDaylightKind("bedroom", "事務所"), "");    // 令第19条's other rows: not guessed
  EXPECT_EQ(sbr::doc::guessDaylightKind("living", "寄宿舎"), "");     // 類する: asked, not guessed
  EXPECT_EQ(sbr::doc::guessDaylightKind("", "一戸建ての住宅"), "");
  EXPECT_EQ(sbr::doc::daylightKindGuessText("none"), "室の種類から：居室でない");

  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}});
  ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
  const std::string bed = ok("create_room", {{"at", {2000, 3000}}, {"name", "主寝室"}})["id"];
  const std::string wc = ok("create_room", {{"at", {6000, 3000}}, {"name", "トイレ"}})["id"];
  const auto room = [&](const std::string& id) {
    const json schedule = ok("room_schedule");
    for (const json& r : schedule["rooms"])
      if (r["id"] == id) return r;
    ADD_FAILURE() << id;
    return json();
  };
  EXPECT_EQ(room(bed)["daylight_kind"], "");  // no main use yet
  EXPECT_EQ(room(wc)["daylight_kind"], "none");
  ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  EXPECT_EQ(room(bed)["daylight_kind"], "dwelling");
  EXPECT_FALSE(room(bed)["daylight_kind_given"].get<bool>());
  // room_opening_inputs says the same.
  bool seen = false;
  const json inputs = ok("room_opening_inputs");
  for (const json& r : inputs["rooms"])
    if (r["id"] == bed) {
      seen = true;
      EXPECT_EQ(r["daylight_kind"], "dwelling");
      EXPECT_FALSE(r["daylight_kind_given"].get<bool>());
    }
  EXPECT_TRUE(seen);
  // Given: it wins; given empty: back to the guess.
  ok("set_room_daylight", {{"id", bed}, {"kind", "other"}});
  EXPECT_EQ(room(bed)["daylight_kind"], "other");
  EXPECT_TRUE(room(bed)["daylight_kind_given"].get<bool>());
  ok("set_room_daylight", {{"id", bed}, {"kind", ""}});
  EXPECT_EQ(room(bed)["daylight_kind"], "dwelling");
}
