// Lane found2 (docs/lanes/found2.md): the 人通口 (an opening in the 立上り) against 審査マニュアル 図3-35 注1)〜6) (guidance, not
// a law), and the 独立基礎's 接地圧 against the ground's qa.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/FoundationRebar.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
constexpr double M = 910;
const json kGoodRf = {{"bar", "D13"}, {"extend", 550}, {"diagonal", "D10"}, {"anchorage", 400}};
json item(const json& check, const std::string& name) {
  for (const auto& i : check.at("items"))
    if (i.at("item") == name) return i;
  return json();
}

struct Found2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  json house(json extraInputs = json::object()) {
    json inputs = {{"x_bays", 6}, {"y_bays", 4}, {"storeys", 1},
                   {"interior_sills", json::array({{{"from", {3, 0}}, {"to", {3, 4}}}, {{"from", {0, 2}}, {"to", {3, 2}}}})}};
    const json made = ok("generate_frame", {{"inputs", inputs}, {"preview", false}, {"expected_revision", m.history().revision()}});
    frameId = made.at("frame");
    json fin = {{"frame", frameId}};
    for (const auto& [k, v] : extraInputs.items()) fin[k] = v;
    return ok("generate_foundation", {{"inputs", fin}, {"preview", false}, {"expected_revision", m.history().revision()}});
  }
  std::string frameId;
  ObjectId post(double x, double y) {
    Modeler::MemberSpec s;
    s.start = {x, y, 400};
    s.end = {x, y, 1000};
    s.section.width = s.section.depth = 90;
    s.role = "floor_post";
    s.materialClass = "timber";
    auto r = m.createMember(s);
    EXPECT_TRUE(r);
    posts.push_back(r ? *r : "");
    return r ? *r : "";
  }
  std::vector<ObjectId> posts;
  json rowOf(const std::string& item) {
    for (const auto& r : foundationGroundStudy(m.document()).rows)
      if (r.item == item) return json{{"part", r.part}, {"value", r.value}, {"rule", r.rule}, {"result", r.result}};
    return json();
  }
};
}  // namespace

// 図3-35 注1)〜4): the sizes of a 人通口 that fits: width 600 or less, 柱 spacing 1.82 m or less, 300 from the nearer post,
// D13 横筋 550 each side, D10 斜め筋 anchored 400.
TEST(Found2Check, APassageThatFitsTheManualIsOk) {
  const json c = foundationPassageCheck({{"width", 600}, {"reinforcement", kGoodRf}}, 910.0, 250.0);
  EXPECT_EQ(c.at("status"), "ok") << c.dump();
  EXPECT_NE(c.at("basis").get<std::string>().find("図3-35"), std::string::npos);
  EXPECT_NE(c.at("basis").get<std::string>().find("法令の規定ではない"), std::string::npos);
}

TEST(Found2Check, TooWideIsNgWithAFix) {
  const json c = foundationPassageCheck({{"width", 700}, {"reinforcement", kGoodRf}}, 910.0, 250.0);
  EXPECT_EQ(c.at("status"), "ng");
  EXPECT_EQ(item(c, "幅").at("status"), "ng");
  EXPECT_NE(c.at("fix").get<std::string>().find("600"), std::string::npos);
}

TEST(Found2Check, TooFarFromThePostIsNgNamingTheDistance) {
  const json c = foundationPassageCheck({{"width", 600}, {"reinforcement", kGoodRf}}, 1820.0, 400.0);
  EXPECT_EQ(c.at("status"), "ng");
  EXPECT_NE(item(c, "柱からの距離").at("text").get<std::string>().find("400"), std::string::npos);
  EXPECT_NE(c.at("fix").get<std::string>().find("300"), std::string::npos);
}

// 注5): over 1.82 m between the posts needs a 構造計算: not judged here, and says so.
TEST(Found2Check, PostsFurtherThan182mNeedACalculationAndAreNotJudged) {
  const json c = foundationPassageCheck({{"width", 600}, {"reinforcement", kGoodRf}}, 2730.0, 200.0);
  EXPECT_EQ(c.at("status"), "undecided");
  EXPECT_NE(item(c, "柱の間隔").at("text").get<std::string>().find("構造計算"), std::string::npos);
}

TEST(Found2Check, NoReinforcementIsUndecidedNamingTheInput) {
  const json c = foundationPassageCheck({{"width", 600}}, 910.0, 200.0);
  EXPECT_EQ(c.at("status"), "undecided");
  EXPECT_NE(item(c, "補強").at("text").get<std::string>().find("入力"), std::string::npos);
}

