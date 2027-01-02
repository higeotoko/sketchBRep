// Lane member1 (docs/lanes/member1.md): the long- and short-term check of each column and beam (令第82条・第89条, 告示第1024号・
// 第1452号・第1459号), each number against one worked out by hand here.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Member1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  std::string refused(json args) {
    const json r = run("set_member_check", args);
    EXPECT_FALSE(r.value("ok", true)) << args.dump();
    return r.dump();
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width = 120, double depth = 0) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth > 0 ? depth : width;
    s.role = role;
    s.materialClass = "timber";
    if (std::abs(a.Z() - b.Z()) < 1e-6) {
      s.up = gp::DZ();
      s.anchor.up = 1;
    }
    auto r = m.createMember(s);
    EXPECT_TRUE(r) << (r ? "" : r.error());
    return r ? *r : "";
  }
  json all() { return json::parse(memberChecks(m.document())); }
  static json of(const json& result, const std::string& id) {
    for (const auto& b : result.at("members"))
      for (const auto& piece : b.at("ids"))
        if (piece == id) return b;
    return json();
  }
  static json caseOf(const json& member, const char* id) {
    for (const auto& c : member.at("cases"))
      if (c.at("case") == id) return c;
    return json();
  }
  // A 6000 x 4000 room under a shed roof (3/10): 桁 on y 0 and 4000, a 母屋 held at 0, 3000, 6000 by 束.
  ObjectId purlin, eave;
  void roofFrame() {
    const auto roof = ok("create_roof", {{"outline", json::array({{0, 0}, {6000, 0}, {6000, 4000}, {0, 4000}})}, {"kind", "shed"}, {"height", 3000},
                                         {"pitch", 3}, {"eave", 400}, {"gable_eave", 300}, {"fall", {0, 1}}}).at("id");
    ok("set_roof_type", {{"ids", json::array({roof})}, {"type", "metal_standing_seam"}});
    for (int line = 0; line < 2; ++line) {
      const double y = line * 4000.0;
      for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 2760}, 105);
      const auto id = member("eave_beam", {0, y, 3000}, {6000, y, 3000}, 120, 240);
      if (line == 0) eave = id;
    }
    purlin = member("purlin", {0, 2000, 3500}, {6000, 2000, 3500}, 105, 105);
    for (double x : {0.0, 3000.0, 6000.0}) member("roof_post", {x, 2000, 3000}, {x, 2000, 3500 - 105}, 105);
    ok("set_beam_timber", {{"roles", {{"default", {{"row", "ungraded/sugi"}}}}}});
  }
};
json force(double n, double mm, double q) { return {{"n_kn", n}, {"m_knm", mm}, {"q_kn", q}}; }
}  // namespace

// 令第89条第1項 with its ただし書 and 第3項.
TEST_F(Member1, TheAllowableStressesAreArticle89s) {
  EXPECT_DOUBLE_EQ(allowableFactor(false, false), 1.1 / 3);
  EXPECT_DOUBLE_EQ(allowableFactor(true, false), 2.0 / 3);
  EXPECT_DOUBLE_EQ(allowableFactor(false, true), 1.1 / 3 * 1.3);
  EXPECT_DOUBLE_EQ(allowableFactor(true, true), 2.0 / 3 * 0.8);
  EXPECT_DOUBLE_EQ(allowableFactor(true, false, true), 2.0 / 3 * 0.7);
}

// The buckling against a table others worked out: 長野県「雪を載せる住宅」35・36 頁 (告示第1024号): the long-term 許容圧縮耐力 of 無等級材 すぎ
// columns, kN to one decimal, at 積雪時以外 (表2-2) and 積雪時 (表2-1).
TEST_F(Member1, TheBucklingIsAsThePrefecturesTable) {
  EXPECT_DOUBLE_EQ(bucklingFactor(30), 1);
  EXPECT_DOUBLE_EQ(bucklingFactor(50), 0.8);
  EXPECT_NEAR(bucklingFactor(100), 0.3, 1e-12);
  EXPECT_NEAR(bucklingFactor(100.0001), 0.3, 1e-5);
  EXPECT_DOUBLE_EQ(bucklingFactor(150), 3000.0 / 22500);
  struct Row { double side, length, usual, snow; };
  for (const Row& r : {Row{105, 2500, 34.0, 44.2}, Row{105, 2700, 29.3, 38.1}, Row{105, 2900, 24.6, 31.9}, Row{120, 2500, 54.0, 70.3}, Row{120, 2700, 48.7, 63.2}, Row{120, 2900, 43.3, 56.2}}) {
    const double k = bucklingFactor(r.length / (r.side / std::sqrt(12.0))) * 17.7 * r.side * r.side / 1000;
    EXPECT_NEAR(k * allowableFactor(false, false), r.usual, 0.06) << r.side << " " << r.length;
    EXPECT_NEAR(k * allowableFactor(false, true), r.snow, 0.06) << r.side << " " << r.length;
  }
}

