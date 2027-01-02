// Lane route1 (docs/lanes/structurecalc.md): the entry of the allowable-stress calculation. The limits of 建築基準法 第20条第1項 at
// and just over each, what is not known, the ただし書 that take a 仕様規定 away (昭56建告1100号 第四・第六, 昭62建告1899号,
// 平12建告1347号・1349号・1460号, 令第46条第2項第一号), and the way from the model through the commands to the app's checks.
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>

#include "ExampleHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/OtherLaws.h"
#include "sbr/doc/StructuralRoute.h"

using namespace sbr;
using nlohmann::json;

namespace {
doc::RouteFacts house(double storeys, double height, double area) {
  doc::RouteFacts f;
  f.storeys = storeys, f.heightM = height, f.areaM2 = area, f.areaAtLeastM2 = area;
  f.method = "timber_frame", f.use = "detached", f.hazard = "none";
  return f;
}
struct Case {
  double storeys, height, area;
  const char *scope, *clause, *method;
};
doc::RouteRule rule(const doc::RouteFacts& f, const doc::RouteInputs& in, const std::string& key) {
  for (const auto& r : doc::structuralRouteRules(f, in))
    if (r.key == key) return r;
  ADD_FAILURE() << key;
  return {};
}
doc::RouteInputs given(const json& v) {
  std::string merged;
  EXPECT_EQ(doc::mergeRouteInputs("{}", v.dump(), &merged), "");
  return doc::routeInputsFromJson(merged);
}
json ok(api::CommandApi& api, const std::string& tool, const json& args = json::object()) {
  const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
  EXPECT_TRUE(r.value("ok", false)) << tool << ": " << r.dump().substr(0, 400);
  return r.value("result", json::object());
}
json ruleOf(const json& route, const std::string& key) {
  for (const auto& r : route.at("rules"))
    if (r.at("key") == key) return r;
  ADD_FAILURE() << key;
  return json::object();
}
}  // namespace

// 超える is over, 以上 is at: 2 storeys, 300.00 m² and 16.00 m are inside, the next hundredth is not.
TEST(Route1, BoundariesOfArticle20) {
  const Case cases[] = {
      {1, 5, 80, "対象", "第四号", "spec_rules"},
      {2, 16.00, 300.00, "対象", "第四号", "spec_rules"},
      {2, 8, 300.01, "対象外", "第三号", "allowable_stress"},
      {2, 8, 300.0001, "対象外", "第三号", "allowable_stress"},
      {2, 16.01, 120, "対象外", "第二号", "allowable_stress_plus"},
      {3, 9, 120, "対象外", "第三号", "allowable_stress"},
      {3, 16.00, 120, "対象外", "第三号", "allowable_stress"},
      {4, 12, 120, "対象外", "第二号", "allowable_stress_plus"},
      {4, 31.00, 120, "対象外", "第二号", "allowable_stress_plus"},
      {4, 31.01, 120, "対象外", "第二号", "lateral_capacity"},
      {4, 60.00, 120, "対象外", "第二号", "lateral_capacity"},
      {4, 60.01, 120, "対象外", "第一号", "time_history"},
  };
  for (const Case& c : cases) {
    const auto j = doc::judgeStructuralRoute(house(c.storeys, c.height, c.area));
    const std::string what = std::to_string(c.storeys) + "/" + std::to_string(c.height) + "/" + std::to_string(c.area);
    EXPECT_EQ(j.scope, c.scope) << what;
    EXPECT_EQ(j.clause, c.clause) << what;
    EXPECT_EQ(j.method, c.method) << what;
    EXPECT_FALSE(j.basis.empty()) << what;
    EXPECT_FALSE(j.atLeast) << what;
    EXPECT_TRUE(j.missing.empty()) << what;
  }
  // The reason says why, with the figure, and never shows one just over as the limit itself.
  const auto over = doc::judgeStructuralRoute(house(2, 8, 300.004));
  EXPECT_NE(over.reason.find("300.004"), std::string::npos) << over.reason;
  EXPECT_NE(over.reason.find("第三号"), std::string::npos) << over.reason;
  // 1100号 第五: 3 storeys, over 13 m.
  EXPECT_EQ(doc::judgeStructuralRoute(house(3, 13.00, 120)).reason.find("第五"), std::string::npos);
  EXPECT_NE(doc::judgeStructuralRoute(house(3, 13.01, 120)).reason.find("第五"), std::string::npos);
}

