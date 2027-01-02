// Lane structview2 (docs/lanes/structurecalc.md): the result of each 柱, 耐力壁 and part of the 基礎 in the one shape of the beams (MemberResults.h),
// what mends one that is over, and the same by the AI's commands.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <tuple>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <vector>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructView2 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) { return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump())); }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, std::move(args));
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 1200);
    return r.value("result", json::object());
  }
  void whole() {
    const test::LinkCall call = [this](const std::string& c, json a) { return ok(c, std::move(a)); };
    test::linkHouse(m, call, true);
    test::linkLoads(call);
    test::linkEverything(call);
  }
  std::string kindOf(const ObjectId& id) const {
    const Object* o = m.document().find(id);
    const auto k = o ? o->attributes.find("kind") : std::map<std::string, std::string>::const_iterator();
    return o && k != o->attributes.end() ? k->second : std::string();
  }
  void leaveOut(const std::set<std::string>& walls) {
    json in = json::parse(m.document().settings().wallCalculation), kept = json::array();
    for (const auto& w : in.at("walls"))
      if (!walls.count(w.at("id").get<std::string>())) kept.push_back(w);
    in["walls"] = kept;
    ok("set_wall_calculation", {{"inputs", in}});
  }
  // The proposals of the member an object belongs to: tried on copies, the first put in, the member no longer over; one undo takes it back.
  void mended(const std::string& group, const ObjectId& id, const std::string& kind) {
    const auto steps = m.history().undoCount();
    const json fixes = ok("propose_structure_fixes", {{"member", id}, {"group", group}});
    EXPECT_EQ(m.history().undoCount(), steps);
    ASSERT_FALSE(fixes.at("proposals").empty()) << fixes.dump();
    const json first = fixes.at("proposals").front();
    EXPECT_EQ(first.at("kind"), kind);
    EXPECT_NE(first.at("effect").at("status_after"), "over");
    EXPECT_LT(first.at("effect").at("over_after").get<int>(), first.at("effect").at("over_before").get<int>());
    ok("apply_structure_fixes", {{"ids", json::array({first.at("id")})}});
    EXPECT_EQ(m.history().undoCount(), steps + 1);
    StructuralChain chain(m.document());
    EXPECT_EQ(memberResults(chain, group).over, first.at("effect").at("over_after").get<int>());
    m.undo();
    EXPECT_EQ(m.history().undoCount(), steps);
  }

  // ---- answers made up here
  static MemberResults from(const std::string& group, std::map<std::string, json> answers) {
    return memberResultsFrom(group, [answers](const std::string& id) { return answers.count(id) ? answers.at(id).dump() : std::string(R"({"missing":[]})"); });
  }
  static json post(json ratio, const char* status, json missing = json::array()) {
    return {{"columns", json::array({{{"id", "c"}, {"key", "member:column/0/0/1@1"}, {"kind", "column"}, {"name", "柱"}, {"storey", 1}, {"place", "1 階 柱（X 0・Y 0）"}, {"status", status}, {"missing", missing},
                                      {"section", {{"width_mm", 105}, {"depth_mm", 105}}}, {"cases", json::array({{{"case", "long"}, {"label", "長期・常時"}, {"ratio", ratio}, {"status", status}}})}}})}};
  }
  static json section(json bending, const char* status, json missing = json::array()) {
    return {{"members", json::array({{{"id", "c"}, {"group", "column"}, {"kind", "column"}, {"status", status},
                                      {"cases", json::array({{{"label", "長期・常時"}, {"status", status}, {"compression", {{"ratio", 0.3}}}, {"bending", {{"ratio", bending}}}, {"shear", {{"ratio", 0.1}}}, {"missing", missing}}})}}})}};
  }
  static json pulled(json ratio, const char* status, json missing = json::array()) {
    const json end = {{"ratio", ratio}, {"status", status}, {"missing", missing}};
    return {{"storeys", json::array({{{"id", "1"}, {"index", 1}}})}, {"columns", json::array({{{"column", "column/0/0/1"}, {"storey", 1}, {"at", {0, 0}}, {"ends", {{"head", end}, {"foot", end}}}},
                                                                                              {{"column", "column/2/0/1"}, {"storey", 1}, {"at", {1820, 0}}, {"ends", {{"head", end}, {"foot", end}}}}})},
            {"columns_without_wall", json::array()}, {"braces", json::array()}};
  }
  static json lines(json earthquake, json wind, const char* turn = "within", json missing = json::array()) {
    return {{"storeys", json::array({{{"floor", "1"}, {"name", "1階"}, {"directions", json::array({{{"direction", "X"}, {"eccentricity", 0.05}, {"eccentricity_status", turn},
                                      {"lines", json::array({{{"name", "Y1"}, {"walls", {"S1"}}, {"earthquake_ratio", earthquake}, {"wind_ratio", wind}}})}}})}}})},
            {"walls", json::array({{{"id", "S1"}, {"floor", "1"}, {"direction", "X"}, {"line_mm", 0}, {"from_mm", 0}, {"to_mm", 1820}, {"ratio", {2.5, 2.5}}, {"reasons", json::array()}}})},
            {"missing", missing}};
  }
  static json model() {
    const auto part = [](const char* id, const char* kind, json box, const char* wall = "", const char* owner = "") { return json{{"id", id}, {"kind", kind}, {"box", box}, {"wall", wall}, {"owner", owner}, {"place", "Y1"}}; };
    return {{"levels", json::array({{{"storey", 1}, {"z", 500}}, {{"storey", 2}, {"z", 3400}}})},
            {"plans", json::array({{{"id", "p"}, {"name", "べた基礎計画"}}})},
            {"parts", {part("stud", "stud", {440, -50, 500, 470, 50, 3200}), part("above", "stud", {440, -50, 3500, 470, 50, 6000}), part("beside", "stud", {440, 900, 500, 470, 1000, 3200}),
                       part("stem", "foundation_stem", {0, 0, 0, 1, 1, 1}, "", "p"), part("slab", "foundation_slab", {0, 0, 0, 1, 1, 1}, "", "p"), part("sill", "sill", {-60, -60, 400, 3700, 60, 500})}}};
  }
  static json check(const char* name, json ratio, const char* status, json missing = json::array()) { return {{"name", name}, {"ratio", ratio}, {"status", status}, {"missing", missing}}; }
  static json concrete(json beam, json slab) {
    return {{"beams", json::array({{{"foundation", "p"}, {"plan", "べた基礎計画"}, {"name", "X1〜X5"}, {"status", beam.at("status")}, {"checks", json::array({beam})}, {"openings", json::array()}}})},
            {"slabs", json::array({{{"plan", "べた基礎計画"}, {"name", "X1〜X5"}, {"status", slab.at("status")}, {"checks", json::array({slab})}}})}};
  }
  static json pressure(json ratio, const char* status) { return {{"regions", json::array({{{"plan", "べた基礎計画"}, {"name", "A"}, {"ratio", ratio}, {"status", status}}})}}; }
  static json ground(json ratio) { return {{"contact", {{"long", {{"ratio", ratio}}}, {"short", {{"ratio", ratio}}}}}}; }
};
const MemberResult* named(const MemberResults& r, const std::string& kind) {
  const auto it = std::find_if(r.members.begin(), r.members.end(), [&](const auto& m) { return m.kind == kind; });
  return it == r.members.end() ? nullptr : &*it;
}
}  // namespace