// A 105 square column, 2700 between the horizontal members, ungraded すぎ, by hand in every combination.
TEST_F(Member1, AColumnIsWorkedOutByHandInEveryCombination) {
  const auto id = member("column", {0, 0, 0}, {0, 0, 2700}, 105);
  json r = of(all(), id);
  ASSERT_TRUE(r.is_object());
  EXPECT_EQ(r.at("status"), "not_evaluated");  // nothing given: nothing taken as 0
  EXPECT_NE(r.at("reason").get<std::string>().find("柱の材"), std::string::npos);
  EXPECT_NE(r.at("reason").get<std::string>().find("未入力"), std::string::npos);
  ok("set_member_check", {{"column_timber", {{"row", "ungraded/sugi"}}}, {"snow", {{"region", "general"}}},
                          {"forces", {{"role:column", {{"gp", force(12, 0, 0)}, {"s", force(6, 0, 0)}, {"w", force(3, 0, 0)}, {"k", force(8, 0, 0)}, {"source", "手計算の例"}}}}}});
  r = of(all(), id);
  const double lambda = 2700 / (105 / std::sqrt(12.0)), k = 1.3 - 0.01 * lambda, A = 105.0 * 105;  // λ 89.1
  EXPECT_NEAR(r.at("slenderness").get<double>(), 89.1, 0.05);
  ASSERT_EQ(r.at("cases").size(), 4u);
  const auto ratio = [&](const char* c) { return caseOf(r, c).at("compression").at("ratio").get<double>(); };
  EXPECT_NEAR(ratio("long_always"), 12000 / A / (1.1 / 3 * 17.7 * k), 6e-4);
  EXPECT_NEAR(ratio("short_snow"), 18000 / A / (2.0 / 3 * 0.8 * 17.7 * k), 6e-4);
  EXPECT_NEAR(ratio("short_wind"), 15000 / A / (2.0 / 3 * 17.7 * k), 6e-4);
  EXPECT_NEAR(ratio("short_quake"), 20000 / A / (2.0 / 3 * 17.7 * k), 6e-4);
  EXPECT_EQ(r.at("status"), "within") << r.at("reason");
  // over: 40 kN over the table's 29.3 kN
  ok("set_member_check", {{"forces", {{"member:" + id, {{"gp", force(40, 0, 0)}, {"source", "手計算の例"}}}}}});
  r = of(all(), id);
  EXPECT_NEAR(caseOf(r, "long_always").at("compression").at("ratio").get<double>(), 40 / 29.27, 0.003);
  EXPECT_EQ(r.at("long_status"), "over");
  EXPECT_EQ(r.at("status"), "over");
  EXPECT_NEAR(caseOf(r, "short_quake").at("compression").at("n_kn").get<double>(), 48, 1e-6);  // the role's K still stands
}

