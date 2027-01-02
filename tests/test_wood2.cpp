// Lane wood2 (docs/lanes/wood2.md): 告示1024号 第三 (集成材・LVL の基準強度) and 告示1113号 第2 (SWS からの qa と自沈層) read in the
// notices' own text (page images, twice), and the item numbers of 告示1347号 after 令和6年告示1005号.
#include <gtest/gtest.h>

#include <cmath>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/SillCheck.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Wood2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& c, json a = json::object()) { return json::parse(api.execute(json{{"command", c}, {"args", a}}.dump())); }
  json ok(const std::string& c, json a = json::object()) {
    const json r = run(c, a);
    EXPECT_TRUE(r.value("ok", false)) << c << ": " << r.dump().substr(0, 900);
    return r.value("result", json::object());
  }
  ObjectId member(const char* role, gp_Pnt a, gp_Pnt b, double width, double depth) {
    Modeler::MemberSpec s;
    s.start = a;
    s.end = b;
    s.section.width = width;
    s.section.depth = depth;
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
  ObjectId rim0;
  void frame(double depth = 240) {  // two floor beams 6000 long, each on three columns
    for (int line = 0; line < 2; ++line) {
      const double y = line * 4000.0;
      for (double x : {0.0, 3000.0, 6000.0}) member("column", {x, y, 540}, {x, y, 3000 - depth}, 105, 105);
      const ObjectId id = member("floor_beam", {0, y, 3000}, {6000, y, 3000}, 120, depth);
      if (line == 0) rim0 = id;
    }
  }
  json beam() {
    const json result = json::parse(allBeamChecks(m.document()));
    for (const auto& b : result.at("beams"))
      for (const auto& piece : b.at("beams"))
        if (piece == rim0) return b;
    return json();
  }
  json tableRow(const std::string& id) {
    const json all = ok("beam_timber"), table = all.at("table");
    for (const auto& r : table)
      if (r.at("id") == id) return r;
    return json();
  }
  void timber(json choice) { ok("set_beam_timber", {{"roles", {{"default", choice}}}}); }
  json rowOf(const std::string& item) {
    for (const auto& r : foundationGroundStudy(m.document()).rows)
      if (r.item == item) return json{{"value", r.value}, {"rule", r.rule}, {"result", r.result}};
    return json();
  }
};
// 24 rows of 25 cm to 6 m, 10 half turns each; `at` (m) gets `line` instead.
std::string sws(double at = 0, const std::string& line = "") {
  std::string t = "深さ(m)\tWsw(kN)\t半回転数Na\t自沈\n";
  for (int i = 1; i <= 24; ++i) {
    char b[64];
    std::snprintf(b, sizeof b, "%.2f\t1.0\t10\t\n", 0.25 * i);
    t += std::abs(0.25 * i - at) < 1e-9 ? line : std::string(b);
  }
  return t;
}
FoundationGround ground(const std::string& text, double base = 500) {
  FoundationGround g;
  std::string error;
  g.sws = normalizeSws(json{{"text", text}, {"base_depth_mm", base}}.dump(), error);
  EXPECT_EQ(error, "");
  return g;
}
}  // namespace

// ---- 告示1024号 第三 ----

