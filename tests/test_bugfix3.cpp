// docs/lanes/bugfix3.md: the code review's bugs 11, 14, 18, 20, 27 (core). The screen's (2, 21, 28) are in
// test_bugfix3_gui.cpp. Each test was written first and failed on the code of a81f7b20.
#include <fstream>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <sstream>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FireEnvelope.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct BugFix3 : testing::Test {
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
  static sbr::doc::PermitCheck row(const std::vector<sbr::doc::PermitCheck>& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.item == item) return r;
    return {};
  }
  void twoStoreyWalls() {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  }
};
constexpr const char* kBuilding = "建築物の防火上の構造（令第136条の2）";
}  // namespace

// Review 27: with no 延べ面積 (no floor, no room: 0) the 号 became 第二号 without a word ("100 m² 以下" was true of 0).
TEST_F(BugFix3, NoFloorAreaMeansNoClauseAndTheReasonIsWritten) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));  // no wall, no room, no floor: no 延べ面積
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  ASSERT_EQ(sbr::doc::areaTable(modeler.document()).legalTotal, 0.0) << "this test needs a model with no 延べ面積";
  auto clause = sbr::doc::fireDistrictClause(modeler.document());
  EXPECT_EQ(clause.clause, 0);
  EXPECT_NE(clause.why.find("延べ面積"), std::string::npos) << clause.why;
  const auto wall = row(sbr::doc::fireEnvelopeChecks(modeler.document()), "外壁の防火（延焼のおそれのある部分）");
  EXPECT_EQ(wall.state, "未評価") << wall.details;
  EXPECT_NE(wall.details.find("決められません"), std::string::npos) << wall.details;
  EXPECT_NE(wall.details.find("延べ面積が出せない"), std::string::npos) << wall.details;
  // The storeys alone decide a 防火地域 of three storeys or more (第一号 whatever the area), and a 準防火地域 of four.
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}, {"", "3FL", 6000}}));
  EXPECT_EQ(sbr::doc::fireDistrictClause(modeler.document()).clause, 1);
  // With a floor, 100 m² or less, two storeys: 第二号 as before.
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}}}, {"top", 0}, {"thickness", 150}});
  ASSERT_GT(sbr::doc::areaTable(modeler.document()).legalTotal, 0.0);
  EXPECT_EQ(sbr::doc::fireDistrictClause(modeler.document()).clause, 2);
}

// Review 14: a wall certified as 準防火構造 where 準耐火構造 (or 防火構造) is asked is short, not 「要確認」.
TEST_F(BugFix3, ACertifiedWallOfALowerClassThanAskedIsShort) {
  twoStoreyWalls();
  ok("create_slab", {{"outline", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}}}, {"top", 0}, {"thickness", 150}});
  ASSERT_TRUE(modeler.setProjectOutline({{"fire_zone", "fire"}, {"structure", "木造"}, {"main_use", "一戸建ての住宅"}}));
  ASSERT_EQ(sbr::doc::fireDistrictClause(modeler.document()).clause, 2);
  const auto with = [&](json fire) {
    fire["source"] = "仕様書";
    ok("set_fire_envelope", fire);
    return row(sbr::doc::fireEnvelopeChecks(modeler.document()), kBuilding);
  };
  // 令第107条の2 (準耐火構造 throughout): a 準防火構造 certification is below it; so is a 防火構造 one.
  auto b = with({{"building", "b_107_2"}, {"wall", "w_cert_quasi"}, {"wall_cert", "PC030BE-0000"}, {"eave", "e_qfr"}, {"roof", "r_qfr"}});
  EXPECT_EQ(b.state, "規定外") << b.details;
  b = with({{"building", "b_107_2"}, {"wall", "w_cert_fire"}, {"wall_cert", "PC030BE-0000"}, {"eave", "e_qfr"}, {"roof", "r_qfr"}});
  EXPECT_EQ(b.state, "規定外") << b.details;
  // 令第109条の3第二号: the outer walls 防火構造. 準防火構造 certified is short; 防火構造 certified is what is asked (as before).
  b = with({{"building", "b_109_3_2"}, {"wall", "w_cert_quasi"}, {"wall_cert", "PC030BE-0000"}, {"roof", "r_noncomb"}});
  EXPECT_EQ(b.state, "規定外") << b.details;
  b = with({{"building", "b_109_3_2"}, {"wall", "w_cert_fire"}, {"wall_cert", "PC030BE-0000"}, {"roof", "r_noncomb"}});
  EXPECT_EQ(b.state, "参考値内") << b.details;
}

