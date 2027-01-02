// The second look at the ground, the contact pressure, the overturning and the foundation beams: what an input that wants something, or is
// written in another unit, must not be answered with, and figures of my own against a calculation written apart from this program
// (a no-tension strip model, a beam cut into fine steps, a plate by Ritz). All inputs here are made up.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "sbr/ConstructionFoundation.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationBeam.h"
#include "sbr/doc/FoundationPressure.h"
#include "sbr/doc/GroundStress.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
const char* kTest = "計算テストの仮の値";
json value(const char* key, double v) { return {{key, v}, {"source", kTest}}; }

struct StructAudit1Found : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json sws(json table, double base = 500) {
    table["base_depth_mm"] = base;
    ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"source", kTest}, {"sws", table}});
    return ok("sws_study");
  }
  static json rowsOf(double wsw, double turns, int count = 24) {
    json rows = json::array();
    for (int i = 1; i <= count; ++i) rows.push_back({{"depth_mm", 250 * i}, {"wsw_kn", wsw}, {"half_turns", turns}});
    return rows;
  }
  json barsOf() {
    return {{"top", {{"bar", "D13"}, {"count", 2}}}, {"bottom", {{"bar", "D13"}, {"count", 2}}}, {"vertical", {{"bar", "D10"}, {"pitch", 200}, {"hook", true}}},
            {"slab", {{"bar", "D13"}, {"pitch", 200}}}, {"grade", "SD295A"}, {"concrete_fc", 21}, {"cover_stem", 40}, {"cover_base", 60}};
  }
  void ring(double w, double h, json rebar) {
    json ids = json::array();
    const gp_Pnt p[] = {{0, 0, 540}, {w, 0, 540}, {w, h, 540}, {0, h, 540}};
    for (int i = 0; i < 4; ++i) {
      Modeler::MemberSpec s;
      s.start = p[i], s.end = p[(i + 1) % 4], s.section.width = s.section.depth = 120, s.up = gp::DZ(), s.anchor.up = 1, s.role = "sill", s.materialClass = "timber";
      const auto id = m.createMember(s);
      ASSERT_TRUE(id);
      ids.push_back(*id);
    }
    const json inputs = {{"type", "mat"}, {"sources", ids}, {"rebar", rebar}, {"passages_auto", false}};
    const auto made = m.generateFoundation(json{{"inputs", inputs}}.dump());
    ASSERT_TRUE(made) << made.error();
  }
  void walls(json list) {
    const json floor = {{"id", "1"}, {"name", "1階"}, {"area_m2", 40}, {"weight_kn", 60}, {"wind_x_m2", 10}, {"wind_y_m2", 10}, {"walls_complete", true}, {"plan", {{"x", {0, 7280}}, {"y", {0, 5460}}}}};
    const auto set = m.setWallCalculation(json{{"height_m", 6}, {"co_designated", false}, {"wind_coefficient_cm_m2", 50}, {"input_basis", "計算テストの仮想入力（実建物ではない）"},
                                               {"floors", json::array({floor})}, {"walls", list}}.dump());
    ASSERT_TRUE(set) << set.message();
  }
  json beam(const std::string& key) {
    const FoundationBeamAnswers none;
    const json r = json::parse(foundationBeamReport(m.document(), nullptr, &none));
    for (const auto& b : r.at("beams"))
      if (b.at("key") == key) return b;
    ADD_FAILURE() << key << " " << r.dump().substr(0, 1500);
    return json();
  }
  static json check(const json& of, const std::string& id) {
    for (const auto& c : of.at("checks"))
      if (c.at("id") == id) return c;
    ADD_FAILURE() << id << " " << of.dump().substr(0, 1500);
    return json();
  }
  static double number(const json& c, const char* key = "value") {
    if (c.is_object() && c.contains(key) && c.at(key).is_number()) return c.at(key).get<double>();
    ADD_FAILURE() << key << " " << c.dump();
    return std::nan("");
  }
  static std::string dumpOf(const json& study) { return study.dump(); }
};
}  // namespace

