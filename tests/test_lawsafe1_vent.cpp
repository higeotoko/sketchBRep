// Lane lawsafe1, chapter Vent: 換気（令第20条の2・第20条の3）・シックハウス（令第20条の7・第20条の8）・排煙無窓（令第116条の2）
// on the unsafe side: something missing, stale or measured another way that read as within. Each test fails on 9bc3a035.
// Every airflow, area and material here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SmokeWindowless.h"
#include "sbr/doc/VentilationCalc.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {

struct LawSafe1Vent : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  static PermitCheck row(const std::vector<PermitCheck>& rows, const std::string& prefix) {
    for (const auto& r : rows)
      if (r.item.rfind(prefix, 0) == 0) return r;
    return {};
  }

  // --- シックハウス: one room of 4,000 x 3,000 (壁芯 12 m2, 内法 11.17 m2), ceiling 2,400, only the walls 第三種 (32.4 m2).
  std::string small(double airflow, const std::string& kind) {
    ok("set_levels", {{"levels", json::array({{{"name", "1FL"}, {"elevation", 0}}})}});
    ok("create_wall", {{"points", {{0, 0}, {4000, 0}, {4000, 3000}, {0, 3000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}});
    const std::string id = ok("create_room", {{"at", {2000, 1500}}, {"name", "居間"}})["id"];
    if (!kind.empty()) ok("set_room_daylight", {{"id", id}, {"kind", kind}});
    ok("set_room_finish", {{"id", id}, {"floor", "板"}, {"wall", "クロス"}, {"ceiling", "ボード"}, {"ceiling_height", 2400}});
    materials("exempt", "third", "exempt");
    ok("set_room_ventilation", {{"id", id}, {"fan_m3h", airflow}});
    return id;
  }
  void materials(const char* floor, const char* wall, const char* ceiling) {
    ok("set_interior_materials", {{"items", {{{"name", "板"}, {"class", floor}}, {{"name", "クロス"}, {"class", wall}}, {{"name", "ボード"}, {"class", ceiling}}}}});
  }
  std::string areaWord() {
    const auto t = interiorAreaTable(m.document());
    EXPECT_EQ(t.rows.size(), 1u);
    return t.rows.empty() ? std::string() : t.rows.front().back();
  }

  // --- tests/test_smoke2.cpp's house: 居間 6,370 x 4,550 (28.98 m2; 1/50 = 0.58), ceiling 2,400, a window 1,650 x 1,100 at 900.
  std::string south, north, living;
  void house(const char* fitting = "sliding_double") {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    const json w = ok("create_wall", {{"points", {{0, 0}, {0, 4550}, {6370, 4550}, {6370, 0}, {0, 0}}}, {"type", "exterior_siding"},
                                      {"thickness", 120}, {"base", 0}, {"height", 2700}});
    north = w.at("ids")[1];
    south = w.at("ids")[3];
    living = ok("create_room", {{"at", {3000, 2000}}, {"base", 0}, {"name", "居間"}})["id"];
    ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}, {"ventilation", "window"}});
    ok("set_room_finish", {{"id", living}, {"ceiling_height", 2400}});
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3185, 0, 1450}}, {"width", 1650},
                          {"height", 1100}, {"sill", 900}, {"fitting", {{"type", fitting}}}});
  }
  SmokeRoom smoke(const std::string& id) {
    for (const auto& r : smokeWindowlessReview(m.document()).rooms)
      if (r.id == id) return r;
    ADD_FAILURE() << "no room in the review";
    return {};
  }
  json inputs(const std::string& id) {
    const json all = ok("room_opening_inputs");
    for (const auto& r : all["rooms"])
      if (r["id"] == id) return r;
    ADD_FAILURE() << all.dump().substr(0, 600);
    return json::object();
  }

  // --- tests/test_codereview2.cpp's rooms: 寝室 48 m2 -> ホール 24 m2 -> 書斎 36 m2 with the 換気扇, one unit of 110 m3/h.
  std::string bed, hall, study;
  void rooms(double hallHeight) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    ok("create_wall", {{"points", {{0, 0}, {18000, 0}, {18000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    for (const double x : {8000.0, 12000.0}) ok("create_wall", {{"points", {{x, 0}, {x, 6000}}}, {"thickness", 120}, {"height", 2800}});
    bed = ok("create_room", {{"at", {4000, 3000}}, {"name", "寝室"}})["id"];
    hall = ok("create_room", {{"at", {10000, 3000}}, {"name", "ホール"}})["id"];
    study = ok("create_room", {{"at", {15000, 3000}}, {"name", "書斎"}})["id"];
    for (const auto& id : {bed, study}) ok("set_room_finish", {{"id", id}, {"ceiling_height", 2400}});
    if (hallHeight > 0) ok("set_room_finish", {{"id", hall}, {"ceiling_height", hallHeight}});
    ASSERT_TRUE(m.setRoomDaylight(bed, "dwelling", "equipment"));
    ASSERT_TRUE(m.setRoomDaylight(study, "dwelling", "equipment"));
    ok("place_device", {{"kind", "supply_vent"}, {"position", {500, 3000, 2000}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "undercut"}, {"position", {8000, 3000, 0}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "undercut"}, {"position", {12000, 3000, 0}}, {"airflow", {1, 0}}});
    ok("place_device", {{"kind", "exhaust_fan"}, {"position", {17500, 3000, 2300}}, {"airflow", {1, 0}}});
    for (const auto& id : {bed, study}) ASSERT_TRUE(m.setRoomVentilation(id, "", 110.0, std::string("第3種換気")));
    const json loss = {{"kind", "straight"}, {"label", "直管"}, {"count", 6}, {"unit_pa", 2.5}, {"source", "仮の資料"}};
    json fan = {{"name", "書斎 排気"}, {"role", "exhaust"}, {"flow_m3h", 110}, {"pq", {{0, 200}, {110, 120}, {200, 0}}}, {"pq_source", "仮の資料"}};
    fan["losses"] = json::array();
    fan["losses"].push_back(loss);
    json args = {{"id", bed}};
    args["fans"] = json::array();
    args["fans"].push_back(fan);
    ok("set_ventilation_calc", args);
  }

  // --- 令第20条の3: 9,000 x 6,000 (54 m2) a storey, 台所 4,000 x 6,000 (24 m2) with a こんろ and a window 2,600 x 1,200.
  std::string kitchen, west;
  void fireHouse(const std::string& name, double heat, double ventilation) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -500}}, {{"name", "1FL"}, {"elevation", 0}}, {{"name", "2FL"}, {"elevation", 3000}}}}});
    const json walls = ok("create_wall", {{"points", {{0, 0}, {9000, 0}, {9000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 2900}})["ids"];
    west = walls[3];
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 2900}});
    ok("place_openings", {{"host", west}, {"face_normal", {-1, 0, 0}}, {"count", 1}, {"width", 2600}, {"height", 1200}, {"sill", 900}});
    kitchen = ok("create_room", {{"at", {2000, 3000}}, {"name", name}})["id"];
    ok("create_room", {{"at", {6000, 3000}}, {"name", "居間"}});
    ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
    ok("set_opening_daylight", {{"host", west}, {"ventilation_m2", ventilation}});
    const std::string stove = ok("place_device", {{"kind", "cooking_appliance"}, {"position", {1500, 3000, 850}}, {"note", "ガスこんろ 都市ガス"}})["id"];
    ok("change_device", {{"id", stove}, {"fuel", "city_gas"}, {"heat", heat}});
  }
  FireRoomRow fireRoom() {
    const auto rows = fireRoomVentilation(m.document());
    EXPECT_EQ(rows.size(), 1u);
    return rows.empty() ? FireRoomRow{} : rows[0];
  }
};

}  // namespace

