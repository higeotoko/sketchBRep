// Lane struct1 (docs/lanes/structurecalc.md): the chapters put into one branch and joined with the public line: one reading of the snow and
// of the columns' timber, the weaker way of a glulam bent upward, and the same thing compared from chapter to chapter.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <nlohmann/json.hpp>
#include <string>
#include <tuple>
#include <vector>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/BeamCheck.h"
#include "sbr/doc/MemberCheck.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/PostCheck.h"
#include "sbr/doc/StructuralChain.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct Struct1 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& command, json args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  test::LinkCall call() {
    return [this](const std::string& c, json a) { return ok(c, std::move(a)); };
  }
  void column() {
    Modeler::MemberSpec s;
    s.start = {0, 0, 0}, s.end = {0, 0, 2700};
    s.section.width = s.section.depth = 120;
    s.role = "column", s.materialClass = "timber";
    ASSERT_TRUE(m.createMember(s));
  }
  static json one(const json& agreement, const std::string& what) {
    for (const auto& a : agreement)
      if (a.at("what") == what) return a;
    ADD_FAILURE() << "no " << what << " in " << agreement.dump().substr(0, 1500);
    return {{"state", ""}, {"values", json::array()}, {"text", ""}};
  }
};
}  // namespace

// The glulam's column bends a way nobody knows: the axial check and the section check take the same, lower Fb.
TEST_F(Struct1, TheColumnsTimberIsReadOnce) {
  column();
  ok("set_column_post_check", {{"column_timber", {{"row", "glulam/sym/E105-F300"}}}, {"snow", {{"region", "general"}, {"depth_cm", 30}, {"source", test::kLinkSource}}}});
  const ColumnTimber t = columnTimberFrom(m.document(), R"({"column_timber":{"row":"glulam/sym/E105-F300"}})", "部材の検定");
  EXPECT_DOUBLE_EQ(t.fb, 30);
  EXPECT_DOUBLE_EQ(t.fbAt(120), 21.6);  // 幅方向, no 寸法調整係数
  const json posts = json::parse(postChecks(m.document())), members = json::parse(memberChecks(m.document()));
  EXPECT_EQ(posts.at("conditions").at("timber"), members.at("column_timber").at("text"));
  EXPECT_NE(posts.at("conditions").at("timber").get<std::string>().find("低い方"), std::string::npos);
  EXPECT_EQ(posts.at("conditions").at("snow_n_m2"), 600);
  EXPECT_EQ(members.at("snow").at("n_per_m2"), 600);
  EXPECT_EQ(memberSnow(m.document()).region, "general");  // the beams' further checks too, typed in the columns' window
}

// 非対称異等級構成集成材: bent upward (吹上げ) it has 負の曲げ's Fb.
TEST_F(Struct1, ABeamBentUpwardHasTheLowerFb) {
  const auto* row = timberStrengthRow("glulam/asym/E110-F315");
  ASSERT_NE(row, nullptr);
  EXPECT_DOUBLE_EQ(row->fb, 31.5);
  EXPECT_DOUBLE_EQ(lowerFb(*row), 24);
  const auto* even = timberStrengthRow("glulam/sym/E105-F300");
  ASSERT_NE(even, nullptr);
  EXPECT_DOUBLE_EQ(lowerFb(*even), even->fb);
}

// A depth that is only a candidate decides no region, in the axial check either.
TEST_F(Struct1, ACandidateDepthDecidesNoSnowRegion) {
  ok("set_project_outline", {{"items", {{"address", "北海道函館市架空町1番1"}}}});
  column();
  json posts = json::parse(postChecks(m.document()));
  EXPECT_EQ(posts.at("conditions").at("snow_region"), "") << posts.at("conditions").dump();
  ok("set_site_region", {{"accept", {"snow"}}});
  posts = json::parse(postChecks(m.document()));
  EXPECT_EQ(posts.at("conditions").at("snow_region"), "general");
  ok("set_column_post_check", {{"snow", {{"depth_cm", 120}, {"source", test::kLinkSource}}}});  // 1 m or more, against the site's
  posts = json::parse(postChecks(m.document()));
  EXPECT_EQ(posts.at("conditions").at("snow_region"), "");
}