TEST_F(Wood2, GlulamRowsCarryTheNoticesStrengthWithItsSource) {
  const json r = tableRow("glulam/sym/E120-F330");  // 表一
  ASSERT_TRUE(r.is_object());
  EXPECT_EQ(r.at("fc"), 25.9);
  EXPECT_EQ(r.at("ft"), 22.4);
  EXPECT_EQ(r.at("fb"), 33.0);
  EXPECT_TRUE(r.at("fs").is_null());  // by the lamina's species, not by the grade
  EXPECT_NE(r.at("source").get<std::string>().find("表一"), std::string::npos);
  EXPECT_NE(r.at("source").get<std::string>().find("https://www.mlit.go.jp/"), std::string::npos);
  EXPECT_EQ(tableRow("glulam/me/ME105-F300").at("fc"), 17.9);      // 表二
  EXPECT_EQ(tableRow("glulam/asym/E110-F315").at("fb"), 31.5);     // 表三, 正の曲げ
  EXPECT_EQ(tableRow("glulam/same/E120-F375").at("fc"), 30.1);     // 表四, 4 枚以上
  EXPECT_EQ(tableRow("glulam/same/E120-F330").at("fc"), 27.4);     // 3 枚
  EXPECT_EQ(tableRow("glulam/same/E120-F300").at("ft"), 21.9);     // 2 枚
  EXPECT_EQ(tableRow("glulam/same/E120-F300").at("e_low"), 10000);
  // the rows of lane wood1 without a number of laminae stay (a saved plan may name them), still without a strength
  EXPECT_FALSE(tableRow("glulam/same/E120").at("strength_read").get<bool>());
}

TEST_F(Wood2, LvlRowsCarryTable6AndTheLowerOfTheTwoWaysOfUse) {
  const json r = tableRow("lvl/a/120E-385FH-450FV");
  ASSERT_TRUE(r.is_object());
  EXPECT_EQ(r.at("fc"), 30.0);
  EXPECT_EQ(r.at("fb"), 33.0);        // 平使い
  EXPECT_EQ(r.at("fb_edge"), 39.0);   // 縦使い
  EXPECT_EQ(r.at("e_low"), 10500);
  EXPECT_TRUE(r.at("fs").is_null());  // by its 水平せん断区分, not by this grade
  int lvl = 0;
  const json all = ok("beam_timber"), table = all.at("table");
  for (const auto& t : table) lvl += t.at("id").get<std::string>().rfind("lvl/", 0) == 0;
  EXPECT_EQ(lvl, 66 + 22);  // lane structfig1: B種 11 × 強軸・弱軸
}

// JAS 1152:2026 表19 (異等級) and 表28 (同一等級): 超 / 以下.
TEST(Wood2Factor, TheSizeFactorFollowsTheJasTables) {
  EXPECT_DOUBLE_EQ(glulamSizeFactor(19, 100), 1.13);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(19, 105), 1.08);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(19, 240), 1.02);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(19, 300), 1.00);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(19, 330), 0.96);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(19, 2000), 0.80);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(28, 100), 1.00);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(28, 240), 0.90);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(28, 330), 0.85);
  EXPECT_DOUBLE_EQ(glulamSizeFactor(0, 330), 1.0);
}

TEST_F(Wood2, AGlulamGradeWithItsLaminaIsCheckedWithTheSizeFactor) {
  frame(240);
  timber({{"row", "glulam/sym/E120-F330"}, {"lamina", "sugi"}});
  const json b = beam();
  ASSERT_NE(b.at("status"), "not_evaluated") << b.dump().substr(0, 900);
  EXPECT_NEAR(b.at("worst_span").at("bending").at("allowable").get<double>(), 1.1 * 33.0 * 1.02 / 3, 0.006);
  EXPECT_NEAR(b.at("worst_span").at("shear").at("allowable").get<double>(), 1.1 * 2.7 / 3, 0.006);  // すぎ, 積層方向
  // 幅はぎ未評価ラミナ: x 0.6
  timber({{"row", "glulam/sym/E120-F330"}, {"lamina", "sugi"}, {"edge_joint_unrated", true}});
  EXPECT_NEAR(beam().at("worst_span").at("shear").at("allowable").get<double>(), 1.1 * 2.7 * 0.6 / 3, 0.006);
}

TEST_F(Wood2, AGlulamGradeWithoutItsLaminaStaysUnevaluatedNamingIt) {
  frame();
  timber({{"row", "glulam/sym/E120-F330"}});
  const json b = beam();
  EXPECT_EQ(b.at("status"), "not_evaluated");
  EXPECT_NE(b.at("reason").get<std::string>().find("ラミナの樹種"), std::string::npos) << b.at("reason");
}