// V-01 法第28条第2項・令第20条の2第一号ロ(1): V = 20 Af / N, N at most 10: Af = 28.98 - 20 x 0.3 = 22.98 -> 46.0 m3/h at least.
// The 24-hour fan of 40 m3/h (over 0.5 n A h = 34.8) is short of it, and the row read 参考値内.
TEST_F(LawSafe1Vent, AnEquipmentRoomIsNotSettledByTheWordEquipment) {
  house();
  ok("set_opening_daylight", {{"host", south}, {"factor", 3.0}, {"basis", "仮の値"}, {"ventilation_m2", 0.3}});
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
  ok("set_room_ventilation", {{"id", living}, {"fan_m3h", 40}});
  const json in = inputs(living);
  ASSERT_EQ(in["daylight_comparison"]["state"], "参考値内") << in.dump();
  ASSERT_EQ(in["mechanical_comparison"]["state"], "参考値内") << in.dump();
  const auto r = row(permitRoomChecks(m.document()), "居間");
  EXPECT_NE(r.state, "参考値内") << r.details;
  EXPECT_TRUE(r.attention);
}

// V-02 令第20条の8第1項第一号イ(1)(2): the hall on the way counts (129.6 m3/h with it, 100.8 without): with its ceiling height not
// given the sum is not known, and 110 m3/h is not 「足りる」.
TEST_F(LawSafe1Vent, TheCapacitySheetDoesNotLeaveOutAHallOfUnknownHeight) {
  rooms(0);
  const auto units = ventilationCapacityCalcs(m.document());
  ASSERT_EQ(units.size(), 1u);
  EXPECT_NE(units[0].state, "足りる") << units[0].text;
  EXPECT_FALSE(units[0].required) << *units[0].required;
  // given, it is short
  ok("set_room_finish", {{"id", hall}, {"ceiling_height", 2400}});
  const auto known = ventilationCapacityCalcs(m.document());
  ASSERT_EQ(known.size(), 1u);
  EXPECT_EQ(known[0].state, "不足") << known[0].text;
}

