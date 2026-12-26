// Lane codereview4 (docs/lanes/codereview4.md): the review of base471..base484, each doubt that was true on a small model of its own.
// Every weight, strength and airflow here is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "../src/core/src/DrawingInternal.h"
#include "../src/core/src/GroundWork.h"
#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/JoineryElevations.h"
#include "sbr/doc/Lighting.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/PermitIntake.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/SheetAgreement.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
struct CodeReview4 : testing::Test {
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
  static json step(const std::string& command, json args) { return json{{"command", command}, {"args", args}}; }
  static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
  void levels(const std::vector<std::pair<std::string, double>>& list) {
    json out = json::array();
    for (const auto& [name, z] : list) out.push_back({{"name", name}, {"elevation", z}});
    ok("set_levels", {{"levels", out}});
  }
  json box(double base, double height, double x = 8000, double y = 6000) {
    return ok("create_wall", {{"points", {{0, 0}, {x, 0}, {x, y}, {0, y}, {0, 0}}}, {"type", "exterior_siding"}, {"base", base}, {"height", height}})["ids"];
  }
  void outline(const std::string& key, const std::string& words) { ok("set_project_outline", {{"items", {{key, words}}}}); }
  static PermitCheck row(const std::vector<PermitCheck>& rows, const std::string& item) {
    for (const auto& r : rows)
      if (r.item == item) return r;
    return {};
  }
  void mat(double x, double top, json extra) {
    std::vector<ObjectId> ids;
    const auto sill = [&](gp_Pnt a, gp_Pnt b) {
      Modeler::MemberSpec spec;
      spec.start = a, spec.end = b;
      spec.section.width = spec.section.depth = 120;
      spec.up = gp::DZ();
      spec.anchor.up = 1;
      spec.role = "sill";
      spec.materialClass = "timber";
      const auto id = m.createMember(spec);
      ASSERT_TRUE(id);
      ids.push_back(*id);
    };
    sill({x, 0, top}, {x + 3000, 0, top});
    sill({x + 3000, 0, top}, {x + 3000, 2000, top});
    sill({x + 3000, 2000, top}, {x, 2000, top});
    sill({x, 2000, top}, {x, 0, top});
    sill({x, 1000, top}, {x + 3000, 1000, top});
    json in = {{"type", "mat"}, {"sources", ids}};
    in.merge_patch(extra);
    const auto made = m.generateFoundation(json{{"inputs", in}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
};
}  // namespace

// ---- the command layer

// A device's several edits are one: the last refused, the first is not left done; and one Ctrl+Z takes all back.
TEST_F(CodeReview4, ADevicesEditsAreAllOrNone) {
  levels({{"GL", -500}, {"1FL", 0}});
  box(0, 2600);
  const std::string id = ok("place_device", {{"kind", "exhaust_fan"}, {"position", {2000, 100, 2100}}, {"airflow", {0, -1}}, {"note", "24h"}})["id"];
  const auto placed = [&] {
    for (const auto& d : Modeler::devicesIn(m.document()))
      if (d.id == id) return d;
    return Modeler::DeviceInfo{};
  };
  const auto undo = m.history().undoCount();
  EXPECT_FALSE(run("change_device", {{"id", id}, {"position", {3000, 100, 2100}}, {"mount", "sideways"}}).value("ok", true));
  EXPECT_NEAR(placed().position.X(), 2000, 1e-6);
  EXPECT_EQ(m.history().undoCount(), undo);
  ok("change_device", {{"id", id}, {"position", {3000, 100, 2100}}, {"flow_m3h", 60}, {"flow_source", "計算テストの仮の値"}});
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  ASSERT_TRUE(m.undo());
  EXPECT_NEAR(placed().position.X(), 2000, 1e-6);
}

// atomic: false goes on past a refused step, which leaves nothing of its own; the others stay, in one undo step.
TEST_F(CodeReview4, ARefusedStepOfALooseBatchLeavesNothing) {
  const auto undo = m.history().undoCount();
  const json done = ok("batch", {{"atomic", false},
                                 {"commands", {step("create_box", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}}),
                                               step("rename", {{"id", "none"}, {"name", "x"}}),
                                               step("create_box", {{"origin", {0, 0, 0}}, {"width", 300}, {"depth", 300}, {"height", 300}})}}});
  EXPECT_TRUE(done["results"][0]["ok"].get<bool>());
  EXPECT_FALSE(done["results"][1]["ok"].get<bool>());
  EXPECT_TRUE(done["results"][2]["ok"].get<bool>());
  EXPECT_EQ(m.document().objects().size(), 2u);
  EXPECT_EQ(m.history().undoCount(), undo + 1);
  ASSERT_TRUE(m.undo());
  EXPECT_TRUE(m.document().objects().empty());
}

