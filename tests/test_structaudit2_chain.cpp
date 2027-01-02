// Audit structaudit2 (chain): a value typed by the person goes before the one the chapter before worked out. When it is on the unsafe side
// of it, the two are told side by side (照合) and the whole is not 以内. Every number here is made up.
#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"
#include "sbr/doc/StructuralRoute.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
json told(json j) {
  j["source"] = test::kLinkSource;
  return j;
}

class StructAudit2Chain : public ::testing::Test {
 protected:
  Modeler m;
  api::CommandApi api{m};
  json ok(const std::string& tool, const json& args = json::object()) {
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
    EXPECT_TRUE(r.value("ok", false)) << tool << ": " << r.dump().substr(0, 600);
    return r.value("result", json::object());
  }
  // The house is made once and opened again for each test.
  void SetUp() override {
    static std::string kept;
    if (!kept.empty()) {
      ASSERT_TRUE(m.load(kept).ok());
      return;
    }
    const test::LinkCall call = [this](const std::string& tool, json args) { return ok(tool, args); };
    test::linkHouse(m, call);
    test::linkLoads(call);
    ok("set_foundation_ground", {{"allowable_kn_m2", 50}, {"source", test::kLinkSource}});
    ok("set_foundation_pressure", {{"concrete_unit", told({{"kn_m3", 24}})}});
    if (HasFailure()) return;
    const std::string file = ::testing::TempDir() + "structaudit2_chain_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".sbr";
    if (m.save(file).ok()) kept = file;
  }
  json chapter(const std::string& id) { return json::parse(chainAnswer(m.document(), id)); }
  // A copy: `for (x : chapter(id).at(key))` would walk through what is gone already.
  json rows(const std::string& id, const std::string& key) { return chapter(id).at(key); }
  // The names of the 照合 that are "different": all of them at once, for the whole chain is worked out for it.
  std::vector<std::string> different() {
    StructuralChain chain(m.document());
    std::vector<std::string> out;
    const json all = json::parse(structuralAgreement(chain));
    for (const auto& a : all)
      if (a.at("state") == "different") out.push_back(a.at("what"));
    return out;
  }
  static bool has(const std::vector<std::string>& all, const std::string& what) {
    return std::any_of(all.begin(), all.end(), [&](const std::string& one) { return one.rfind(what, 0) == 0; });
  }
};
}  // namespace

// Nothing typed over the chain: no chapter tells a difference.
TEST_F(StructAudit2Chain, AHouseWithNothingTypedOverTheChainHasNoDifference) {
  EXPECT_TRUE(different().empty());
  for (const auto& id : structuralChapters()) EXPECT_FALSE(chapter(id).contains("differs")) << id << chapter(id).value("differs", json()).dump();
}

TEST_F(StructAudit2Chain, ASmallerForceTypedForThePlaneIsTold) {
  json lines = json::array(), larger = json::array();
  for (const auto& s : rows("diaphragm", "storeys"))
    for (const auto& dir : s.at("directions"))
      for (const auto& l : dir.at("lines")) {
        const json one = told({{"storey", s.at("name")}, {"direction", dir.at("direction")}, {"at_mm", l.at("at_mm")}, {"k_kn", 0.1}, {"w_kn", 0.1}});
        lines.push_back(one);
        larger.push_back(one);
        larger.back()["k_kn"] = 900, larger.back()["w_kn"] = 900;
      }
  ASSERT_FALSE(lines.empty());
  ok("set_floor_diaphragm", {{"lines", lines}});
  const auto told1 = different();
  EXPECT_TRUE(has(told1, "壁線の負担の力（地震時）"));
  EXPECT_TRUE(has(told1, "壁線の負担の力（暴風時）"));
  const json all = ok("structural_checks");
  EXPECT_NE(all.at("status"), "within");
  bool said = false;
  for (const auto& x : all.at("missing")) said = said || x.at("chapter") == "agreement";
  EXPECT_TRUE(said);
  // a greater one is the safe side: theirs goes first, and nothing is told
  ok("set_floor_diaphragm", {{"lines", larger}});
  const auto told2 = different();
  EXPECT_FALSE(has(told2, "壁線の負担の力"));
}