TEST_F(StructView2, FourGroupsInTheOrderOfTheScreen) {
  std::string ids;
  for (const auto& g : memberResultGroups()) {
    ids += g.id + " ";
    for (const auto& c : g.chapters) EXPECT_FALSE(structuralChapterTitle(c).empty()) << c;  // (what the model shows is no chapter)
  }
  EXPECT_EQ(ids, "beam column wall foundation ");
  const MemberResults none = from("roof", {});
  EXPECT_TRUE(none.title.empty());
  EXPECT_NE(none.notice.find("foundation"), std::string::npos) << none.notice;
}

// 柱: three chapters look at it; it is 以内 only when all of them have worked everything out.
TEST_F(StructView2, AColumnFromItsChapters) {
  MemberResults r = from("column", {{"posts", post(0.4, "within")}, {"members", section(0.2, "within")}, {"joints", pulled(0.6, "within")}});
  ASSERT_EQ(r.members.size(), 1u);
  EXPECT_EQ(r.members[0].status, "within") << memberResultsJson(r);
  EXPECT_DOUBLE_EQ(*r.members[0].ratio, 0.6);
  EXPECT_EQ(r.members[0].storey, "1階");
  EXPECT_EQ(r.members[0].place, "X 0・Y 0");
  EXPECT_EQ(r.members[0].section, "105×105");
  EXPECT_EQ(r.find("c"), &r.members[0]);

  r = from("column", {{"posts", post(0.4, "within")}, {"members", section(1.2, "over")}, {"joints", pulled(0.6, "within")}});
  EXPECT_EQ(r.members[0].status, "over");
  EXPECT_EQ(r.members[0].findings.front().what, "曲げ");  // (the compression of the same case is not the one over)
  EXPECT_EQ(std::count_if(r.members[0].findings.begin(), r.members[0].findings.end(), [](const auto& f) { return f.status == "over"; }), 1);

  // one chapter that does not tell of it, a word not known here, nothing compared, a value missing
  EXPECT_EQ(from("column", {{"posts", post(0.4, "within")}, {"joints", pulled(0.6, "within")}}).members[0].status, "not_evaluated");
  EXPECT_EQ(from("column", {{"posts", post(0.4, "fine")}, {"members", section(0.2, "within")}, {"joints", pulled(0.6, "within")}}).members[0].status, "not_evaluated");
  EXPECT_EQ(from("column", {{"posts", post(nullptr, "within")}, {"members", section(0.2, "within")}, {"joints", pulled(0.6, "within")}}).members[0].status, "not_evaluated");
  r = from("column", {{"posts", post(0.4, "within")}, {"members", section(0.2, "within")}, {"joints", pulled(nullptr, "not_evaluated", {"金物の耐力"})}});
  EXPECT_EQ(r.members[0].status, "not_evaluated");
  ASSERT_EQ(r.needs.size(), 1u);
  EXPECT_EQ(r.needs[0].text, "金物の耐力");
  EXPECT_EQ(r.needs[0].chapter, "joints");
}

