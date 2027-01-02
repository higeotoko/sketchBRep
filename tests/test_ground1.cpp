// Lane ground1 (docs/lanes/ground1.md): the SWS (スクリューウエイト貫入試験) report table, qa as 平13国交告1113号 第2 (3) 式
// (cross-checked with 審査マニュアル p.115), the layers that sink under their own load, and the ground improvement.
// The numbers below are made up for these tests: test data.
#include <gtest/gtest.h>

#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
// 12 rows of 25 cm from 0.25 m to 3.00 m, each with the given half turns (Na) per step.
std::string table(int na, double wsw = 1.0) {
  std::string t = "深さ(m)\tWsw(kN)\t半回転数Na\n";
  for (int i = 1; i <= 12; ++i) t += std::to_string(0.25 * i).substr(0, 4) + "\t" + std::to_string(wsw).substr(0, 4) + "\t" + std::to_string(na) + "\n";
  return t;
}
FoundationGround groundWith(const std::string& text, double base, double step = 25) {
  std::string error;
  const auto rows = parseSwsText(text, error);
  EXPECT_TRUE(rows) << error;
  json sws = {{"base_depth_mm", base}, {"step_cm", step}, {"rows", rows ? json::parse(*rows) : json::array()}};
  FoundationGround g;
  g.sws = sws.dump();
  return g;
}
struct Ground1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& c, json a = json::object()) { return json::parse(api.execute(json{{"command", c}, {"args", a}}.dump())); }
  json ok(const std::string& c, json a = json::object()) {
    const json r = run(c, a);
    EXPECT_TRUE(r.value("ok", false)) << c << ": " << r.dump().substr(0, 1500);
    return r.value("result", json::object());
  }
  json rowOf(const std::string& item) {
    for (const auto& r : foundationGroundStudy(m.document()).rows)
      if (r.item == item) return json{{"value", r.value}, {"rule", r.rule}, {"result", r.result}};
    return json();
  }
};
}  // namespace

// A pasted table: tabs, a header, metres, half turns per 25 cm.
TEST(Ground1Parse, ATabSeparatedReportTableIsRead) {
  std::string error;
  const auto text = parseSwsText(table(10), error);
  ASSERT_TRUE(text) << error;
  const json rows = json::parse(*text);
  ASSERT_EQ(rows.size(), 12u);
  EXPECT_NEAR(rows.at(0).at("depth_mm").get<double>(), 250, 1e-6);
  EXPECT_EQ(rows.at(0).at("half_turns").get<double>(), 10);
  EXPECT_NEAR(rows.at(0).at("wsw_kn").get<double>(), 1.0, 1e-6);
}

TEST(Ground1Parse, CommaSeparatedWithNswAndASinkColumn) {
  std::string error;
  const auto text = parseSwsText("depth_mm,Wsw_kN,Nsw,自沈\n250,0.5,0,自沈\n500,1.0,80,\n", error);
  ASSERT_TRUE(text) << error;
  const json rows = json::parse(*text);
  ASSERT_EQ(rows.size(), 2u);
  EXPECT_TRUE(rows.at(0).at("sinks").get<bool>());
  EXPECT_FALSE(rows.at(1).at("sinks").get<bool>());
  EXPECT_EQ(rows.at(1).at("nsw").get<double>(), 80);
}

TEST(Ground1Parse, AnUnreadableTableIsRefusedWithTheLine) {
  std::string error;
  EXPECT_FALSE(parseSwsText("深さ\tWsw\n0.25\tabc\n", error));
  EXPECT_NE(error.find("2"), std::string::npos) << error;
}

// qa = 30 + 0.6 Nsw (kN/m2), Nsw: the mean over 2 m under the foundation's bottom of the half turns per metre.
TEST(Ground1Qa, IsTheNoticesFormulaOverTheTwoMetresUnderTheBase) {
  // Na 10 per 25 cm = Nsw 40 per metre: qa = 30 + 0.6 x 40 = 54
  const SwsStudy s = swsStudyOf(groundWith(table(10), 500));
  ASSERT_EQ(s.status, "ok") << s.text;
  EXPECT_NEAR(*s.nswMean, 40, 1e-9);
  EXPECT_NEAR(*s.qa, 54, 1e-9);
  EXPECT_NE(s.formula.find("30"), std::string::npos);
  EXPECT_NE(s.formula.find("0.6"), std::string::npos);
  EXPECT_EQ(s.rowsUsedCount, 8u);  // 2 m / 25 cm
}

TEST(Ground1Qa, AnNswOver150CountsAs150) {
  const SwsStudy s = swsStudyOf(groundWith(table(50), 500));  // 200 per metre -> 150
  EXPECT_NEAR(*s.nswMean, 150, 1e-9);
  EXPECT_NEAR(*s.qa, 30 + 0.6 * 150, 1e-9);
}