TEST_F(Wood2, AWrongLaminaIsRefused) {
  const auto refused = [&](json c) { return !run("set_beam_timber", {{"roles", {{"default", c}}}}).value("ok", true); };
  EXPECT_TRUE(refused({{"row", "glulam/sym/E120-F330"}, {"lamina", "balsa"}}));
  EXPECT_TRUE(refused({{"row", "machine/sugi/E70"}, {"lamina", "sugi"}}));  // a sawn timber has its own Fs
  EXPECT_TRUE(refused({{"row", "lvl/a/120E-450FHV"}, {"lamina", "sugi"}}));  // 表八 is of 集成材
  EXPECT_TRUE(refused({{"row", "lvl/a/120E-450FHV"}, {"fs", 3.0}}));         // no source
}

TEST_F(Wood2, AnLvlRowTakesThePersonsFsOnly) {
  frame();
  timber({{"row", "lvl/a/120E-450FHV"}});
  EXPECT_EQ(beam().at("status"), "not_evaluated");
  timber({{"row", "lvl/a/120E-450FHV"}, {"fs", 3.0}, {"source", "材の証明書（試験の例）"}});
  const json b = beam();
  ASSERT_NE(b.at("status"), "not_evaluated") << b.dump().substr(0, 900);
  EXPECT_NEAR(b.at("worst_span").at("bending").at("allowable").get<double>(), 1.1 * 39.0 / 3, 0.006);  // no size factor
}

// Lane structfig1: 表九・表十. Every value, and the check's 1.1 Fs / 3 (表九 60V-51H: 1.32).
TEST_F(Wood2, AnLvlRowTakesItsShearClass) {
  const std::map<std::string, double> a = {{"65V-55H", 4.2}, {"60V-51H", 3.6}, {"55V-47H", 3.6}, {"50V-43H", 3.0}, {"45V-38H", 3.0}, {"40V-34H", 2.4}, {"35V-30H", 2.4}},
                                      b = {{"65V-43H", 2.8}, {"60V-40H", 2.6}, {"55V-36H", 2.4}, {"50V-33H", 2.2}, {"45V-30H", 2.0}, {"40V-26H", 1.7}, {"35V-23H", 1.5}, {"30V-20H", 1.3}, {"25V-16H", 1.0}},
                                      edge = {{"65V-43H", 4.3}, {"60V-40H", 4.0}, {"55V-36H", 3.6}, {"50V-33H", 3.3}, {"45V-30H", 3.0}, {"40V-26H", 2.6}, {"35V-23H", 2.3}, {"30V-20H", 2.0}, {"25V-16H", 1.6}};
  const auto &rowA = *timberStrengthRow("lvl/a/120E-450FHV"), &rowB = *timberStrengthRow("lvl/b/120E/strong");
  EXPECT_EQ(lvlShearClasses().size(), a.size() + b.size());
  for (const auto& [id, fs] : a) {
    EXPECT_EQ(lvlShearStrength(rowA, id), fs) << id;
    EXPECT_FALSE(lvlShearStrength(rowB, id)) << id;
  }
  for (const auto& [id, fs] : b) {
    EXPECT_EQ(lvlShearStrength(rowB, id), fs) << id;
    EXPECT_FALSE(lvlShearStrength(rowA, id)) << id;
  }
  for (const auto& c : lvlShearClasses())
    if (c.kind == 'B') EXPECT_DOUBLE_EQ(c.fs, edge.at(c.id)) << c.id;
  EXPECT_FALSE(lvlShearStrength(*timberStrengthRow("ungraded/sugi"), "60V-51H"));

  frame(300);
  timber({{"row", "lvl/a/120E-450FHV"}});
  EXPECT_NE(beam().at("reason").get<std::string>().find("水平せん断区分"), std::string::npos) << beam().at("reason");
  timber({{"row", "lvl/a/120E-450FHV"}, {"shear_class", "60V-51H"}});
  json one = beam();
  ASSERT_NE(one.at("status"), "not_evaluated") << one.dump().substr(0, 900);
  EXPECT_NEAR(one.at("worst_span").at("shear").at("allowable").get<double>(), 1.32, 0.001);
  // B種 強軸: 1.1 × 27.5 / 3 and the lower of the two ways
  timber({{"row", "lvl/b/120E/strong"}, {"shear_class", "60V-40H"}, {"e", 10000}, {"e_source", "試験の例"}});
  one = beam();
  ASSERT_NE(one.at("status"), "not_evaluated") << one.dump().substr(0, 900);
  EXPECT_NEAR(one.at("worst_span").at("bending").at("allowable").get<double>(), 1.1 * 27.5 / 3, 0.006);
  EXPECT_NEAR(one.at("worst_span").at("shear").at("allowable").get<double>(), 1.1 * 2.6 / 3, 0.006);

  const auto refused = [&](json c) { return !run("set_beam_timber", {{"roles", {{"default", c}}}}).value("ok", true); };
  EXPECT_TRUE(refused({{"row", "lvl/a/120E-450FHV"}, {"shear_class", "60V-40H"}}));       // B種's
  EXPECT_TRUE(refused({{"row", "ungraded/sugi"}, {"shear_class", "60V-51H"}}));
  EXPECT_TRUE(refused({{"row", "lvl/a/120E-450FHV"}, {"shear_class", "60V-51H"}, {"fs", 3.0}, {"source", "試験の例"}}));
  EXPECT_TRUE(refused({{"row", "lvl/b/120E/strong"}, {"bearing_class", "135B"}}));        // 表二 is of A種
  EXPECT_FALSE(refused({{"row", "lvl/a/120E-450FHV"}, {"shear_class", "60V-51H"}, {"bearing_class", "135B"}}));
  const json saved = ok("beam_timber").at("roles")[0].at("choice");
  EXPECT_EQ(saved.at("shear_class"), "60V-51H");
  EXPECT_EQ(saved.at("bearing_class"), "135B");
  EXPECT_EQ(bearingStrengthFcv(rowA, {}, "135B"), 13.5);
  EXPECT_FALSE(bearingStrengthFcv(rowA));  // nothing marked
}