// 柱・梁の断面 leaves a column open for what 柱の軸力と座屈 and 柱頭・柱脚 work out: not something to type, unless the person typed the forces there.
TEST_F(StructView2, WhatAnotherChapterWorksOutIsNotAskedFor) {
  const json note = {"圧縮と曲げが同時に働く時の式が法令の本文に無い（確かめのための文）"};
  std::map<std::string, json> all = {{"posts", post(0.4, "within")}, {"members", section(0.2, "not_evaluated", note)}, {"joints", pulled(0.6, "within")}};
  EXPECT_EQ(from("column", all).members[0].status, "within") << memberResultsJson(from("column", all));
  all["members"]["links"] = json::array({{{"from", "posts"}, {"given", 1}, {"worked", 0}, {"none", 0}}});
  EXPECT_EQ(from("column", all).members[0].status, "not_evaluated");
  // what a chapter before could not work out is asked for there
  all = {{"posts", post(nullptr, "not_evaluated", {"速度圧 q（wind：…の計算から）"})}, {"members", section(0.2, "within")}, {"joints", pulled(0.6, "within")}, {"wind", {{"missing", {"地表面粗度区分"}}}}};
  EXPECT_EQ(from("column", all).needs.front().chapter, "posts");  // (that chapter could: it is typed here)
  all["posts"]["links"] = json::array({{{"from", "wind"}, {"given", 0}, {"worked", 0}, {"none", 1}}});
  ASSERT_EQ(from("column", all).needs.size(), 1u);
  EXPECT_EQ(from("column", all).needs[0].text, "地表面粗度区分");
  EXPECT_EQ(from("column", all).needs[0].chapter, "wind");
}

