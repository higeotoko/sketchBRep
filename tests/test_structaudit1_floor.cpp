// The second look at the 水平構面, the joints' pull and the N value (docs/lanes/structurecalc.md, structurecalc.md, docs/358): what read on the
// unsafe side, and hand calculations of our own numbers. Every force and strength here is made up for the test.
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

struct StructAudit1Floor : testing::Test {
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
    t["version"] = "structaudit1-test-v1";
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

// ---- the beam over a pressed brace: the capacity of the brace pressed (倍率 ＋ the ± of 表3-14), not the mean one
TEST_F(StructAudit1Floor, TheBeamOverABraceIsPulledByThePressedBrace) {
  json list = around();
  list.push_back(wall("BR", "1", "X", 0, 0, 1, 0, "brace_45x90"));
  house(list, {{"braces", json::array({{{"storey", 1}, {"from", {1, 0}}, {"to", {0, 0}}}})}});
  const json r = ok("set_floor_diaphragm", {{"joints", {{"end", {{"ta_kn", 4}, {"source", kFake}}}}}, {"brace_plate", "post_only"}});
  ASSERT_EQ(r.at("brace_tops").size(), 1u);
  const json top = r.at("brace_tops")[0];
  EXPECT_NEAR(top.at("t_kn").get<double>(), 2.5 * 1.96 * 0.91, 1e-6) << top.dump();  // 4.459, not 3.567
  EXPECT_EQ(top.at("status"), "over");
}
// たすき掛け: one pressed and one pulled, its 倍率 is both already.
TEST_F(StructAudit1Floor, ACrossOfBracesHasBothInItsRatio) {
  json list = around();
  list.push_back(wall("BR", "1", "X", 0, 0, 1, 0, "brace_45x90_cross"));
  const json tables = json::parse(construction::wallTables());
  std::string spec;
  for (const auto& [key, e] : tables.at("entries").items())
    if (e.value("brace", false) && e.contains("ratio") && e.at("ratio") == 4.0) spec = key;
  ASSERT_FALSE(spec.empty());
  list.back()["spec"] = spec;
  house(list, {{"braces", json::array({{{"storey", 1}, {"from", {1, 0}}, {"to", {0, 0}}}, {{"storey", 1}, {"from", {0, 0}}, {"to", {1, 0}}}})}});
  const json r = ok("set_floor_diaphragm", {{"joints", {{"end", {{"ta_kn", 8}, {"source", kFake}}}}}, {"brace_plate", "post_only"}});
  ASSERT_GE(r.at("brace_tops").size(), 1u);
  for (const auto& top : r.at("brace_tops")) EXPECT_NEAR(top.at("t_kn").get<double>(), 4.0 * 1.96 * 0.91, 1e-6) << top.dump();
}

// ---- lines the calculation before keeps apart (50 mm) are one line here: both shares hold
TEST_F(StructAudit1Floor, SharesOfLinesSideBySideAddUp) {
  house(around());
  std::vector<DiaphragmLineForce> given = {{n2, "X", 0, 6.0, 4.0, "別の計算"}, {n2, "X", 50, 3.0, 2.0, "別の計算"}, {n2, "X", 6 * M, 9.0, 6.0, "別の計算"}};
  json r = json::parse(floorDiaphragmReport(m.document(), given));
  json bay = dir(r, 1, "X").at("bays").at(0);
  EXPECT_NEAR(bay.at("cases").at("k").at("q0_kn").get<double>(), 9, 1e-6) << bay.dump();
  EXPECT_NEAR(bay.at("cases").at("k").at("q1_kn").get<double>(), -9, 1e-6);
  EXPECT_NEAR(bay.at("cases").at("w").at("q0_kn").get<double>(), 6, 1e-6);
  given[1].kKn.reset();  // one of them not known: the line is not
  r = json::parse(floorDiaphragmReport(m.document(), given));
  EXPECT_TRUE(dir(r, 1, "X").at("bays").at(0).at("cases").at("k").is_null());
}

// ---- 0 kN on every line is an input not filled, not 「以内」
TEST_F(StructAudit1Floor, NoForceAtAllIsNotWithin) {
  house(around());
  json r = ok("set_floor_diaphragm", {{"lines", json::array({line(n2, "X", 0, 0, 0), line(n2, "X", 6, 0, 0)})}});
  json roof = json::object();
  for (const auto& f : r.at("storeys").at(1).at("surfaces")) roof[f.at("key").get<std::string>()] = {{"row", "roof_ply"}};
  r = ok("set_floor_diaphragm", {{"surfaces", roof}});
  const json x = dir(r, 1, "X");
  EXPECT_EQ(x.at("status"), "not_evaluated") << x.dump();
  for (const auto& b : x.at("bays")) EXPECT_EQ(b.at("status"), "not_evaluated");
  EXPECT_NE(r.at("missing").dump().find("0 kN"), std::string::npos);
}

// ---- the joint's depth is the bay's least, also where a weaker make elsewhere governs the shear
TEST_F(StructAudit1Floor, TheJointsDepthIsTheLeastOfTheBay) {
  house(around());
  json forces = json::array();
  for (const auto& [storey, k] : std::vector<std::pair<std::string, double>>{{n1, 20.0}, {n2, 8.0}})
    for (const double at : {0.0, 8.0}) forces.push_back(line(storey, "Y", at, k, k));
  // a hole 4 bays deep at X 2..4 (left 2 bays deep, strong) and a weak strip over the whole depth at X 5..7
  const json r = ok("set_floor_diaphragm",
                    {{"lines", forces}, {"surfaces", {{"floor:" + n2, {{"row", "f5"}}}}},
                     {"areas", json::array({{{"storey", n1}, {"rect", {2 * M, -200, 4 * M, 4 * M}}, {"void", true}},
                                            {{"storey", n1}, {"rect", {5 * M, -200, 7 * M, 6 * M + 200}}, {"kn_m", 0.5}, {"source", kFake}}})}});
  const json bay = dir(r, 0, "Y").at("bays").at(0);
  EXPECT_GT(bay.at("depth_m").get<double>(), 5) << bay.dump();  // the shear's place: the weak strip
  bool seen = false;
  for (const auto& j : r.at("joints"))
    if (j.at("storey") == n1 && j.at("direction") == "Y") {
      seen = true;
      EXPECT_NEAR(j.at("depth_m").get<double>(), 1.82, 0.13) << j.dump();
    }
  EXPECT_TRUE(seen);
}

// ---- the plane as a beam, our own numbers (worked out by a script apart): an upper line off the lower ones, a part held at one end
TEST_F(StructAudit1Floor, TheBeamWithAnUpperLineOffAndACantilever) {
  // lines 0 (above only) / 1.82 / 6.37 / 9.1 m; below 0, 30, 12, 24; above 7, 0, 16, 5; areas 10, 28, 18 → the load 38
  const DiaphragmBeam b = diaphragmBeam({{0, 0, 7}, {1.82, 30, 0}, {6.37, 12, 16}, {9.1, 24, 5}}, {10, 28, 18});
  ASSERT_EQ(b.bays.size(), 3u);
  EXPECT_NEAR(b.loadKn, 38, 1e-9);
  EXPECT_NEAR(b.bays[0].q0, -7, 1e-9);
  EXPECT_NEAR(b.bays[0].q1, -13.785714286, 1e-8);
  EXPECT_NEAR(b.bays[1].q0, 16.214285714, 1e-8);
  EXPECT_NEAR(b.bays[1].q1, -2.785714286, 1e-8);
  EXPECT_NEAR(b.bays[2].q0, -6.785714286, 1e-8);
  EXPECT_NEAR(b.bays[2].q1, -19, 1e-8);
  EXPECT_NEAR(b.momentAt(1.82), -14.2025, 1e-6);
  EXPECT_NEAR(b.momentAt(6.37), 28.12875, 1e-6);
  EXPECT_NEAR(b.torsionKnm, -23.5625, 1e-6);
}

// ---- N: the push the other way round. Brace 45×90 with its top on the column at the left (2.0), 面材 at the right.
// Toward +: right 5.0 − left pulled 1.5 = 3.5; the way of the makers' sum gives |2.0 + 0.5 − 5.0| = 2.5.
TEST_F(StructAudit1Floor, NValueTakesThePushThatPullsTheBrace) {
  frame(json::array({{{"storey", 2}, {"from", {1, 0}}, {"to", {2, 0}}}}));
  json x = nPart("brace_45x90", "board5");
  EXPECT_EQ(x.at("brace_left"), "柱頭に筋かい") << x.dump();
  EXPECT_NEAR(x.at("A1").get<double>(), 3.5, 1e-9) << x.dump();
  EXPECT_NEAR(x.at("N").get<double>(), 3.5 * 0.5 - 0.6, 1e-9);
  // 2.5 against 2.0: the sum cancels to 0, the pull is 1.0
  x = nPart("brace_45x90", "plywood_n50_150");
  EXPECT_NEAR(x.at("A1").get<double>(), 1.0, 1e-9) << x.dump();
}
TEST_F(StructAudit1Floor, NValueTakesThePushThatPullsTheBraceMirrored) {
  frame(json::array({{{"storey", 2}, {"from", {3, 0}}, {"to", {2, 0}}}}));
  const json x = nPart("board5", "brace_45x90");
  EXPECT_EQ(x.at("brace_right"), "柱頭に筋かい") << x.dump();
  EXPECT_NEAR(x.at("A1").get<double>(), 3.5, 1e-9) << x.dump();
}

// ---- N: the second storey's plan not given. Its walls stand on the column: A2 counts all the same.
TEST_F(StructAudit1Floor, NValueNeverLeavesTheStoreyAboveOutInSilence) {
  const json list = json::array({wall("a", "1", "X", 0, 0, 1, 0), wall("b", "2", "X", 0, 0, 1, 0), wall("c", "1", "X", 2, 0, 3, 0)});
  frame(json::array());
  walls(list, json{{"x", {0, 4 * M}}, {"y", {0, 2 * M}}}, 4, 2);
  const json with = nColumn(n1, 0, 0);
  EXPECT_NEAR(with.at("N").get<double>(), 2.5 * 0.8 * 2 - 1.0, 1e-9);  // 3.0
  walls(list, json(), 4, 2);
  const json corner = nColumn(n1, 0, 0), middle = nColumn(n1, 2, 0);
  EXPECT_NE(corner.value("status", std::string()), "evaluated") << corner.dump();  // was 2.5·0.8 − 0.4 = 1.6
  EXPECT_NE(middle.value("status", std::string()), "evaluated") << middle.dump();  // is a storey over it? not told
  // (lane structbase2: the frame's second-storey column over it tells the storey now; what is left is the plan for the 出隅)
  EXPECT_EQ(middle.at("second_floor_above"), json(true)) << middle.dump();
  EXPECT_NE(middle.at("reasons").dump().find("plan"), std::string::npos) << middle.dump();
}
// The second storey is an L inside its rectangle: over the notch there is no second storey, so the load of one roof only (L 0.6).
TEST_F(StructAudit1Floor, NValueUnderTheNotchOfTheSecondStorey) {
  const json ring1 = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
  const json ring2 = json::array({{0, 0}, {8 * M, 0}, {8 * M, 3 * M}, {4 * M, 3 * M}, {4 * M, 6 * M}, {0, 6 * M}, {0, 0}});
  const json first = ok("generate_frame", {{"inputs", {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  double fl1 = 0, fl2 = 0;
  for (const auto& l : m.levels()) {
    if (l.id == first.at("levels").at("first_fl")) fl1 = l.elevation;
    if (l.id == first.at("levels").at("second_fl")) fl2 = l.elevation;
  }
  ok("create_wall", {{"points", ring1}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
  ok("create_wall", {{"points", ring2}, {"type", "exterior_lath_mortar"}, {"height", 2700}, {"base", fl2}});
  walls(json::array({wall("n", "1", "X", 6, 6, 7, 6), wall("s", "1", "X", 2, 0, 3, 0), wall("u", "2", "X", 2, 0, 3, 0)}), json{{"x", {0, 8 * M}}, {"y", {0, 6 * M}}}, 8, 6);
  const json notch = nColumn(n1, 6, 6);
  EXPECT_EQ(notch.at("second_floor_above"), false) << notch.dump();
  EXPECT_NEAR(notch.at("N").get<double>(), 2.5 * 0.5 - 0.6, 1e-9);  // was 2.5·0.5 − 1.6: (い)
  EXPECT_EQ(nColumn(n1, 2, 0).at("second_floor_above"), true);
}

// ---- values that look like another unit are refused (they would make the pull vanish)
TEST_F(StructAudit1Floor, ValuesOfAnotherUnitAreRefused) {
  EXPECT_FALSE(jointCheckText(m.document(), json{{"unit_shear", {{"kn_m", 0.0196}, {"source", kFake}}}}.dump()));       // per cm
  EXPECT_FALSE(jointCheckText(m.document(), json{{"axial", {{"role:column", {{"n_kn", 3340}, {"source", kFake}}}}}}.dump()));  // N
  EXPECT_FALSE(jointCheckText(m.document(), json{{"storey_ratio", {{"1", {{"X", 88}, {"source", kFake}}}}}}.dump()));   // %
  EXPECT_TRUE(jointCheckText(m.document(), json{{"unit_shear", {{"kn_m", 1.96}, {"source", kFake}}}, {"axial", {{"role:column", {{"n_kn", 33.4}, {"source", kFake}}}}}}.dump()));
}

// ---- the pull by hand (a script apart): 45×90 筋かい at the left with its top here, 面材 at the right, a storey over it, α 0.7, Nw
TEST_F(StructAudit1Floor, ThePullOfAColumnByHand) {
  std::vector<PullColumn> c(2);
  c[0].storey = 1, c[1].storey = 2;
  c[0].dir[0] = PullDirection{{1.5 * 1.96, 2.5 * 1.96}, {2.5 * 1.96, 2.5 * 1.96}, 2.85};
  c[1].dir[0] = PullDirection{{0, 0}, {2.0 * 1.96, 1.0 * 1.96}, 2.75};
  c[1].corner = true;
  const std::map<int, double> alpha[2]{{{2, 0.7}}, {}};
  const auto cases = pullCases(c, pullPaths(c), 0, {}, alpha);
  ASSERT_EQ(cases.size(), 2u);
  EXPECT_NEAR(cases[0].footKn, 8.8298, 1e-9);   // 1.96·2.85·0.5 + 3.92·2.75·0.8·0.7
  EXPECT_NEAR(cases[1].footKn, -3.0184, 1e-9);  // 0 − 1.96·2.75·0.8·0.7
}

// ---- N: a second-storey column with no first-storey column under it: its pull is in no column's N, and that is said
TEST_F(StructAudit1Floor, TheSecondStoreyColumnOverNoneIsTold) {
  house(json::array({wall("u", "2", "X", 2, 0, 3, 0, "board5")}));
  EXPECT_FALSE(nColumn(n2, 2, 0).contains("upper_only_note"));
  json gone = json::array();
  for (const auto& o : m.document().objects()) {
    const auto kind = o.attributes.find("kind");
    if (kind == o.attributes.end() || kind->second != "column") continue;
    double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0;
    m.document().worldBounds(o).Get(x0, y0, z0, x1, y1, z1);
    if (std::abs((x0 + x1) / 2 - 2 * M) < 5 && std::abs((y0 + y1) / 2) < 5 && z1 < 4000) gone.push_back(o.id);
  }
  ASSERT_EQ(gone.size(), 1u);
  ok("delete", {{"ids", gone}});
  EXPECT_TRUE(nColumn(n2, 2, 0).contains("upper_only_note")) << nColumn(n2, 2, 0);
}