// The same force, snow, timber and concrete in every chapter; a value typed in one chapter only is told, and nothing is within.
TEST_F(Struct1, TheChaptersAreOfOneHouse) {
  test::linkHouse(m, call());
  test::linkLoads(call());
  ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"source", test::kLinkSource}});
  const auto compared = [&] {
    StructuralChain chain(m.document());
    return json::parse(structuralAgreement(chain));
  };
  const json before = compared();
  for (const auto& a : before) EXPECT_NE(a.at("state"), "different") << a.dump();
  for (const char* what : {"1階の地震層せん断力", "2階の地震層せん断力", "1階の風圧力（X 方向）", "2階の風圧力（Y 方向）", "多雪区域かどうか", "積雪荷重（水平面 1 ㎡）", "速度圧 q", "建築物の高さ",
                           "柱の圧縮の基準強度 Fc", "基礎のコンクリートの設計基準強度", "地盤の長期の許容応力度"})
    EXPECT_EQ(one(before, what).at("state"), "same") << one(before, what).dump();
  EXPECT_EQ(one(before, "1階の地震層せん断力").at("values").size(), 3u);  // 重さと地震力・鉛直構面・転倒
  ok("set_wall_line_inputs", {{"inputs", test::linkWallInputs({{"1", {{"qe_kn", 33}, {"qe_source", test::kLinkSource}}}})}});
  ok("set_member_check", {{"column_timber", {{"row", "ungraded/hinoki"}}}});
  const json all = ok("structural_checks");
  const json &force = one(all.at("agreement"), "1階の地震層せん断力"), &timber = one(all.at("agreement"), "柱の圧縮の基準強度 Fc");
  EXPECT_EQ(force.at("state"), "different") << force.dump();
  EXPECT_NE(force.at("text").get<std::string>().find("33"), std::string::npos);
  EXPECT_EQ(timber.at("state"), "different") << timber.dump();
  EXPECT_NE(all.at("status"), "within");
  int told = 0;
  for (const auto& x : all.at("missing")) told += x.at("chapter") == "agreement";
  EXPECT_EQ(told, 3) << all.at("missing").dump().substr(0, 2000);  // the force, Fc and Fb
}

// The lanes' settings in a file of another shape: each chapter answers, and none is within by it.
TEST_F(Struct1, SettingsOfAnotherShapeAreAnswered) {
  test::linkHouse(m, call());
  test::linkLoads(call());
  const json whole = json::parse(serializeDocument(m.document()));
  const auto opened = [&](const char* key, const std::string& value, std::initializer_list<const char*> chapters) {
    json file = whole;
    file[key] = value;
    Document d;
    if (!deserializeDocument(file.dump(), d)) return;  // refused: an answer too
    StructuralChain chain(d);
    for (const char* id : chapters) {
      std::string text;
      EXPECT_NO_THROW(text = chain.answer(id)) << key << " " << value << " " << id;
      EXPECT_NE(json::parse(text).value("status", std::string("not_evaluated")), "within") << key << " " << value << " " << id;
    }
  };
  for (const char* v : {R"({"storeys":5})", R"({"storeys":{"1":5}})", R"({"drift":[1]})", R"({"wind_torsion":"x"})", R"([1])"}) opened("wallLineInputs", v, {"wall_lines"});
  for (const char* v : {R"({"columns":[1]})", R"({"sill":5})", R"({"concrete":{"fc":"x"}})", R"({"bolts":3})", R"({"lines":{"X@0":5}})"}) opened("sillCheck", v, {"sill"});
  for (const char* part : {"post_check", "joint_check", "beam_detail", "foundation_pressure", "foundation_beams", "eave_check", "floor_diaphragm", "wind_load"})
    for (const char* v : {"5", "[1]", R"({"columns":5,"snow":[1],"joints":3,"walls":[2],"storeys":7,"extras":4,"live":"x","ends":1,"beams":5})"}) {
      json outline = json::parse(whole.at("projectOutline").get<std::string>());
      outline[part] = json::parse(v);
      opened("projectOutline", outline.dump(), {"posts", "joints", "pressure"});
    }
}

