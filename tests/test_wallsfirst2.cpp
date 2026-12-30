// Lane wallsfirst2 (docs/lanes/wallsfirst2.md): from walls alone to a frame that stands, by the commands alone. One small
// house is made once (walls, rooms, a gable roof, the frame, its foundation and loads); the tests each work on a copy of it.
#include <gtest/gtest.h>

#include <memory>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
constexpr double P = 910;

struct Use {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  // A preview, then the same call with its `apply`.
  json twice(const std::string& command, json args) {
    const json first = ok(command, args);
    EXPECT_TRUE(first.contains("apply")) << command << ": " << first.dump().substr(0, 800);
    args.update(first.value("apply", json::object()));
    return ok(command, args);
  }
};
json rect(double x0, double y0, double x1, double y1) { return {x0 * P, y0 * P, x1 * P, y1 * P}; }
json window(const char* side, double at, double width, double height, double sill) {
  return {{"side", side}, {"at", at * P}, {"width", width}, {"height", height}, {"sill", sill}, {"kind", "window"}, {"fitting", {{"type", "sliding_double"}}}};
}

struct Wallsfirst2 : testing::Test {
  static std::unique_ptr<Use> made;  // up to the loads: no bearing wall yet
  static std::string frame, foundation;
  static void SetUpTestSuite() {
    made = std::make_unique<Use>();
    Use& h = *made;
    h.ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "桁天端"}, {"elevation", 3400}}}}});
    const json finish = {{"floor", "フローリング"}, {"wall", "ビニルクロス"}, {"ceiling", "ビニルクロス"}, {"ceiling_height", 2400}, {"skirting", "木製巾木"}};
    h.ok("layout_storey", {{"level", "1FL"},
                           {"rooms",
                            {{{"name", "居間"}, {"use", "居間"}, {"rect", rect(0, 0, 6, 4)}, {"finish", finish}, {"daylight", {{"kind", "dwelling"}, {"ventilation", "window"}}},
                              {"openings", {window("south", 3, 1650, 2000, 0)}}},
                             {{"name", "寝室"}, {"use", "寝室"}, {"rect", rect(0, 4, 4, 6)}, {"finish", finish}, {"daylight", {{"kind", "dwelling"}, {"ventilation", "window"}}},
                              {"openings", {window("west", 5, 780, 900, 1100), {{"to", "居間"}, {"width", 780}, {"height", 2000}, {"kind", "door"}}}}},
                             {{"name", "便所"}, {"use", "便所"}, {"rect", rect(4, 4, 6, 6)}, {"finish", finish}, {"openings", {{{"to", "居間"}, {"width", 780}, {"height", 2000}, {"kind", "door"}}}}}}}});
    h.ok("create_slab", {{"outline", {{0, 0}, {6 * P, 0}, {6 * P, 6 * P}, {0, 6 * P}}}, {"top", 600}, {"thickness", 24}});
    const std::string roof = h.ok("create_roof", {{"outline", {{0, 0}, {6 * P, 0}, {6 * P, 6 * P}, {0, 6 * P}}}, {"kind", "gable"}, {"height", 3400}, {"pitch", 4}, {"eave", 450}})["id"];
    h.ok("set_roof_type", {{"ids", {roof}}, {"type", "metal_standing_seam"}});
    h.ok("fit_walls_to_roof", {{"roof", roof}});
    h.ok("make_ceilings");
    frame = h.twice("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}, {"stock_length", 6000}}}, {"brief", true}}).value("frame", std::string());
    h.twice("generate_foundation", {{"inputs", {{"frame", frame}, {"type", "mat"}}}});
    h.ok("set_load_inputs", {{"suggested", true}, {"parts", {{"floor", {{"row", "floor_board"}}}}}});
    for (const doc::Object& o : h.m.document().objects())
      if (o.attributes.count("foundation_plan")) foundation = o.id;
  }
  static void TearDownTestSuite() { made.reset(); }
  void SetUp() override {
    ASSERT_FALSE(HasFailure());
    before = made->m.history().undoCount();
  }
  void TearDown() override {  // the house as it was
    while (made->m.history().undoCount() > before) made->m.undo();
  }
  Use& h() { return *made; }
  json wallInputs() { return {{"from_model", true}, {"inputs", {{"co_designated", false}, {"wind_coefficient_cm_m2", 50}}}}; }
  std::size_t before = 0;
};
std::unique_ptr<Use> Wallsfirst2::made;
std::string Wallsfirst2::frame, Wallsfirst2::foundation;
}  // namespace