TEST(Route1, WhatIsNotKnownIsNotAPass) {
  auto f = house(2, 8, 120);
  f.heightM.reset();
  auto j = doc::judgeStructuralRoute(f);
  EXPECT_EQ(j.scope, "未評価");
  EXPECT_EQ(j.clause, "");
  EXPECT_EQ(j.method, "");
  ASSERT_EQ(j.missing.size(), 1u);
  EXPECT_NE(j.reason.find("高さ"), std::string::npos);
  // Three storeys are enough to be out, whatever the height; the height could make it more.
  f.storeys = 3;
  j = doc::judgeStructuralRoute(f);
  EXPECT_EQ(j.scope, "対象外");
  EXPECT_EQ(j.clause, "第三号");
  EXPECT_TRUE(j.atLeast);
  // An area read in part: over 300 already is over; under it is not known.
  f = house(2, 8, 120);
  f.areaM2.reset();
  EXPECT_EQ(doc::judgeStructuralRoute(f).scope, "未評価");
  f.areaAtLeastM2 = 300.5;
  EXPECT_EQ(doc::judgeStructuralRoute(f).clause, "第三号");
  f = house(2, 8, 120);
  f.use.clear();
  EXPECT_EQ(doc::judgeStructuralRoute(f).scope, "未評価");
  EXPECT_EQ(doc::judgeStructuralRoute({}).scope, "未評価");
}

TEST(Route1, MethodUseAndBasement) {
  auto f = house(2, 8, 120);
  f.method = "other";
  EXPECT_EQ(doc::judgeStructuralRoute(f).scope, "対象外");
  f = house(2, 8, 120);
  f.use = "other";
  EXPECT_EQ(doc::judgeStructuralRoute(f).scope, "対象外");
  f = house(2, 8, 120);
  f.basements = 1;
  const auto j = doc::judgeStructuralRoute(f);
  EXPECT_EQ(j.scope, "要確認");
  EXPECT_NE(j.reason.find("593号"), std::string::npos);
  // 法第6条第1項: 2 storeys or over 200 m² (第二号); one storey of 200 m² (第三号); a basement counts there.
  EXPECT_EQ(doc::judgeStructuralRoute(house(1, 5, 200.00)).article6, "第三号");
  EXPECT_EQ(doc::judgeStructuralRoute(house(1, 5, 200.01)).article6, "第二号");
  EXPECT_EQ(doc::judgeStructuralRoute(house(2, 8, 120)).article6, "第二号");
  f = house(1, 5, 80);
  f.basements = 1;
  EXPECT_EQ(doc::judgeStructuralRoute(f).article6, "第二号");
}

// 令第82条 alone takes away three, each by its own calculation, and never the wall quantity.
TEST(Route1, AllowableStressTakesAwayOnlyWhatItsProvisosSay) {
  const auto f = house(2, 8, 120);
  for (const auto& r : doc::structuralRouteRules(f, {})) EXPECT_FALSE(r.waived) << r.key;
  const auto all = given({{"calc", "allowable_stress"}, {"stress", true}, {"joints", true}, {"column", true}, {"foundation", true},
                          {"drift", true}, {"wall_share", 1.0}, {"wall_capacity", 5.0}, {"clt", false}});
  for (const auto& r : doc::structuralRouteRules(f, all))
    EXPECT_EQ(r.waived, r.group == "waivable_by_allowable_stress") << r.key;
  auto in = given({{"calc", "allowable_stress"}, {"column", true}, {"joints", false}});
  EXPECT_TRUE(rule(f, in, "column_size").waived);
  EXPECT_EQ(rule(f, in, "joint_form").now, "残る（外す条件に合わない）");
  EXPECT_EQ(rule(f, in, "foundation_form").now, "残る（外す条件が未確認）");
  EXPECT_EQ(rule(f, in, "wall_quantity").now, "残る");
  in.calc = "none";
  EXPECT_FALSE(rule(f, in, "column_size").waived);
}