// Review 18: a 吹抜け written 「吹き抜け」 is not floor either (only 「吹抜」 was read). The way of lane persona3a (K-02): a closed
// region with a room and no floor beside a floor is floor too, unless the room is a 吹抜け.
TEST(BugFix3Rooms, ARoomNamedFukinukeIsNotFloorArea) {
  const auto firstStoreyFloor = [](const char* name) {
    sbr::doc::Modeler modeler;
    CommandApi api{modeler};
    const auto ok = [&](const std::string& command, json args) {
      const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 800);
    };
    EXPECT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 120}, {"height", 3000}, {"type", "exterior_siding"}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 150}});
    ok("create_room", {{"at", {4000, 3000}}, {"name", "居間"}});
    ok("create_wall", {{"points", {{8000, 0}, {11000, 0}, {11000, 3000}, {8000, 3000}}}, {"thickness", 120}, {"height", 2500}, {"type", "exterior_siding"}});
    ok("create_room", {{"at", {9500, 1500}}, {"name", name}});  // 3 x 3 m beside the floor, with no slab of its own
    return sbr::doc::areaTable(modeler.document()).rows.at(0).legalFloor / 1e6;
  };
  EXPECT_NEAR(firstStoreyFloor("書斎"), 48.0 + 9.0, 1e-6) << "a study with no floor drawn is counted";
  for (const char* name : {"吹抜", "吹抜け", "吹き抜け", "ふきぬけ", "フキヌケ"})
    EXPECT_NEAR(firstStoreyFloor(name), 48.0, 1e-6) << name << ": a 吹抜け stays out";
}

// Review 20: a file with 「Wall 1」〜「Wall 5」 given a new wall made 「壁 3」-like names that repeat the old numbers.
TEST_F(BugFix3, ANewWallTakesTheNumberAfterTheEnglishNamedOnes) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  std::vector<std::string> ids;
  for (int i = 0; i < 5; ++i) {
    const json made = ok("create_wall", {{"points", {{0, i * 1000}, {3000, i * 1000}}}, {"thickness", 120}, {"height", 2800}});
    ids.push_back(made["ids"][0].get<std::string>());
  }
  for (int i = 0; i < 5; ++i) ASSERT_TRUE(modeler.rename(ids[i], "Wall " + std::to_string(i + 1)));  // a file of the old naming
  const json made = ok("create_wall", {{"points", {{0, 9000}, {3000, 9000}}}, {"thickness", 120}, {"height", 2800}});
  const auto* o = modeler.document().find(made["ids"][0].get<std::string>());
  ASSERT_TRUE(o);
  EXPECT_EQ(o->name, "壁 6");
  // Names of its own kind still count: the next is 壁 7.
  const json next = ok("create_wall", {{"points", {{0, 10000}, {3000, 10000}}}, {"thickness", 120}, {"height", 2800}});
  EXPECT_EQ(modeler.document().find(next["ids"][0].get<std::string>())->name, "壁 7");
}

// Review 11: the hands-on scenarios looked for 「Wall 1」 and name 「Wall」; the app's walls are named 「壁 n」.
TEST(BugFix3Scenarios, TheHandsOnScenariosAskForTheWallsByTheirJapaneseNames) {
  std::ifstream in(std::string(SBR_SOURCE_DIR) + "/tools/handson/scenarios.json", std::ios::binary);
  ASSERT_TRUE(in.good());
  std::stringstream text;
  text << in.rdbuf();
  const json scenarios = json::parse(text.str());
  const std::string dump = scenarios.dump();
  EXPECT_EQ(dump.find("\"name\":\"Wall\""), std::string::npos);
  EXPECT_EQ(dump.find("\"Wall 1\""), std::string::npos);
  EXPECT_NE(dump.find("\"name\":\"壁\""), std::string::npos);
}
