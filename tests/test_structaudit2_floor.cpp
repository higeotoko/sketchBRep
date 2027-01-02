// The third look at the 水平構面, the joints' pull and the N value (docs/lanes/structurecalc.md, structurecalc.md, docs/358): shapes that were
// counted stronger than they are, or left out in silence. Every force and strength here is made up for the test.
#include <gtest/gtest.h>

#include <Bnd_Box.hxx>
#include <algorithm>
#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/ConstructionWall.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/FloorDiaphragm.h"
#include "sbr/doc/JointCheck.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const char* kFake = "計算テストの仮の値";

struct StructAudit2Floor : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  std::string n1 = "1FL", n2 = "2FL";
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  static json wall(const std::string& id, const std::string& floor, const std::string& dir, double x0, double y0, double x1, double y1, const std::string& spec = "plywood_n50_150") {
    return {{"id", id}, {"floor", floor}, {"direction", dir}, {"start", {x0 * M, y0 * M}}, {"end", {x1 * M, y1 * M}}, {"height_mm", 2700}, {"spec", spec}, {"verified", true}};
  }
  // `plan2`: the second floor's plan of the wall calculation (null: not given)
  void walls(const json& list, const json& plan2, double bx, double by) {
    json one = {{"id", "1"}, {"name", n1}, {"area_m2", 30}, {"weight_kn", 60}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true},
                {"plan", {{"x", {0, bx * M}}, {"y", {0, by * M}}}}};
    json two = {{"id", "2"}, {"name", n2}, {"area_m2", 30}, {"weight_kn", 30}, {"wind_x_m2", 15}, {"wind_y_m2", 15}, {"walls_complete", true}};
    if (!plan2.is_null()) two["plan"] = plan2;
    json t = json::parse(construction::wallTables());
    t["version"] = "structaudit2-test-v1";
    t["normative"] = "user";
    t["source"]["name"] = "計算テストの独自表（実の資料ではない）";
    t["entries"]["board5"] = {{"name", "面材（計算テスト 5.0）"}, {"ratio", 5.0}, {"brace", false}, {"conditions", "計算テスト"}};
    const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake},
                                               {"floors", {one, two}}, {"walls", list}, {"table_snapshot", t}}.dump());
    ASSERT_TRUE(set) << set.message();
  }
  // 8 x 6 bays, two storeys, a gable roof, 外壁 round both storeys.
  void house(const json& list, const json& more = json::object()) {
    json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}};
    inputs.update(more);
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    double fl1 = 0, fl2 = 0, eave = 0;
    for (const auto& l : m.levels()) {
      if (l.id == first.at("levels").at("first_fl")) n1 = l.name, fl1 = l.elevation;
      if (l.id == first.at("levels").at("second_fl")) n2 = l.name, fl2 = l.elevation;
      if (l.id == first.at("levels").at("eave_top")) eave = l.elevation;
    }
    ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
    const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    walls(list, json{{"x", {0, 8 * M}}, {"y", {0, 6 * M}}}, 8, 6);
  }
  static json around() {
    json list = json::array();
    for (const std::string f : {"1", "2"}) {
      list.push_back(wall(f + "Y0", f, "Y", 0, 1, 0, 3));
      list.push_back(wall(f + "Y8", f, "Y", 8, 1, 8, 3));
      list.push_back(wall(f + "X0", f, "X", 1, 0, 3, 0));
      list.push_back(wall(f + "X6", f, "X", 1, 6, 3, 6));
    }
    return list;
  }
  json line(const std::string& storey, const char* dir, double at, double k, double w) const {
    return {{"storey", storey}, {"direction", dir}, {"at_mm", at * M}, {"k_kn", k}, {"w_kn", w}, {"source", kFake}};
  }
  static json dir(const json& r, std::size_t storey, const char* d) { return r.at("storeys").at(storey).at("directions").at(std::string(d) == "X" ? 0 : 1); }

  // A frame of 4 x 2 bays without 外壁, for the N value.
  void frame(const json& braces) {
    const auto made = m.generateFrame(json{{"inputs", {{"x_bays", 4}, {"y_bays", 2}, {"braces", braces}}}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  json nColumn(const std::string& floor, double x, double y) {
    const json r = json::parse(*construction::columnNValues(m.document()));
    for (const auto& c : r.at("columns"))
      if (c.at("floor") == floor && std::hypot(c.at("at")[0].get<double>() - x * M, c.at("at")[1].get<double>() - y * M) < 1) return c;
    ADD_FAILURE() << floor << " " << x << "," << y << " " << r.dump().substr(0, 2000);
    return json();
  }
  json nPart(const std::string& leftSpec, const std::string& rightSpec) {
    walls(json::array({wall("l", "2", "X", 1, 0, 2, 0, leftSpec), wall("r", "2", "X", 2, 0, 3, 0, rightSpec)}), json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
    return nColumn(n2, 2, 0).at("directions").at("X");
  }
};
}  // namespace

namespace {
json bay0(const json& r, std::size_t storey, const char* d) { return StructAudit2Floor::dir(r, storey, d).at("bays").at(0); }
bool says(const json& list, const std::string& text) { return list.dump().find(text) != std::string::npos; }
}  // namespace

// ---- a 耐力壁 whose end stands on no column: its pull was in no column, and the chapter said nothing
TEST_F(StructAudit2Floor, AWallsEndWithNoColumnIsTold) {
  frame(json::array());
  walls(json::array({wall("a", "2", "X", 0, 0, 1.4, 0, "board5")}), json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
  for (const std::string& storey : {n2, n1}) {  // the nearest column there and the one the pull would come down to
    const json c = nColumn(storey, 1, 0);
    EXPECT_NE(c.value("status", std::string()), "evaluated") << c.dump();
    EXPECT_TRUE(says(c.at("reasons"), "柱がありません")) << c.dump();
  }
  const json r = ok("column_joint_checks");
  EXPECT_TRUE(says(r.at("missing"), "壁「a」の端")) << r.at("missing").dump();
  EXPECT_EQ(r.at("status"), "partial");
  bool seen = false;
  for (const auto& c : r.at("columns"))
    if (std::hypot(c.at("at")[0].get<double>() - M, c.at("at")[1].get<double>()) < 1) {
      seen = true;
      EXPECT_FALSE(c.at("blocked").empty()) << c.dump();
    }
  EXPECT_TRUE(seen);
}
TEST_F(StructAudit2Floor, AWallBesideTheColumnsLineIsTold) {
  frame(json::array());
  walls(json::array({wall("a", "2", "X", 0, 30 / M, 1, 30 / M, "board5")}), json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
  const json r = ok("column_joint_checks");
  EXPECT_TRUE(says(r.at("missing"), "いちばん近い柱まで 30 mm")) << r.at("missing").dump();
  EXPECT_NE(nColumn(n2, 0, 0).value("status", std::string()), "evaluated");
}
TEST_F(StructAudit2Floor, AWallBetweenItsColumnsIsAsBefore) {
  frame(json::array());
  walls(json::array({wall("a", "2", "X", 0, 0, 2, 0, "board5")}), json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
  EXPECT_FALSE(says(ok("column_joint_checks").at("missing"), "柱がありません"));
  EXPECT_NEAR(nColumn(n2, 0, 0).at("N").get<double>(), 5.0 * 0.8 - 0.4, 1e-9);
}

// ---- one wall, two bays, a 筋かい in each: not a たすき掛け; each has its whole bay
TEST_F(StructAudit2Floor, TwoBracesInTwoBaysAreNoCross) {
  frame(json::array({{{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}, {{"storey", 2}, {"from", {2, 0}}, {"to", {1, 0}}}}));
  walls(json::array({wall("v", "2", "X", 0, 0, 2, 0, "brace_45x90")}), json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
  JointCheckSources port;
  port.walls["v"] = {2.0 * 1.96, 2.0 * 1.96, 2.0 * 1.96, 2.0 * 1.96};  // the wall's mean of the two ways
  port.source = kFake;
  const json r = json::parse(columnJointChecks(m.document(), port));
  ASSERT_EQ(r.at("braces").size(), 2u);
  for (const auto& b : r.at("braces")) {
    EXPECT_EQ(b.at("cross"), false) << b.dump();
    EXPECT_NEAR(b.at("tension_kn_m").get<double>(), 1.5 * 1.96, 1e-9) << b.dump();  // was 1.96, the half of the wall's
    EXPECT_NEAR(b.at("compression_kn_m").get<double>(), 2.5 * 1.96, 1e-9);
  }
}
TEST_F(StructAudit2Floor, TwoBracesTheSameWayTakeTheWallsOwnValues) {
  frame(json::array({{{"storey", 2}, {"from", {0, 0}}, {"to", {1, 0}}}, {{"storey", 2}, {"from", {1, 0}}, {"to", {2, 0}}}}));
  walls(json::array({wall("v", "2", "X", 0, 0, 2, 0, "brace_45x90")}), json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
  JointCheckSources port;
  port.walls["v"] = {3.0, 5.0, 3.0, 5.0};
  port.source = kFake;
  const json r = json::parse(columnJointChecks(m.document(), port));
  ASSERT_EQ(r.at("braces").size(), 2u);
  for (const auto& b : r.at("braces")) EXPECT_NEAR(b.at("tension_kn_m").get<double>(), 3.0, 1e-9) << b.dump();  // was 1.5
}

// ---- the frame's boards are whole, the floor tool's slab has a notch (4 x 3 bays at the south): no floor there
TEST_F(StructAudit2Floor, AnOpeningInTheSlabUnderWholeBoardsIsAnOpening) {
  house(around());
  const double whole = bay0(ok("floor_diaphragm"), 0, "Y").at("depth_m").get<double>();
  double fl2 = 0;
  for (const auto& l : m.levels())
    if (l.name == n2) fl2 = l.elevation;
  ok("create_slab", {{"outline", json::array({{0, 0}, {2 * M, 0}, {2 * M, 3 * M}, {6 * M, 3 * M}, {6 * M, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"thickness", 28}, {"top", fl2}});
  const json r = ok("floor_diaphragm");
  const double left = bay0(r, 0, "Y").at("depth_m").get<double>();
  EXPECT_GT(whole, 5.2);
  EXPECT_NEAR(left, 2.73, 0.2) << r.dump().substr(0, 2000);
  EXPECT_TRUE(says(r.at("notes"), "床の道具の床が開いている所")) << r.at("notes").dump();
}

// ---- 「仕様の違う所」 is a part of the floor there is: not beyond the house, not over a 吹抜け
TEST_F(StructAudit2Floor, APartMadeOtherwiseAddsNoFloor) {
  house(around());
  ok("set_floor_diaphragm", {{"surfaces", {{"floor:" + n2, {{"row", "f5"}}}}}});
  const json whole = bay0(ok("floor_diaphragm"), 0, "Y");
  const json wide = {{"storey", n1}, {"rect", {-1000, -1000, 8 * M + 1000, 6 * M + 1000}}, {"row", "f5"}};
  json r = ok("set_floor_diaphragm", {{"areas", json::array({wide})}});
  EXPECT_NEAR(bay0(r, 0, "Y").at("depth_m").get<double>(), whole.at("depth_m").get<double>(), 0.01);
  EXPECT_NEAR(bay0(r, 0, "Y").at("qa_kn").get<double>(), whole.at("qa_kn").get<double>(), 0.1);
  EXPECT_TRUE(says(r.at("notes"), "0 と数えています"));
  // and a 吹抜け told after it stays one
  r = ok("set_floor_diaphragm", {{"areas", json::array({wide, {{"storey", n1}, {"rect", {2 * M, -200, 6 * M, 3 * M}}, {"void", true}}})}});
  EXPECT_NEAR(bay0(r, 0, "Y").at("depth_m").get<double>(), 2.73, 0.13);
}
TEST_F(StructAudit2Floor, APartMadeOtherwiseDoesNotFillTheOpeningOfTheFrame) {
  house(around(), {{"floor_openings", json::array({{{"storey", 2}, {"x", {2, 6}}, {"y", {2, 5}}}})}});
  const double open = bay0(ok("floor_diaphragm"), 0, "Y").at("depth_m").get<double>();
  EXPECT_LT(open, 3.2);
  const json r = ok("set_floor_diaphragm", {{"areas", json::array({{{"storey", n1}, {"rect", {0, 0, 8 * M, 6 * M}}, {"row", "f5"}}})}});
  EXPECT_NEAR(bay0(r, 0, "Y").at("depth_m").get<double>(), open, 0.01);
}

// ---- two roofs over each other: one strength, not the sum
TEST_F(StructAudit2Floor, SurfacesOverEachOtherCountOnce) {
  house(around());
  const auto rows = [&](const json& r) {
    json all = json::object();
    for (const auto& f : r.at("storeys").at(1).at("surfaces")) all[f.at("key").get<std::string>()] = {{"kn_m", 2.0}, {"source", kFake}};
    return all;
  };
  json r = ok("set_floor_diaphragm", {{"surfaces", rows(ok("floor_diaphragm"))}});
  const double one = bay0(r, 1, "Y").at("qa_kn").get<double>();
  double eave = 0;
  for (const auto& l : m.levels()) eave = std::max(eave, l.elevation);
  ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  r = ok("set_floor_diaphragm", {{"surfaces", rows(ok("floor_diaphragm"))}});
  ASSERT_EQ(r.at("storeys").at(1).at("surfaces").size(), 2u);
  EXPECT_NEAR(bay0(r, 1, "Y").at("qa_kn").get<double>(), one, 0.05);  // was twice
}

// ---- a 下屋 roof bearing 250 mm over the second floor, beside the second storey: the first storey's plane
TEST_F(StructAudit2Floor, ALowerRoofBearingOverTheFloorIsTheLowerStoreys) {
  const json first = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 8}, {"storeys", 2}, {"second_floor", {{"x", {0, 8}}, {"y", {0, 6}}}}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl1 = 0, fl2 = 0, eave = 0;
  for (const auto& l : m.levels()) {
    if (l.id == first.at("levels").at("first_fl")) fl1 = l.elevation;
    if (l.id == first.at("levels").at("second_fl")) fl2 = l.elevation;
    if (l.id == first.at("levels").at("eave_top")) eave = l.elevation;
  }
  ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
  ok("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 8 * M}, {0, 8 * M}, {0, 0}})}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
  ok("create_wall", {{"points", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}})}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
  const std::size_t before = ok("floor_diaphragm").at("storeys").at(1).at("surfaces").size();
  ok("create_roof", {{"outline", json::array({{0, 6 * M}, {8 * M, 6 * M}, {8 * M, 8 * M}, {0, 8 * M}})}, {"kind", "shed"}, {"height", fl2 + 250}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}, {"fall", {0, 1}}, {"wall_sides", json::array({0})}});
  const json r = ok("floor_diaphragm");
  EXPECT_EQ(r.at("storeys").at(1).at("surfaces").size(), before) << r.at("storeys").at(1).at("surfaces").dump();
  bool roof = false;
  for (const auto& f : r.at("storeys").at(0).at("surfaces")) roof = roof || f.at("kind") == "roof";
  EXPECT_TRUE(roof);
}

// ---- an opening told in strips each narrower than a beam (as a round one's edge is): together it is an opening
TEST_F(StructAudit2Floor, NarrowStripsSideBySideAreAPlaceOfTheFloor) {
  house(around());
  json strips = json::array();
  for (int i = 0; i < 8; ++i)
    strips.push_back({{"storey", n1}, {"rect", {2 * M + 100 * i, -200, 2 * M + 100 * (i + 1), 4 * M}}, {"void", true}});
  const json r = ok("set_floor_diaphragm", {{"areas", strips}});
  EXPECT_NEAR(bay0(r, 0, "Y").at("depth_m").get<double>(), 1.82, 0.13);  // was the whole depth
}

// ---- a part told where the model has no floor at all is the person's word: counted, and told to be looked at
TEST_F(StructAudit2Floor, APartToldInTheOpeningItselfIsCountedAndTold) {
  house(around(), {{"floor_openings", json::array({{{"storey", 2}, {"x", {2, 6}}, {"y", {2, 5}}}})}});
  const json r = ok("set_floor_diaphragm", {{"areas", json::array({{{"storey", n1}, {"rect", {2 * M, 2 * M, 6 * M, 5 * M}}, {"kn_m", 1}, {"source", kFake}}})}});
  EXPECT_GT(bay0(r, 0, "Y").at("depth_m").get<double>(), 5);
  EXPECT_TRUE(says(r.at("notes"), "本当に床があるか")) << r.at("notes").dump();
}
