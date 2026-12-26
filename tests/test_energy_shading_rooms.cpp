// docs/lanes/energy2.md (lane energy2): A3-3 ひさし、軒等 (告示第266号 1(3)ロ ニ) worked out from the model, and A3-5 the kind of
// a room (浴室・台所・洗面所 for 告示第266号 2 ただし書き, 非居室 for 2(4)), given or guessed from its name.
#include <gtest/gtest.h>

#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {

// An 8000 x 6000 storey (walls 200 thick on their centre lines, 3000 high); two windows 1600 x 1200 on a
// sill of 900 in the south wall (bottom z 900, top 2100; the wall's outer face at y = -100).
struct EnergyShading : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  std::string south;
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
    south = walls[0];
    ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"count", 2}, {"width", 1600}, {"height", 1200}, {"sill", 900}});
    ok("set_opening_fittings", {{"host", south}, {"fitting", {{"type", "sliding_double"}}}});
    ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}});
  }
  // The check of opening `index` of the south wall.
  json check(int index) {
    const json all = ok("overhang_checks");
    for (const json& c : all["openings"])
      if (c["host"] == south && c["index"] == index) return c;
    ADD_FAILURE() << "no check for opening " << index << ": " << all.dump();
    return json();
  }
  double centreX(int index) {
    for (const auto& r : sbr::doc::openingSchedule(modeler.document()).rows)
      if (r.host == south && static_cast<int>(r.index) == index) return r.center.X();
    ADD_FAILURE() << index;
    return 0.0;
  }
  // The text of the insulation sheet (its opening specification table).
  std::string insulationSheet() {
    sbr::doc::DrawingSetSpec spec;
    spec.paper = "auto";
    const auto set = sbr::doc::drawingSet(modeler.document(), spec);
    std::string all;
    if (!set) return all;
    for (std::size_t i = 0; i < set->names.size(); ++i)
      if (set->names[i] == "断熱範囲図（1FL）")
        for (const auto& item : set->sheets[i].items)
          if (item.kind == sbr::draw::Item::Kind::Text) all += item.text + "\n";
    return all;
  }
};

}  // namespace

// A canopy 600 out whose underside is 100 over the window's head: D 600 against 0.3 x H (2200 - 900 = 1300) = 390.
TEST_F(EnergyShading, ACanopyDeepEnoughMeetsTheRule) {
  ok("make_canopy", {{"host", south}, {"opening", 1}, {"depth", 600}});
  const json c = check(1);
  EXPECT_EQ(c["verdict"], "meets") << c.dump();
  EXPECT_NEAR(c["depth_mm"].get<double>(), 600, 2) << c.dump();
  EXPECT_NEAR(c["height_mm"].get<double>(), 1300, 2) << c.dump();
  EXPECT_EQ(c["points"], 5);
  EXPECT_EQ(c["meeting"], 5);
  EXPECT_NE(c["text"].get<std::string>().find("ひさし・軒等で満たす"), std::string::npos) << c.dump();
  EXPECT_EQ(check(2)["verdict"], "none");  // nothing over the other window
}

TEST_F(EnergyShading, AShallowCanopyFallsShort) {
  ok("make_canopy", {{"host", south}, {"opening", 1}, {"depth", 300}});
  const json c = check(1);
  EXPECT_EQ(c["verdict"], "short") << c.dump();
  EXPECT_NEAR(c["depth_mm"].get<double>(), 300, 2) << c.dump();
  EXPECT_NE(c["text"].get<std::string>().find("＜0.3×H"), std::string::npos) << c.dump();
}

// The notice does not say how much of the width must be covered: a floor out over half the window is to be checked.
TEST_F(EnergyShading, CoveringPartOfTheWidthIsToBeChecked) {
  const double x = centreX(2) - 10;
  ok("create_slab", {{"outline", {{x, -1100}, {x + 2000, -1100}, {x + 2000, -100}, {x, -100}}}, {"top", 2400}, {"thickness", 100}});
  const json c = check(2);
  EXPECT_EQ(c["verdict"], "partial") << c.dump();
  EXPECT_EQ(c["covered"], 3) << c.dump();
  EXPECT_EQ(c["meeting"], 3) << c.dump();
  EXPECT_NE(c["text"].get<std::string>().find("要確認"), std::string::npos) << c.dump();
}

