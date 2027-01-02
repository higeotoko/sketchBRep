// Lane floor1 (docs/lanes/structurecalc.md): the 水平構面 (floors, roofs, 火打) and the pull in the joints of the 横架材. The beam's
// numbers are worked out by hand here; the house is made for this test (8 x 6 bays of 910, two storeys, a gable roof).
// Every force and strength no notice gives is 「計算テストの仮の値」.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <nlohmann/json.hpp>
#include <string>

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

struct Floor1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  double fl1 = 0, fl2 = 0, eave = 0;
  json extraWalls = json::array();
  std::string n1 = "1FL", n2 = "2FL";  // the levels' names in the model
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  double level(const json& frame, const char* key) const {
    const std::string id = frame.at("levels").at(key);
    for (const auto& l : m.levels())
      if (l.id == id) return l.elevation;
    return 0;
  }
  static json wall(const std::string& id, const std::string& floor, const std::string& dir, double x0, double y0, double x1, double y1, const char* spec = "plywood_n50_150") {
    return {{"id", id}, {"floor", floor}, {"direction", dir}, {"start", {x0 * M, y0 * M}}, {"end", {x1 * M, y1 * M}}, {"height_mm", 2700}, {"spec", spec}, {"verified", true}};
  }
  // `hole`: the second floor open over these bays {x0, x1, y0, y1}.
  void house(const json& hole = json(), const json& more = json::object()) {
    json inputs = {{"x_bays", 8}, {"y_bays", 6}, {"storeys", 2}};
    if (!hole.is_null()) inputs["floor_openings"] = json::array({{{"storey", 2}, {"x", {hole[0], hole[1]}}, {"y", {hole[2], hole[3]}}}});
    inputs.update(more);
    const json first = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    fl1 = level(first, "first_fl"), fl2 = level(first, "second_fl"), eave = level(first, "eave_top");
    for (const auto& l : m.levels()) {
      if (l.id == first.at("levels").at("first_fl")) n1 = l.name;
      if (l.id == first.at("levels").at("second_fl")) n2 = l.name;
    }
    ok("create_roof", {{"outline", json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}})}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}});
    const json ring = json::array({{0, 0}, {8 * M, 0}, {8 * M, 6 * M}, {0, 6 * M}, {0, 0}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", fl2 - fl1}, {"base", fl1}});
    ok("create_wall", {{"points", ring}, {"type", "exterior_lath_mortar"}, {"height", eave - fl2}, {"base", fl2}});
    ok("generate_frame", {{"replace", first.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
    // The upper storey's wall in the middle, drawn: a bearing wall with no wall drawn at it is not counted (lane wallmove1).
    ok("create_wall", {{"points", {{4 * M, 0}, {4 * M, 6 * M}}}, {"thickness", 120}, {"height", eave - fl2}, {"base", fl2}});
    // Y walls on X = 0, 8 on both storeys and on X = 4 above only; X walls on Y = 0, 6 of both.
    json walls = json::array();
    for (const std::string f : {"1", "2"}) {
      walls.push_back(wall(f + "Y0", f, "Y", 0, 1, 0, 3));
      walls.push_back(wall(f + "Y8", f, "Y", 8, 1, 8, 3));
      walls.push_back(wall(f + "X0", f, "X", 1, 0, 3, 0));
      walls.push_back(wall(f + "X6", f, "X", 1, 6, 3, 6));
    }
    walls.push_back(wall("2Y4", "2", "Y", 4, 1, 4, 2));
    walls.insert(walls.end(), extraWalls.begin(), extraWalls.end());
    ok("set_wall_calculation", {{"inputs", {{"height_m", 7}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", kFake},
                                            {"floors", json::array({{{"id", "1"}, {"name", n1}, {"wind_x_m2", 30}, {"wind_y_m2", 30}, {"walls_complete", true}},
                                                                    {{"id", "2"}, {"name", n2}, {"wind_x_m2", 15}, {"wind_y_m2", 15}, {"walls_complete", true}}})},
                                            {"walls", walls}}}});
  }
  json line(const std::string& storey, const char* dir, double at, double k, double w) const {
    return {{"storey", storey}, {"direction", dir}, {"at_mm", at * M}, {"k_kn", k}, {"w_kn", w}, {"source", kFake}};
  }
  std::string roofKey(const json& r) const {
    for (const auto& s : r.at("storeys"))
      for (const auto& f : s.at("surfaces"))
        if (f.at("kind") == "roof") return f.at("key");
    return {};
  }
  json forces() {
    return ok("set_floor_diaphragm", {{"lines", json::array({line(n1, "Y", 0, 20, 15), line(n1, "Y", 8, 20, 15), line(n1, "X", 0, 20, 10), line(n1, "X", 6, 20, 10),
                                                             line(n2, "Y", 0, 4, 3), line(n2, "Y", 4, 8, 6), line(n2, "Y", 8, 4, 3), line(n2, "X", 0, 8, 4), line(n2, "X", 6, 8, 4)})}});
  }
  json specs(const json& r) {
    return ok("set_floor_diaphragm", {{"surfaces", {{"floor:" + n2, {{"row", "f5"}}}, {roofKey(r), {{"row", "roof_ply"}}}}},
                                      {"joints", {{"splice", {{"ta_kn", 10}, {"source", kFake}}}, {"end", {{"ta_kn", 8}, {"source", kFake}}}}}});
  }
  static json dir(const json& r, std::size_t storey, const char* d) { return r.at("storeys").at(storey).at("directions").at(std::string(d) == "X" ? 0 : 1); }
};
}  // namespace

// Three lines at 0, 4, 10 m; below 9, 0, 11 kN and above 2, 6, 0: the load 12 spread 4 : 6 by area.
// Q: 7 → 7−4.8 = 2.2 | 2.2−6 = −3.8 → −3.8−7.2 = −11, and the last line's 11 closes it.
// M: (7+2.2)/2·4 = 18.4; + (−3.8−11)/2·6 = −44.4 → −26. The triangle takes −26·x/10: at 4 m 18.4 + 10.4 = 28.8.
TEST_F(Floor1, TheBeamByHand) {
  const DiaphragmBeam b = diaphragmBeam({{0, 9, 2}, {4, 0, 6}, {10, 11, 0}}, {40, 60});
  ASSERT_EQ(b.bays.size(), 2u);
  EXPECT_NEAR(b.loadKn, 12, 1e-12);
  EXPECT_NEAR(b.bays[0].q0, 7, 1e-12);
  EXPECT_NEAR(b.bays[0].q1, 2.2, 1e-12);
  EXPECT_NEAR(b.bays[1].q0, -3.8, 1e-12);
  EXPECT_NEAR(b.bays[1].q1, -11, 1e-12);
  EXPECT_NEAR(b.torsionKnm, -26, 1e-12);
  EXPECT_NEAR(b.bays[0].m1, 28.8, 1e-12);
  EXPECT_NEAR(b.bays[1].m1, 0, 1e-12);
  EXPECT_NEAR(b.momentAt(4), 28.8, 1e-12);
  EXPECT_NEAR(b.momentAt(0), 0, 1e-12);
  // At 2 m: raw 7·2 − 1.2·2²/2 = 11.6, less −26·2/10.
  EXPECT_NEAR(b.momentAt(2), 16.8, 1e-12);
  EXPECT_NEAR(b.momentAt(11), 0, 1e-12);
  // The simple beam: wL/2 and wL²/8 (w = 5 kN/m, L = 8 m).
  const DiaphragmBeam s = diaphragmBeam({{0, 20, 0}, {8, 20, 0}}, {});
  EXPECT_NEAR(s.bays[0].q0, 20, 1e-12);
  EXPECT_NEAR(s.bays[0].q1, -20, 1e-12);
  EXPECT_NEAR(s.momentAt(4), 5.0 * 64 / 8, 1e-12);
  EXPECT_TRUE(diaphragmBeam({{0, 5, 0}}, {}).bays.empty());
}

TEST_F(Floor1, TheNoticesRows) {
  EXPECT_DOUBLE_EQ(floorBraceMultiplier(2.5, 105), 0.5);
  EXPECT_DOUBLE_EQ(floorBraceMultiplier(3.3, 105), 0.3);
  EXPECT_DOUBLE_EQ(floorBraceMultiplier(5.0, 150), 0.15 * 1.2);
  EXPECT_DOUBLE_EQ(floorBraceMultiplier(4.9, 240), 0.15 * 1.6);
  EXPECT_DOUBLE_EQ(floorBraceMultiplier(5.1, 240), 0);
  EXPECT_DOUBLE_EQ(floorBraceMultiplier(2.0, 100), 0);
  EXPECT_NEAR(braceFrictionFactor(2000, 1000, 0.3), 0.4, 1e-12);
  EXPECT_DOUBLE_EQ(braceFrictionFactor(2700, 455, 0.4), 0);
}

// Nothing given: no number is made up, each lack is named.
TEST_F(Floor1, WhatIsNotGivenIsNamed) {
  EXPECT_EQ(ok("floor_diaphragm").at("status"), "not_evaluated");
  house();
  json r = ok("floor_diaphragm");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  const std::string lack = r.at("missing").dump();
  EXPECT_NE(lack.find("2FL の床 の仕様"), std::string::npos) << lack;
  EXPECT_NE(lack.find("負担せん断力"), std::string::npos) << lack;
  for (const auto& s : r.at("storeys"))
    for (const auto& d : s.at("directions"))
      for (const auto& b : d.at("bays")) EXPECT_EQ(b.at("status"), "not_evaluated");
  // The forces of the earthquake alone: the wind's stays 未評価 and so does the bay.
  r = forces();
  const std::string roof = roofKey(r);
  ok("set_floor_diaphragm", {{"lines", nullptr}});
  r = ok("set_floor_diaphragm", {{"lines", json::array({{{"storey", n2}, {"direction", "X"}, {"at_mm", 0}, {"k_kn", 5}, {"source", kFake}}, {{"storey", n2}, {"direction", "X"}, {"at_mm", 6 * M}, {"k_kn", 5}, {"source", kFake}}})},
                                 {"surfaces", {{roof, {{"row", "roof_ply"}}}}}});
  const json bay = dir(r, 1, "X").at("bays").at(0);
  EXPECT_EQ(bay.at("cases").at("k").at("status"), "within") << bay.dump();
  EXPECT_TRUE(bay.at("cases").at("w").is_null());
  EXPECT_EQ(bay.at("status"), "not_evaluated");
}

// The whole house by hand. Y direction, the 2nd floor: below 20 / 20, above 4 / 8 / 4, the load 24 → 12 per half:
// Q 16 → 4 | −4 → −16. Qa = 3 × 1.96 × 6 bays of 910.
TEST_F(Floor1, TheHouse) {
  house();
  forces();
  const json r = specs(ok("floor_diaphragm"));
  if (std::getenv("SBR_FLOOR1_DUMP")) std::cout << r.dump(1) << "\n";
  const json y = dir(r, 0, "Y");
  ASSERT_EQ(y.at("bays").size(), 2u) << y.dump();
  const json &a = y.at("bays")[0], &b = y.at("bays")[1];
  EXPECT_NEAR(a.at("cases").at("k").at("q0_kn").get<double>(), 16, 0.02);
  EXPECT_NEAR(a.at("cases").at("k").at("q1_kn").get<double>(), 4, 0.02);
  EXPECT_NEAR(b.at("cases").at("k").at("q0_kn").get<double>(), -4, 0.02);
  EXPECT_NEAR(b.at("cases").at("k").at("q1_kn").get<double>(), -16, 0.02);
  EXPECT_NEAR(a.at("cases").at("w").at("q0_kn").get<double>(), 12, 0.02);
  EXPECT_NEAR(a.at("cases").at("w").at("load_kn").get<double>(), 9, 0.05);
  EXPECT_NEAR(a.at("depth_m").get<double>(), 5.46, 0.13);
  EXPECT_NEAR(a.at("qa_kn").get<double>(), 5.88 * 5.46, 0.8);
  EXPECT_EQ(a.at("status"), "within");
  // M at the middle line: (16 + 4)/2 × 3.64 = 36.4.
  EXPECT_NEAR(a.at("cases").at("k").at("m1_knm").get<double>(), 36.4, 0.1);
  // The roof: ΔQa 0.7 × 1.96 (4 寸 = 21.8 度), its depth the line it bears on, not the eaves.
  const json x = dir(r, 1, "X");
  ASSERT_EQ(x.at("bays").size(), 1u);
  EXPECT_NEAR(x.at("bays")[0].at("depth_m").get<double>(), 7.28, 0.01);
  EXPECT_NEAR(x.at("bays")[0].at("parts")[0].at("dq_kn_m").get<double>(), 1.372, 1e-9);
  // The edge's joints: T = |M| / depth at each, the ends of the plane 0.
  ASSERT_FALSE(r.at("joints").empty());
  bool pulled = false;
  for (const auto& j : r.at("joints")) {
    ASSERT_TRUE(j.at("t_kn").is_number()) << j.dump();
    const double most = std::max(std::abs(j.at("m_k_knm").get<double>()), std::abs(j.at("m_w_knm").get<double>()));
    EXPECT_NEAR(j.at("t_kn").get<double>(), most / j.at("depth_m").get<double>(), 1e-3);
    pulled = pulled || j.at("t_kn").get<double>() > 3;
  }
  EXPECT_TRUE(pulled);
  EXPECT_NE(r.at("notice").get<std::string>().find("参考値"), std::string::npos);
}

// A 吹抜け counts 0 at the bay's weakest place; the load is still spread over the whole plan. Said in the bay.
TEST_F(Floor1, AnOpenFloorIsWeaker) {
  house(json::array({4, 6, 0, 4}));
  forces();
  json r = specs(ok("floor_diaphragm"));
  const json bays = dir(r, 0, "Y").at("bays");
  ASSERT_EQ(bays.size(), 2u);
  EXPECT_NEAR(bays[0].at("depth_m").get<double>(), 5.46, 0.13);
  EXPECT_NEAR(bays[1].at("depth_m").get<double>(), 1.82, 0.13) << bays[1].dump();
  EXPECT_NEAR(bays[1].at("overall_m").get<double>(), 5.46, 0.13);
  EXPECT_NEAR(bays[1].at("cases").at("k").at("q1_kn").get<double>(), -16, 0.1);
  EXPECT_EQ(bays[1].at("status"), "over");  // 16 > 5.88 × 1.82 = 10.7
  EXPECT_EQ(r.at("status"), "over");
  EXPECT_NE(bays[1].at("text").get<std::string>().find("吹抜け"), std::string::npos);
  // The wall line X = 4 (above only) has the open floor on one side only: no note. A void on both sides of it: told.
  EXPECT_EQ(r.at("notes").dump().find("2Y4"), std::string::npos) << r.at("notes").dump();
  r = ok("set_floor_diaphragm", {{"areas", json::array({{{"storey", n1}, {"rect", {2 * M, 0, 6 * M, 4 * M}}, {"void", true}, {"name", "広い吹抜け"}}})}});
  EXPECT_NE(r.at("notes").dump().find("2Y4"), std::string::npos) << r.at("notes").dump();
  EXPECT_NEAR(dir(r, 0, "Y").at("bays")[0].at("depth_m").get<double>(), 1.82, 0.13);
  // A part made otherwise takes its own strength.
  r = ok("set_floor_diaphragm", {{"areas", json::array({{{"storey", n1}, {"rect", {4 * M, 0, 6 * M, 4 * M}}, {"kn_m", 10}, {"source", kFake}}})}});
  EXPECT_NEAR(dir(r, 0, "Y").at("bays")[1].at("depth_m").get<double>(), 5.46, 0.13);
}

// A joist floor keeps the 火打 at its corners: one per 1/4 of 39.7 m2 is over 5 m2, so 0; the person's frames count.
TEST_F(Floor1, TheFloorBraces) {
  house(json(), {{"second_floor_system", "joist"}});
  json r = specs(ok("floor_diaphragm"));
  const json s = r.at("storeys")[0];
  EXPECT_EQ(s.at("brace_count"), 4) << s.at("brace_regions").dump();
  for (const auto& g : s.at("brace_regions")) EXPECT_EQ(g.at("multiplier"), 0.0) << g.dump();
  r = ok("set_floor_diaphragm", {{"brace_regions", json::array({{{"storey", n1}, {"rect", {0, 0, 2 * M, 2 * M}}}})}});
  const json g = r.at("storeys")[0].at("brace_regions")[0];
  EXPECT_EQ(g.at("count"), 1);
  EXPECT_NEAR(g.at("area_m2").get<double>(), 3.3124, 1e-6);
  EXPECT_GT(g.at("multiplier").get<double>(), 0.14);
}

// Joints: the notice's row needs the kN of 倍率 1; shear and pull together; the brace's head.
TEST_F(Floor1, TheJoints) {
  house();
  forces();
  json r = specs(ok("floor_diaphragm"));
  r = ok("set_floor_diaphragm", {{"joints", {{"splice", {{"row", "(5)"}}}, {"end", {{"row", "(3)"}}}}}});
  EXPECT_NE(r.at("missing").dump().find("接合部倍率 1 あたり"), std::string::npos) << r.at("missing").dump();
  r = ok("set_floor_diaphragm", {{"joint_unit_kn", {{"value", 5}, {"source", kFake}}}});
  std::string key;
  double t = 0;
  for (const auto& j : r.at("joints"))
    if (j.at("t_kn").get<double>() > t) {
      key = j.at("key");
      t = j.at("t_kn");
      EXPECT_NEAR(j.at("ta_kn").get<double>(), j.at("kind") == "splice" ? 9.5 : 7.0, 1e-9);
    }
  ASSERT_FALSE(key.empty());
  r = ok("set_floor_diaphragm", {{"joints", {{key, {{"ta_kn", 20}, {"qa_kn", 10}, {"q_kn", 5}, {"n", 2}, {"source", kFake}}}}}});
  for (const auto& j : r.at("joints"))
    if (j.at("key") == key) {
      EXPECT_NEAR(j.at("ratio").get<double>(), 0.25 + t * t / 400, 1e-9);
    }
}

// The caller's shares (the wall lines' lane) are used; the person's own for a line wins.
TEST_F(Floor1, ThePortForTheWallLines) {
  house();
  std::vector<DiaphragmLineForce> given;
  for (const double at : {0.0, 6 * M}) given.push_back({n2, "X", at, 6.0, 4.0, "別の計算"});
  json r = json::parse(floorDiaphragmReport(m.document(), given));
  EXPECT_NEAR(dir(r, 1, "X").at("bays")[0].at("cases").at("k").at("q0_kn").get<double>(), 6, 1e-6);
  ok("set_floor_diaphragm", {{"lines", json::array({line(n2, "X", 0, 9, 4)})}});
  r = json::parse(floorDiaphragmReport(m.document(), given));
  EXPECT_NEAR(dir(r, 1, "X").at("bays")[0].at("cases").at("k").at("q0_kn").get<double>(), 9, 1e-6);
}

// The setting: refused in words with nothing changed; one undo step; saved with the file.
TEST_F(Floor1, TheSetting) {
  house();
  const auto refused = [&](const json& a) {
    const json r = run("set_floor_diaphragm", a);
    EXPECT_FALSE(r.value("ok", true)) << a.dump();
    return r.value("error", std::string());
  };
  const auto revision = m.history().revision();
  EXPECT_NE(refused({{"surfaces", {{"floor:" + n2, {{"kn_m", 5}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"surfaces", {{"floor:" + n2, {{"row", "roof_ply"}}}}}}).find("床の行"), std::string::npos);
  EXPECT_NE(refused({{"lines", json::array({{{"storey", n1}, {"direction", "X"}, {"at_mm", 0}, {"k_kn", 5}}})}}).find("出典"), std::string::npos);
  refused({{"lines", json::array({{{"storey", n1}, {"direction", "Z"}, {"at_mm", 0}, {"k_kn", 5}, {"source", kFake}}})}});
  refused({{"areas", json::array({{{"storey", n1}, {"rect", {0, 0, 0, 5}}, {"void", true}}})}});
  refused({{"brace_plate", "maybe"}});
  EXPECT_EQ(m.history().revision(), revision);
  ok("set_floor_diaphragm", {{"surfaces", {{"floor:" + n2, {{"row", "f5"}}}}}, {"friction", {{"value", 0.3}, {"source", kFake}, {"reverse_shear", true}}}});
  EXPECT_EQ(m.history().revision(), revision + 1);
  const std::string text = floorDiaphragmInputs(m.document());
  ok("undo");
  EXPECT_EQ(floorDiaphragmInputs(m.document()), "{}");
  ok("redo");
  EXPECT_EQ(floorDiaphragmInputs(m.document()), text);
  const auto file = std::filesystem::temp_directory_path() / "sbr_floor1.sbr";
  ok("save", {{"path", file.string()}});
  Modeler other;
  api::CommandApi there{other};
  EXPECT_TRUE(json::parse(there.execute(json{{"command", "open"}, {"args", {{"path", file.string()}}}}.dump())).value("ok", false));
  EXPECT_EQ(floorDiaphragmInputs(other.document()), text);
  std::filesystem::remove(file);
}

// A brace fixed to its post only: the beam's end over its head is pulled by Pa × Cμ.
TEST_F(Floor1, TheBeamOverABrace) {
  // A 45×90 brace (壁倍率 2.0) of one bay under the corner, its wall in the wall calculation: pressed 2.0 ＋ 0.5: Pa = 2.5×1.96×0.91 = 4.459 kN.
  // The other brace's head is under the middle of the beam: no end is pulled there.
  extraWalls.push_back(wall("BR", "1", "X", 0, 0, 1, 0, "brace_45x90"));
  house(json(), {{"braces", json::array({{{"storey", 1}, {"from", {1, 0}}, {"to", {0, 0}}}, {{"storey", 1}, {"from", {2, 0}}, {"to", {3, 0}}}})}});
  json r = ok("set_floor_diaphragm", {{"joints", {{"end", {{"ta_kn", 8}, {"source", kFake}}}}}});
  if (std::getenv("SBR_FLOOR1_DUMP")) std::cout << r.at("brace_tops").dump(1) << "\n";
  ASSERT_EQ(r.at("brace_tops").size(), 1u);
  EXPECT_EQ(r.at("brace_tops")[0].at("status"), "not_evaluated");  // where the plate holds is not known
  EXPECT_NE(r.at("missing").dump().find("筋かい上端"), std::string::npos);
  r = ok("set_floor_diaphragm", {{"brace_plate", "post_only"}});
  json top = r.at("brace_tops").at(0);
  EXPECT_EQ(top.at("wall"), "BR");
  EXPECT_NEAR(top.at("t_kn").get<double>(), 4.459, 1e-6) << top.dump();
  EXPECT_NEAR(top.at("ratio").get<double>(), 4.459 / 8, 1e-6);
  EXPECT_EQ(top.at("status"), "within");
  // The friction takes some away only when the joint against the opposite force is confirmed too.
  const double h = top.at("height_mm"), w = top.at("width_mm");
  EXPECT_NEAR(w, 910, 1);
  r = ok("set_floor_diaphragm", {{"friction", {{"value", 0.2}, {"source", kFake}}}});
  EXPECT_NEAR(r.at("brace_tops")[0].at("t_kn").get<double>(), 4.459, 1e-6);
  r = ok("set_floor_diaphragm", {{"friction", {{"value", 0.2}, {"source", kFake}, {"reverse_shear", true}}}});
  EXPECT_NEAR(r.at("brace_tops")[0].at("t_kn").get<double>(), 4.459 * (1 - h / w * 0.2), 1e-6);
  EXPECT_TRUE(ok("set_floor_diaphragm", {{"brace_plate", "both"}}).at("brace_tops").empty());
}