// The rows are found by the layers; what no row fits is left, not guessed.
TEST_F(Wallsfirst2, TheLoadsSuggestedAreToldAndTheRestLeft) {
  const json r = h().ok("set_load_inputs", {{"suggested", true}});
  EXPECT_TRUE(r.contains("filled") || r.contains("left")) << r.dump().substr(0, 600);
}

// The wall calculation's figures from the model; what a public office decides is asked.
TEST_F(Wallsfirst2, TheWallCalculationFromTheModelAsksForWhatOnlyAPersonCanSay) {
  const json asked = h().ok("set_wall_calculation", {{"from_model", true}});
  ASSERT_TRUE(asked.contains("from_model")) << asked.dump().substr(0, 600);
  EXPECT_FALSE(asked["from_model"]["to_give"].empty());
  const json given = h().ok("set_wall_calculation", wallInputs());
  EXPECT_FALSE(given["from_model"]["read"].empty());
  const std::string all = given.dump();
  EXPECT_NE(all.find("モデルの重さから"), std::string::npos) << "the Wd and where it is from";
}

// Before the inputs: no layout is made up, and what is missing is named.
TEST_F(Wallsfirst2, NoLayoutBeforeTheWallQuantityIsKnown) {
  const json r = h().ok("layout_bearing_walls");
  EXPECT_EQ(r.value("status", std::string()), "not_evaluated") << r.dump().substr(0, 600);
  EXPECT_FALSE(r["waiting_for"].empty());
  EXPECT_FALSE(r.contains("apply"));
}

// The layout: a preview, put in with its `apply`, enough by the calculation itself, and the foundation told to be made again.
TEST_F(Wallsfirst2, TheBearingWallsLaidOutAreEnoughAndTheFoundationIsNamedNext) {
  h().ok("set_wall_calculation", wallInputs());
  const std::size_t undos = h().m.history().undoCount();
  json args = {{"outer", {"brace_45x90", "brace_cross_45x90"}}, {"inner", {"brace_45x90", "brace_cross_45x90"}}, {"complete_when_enough", true}};
  const json first = h().ok("layout_bearing_walls", args);
  EXPECT_EQ(h().m.history().undoCount(), undos) << "a preview changes nothing";
  ASSERT_EQ(first.value("status", std::string()), "ok") << first.dump().substr(0, 1500);
  EXPECT_FALSE(first["to_confirm"].empty());
  args.update(first.at("apply"));
  const json done = h().ok("layout_bearing_walls", args);
  EXPECT_EQ(h().m.history().undoCount(), undos + 1);
  ASSERT_TRUE(done.contains("next")) << done.dump().substr(0, 800);
  EXPECT_EQ(done["next"][0]["command"], "generate_foundation");
  EXPECT_EQ(done["next"][0]["args"]["replace"], foundation);
  h().ok("generate_foundation", done["next"][0]["args"]);
  const json again = h().ok("layout_bearing_walls", {{"outer", {"brace_45x90"}}, {"inner", {"brace_45x90"}}});
  EXPECT_FALSE(again.contains("apply")) << "enough already: " << again.dump().substr(0, 800);
}

// Never "ok" when a kind too weak leaves it short: how much, and where.
TEST_F(Wallsfirst2, ALayoutThatFallsShortSaysSo) {
  json inputs = wallInputs();
  inputs["inputs"]["wind_coefficient_cm_m2"] = 75;
  h().ok("set_wall_calculation", inputs);
  const json r = h().ok("layout_bearing_walls", {{"outer", {"brace_15x90"}}, {"inner", {"brace_15x90"}}});
  ASSERT_EQ(r.value("status", std::string()), "short") << r.dump().substr(0, 1500);
  ASSERT_FALSE(r["short"].empty());
  EXPECT_FALSE(r["short"][0]["text"].get<std::string>().empty());
}