// ---- The layers that sink ----
// No half turn and no load written: before, no layer that sank was seen.
TEST_F(StructAudit1Found, NoHalfTurnWithoutItsLoadIsALayerThatSank) {
  json rows = rowsOf(1.0, 10);
  rows[4] = {{"depth_mm", 1250}, {"half_turns", 0}};
  const json s = sws({{"rows", rows}});
  EXPECT_NE(dumpOf(s).find("needed"), std::string::npos) << dumpOf(s);
  EXPECT_NE(dumpOf(s).find("荷重が読めない"), std::string::npos) << dumpOf(s);
}

// 750 is newtons, not 750 kN: the test's load goes to 1 kN.
TEST_F(StructAudit1Found, ALoadInNewtonsIsNotMoreThanOneKilonewton) {
  json rows = rowsOf(1000, 10);
  rows[4]["half_turns"] = 0, rows[4]["wsw_kn"] = 750;
  const json s = sws({{"rows", rows}});
  EXPECT_NE(dumpOf(s).find("needed"), std::string::npos) << dumpOf(s);
  EXPECT_NE(dumpOf(s).find("単位"), std::string::npos) << dumpOf(s);
}

// ---- The average ----
// The rod stopped at 1.30 m, 50 mm under the reading above: that reading stands for 50 mm, not for 250.
TEST_F(StructAudit1Found, AShortReadingStandsForItsOwnDepthOnly) {
  json rows = json::array();
  for (int i = 1; i <= 5; ++i) rows.push_back({{"depth_mm", 250 * i}, {"wsw_kn", 1.0}, {"nsw", 20}});
  rows.push_back({{"depth_mm", 1300}, {"wsw_kn", 1.0}, {"nsw", 150}});
  for (int i = 6; i <= 24; ++i) rows.push_back({{"depth_mm", 250 * i}, {"wsw_kn", 1.0}, {"nsw", 20}});
  const json s = sws({{"rows", rows}});
  EXPECT_NEAR(s.at("nsw_mean").get<double>(), (1950 * 20 + 50 * 150) / 2000.0, 1e-6) << dumpOf(s);
}

// Readings every 12.5 cm down to 1.75 m only, each written as 25 cm: 1.25 m under the base, not the 2 m asked for.
TEST_F(StructAudit1Found, DepthsCountedTwiceDoNotMakeTwoMetres) {
  json rows = json::array();
  for (int i = 1; i <= 14; ++i) rows.push_back({{"depth_mm", 125 * i}, {"wsw_kn", 1.0}, {"nsw", 60}});
  const json s = sws({{"rows", rows}});
  EXPECT_EQ(s.at("status"), "undecided") << dumpOf(s);
}

TEST_F(StructAudit1Found, TheSameDepthTwiceIsRefusedInRowsToo) {
  json rows = rowsOf(1.0, 10);
  rows.push_back({{"depth_mm", 1250}, {"wsw_kn", 1.0}, {"half_turns", 40}});
  const json r = run("set_foundation_ground", {{"source", kTest}, {"sws", {{"rows", rows}, {"base_depth_mm", 500}}}});
  EXPECT_FALSE(r.value("ok", true)) << r.dump();
  EXPECT_NE(r.dump().find("同じ深さ"), std::string::npos) << r.dump();
}

// A gap in the table under the 2 m: what sank there is not known, and it is said.
TEST_F(StructAudit1Found, AGapDownToFiveMetresIsSaid) {
  json rows = rowsOf(1.0, 10);
  rows.erase(14);  // 3.75 m
  const json s = sws({{"rows", rows}});
  EXPECT_EQ(s.at("status"), "ok") << dumpOf(s);
  EXPECT_NE(dumpOf(s).find("読みの無い所"), std::string::npos) << dumpOf(s);
}

// ---- The beam's d ----
// The かぶり is there, the main bars are not: d would be the whole depth.
TEST_F(StructAudit1Found, NoShearStrengthWithoutTheMainBars) {
  json rebar = barsOf();
  rebar.erase("bottom");
  ring(4000, 3000, rebar);
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}}});
  json c = check(beam("0,0/4000,0"), "long_shear");
  EXPECT_EQ(c.at("status"), "not_evaluated") << c.dump();
  // The bars' middle given by hand is enough for d.
  ok("set_foundation_beams", {{"faces", {{"beam_top_mm", 60}, {"beam_bottom_mm", 80}, {"source", kTest}}}});
  c = check(beam("0,0/4000,0"), "long_shear");
  EXPECT_NE(c.at("status"), "not_evaluated") << c.dump();
}

