// Lane smoke2 (docs/lanes/smoke2.md): 排煙上の無窓居室 (施行令 第116条の2第1項第二号), the band of 令和7年国交告第992号,
// 排煙設備 (令第126条の2) and 平成12年建設省告示第1436号 第三号イ. On a house of the test's own: one storey, a room
// 6,370 × 4,550 (28.98 m², 1/50 = 0.58 m²), ceiling 2,400 (band 1,600〜2,400 from the floor).
// Only CommandApi calls: the file builds on the code before the lane too, and fails there (no 排煙 row, no column, no tools).
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

using namespace sbr;
using nlohmann::json;

namespace {

struct Smoke2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  std::string south, north, east, room;
  json call(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json());
  }
  void house(double ceiling = 2400) {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", -450}}, {{"name", "1FL"}, {"elevation", 0}}}}});
    // Clockwise (outside on the left): west, north, east, south.
    const json w = ok("create_wall", {{"points", {{0, 0}, {0, 4550}, {6370, 4550}, {6370, 0}, {0, 0}}}, {"type", "exterior_siding"},
                                      {"thickness", 120}, {"base", 0}, {"height", 2700}});
    north = w.at("ids")[1];
    east = w.at("ids")[2];
    south = w.at("ids")[3];
    room = ok("create_room", {{"at", {3000, 2000}}, {"base", 0}, {"name", "居間"}})["id"];
    ok("set_room_daylight", {{"id", room}, {"kind", "dwelling"}, {"ventilation", "window"}});
    ok("set_room_finish", {{"id", room}, {"ceiling_height", ceiling}});
    // 引違い 1,650 × 1,100, sill 900 (900〜2,000): 400 inside the band, half opens: 1.65 × 0.4 × 0.5 = 0.33 m².
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {3185, 0, 1450}}, {"width", 1650},
                          {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
    ok("create_roof", {{"outline", {{0, 0}, {6370, 0}, {6370, 4550}, {0, 4550}}}, {"kind", "gable"}, {"height", 2700},
                       {"pitch", 4}, {"eave", 600}});
  }
  json smokeRoom() {
    const json all = ok("smoke_windowless_rooms");
    for (const auto& r : all.value("rooms", json::array()))
      if (r.at("id") == room) return r;
    ADD_FAILURE() << "no room in smoke_windowless_rooms: " << all.dump().substr(0, 600);
    return json::object();
  }
  json row(const std::string& prefix) {
    const json all = ok("permit_checks", {{"stage", 4}});
    for (const auto& r : all.value("rows", json::array()))
      if (r.value("item", std::string()).rfind(prefix, 0) == 0) return r;
    return json();
  }
};
bool has(const json& text, const std::string& what) {
  return text.is_string() && text.get<std::string>().find(what) != std::string::npos;
}

}  // namespace

// The band of 告示992号 decides what counts: below 2.6 m 80 cm under the ceiling; above, 1.8 m from the floor up.
TEST_F(Smoke2, OnlyThePartInsideTheBandCountsAgainstOneFiftieth) {
  house();
  json r = smokeRoom();
  ASSERT_TRUE(r.contains("state"));
  EXPECT_NEAR(r.at("floor_m2").get<double>(), 6.37 * 4.55, 0.01);
  EXPECT_NEAR(r.at("band_low_mm").get<double>(), 1600, 1e-6);
  EXPECT_NEAR(r.at("band_high_mm").get<double>(), 2400, 1e-6);
  ASSERT_EQ(r.at("openings").size(), 1u);
  EXPECT_NEAR(r.at("openings")[0].at("in_band_mm").get<double>(), 400, 1.0);
  EXPECT_NEAR(r.at("area_m2").get<double>(), 0.33, 0.001);
  EXPECT_EQ(r.at("state"), "無窓") << r.dump();
  EXPECT_TRUE(has(r.at("reason"), "1/50 未満")) << r.dump();
  // A second 引違い in the north wall: 0.66 m² ≥ 0.58 m²: no longer 無窓.
  ok("place_openings", {{"host", north}, {"face_normal", {0, 1, 0}}, {"at", {3185, 4550, 1450}}, {"width", 1650},
                        {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
  r = smokeRoom();
  EXPECT_NEAR(r.at("area_m2").get<double>(), 0.66, 0.001);
  EXPECT_EQ(r.at("state"), "無窓でない") << r.dump();
  // A ceiling of 2,700 (over 2.6 m): the band is 1.8 m and up; each window has 200 in it: 0.33 m² again, 無窓.
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2700}});
  r = smokeRoom();
  EXPECT_NEAR(r.at("band_low_mm").get<double>(), 1800, 1e-6);
  EXPECT_NEAR(r.at("area_m2").get<double>(), 0.33, 0.001);
  EXPECT_EQ(r.at("state"), "無窓");
  // The 法令チェック row and the 採光・換気計算表 column say it.
  const json check = row("排煙上の無窓居室");
  ASSERT_TRUE(check.is_object()) << "no 排煙 row in stage 4";
  EXPECT_TRUE(has(check.at("details"), "無窓：居間")) << check.dump();
  const draw::Table table = doc::scheduleTable(m.document(), 6);
  ASSERT_GE(table.headers.size(), 12u);
  EXPECT_EQ(table.headers[9], "排煙に有効な面積 (m2)");
  bool said = false;
  for (const auto& line : table.rows) said = said || (line.size() > 10 && line[10].find("排煙 無窓") != std::string::npos);
  EXPECT_TRUE(said);
}