// A gable roof over the walls (underside z 3000 on the wall lines, 4 寸): its eaves on the long sides.
// Eave 600 from the wall line: D 500 from the face, its underside at the tip 3000 - 0.4 x 600 = 2760, H 1860: short.
// Eave 900: D 800, tip 2640, H 1740 (0.3 H = 522): meets.
TEST_F(EnergyShading, RoofEavesAreLookedAt) {
  const std::string roof =
      ok("create_roof", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"kind", "gable"}, {"height", 3000}, {"eave", 600}})["id"];
  json c = check(1);
  EXPECT_EQ(c["verdict"], "short") << c.dump();
  EXPECT_NEAR(c["depth_mm"].get<double>(), 500, 30) << c.dump();
  EXPECT_NEAR(c["height_mm"].get<double>(), 1860, 60) << c.dump();
  ok("change_roof", {{"id", roof}, {"eave", 900}});
  c = check(1);
  EXPECT_EQ(c["verdict"], "meets") << c.dump();
  EXPECT_NEAR(c["depth_mm"].get<double>(), 800, 30) << c.dump();
  EXPECT_NEAR(c["height_mm"].get<double>(), 1740, 60) << c.dump();
  EXPECT_EQ(check(2)["verdict"], "meets");
}

// In region 6 a window of η 0.7 under a deep canopy meets the solar shading by ひさし・軒等; the other one does not.
TEST_F(EnergyShading, TheOpeningSpecificationTableUsesIt) {
  ok("set_insulation", {{"ids", {south}}, {"material", "グラスウール 16K"}, {"thickness_mm", 100}, {"source", "架空のカタログ"}});
  const std::string site = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "架空の測量図"}});
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  ok("set_opening_performance", {{"host", south}, {"u_value", 2.33}, {"solar_gain", 0.7}, {"source", "架空のカタログ"}});
  ok("make_canopy", {{"host", south}, {"opening", 1}, {"depth", 600}});
  const std::string sheet = insulationSheet();
  EXPECT_NE(sheet.find("ひさし・軒等で満たす"), std::string::npos) << sheet;
  EXPECT_NE(sheet.find("η 不足（上にひさし・軒等なし）"), std::string::npos) << sheet;
  EXPECT_EQ(sheet.find("まだ形から照らしていません"), std::string::npos) << sheet;
}

// --- A3-5: the kind of a room -------------------------------------------------------------------------

TEST(RoomKinds, GuessedFromTheNameAndUse) {
  EXPECT_EQ(sbr::doc::guessRoomKind("浴室", ""), "bath");
  EXPECT_EQ(sbr::doc::guessRoomKind("ユニットバス", ""), "bath");
  EXPECT_EQ(sbr::doc::guessRoomKind("洗面脱衣室", ""), "washroom");
  EXPECT_EQ(sbr::doc::guessRoomKind("LDK", ""), "kitchen");
  EXPECT_EQ(sbr::doc::guessRoomKind("玄関ホール", ""), "entrance");
  EXPECT_EQ(sbr::doc::guessRoomKind("2階ホール", ""), "hall");
  EXPECT_EQ(sbr::doc::guessRoomKind("トイレ", ""), "toilet");
  EXPECT_EQ(sbr::doc::guessRoomKind("主寝室", ""), "bedroom");
  EXPECT_EQ(sbr::doc::guessRoomKind("部屋A", "納戸"), "storage");  // by its use
  EXPECT_EQ(sbr::doc::guessRoomKind("部屋A", ""), "");
  for (const auto& k : sbr::doc::roomKinds()) EXPECT_EQ(sbr::doc::findRoomKind(k.code), &k);
  EXPECT_EQ(sbr::doc::findRoomKind("garage"), nullptr);
}