// ---- The wind's overturning without the live load ----
TEST_F(StructAudit1Found, ABalconysLiveLoadHoldsNothingDown) {
  constexpr double kBay = 910;
  const json frame = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto level = [&](const char* key) {
    for (const auto& l : m.levels())
      if (l.id == frame.at("levels").at(key).get<std::string>()) return l.elevation;
    return 0.0;
  };
  const double floorZ = level("first_fl"), eave = level("eave_top");
  const json outline = json::array({{0, 0}, {6 * kBay, 0}, {6 * kBay, 4 * kBay}, {0, 4 * kBay}});
  const std::string roof = ok("create_roof", {{"outline", outline}, {"kind", "gable"}, {"height", eave}, {"pitch", 4}, {"eave", 600}, {"gable_eave", 450}}).at("id");
  ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
  json loop = outline;
  loop.push_back({0, 0});
  ok("create_wall", {{"points", loop}, {"type", "exterior_lath_mortar"}, {"height", eave - floorZ}, {"base", floorZ}});
  const json made = ok("generate_frame", {{"replace", frame.at("frame")}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("generate_foundation", {{"inputs", {{"frame", made.at("frame")}, {"type", "mat"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kTest}}}}}});
  const auto report = [&](const char* name) {
    PressureAnswers a;
    a.concreteUnit = 23, a.concreteFrom = kTest;
    a.heavySnow = false;  // lane structaudit2: not known is asked for
    a.others.push_back({name, 7, 9});
    const std::string none = "{}";
    const json r = json::parse(foundationPressureReport(m.document(), &none, &a));
    EXPECT_TRUE(r.at("whole").contains("total_kn")) << r.at("missing").dump();
    return r.at("whole");
  };
  const json live = report("バルコニーの積載荷重"), dead = report("バルコニーの床と手すり");
  EXPECT_NEAR(live.at("total_kn").get<double>(), dead.at("total_kn").get<double>(), 1e-9);
  EXPECT_NEAR(dead.at("total_without_live_kn").get<double>() - live.at("total_without_live_kn").get<double>(), 7, 1e-9);
}