TEST_F(Wood2, ThePersonsOwnStrengthBesideAGlulamRowStillWins) {  // a plan saved by lane wood1
  frame();
  timber({{"row", "glulam/sym/E120-F330"}, {"fb", 30.0}, {"fs", 3.0}, {"source", "確認申請の材料表"}});
  EXPECT_NEAR(beam().at("worst_span").at("bending").at("allowable").get<double>(), 11.0, 0.006);
}

// ---- 告示1113号 第2 ----

TEST_F(Wood2, QaFromTheTableIsUsedOnlyWhenThePersonGaveNone) {
  const json table = {{"text", sws()}, {"base_depth_mm", 500}};
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"source", "仮の報告書"}, {"sws", table}});
  EXPECT_NEAR(*foundationGroundStudy(m.document()).ground.allowableKNm2, 54, 1e-9);
  const json row = rowOf("長期許容応力度");
  EXPECT_NE(row.at("value").get<std::string>().find("告示1113号 第2"), std::string::npos) << row.dump();
  EXPECT_EQ(row.at("result"), "");
  EXPECT_FALSE(foundationGroundOf(m.document()).allowableKNm2.has_value());  // not written into the person's input
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"source", "仮の報告書"}, {"allowable_kn_m2", 30}});
  EXPECT_NEAR(*foundationGroundStudy(m.document()).ground.allowableKNm2, 30, 1e-9);
}

TEST_F(Wood2, QaFromTheTableIsNotUsedForImprovedGround) {
  ok("set_foundation_ground", {{"survey_method", "x"}, {"source", "仮の報告書"}, {"sws", {{"text", sws()}, {"base_depth_mm", 500}}},
                               {"improvement_detail", {{"type", "column"}}}});
  EXPECT_FALSE(foundationGroundStudy(m.document()).ground.allowableKNm2.has_value());
}

