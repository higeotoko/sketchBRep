// Lane wallasd1 (docs/lanes/structurecalc.md): 鉛直構面 - each wall line's strength and stiffness, the walls on beams, the twist and
// the 検定比. The houses here are made up for the tests and worked out by hand in the comments; the values a person must give
// (the drift, the 筋かい's two 倍率, the length reduction, the beam's section left) are made-up numbers, not anyone's table.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/WallLineCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct WallAsd : testing::Test {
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
  static json wall(std::string id, std::string floor, std::string direction, json start, json end, std::string spec = "plywood_n50_150") {
    return {{"id", id}, {"floor", floor}, {"direction", direction}, {"spec", spec}, {"start", start}, {"end", end}, {"height_mm", 2800}, {"verified", true}};
  }
  static json storey(std::string id, bool complete = true) {
    return {{"id", id}, {"name", id + "階"}, {"area_m2", 48}, {"weight_kn", 100}, {"wind_x_m2", 12}, {"wind_y_m2", 12},
            {"walls_complete", complete}, {"plan", {{"x", {0, 8000}}, {"y", {0, 6000}}}}};
  }
  void walls(json list, int storeys = 1) {
    json floors = json::array({storey("1")});
    if (storeys > 1) floors.push_back(storey("2"));
    ok("set_wall_calculation", {{"inputs", {{"height_m", 6.5}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力"},
                                            {"floors", floors}, {"walls", list}}}});
  }
  // 8 m x 6 m, one storey: 構造用合板 (2.5): X walls 4 m on y = 0 and 2 m on y = 6 m; Y walls 3 m on x = 0 and on x = 8 m.
  json four() {
    return json::array({wall("a", "1", "X", {0, 0}, {4000, 0}), wall("b", "1", "X", {0, 6000}, {2000, 6000}), wall("c", "1", "Y", {0, 0}, {0, 3000}),
                        wall("d", "1", "Y", {8000, 0}, {8000, 3000})});
  }
  static json forces(double qe, double wx, double wy, double gx = 4000, double gy = 3000) {
    return {{"center", {{"x_mm", gx}, {"y_mm", gy}, {"source", "テストの仮の値"}}}, {"qe_kn", qe}, {"qe_source", "テストの仮の値"},
            {"qwx_kn", wx}, {"qwy_kn", wy}, {"qw_source", "テストの仮の値"}};
  }
  static json given(json storeys) { return {{"drift", {{"board_brace", 100}, {"source", "テストの仮の値"}}}, {"storeys", storeys}}; }
  json check(const json& inputs) {
    ok("set_wall_line_inputs", {{"inputs", inputs}});
    return ok("check_wall_lines");
  }
  static json by(const json& list, const char* key, const json& value) {
    for (const auto& e : list)
      if (e.at(key) == value) return e;
    ADD_FAILURE() << "no " << value << " in " << list.dump().substr(0, 500);
    return json::object();
  }
  static bool names(const json& result, const std::string& text) {
    for (const auto& s : result.at("missing"))
      if (s.get<std::string>().find(text) != std::string::npos) return true;
    return false;
  }
  void member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a, s.end = b, s.section.width = width, s.section.depth = depth, s.role = role, s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) s.up = gp::DZ(), s.anchor.up = 1;
    const auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
  }
};
}  // namespace

// ---- the mechanics by hand

TEST(WallAsdBeam, OneWallOnHalfASpanAndAWallOverTheWholeSpan) {
  const double ei = 7000.0 * 120 * 240 * 240 * 240 / 12;
  BeamUnderWalls beam{0, 3640, ei, {}, {}};
  // A wall from a post to the middle of the beam: P = K H / (L/2) at the middle, y = P L^3 / 48EI, turn = y / (L/2), x H.
  const double k = 1000, h = 2800, l = 3640;
  const auto half = beamIncreases(beam, {{0, l / 2, k, h}});
  ASSERT_EQ(half.size(), 1u);
  EXPECT_NEAR(half[0], k * h * h * l / (12 * ei), 1e-9);
  // the mirror image is the same
  EXPECT_NEAR(beamIncreases(beam, {{l / 2, l, k, h}})[0], half[0], 1e-9);
  // Both ends on the posts: the beam does not bend.
  EXPECT_NEAR(beamIncreases(beam, {{0, l, k, h}})[0], 0, 1e-12);
  // A stiffer beam: less.
  beam.ei *= 2;
  EXPECT_NEAR(beamIncreases(beam, {{0, l / 2, k, h}})[0], half[0] / 2, 1e-9);
}