TEST_F(StructAudit2Chain, WhatLessensThePullIsTold) {
  const json floors = chapter("wall_lines").at("storeys");
  json ratios = json::object();
  for (const auto& s : floors) ratios[s.at("floor").get<std::string>()] = told({{"X", 0.01}, {"Y", 0.01}});
  ok("set_column_joint_check", {{"axial", {{"role:column", told({{"n_kn", 100}})}, {"role:through_column", told({{"n_kn", 100}})}}}});
  const auto told3 = different();
  EXPECT_TRUE(has(told3, "引抜きを押さえる柱の軸力"));
  ok("set_column_joint_check", {{"axial", {{"role:column", nullptr}, {"role:through_column", nullptr}}}});
  EXPECT_TRUE(different().empty());
  ok("set_column_joint_check", {{"storey_ratio", ratios}});
  const auto told4 = different();
  EXPECT_TRUE(has(told4, "階の検定比"));
}

TEST_F(StructAudit2Chain, ASmallerForceTypedForTheColumnsIsTold) {
  const json weak = told({{"k_kn", 0}, {"w_kn", 0}}), light = told({{"gp_kn", 0.1}, {"s_kn", 0.1}});
  ok("set_column_post_check", {{"columns", {{"role:column", weak}, {"role:through_column", weak}}}});
  const auto told5 = different();
  EXPECT_TRUE(has(told5, "壁が柱へ入れる圧縮（地震時）"));
  EXPECT_TRUE(has(told5, "壁が柱へ入れる圧縮（暴風時）"));
  EXPECT_FALSE(has(told5, "柱の軸力 G＋P"));
  ok("set_column_post_check", {{"columns", {{"role:column", nullptr}, {"role:through_column", nullptr}}}});
  ok("set_column_post_check", {{"columns", {{"role:column", light}, {"role:through_column", light}}}});
  const auto told6 = different();
  EXPECT_TRUE(has(told6, "柱の軸力 G＋P"));
  EXPECT_TRUE(has(told6, "柱の軸力 S"));
}

TEST_F(StructAudit2Chain, ASmallerForceTypedForTheMembersIsTold) {
  const json none = {{"n_kn", 0.1}, {"m_knm", 0}, {"q_kn", 0}};
  ok("set_member_check", {{"forces", {{"role:column", told({{"gp", none}, {"k", none}})}, {"role:through_column", told({{"gp", none}, {"k", none}})}}}});
  const auto told7 = different();
  EXPECT_TRUE(has(told7, "柱の軸力 G＋P"));
  EXPECT_TRUE(has(told7, "柱の軸力 K"));
}

TEST_F(StructAudit2Chain, ALighterFoundationIsTold) {
  json low = json::object();
  for (const auto& s : rows("pressure", "storeys")) low[s.at("name").get<std::string>()] = told({{"height_m", 0.5}});
  ok("set_foundation_pressure", {{"storeys", low}});
  const auto told8 = different();
  EXPECT_TRUE(has(told8, "転倒に使う階の高さ"));
  for (auto& [name, one] : low.items()) one = nullptr;
  ok("set_foundation_pressure", {{"storeys", low}});
  EXPECT_TRUE(different().empty());
  ok("set_foundation_pressure", {{"live", told({{"n_m2", 100}})}});
  const auto told9 = different();
  EXPECT_TRUE(has(told9, "床の積載荷重"));
  ok("set_foundation_pressure", {{"live", nullptr}});
  ok("set_ground_stress", {{"loads", told({{"building_long_kn", 1}, {"building_short_kn", 1}})}});
  const auto told10 = different();
  EXPECT_TRUE(has(told10, "基礎より上の建物の長期の重さ"));
  EXPECT_TRUE(has(told10, "基礎より上の建物の重さ"));
}

TEST_F(StructAudit2Chain, AWeakerWallTypedUnderAndOverItIsTold) {
  json metre = json::object(), whole = json::object();
  for (const auto& w : rows("wall_lines", "walls")) {
    metre[w.at("id").get<std::string>()] = told({{"plus_kn_m", 0.1}, {"minus_kn_m", 0.1}});
    whole[w.at("id").get<std::string>()] = told({{"plus_kn", 0.1}, {"minus_kn", 0.1}});
  }
  ok("set_beam_detail", {{"walls", metre}});
  ok("set_foundation_beams", {{"walls", whole}});
  const auto told11 = different();
  EXPECT_TRUE(has(told11, "梁に載る耐力壁の短期許容せん断耐力"));
  EXPECT_TRUE(has(told11, "壁の短期許容せん断耐力"));
}

