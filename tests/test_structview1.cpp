// Lane structview1 (docs/lanes/structurecalc.md): the result of each beam in one shape (MemberResults.h), what mends one that is over, and the same
// by the AI's commands.
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "LinkHouse.h"
#include "sbr/api/CommandApi.h"
#include "sbr/doc/MemberResults.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/StructuralChain.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
struct StructView1 : testing::Test {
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
  // The floor beam that is the worst off, made shallower.
  std::string weaken(const char* section) {
    for (const auto& r : memberResults(m.document()).members)
      if (r.kind == "floor_beam") {
        const std::string key = m.document().find(r.id)->attributes.at("frame_key");
        ok("set_frame_member_sections", {{"members", r.ids}, {"section", section}, {"preview", false}, {"expected_revision", m.history().revision()}});
        for (const auto& o : m.document().objects())
          if (const auto k = o.attributes.find("frame_key"); k != o.attributes.end() && k->second == key) return o.id;
      }
    ADD_FAILURE() << "no floor beam";
    return {};
  }
  static MemberResults from(std::map<std::string, json> answers) {
    return memberResultsFrom("beam", [answers](const std::string& id) { return answers.count(id) ? answers.at(id).dump() : std::string(R"({"beams":[],"missing":[]})"); });
  }
  static json section(const char* status, json ratio, json missing = json::array()) {
    return {{"members", json::array({{{"id", "a"}, {"ids", {"a", "b"}}, {"group", "beam"}, {"kind", "floor_beam"}, {"name", "床梁"}, {"storey", "2FL"}, {"place", "X 0"}, {"status", status},
                                      {"section", {{"width_mm", 120}, {"depth_mm", 240}}},
                                      {"cases", json::array({{{"label", "長期・常時"}, {"status", status}, {"bending", {{"ratio", ratio}}}, {"shear", {{"ratio", 0.2}}}, {"missing", missing}}})}}})}};
  }
  static json detail(const char* status, double ratio, json missing = json::array()) {
    return {{"beams", json::array({{{"id", "b"}, {"ids", {"b"}}, {"status", status}, {"missing", missing},
                                    {"spans", json::array({{{"index", 1}, {"status", status}, {"missing", missing}, {"checks", json::array({{{"what", "shear"}, {"label", "長期・常時"}, {"ratio", ratio}, {"status", ratio > 1 ? "over" : "within"}}})}}})}}})}};
  }
};
}  // namespace

// Two chapters' rows that share an object are one beam; it is 以内 only when both have worked everything out.
TEST_F(StructView1, OneBeamFromTwoChapters) {
  MemberResults r = from({{"members", section("within", 0.6)}, {"beam_details", detail("within", 0.7)}});
  ASSERT_EQ(r.members.size(), 1u);
  EXPECT_EQ(r.members[0].status, "within");
  EXPECT_EQ(r.members[0].section, "120×240");
  EXPECT_DOUBLE_EQ(*r.members[0].ratio, 0.7);
  EXPECT_EQ(r.members[0].findings.front().chapter, "beam_details");
  ASSERT_TRUE(r.find("a") && r.find("b"));
  EXPECT_EQ(r.find("a"), r.find("b"));
  EXPECT_EQ(r.find("c"), nullptr);

  r = from({{"members", section("within", 0.6)}, {"beam_details", detail("over", 1.3)}});
  EXPECT_EQ(r.members[0].status, "over");
  EXPECT_NE(r.members[0].says.find("1.30"), std::string::npos) << r.members[0].says;
  EXPECT_EQ(r.over, 1);
}

// Whatever a chapter leaves open is never shown as 以内, and is asked for: the one the most beams wait for first.
TEST_F(StructView1, WhatIsNotKnownIsNeverWithin) {
  EXPECT_EQ(from({{"members", section("within", 0.6)}}).members[0].status, "not_evaluated");                                          // the other chapter does not tell of it
  EXPECT_EQ(from({{"members", section("something_new", 0.6)}, {"beam_details", detail("within", 0.7)}}).members[0].status, "not_evaluated");  // a word not known here
  EXPECT_EQ(from({{"members", section("within", nullptr)}, {"beam_details", detail("within", 0.7)}}).members[0].status, "not_evaluated");     // nothing compared
  EXPECT_EQ(from({{"members", section("within", 0.0)}, {"beam_details", detail("within", 0.7)}}).members[0].status, "within");  // (the shear is not 0)
  MemberResults r = from({{"members", section("within", 0.6)}, {"beam_details", detail("within", 0.7)}, {"wind_beams", {{"beams", json::array()}, {"missing", {"前の章「水平構面」が未評価（足りない物：床の仕様）"}}}}});
  EXPECT_EQ(r.members[0].status, "not_evaluated");
  ASSERT_EQ(r.needs.size(), 1u);
  EXPECT_EQ(r.needs[0].chapter, "diaphragm");  // typed there, not where it is missed
  r = from({{"members", section("within", 0.6)}, {"beam_details", {{"beams", detail("within", 0.7).at("beams")}, {"differs", json::array({{{"what", "力"}, {"place", "X1"}}})}}}});
  EXPECT_EQ(r.members[0].status, "not_evaluated");
  EXPECT_TRUE(memberResultsFrom("beam", [](const std::string&) { return std::string("not json"); }).members.empty());
  EXPECT_FALSE(memberResultsFrom("beam", [](const std::string&) { return std::string("not json"); }).within);
  EXPECT_TRUE(memberResultsFrom("roof", [](const std::string&) { return std::string("{}"); }).title.empty());
}