TEST(WallAsdBeam, TwoWallsWithAnOpeningBetween) {
  // [0, 0.25 L] and [0.75 L, L] on one beam, alike: down at L/4 (the first's + end), up at 3L/4 (the second's - end).
  // y(L/4) = P (δ11 - δ12); δ11 = a²b²/3EIL = 9L³/768EI, δ12 = 7L³/768EI (a load at L/4, seen at 3L/4).
  const double ei = 6e11, l = 4000, k = 800, h = 2700, p = k * h / (l / 4);
  const auto two = beamIncreases({0, l, ei, {}, {}}, {{0, l / 4, k, h}, {3 * l / 4, l, k, h}});
  const double y = p * (9 - 7) * l * l * l / (768 * ei);
  EXPECT_NEAR(two[0], y / (l / 4) * h, 1e-9);
  EXPECT_NEAR(two[1], two[0], 1e-9);
}

TEST(WallAsdBeam, ABeamOnASecondBeam) {
  // The wall is as long as the beam, whose + end stands on the middle of a second beam (span s): P = K H / L there,
  // y = P s^3 / 48EI, turn = y / L. On a cantilever's tip (a out, b behind): y = P a^2 (a + b) / 3EI.
  const double ei = 5e11, l = 2000, s = 3600, k = 600, h = 2700, p = k * h / l;
  const auto on = beamIncreases({0, l, ei, {}, {true, false, s / 2, s / 2, ei}}, {{0, l, k, h}});
  EXPECT_NEAR(on[0], p * s * s * s / (48 * ei) / l * h, 1e-9);
  const auto tip = beamIncreases({0, l, ei, {}, {true, true, 900, 1800, ei}}, {{0, l, k, h}});
  EXPECT_NEAR(tip[0], p * 900 * 900 * 2700 / (3 * ei) / l * h, 1e-9);
}

TEST(WallAsdTwist, TheCentreOfRigidityAndAlphaByHand) {
  // X lines 700 at y = 0 and 350 at y = 6; Y lines 525 at x = 0 and x = 8 (kN/m, m).
  const Torsion t = torsionOf({{0, 700}, {6, 350}}, {{0, 525}, {8, 525}}, 4, 3);
  ASSERT_TRUE(t.known);
  EXPECT_NEAR(t.rigidX, 4, 1e-12);
  EXPECT_NEAR(t.rigidY, 2, 1e-12);
  EXPECT_NEAR(t.kt, 700 * 4 + 350 * 16 + 2 * 525 * 16, 1e-9);  // 25200
  EXPECT_NEAR(t.ratioX, 1 / std::sqrt(24.0), 1e-12);            // re = sqrt(25200/1050)
  EXPECT_NEAR(t.ratioY, 0, 1e-12);
  EXPECT_NEAR(t.alphaX[0], 1 - 1050.0 * 2 / 25200, 1e-12);
  EXPECT_NEAR(t.alphaX[1], 1 + 1050.0 * 4 / 25200, 1e-12);
  EXPECT_NEAR(t.alphaY[1], 1, 1e-12);
  EXPECT_FALSE(torsionOf({{0, 700}}, {}, 1, 1).known);
  EXPECT_FALSE(torsionOf({{3, 700}}, {{4, 500}}, 1, 1).known);  // one line each way: nothing holds the twist
}

// ---- a house