// 耐力壁: its line, the 偏心率 of its direction, its two end columns; shown by the parts that stand in it.
TEST_F(StructView2, AWallFromItsLineAndItsEnds) {
  MemberResults r = from("wall", {{"model", model()}, {"wall_lines", lines(0.8, 0.7)}, {"joints", pulled(0.5, "within")}});
  ASSERT_EQ(r.members.size(), 1u);
  EXPECT_EQ(r.members[0].status, "within") << memberResultsJson(r);
  EXPECT_EQ(r.members[0].ids, std::vector<ObjectId>{"stud"});  // not the one upstairs, not the one off the line
  EXPECT_EQ(r.members[0].name, "耐力壁 S1");
  EXPECT_DOUBLE_EQ(*r.members[0].ratio, 0.8);

  json own = model();
  own["parts"].push_back({{"id", "brace"}, {"kind", "brace"}, {"wall", "S1"}, {"box", {0, 0, 0, 1, 1, 1}}});
  EXPECT_EQ(from("wall", {{"model", own}, {"wall_lines", lines(0.8, 0.7)}, {"joints", pulled(0.5, "within")}}).members[0].ids, std::vector<ObjectId>{"brace"});  // its own first

  EXPECT_EQ(from("wall", {{"model", model()}, {"wall_lines", lines(1.3, 0.7)}, {"joints", pulled(0.5, "within")}}).members[0].status, "over");
  EXPECT_EQ(from("wall", {{"model", model()}, {"wall_lines", lines(0.8, 0.7)}, {"joints", pulled(1.5, "over")}}).members[0].status, "over");
  r = from("wall", {{"model", model()}, {"wall_lines", lines(0.8, 0.7, "over")}, {"joints", pulled(0.5, "within")}});
  EXPECT_EQ(r.members[0].status, "over");  // the 偏心率 of its storey, by the chapter's own word
  EXPECT_NE(r.members[0].says.find("偏心率"), std::string::npos) << r.members[0].says;

  EXPECT_EQ(from("wall", {{"model", model()}, {"wall_lines", lines(nullptr, 0.7)}, {"joints", pulled(0.5, "within")}}).members[0].status, "not_evaluated");
  EXPECT_EQ(from("wall", {{"model", model()}, {"wall_lines", lines(0.8, 0.7)}}).members[0].status, "not_evaluated");  // nothing told of its ends
  r = from("wall", {{"model", model()}, {"wall_lines", lines(0.8, 0.7, "within", {"2階：地震力"})}, {"joints", pulled(0.5, "within")}});
  EXPECT_EQ(r.members[0].status, "not_evaluated");  // (no such storey is known: everyone's, never dropped)
  r = from("wall", {{"wall_lines", lines(0.8, 0.7)}, {"joints", pulled(0.5, "within")}});
  EXPECT_EQ(r.members[0].status, "not_evaluated");  // not found in the model: it is said, and it still has a name of its own
  EXPECT_FALSE(r.members[0].id.empty());
}