// V-03 令第20条の7第1項第二号: a room whose 区分 is not given takes the larger figures (第三種 0.50, 住宅等の居室), not the 0.25 of
// the 0.5 to 0.7 column of the others.
TEST_F(LawSafe1Vent, ARoomOfNoKindTakesTheLargerFigures) {
  const std::string id = small(17.0, "");
  for (const auto& r : roomSchedule(m.document()).rows)
    if (r.id == id) {
      ASSERT_EQ(r.daylightKind, "") << "no main use: the kind is not guessed";
    }
  EXPECT_NE(areaWord(), "規定内");
}

// V-04 令第20条の7 備考・令第2条第1項第三号: n = V / (A h) with the 床面積 (壁芯): 19.5 / 28.8 = 0.68, not 19.5 / 26.8 = 0.73.
TEST_F(LawSafe1Vent, TheAirChangesAreOverTheFloorAreaOfTheLaw) {
  small(19.5, "dwelling");
  EXPECT_NE(areaWord(), "規定内");
}

// V-05: a sloped ceiling is larger than its plan: 第三種 floor and ceiling at 0.50 come to more than the floor (1.04 A).
TEST_F(LawSafe1Vent, ASlopedCeilingIsNotItsPlanArea) {
  house();
  ok("create_roof", {{"outline", {{0, 0}, {6370, 0}, {6370, 4550}, {0, 4550}}}, {"kind", "gable"}, {"height", 2700}, {"pitch", 4}, {"eave", 600}});
  ok("set_room_finish", {{"id", living}, {"floor", "板"}, {"wall", "クロス"}, {"ceiling", "ボード"}, {"ceiling_height", 0}, {"ceiling_shape", "sloped"}});
  materials("third", "exempt", "third");
  bool sloped = false;
  for (const auto& r : roomSchedule(m.document()).rows) sloped |= r.ceilingSloped;
  ASSERT_TRUE(sloped);
  EXPECT_NE(areaWord(), "規定内");
}

// V-06 令第20条の7第1項第一号: a 第一種 material in a 居室 has a row in the permit checks, not only a cell on a sheet.
TEST_F(LawSafe1Vent, AForbiddenMaterialHasItsRow) {
  small(25.0, "dwelling");
  materials("exempt", "first", "exempt");
  const auto found = [&] { return row(permitChecks(m.document(), 9), "内装の材料（令第20条の7）"); };
  EXPECT_EQ(found().state, "規定外");
  EXPECT_TRUE(found().attention);
  EXPECT_TRUE(has(found().details, "第一種")) << found().details;
  // Nothing to say, no row: all of them 規制対象外; the classes not given.
  materials("exempt", "exempt", "exempt");
  EXPECT_EQ(found().item, "") << found().details;
  materials("exempt", "third", "exempt");  // 25.0 / 28.8 = 0.87: 0.20 x 32.4 = 6.5 m2
  EXPECT_EQ(found().item, "") << found().details;
}

