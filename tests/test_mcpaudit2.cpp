// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): the screen and MCP side by side: what only the screen could read, inputs whose other
// values went when one was given, and refusals an AI could not act on.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Mcpaudit2 : testing::Test {
  doc::Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, json args = json::object()) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command;
    return r.value("error", std::string());
  }
  std::string wall() {
    const json w = ok("create_wall", {{"points", {{0, 0}, {5460, 0}}}, {"base", 0}, {"height", 2800}, {"type", "exterior_siding"}});
    return w.contains("id") ? w["id"].get<std::string>() : w["ids"][0].get<std::string>();
  }
  void site() {
    ok("set_site_boundary", {{"points", {{-3000, -3000}, {12000, -3000}, {12000, 12000}, {-3000, 12000}}}, {"source", "架空の測量図"}});
  }
  std::size_t undos() { return m.history().undoCount(); }
};
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
constexpr const char* kNobody = "00000000-0000-4000-8000-000000000000";
}  // namespace

// ---- a refusal says what to do next
TEST_F(Mcpaudit2, AMisspeltCommandIsAnsweredWithTheLikelyOnes) {
  EXPECT_TRUE(has(refused("create_walls"), "create_wall")) << refused("create_walls");
  EXPECT_TRUE(has(refused("get_rooms"), "list_rooms")) << refused("get_rooms");
  EXPECT_TRUE(has(refused("zzzz"), "find_commands"));
}

TEST_F(Mcpaudit2, AWrongKindNamesItsArgument) {
  const std::string said = refused("create_box", {{"origin", {0, 0, 0}}, {"width", "3m"}, {"depth", 1000}, {"height", 1000}});
  EXPECT_TRUE(has(said, "'width' must be a number")) << said;
  EXPECT_TRUE(has(said, "3m")) << said;
}

TEST_F(Mcpaudit2, AnUnknownIdIsSaidAndANameGivesItsId) {
  const std::string id = wall();
  EXPECT_TRUE(has(refused("move", {{"ids", json::array({kNobody})}, {"vector", {1, 0, 0}}}), kNobody));
  // One id not in a list is taken as it is, and nothing is said beside it.
  const json one = run("move", {{"ids", id}, {"vector", {1, 0, 0}}});
  EXPECT_TRUE(one.value("ok", false) && !one.contains("notes")) << one;
  ok("rename", {{"id", id}, {"name", "南の壁"}});
  const std::string said = refused("move", {{"ids", json::array({"南の壁"})}, {"vector", {1, 0, 0}}});
  EXPECT_TRUE(has(said, id)) << said;
}

TEST_F(Mcpaudit2, WhatWasPassedOverIsSaidBesideTheAnswer) {
  const json r = run("hide", {{"ids", json::array({kNobody})}});
  ASSERT_TRUE(r.contains("notes")) << r;
  EXPECT_TRUE(has(r["notes"].dump(), kNobody)) << r;
  // Nothing passed over: nothing said; a deleted object's own id is no stranger.
  const std::string id = wall();
  const json gone = run("delete", {{"ids", json::array({id})}});
  EXPECT_TRUE(gone.value("ok", false)) << gone;
  EXPECT_FALSE(gone.contains("notes")) << gone;
}

TEST_F(Mcpaudit2, ARefusalByMcpKeepsItsNotes) {
  api::McpServer server([&](const std::string& request) { return api.execute(request); });
  const json call = {{"jsonrpc", "2.0"}, {"id", 1}, {"method", "tools/call"},
                     {"params", {{"name", "create_box"}, {"arguments", {{"origin", {0, 0, 0}}, {"widht", 100}, {"depth", 100}, {"height", 100}}}}}};
  const json answer = json::parse(server.handle(call.dump()).value());
  ASSERT_TRUE(answer["result"].value("isError", false)) << answer;
  EXPECT_TRUE(has(answer.dump(), "widht")) << answer;
}

TEST_F(Mcpaudit2, EveryNumberSaysItsUnitAndNoWordDoes) {
  const json all = json::parse(api.schemaJson());
  for (const json& c : all) {
    const json properties = c["input_schema"].value("properties", json::object());
    for (const auto& [key, p] : properties.items()) {
      if (c["name"] == "create_box" && key == "width") EXPECT_EQ(p.value("description", ""), "mm");
      if (c["name"] == "set_insulation" && key == "conductivity") EXPECT_TRUE(has(p.value("description", ""), "W/")) << p;
      if (p.is_object() && p.value("type", json()) == "string") EXPECT_NE(p.value("description", ""), "mm") << c["name"] << key;
    }
  }
  const std::string said = refused("place_device");
  EXPECT_FALSE(has(said, "(string, mm")) << said;
}