// 圧縮 and 曲げ together: each told, no joining formula made up, never 「within」; over by one of them alone is over.
TEST_F(Member1, CompressionWithBendingIsToldApartAndNotJudged) {
  const auto id = member("column", {0, 0, 0}, {0, 0, 2700}, 105, 120);
  ok("set_member_check", {{"column_timber", {{"row", "ungraded/sugi"}}}, {"snow", {{"region", "general"}}},
                          {"forces", {{"role:column", {{"gp", force(10, 0, 0)}, {"s", force(0, 0, 0)}, {"w", force(0, 1.2, 1.8)}, {"k", force(0, 0, 0)}, {"source", "手計算の例"}}}}}});
  json r = of(all(), id);
  EXPECT_EQ(r.at("long_status"), "within") << r.at("reason");
  const json wind = caseOf(r, "short_wind");
  EXPECT_EQ(wind.at("status"), "not_evaluated");
  EXPECT_NE(wind.at("missing")[0].get<std::string>().find("組合せの式"), std::string::npos);
  // the weak way: Z = 120 x 105² / 6
  EXPECT_NEAR(wind.at("bending").at("ratio").get<double>(), 1.2e6 / (120.0 * 105 * 105 / 6) / (2.0 / 3 * 22.2), 6e-4);
  EXPECT_NEAR(wind.at("shear").at("ratio").get<double>(), 1.5 * 1800 / (120.0 * 105) / (2.0 / 3 * 1.8), 6e-4);
  EXPECT_EQ(r.at("status"), "not_evaluated");
  ok("set_member_check", {{"forces", {{"role:column", {{"gp", force(10, 0, 0)}, {"s", force(0, 0, 0)}, {"w", force(0, 5, 1.8)}, {"k", force(0, 0, 0)}, {"source", "手計算の例"}}}}}});
  EXPECT_EQ(caseOf(of(all(), id), "short_wind").at("status"), "over");
  // an uplift is named, not passed over
  ok("set_member_check", {{"forces", {{"role:column", {{"gp", force(5, 0, 0)}, {"s", force(0, 0, 0)}, {"w", force(0, 0, 0)}, {"k", force(9, 0, 0)}, {"source", "手計算の例"}}}}}});
  const json quake = caseOf(of(all(), id), "short_quake");
  EXPECT_EQ(quake.at("status"), "not_evaluated");
  EXPECT_NE(quake.at("missing")[0].get<std::string>().find("引抜き 4.00 kN"), std::string::npos) << quake.dump();
}

// 令第43条第6項: over 150 whatever is given.
TEST_F(Member1, ASlenderColumnIsOverByArticle43) {
  const auto id = member("column", {0, 0, 0}, {0, 0, 4000}, 90);  // λ 154
  const json r = of(all(), id);
  EXPECT_EQ(r.at("status"), "over");
  EXPECT_NE(r.at("reason").get<std::string>().find("令第43条第6項"), std::string::npos);
}

// 多雪区域: 令第82条's right-hand column, with 0.7 S and 0.35 S.
TEST_F(Member1, TheHeavySnowRegionHasItsOwnCombinations) {
  const auto id = member("column", {0, 0, 0}, {0, 0, 2700}, 105);
  ok("set_member_check", {{"column_timber", {{"row", "ungraded/sugi"}}}, {"snow", {{"region", "heavy"}, {"depth_cm", 150}, {"unit_n_m2_cm", 30}, {"source", "細則の例"}}},
                          {"forces", {{"role:column", {{"gp", force(10, 0, 0)}, {"s", force(20, 0, 0)}, {"w", force(2, 0, 0)}, {"k", force(4, 0, 0)}, {"source", "手計算の例"}}}}}});
  const json r = of(all(), id);
  ASSERT_EQ(r.at("cases").size(), 6u);
  const auto n = [&](const char* c) { return caseOf(r, c).at("compression").at("n_kn").get<double>(); };
  EXPECT_NEAR(n("long_always"), 10, 1e-9);
  EXPECT_NEAR(n("long_snow"), 24, 1e-9);
  EXPECT_NEAR(n("short_snow"), 30, 1e-9);
  EXPECT_NEAR(n("short_wind"), 12, 1e-9);
  EXPECT_NEAR(n("short_wind_snow"), 19, 1e-9);
  EXPECT_NEAR(n("short_quake"), 21, 1e-9);
  EXPECT_NEAR(caseOf(r, "long_snow").at("compression").at("allowable").get<double>(), 1.1 / 3 * 1.3 * 17.7 * bucklingFactor(2700 / (105 / std::sqrt(12.0))), 6e-4);
}