TEST(Route1, Notice1100PartSixAndItsLimits) {
  const auto f = house(2, 8, 120);
  const json base = {{"calc", "notice_1899"}, {"stress", true}, {"drift", true}, {"eccentricity", 0.15},
                     {"wall_share", 0.8}, {"wall_capacity", 13.72}, {"clt", false}};
  const auto with = [&](const json& change) {
    json v = base;
    v.update(change);
    return given(v);
  };
  for (const char* key : {"wall_quantity", "wall_balance", "floor_bracing"}) EXPECT_TRUE(rule(f, given(base), key).waived) << key;
  for (const char* key : {"wall_layout", "wall_form", "joint_basic", "durable_parts", "sill"}) EXPECT_FALSE(rule(f, given(base), key).waived) << key;
  EXPECT_EQ(rule(f, with({{"wall_share", 0.799}}), "wall_quantity").now, "残る（外す条件に合わない）");
  EXPECT_EQ(rule(f, with({{"wall_capacity", 13.721}}), "wall_quantity").now, "残る（外す条件に合わない）");
  EXPECT_EQ(rule(f, with({{"clt", true}}), "wall_quantity").now, "残る（外す条件に合わない）");
  EXPECT_EQ(rule(f, with({{"drift", nullptr}}), "wall_quantity").now, "残る（外す条件が未確認）");
  // The eccentricity: 0.15 as it is, up to 0.3 with the measure, over it not in this list.
  EXPECT_EQ(rule(f, with({{"eccentricity", 0.151}}), "wall_quantity").now, "残る（外す条件が未確認）");
  EXPECT_TRUE(rule(f, with({{"eccentricity", 0.30}, {"eccentricity_measure", true}}), "wall_quantity").waived);
  EXPECT_FALSE(rule(f, with({{"eccentricity", 0.301}, {"eccentricity_measure", true}}), "wall_quantity").waived);
  // 第六 is for up to 3 storeys.
  EXPECT_FALSE(rule(house(4, 12, 120), given(base), "wall_quantity").waived);
  // 第四のただし書: the balance alone, by the eccentricity 0.3, whatever the calculation.
  EXPECT_TRUE(rule(f, given({{"eccentricity", 0.30}}), "wall_balance").waived);
  EXPECT_FALSE(rule(f, given({{"eccentricity", 0.30}}), "wall_quantity").waived);
  EXPECT_FALSE(rule(f, given({{"eccentricity", 0.301}}), "wall_balance").waived);
}

TEST(Route1, Article46Paragraph2AndRulesThatDoNotApply) {
  const auto f = house(2, 8, 120);
  json v = {{"calc", "article46_2"}, {"stress", true}, {"drift", true}, {"eccentricity", 0.1}, {"timber", true}, {"base", true}};
  for (const char* key : {"wall_layout", "wall_form", "wall_quantity", "wall_balance"}) EXPECT_TRUE(rule(f, given(v), key).waived) << key;
  v["base"] = false;
  for (const char* key : {"wall_layout", "wall_form", "wall_quantity"}) EXPECT_FALSE(rule(f, given(v), key).waived) << key;
  EXPECT_EQ(rule(f, {}, "column_135").now, "当てはまらない");
  EXPECT_EQ(rule(house(3, 9, 120), {}, "column_135").now, "残る");
  EXPECT_EQ(rule(house(1, 5, 80), {}, "through_column").now, "当てはまらない");
  EXPECT_EQ(rule(f, {}, "landslide").now, "当てはまらない");
  // 令第46条第4項: 2 storeys or more, or over 50 m².
  EXPECT_EQ(rule(house(1, 4, 50.00), {}, "wall_quantity").now, "当てはまらない");
  EXPECT_EQ(rule(house(1, 4, 50.01), {}, "wall_quantity").now, "残る");
}