TEST_F(WallAsd, AHouseByHand) {
  walls(four());
  const json r = check(given({{"1", forces(12, 14.7, 14.7)}}));
  ASSERT_EQ(r.at("status"), "within") << r.dump(1).substr(0, 4000);
  EXPECT_TRUE(r.at("missing").empty()) << r.at("missing").dump();
  const json a = by(r.at("walls"), "id", "a");
  EXPECT_NEAR(a.at("pa_kn")[0].get<double>(), 2.5 * 1.96 * 4, 1e-9);           // 19.6
  EXPECT_NEAR(a.at("k_kn_m")[0].get<double>(), 2.5 * 1.96 * 4 * 100 / 2.8, 1e-9);  // 700
  const json s = r.at("storeys")[0];
  const json x = by(s.at("directions"), "direction", "X"), y = by(s.at("directions"), "direction", "Y");
  EXPECT_NEAR(x.at("eccentricity").get<double>(), 1 / std::sqrt(24.0), 1e-9);  // 0.204: only with the twist reckoned
  EXPECT_EQ(x.at("eccentricity_status"), "within_with_torsion");
  EXPECT_EQ(y.at("eccentricity_status"), "within");
  const json closeBy = by(x.at("lines"), "at_mm", 0.0), away = by(x.at("lines"), "at_mm", 6000.0);
  EXPECT_NEAR(closeBy.at("alpha").get<double>(), 11.0 / 12, 1e-9);
  EXPECT_NEAR(closeBy.at("ce").get<double>(), 1, 1e-9);  // never less than 1
  EXPECT_NEAR(closeBy.at("qe_kn").get<double>(), 8, 1e-9);
  EXPECT_NEAR(closeBy.at("earthquake_ratio").get<double>(), 8 / 19.6, 1e-9);
  EXPECT_NEAR(away.at("ce").get<double>(), 7.0 / 6, 1e-9);
  EXPECT_NEAR(away.at("earthquake_ratio").get<double>(), 4 * 7.0 / 6 / 9.8, 1e-9);
  EXPECT_NEAR(away.at("wind_ratio").get<double>(), 0.5, 1e-9);  // the wind without α
  EXPECT_NEAR(x.at("total").at("earthquake_ratio").get<double>(), (8 + 4 * 7.0 / 6) / 29.4, 1e-9);
  EXPECT_NEAR(by(y.at("lines"), "at_mm", 8000.0).at("wind_ratio").get<double>(), 0.5, 1e-9);
  EXPECT_NE(r.at("notice").get<std::string>().find("参考値"), std::string::npos);
  // the wind with α, when chosen
  json in = given({{"1", forces(12, 14.7, 14.7)}});
  in["wind_torsion"] = true;
  EXPECT_NEAR(by(by(check(in).at("storeys")[0].at("directions"), "direction", "X").at("lines"), "at_mm", 6000.0).at("wind_ratio").get<double>(), 0.5 * 7 / 6, 1e-9);
}

TEST_F(WallAsd, OverOneAndOverThreeTenthsAreOver) {
  walls(four());
  json r = check(given({{"1", forces(60, 14.7, 14.7)}}));  // 60 x 2/3 = 40 kN on 19.6
  EXPECT_EQ(r.at("status"), "over");
  EXPECT_EQ(by(by(r.at("storeys")[0].at("directions"), "direction", "X").at("lines"), "at_mm", 0.0).at("status"), "over");
  r = check(given({{"1", forces(1, 1, 1, 4000, 4500)}}));  // e = 2.5 m on re = 4.9 m: 0.51
  EXPECT_EQ(r.at("status"), "over");
  const json x = by(r.at("storeys")[0].at("directions"), "direction", "X");
  EXPECT_EQ(x.at("eccentricity_status"), "over");
  EXPECT_NEAR(x.at("eccentricity").get<double>(), 2.5 / std::sqrt(24.0), 1e-9);
}