// Both chapters after the wind may have a smaller force typed: the wind's own stands beside them.
TEST_F(StructAudit2Chain, TheWindsOwnForceStandsInTheAgreement) {
  const std::string floor = chapter("wall_lines").at("storeys")[0].at("floor");
  ok("set_wall_line_inputs", {{"inputs", test::linkWallInputs({{floor, {{"qwx_kn", 1}, {"qwy_kn", 1}, {"qw_source", test::kLinkSource}}}})}});
  json storeys = json::object();
  storeys[chapter("pressure").at("storeys")[0].at("name").get<std::string>()] = told({{"q_wind_x_kn", 1}, {"q_wind_y_kn", 1}});
  ok("set_foundation_pressure", {{"storeys", storeys}});
  const auto told12 = different();
  EXPECT_TRUE(has(told12, "1階の風圧力"));
}

// 計画概要 of three storeys over a model of two: the size judged is not the size worked out.
TEST_F(StructAudit2Chain, TheStoreysOfTheOutlineAndTheModel) {
  const auto told13 = different();
  EXPECT_FALSE(has(told13, "地上の階の数"));
  ok("set_project_outline", {{"items", {{"form_building_above", "3"}}}});
  const auto told14 = different();
  EXPECT_TRUE(has(told14, "地上の階の数"));
}

TEST_F(StructAudit2Chain, ASmallerEccentricityTypedForTheRouteIsTold) {
  double most = 0;
  for (const auto& s : rows("wall_lines", "storeys"))
    for (const auto& dir : s.at("directions"))
      if (dir.at("eccentricity").is_number()) most = std::max(most, dir.at("eccentricity").get<double>());

  for (const double typed : {most + 0.1, most - 0.02}) {
    if (typed < 0) continue;
    ok("set_structural_route", {{"eccentricity", typed}, {"source", test::kLinkSource}});
    EXPECT_EQ(has(different(), "偏心率の最大"), typed <= most) << typed << " " << most;
  }
}

TEST_F(StructAudit2Chain, AMixedStructureIsNotWithin) {
  ok("other_laws", {{"set", {{"scope", {{"use", "detached"}, {"method", "timber_frame"}, {"hazard", "none"}}}}}});
  const auto asks = [&](const char* structure) {
    ok("set_project_outline", {{"items", {{"structure", structure}}}});
    const json route = chapter("route");
    for (const auto& x : route.at("missing"))
      if (x.get<std::string>().find("構造の確かめ") != std::string::npos) return true;
    return false;
  };
  EXPECT_FALSE(asks("木造（軸組工法）"));
  EXPECT_TRUE(asks("木造（一部鉄筋コンクリート造）"));
  EXPECT_NE(ok("structural_checks").at("status"), "within");
  EXPECT_TRUE(asks("鉄骨造"));
  EXPECT_TRUE(asks("木造（枠組壁工法）"));
}

// A wall of 4.3 + 5.0 = 9.3 counts as 7 for the storey's strength; its foot pushes the 土台 with the 9.3 (as the joints take it).
TEST_F(StructAudit2Chain, TheSillTakesTheWallsActualStrengthNotSeven) {
  double foot = 0, head = 0;
  for (const auto& l : m.levels()) {
    if (l.name.find("1FL") != std::string::npos) foot = l.elevation;
    if (l.name.find("2FL") != std::string::npos) head = l.elevation;
  }
  ASSERT_GT(head, foot + 2000);
  for (const double x : {0.0, 910.0})
    for (const bool up : {true, false}) {  // the frame's own crossed braces under the wall
      Modeler::MemberSpec s;
      s.start = gp_Pnt(up ? x : x + 910, 0, foot), s.end = gp_Pnt(up ? x + 910 : x, 0, head - 200);
      s.section.width = s.section.depth = 90, s.up = gp::DY(), s.role = "brace", s.materialClass = "timber";
      ASSERT_TRUE(m.createMember(s));
    }
  json calc = json::parse(m.document().settings().wallCalculation);
  for (auto& w : calc["walls"])
    if (w["id"] == "S1") w["spec"] = "pb_mdf_n50_75", w["spec2"] = "brace_cross_90x90";
  ok("set_wall_calculation", {{"inputs", calc}});
  json in = test::linkWallInputs();
  in["braces"]["brace_90x90"] = {{"compression", 1}, {"tension", 1}, {"source", test::kLinkSource}};
  in["brace_length"] = {{"standard_mm", 9000}, {"compression_exponent", 2}, {"tension_exponent", 1}, {"source", test::kLinkSource}};
  ok("set_wall_line_inputs", {{"inputs", in}});
  double full = 0, cut = 0;
  for (const auto& w : rows("wall_lines", "walls"))
    if (w.at("floor") == "1" && w.at("direction") == "X" && w.at("line_mm").get<double>() < 1) {
      ASSERT_TRUE(w.at("pa_full_kn").is_array() && w.at("qa_kn").is_array()) << w.dump();
      full += w.at("pa_full_kn")[0].get<double>(), cut += w.at("qa_kn")[0].get<double>();
    }
  ASSERT_GT(full, cut + 1);
  bool seen = false;
  const json sill = chapter("sill");
  for (const auto& l : sill.at("lines"))
    if (l.at("key") == "X@0") {
      seen = true;
      EXPECT_NEAR(l.at("q_kn").get<double>(), full, 0.01) << l.dump();
    }
  EXPECT_TRUE(seen);
  EXPECT_NE(sill.at("assumptions").back().get<std::string>().find("要確認"), std::string::npos);
}

