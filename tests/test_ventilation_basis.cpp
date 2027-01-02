// A2-3 (docs/lanes/vent.md): the kind of mechanical ventilation, how 告示274号 第1 三 (the 居室's air pressure against
// the 天井裏 and the like) is met and how 第1 一 (the fans' capacity) is checked, given on the rooms and shown as rows
// of stage 3 (平面). Missing inputs are 要確認, never a pass.
#include <gtest/gtest.h>

#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/VentilationBasis.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {

// An 8000 x 6000 storey cut in two at x = 4000: 居間 (west) and 寝室 (east).
struct VentilationBasis : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string living, bedroom;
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
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}});
    living = ok("create_room", {{"at", {2000, 3000}}, {"name", "居間"}})["id"];
    bedroom = ok("create_room", {{"at", {6000, 3000}}, {"name", "寝室"}})["id"];
  }
  void bothHabitable() {
    for (const std::string& id : {living, bedroom})
      ok("set_room_daylight", {{"id", id}, {"kind", "dwelling"}, {"ventilation", "equipment"}});
  }
  json row(const std::string& item) {
    const json checks = ok("permit_checks", {{"stage", 3}});  // kept: the loop must not run over a temporary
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
};

}  // namespace

TEST_F(VentilationBasis, NoRowsWithoutAHabitableRoom) {
  EXPECT_TRUE(row("機械換気の方式").is_null());
  EXPECT_TRUE(row("居室の空気圧（天井裏等）").is_null());
  EXPECT_TRUE(row("給気・排気能力の確かめ方").is_null());
}

TEST_F(VentilationBasis, MissingInputsAreToBeChecked) {
  bothHabitable();
  for (const char* item : {"機械換気の方式", "居室の空気圧（天井裏等）", "給気・排気能力の確かめ方"}) {
    const json r = row(item);
    ASSERT_FALSE(r.is_null()) << item;
    EXPECT_EQ(r["state"], "要確認") << item;
    const std::string details = r["details"];
    EXPECT_NE(details.find("居間"), std::string::npos) << details;
    EXPECT_NE(details.find("寝室"), std::string::npos) << details;
    EXPECT_EQ(details.find("合格"), std::string::npos) << details;
  }
}

TEST_F(VentilationBasis, GivenOnOneRoomGoesToItsUnitInOneUndoStep) {
  bothHabitable();
  for (const std::string& id : {living, bedroom}) ok("set_room_ventilation", {{"id", id}, {"fan_unit", "第3種換気 1"}});
  const auto steps = modeler.history().undoCount();
  ok("set_room_ventilation", {{"id", living},
                              {"method", "type3"},
                              {"air_pressure", "airtight"},
                              {"capacity", "calculated"},
                              {"capacity_basis", "機器の静圧－風量とダクトの圧力損失の計算書"}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  const json bed = roomInputs("寝室");
  EXPECT_EQ(bed["method"], "type3");
  EXPECT_EQ(bed["air_pressure"], "airtight");
  EXPECT_EQ(bed["capacity"], "calculated");
  EXPECT_EQ(bed["capacity_basis"], "機器の静圧－風量とダクトの圧力損失の計算書");
  EXPECT_EQ(row("機械換気の方式")["state"], "入力済み");
  EXPECT_EQ(row("居室の空気圧（天井裏等）")["state"], "入力済み");
  const json capacity = row("給気・排気能力の確かめ方");
  EXPECT_EQ(capacity["state"], "入力済み");
  EXPECT_NE(capacity["details"].get<std::string>().find("全圧力損失を考慮した計算「機器の静圧"), std::string::npos);
  // The airflow given before stays; "" takes a value away.
  ok("set_room_ventilation", {{"id", bedroom}, {"capacity_basis", ""}});
  EXPECT_EQ(roomInputs("居間")["capacity_basis"], "");
  EXPECT_EQ(row("給気・排気能力の確かめ方")["state"], "要確認");
  ok("undo");
  EXPECT_EQ(row("給気・排気能力の確かめ方")["state"], "入力済み");
}

TEST_F(VentilationBasis, ExhaustOnlyWithThePlainPressureIsToBeChecked) {
  bothHabitable();
  for (const std::string& id : {living, bedroom})
    ok("set_room_ventilation", {{"id", id}, {"method", "type3"}, {"air_pressure", "positive"}, {"capacity", "obvious"},
                                {"capacity_basis", "ダクトの無い壁付けの換気扇"}});
  const json pressure = row("居室の空気圧（天井裏等）");
  EXPECT_EQ(pressure["state"], "要確認");
  EXPECT_NE(pressure["details"].get<std::string>().find("負圧"), std::string::npos);
  EXPECT_EQ(pressure["targets"].size(), 2u);
  // 第二種 (supply fan): the plain clause is fine; ロ too.
  ok("set_room_ventilation", {{"id", living}, {"method", "type2"}});
  ok("set_room_ventilation", {{"id", bedroom}, {"air_pressure", "f3star"}});
  EXPECT_EQ(row("居室の空気圧（天井裏等）")["state"], "入力済み");
  EXPECT_EQ(row("給気・排気能力の確かめ方")["state"], "入力済み");
}

TEST_F(VentilationBasis, AChosenWayWithoutItsBasisIsToBeChecked) {
  bothHabitable();
  for (const std::string& id : {living, bedroom}) ok("set_room_ventilation", {{"id", id}, {"capacity", "calculated"}});
  const json r = row("給気・排気能力の確かめ方");
  EXPECT_EQ(r["state"], "要確認");
  EXPECT_NE(r["details"].get<std::string>().find("根拠がありません"), std::string::npos);
}

TEST_F(VentilationBasis, WrongValuesChangeNothing) {
  bothHabitable();
  const auto steps = modeler.history().undoCount();
  EXPECT_FALSE(call("set_room_ventilation", {{"id", living}, {"method", "type4"}}).value("ok", true));
  EXPECT_FALSE(call("set_room_ventilation", {{"id", living}, {"air_pressure", "sealed"}}).value("ok", true));
  EXPECT_FALSE(call("set_room_ventilation", {{"id", living}, {"capacity", "guessed"}}).value("ok", true));
  EXPECT_FALSE(call("set_room_ventilation", {{"id", living}, {"capacity_basis", "一行目\n二行目"}}).value("ok", true));
  EXPECT_EQ(modeler.history().undoCount(), steps);
  // The core check, not only the API's schema.
  sbr::doc::Modeler::VentilationBasis wrong;
  wrong.method = std::string("type9");
  EXPECT_FALSE(modeler.setRoomVentilation(living, "", std::numeric_limits<double>::quiet_NaN(), std::nullopt, wrong));
  EXPECT_EQ(sbr::doc::ventMethodLabel("type1"), "第一種（給気機＋排気機）");
}