TEST_F(WallAsd, WhatIsMissingIsNamedAndNothingIsPassed) {
  EXPECT_EQ(ok("check_wall_lines").at("status"), "not_evaluated");  // no wall calculation
  walls(four());
  json r = ok("check_wall_lines");
  EXPECT_EQ(r.at("status"), "not_evaluated");
  for (const char* what : {"変形角", "重心", "地震力", "qwx_kn", "qwy_kn"}) EXPECT_TRUE(names(r, what)) << what << r.at("missing").dump();
  EXPECT_FALSE(names(r, "筋かいの長さ"));  // no 筋かい: not asked
  // without a source nothing is taken
  EXPECT_FALSE(run("set_wall_line_inputs", {{"inputs", {{"drift", {{"board_brace", 100}}}}}}).value("ok", true));
  EXPECT_FALSE(run("set_wall_line_inputs", {{"inputs", {{"drfit", 1}}}}).value("ok", true));
  // the wind missing alone: the earthquake is worked out, the line is not passed
  json f = forces(12, 1, 1);
  for (const char* k : {"qwx_kn", "qwy_kn", "qw_source"}) f.erase(k);
  r = check(given({{"1", f}}));
  EXPECT_EQ(r.at("status"), "not_evaluated");
  const json line = by(by(r.at("storeys")[0].at("directions"), "direction", "X").at("lines"), "at_mm", 0.0);
  EXPECT_NEAR(line.at("earthquake_ratio").get<double>(), 8 / 19.6, 1e-9);
  EXPECT_TRUE(line.at("wind_ratio").is_null());
  EXPECT_EQ(line.at("status"), "not_evaluated");
  // another lane's answer fills what the person has not given
  const json filled = json::parse(wallLineChecks(m.document(), {{"1", 99.0, 14.7, 14.7, "別の計算"}}));
  EXPECT_EQ(filled.at("status"), "within");
  EXPECT_NEAR(by(filled.at("storeys")[0].at("directions"), "direction", "X").at("qe_kn").get<double>(), 12, 1e-9);  // the person's first
}

TEST_F(WallAsd, TheWaysToTheCentreOfGravity) {
  walls(four());
  json f = forces(12, 1, 1);
  f["center"] = {{"columns", json::array({{{"x_mm", 0}, {"y_mm", 0}, {"kn", 10}}, {{"x_mm", 8000}, {"y_mm", 0}, {"kn", 10}}, {{"x_mm", 4000}, {"y_mm", 6000}, {"kn", 20}}})}, {"source", "仮"}};
  json c = check(given({{"1", f}})).at("storeys")[0].at("center");
  EXPECT_NEAR(c.at("x_m").get<double>(), 4, 1e-12);
  EXPECT_NEAR(c.at("y_m").get<double>(), 3, 1e-12);
  f["center"] = {{"plan", true}};
  c = check(given({{"1", f}})).at("storeys")[0].at("center");
  EXPECT_NEAR(c.at("y_m").get<double>(), 3, 1e-12);
}