// ただし書: within 2 m under the base 1 kN or less, over 2 m to 5 m 500 N or less.
TEST(Wood2Sink, TheNoticesLoadsAndDepthsDecide) {
  const auto status = [](double at, const std::string& line, double base = 500) { return swsStudyOf(ground(sws(at, line), base)).settlementStatus; };
  EXPECT_EQ(status(1.0, "1.00\t1.0\t0\t自沈\n"), "needed");   // 0.5 m under the base, 1 kN: 以下
  EXPECT_EQ(status(2.5, "2.50\t1.0\t0\t自沈\n"), "needed");   // just within 2 m
  EXPECT_EQ(status(2.75, "2.75\t1.0\t0\t自沈\n"), "none");    // over 2 m, 1 kN > 500 N
  EXPECT_EQ(status(2.75, "2.75\t0.75\t0\t自沈\n"), "none");
  EXPECT_EQ(status(2.75, "2.75\t0.5\t0\t自沈\n"), "needed");
  EXPECT_EQ(status(5.5, "5.50\t0.5\t0\t自沈\n"), "needed");   // to 5 m
  EXPECT_EQ(status(5.75, "5.75\t0.5\t0\t自沈\n"), "none");    // over 5 m
  EXPECT_EQ(status(0.5, "0.50\t0.5\t0\t自沈\n"), "none");     // above the base
  EXPECT_EQ(status(1.0, "1.00\t\t0\t自沈\n"), "needed");      // the load is not read: not passed
}

TEST(Wood2Sink, ASunkReadingCountsAsNoHalfTurn) {
  const SwsStudy s = swsStudyOf(ground(sws(1.0, "1.00\t0.75\t\t自沈\n")));
  ASSERT_EQ(s.status, "ok") << s.text;
  EXPECT_NEAR(*s.nswMean, 40.0 * 7 / 8, 1e-9);
}

TEST_F(Wood2, AHarmlessSinkingLayerIsListedAndNotAsked) {
  ok("set_foundation_ground", {{"survey_method", "x"}, {"source", "仮の報告書"}, {"sws", {{"text", sws(2.75, "2.75\t0.75\t0\t自沈\n")}, {"base_depth_mm", 500}}}});
  const json layer = rowOf("自沈層");
  ASSERT_TRUE(layer.is_object());
  EXPECT_NE(layer.at("rule").get<std::string>().find("500 N"), std::string::npos) << layer.dump();
  EXPECT_EQ(layer.at("result"), "該当なし");
  EXPECT_TRUE(rowOf("沈下の検討").is_null());
}

// ---- 告示1347号 第1 第3項: 令和6年告示1005号 第四条 made 五号イ〜ニ into 五号〜八号 ----

TEST_F(Wood2, TheRebarRowsNameTheItemsAsTheyAreNow) {
  const json in = {{"type", "mat"}, {"rebar", {{"top", {{"bar", "D13"}, {"count", 1}}}, {"bottom", {{"bar", "D13"}, {"count", 1}}},
                                               {"vertical", {{"bar", "D10"}, {"pitch", 200}}}, {"slab", {{"bar", "D13"}, {"pitch", 200}}}}}};
  std::vector<FoundationRow> rows;
  addFoundationRebarRows(m.document(), in, "べた基礎", rows);
  std::string rules;
  for (const auto& r : rows) rules += r.rule + "\n";
  EXPECT_NE(rules.find("第3項五号："), std::string::npos) << rules;
  EXPECT_NE(rules.find("第3項六号："), std::string::npos) << rules;
  EXPECT_NE(rules.find("第3項七号："), std::string::npos) << rules;
  EXPECT_EQ(rules.find("五号イ"), std::string::npos) << rules;
}