// Lane structux1: who a chapter said it of, beside all who wait for it: the place to go to when the shape is to be put right.
TEST_F(StructView1, ANeedTellsWhomItWasSaidOf) {
  json two = section("not_evaluated", 0.6, json::array({"支えが 2 つ以上見つかりません"}));
  json other = two["members"][0];
  other["id"] = "c", other["ids"] = {"c"}, other["cases"][0]["missing"] = json::array({"垂木の材"});
  two["members"].push_back(other);
  two["missing"] = json::array({"地表面粗度区分"});
  const MemberResults r = from({{"members", two}});
  const auto need = [&](const std::string& t) { return *std::find_if(r.needs.begin(), r.needs.end(), [&](const auto& n) { return n.text == t; }); };
  EXPECT_EQ(need("支えが 2 つ以上見つかりません").own, std::vector<ObjectId>{"a"});
  EXPECT_EQ(need("垂木の材").own, std::vector<ObjectId>{"c"});
  for (const auto& n : r.needs)
    for (const auto& id : n.own) EXPECT_NE(std::find(n.members.begin(), n.members.end(), id), n.members.end());
}

// A house with nothing typed: no beam is 以内, and what to type is told in order.
TEST_F(StructView1, AHouseWithNoInputsAsksForThem) {
  const test::LinkCall call = [this](const std::string& c, json a) { return ok(c, std::move(a)); };
  test::linkHouse(m, call);
  const auto steps = m.history().undoCount();
  const json r = ok("member_results", {{"brief", true}});
  EXPECT_GT(r.at("members").size(), 5u);
  EXPECT_EQ(r.at("counts").at("within"), 0);
  ASSERT_FALSE(r.at("needs").empty());
  std::size_t before = 1000000;
  for (const auto& n : r.at("needs")) {
    EXPECT_LE(n.at("count").get<std::size_t>(), before);
    before = n.at("count");
    EXPECT_FALSE(n.at("text").get<std::string>().empty());
  }
  EXPECT_EQ(m.history().undoCount(), steps);  // it only reads
  EXPECT_FALSE(run("member_results", {{"id", "no-such"}}).value("ok", true));
}

// Every input given: green. One beam made shallower: red; a proposal put in: green again, and one undo takes it back.
TEST_F(StructView1, ABeamThatIsOverIsMendedInOneStep) {
  whole();
  MemberResults r = memberResults(m.document());
  ASSERT_FALSE(r.members.empty());
  EXPECT_EQ(r.over, 0);
  EXPECT_EQ(r.open, 0) << memberResultsJson(r).substr(0, 3000);
  EXPECT_TRUE(r.needs.empty());

  const std::string beam = weaken("TIMBER-105x120");
  ASSERT_FALSE(beam.empty());
  r = memberResults(m.document());
  const MemberResult* one = r.find(beam);
  ASSERT_TRUE(one);
  ASSERT_EQ(one->status, "over") << one->says;
  EXPECT_EQ(r.members.front().status, "over");
  EXPECT_GT(*one->ratio, 1.0);
  const double was = *one->ratio;

  const auto steps = m.history().undoCount();
  const json fixes = ok("propose_structure_fixes", {{"member", beam}});
  EXPECT_EQ(m.history().undoCount(), steps);
  ASSERT_FALSE(fixes.at("proposals").empty()) << fixes.dump();
  for (const auto& p : fixes.at("proposals")) {
    EXPECT_NE(p.at("effect").at("status_after"), "over");
    EXPECT_LT(p.at("effect").at("ratio_after").get<double>(), was);
  }
  const json& last = fixes.at("proposals").back();
  EXPECT_EQ(last.at("kind"), "section") << fixes.dump();
  ok("apply_structure_fixes", {{"ids", {last.at("id")}}});
  EXPECT_EQ(m.history().undoCount(), steps + 1);
  EXPECT_EQ(memberResults(m.document()).over, last.at("effect").at("over_after"));
  ASSERT_TRUE(m.undo());
  r = memberResults(m.document());
  ASSERT_TRUE(r.find(beam));
  EXPECT_EQ(r.find(beam)->status, "over");
  EXPECT_DOUBLE_EQ(*r.find(beam)->ratio, was);
}