TEST_F(WallAsd, ASingleBraceIsWeakerOneWayAndALongOneIsReduced) {
  json list = four();
  list[0] = wall("a", "1", "X", {0, 0}, {4000, 0}, "brace_45x90");
  list[0]["bay_mm"] = 1000;
  walls(list);
  json in = given({{"1", forces(12, 14.7, 14.7)}});
  json r = check(in);
  EXPECT_TRUE(names(r, "どちらへ上がるか"));
  EXPECT_TRUE(names(r, "圧縮側・引張側"));
  EXPECT_TRUE(names(r, "筋かいの長さ"));
  in["braces"] = {{"brace_45x90", {{"compression", 2.2}, {"tension", 1.8}, {"source", "仮"}}}};
  in["brace_length"] = {{"standard_mm", 5000}, {"compression_exponent", 1.7}, {"tension_exponent", 0.6}, {"source", "仮"}};
  in["walls"] = {{"a", {{"lean", "plus"}}}};
  r = check(in);
  json a = by(r.at("walls"), "id", "a");
  ASSERT_EQ(a.at("status"), "evaluated") << a.dump();
  EXPECT_NEAR(a.at("ratio")[0].get<double>(), 1.8, 1e-9);  // pushed to +, a brace rising to + is pulled
  EXPECT_NEAR(a.at("ratio")[1].get<double>(), 2.2, 1e-9);
  in["walls"]["a"]["lean"] = "minus";
  EXPECT_NEAR(by(check(in).at("walls"), "id", "a").at("ratio")[0].get<double>(), 2.2, 1e-9);
  // the standard shorter than this brace (hypot(1000, 2800))
  const double share = 2500 / std::hypot(1000, 2800);
  in["brace_length"]["standard_mm"] = 2500;
  a = by(check(in).at("walls"), "id", "a");
  EXPECT_NEAR(a.at("ratio")[0].get<double>(), 2.2 * std::pow(share, 1.7), 1e-9);
  EXPECT_NEAR(a.at("ratio")[1].get<double>(), 1.8 * std::pow(share, 0.6), 1e-9);
  // both pushes: the line's ratio is the worse
  const json x = by(check(in).at("storeys")[0].at("directions"), "direction", "X");
  const double kb = 350;
  double worst = 0;
  for (const double v : {2.2 * std::pow(share, 1.7), 1.8 * std::pow(share, 0.6)}) {
    const double q = v * 1.96 * 4, k = q * 100 / 2.8;
    worst = std::max(worst, 14.7 * k / (k + kb) / q);
  }
  EXPECT_NEAR(by(x.at("lines"), "at_mm", 0.0).at("wind_ratio").get<double>(), worst, 1e-9);
}

TEST_F(WallAsd, ASofterWallTakesItsOwnDriftAndSemiWallsCount) {
  json list = four();
  list[1] = wall("b", "1", "X", {0, 6000}, {2000, 6000}, "mud_wall_both_55");  // 1.0
  walls(list);
  json in = given({{"1", forces(12, 1, 1)}});
  EXPECT_TRUE(names(check(in), "lath_mud"));
  in["drift"]["lath_mud"] = 80;
  const json b = by(check(in).at("walls"), "id", "b");
  EXPECT_NEAR(b.at("pa_kn")[0].get<double>(), 1.96 * 2, 1e-9);
  EXPECT_NEAR(b.at("k_kn_m")[0].get<double>(), 1.96 * 2 * 80 / 2.8, 1e-9);
}

// ---- walls on beams

TEST_F(WallAsd, AWallOnABeamGivenByHand) {
  json list = four();
  for (json w : four()) w["id"] = "2" + w.at("id").get<std::string>(), w["floor"] = "2", list.push_back(w);
  walls(list, 2);
  json in = given({{"1", forces(12, 1, 1)}, {"2", forces(6, 1, 1)}});
  json r = check(in);
  EXPECT_EQ(r.at("status"), "not_evaluated");
  EXPECT_TRUE(names(r, "下の柱・梁がモデルで読めません"));
  // the person has seen a post under every end
  in["upper_on_posts"] = {{"checked", true}, {"basis", "仮"}};
  EXPECT_EQ(check(in).at("status"), "within");
  in.erase("upper_on_posts");
  // the 2 m wall of y = 6 m stands on half a 4 m beam, the others from post to post
  const auto beam = [](const char* d, double line, double from, double to) {
    return json{{"floor", "2"}, {"direction", d}, {"line_mm", line}, {"from_mm", from}, {"to_mm", to}, {"width_mm", 120}, {"depth_mm", 300}, {"e_n_mm2", 7000}, {"source", "仮"}};
  };
  in["beams"] = {beam("X", 0, 0, 4000), beam("X", 6000, 0, 4000), beam("Y", 0, 0, 3000), beam("Y", 8000, 0, 3000)};
  r = check(in);
  EXPECT_TRUE(names(r, "beam_section"));
  in["beam_section"] = {{"factor", 0.8}, {"source", "仮"}};
  r = check(in);
  const json b = by(r.at("walls"), "id", "2b");
  const double k = 350, ei = 7000.0 * 120 * 300 * 300 * 300 / 12 * 0.8;
  const double ck = 1 / (1 + k * 2800 * 2800 * 4000 / (12 * ei));
  EXPECT_NEAR(b.at("ck").get<double>(), ck, 1e-9);
  EXPECT_NEAR(b.at("qa_kn")[0].get<double>(), 9.8 * ck, 1e-9);
  EXPECT_NEAR(b.at("d_kn_m")[0].get<double>(), 350 * ck, 1e-9);
  EXPECT_NEAR(by(r.at("walls"), "id", "2a").at("ck").get<double>(), 1, 1e-12);
  EXPECT_NEAR(by(r.at("walls"), "id", "b").at("ck").get<double>(), 1, 1e-12);
}