// 基礎: the 基礎梁 of a plan are one member, the 底盤 one, a 土台 one each.
TEST_F(StructView2, AFoundationFromItsChapters) {
  const json good = check("長期 せん断", 0.4, "within"), slab = check("短期 短辺方向の端（下の筋）", 0.7, "within");
  const auto all = [&](json beams, json under, json mean) { return from("foundation", {{"model", model()}, {"foundation_beams", beams}, {"pressure", under}, {"ground", mean}}); };
  MemberResults r = all(concrete(good, slab), pressure(0.3, "within"), ground(0.2));
  ASSERT_EQ(r.members.size(), 2u) << memberResultsJson(r);  // (the 土台: nothing told of it, not shown)
  ASSERT_TRUE(named(r, "foundation_beam") && named(r, "foundation_slab"));
  EXPECT_EQ(r.within, 2) << memberResultsJson(r);
  EXPECT_EQ(r.find("stem"), named(r, "foundation_beam"));
  EXPECT_EQ(r.find("slab"), named(r, "foundation_slab"));
  EXPECT_EQ(named(r, "foundation_slab")->findings.front().load, "短期");
  EXPECT_EQ(named(r, "foundation_beam")->findings.front().where, "X1〜X5");

  r = all(concrete(good, slab), pressure(1.4, "over"), ground(0.2));
  EXPECT_EQ(named(r, "foundation_slab")->status, "over");
  EXPECT_EQ(named(r, "foundation_beam")->status, "within");  // the 接地圧 is the 底盤's
  r = all(concrete(check("長期 せん断", nullptr, "not_evaluated", {"配筋"}), slab), pressure(0.3, "within"), ground(0.2));
  EXPECT_EQ(named(r, "foundation_beam")->status, "not_evaluated");
  EXPECT_EQ(named(r, "foundation_slab")->status, "within");
  r = all(concrete(good, slab), pressure(0.3, "within"), ground(nullptr));
  EXPECT_EQ(named(r, "foundation_slab")->status, "not_evaluated");
  r = all(json{{"missing", {"配筋"}}}, pressure(0.3, "within"), ground(0.2));
  EXPECT_EQ(r.within, 0);
  EXPECT_EQ(r.needs.front().members.size(), 2u);

  // 土台: the めり込み under a column, its bolts, its line
  const json sills = {{"columns", json::array({{{"key", "column/0/0/1"}, {"sill", "sill"}, {"status", "within"}, {"place", "X 0"}, {"bending", {{"ratio", 0.6}}}, {"shear", {{"ratio", 0.2}}}}})},
                      {"anchors", json::array({{{"id", "bolt"}, {"column", "column/0/0/1"}, {"status", "over"}, {"ratio", 1.2}, {"washer", {{"ratio", 0.5}}}, {"size", "M12"}, {"place", "X 200"}}})},
                      {"lines", json::array({{{"key", "X@0"}, {"direction", "X"}, {"offset_mm", 0}, {"name", "Y 0 の通り"}, {"ratio", 0.3}, {"status", "within"}}, {{"key", "X@900"}, {"direction", "X"}, {"offset_mm", 900}, {"ratio", 9}, {"status", "over"}}})}};
  r = from("foundation", {{"model", model()}, {"sill", sills}});
  const MemberResult* sill = r.find("sill");
  ASSERT_TRUE(sill && r.find("bolt"));
  EXPECT_EQ(sill->status, "over");
  EXPECT_DOUBLE_EQ(*sill->ratio, 1.2);  // (the line 900 mm off is not its own)
  EXPECT_EQ(r.find("bolt")->status, "over");
  EXPECT_EQ(sill->findings.size(), 5u);
}

