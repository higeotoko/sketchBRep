// docs/lanes/vent2.md: A2-1 の残り（令第20条の3 第1項第二号・第三号を室の窓の換気の面積から判定、排気口・給気口の
// 高さを置いた機器から照らす）と A2-3 の残り（平成15年告示第273号 第1・第2、令第129条の2の5第2項第二〜五号の行）.
#include <gtest/gtest.h>

#include <cstdio>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VentilationBasis.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {

// An 8000 x 6000 storey (walls on their centre lines) cut in two at x = 4000: 台所 (west, 24 m²) and 居間 (east, 24 m²).
// The west wall has one window facing the kitchen only.
struct Vent2 : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string kitchen, living, west;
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
    west = walls[3];
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}});
    ok("place_openings", {{"host", west}, {"face_normal", {-1, 0, 0}}, {"count", 1}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    kitchen = ok("create_room", {{"at", {2000, 3000}}, {"name", "台所"}})["id"];
    living = ok("create_room", {{"at", {6000, 3000}}, {"name", "居間"}})["id"];
  }
  sbr::doc::FireRoomRow fireRoom() {
    const auto rows = sbr::doc::fireRoomVentilation(modeler.document());
    EXPECT_EQ(rows.size(), 1u);
    return rows.empty() ? sbr::doc::FireRoomRow{} : rows[0];
  }
  json stage3(const std::string& item) {
    const json checks = ok("permit_checks", {{"stage", 3}});
    for (const json& r : checks["rows"])
      if (r["item"] == item) return r;
    return json();
  }
  json roomInputs(const std::string& name) {
    const json inputs = ok("room_opening_inputs");
    for (const json& r : inputs["rooms"])
      if (r["name"] == name) return r;
    ADD_FAILURE() << name;
    return json();
  }
  std::string stove() {
    const std::string id = ok("place_device", {{"kind", "cooking_appliance"}, {"position", {1500, 3000, 850}},
                                               {"note", "ガスこんろ 都市ガス 7.0kW"}})["id"];
    ok("change_device", {{"id", id}, {"fuel", "city_gas"}, {"heat", 7.0}});
    return id;
  }
};

}  // namespace

// 令第20条の3 第1項第二号: a kitchen of a detached house of 100 m² or less, 12 kW or less, with ventilation openings
// of 1/10 of its floor (at least 0.8 m²): no ventilation equipment needed. Each condition missing says which.
TEST_F(Vent2, SmallHouseKitchenNeedsNoEquipmentWhenItsWindowsAreLargeEnough) {
  stove();
  ok("set_opening_daylight", {{"host", west}, {"ventilation_m2", 2.5}});
  // No main use given: not taken out.
  auto row = fireRoom();
  EXPECT_NE(row.state, "対象外");
  EXPECT_NE(row.details.find("主要用途が空"), std::string::npos) << row.details;
  EXPECT_NE(row.details.find("室名から調理室とみなしました"), std::string::npos) << row.details;
  ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  row = fireRoom();
  EXPECT_EQ(row.state, "対象外") << row.details;
  EXPECT_FALSE(row.attention);
  EXPECT_NE(row.details.find("第1項第二号"), std::string::npos) << row.details;
  EXPECT_NE(row.details.find("2.40㎡"), std::string::npos) << row.details;  // 24 m² / 10
  EXPECT_EQ(stage3("火を使用する設備器具")["state"], "入力済み");
  // Windows too small: 1.0 < 2.4.
  ok("set_opening_daylight", {{"host", west}, {"ventilation_m2", 1.0}});
  row = fireRoom();
  EXPECT_NE(row.state, "対象外");
  EXPECT_NE(row.details.find("に足りません"), std::string::npos) << row.details;
  // A shared house (共同住宅): its dwelling's floor area is not looked at, so not taken out.
  ok("set_opening_daylight", {{"host", west}, {"ventilation_m2", 2.5}});
  ok("set_project_outline", {{"items", {{"main_use", "共同住宅"}}}});
  EXPECT_NE(fireRoom().state, "対象外");
  ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  EXPECT_EQ(fireRoom().state, "対象外");
  // More than 12 kW: not taken out, and it needs a chimney or a hood (イ(5)).
  const std::string second = ok("place_device", {{"kind", "cooking_appliance"}, {"position", {2500, 3000, 850}},
                                                 {"note", "ガスこんろ 都市ガス 6.0kW"}})["id"];
  ok("change_device", {{"id", second}, {"fuel", "city_gas"}, {"heat", 6.0}});
  row = fireRoom();
  EXPECT_NE(row.state, "対象外");
  EXPECT_NE(row.details.find("12kW を超えます"), std::string::npos) << row.details;
  EXPECT_NE(row.details.find("煙突"), std::string::npos) << row.details;
}