// What a batch has made so far is not thrown away by new_document without discard; edit_each does not take a file command.
TEST_F(CodeReview4, ANewDocumentInABatchAsksForTheUnsavedToo) {
  const json done = ok("batch", {{"atomic", false}, {"commands", {step("create_box", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}}), step("new_document", json::object())}}});
  EXPECT_FALSE(done["results"][1]["ok"].get<bool>()) << done.dump();
  ASSERT_EQ(m.document().objects().size(), 1u);
  ok("rename", {{"id", m.document().objects().front().id}, {"name", "Box"}});
  const json each = run("edit_each", {{"where", {{"name", "Box"}}}, {"commands", {step("new_document", {{"discard", true}})}}});
  EXPECT_FALSE(each.value("ok", true)) << each.dump();
  EXPECT_EQ(m.document().objects().size(), 1u);
}

// Two rooms with their outlets on the two sides of one partition: the second room's are not 「すでに置いてあります」.
TEST_F(CodeReview4, TheNextRoomsOutletsAreNotThisRooms) {
  levels({{"GL", -500}, {"1FL", 0}});
  box(0, 2600, 7280, 3640);
  ok("create_wall", {{"points", {{3640, 0}, {3640, 3640}}}, {"type", "interior_board"}, {"height", 2600}});
  for (const double x : {1820.0, 5460.0})
    ok("place_openings", {{"at", {x, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 900}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "swing_single"}, {"hinge", "left"}, {"swing", "out"}}}});
  std::vector<std::string> rooms;
  for (const double x : {1820.0, 5460.0}) rooms.push_back(ok("create_room", {{"at", {x, 1800}}, {"name", "寝室"}})["id"]);
  std::map<std::string, int> offered;
  for (const auto& id : rooms) {
    const json p = ok("room_device_proposal", {{"room", id}});
    for (const auto& r : p["rows"])
      if (r.value("on", true)) ++offered[r["kind"].get<std::string>()];
  }
  ok("apply_room_devices", {{"all", true}});
  std::map<std::string, int> placed;
  const LightModel model = lightModel(m.document());
  std::map<std::string, int> switches;
  for (const auto& d : lightDevicesIn(m.document())) {
    ++placed[d.kind];
    if (const LightRoom* r = model.roomOf(d); r && d.kind.rfind("switch", 0) == 0) ++switches[r->id];
  }
  EXPECT_EQ(placed, offered);
  for (const auto& id : rooms) EXPECT_GT(switches[id], 0) << id;
  EXPECT_FALSE(run("apply_room_devices", {{"all", true}}).value("ok", true)) << "nothing left to offer";
}

// ---- the structure's drawings

// A 1st storey's column over 5.6 has no metal of the table: told with its place, not 「要る柱はありません」.
TEST_F(CodeReview4, AColumnOverTheTableIsNotAColumnThatNeedsNothing) {
  const json made = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  std::string n1 = "1FL", n2 = "2FL";
  for (const auto& l : m.levels()) {
    if (l.id == made.at("levels").value("first_fl", std::string())) n1 = l.name;
    if (l.id == made.at("levels").value("second_fl", std::string())) n2 = l.name;
  }
  const auto bearing = [](const char* id, const char* floor) {
    return json{{"id", id}, {"floor", floor}, {"direction", "X"}, {"start", {0, 0}}, {"end", {M, 0}}, {"height_mm", 2700}, {"spec", "board5"}, {"verified", true}};
  };
  const json plan = {{"x", {0, 8 * M}}, {"y", {0, 6 * M}}};
  json t = json::parse(construction::wallTables());
  t["version"] = "codereview4-test-v1";
  t["normative"] = "user";
  t["source"]["name"] = "計算テストの独自表（実の資料ではない）";
  t["entries"]["board5"] = {{"name", "面材（計算テスト 5.0）"}, {"ratio", 5.0}, {"brace", false}, {"conditions", "計算テスト"}};
  const auto floor = [&](const char* id, const std::string& name) {
    return json{{"id", id}, {"name", name}, {"area_m2", 30}, {"weight_kn", 30}, {"wind_x_m2", 15}, {"wind_y_m2", 15}, {"walls_complete", true}, {"plan", plan}};
  };
  const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮の値"},
                                             {"floors", {floor("1", n1), floor("2", n2)}}, {"walls", {bearing("a", "1"), bearing("b", "2")}}, {"table_snapshot", t}}.dump());
  ASSERT_TRUE(set) << set.message();
  bool evaluated = false;
  const auto holds = draw::detail::holdDownColumns(m.document(), &evaluated);
  EXPECT_TRUE(std::any_of(holds.begin(), holds.end(), [](const auto& h) { return h.open && h.firstStorey && std::hypot(h.x, h.y) < 1; }));
  EXPECT_TRUE(std::none_of(holds.begin(), holds.end(), [](const auto& h) { return h.open && (h.foot || h.head); }));
  const std::string words = draw::detail::openHoldDownWords(m.document(), holds);
  EXPECT_TRUE(has(words, "未評価の 1階の柱")) << words;
}