// A vent put on a post is slid off it by the check's own measure; a range hood stays the person's.
TEST_F(Wallsfirst2, DevicesAreSlidOffThePostsAndTheAlarmsMissingAreProposed) {
  h().ok("place_device", {{"kind", "supply_vent"}, {"position", {0, 2 * P, 2300}}, {"airflow", {1, 0}}, {"note", "100φ"}});
  const json first = h().ok("fit_devices");
  EXPECT_TRUE(first.contains("moves") && first.contains("adds")) << first.dump().substr(0, 800);
  EXPECT_FALSE(first["moves"].empty()) << first.dump().substr(0, 800);
  EXPECT_FALSE(first["adds"].empty()) << "a bedroom without an alarm: " << first.dump().substr(0, 800);
  json args = first.at("apply");
  h().ok("fit_devices", args);
  const json again = h().ok("fit_devices");
  EXPECT_TRUE(again.value("moves", json::array()).empty() && again.value("adds", json::array()).empty()) << again.dump().substr(0, 800);
}

// Lane codereview16: two vents side by side, the one on a post and the other on it too, are not slid onto one another; what is
// told is as they stand in the end.
TEST_F(Wallsfirst2, TwoVentsAreNotSlidOntoOneAnother) {
  h().ok("place_device", {{"kind", "supply_vent"}, {"position", {0, 2 * P - 90, 2300}}, {"airflow", {1, 0}}, {"note", "100φ"}});
  h().ok("place_device", {{"kind", "exhaust_fan"}, {"position", {0, 2 * P + 60, 2300}}, {"airflow", {-1, 0}}, {"note", "100φ"}});
  h().ok("place_device", {{"kind", "supply_vent"}, {"position", {0, 2 * P + 230, 2300}}, {"airflow", {1, 0}}, {"note", "100φ"}});
  const json first = h().ok("fit_devices", {{"alarms", false}});
  ASSERT_GE(first["moves"].size() + first.value("left", json::array()).size(), 2u) << first.dump().substr(0, 1200);
  json args = {{"alarms", false}};
  args.update(first.value("apply", json::object()));
  if (!first["moves"].empty()) h().ok("fit_devices", args);
  std::vector<gp_Pnt> at;
  for (const auto& d : doc::Modeler::devicesIn(h().m.document()))
    if (d.kind == "supply_vent" || d.kind == "exhaust_fan") at.push_back(d.position);
  ASSERT_EQ(at.size(), 3u);
  for (std::size_t i = 0; i < 3; ++i)
    for (std::size_t j = i + 1; j < 3; ++j) EXPECT_GE(at[i].Distance(at[j]), 149) << first["moves"].dump();
}

// Lane codereview16: only the vent asked for is moved; an alarm that this brings within 1.5 m of it is said, not left without a word.
TEST_F(Wallsfirst2, AnAlarmAVentIsSlidTowardsIsTold) {
  const std::string vent = h().ok("place_device", {{"kind", "supply_vent"}, {"position", {0, 2 * P, 2300}}, {"airflow", {1, 0}}, {"note", "100φ"}})["id"];
  const std::string alarm = h().ok("place_device", {{"kind", "smoke_detector"}, {"position", {1000, 2 * P + 1150, 3000}}, {"mount", "ceiling"}, {"note", "煙式"}})["id"];
  const json r = h().ok("fit_devices", {{"ids", {vent}}});
  ASSERT_EQ(r["moves"].size(), 1u) << r.dump().substr(0, 1200);
  ASSERT_GT(r["moves"][0]["to"][1].get<double>(), 2 * P + 30) << r["moves"].dump();
  ASSERT_TRUE(r.contains("left")) << r.dump().substr(0, 1200);
  EXPECT_EQ(r["left"][0]["id"], alarm);
}