// 第三号: a room other than a kitchen with 6 kW or less and an opening for ventilation. The room's own choice beats
// its name.
TEST_F(Vent2, RoomOtherThanKitchenWithSmallHeatAndAnOpening) {
  stove();
  ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  ok("set_opening_daylight", {{"host", west}, {"ventilation_m2", 0.3}});
  ok("set_room_ventilation", {{"id", kitchen}, {"fire_room", "other"}});
  EXPECT_FALSE(roomInputs("台所")["kitchen"].get<bool>());
  auto row = fireRoom();
  EXPECT_NE(row.state, "対象外");
  EXPECT_NE(row.details.find("6kW を超えます"), std::string::npos) << row.details;
  for (const auto& d : sbr::doc::Modeler::devicesIn(modeler.document()))
    if (d.kind == "cooking_appliance") ok("change_device", {{"id", d.id}, {"heat", 5.0}});
  row = fireRoom();
  EXPECT_EQ(row.state, "対象外") << row.details;
  EXPECT_NE(row.details.find("第1項第三号"), std::string::npos) << row.details;
  // No opening for ventilation: not taken out.
  ok("set_opening_daylight", {{"host", west}, {"ventilation_m2", -1}});
  EXPECT_NE(fireRoom().state, "対象外");
  // Back to the name: 台所 is a kitchen.
  ok("set_room_ventilation", {{"id", kitchen}, {"fire_room", ""}});
  EXPECT_TRUE(roomInputs("台所")["kitchen"].get<bool>());
  EXPECT_FALSE(call("set_room_ventilation", {{"id", kitchen}, {"fire_room", "bath"}}).value("ok", true));
}

// 第2項第一号イ(2): an exhaust fan (no hood) within 80 cm below the ceiling; イ(1)(3): with fans, the supply vent's
// place and area are 適当な; the room's ceiling height is needed.
TEST_F(Vent2, ExhaustFanHeightAgainstTheCeiling) {
  stove();
  const std::string fan = ok("place_device", {{"kind", "exhaust_fan"}, {"position", {500, 3000, 2100}}, {"airflow", {-1, 0}}})["id"];
  ok("change_device", {{"id", fan}, {"flow_m3h", 300}, {"flow_source", "架空の機種資料"}});
  // No ceiling height: 要確認.
  auto row = fireRoom();
  EXPECT_NEAR(row.requiredM3h, 40 * 0.93 * 7.0, 1e-9);
  EXPECT_EQ(row.state, "要確認") << row.details;
  EXPECT_NE(row.details.find("天井高が無いので"), std::string::npos) << row.details;
  ok("set_room_finish", {{"id", kitchen}, {"ceiling_height", 2400}});
  row = fireRoom();
  EXPECT_EQ(row.state, "足りる") << row.details;
  EXPECT_NE(row.details.find("天井から 300 mm 下（80cm 以内"), std::string::npos) << row.details;
  EXPECT_NE(row.details.find("給気口が室にありません"), std::string::npos) << row.details;
  // Moved down to 1200: 1200 mm below the ceiling.
  ok("change_device", {{"id", fan}, {"position", {500, 3000, 1200}}});
  row = fireRoom();
  EXPECT_EQ(row.state, "要確認") << row.details;
  EXPECT_NE(row.details.find("80cm 以内にありません"), std::string::npos) << row.details;
  // A supply vent: its height is shown, 適当な位置 with fans.
  ok("place_device", {{"kind", "supply_vent"}, {"position", {500, 1000, 2000}}, {"airflow", {1, 0}}});
  row = fireRoom();
  EXPECT_NE(row.details.find("給気口：床から 2000 mm（天井高の 1/2 = 1200 mm）"), std::string::npos) << row.details;
  EXPECT_NE(row.details.find("適当な位置"), std::string::npos) << row.details;
}