namespace {
struct RoomKindInput : EnergyShading {
  std::string west, east;
  void SetUp() override {
    EnergyShading::SetUp();
    ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    west = ok("create_room", {{"at", {2000, 3000}}, {"name", "部屋A"}})["id"];
    east = ok("create_room", {{"at", {6000, 3000}}, {"name", "廊下"}})["id"];
  }
  json room(const std::string& id) {
    const json s = ok("room_schedule");
    for (const json& r : s["rooms"])
      if (r["id"] == id) return r;
    ADD_FAILURE() << id;
    return json();
  }
  std::string equipmentNotes() {
    sbr::doc::DrawingSetSpec spec;
    const auto set = sbr::doc::drawingSet(modeler.document(), spec);
    std::string all;
    if (!set) return all;
    for (std::size_t i = 0; i < set->names.size(); ++i)
      if (set->names[i].find("機器表") == 0)
        for (const auto& item : set->sheets[i].items)
          if (item.kind == sbr::draw::Item::Kind::Text) all += item.text + "\n";
    return all;
  }
};
}  // namespace

TEST_F(RoomKindInput, GivenByAIInOneUndoStepAndBackToTheGuess) {
  EXPECT_EQ(room(west)["kind"], "");
  EXPECT_EQ(room(east)["kind"], "hall");  // guessed from 廊下
  EXPECT_FALSE(room(east)["kind_given"].get<bool>());
  const auto steps = modeler.history().undoCount();
  ok("set_room_finish", {{"id", west}, {"kind", "bath"}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(room(west)["kind"], "bath");
  EXPECT_TRUE(room(west)["kind_given"].get<bool>());
  EXPECT_EQ(sbr::doc::roomFinishOf(*modeler.document().find(west)).kind, "bath");
  EXPECT_FALSE(call("set_room_finish", {{"id", west}, {"kind", "garage"}}).value("ok", true));  // not a kind
  EXPECT_EQ(room(west)["kind"], "bath");
  ok("set_room_finish", {{"id", west}, {"use", "物入"}});  // other keys keep the kind
  EXPECT_EQ(room(west)["kind"], "bath");
  ok("set_room_finish", {{"id", west}, {"kind", ""}});  // back to the guess (from the use 物入)
  EXPECT_EQ(room(west)["kind"], "storage");
  EXPECT_FALSE(room(west)["kind_given"].get<bool>());
}

// 告示第266号 2 ただし書き by the kinds: a room named 部屋A given the kind 浴室 is a 浴室等 (its name alone is not).
TEST_F(RoomKindInput, TheHotWaterRuleAndLightingGoByTheKind) {
  ok("set_equipment", {{"items", {{{"kind", "hot_water"}, {"name", "電気ヒートポンプ給湯機"}},
                                  {{"kind", "lighting"}, {"name", "LED ダウンライト"}}}}});
  std::string notes = equipmentNotes();
  EXPECT_NE(notes.find("室の種類に浴室・台所・洗面所がありません"), std::string::npos) << notes;
  EXPECT_NE(notes.find("非居室（室の種類から）：廊下"), std::string::npos) << notes;
  EXPECT_NE(notes.find("室の種類が決まらない室 1"), std::string::npos) << notes;
  ok("set_room_finish", {{"id", west}, {"kind", "bath"}});
  notes = equipmentNotes();
  EXPECT_EQ(notes.find("洗面所がありません"), std::string::npos) << notes;
  const auto others = notes.substr(notes.find("非居室（室の種類から）："));
  EXPECT_NE(others.substr(0, others.find('\n')).find("部屋A"), std::string::npos) << notes;
  EXPECT_NE(others.substr(0, others.find('\n')).find("廊下"), std::string::npos) << notes;
  EXPECT_EQ(notes.find("室の種類が決まらない室"), std::string::npos) << notes;
  // A room named キッチン but given another kind is not a 台所 any more.
  ok("set_room_finish", {{"id", west}, {"kind", "other_habitable"}});
  ok("rename", {{"id", east}, {"name", "キッチン"}});
  ok("set_room_finish", {{"id", east}, {"kind", "storage"}});
  notes = equipmentNotes();
  EXPECT_NE(notes.find("室の種類に浴室・台所・洗面所がありません"), std::string::npos) << notes;
}