// 告示1347号's 根入れ is the edge's: a deep beam under an inner wall does not make a shallow edge deep enough.
TEST_F(CodeReview4, AnInnerGroundBeamIsNotTheEdgesDepth) {
  mat(0, 540, {{"inner_depth", 400}});
  // the edge's bottom -300, the beam's -550; the ground at -250: 50 of the edge is in the ground, 300 of the beam.
  ASSERT_TRUE(m.setLevels({{"gl", "GL", -250.0}, {"1fl", "1FL", 540.0}}));
  std::string result, value;
  for (const auto& r : foundationGroundStudy(m.document()).rows)
    if (r.item == "根入れの深さ") result = r.result, value = r.value;
  EXPECT_EQ(result, "規定外") << value;
  EXPECT_TRUE(has(value, "地中梁")) << value;
}

// Two foundations of two depths: neither one's depth stands for the house on an upright drawing.
TEST_F(CodeReview4, TwoFoundationsAreNotOneDepth) {
  mat(0, 540, json::object());
  EXPECT_FALSE(foundationDepthsDiffer(m.document()));
  mat(6000, 540, {{"edge_depth", 350}});
  EXPECT_EQ(foundationDepths(m.document()).size(), 2u);
  EXPECT_TRUE(foundationDepthsDiffer(m.document()));
}

// A window marked 「W1」 by hand is an outer one still; the two hands of one door under one mark are not 「違う物」.
TEST_F(CodeReview4, AMarkByHandDoesNotMakeAnOpeningAnInnerOne) {
  levels({{"GL", -500}, {"1FL", 0}});
  box(0, 2600);
  ok("create_wall", {{"points", {{4000, 0}, {4000, 6000}}}, {"type", "interior_board"}, {"height", 2600}});
  ok("place_openings", {{"at", {2000, 0, 1000}}, {"face_normal", {0, -1, 0}}, {"width", 1650}, {"height", 1100}, {"sill", 900}, {"fitting", {{"type", "sliding_double"}}}});
  for (const auto& [y, hinge] : {std::pair{1500.0, "left"}, std::pair{4500.0, "right"}})
    ok("place_openings", {{"at", {4000, y, 1000}}, {"width", 750}, {"height", 2000}, {"sill", 0}, {"fitting", {{"type", "swing_single"}, {"hinge", hinge}, {"swing", "in"}}}});
  std::map<std::string, std::string> marks;  // by the wall the opening is in (a wall another one meets may be in parts)
  for (const auto& r : openingSchedule(m.document()).rows) marks[r.host] = r.inner ? "D9" : "W1";
  ASSERT_EQ(marks.size(), 2u);
  for (const auto& [host, mark] : marks) ok("set_opening_mark", {{"host", host}, {"mark", mark}});
  const auto words = joineryWords(m.document());
  ASSERT_TRUE(words.count("W1") && words.count("D9"));
  EXPECT_FALSE(words.at("W1").inner);
  EXPECT_TRUE(words.at("D9").inner);
  for (const auto& t : openingSchedule(m.document()).types) {
    EXPECT_FALSE(t.mixed) << t.mark;
    EXPECT_EQ(t.inner, t.mark == "D9") << t.mark;
    if (t.mark == "D9") EXPECT_TRUE(has(t.fitting, "勝手違いあり")) << t.fitting;
  }
}

// ---- the areas and the storeys

// A storey whose walls have a gap has no floor area of 0 m2: the total is not known.
TEST_F(CodeReview4, AStoreyThatDoesNotCloseIsNotNothing) {
  levels({{"GL", 0}, {"1FL", 500}, {"2FL", 3400}});
  box(500, 2900);
  EXPECT_TRUE(legalFloorKnown(areaTable(m.document()))) << "one storey drawn: as before";
  const json second = box(3400, 2600);
  EXPECT_NEAR(areaTable(m.document()).legalTotal / 1e6, 96.0, 1e-6);
  EXPECT_TRUE(applicationFloorAreaKnown(areaTable(m.document())));
  ok("delete", {{"ids", {second[0]}}});
  const AreaTable open = areaTable(m.document());
  EXPECT_FALSE(legalFloorKnown(open));
  EXPECT_FALSE(open.ratioKnown);
  EXPECT_FALSE(applicationFloorAreaKnown(open));
  EXPECT_TRUE(std::any_of(open.legalNotes.begin(), open.legalNotes.end(), [](const std::string& n) { return has(n, "2FL は、壁が立っていますが"); }));
}