// 告示273号 第1: a 居室 2.7 m or more high with Vr = nAh (n 0.6 under 3.3 m) instead of 0.5; it counts as 0.7 回以上
// in the interior table. Lower than 2.7 m: 要確認.
TEST_F(Vent2, Notice273FirstGivesItsOwnN) {
  EXPECT_EQ(*sbr::doc::notice273N("n1", 2700), 0.6);
  EXPECT_EQ(*sbr::doc::notice273N("n1", 3300), 0.5);
  EXPECT_EQ(*sbr::doc::notice273N("n1", 16100), 0.1);
  EXPECT_FALSE(sbr::doc::notice273N("n1", 2690));
  EXPECT_EQ(*sbr::doc::notice273N("n2_1", 2900), 0.4);
  EXPECT_EQ(*sbr::doc::notice273N("n2_1", 5800), 0.2);
  EXPECT_FALSE(sbr::doc::notice273N("n2_1", 2800));
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
  ok("set_room_finish", {{"id", living}, {"wall", "クロス"}, {"ceiling_height", 2700}});
  const double vr = 0.6 * 24.0 * 2.7;  // 38.88
  ok("set_room_ventilation", {{"id", living}, {"fan_m3h", vr}, {"hcho_route", "n1"}});
  json m = roomInputs("居間")["mechanical_comparison"];
  EXPECT_EQ(m["state"], "参考値内") << m;
  EXPECT_NE(m["text"].get<std::string>().find("告示273号 第1"), std::string::npos) << m;
  EXPECT_NE(m["text"].get<std::string>().find("38.9"), std::string::npos) << m;
  ok("set_room_ventilation", {{"id", living}, {"fan_m3h", vr - 1}});
  EXPECT_EQ(roomInputs("居間")["mechanical_comparison"]["state"], "参考値を外れる");
  ok("set_room_ventilation", {{"id", living}, {"fan_m3h", vr}});
  // The interior table: 0.20 (0.7 回以上相当) though the fan's own rate is under 0.7.
  ok("set_interior_materials", {{"items", {{{"name", "クロス"}, {"class", "third"}}}}});
  json t = ok("interior_area_table", json::object());
  ASSERT_EQ(t["rows"].size(), 1u);
  EXPECT_NE(t["rows"][0][4].get<std::string>().find("0.7 以上相当"), std::string::npos) << t["rows"][0];
  EXPECT_NE(t["rows"][0][7].get<std::string>().find("0.20×"), std::string::npos) << t["rows"][0];
  // The stage 3 row says it.
  json r = stage3("告示273号の扱い");
  EXPECT_EQ(r["state"], "入力済み") << r;
  // 2.4 m: 第1 does not hold.
  ok("set_room_finish", {{"id", living}, {"ceiling_height", 2400}});
  m = roomInputs("居間")["mechanical_comparison"];
  EXPECT_EQ(m["state"], "要確認") << m;
  EXPECT_NE(m["text"].get<std::string>().find("2.7m 未満"), std::string::npos) << m;
  EXPECT_EQ(stage3("告示273号の扱い")["state"], "要確認");
  t = ok("interior_area_table", json::object());
  EXPECT_EQ(t["rows"][0][4].get<std::string>().find("相当"), std::string::npos) << t["rows"][0];
}