// The ventilating areas of the windows whose way of opening says them, kept (they were taken back at the end once).
TEST_F(Wallsfirst2, TheVentilatingAreasAreKept) {
  h().ok("set_site_boundary", {{"points", {{-4000, -6000}, {10000, -6000}, {10000, 10000}, {-4000, 10000}}}, {"source", "架空の測量図"}});
  const json r = h().ok("apply_daylight_factors", {{"ventilation", true}});
  ASSERT_TRUE(r.contains("ventilation")) << r.dump().substr(0, 600);
  EXPECT_GT(r["ventilation"].value("given", 0), 0);
  const std::string all = h().ok("list_openings").dump();
  EXPECT_NE(all.find("ventilation_m2"), std::string::npos);
}

// The application form's items not given, by the key that gives them.
TEST_F(Wallsfirst2, TheFormsItemsNotGivenAreNamedByTheirKeys) {
  const json r = h().ok("check_drawing_set", {{"purpose", "submit"}, {"brief", true}});
  ASSERT_TRUE(r.contains("form_fields_to_give")) << r.dump().substr(0, 600);
  EXPECT_TRUE(r["form_fields_to_give"].contains("form_client_address"));
  EXPECT_FALSE(r["form_fields_to_give"]["form_client_address"]["label"].get<std::string>().empty());
}

TEST(Wallsfirst2Guide, TheOrderFromWallsAloneIsInTheGuide) {
  Use h;
  const std::string guide = h.ok("get_construction_guide", {{"system", "timber"}, {"section", "walls_to_frame"}}).dump();
  for (const char* word : {"壁だけから、成り立つ架構まで", "layout_bearing_walls", "from_model", "opening_alignment", "columns_too_thin"})
    EXPECT_NE(guide.find(word), std::string::npos) << word;
}

// An L of gables: which gable meets the other at the corner is told, with a way that has none.
TEST(Wallsfirst2Guide, TwoGablesCrossingAtTheCornerAreTold) {
  Use h;
  const json outline = {{0, 0}, {10 * P, 0}, {10 * P, 4 * P}, {5 * P, 4 * P}, {5 * P, 8 * P}, {0, 8 * P}};
  const json r = h.ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", 3400}, {"pitch", 4}, {"eave", 450}});
  ASSERT_TRUE(r.contains("gable_ends")) << r.dump().substr(0, 600);
  EXPECT_FALSE(r["gable_ends"]["crossed_corners"].empty());
  ASSERT_TRUE(r["gable_ends"].contains("try")) << r["gable_ends"].dump();
  EXPECT_EQ(r["gable_ends"]["try"]["gable_sides"], json::array({1, 4})) << "the ends of the two wings";
  json again = {{"outline", outline}, {"kind", "gable"}, {"height", 3400}, {"pitch", 4}, {"eave", 450}};
  again.update(r["gable_ends"]["try"]);
  EXPECT_FALSE(h.ok("create_roof", again).value("gable_ends", json::object()).contains("crossed_corners"));
  const json plain = h.ok("create_roof", {{"outline", {{20000, 0}, {25000, 0}, {25000, 5000}, {20000, 5000}}}, {"kind", "hip"}, {"height", 3400}, {"pitch", 4}, {"eave", 450}});
  EXPECT_FALSE(plain.contains("gable_ends"));
}

// さいたま市: the former city confirmed for the 基準風速 is the part of the city too: not asked twice.
TEST(Wallsfirst2Guide, TheFormerCityIsAskedOnce) {
  Use h;
  h.ok("set_project_outline", {{"items", {{"address", "埼玉県さいたま市（架空の敷地）"}, {"region", "jp-11100"}}}});
  EXPECT_NE(h.ok("permit_checks", {{"stage", 1}}).dump().find("旧大宮市・旧与野市の区域：基準風速"), std::string::npos);
  h.ok("set_site_region", {{"former", {{"wind_v0", "大宮市"}}}, {"accept", {"wind_v0"}}});
  bool told = false;
  const json checked = h.ok("permit_checks", {{"stage", 1}});
  for (const json& row : checked.at("rows"))
    if (row["item"].get<std::string>().rfind("市の中の区域", 0) == 0) {
      told = true;
      EXPECT_EQ(row["state"], "自動") << row.dump();
    }
  EXPECT_TRUE(told);
}