// An opening whose way of opening the model does not tell stays 未判定, naming the input; the maker's reading given
// (ratio and basis), it counts.
TEST_F(Smoke2, AProjectedWindowIsUnknownUntilTheMakersReadingIsGiven) {
  house();
  ok("place_openings", {{"host", east}, {"face_normal", {1, 0, 0}}, {"at", {6370, 2275, 1550}}, {"width", 600},
                        {"height", 900}, {"sill", 1100}, {"fitting", {{"type", "projected"}, {"pivot", "vertical"}, {"hinge", "left"}}}});
  json r = smokeRoom();
  EXPECT_EQ(r.at("state"), "未判定") << r.dump();
  EXPECT_TRUE(has(r.at("reason"), "メーカーの開き角度")) << r.dump();
  EXPECT_TRUE(has(r.at("reason"), "set_opening_smoke")) << r.dump();
  // Refused without a basis; given, 0.6 × 0.4 × 0.5 = 0.12 m² is added: 0.45 m², still under 1/50.
  EXPECT_FALSE(call("set_opening_smoke", {{"host", east}, {"ratio", 0.5}}).value("ok", true));
  const auto steps = m.history().undoCount();
  ok("set_opening_smoke", {{"host", east}, {"ratio", 0.5}, {"basis", "試験用の架空の値（開き角度 30°）"}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  r = smokeRoom();
  EXPECT_NEAR(r.at("area_m2").get<double>(), 0.45, 0.001);
  EXPECT_EQ(r.at("state"), "無窓");
  bool basis = false;
  for (const auto& o : r.at("openings")) basis = basis || has(o.at("how"), "試験用の架空の値");
  EXPECT_TRUE(basis) << r.dump();
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(smokeRoom().at("state"), "未判定");
}

// 告示1436号 第三号イ only from what the model shows (住宅・2 階以下・200 m² 以下・換気の開口 1/20); otherwise a person's
// decision with its source; a decision the model contradicts is 要確認.
TEST_F(Smoke2, TheHouseExemptionNeedsItsConditionsShownOrAPersonsSource) {
  house();
  json r = smokeRoom();
  ASSERT_EQ(r.at("state"), "無窓");
  EXPECT_EQ(r.at("smoke_equipment"), "人の確認") << r.dump();  // no main use, no ventilation area given
  ok("set_project_outline", {{"items", {{"main_use", "一戸建ての住宅"}}}});
  r = smokeRoom();
  EXPECT_EQ(r.at("smoke_equipment"), "人の確認");
  EXPECT_TRUE(has(r.at("smoke_equipment_text"), "換気に有効な面積")) << r.dump();
  // 1.5 m² open for ventilation ≥ 28.98 / 20 = 1.45 m²: every condition is in the model.
  ok("set_opening_daylight", {{"host", south}, {"ventilation_m2", 1.5}});
  r = smokeRoom();
  // Lane energyfix: that they are met does not choose the exemption: 未入力 until the designer gives it.
  EXPECT_EQ(r.at("smoke_equipment"), "未入力") << r.dump();
  EXPECT_TRUE(has(r.at("smoke_equipment_text"), "条件にはモデルでは合う"));
  json equipment = row("排煙設備");
  ASSERT_TRUE(equipment.is_object());
  EXPECT_EQ(equipment.at("state"), "未入力");
  ok("set_room_smoke", {{"id", room}, {"exemption", "notice1436_3i"}, {"source", "試験用"}});
  EXPECT_EQ(smokeRoom().at("smoke_equipment"), "告示1436号 第三号イで要しない");
  equipment = row("排煙設備");
  EXPECT_EQ(equipment.at("state"), "参考値内");
  ok("set_room_smoke", {{"id", room}, {"exemption", ""}});
  // Too little air: the exemption is not met; a person's tick is then 要確認 (the model says otherwise).
  ok("set_opening_daylight", {{"host", south}, {"ventilation_m2", 0.5}});
  EXPECT_EQ(smokeRoom().at("smoke_equipment"), "排煙設備が要る");
  EXPECT_FALSE(call("set_room_smoke", {{"id", room}, {"exemption", "notice1436_3i"}}).value("ok", true)) << "a source is required";
  ok("set_room_smoke", {{"id", room}, {"exemption", "notice1436_3i"}, {"source", "試験用"}});
  EXPECT_EQ(smokeRoom().at("smoke_equipment"), "要確認");
  // Over 50 m² and 無窓: 令128条の3の2 is listed (SketchBRep does not check the finishes).
  EXPECT_FALSE(smokeRoom().at("interior_restricted").get<bool>());
  const json all = ok("smoke_windowless_rooms");
  bool listed = false;
  for (const auto& n : all.at("not_done")) listed = listed || has(n, "令第128条の3の2");
  EXPECT_TRUE(listed);
}