// Lane structfig1: 基礎梁 span by span, 底盤 区画 by 区画: each with its own word and place; the member's own is as it was.
TEST_F(StructView2, AFoundationIsToldSpanBySpan) {
  json j = model();
  for (auto& p : j["parts"])
    if (p.at("id") == "stem") p["box"] = {-75, -75, -150, 7355, 75, 400};
    else if (p.at("id") == "slab") p["box"] = {-75, -75, -150, 7355, 3715, 0};
  const auto beam = [&](const char* name, double from, double to, json one) {
    return json{{"foundation", "p"}, {"plan", "べた基礎計画"}, {"name", name}, {"status", one.at("status")}, {"checks", json::array({one})}, {"start", {from, 0}}, {"end", {to, 0}}, {"section", {{"b_mm", 150}, {"depth_mm", 550}}}, {"openings", json::array()}};
  };
  json good = beam("X1〜X5", 0, 3640, check("長期 せん断", 0.4, "within"));
  good["openings"].push_back({{"name", "人通口"}, {"from_m", 1.2}, {"to_m", 1.8}, {"depth_mm", 250}, {"status", "within"}, {"checks", json::array({check("長期 曲げ", 0.6, "within")})}});
  json concreteOnes = {{"beams", json::array({good, beam("X5〜X9", 3640, 7280, check("長期 曲げ", 1.3, "over"))})}, {"slabs", json::array()}};
  json under = {{"regions", json::array()}};
  for (const auto& [name, x, ratio] : {std::tuple<const char*, double, double>{"A", 0, 0.5}, {"B", 3640, 0.7}}) {
    under["regions"].push_back({{"plan", "べた基礎計画"}, {"name", name}, {"ratio", 0.3}, {"status", "within"}, {"slab_mm", 150}, {"outline", json::array({json::array({{x, 0}, {x + 3640, 0}, {x + 3640, 3640}, {x, 3640}})})}});
    concreteOnes["slabs"].push_back({{"plan", "べた基礎計画"}, {"name", name}, {"status", "within"}, {"checks", json::array({check("短期 端", ratio, "within")})}});
  }
  const auto all = [&](json mean) { return from("foundation", {{"model", j}, {"foundation_beams", concreteOnes}, {"pressure", under}, {"ground", mean}}); };
  MemberResults r = all(ground(0.2));
  ASSERT_EQ(r.members.size(), 2u) << memberResultsJson(r);  // the count is of the members
  const MemberResult* stem = named(r, "foundation_beam");
  ASSERT_EQ(stem->parts.size(), 2u) << memberResultsJson(r);
  EXPECT_EQ(stem->status, "over");
  EXPECT_EQ(stem->parts[0].name, "X5〜X9");  // what is over first
  EXPECT_EQ(stem->parts[0].status, "over");
  EXPECT_EQ(stem->parts[1].status, "within");
  EXPECT_DOUBLE_EQ(*stem->parts[1].ratio, 0.6);  // (its 人通口 is its own)
  EXPECT_NE(stem->parts[1].says.find("人通口"), std::string::npos) << stem->parts[1].says;
  ASSERT_EQ(stem->parts[0].prisms.size(), 1u);
  EXPECT_DOUBLE_EQ(stem->parts[0].prisms[0].low, -150);
  EXPECT_DOUBLE_EQ(stem->parts[0].prisms[0].high, 400);
  ASSERT_EQ(stem->parts[1].prisms.size(), 3u);  // either side of the 人通口, and what is left under it
  EXPECT_DOUBLE_EQ(stem->parts[1].prisms[1].high, 100);
  for (const auto& p : stem->parts)
    for (const auto& prism : p.prisms)
      for (const auto& at : prism.loops[0]) EXPECT_TRUE(p.name == "X5〜X9" ? at[0] > 3640 : at[0] < 3640) << p.name;  // told apart at the crossing
  for (const auto& f : stem->findings) EXPECT_EQ(f.where.rfind(stem->parts.at(static_cast<std::size_t>(f.part)).name, 0), 0u) << f.where;

  const MemberResult* slab = named(r, "foundation_slab");
  ASSERT_EQ(slab->parts.size(), 3u) << memberResultsJson(r);  // and the 平均の接地圧, of the whole
  EXPECT_EQ(slab->parts[0].name, "区画 B");
  EXPECT_EQ(slab->parts[2].name, "全体");
  EXPECT_TRUE(slab->parts[2].wide);
  for (const auto& p : slab->parts) EXPECT_EQ(p.status, "within") << p.name;
  for (const auto& at : slab->parts[0].prisms.at(0).loops[0]) EXPECT_TRUE(at[0] > 3650 && at[0] < 7270 && at[1] > 10 && at[1] < 3630);

  // something of the whole is waited for: no part is within
  r = all(ground(nullptr));
  for (const auto& p : named(r, "foundation_slab")->parts) EXPECT_EQ(p.status, "not_evaluated") << p.name;
  // of one span: that one alone
  concreteOnes["beams"][0]["checks"][0] = check("長期 せん断", nullptr, "not_evaluated", {"配筋"});
  r = all(ground(0.2));
  stem = named(r, "foundation_beam");
  EXPECT_EQ(stem->parts[0].status, "over");
  EXPECT_TRUE(stem->parts[0].missing.empty());
  EXPECT_EQ(stem->parts[1].status, "not_evaluated");
  EXPECT_EQ(stem->parts[1].missing, std::vector<std::string>{"配筋"});
  const json told = json::parse(memberResultsJson(r));
  for (const auto& one : told.at("members"))
    if (one.at("kind") == "foundation_beam") EXPECT_EQ(one.at("parts").at(0).at("status"), "over");
}