// The rows are weighted by how much of each lies in the 2 m (a base between two readings).
TEST(Ground1Qa, ABaseBetweenReadingsWeighsTheRowsByTheirOverlap) {
  std::string t = "深さ(m)\tWsw(kN)\tNsw\n";
  for (int i = 1; i <= 12; ++i) t += std::to_string(0.25 * i).substr(0, 4) + "\t1.0\t" + (i == 2 ? "100" : "40") + "\n";
  const SwsStudy s = swsStudyOf(groundWith(t, 400));  // the row at 0.50 m (layer 250-500) overlaps 100 mm
  ASSERT_EQ(s.status, "ok") << s.text;
  EXPECT_NEAR(*s.nswMean, (100.0 * 100 + 1900.0 * 40) / 2000, 1e-9);
}

TEST(Ground1Qa, ATableThatDoesNotReachTwoMetresIsUndecidedNamingWhatIsMissing) {
  const SwsStudy s = swsStudyOf(groundWith(table(10), 1500));  // 1.5 m + 2 m = 3.5 m, the table ends at 3.0 m
  EXPECT_EQ(s.status, "undecided");
  EXPECT_FALSE(s.qa.has_value());
  EXPECT_NE(s.text.find("2 m"), std::string::npos) << s.text;
}

TEST(Ground1Qa, NoBaseDepthIsUndecidedNamingIt) {
  FoundationGround g = groundWith(table(10), 500);
  json j = json::parse(g.sws);
  j.erase("base_depth_mm");
  g.sws = j.dump();
  const SwsStudy s = swsStudyOf(g);
  EXPECT_EQ(s.status, "undecided");
  EXPECT_NE(s.text.find("基礎の底"), std::string::npos) << s.text;
}

// A layer that sank under the rod's own load: a 沈下の検討 is asked, 未判定 until a person records it.
TEST(Ground1Sink, ASinkingLayerAsksForASettlementReviewUntilItIsRecorded) {
  std::string t = table(10);
  t += "3.25\t0.5\t0\t自沈\n";
  FoundationGround g = groundWith(t, 500);
  SwsStudy s = swsStudyOf(g);
  ASSERT_EQ(s.sinkCount, 1u) << s.text;
  EXPECT_EQ(s.settlementStatus, "needed");
  g.settlementReview = json{{"text", "沈下量を計算し 20 mm"}, {"source", "設計者の計算書"}}.dump();
  s = swsStudyOf(g);
  EXPECT_EQ(s.settlementStatus, "recorded");
}

TEST(Ground1Sink, NoSinkingLayerNeedsNoReview) {
  EXPECT_EQ(swsStudyOf(groundWith(table(10), 500)).settlementStatus, "none");
}

// Through the commands and the 基礎・地盤説明書.
TEST_F(Ground1, ThePastedTableGivesQaAndRowsInTheStatement) {
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"source", "テスト用の仮の報告書"},
                               {"sws", {{"text", table(10)}, {"base_depth_mm", 500}}}});
  const json study = ok("sws_study");
  EXPECT_NEAR(study.at("qa_kn_m2").get<double>(), 54, 1e-9) << study.dump();
  EXPECT_EQ(study.at("rows_used").size(), 8u);
  const json row = rowOf("SWS 試験からの qa");
  ASSERT_TRUE(row.is_object());
  EXPECT_NE(row.at("value").get<std::string>().find("54"), std::string::npos) << row.dump();
  EXPECT_NE(row.at("rule").get<std::string>().find("1113"), std::string::npos);
}

TEST_F(Ground1, AnImprovementIsRecordedByNameAndItsSizeIsEitherGivenOrNotGiven) {
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"source", "テスト用の仮の報告書"},
                               {"improvement_detail", {{"type", "column"}, {"design", "改良設計書 No.1（テスト）"}}}});
  json row = rowOf("地盤改良");
  ASSERT_TRUE(row.is_object());
  EXPECT_NE(row.at("value").get<std::string>().find("柱状"), std::string::npos) << row.dump();
  EXPECT_NE(row.at("value").get<std::string>().find("寸法 未入力"), std::string::npos) << row.dump();
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"source", "テスト用の仮の報告書"},
                               {"improvement_detail", {{"type", "column"}, {"diameter_mm", 600}, {"length_mm", 3000}, {"design", "改良設計書 No.1（テスト）"}}}});
  row = rowOf("地盤改良");
  EXPECT_NE(row.at("value").get<std::string>().find("600"), std::string::npos) << row.dump();
  EXPECT_EQ(row.at("value").get<std::string>().find("寸法 未入力"), std::string::npos) << row.dump();
}

TEST_F(Ground1, AnUnknownImprovementTypeIsRefused) {
  EXPECT_FALSE(run("set_foundation_ground", {{"survey_method", "x"}, {"source", "y"}, {"improvement_detail", {{"type", "magic"}}}}).value("ok", true));
}