// V-07 令第20条の3第1項第二号 (100 m2) and 告示1436号 第三号イ (200 m2): a storey that cannot be read is not 0 m2.
TEST_F(LawSafe1Vent, AStoreyThatCannotBeReadIsNotLeftOutOfTheTotal) {
  fireHouse("台所", 7.0, 2.5);
  const json upper = ok("create_wall", {{"points", {{0, 0}, {9000, 0}, {9000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"base", 3000}, {"height", 2800}})["ids"];
  EXPECT_NE(fireRoom().state, "対象外") << "54 + 54 = 108 m2";
  json edge;
  edge["near"] = {4500, -100, 5800};
  json chamfer = {{"id", upper[0]}, {"size", 20}};
  chamfer["edges"] = json::array();
  chamfer["edges"].push_back(edge);
  ok("chamfer_edges", chamfer);
  const AreaTable areas = areaTable(m.document());
  ASSERT_FALSE(legalFloorKnown(areas));
  ASSERT_LT(areas.legalTotal, 100e6);
  EXPECT_NE(fireRoom().state, "対象外") << fireRoom().details;
}

// V-08 令和7年国交告第992号: the band is from the room's own floor: on a floor 300 up it is 1,900 to 2,700 over the FL, and the two
// windows (900 to 2,000) have 100 mm in it: 0.165 m2 < 0.58 m2.
TEST_F(LawSafe1Vent, TheSmokeBandIsFromTheRoomsOwnFloor) {
  house();
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {3185, 4550, 1450}}, {"width", 1650},
                        {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
  ASSERT_EQ(smoke(living).state, "無窓でない") << smoke(living).reason;
  EXPECT_FALSE(has(smoke(living).reason, "要確認")) << smoke(living).reason;
  ok("set_room_finish", {{"id", living}, {"floor_offset", 300}});
  EXPECT_EQ(smoke(living).state, "無窓") << smoke(living).reason;
  EXPECT_TRUE(has(smoke(living).reason, "要確認")) << smoke(living).reason;
}

// V-09: the band of a room joined by 襖 is from its own ceiling; not given, its windows are not counted by the other's.
TEST_F(LawSafe1Vent, AJoinedRoomsWindowsAreReadByItsOwnCeiling) {
  ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
  ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}});
  ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 120}, {"height", 3000}});
  const std::string a = ok("create_room", {{"at", {2000, 3000}}, {"name", "和室"}})["id"];
  const std::string b = ok("create_room", {{"at", {6000, 3000}}, {"name", "居間"}})["id"];
  for (const auto& id : {a, b}) ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}, {"ventilation", "window"}});
  ok("set_room_finish", {{"id", a}, {"ceiling_height", 2400}});  // 居間's is not given
  ok("set_room_ventilation", {{"id", a}, {"joined_with", b}});
  ok("place_openings", {{"at", {6000, 0, 1600}}, {"face_normal", {0, -1, 0}}, {"width", 3000}, {"height", 1400}, {"sill", 900},
                        {"fitting", {{"type", "sliding_double"}}}});
  const SmokeRoom r = smoke(a);
  ASSERT_EQ(r.joined.size(), 1u);
  EXPECT_EQ(r.state, "未判定") << r.reason;
}

// V-10: the area open for ventilation given for a window is that window's: made smaller (0.18 m2) it does not keep its 1.5 m2.
TEST_F(LawSafe1Vent, AResizedWindowDoesNotKeepItsVentilationArea) {
  house();
  ok("set_opening_daylight", {{"host", south}, {"ventilation_m2", 1.5}});
  ASSERT_EQ(inputs(living)["ventilation_comparison"]["state"], "参考値内");  // 28.98 / 20 = 1.45
  ok("set_opening_size", {{"host", south}, {"width", 600}, {"height", 300}});
  EXPECT_NE(inputs(living)["ventilation_comparison"]["state"], "参考値内");
}

// V-10 (2): nor does the part that opens stay when a 開き窓 (all of it, 0.66 m2) becomes a 引違い (0.33 m2 < 0.58 m2).
TEST_F(LawSafe1Vent, AChangedFittingDoesNotKeepItsOpenablePart) {
  house("swing_double");
  ok("set_opening_smoke", {{"host", south}, {"ratio", 1.0}, {"basis", "両開き窓の仮の資料"}});
  ASSERT_EQ(smoke(living).state, "無窓でない") << smoke(living).reason;
  ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
  EXPECT_NE(smoke(living).state, "無窓でない") << smoke(living).reason;
}

// V-11 令第20条の3第1項第二号・第三号: a room with a こんろ is not 「調理室以外」 by its name alone (「LDK 1」): 0.3 m2 is no 1/10 of 24 m2.
TEST_F(LawSafe1Vent, ARoomWithAStoveIsAKitchenUntilAPersonSaysOtherwise) {
  fireHouse("LDK 1", 5.5, 0.3);
  EXPECT_NE(fireRoom().state, "対象外") << fireRoom().details;
  ok("set_room_ventilation", {{"id", kitchen}, {"fire_room", "other"}});
  EXPECT_EQ(fireRoom().state, "対象外") << fireRoom().details;
}

// V-12 令第21条第2項: a sloped ceiling with no roof over it has no average: the height typed (where it is cut off) is not it.
TEST_F(LawSafe1Vent, ASlopedCeilingThatCannotBeWorkedOutHasNoHeight) {
  house();  // no roof
  ok("set_room_finish", {{"id", living}, {"ceiling_height", 2400}, {"ceiling_shape", "sloped"}});
  const auto r = row(permitRoomLawChecks(m.document()), "居室の天井の高さ");
  EXPECT_EQ(r.state, "未入力") << r.details;
  EXPECT_TRUE(r.attention);
  EXPECT_TRUE(has(r.details, "屋根が無い")) << r.details;
}