TEST(Route1, InputsAreHeldToTheirKeys) {
  std::string merged;
  for (const json& bad : {json{{"wall", 1}}, json{{"stress", "yes"}}, json{{"wall_share", 1.01}}, json{{"eccentricity", -0.1}},
                          json{{"calc", "route3"}}, json{{"source", "a\nb"}}, json::array({1})})
    EXPECT_NE(doc::mergeRouteInputs("{}", bad.dump(), &merged), "") << bad.dump();
  const std::string kept = R"({"calc":"none","stress":true})", edit = R"({"stress":null,"clt":false})";
  EXPECT_EQ(doc::mergeRouteInputs(kept, edit, &merged), "");
  EXPECT_EQ(json::parse(merged), (json{{"calc", "none"}, {"clt", false}}));
}

// The model → the commands: the same size as other_laws reads, one undo step, the checks' own answers.
TEST(Route1, FromTheModelToTheChecks) {
  doc::Modeler m;
  test::exampleHouse(m, "h");
  api::CommandApi api(m);
  ok(api, "other_laws", {{"set", {{"scope", {{"use", "detached"}, {"method", "timber_frame"}, {"hazard", "none"}}}}}});
  json r = ok(api, "structural_route");
  EXPECT_EQ(r.at("scope"), "対象") << r.at("reason");
  EXPECT_EQ(r.at("method"), "spec_rules");
  EXPECT_FALSE(doc::structureRoute(m.document()).needsCalculation);
  const json quantity = ruleOf(r, "wall_quantity");
  ASSERT_FALSE(quantity.at("checks").empty());
  // The answers are permit_checks' rows as they stand.
  const json permit = ok(api, "permit_checks", {{"stage", 7}});
  EXPECT_NE(permit.dump().find(quantity.at("checks")[0].at("state").get<std::string>()), std::string::npos);
  for (const char* key : {"wall_balance", "column_size", "joint_form", "foundation_form", "brace", "through_column", "slenderness", "decay",
                          "joint_basic", "wall_form", "cladding", "floor_bracing"})
    EXPECT_FALSE(ruleOf(r, key).at("checks").empty()) << key;
  EXPECT_EQ(ruleOf(r, "wall_quantity").at("check_state"), "点検の範囲では外れなし（参考）");
  EXPECT_EQ(ruleOf(r, "decay").at("check_state"), "入力済み（中身は照らしていない）");  // typed words, nothing held up against them
  EXPECT_EQ(ruleOf(r, "timber_quality").at("check_state"), "点検なし（人が確かめる）");

  const std::string before = m.document().settings().projectOutline;
  r = ok(api, "set_structural_route", {{"calc", "allowable_stress"}, {"column", true}, {"source", "試しの計算書"}});
  EXPECT_EQ(r.at("waived_now"), json::array({"column_size"}));
  EXPECT_EQ(r.at("inputs").at("calc"), "allowable_stress");
  // other_laws' own writing keeps it, and it keeps theirs.
  ok(api, "other_laws", {{"set", {{"scope", {{"farmland", "no"}}}}}});
  EXPECT_EQ(ok(api, "structural_route").at("waived_now").size(), 1u);
  m.undo();
  m.undo();
  EXPECT_EQ(m.document().settings().projectOutline, before);
  const json bad = json::parse(api.execute(R"({"command":"set_structural_route","args":{"wall_share":2}})"));
  EXPECT_FALSE(bad.value("ok", true));
  EXPECT_EQ(m.document().settings().projectOutline, before);

  // Over a limit, both readers agree.
  const std::pair<const char*, const char*> outs[] = {{"form_building_above", "3"}, {"form_building_height", "16.5"}};
  for (const auto& [key, value] : outs) {
    ok(api, "set_project_outline", {{"items", {{key, value}}}});
    r = ok(api, "structural_route");
    EXPECT_EQ(r.at("scope"), "対象外");
    const auto old = doc::structureRoute(m.document());
    EXPECT_TRUE(old.needsCalculation);
    EXPECT_NE(old.clause.find(r.at("clause").get<std::string>()), std::string::npos) << old.clause;
    m.undo();
  }
}
TEST(Route1, AnEmptyModelIsNotEvaluated) {
  doc::Modeler m;
  api::CommandApi api(m);
  const json r = ok(api, "structural_route");
  EXPECT_EQ(r.at("scope"), "未評価");
  EXPECT_FALSE(r.at("missing").empty());
}