// The frame's own 「1FL」 20 mm over the model's: one storey, one floor area.
TEST_F(CodeReview4, TwoLevelsOfOneStoreyAreOneArea) {
  levels({{"GL", 0}, {"1FL", 600}, {"木造 1FL", 620}, {"2FL", 3500}});
  box(600, 2900);
  box(3500, 2700);
  const AreaTable t = areaTable(m.document());
  EXPECT_NEAR(t.legalTotal / 1e6, 96.0, 1e-6);
  EXPECT_TRUE(legalFloorKnown(t));
}

// 地階: the designer's 「でない」 is read, and a storey in the ground by its figures is one with no word said.
TEST_F(CodeReview4, ABasementIsReadTheSameWayEverywhere) {
  levels({{"B1FL", -300}, {"GL", 0}, {"2FL", 2700}});
  box(-300, 3000);
  box(2700, 2700);
  ok("set_level_basement", {{"level", "B1FL"}, {"basement", "no"}});
  for (const auto& l : m.document().settings().levels) EXPECT_FALSE(levelIsBasement(m.document(), l)) << l.name;
}
TEST_F(CodeReview4, AStoreyInTheGroundIsABasementByItsFigures) {
  levels({{"1FL", -2000}, {"GL", 0}, {"2FL", 900}});
  box(-2000, 2900);
  box(900, 2700);
  const std::string room = ok("create_room", {{"at", {3000, 3000}}, {"base", -2000}, {"name", "室A"}})["id"];
  ok("set_room_finish", {{"id", room}, {"ceiling_height", 2400}});
  const auto rows = areaTable(m.document()).rows;
  EXPECT_EQ(std::count_if(rows.begin(), rows.end(), [](const AreaRow& r) { return r.basement; }), 1);
  for (const auto& l : buildingStoreys(m.document())) EXPECT_EQ(levelIsBasement(m.document(), l), l.name == "1FL") << l.name;
}

// 法第52条第1項: a road of 12 m or more does not take the city plan's ratio away.
TEST_F(CodeReview4, TheDesignatedRatioIsComparedOnAWideRoadToo) {
  levels({{"GL", 0}, {"1FL", 500}});
  box(500, 2900);
  ok("set_site_boundary", {{"points", {{-500, -500}, {8500, -500}, {8500, 6500}, {-500, 6500}}}, {"source", "架空の測量図"}});
  ok("set_site_road", {{"start", {-500, -500, 0}}, {"end", {8500, -500, 0}}, {"width_m", 12.0}, {"frontage_m", 9.0}, {"kind", "法42条1項1号道路"}, {"source", "架空の道路台帳"}});
  ok("set_site_height_conditions", {{"zone", "low_1"}, {"district", "none"}, {"source", "架空の都市計画図"}});
  const std::string item = "容積率（指定容積率：法第52条第1項）";
  EXPECT_EQ(row(permitElevationChecks(m.document()), item).state, "未入力");
  outline("designated_far", "50");  // 48 of 63 m2: 76 %
  EXPECT_EQ(row(permitElevationChecks(m.document()), item).state, "規定外");
  outline("designated_far", "100");
  EXPECT_EQ(row(permitElevationChecks(m.document()), item).state, "参考値内");
}

// 「非ダクト式」 is not ducted: its count is compared; a hidden column is in the vent's way all the same.
TEST_F(CodeReview4, WhatIsNotDuctedIsCountedAndWhatIsHiddenIsThere) {
  levels({{"GL", -500}, {"1FL", 0}});
  box(0, 2600);
  for (const double x : {1500.0, 3000.0}) ok("place_device", {{"kind", "exhaust_fan"}, {"position", {x, 100, 2100}}, {"airflow", {0, -1}}, {"note", "24h"}});
  ok("set_equipment", {{"items", {{{"kind", "ventilation"}, {"name", "非ダクト式第三種換気設備"}, {"count", 1}, {"source", "確認用"}}}}});
  EXPECT_FALSE(equipmentMismatches(m.document()).empty());
  const std::string column = ok("create_box", {{"origin", {1447.5, -52.5, 0}}, {"width", 105}, {"depth", 105}, {"height", 2600}})["id"];
  ok("set_attribute", {{"ids", {column}}, {"key", "kind"}, {"value", "column"}});
  ASSERT_EQ(deviceHoleIssues(m.document()).size(), 1u);
  ok("hide", {{"ids", {column}}});
  EXPECT_EQ(deviceHoleIssues(m.document()).size(), 1u);
}