// Beams: the long-term numbers are check_beams' own; the snow and the given forces are added by hand.
TEST_F(Member1, ABeamsLongTermIsCheckBeamsAndTheSnowIsByHand) {
  roofFrame();
  ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "細則の例"}}}});
  json r = of(all(), purlin), before;
  const json beams = json::parse(allBeamChecks(m.document()));
  for (const auto& b : beams.at("beams"))
    if (b.at("id") == purlin) before = b;
  const json always = caseOf(r, "long_always");
  EXPECT_NEAR(always.at("bending").at("ratio").get<double>(), before.at("worst_span").at("bending").at("ratio").get<double>(), 0.006);
  EXPECT_NEAR(always.at("shear").at("ratio").get<double>(), before.at("worst_span").at("shear").at("ratio").get<double>(), 0.006);
  // S: 30 cm x 20 N/m² on the plan 1.0 m each side of the 母屋: 1.2 N/mm, a span of 3000; less what each eaves of 400 lifts (400^2 / 2 / 2000 of 1000)
  const double add = 0.96 * 1.2 * 3000 * 3000 / 8 / 1e6;
  const double m0 = always.at("bending").at("m_knm");
  json snow = caseOf(r, "short_snow");
  EXPECT_NEAR(snow.at("bending").at("m_knm").get<double>() - m0, add, add * 0.02);
  EXPECT_NEAR(snow.at("bending").at("allowable").get<double>(), 2.0 / 3 * 0.8 * 22.2, 6e-4);
  const double Z = 105.0 * 105 * 105 / 6;
  EXPECT_NEAR(snow.at("bending").at("stress").get<double>(), snow.at("bending").at("m_knm").get<double>() * 1e6 / Z, 0.01);
  // without 雪止め: μb = √cos(1.5 β), β = atan 0.3
  ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"no_guards", true}, {"source", "細則の例"}}}});
  const double mu = std::sqrt(std::cos(1.5 * std::atan(0.3)));
  snow = caseOf(of(all(), purlin), "short_snow");
  EXPECT_NEAR(snow.at("bending").at("m_knm").get<double>() - m0, add * mu, add * 0.02);
  // W is 未入力 until given; then it is added
  EXPECT_EQ(caseOf(r, "short_wind").at("status"), "not_evaluated");
  ok("set_member_check", {{"forces", {{"role:purlin", {{"w", {{"m_knm", 0.5}, {"q_kn", 0.7}}}, {"k", {{"m_knm", 0}, {"q_kn", 0}}}, {"source", "手計算の例"}}}}}});
  r = of(all(), purlin);
  EXPECT_NEAR(caseOf(r, "short_wind").at("bending").at("m_knm").get<double>(), m0 + 0.5, 2e-3);
  EXPECT_NEAR(caseOf(r, "short_wind").at("bending").at("allowable").get<double>(), 2.0 / 3 * 22.2, 6e-4);
  EXPECT_NEAR(caseOf(r, "short_quake").at("bending").at("m_knm").get<double>(), m0, 2e-3);
  EXPECT_EQ(r.at("status"), "within") << r.at("reason");
}

// The snow a beam hands down reaches the beam under it: a 桁 that carries a cross beam's end.
TEST_F(Member1, TheSnowReachesTheBeamsBelowThroughTheirSupports) {
  roofFrame();
  // the middle 束 now stands on a 小屋梁 between the two 桁
  const auto tie = member("roof_beam", {3000, 0, 3000}, {3000, 4000, 3000}, 120, 240);
  ok("set_load_inputs", {{"parts", {{"ceiling", {{"row", "ceiling_board"}}}}}});
  ok("set_member_check", {{"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", "細則の例"}}}});
  const json r = of(all(), tie);
  ASSERT_TRUE(r.is_object());
  const json a = caseOf(r, "long_always"), b = caseOf(r, "short_snow");
  ASSERT_TRUE(b.at("bending").is_object()) << r.dump().substr(0, 900);
  // the 束 at the middle of 4000 brings the 母屋's two half spans: 1.2 N/mm x 3000 = 3.6 kN, less what the two eaves of 400 lift (400^2 / 2 / 2000 of
  // each 1000 wide): PL/4
  EXPECT_NEAR(b.at("bending").at("m_knm").get<double>() - a.at("bending").at("m_knm").get<double>(), 3.6 * 0.96 * 4 / 4, 0.03);
}