TEST_F(StructView2, AnAnswerThatCannotBeReadIsNeverWithin) {
  for (const char* group : {"column", "wall", "foundation"}) {
    EXPECT_EQ(memberResultsFrom(group, [](const std::string&) { return std::string("not json"); }).within, 0);
    EXPECT_EQ(memberResultsFrom(group, [](const std::string&) { return std::string("{}"); }).within, 0);
    EXPECT_EQ(memberResultsFrom(group, [](const std::string& id) { return id == "model" ? model().dump() : std::string(R"({"missing":["何か"]})"); }).within, 0);
  }
}

// A house with every input: every member green, every object of it in the model and of its own kind.
TEST_F(StructView2, EveryInputGivenEveryMemberIsWithin) {
  whole();
  StructuralChain chain(m.document());
  const std::map<std::string, std::set<std::string>> kinds = {{"column", {"column", "through_column"}}, {"wall", {"stud", "brace", "wall_panel"}},
                                                              {"foundation", {"foundation_stem", "foundation_slab", "foundation_edge_footing", "sill", "anchor_bolt"}}};
  for (const auto& [group, own] : kinds) {
    const MemberResults r = memberResults(chain, group);
    EXPECT_GT(r.members.size(), 5u) << group;
    EXPECT_EQ(r.over, 0) << group;
    EXPECT_EQ(r.open, 0) << group << memberResultsJson(r).substr(0, 2000);
    EXPECT_TRUE(r.needs.empty()) << group;
    std::set<ObjectId> seen;
    for (const auto& one : r.members) {
      ASSERT_FALSE(one.ids.empty());
      EXPECT_TRUE(seen.insert(one.id).second) << one.name;
      EXPECT_EQ(r.find(one.id), &one);
      for (const auto& id : one.ids) EXPECT_TRUE(own.count(kindOf(id))) << group << " " << kindOf(id);
      ASSERT_TRUE(one.ratio);
      EXPECT_LE(*one.ratio, 1.0 + 1e-6);
    }
  }
  EXPECT_EQ(memberResults(chain, "wall").members.size(), 16u);
  EXPECT_TRUE(named(memberResults(chain, "column"), "through_column"));
}

// Nothing typed: nothing 以内, and what is asked for is what a person types, not 「前の章が未評価」.
TEST_F(StructView2, NothingTypedNothingIsWithin) {
  const test::LinkCall call = [this](const std::string& c, json a) { return ok(c, std::move(a)); };
  test::linkHouse(m, call);
  const auto steps = m.history().undoCount();
  for (const char* group : {"column", "wall", "foundation"}) {
    const json r = ok("member_results", {{"group", group}, {"brief", true}});
    EXPECT_GT(r.at("members").size(), 5u) << group;
    EXPECT_EQ(r.at("counts").at("within"), 0) << group;
    ASSERT_FALSE(r.at("needs").empty());
    std::size_t before = 1000000;
    for (const auto& n : r.at("needs")) {
      EXPECT_LE(n.at("count").get<std::size_t>(), before);
      before = n.at("count");
      const std::string text = n.at("text");
      EXPECT_EQ(text.find("前の章「"), std::string::npos) << text;
      EXPECT_EQ(text.find("による柱の力が未入力"), std::string::npos) << text;
      EXPECT_FALSE(n.at("chapter_title").get<std::string>().empty()) << text;
    }
  }
  EXPECT_EQ(m.history().undoCount(), steps);
  EXPECT_FALSE(run("member_results", {{"group", "roof"}}).value("ok", true));
  EXPECT_FALSE(run("member_results", {{"group", "column"}, {"id", "no-such"}}).value("ok", true));
}

// A notch in a column (what is left of its section): over; a bigger section mends it.
TEST_F(StructView2, AColumnThatIsOverGetsABiggerSection) {
  whole();
  ok("set_column_post_check", {{"columns", {{"member:column/4/0/1", {{"section_factor", 0.4}, {"source", test::kLinkSource}}}}}});
  const MemberResults r = memberResults(m.document(), "column");
  ASSERT_EQ(r.over, 1);
  EXPECT_EQ(r.members.front().status, "over");
  EXPECT_EQ(kindOf(r.members.front().id), "column");
  mended("column", r.members.front().id, "section");
}