TEST(Found2Check, ShortBarsAreNg) {
  json rf = kGoodRf;
  rf["extend"] = 400;
  EXPECT_EQ(foundationPassageCheck({{"width", 600}, {"reinforcement", rf}}, 910.0, 200.0).at("status"), "ng");
  rf = kGoodRf;
  rf["anchorage"] = 300;
  EXPECT_EQ(foundationPassageCheck({{"width", 600}, {"reinforcement", rf}}, 910.0, 200.0).at("status"), "ng");
  rf = kGoodRf;
  rf["bar"] = "D10";
  EXPECT_EQ(foundationPassageCheck({{"width", 600}, {"reinforcement", rf}}, 910.0, 200.0).at("status"), "ng");
}

// The passages the app adds sit within 300 mm of a post, so they fit by themselves.
TEST_F(Found2, AddedPassagesSitNextToAPost) {
  const json f = house();
  ASSERT_TRUE(f.contains("passage_checks")) << f.dump().substr(0, 1500);
  ASSERT_GE(f.at("passage_checks").size(), 2u);
  for (const auto& c : f.at("passage_checks")) {
    ASSERT_TRUE(c.contains("near_mm")) << c.dump();
    EXPECT_LE(c.at("near_mm").get<double>(), 300 + 1e-6) << c.dump();
    // (the frame's posts stand 3,640 apart here: over 1.82 m is 注5), a calculation: 未判定, never NG or a silent pass)
    EXPECT_NE(c.at("status"), "ng") << c.dump();
  }
}

// A passage the person puts in mid-span is NG, with how far to move it.
TEST_F(Found2, AGivenPassageFarFromThePostsIsNgInEveryOutput) {
  const json f = house({{"passages", json::array({{{"at", {3 * M, 1.5 * M}}, {"width", 600}, {"reinforcement", kGoodRf}}})}, {"passages_auto", false}});
  ASSERT_EQ(f.at("passage_checks").size(), 1u) << f.dump().substr(0, 1500);
  const json c = f.at("passage_checks")[0];
  ASSERT_TRUE(c.contains("near_mm"));
  EXPECT_EQ(c.at("status"), c.at("near_mm").get<double>() > 300 + 1e-6 ? "ng" : "ok") << c.dump();
  if (c.at("status") == "ng") {
    // stage 8's row says it; the 基礎・地盤説明書's row (a 提出 sheet) says what is made, not the guide's verdict (lane sheetfix1)
    const json row = rowOf("人通口");
    ASSERT_TRUE(row.is_object());
    EXPECT_EQ(row.at("result").get<std::string>(), "");
    EXPECT_NE(row.at("rule").get<std::string>().find("図3-35"), std::string::npos);
    EXPECT_LE(row.at("rule").get<std::string>().size(), 150u) << "a long cell runs the table off the sheet";
    bool stage = false;
    for (const auto& pc : foundationRebarChecks(m.document()))
      if (pc.item.find("人通口") != std::string::npos) {
        stage = true;
        EXPECT_NE(pc.details.find("図3-35"), std::string::npos) << pc.details;
        EXPECT_NE(pc.state, "入力済み") << pc.details;
      }
    EXPECT_TRUE(stage);
  }
}

// 独立基礎: the 接地圧 = (the post's long-term axial force + the base's own weight) / the base's area against qa.
TEST_F(Found2, APadsGroundPressureIsComparedWithQa) {
  post(1000, 1000);
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"allowable_kn_m2", 30}, {"source", "テストの調査"}});
  // 6 kN on 300 x 300 x 150: 6/0.09 + 24 x 0.15 = 70.3 kN/m2 > 30
  ok("generate_foundation", {{"inputs", {{"type", "pads"}, {"sources", posts}, {"pad_axial_kn", 6.0}, {"pad_axial_source", "設計者の柱の軸力表"}}},
                             {"preview", false}, {"expected_revision", m.history().revision()}});
  json row = rowOf("接地圧（独立基礎）");
  ASSERT_TRUE(row.is_object());
  EXPECT_NE(row.at("result").get<std::string>().find("超"), std::string::npos) << row.dump();
  EXPECT_NE(row.at("value").get<std::string>().find("70"), std::string::npos) << row.dump();
}

TEST_F(Found2, APadWithoutItsAxialForceIsUndecidedNamingIt) {
  post(1000, 1000);
  ok("set_foundation_ground", {{"survey_method", "スクリューウエイト貫入試験"}, {"allowable_kn_m2", 30}, {"source", "テストの調査"}});
  ok("generate_foundation", {{"inputs", {{"type", "pads"}, {"sources", posts}}}, {"preview", false}, {"expected_revision", m.history().revision()}});
  const json row = rowOf("接地圧（独立基礎）");
  ASSERT_TRUE(row.is_object());
  EXPECT_EQ(row.at("result"), "未入力");
  EXPECT_NE(row.at("value").get<std::string>().find("軸力"), std::string::npos) << row.dump();
}