// The port for the earthquake's and the wind's lanes: their forces are used, the person's own win.
TEST_F(Member1, ForcesAnotherCalculationGivesAreTakenAndThePersonsWin) {
  const auto id = member("column", {0, 0, 0}, {0, 0, 2700}, 105);
  ok("set_member_check", {{"column_timber", {{"row", "ungraded/sugi"}}}, {"snow", {{"region", "general"}}},
                          {"forces", {{"role:column", {{"gp", force(12, 0, 0)}, {"s", force(0, 0, 0)}, {"source", "人の入力"}}}}}});
  MemberForceMap given;
  given["member:" + id].loads["k"] = {7.0, 0.0, 0.0};
  given["member:" + id].loads["gp"] = {99.0, 0.0, 0.0};
  given["member:" + id].source = "地震力の計算";
  const json r = of(json::parse(memberChecks(m.document(), given)), id);
  EXPECT_NEAR(caseOf(r, "short_quake").at("compression").at("n_kn").get<double>(), 19, 1e-9);
  EXPECT_NE(std::find(r.at("force_sources").begin(), r.at("force_sources").end(), "地震力の計算"), r.at("force_sources").end());
  EXPECT_EQ(caseOf(r, "short_wind").at("status"), "not_evaluated");
}

// What is refused, and why; the input is kept in the file and undone in one step.
TEST_F(Member1, TheInputIsCheckedKeptAndUndone) {
  roofFrame();
  EXPECT_NE(refused({{"forces", {{"role:column", {{"gp", force(1, 0, 0)}}}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"forces", {{"role:stud", {{"gp", force(1, 0, 0)}, {"source", "x"}}}}}}).find("role:"), std::string::npos);
  EXPECT_NE(refused({{"forces", {{"member:none", {{"gp", force(1, 0, 0)}, {"source", "x"}}}}}}).find("member:"), std::string::npos);
  EXPECT_NE(refused({{"forces", {{"role:eave_beam", {{"gp", force(1, 0, 0)}, {"source", "x"}}}}}}).find("荷重の入力"), std::string::npos);
  EXPECT_NE(refused({{"forces", {{"member:" + eave, {{"k", force(1, 0, 0)}, {"source", "x"}}}}}}).find("軸力"), std::string::npos);
  EXPECT_NE(refused({{"snow", {{"region", "general"}, {"unit_n_m2_cm", 10}, {"source", "x"}}}}).find("20 N"), std::string::npos);
  EXPECT_NE(refused({{"snow", {{"depth_cm", 30}}}}).find("出典"), std::string::npos);
  EXPECT_NE(refused({{"column_timber", {{"row", "nothing"}}}}).find("nothing"), std::string::npos);
  EXPECT_EQ(m.document().settings().memberCheck, "{}");
  ok("set_member_check", {{"snow", {{"region", "general"}}}, {"forces", {{"role:column@1", {{"gp", force(12, 0, 0)}, {"source", "例"}}}}}});
  ok("set_member_check", {{"column_timber", {{"fc", 20}, {"source", "証明書の例"}}}});
  const json in = json::parse(m.document().settings().memberCheck);
  EXPECT_TRUE(in.contains("snow") && in.contains("forces") && in.contains("column_timber")) << in;
  const std::string path = testing::TempDir() + "member1_roundtrip.sbr";
  ok("save", {{"replace", true}, {"path", path}});
  ok("undo");
  EXPECT_FALSE(json::parse(m.document().settings().memberCheck).contains("column_timber"));
  ok("set_member_check", {{"snow", nullptr}, {"forces", nullptr}});
  EXPECT_EQ(m.document().settings().memberCheck, "{}");
  Modeler again;
  api::CommandApi other{again};
  const json opened = json::parse(other.execute(json{{"command", "open"}, {"args", {{"path", path}}}}.dump()));
  ASSERT_TRUE(opened.value("ok", false)) << opened;
  EXPECT_EQ(json::parse(again.document().settings().memberCheck), in);
  std::remove(path.c_str());
}

// Every number is a reference: the result says so, and the read-only tool keeps a part.
TEST_F(Member1, TheToolTellsItIsAReference) {
  roofFrame();
  const json r = ok("member_checks", {{"group", "beam"}});
  EXPECT_NE(r.at("notice").get<std::string>().find("参考値"), std::string::npos);
  EXPECT_NE(r.at("notice").get<std::string>().find("適合の判定ではありません"), std::string::npos);
  ASSERT_FALSE(r.at("members").empty());
  for (const auto& row : r.at("members")) EXPECT_EQ(row.at("group"), "beam");
  EXPECT_EQ(r.at("counts").at("column").at("not_evaluated").get<int>(), 6);
}