// A 金物 too small at a foot: the column is over, and the wall it ends; the 金物 is raised from the column.
TEST_F(StructView2, AFootThatPullsOutGetsAStrongerJoint) {
  whole();
  ok("set_column_joints", {{"items", json::array({{{"key", "column/2/0/foot"}, {"mark", "(ろ)"}}})}});
  StructuralChain chain(m.document());
  const MemberResults columns = memberResults(chain, "column"), walls = memberResults(chain, "wall");
  ASSERT_EQ(columns.over, 1);
  EXPECT_EQ(columns.members.front().findings.front().what, "柱脚の引抜き");
  ASSERT_EQ(walls.over, 1);
  EXPECT_EQ(walls.members.front().name, "耐力壁 S1");
  mended("column", columns.members.front().id, "joint");
  const json none = ok("propose_structure_fixes", {{"member", walls.members.front().id}, {"group", "wall"}});
  EXPECT_TRUE(none.at("proposals").empty());
  ASSERT_FALSE(none.at("not_proposed").empty());
  EXPECT_EQ(none.at("not_proposed")[0].at("chapter"), "joints");
}

// A wall of the calculation made shorter, and the 壁量 short with it: a wall of proposeStructureFixes's, on the line that is over, mends it.
TEST_F(StructView2, AWallThatIsOverGetsAnotherOnItsLine) {
  whole();
  json in = json::parse(m.document().settings().wallCalculation);
  for (auto& w : in.at("walls"))
    if (w.at("id") == "S1") w["end"] = {910, 0};
  in["floors"][0]["wind_x_m2"] = 33;
  ok("set_wall_calculation", {{"inputs", in}});
  const MemberResults r = memberResults(m.document(), "wall");
  ASSERT_GT(r.over, 0);
  EXPECT_EQ(r.members.front().name, "耐力壁 S1");
  // the drawn wall pressed: the worst off of the 耐力壁 in it
  bool drawn = false;
  for (const auto& o : m.document().objects())
    if (kindOf(o.id) == "wall" && memberOf(m.document(), r, o.id) == &r.members.front()) {
      drawn = true;
      EXPECT_EQ(ok("member_results", {{"group", "wall"}, {"id", o.id}}).at("members")[0].at("id"), r.members.front().id);
      EXPECT_FALSE(run("member_results", {{"group", "column"}, {"id", o.id}}).value("ok", true));
    }
  EXPECT_TRUE(drawn);
  mended("wall", r.members.front().id, "bearing_wall");
}

// Walls left out, the 壁量 still enough.
// Lane structgui3: it had nothing to propose when the 壁量 is enough; a wall more is tried now.
TEST_F(StructView2, AWallThatIsOverByItsLineAloneGetsAWallMore) {
  whole();
  leaveOut({"S1"});
  const MemberResults r = memberResults(m.document(), "wall");
  ASSERT_GT(r.over, 0);
  EXPECT_EQ(r.members.front().findings.front().what, "通りの壁のせん断");
  const json found = ok("propose_structure_fixes", {{"member", r.members.front().id}});  // (a 間柱 is in one group only)
  EXPECT_EQ(found.at("group"), "wall");
  ASSERT_FALSE(found.at("proposals").empty());
  EXPECT_EQ(found.at("proposals")[0].at("effect").at("status_after"), "within");
  EXPECT_EQ(found.at("proposals")[0].at("commands")[0].at("command"), "add_bearing_walls");
}

// Soft ground: the 底盤 is over; there is no proposal, and it is said where to go.
TEST_F(StructView2, AFoundationThatIsOverSaysWhereToGo) {
  whole();
  ok("set_foundation_ground", {{"allowable_kn_m2", 10}, {"source", test::kLinkSource}});
  const MemberResults r = memberResults(m.document(), "foundation");
  ASSERT_GT(r.over, 0);
  EXPECT_EQ(r.members.front().kind, "foundation_slab");
  const json told = ok("propose_structure_fixes", {{"member", r.members.front().id}, {"group", "foundation"}});
  EXPECT_TRUE(told.at("proposals").empty());
  ASSERT_FALSE(told.at("not_proposed").empty());
  for (const auto& n : told.at("not_proposed")) EXPECT_FALSE(structuralChapterTitle(n.at("chapter")).empty());
}