// Every chapter's inputs given: the whole is 「参考値内」, by the same forces, weights and materials; with one input taken away, not.
TEST_F(Struct1, AHouseWithEveryInputIsWithinAndEachInputIsNeeded) {
  test::linkHouse(m, call(), true);
  test::linkLoads(call());
  test::linkEverything(call());
  const json all = ok("structural_checks");
  if (const char* file = std::getenv("SBR_STRUCT1_OUT")) EXPECT_TRUE(m.save(file).ok());  // for its 構造計算書 in the app, when asked
  EXPECT_EQ(all.at("status"), "within") << all.at("missing").dump().substr(0, 1500) << all.at("over").dump().substr(0, 1500);
  EXPECT_TRUE(all.at("missing").empty());
  EXPECT_EQ(all.at("chapters").size(), 15u);  // lane structmerge1: windbeam1's too
  for (const auto& c : all.at("chapters")) EXPECT_EQ(c.at("status"), "within") << c.at("title");
  for (const auto& a : all.at("agreement")) EXPECT_NE(a.at("state"), "different") << a.dump();  // "one": typed once, taken by the other chapter
  EXPECT_EQ(all.at("agreement").size(), 18u);

  // The weights: what the columns bring to the ground is what the contact pressure takes, less the first floor's own (straight on the 大引).
  const json posts = json::parse(chainAnswer(m.document(), "posts")), pressure = json::parse(chainAnswer(m.document(), "pressure"));
  double dead = 0, live = 0;
  for (const auto& w : pressure.at("weights")) {
    const bool first = w.at("name").get<std::string>().find("1FLの") != std::string::npos && w.at("part") != "天井";
    if (first) continue;
    (w.at("part") == "積載" ? live : dead) += w.at("part") == "積載" ? w.at("long_kn").get<double>() : w.at("dead_kn").get<double>();
  }
  const json& balance = posts.at("balance");
  EXPECT_NEAR(balance.at("applied_g_kn").get<double>() + balance.at("straight_kn").get<double>(), dead, dead * 0.005);
  EXPECT_NEAR(balance.at("applied_p_kn").get<double>(), live, live * 0.005);
  EXPECT_TRUE(balance.at("ok").get<bool>());
  // 地盤と材料's mean pressure takes the same weight and the same γ.
  double over = 0;
  for (const auto& r : pressure.at("regions")) over += r.at("building_kn").get<double>();
  const json contact = json::parse(chainAnswer(m.document(), "ground")).at("contact");
  EXPECT_NEAR(contact.at("long").at("total_kn").get<double>(), over + 24 * contact.at("concrete_volume_m3").get<double>(), 0.01);

  // One input away: that chapter says 未評価, and so does the whole.
  const std::vector<std::tuple<std::string, json, std::string>> away = {
      {"set_seismic_inputs", {{"others", {{"roof_frame", nullptr}}}}, "seismic"},
      {"set_wind_load", {{"roughness", nullptr}}, "wind"},
      {"set_floor_diaphragm", {{"surfaces", nullptr}}, "diaphragm"},
      {"set_column_joint_check", {{"capacity", nullptr}}, "joints"},
      {"set_beam_timber", {{"roles", json::object()}}, "beams"},
      {"set_beam_detail", {{"joints", nullptr}}, "beam_details"},
      {"set_wind_beam", {{"sag", nullptr}}, "wind_beams"},
      {"set_column_post_check", {{"column_timber", nullptr}}, "posts"},
      {"set_sill_check", {{"cone", nullptr}}, "sill"},
      {"set_eave_check", {{"roofing", nullptr}}, "eaves"},
      {"set_foundation_pressure", {{"concrete_unit", nullptr}}, "pressure"},
  };
  for (const auto& [command, args, chapter] : away) {
    ok(command, args);
    const json now = ok("structural_checks");
    EXPECT_EQ(now.at("status"), "not_evaluated") << command;
    for (const auto& c : now.at("chapters"))
      if (c.at("id") == chapter) EXPECT_EQ(c.at("status"), "not_evaluated") << command << " " << c.dump().substr(0, 600);
    m.undo();
  }
}