// 告示273号 第2二 (第3 二): openings always open to the outside of 15/10000 of the floor: no mechanical ventilation.
// The 居室 then leaves the rows of the kind, the air pressure and the capacity.
TEST_F(Vent2, Notice273OpenAreaTakesTheRoomOutOfMechanicalVentilation) {
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
  ok("set_room_ventilation", {{"id", living}, {"hcho_route", "n2_2"}});
  json m = roomInputs("居間")["mechanical_comparison"];
  EXPECT_EQ(m["state"], "未入力") << m;
  EXPECT_NE(m["text"].get<std::string>().find("360.0㎠"), std::string::npos) << m;  // 24 m² × 15/10000
  ok("set_room_ventilation", {{"id", living}, {"open_area_m2", 0.03}});
  EXPECT_EQ(roomInputs("居間")["mechanical_comparison"]["state"], "参考値を外れる");
  EXPECT_FALSE(stage3("機械換気の方式").is_null());  // still asked: it needs a fan
  ok("set_room_ventilation", {{"id", living}, {"open_area_m2", 0.04}});
  m = roomInputs("居間")["mechanical_comparison"];
  EXPECT_EQ(m["state"], "対象外") << m;
  EXPECT_EQ(roomInputs("居間")["open_area_m2"], 0.04);
  EXPECT_TRUE(stage3("機械換気の方式").is_null());
  EXPECT_TRUE(stage3("機械換気設備の構造（令第129条の2の5第2項）").is_null());
  EXPECT_EQ(stage3("告示273号の扱い")["state"], "入力済み");
  // Taken away: below 0.
  ok("set_room_ventilation", {{"id", living}, {"open_area_m2", -1}});
  EXPECT_TRUE(roomInputs("居間")["open_area_m2"].is_null());
  // 第2三 is for furniture shops' floors in a 住宅等の居室: 要確認, still mechanical.
  ok("set_room_ventilation", {{"id", living}, {"hcho_route", "n2_3"}, {"open_area_m2", 0.04}});
  m = roomInputs("居間")["mechanical_comparison"];
  EXPECT_NE(m["text"].get<std::string>().find("家具"), std::string::npos) << m;
  EXPECT_FALSE(stage3("機械換気の方式").is_null());
  EXPECT_EQ(stage3("告示273号の扱い")["state"], "要確認");
}

// 告示273号 第2四: 真壁造, one of two conditions to choose; each value per room, not shared by the unit.
TEST_F(Vent2, Notice273ShinkabeAndPerRoomValues) {
  for (const std::string& id : {kitchen, living}) {
    ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
    ok("set_room_ventilation", {{"id", id}, {"fan_unit", "24時間換気"}});
  }
  const auto steps = modeler.history().undoCount();
  ok("set_room_ventilation", {{"id", living}, {"hcho_route", "n2_4"}, {"method", "type3"}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(roomInputs("居間")["hcho_route"], "n2_4");
  EXPECT_EQ(roomInputs("台所")["hcho_route"], "");    // not shared
  EXPECT_EQ(roomInputs("台所")["method"], "type3");   // the kind is shared, as before
  EXPECT_EQ(roomInputs("居間")["mechanical_comparison"]["state"], "要確認");
  ok("set_room_ventilation", {{"id", living}, {"shinkabe", "wood_frames"}});
  const json m = roomInputs("居間")["mechanical_comparison"];
  EXPECT_EQ(m["state"], "対象外") << m;
  EXPECT_NE(m["text"].get<std::string>().find("木製枠"), std::string::npos) << m;
  // Refused, nothing changed.
  EXPECT_FALSE(call("set_room_ventilation", {{"id", living}, {"hcho_route", "n3"}}).value("ok", true));
  EXPECT_FALSE(call("set_room_ventilation", {{"id", living}, {"shinkabe", "boards"}}).value("ok", true));
  EXPECT_FALSE(call("set_room_ventilation", {{"id", living}, {"open_area_m2", 1000}}).value("ok", true));
  EXPECT_EQ(roomInputs("居間")["shinkabe"], "wood_frames");
}

// 令第129条の2の5第2項第二〜五号: one row to confirm on the drawings, when a 居室 has mechanical ventilation.
TEST_F(Vent2, MechanicalVentilationStructureRow) {
  EXPECT_TRUE(stage3("機械換気設備の構造（令第129条の2の5第2項）").is_null());
  ok("set_room_daylight", {{"id", living}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
  const json r = stage3("機械換気設備の構造（令第129条の2の5第2項）");
  ASSERT_FALSE(r.is_null());
  EXPECT_EQ(r["state"], "参考");
  for (const char* item : {"第二号", "第三号", "第四号", "第五号"})
    EXPECT_NE(r["details"].get<std::string>().find(item), std::string::npos) << item;
}