// Lane structmerge1: その他の荷重 whose source says 「屋根」 is the roof's weight here too, as in the 地震力: before, the 接地圧 went on asking for it.
TEST_F(StructAudit1Found, TheOtherLoadStandsForARoofNotInTheModel) {
  constexpr double kBay = 910;
  const json frame = ok("generate_frame", {{"inputs", {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const auto level = [&](const char* key) {
    for (const auto& l : m.levels())
      if (l.id == frame.at("levels").at(key).get<std::string>()) return l;
    return m.levels().front();
  };
  const double floorZ = level("first_fl").elevation, eave = level("eave_top").elevation;
  const std::string name = level("first_fl").name;
  ok("create_wall", {{"points", json::array({{0, 0}, {6 * kBay, 0}, {6 * kBay, 4 * kBay}, {0, 4 * kBay}, {0, 0}})}, {"type", "exterior_lath_mortar"}, {"height", eave - floorZ}, {"base", floorZ}});
  ok("generate_foundation", {{"inputs", {{"frame", frame.at("frame")}, {"type", "mat"}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}, {"floor", {{"row", "floor_board"}}}, {"wall_in:exterior_lath_mortar", {{"n_m2", 100}, {"source", kTest}}}}}});
  const auto says = [](const json& list, const char* words) { return list.dump().find(words) != std::string::npos; };
  const auto extra = [&](const std::string& source) {
    ok("set_seismic_inputs", {{"storeys", {{name, {{"extra_kn", 20}, {"extra_source", source}}}}}});
    return ok("foundation_pressure");
  };
  EXPECT_TRUE(says(ok("foundation_pressure").at("missing"), "屋根（屋根の道具"));
  EXPECT_TRUE(says(extra(kTest).at("missing"), "屋根（屋根の道具"));
  const json r = extra(std::string("屋根の重さ。") + kTest);
  EXPECT_FALSE(says(r.at("missing"), "屋根（屋根の道具")) << r.at("missing").dump();
  EXPECT_TRUE(says(r.at("notes"), "屋根がモデルにありません")) << r.at("notes").dump();
  double given = 0;
  for (const auto& w : r.at("weights"))
    if (w.at("name").get<std::string>().find("その他の荷重") != std::string::npos) given += w.at("long_kn").get<double>();
  EXPECT_NEAR(given, 20, 1e-9);  // once
}

// ---- Against the calculation written apart ----
TEST_F(StructAudit1Found, TheSoilsFormulaApart) {
  const json soil = {{"c_kn_m2", 7.5}, {"phi_deg", 30}, {"gamma1_kn_m3", 8.2}, {"gamma2_kn_m3", 17.3}, {"df_m", 0.45}, {"b_m", 1.3}, {"l_m", 5.2}, {"shape", "other"},
                     {"theta_long_deg", 0}, {"theta_short_deg", 12}, {"source", kTest}};
  const json r = ok("set_ground_stress", {{"ground", {{"soil_test", soil}}}});
  for (const auto& x : r.at("ground").at("methods"))
    if (x.at("id") == "soil_test") {
      EXPECT_NEAR(x.at("long_kn_m2").get<double>(), 156.1749, 1e-6);
      EXPECT_NEAR(x.at("short_kn_m2").get<double>(), 213.846568, 1e-5);
      EXPECT_NE(x.dump().find("水中単位体積重量"), std::string::npos);
    }
}

TEST_F(StructAudit1Found, OverturningAgainstStripsWithoutTension) {
  const Overturning out = overturning(520, 310, 0.12, 6.1, 48.8), in = overturning(520, 1150, -0.12, 6.1, 48.8);
  EXPECT_NEAR(out.maxKnM2, 20.62409, 1e-3);
  EXPECT_NEAR(out.contactM, 3.757742, 1e-4);
  EXPECT_NEAR(in.maxKnM2, 36.82814, 1e-3);
  EXPECT_FALSE(out.turns);
}

TEST_F(StructAudit1Found, ABeamUnderTwoWallsAgainstFineSteps) {
  ring(4000, 3000, barsOf());
  const auto wall = [](const char* id, double from, double to) {
    return json{{"id", id}, {"floor", "1"}, {"direction", "X"}, {"spec", "plywood_n50_150"}, {"start", {from, 0}}, {"end", {to, 0}}, {"verified", true}, {"height_mm", 2750}};
  };
  walls(json::array({wall("A", 0, 910), wall("B", 2400, 3200)}));
  ok("set_foundation_beams", {{"pressure", {{"all", value("kn_m2", 10)}}},
                              {"beams", {{"0,0/4000,0", {{"w_kn_m", 7}, {"wa_kn_m", 8}, {"wb_kn_m", 6.5}, {"source", kTest}}}}},
                              {"walls", {{"A", {{"plus_kn", 5.9}, {"minus_kn", 5.9}, {"source", kTest}}}, {"B", {{"plus_kn", 4.1}, {"minus_kn", 4.1}, {"source", kTest}}}}}});
  const json b = beam("0,0/4000,0");
  EXPECT_NEAR(number(check(b, "long_shear")), 14, 1e-4);  // (docs/406 その 41: one span; again against the calculation written apart, in 8,000 steps)
  EXPECT_NEAR(number(check(b, "long_top")), 16, 2e-3);
  EXPECT_NEAR(number(check(b, "long_bottom")), 8.666667, 1e-4);
  EXPECT_NEAR(number(check(b, "short_shear")), 19.477335, 1e-3);
  EXPECT_NEAR(number(check(b, "short_top")), 17.976025, 5e-3);
  EXPECT_NEAR(number(check(b, "short_bottom")), 8.666667, 5e-3);
}

TEST_F(StructAudit1Found, ThePlateAgainstRitz) {
  const auto a = plateMoments(1.25, {true, true, true, true}, 0.2);
  EXPECT_NEAR(a.xEnd, 0.06646, 0.001);
  EXPECT_NEAR(a.yEnd, 0.05594, 0.001);
  EXPECT_NEAR(a.xMiddle, 0.02997, 0.0005);
  EXPECT_NEAR(a.yMiddle, 0.01983, 0.0005);
  const auto b = plateMoments(1.25, {false, true, false, true}, 0.2);
  EXPECT_NEAR(b.xEnd, 0.08993, 0.0015);
  EXPECT_NEAR(b.yEnd, 0.07710, 0.0015);
  EXPECT_NEAR(b.xMiddle, 0.04337, 0.001);
  EXPECT_NEAR(b.yMiddle, 0.02970, 0.001);
}

// ---- The overturning of a base that is no rectangle ----
// On a rectangle the strips tell what the formula tells: within the core, with an end lifted, turned over.
TEST(StructAudit1FoundShape, StripsOfARectangleAreTheFormula) {
  std::vector<std::pair<double, double>> strips;
  for (int i = 0; i < 1000; ++i) strips.push_back({-4 + 0.008 * (i + 0.5), 0.008 * 5});
  for (const double moment : {0.0, 150.0, 400.0, 900.0}) {
    const Overturning a = overturning(moment, 300, 0.1, 8, 40), b = overturningOnShape(moment, 300, -0.1, strips, -4, 4);
    EXPECT_FALSE(b.turns);
    EXPECT_NEAR(a.maxKnM2, b.maxKnM2, 1e-3 * a.maxKnM2) << moment;
  }
  EXPECT_TRUE(overturningOnShape(1300, 300, 0, strips, -4, 4).turns);
}

// An L by hand, nothing lifted: 10 x 8 m less 5 x 4 m. The middle: (80*5 - 20*7.5)/60 = 25/6 m; I = 8*1000/12 + 80*(5-25/6)^2 -
// 4*125/12 - 20*(7.5-25/6)^2; the end's pressure W/A + M c/I with c = 10 - 25/6.
TEST(StructAudit1FoundShape, AnEllsEndIsPressedHarderThanTheEqualRectangles) {
  const double mid = 25.0 / 6;
  std::vector<std::pair<double, double>> strips;
  for (int i = 0; i < 1000; ++i) {
    const double x = 0.01 * (i + 0.5);
    strips.push_back({x - mid, 0.01 * (x < 5 ? 8 : 4)});
  }
  const double inertia = 8 * 1000 / 12.0 + 80 * (5 - mid) * (5 - mid) - 4 * 125 / 12.0 - 20 * (7.5 - mid) * (7.5 - mid), byHand = 600.0 / 60 + 500 * (10 - mid) / inertia;
  const Overturning real = overturningOnShape(500, 600, 0, strips, -mid, 10 - mid), equal = overturning(500, 600, 0, 10, 60);
  EXPECT_NEAR(real.maxKnM2, byHand, 1e-3 * byHand);
  EXPECT_GT(real.maxKnM2, 1.05 * equal.maxKnM2);
  // The near end is nearer than half the width: the resultant 4.5 m off is outside the base, though 4.5 < 10/2.
  EXPECT_FALSE(overturning(2700, 600, 0, 10, 60).turns);
  EXPECT_TRUE(overturningOnShape(2700, 600, 0, strips, -mid, 10 - mid).turns);
}

// 0.024 (for 24 kN/m3), 1.3 (kN/m2 for N/m2) and 0.5 (m for mm) are other units, on the unsafe side.
TEST_F(StructAudit1Found, OtherUnitsAreRefused) {
  EXPECT_FALSE(run("set_foundation_pressure", {{"concrete_unit", value("kn_m3", 0.024)}}).value("ok", true));
  EXPECT_FALSE(run("set_foundation_pressure", {{"live", value("n_m2", 1.3)}}).value("ok", true));
  json table = {{"rows", rowsOf(1.0, 10)}, {"base_depth_mm", 0.5}};
  EXPECT_FALSE(run("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"source", kTest}, {"sws", table}}).value("ok", true));
  ok("set_foundation_pressure", {{"concrete_unit", value("kn_m3", 24)}, {"live", value("n_m2", 1300)}});
}