// A beam's axial force typed smaller than the 水平構面 and the wall line give; 0 too, which took the beam out of the table.
TEST_F(StructAudit2Chain, ASmallerAxialForceTypedForABeamIsTold) {
  json low = json::object(), high = json::object();
  for (const auto& b : rows("wind_beams", "axial"))
    if (b.at("n_kn").is_number() && b.at("n_kn").get<double>() > 0.5) {
      low[b.at("key").get<std::string>()] = told({{"value", 0}});
      high[b.at("key").get<std::string>()] = told({{"value", 500}});
    }
  ASSERT_FALSE(low.empty());
  ok("set_wind_beam", {{"axial", low}});
  const auto told15 = different();
  EXPECT_TRUE(has(told15, "横架材の軸力"));
  bool both = false;
  for (const auto& b : rows("wind_beams", "axial"))
    if (b.contains("n_given_kn")) both = both || (b.at("n_given_kn") == 0 && b.at("n_worked_kn").is_number() && b.at("n_worked_kn").get<double>() > 0.5);
  EXPECT_TRUE(both);
  ok("set_wind_beam", {{"axial", high}});
  const auto told16 = different();
  EXPECT_FALSE(has(told16, "横架材の軸力"));
}

// 多雪区域: the whole roof's S typed for the earthquake and for the ground, beside the columns' from the model.
TEST_F(StructAudit2Chain, ASmallerSnowOnTheWholeRoofIsTold) {
  const json heavy = told({{"region", "heavy"}, {"depth_cm", 100}, {"unit_n_m2_cm", 30}});
  ok("set_column_post_check", {{"snow", heavy}});
  ok("set_seismic_inputs", {{"heavy_snow", told({{"is", true}})}});
  const json posts = chapter("posts");
  const double whole = posts.at("balance").at("applied_snow_m2").get<double>() * posts.at("conditions").at("snow_n_m2").get<double>() / 1000;
  ASSERT_GT(whole, 10);
  std::vector<std::string> names;
  for (const auto& s : rows("seismic", "storeys")) names.push_back(s.at("name"));
  ASSERT_EQ(names.size(), 2u);
  const auto type = [&](double kn) {
    json storeys = json::object();
    storeys[names[0]] = {{"snow_kn", 0}, {"snow_source", test::kLinkSource}}, storeys[names[1]] = {{"snow_kn", kn}, {"snow_source", test::kLinkSource}};
    ok("set_seismic_inputs", {{"storeys", storeys}});
    ok("set_foundation_pressure", {{"snow", told({{"kn", kn}})}});
  };
  type(0.1 * whole);
  const auto told17 = different();
  EXPECT_TRUE(has(told17, "屋根全体の積雪荷重 S"));
  EXPECT_TRUE(has(told17, "地震力に入れる屋根の積雪荷重"));
  type(whole);
  const auto told18 = different();
  EXPECT_FALSE(has(told18, "屋根全体の積雪荷重 S"));
  EXPECT_FALSE(has(told18, "地震力に入れる屋根の積雪荷重"));
}

// 「all」 is for a 区画 the chapter before has no pressure of: where it has one, the person's is not what is used, nor counted.
TEST_F(StructAudit2Chain, ThePressureForAllIsNotCountedWhereTheChapterBeforeHasIt) {
  ok("set_foundation_beams", {{"pressure", {{"all", told({{"kn_m2", 0.1}})}}}});
  const json beams = chapter("foundation_beams");
  bool seen = false;
  for (const auto& l : beams.at("links"))
    if (l.at("from") == "pressure") {
      seen = true;
      EXPECT_EQ(l.at("given"), 0) << l.dump();
      EXPECT_GT(l.at("worked").get<int>(), 0) << l.dump();
    }
  EXPECT_TRUE(seen);
  for (const auto& r : beams.at("regions")) EXPECT_GT(r.at("pressure_kn_m2").get<double>(), 1);
}