TEST_F(WallAsd, TheBeamsAreReadFromTheModel) {
  ASSERT_TRUE(m.setLevels({{"", "GL", 0}, {"", "1FL", 540}, {"", "2FL", 3000}}));
  // y = 0: posts at 0, 4000, 8000; y = 6000 the same; x = 0 and 8000: posts at 0, 3000, 6000.
  for (double y : {0.0, 6000.0}) {
    for (double x : {0.0, 4000.0, 8000.0}) member("column", {x, y, 540}, {x, y, 2700}, 105, 105);
    member("floor_beam", {0, y, 3000}, {8000, y, 3000}, 120, 300);
  }
  for (double x : {0.0, 8000.0}) {
    member("column", {x, 3000, 540}, {x, 3000, 2700}, 105, 105);
    member("floor_beam", {x, 0, 3000}, {x, 6000, 3000}, 120, 300);
  }
  json list = four();
  for (json w : four()) w["id"] = "2" + w.at("id").get<std::string>(), w["floor"] = "2", list.push_back(w);
  walls(list, 2);
  json in = given({{"1", forces(12, 1, 1)}, {"2", forces(6, 1, 1)}});
  in["beam_section"] = {{"factor", 1}, {"source", "仮"}};
  json r = check(in);
  EXPECT_TRUE(names(r, "ヤング係数")) << r.at("missing").dump();
  ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}, {"e", 7000}, {"e_source", "試験の例"}}}}}});
  r = ok("check_wall_lines");
  EXPECT_EQ(r.at("status"), "within") << r.at("missing").dump();
  const double ei = 7000.0 * 120 * 300 * 300 * 300 / 12;
  EXPECT_NEAR(by(r.at("walls"), "id", "2b").at("ck").get<double>(), 1 / (1 + 350.0 * 2800 * 2800 * 4000 / (12 * ei)), 1e-6);
  EXPECT_NEAR(by(r.at("walls"), "id", "2a").at("ck").get<double>(), 1, 1e-6);
}

// ---- kept with the document

TEST_F(WallAsd, KeptWithTheFileAndUndone) {
  walls(four());
  const json in = given({{"1", forces(12, 14.7, 14.7)}});
  const auto before = m.history().undoCount();
  ok("set_wall_line_inputs", {{"inputs", in}});
  EXPECT_EQ(m.history().undoCount(), before + 1);
  EXPECT_EQ(ok("check_wall_lines").at("inputs"), in);
  const auto saved = m.document().settings().wallLineInputs;
  ASSERT_TRUE(m.undo());
  EXPECT_EQ(m.document().settings().wallLineInputs, "{}");
  ASSERT_TRUE(m.redo());
  EXPECT_EQ(m.document().settings().wallLineInputs, saved);
  const std::string path = testing::TempDir() + "wallasd1.sbr";
  ASSERT_TRUE(saveDocument(m.document(), path));
  Document read;
  ASSERT_TRUE(loadDocument(read, path));
  EXPECT_EQ(read.settings().wallLineInputs, saved);
  EXPECT_EQ(wallLineChecks(read), wallLineChecks(m.document()));
}