// ---- an input given in part keeps the rest
TEST_F(Mcpaudit2, InsulationGivenInPartKeepsTheRest) {
  const std::string id = wall();
  EXPECT_TRUE(has(refused("set_insulation", {{"ids", json::array({id})}, {"thickness_mm", 105}}), "material"));
  ok("set_insulation", {{"ids", json::array({id})}, {"material", "グラスウール"}, {"thickness_mm", 90}, {"conductivity", 0.038}, {"source", "カタログ"}});
  const std::size_t before = undos();
  ok("set_insulation", {{"ids", json::array({id})}, {"thickness_mm", 105}});
  EXPECT_EQ(undos(), before + 1);
  const std::string now = ok("get_object", {{"id", id}}).dump();
  EXPECT_TRUE(has(now, "グラスウール") && has(now, "105") && has(now, "カタログ") && has(now, "0.038")) << now;
}

TEST_F(Mcpaudit2, TheEnergyRouteKeepsTheRegion) {
  site();
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "市の告示"}});
  ok("set_energy_route", {{"route", "performance"}});
  const json now = ok("site_info");
  EXPECT_TRUE(has(now.dump(), "市の告示")) << now;
}

TEST_F(Mcpaudit2, TheHeightStudyKeepsWhatIsNotGivenAndPartsAreCompared) {
  EXPECT_TRUE(has(refused("compare_combined_height"), "set_height_study"));
  site();
  const std::string id = wall();
  ok("set_height_study", {{"ground_z", 0}, {"neighbor", {{"rise_m", 20}, {"slope", 1.25}}}, {"north_rise_m", 5}});
  const auto again = run("set_height_study", {{"north_rise_m", 10}});
  ASSERT_TRUE(again.value("ok", false)) << again;
  const json now = ok("height_study");
  EXPECT_TRUE(has(now.dump(), "1.25")) << now;
  ok("set_height_study", {{"north_rise_m", nullptr}});
  EXPECT_TRUE(has(ok("height_study").dump(), "1.25"));
  EXPECT_TRUE(has(refused("compare_combined_height", {{"ids", json::array({kNobody})}}), kNobody));
}

TEST_F(Mcpaudit2, APerformanceTakenAwayDoesNotTakeNewValuesWithIt) {
  const std::string id = wall();
  ok("place_openings", {{"host", id}, {"face_normal", {0, -1, 0}}, {"at", {2000, 0, 1500}}, {"width", 1650}, {"height", 1100}});
  EXPECT_FALSE(refused("set_opening_performance", {{"host", id}, {"u_value", -1}, {"solar_gain", 0.4}}).empty());
  ok("set_opening_performance", {{"host", id}, {"u_value", 2.33}, {"source", "カタログ"}, {"solar_gain", 0.4}});
}

// ---- what only the screen showed
TEST_F(Mcpaudit2, TheFormsTableIsReadWithTheCallThatConfirms) {
  site();
  ok("set_project_outline", {{"items", {{"project_name", "丘の家"}}}});
  const std::size_t before = undos();
  const json t = ok("permit_form_transfer");
  EXPECT_FALSE(t["rows"].empty());
  EXPECT_TRUE(has(t["rows"].dump(), "丘の家")) << t["states"];
  const json few = ok("permit_form_transfer", {{"form", "summary"}, {"state", "要記入"}});
  EXPECT_LT(few["rows"].size(), t["rows"].size());
  for (const json& r : few["rows"]) EXPECT_TRUE(has(r["state"], "要記入"));
  EXPECT_TRUE(has(refused("permit_form_transfer", {{"form", "x"}}), "application"));
  EXPECT_EQ(undos(), before);
}

TEST_F(Mcpaudit2, TheFrameCheckGivesItsCsv) {
  const json r = ok("check_frame", {{"system", "timber"}, {"include_csv", true}});
  ASSERT_TRUE(r.contains("csv")) << r.dump().substr(0, 400);
  const std::string csv = r["csv"];
  EXPECT_EQ(csv.rfind("\xEF\xBB\xBFrule,status,", 0), 0u);
  EXPECT_FALSE(ok("check_frame", {{"system", "timber"}}).contains("csv"));
}
