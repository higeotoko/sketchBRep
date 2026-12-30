// Lane mcpwalk1 (docs/lanes/mcpwalk1.md): what stopped an AI making its first house by the commands alone: a refusal that did
// not say what was missing, arguments passed over without a word, answers too long to read, no order of work, an opening
// that could not be deleted from a wall with mitred corners, a stair's opened slab still said to be closed.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Modeler.h"

using namespace sbr;
using nlohmann::json;

namespace {
struct Mcpwalk1 : testing::Test {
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
  // Four outer walls, corners mitred, two windows in the south one. Returns that wall.
  std::string house() {
    ok("set_levels", {{"levels", {{{"name", "GL"}, {"elevation", 0}}, {{"name", "1FL"}, {"elevation", 600}}, {{"name", "2FL"}, {"elevation", 3500}}}}});
    std::string south;
    const json corners = {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}};
    for (int i = 0; i < 4; ++i) {
      const json wall = ok("create_wall", {{"points", {corners[i], corners[(i + 1) % 4]}}, {"base", 600}, {"height", 2900},
                                           {"type", "exterior_siding"}});
      const std::string id = wall.contains("id") ? wall["id"].get<std::string>() : wall["ids"][0].get<std::string>();
      if (i == 0) south = id;
    }
    ok("mitre_wall_corners");
    for (int x : {1820, 5460})
      ok("place_openings", {{"host", south}, {"face_normal", {0, -1, 0}}, {"at", {x, 0, 2050}}, {"width", 1650}, {"height", 1100}});
    return south;
  }
};
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}  // namespace

TEST_F(Mcpwalk1, ARefusalNamesWhatIsMissingAndWhatTheCommandTakes) {
  const std::string e = refused("set_site_ground", {{"source", "測量図"}});
  EXPECT_TRUE(has(e, "missing argument 'datum'")) << e;
  EXPECT_TRUE(has(e, "set_site_ground takes:")) << e;
  EXPECT_TRUE(has(e, "samples (array)")) << e;
  // The JSON library's own words never reach the reader.
  const std::string o = refused("overlay");
  EXPECT_FALSE(has(o, "json.exception")) << o;
  EXPECT_TRUE(has(o, "missing argument 'kind'")) << o;
  EXPECT_TRUE(has(o, "walls|columns|rooms")) << o;
  // A command asked for with a wrong name says how to look for one.
  EXPECT_TRUE(has(refused("make_house"), "find_commands"));
}

TEST_F(Mcpwalk1, AnArgumentTheCommandDoesNotKnowIsSaidBesideTheAnswer) {
  const json r = run("list_openings", {{"host", "x"}});
  ASSERT_TRUE(r["ok"].get<bool>());
  ASSERT_TRUE(r.contains("notes")) << r.dump();
  EXPECT_TRUE(has(r["notes"][0], "'host'"));
  EXPECT_TRUE(has(r["notes"][0], "ids"));
  EXPECT_FALSE(run("list_openings").contains("notes"));
  // among the free keys of 'inputs' too
  const json f = run("generate_frame", {{"inputs", {{"roof", "gable"}, {"rooof_pitch", 4}}}});
  ASSERT_TRUE(f["ok"].get<bool>()) << f.dump().substr(0, 500);
  EXPECT_TRUE(has(f.value("notes", json::array()).dump(), "inputs.rooof_pitch")) << f.value("notes", json()).dump();
  EXPECT_FALSE(has(f["notes"].dump(), "'inputs.roof'"));
  // A step of a batch says it as well, once.
  const json b = run("batch", {{"commands", {{{"command", "list_tags"}, {"args", {{"colour", 1}}}}, {{"command", "list_tags"}, {"args", {{"colour", 1}}}}}}});
  ASSERT_TRUE(b.contains("notes"));
  EXPECT_EQ(b["notes"].size(), 1u);
}

TEST_F(Mcpwalk1, ACommandThatMakesAgainListsTheMakersArguments) {
  for (const auto& [again, maker] : {std::pair{"change_porch", "make_porch"}, std::pair{"change_bay_window", "make_bay_window"}}) {
    const json made = ok("find_commands", {{"names", {maker}}})["commands"][0]["input_schema"]["properties"];
    const json listed = ok("find_commands", {{"names", {again}}})["commands"][0]["input_schema"];
    for (const auto& [key, property] : made.items()) EXPECT_TRUE(listed["properties"].contains(key)) << again << " " << key;
    EXPECT_EQ(listed["required"], json::array({"id"}));
  }
  EXPECT_FALSE(run("change_porch", {{"id", "x"}, {"gradient", 6}, {"posts", json::array()}}).contains("notes"));
}

TEST_F(Mcpwalk1, TheMcpAnswerCarriesTheNoteAsATextOfItsOwn) {
  api::McpServer server([&](const std::string& r) { return api.execute(r); }, "test");
  const auto reply = json::parse(*server.handle(
      R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"list_openings","arguments":{"host":"x"}}})"));
  const json content = reply["result"]["content"];
  ASSERT_EQ(content.size(), 2u);
  EXPECT_TRUE(json::parse(content[0]["text"].get<std::string>()).contains("hosts"));
  EXPECT_TRUE(has(content[1]["text"], "note: 知らない引数：'host'"));
}

TEST_F(Mcpwalk1, FromWallsAmongTheInputsMakesTheHouseDrawn) {
  house();
  const json beside = ok("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}, {"roof_pitch", 4}}}});
  const json among = ok("generate_frame", {{"inputs", {{"from_walls", true}, {"roof", "gable"}, {"roof_pitch", 4}}}});
  EXPECT_EQ(among["counts"], beside["counts"]);
  ASSERT_TRUE(among.contains("from_walls"));
  EXPECT_EQ(among["from_walls"]["walls"].size(), 4u);
}

TEST_F(Mcpwalk1, AnOpeningIsDeletedFromAWallWithMitredCorners) {
  const std::string south = house();
  const json before = ok("list_openings", {{"ids", {south}}})["hosts"][0]["openings"];
  ASSERT_EQ(before.size(), 2u);
  EXPECT_EQ(ok("delete_openings", {{"host", south}, {"openings", {before[0]["id"]}}})["remaining"], 1);
  const json left = ok("list_openings", {{"ids", {south}}})["hosts"][0]["openings"];
  ASSERT_EQ(left.size(), 1u);
  EXPECT_EQ(left[0]["id"], before[1]["id"]);
  for (int k = 0; k < 3; ++k) EXPECT_NEAR(left[0]["center"][k].get<double>(), before[1]["center"][k].get<double>(), 1e-6);
  EXPECT_EQ(ok("delete_openings", {{"host", south}, {"openings", {1}}})["remaining"], 0);
  // still a wall of its length, and still mitred when asked
  EXPECT_TRUE(run("member_info", {{"id", south}})["ok"].get<bool>());
  ok("mitre_wall_corners");
  ok("undo");
}

TEST_F(Mcpwalk1, ASlabOpenedForTheStairDoesNotCloseIt) {
  house();
  const json slab = ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"thickness", 36}, {"top", 3500}});
  const json stair = ok("create_stair", {{"path", {{1000, 2000}, {5000, 2000}}}, {"base", 600}, {"top", 3500}, {"width", 800}});
  const auto row = [&] {
    const json stage = ok("permit_checks", {{"stage", 5}});
    for (const json& r : stage["rows"])
      if (has(r["item"], "階段の上の床の開口")) return r;
    return json();
  };
  const json closed = row();
  ASSERT_FALSE(closed.is_null()) << ok("permit_checks", {{"stage", 5}}).dump().substr(0, 1500);
  EXPECT_EQ(closed["command"], "open_floor_for_stair");
  ASSERT_EQ(closed["targets"].size(), 2u) << "the stair and the slab over it";
  EXPECT_EQ(closed["targets"][1], slab["id"]);
  ok("open_floor_for_stair", {{"stair", stair["id"]}});
  EXPECT_TRUE(row().is_null()) << row().dump();
}

TEST_F(Mcpwalk1, TheSitesOutlinesAreMadeFromPoints) {
  const json site = ok("set_site_boundary", {{"points", {{-2000, -4000}, {11000, -4000}, {11000, 9500}, {-2000, 9500}}}, {"source", "測量図"}});
  EXPECT_NEAR(site["area_m2"].get<double>(), 175.5, 1e-6);
  const json ground = ok("set_site_ground", {{"datum", "前面道路中心"}, {"source", "測量図"}, {"samples", {{0, 0, 100}, {7280, 0, 100}, {7280, 5460, 300}, {0, 5460, 300}}}});
  EXPECT_TRUE(ground.contains("outline")) << ground.dump();
  EXPECT_NEAR(ground["reference_average_mm"].get<double>(), 200.0, 1e-6);
  ok("undo");
  EXPECT_TRUE(ok("site_info")["ground"].is_null()) << "the outline and the heights are one step";
  ok("undo");
  EXPECT_TRUE(ok("list_objects")["objects"].empty());
  // what cannot be made leaves nothing behind
  refused("set_site_boundary", {{"points", {{0, 0}, {1, 0}}}});
  EXPECT_TRUE(ok("list_objects")["objects"].empty());
}

TEST_F(Mcpwalk1, PermitChecksWithoutArgumentsIsWhatIsLeft) {
  const json left = ok("permit_checks");
  ASSERT_EQ(left["stages"].size(), 12u);
  const json whole = ok("permit_checks", {{"stages", {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}}});
  EXPECT_LT(left.dump().size(), whole.dump().size());
  std::size_t rows = 0;
  for (std::size_t i = 0; i < 12; ++i) {
    EXPECT_FALSE(left["stages"][i]["title"].get<std::string>().empty());
    EXPECT_EQ(left["stages"][i]["rows"].size() + left["stages"][i]["rows_settled"].get<std::size_t>(), whole["stages"][i]["rows"].size());
    for (const json& r : left["stages"][i]["rows"]) {
      // (lane codereview2: and those not filled in yet, which have nothing to press on the screen)
      const std::string state = r["state"];
      EXPECT_TRUE(r["attention"].get<bool>() || state == "未入力" || state == "未評価" || state == "階待ち" || state == "通り芯待ち") << r.dump();
      ++rows;
    }
  }
  EXPECT_GT(rows, 5u);
  EXPECT_EQ(left["stages"][0]["rows"][0].value("command", std::string()).empty(), false) << left["stages"][0]["rows"][0].dump();
}

TEST_F(Mcpwalk1, EveryCommandTheHelpNamesIsACommand) {
  std::set<std::string> names;
  for (const json& c : ok("describe")) names.insert(c["name"].get<std::string>());
  for (const auto& e : api::CommandApi::appCommandSpecs()) names.insert(e.name);  // render_drawing_set …
  const json guide = ok("get_construction_guide", {{"system", "timber"}, {"section", "work_order"}});
  const std::string text = guide["markdown"];
  std::size_t found = 0;
  for (std::size_t at = 0; (at = text.find('`', at)) != std::string::npos;) {
    const std::size_t end = text.find('`', at + 1);
    ASSERT_NE(end, std::string::npos);
    EXPECT_TRUE(names.count(text.substr(at + 1, end - at - 1))) << text.substr(at + 1, end - at - 1);
    at = end + 1;
    ++found;
  }
  EXPECT_GT(found, 40u);
  EXPECT_LT(text.size(), 16000u) << "an order of work is read at the start: short";
  house();
  const json checks = ok("permit_checks", {{"stages", {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}}});
  for (const json& s : checks["stages"])
    for (const json& r : s["rows"])
      if (r.contains("command")) EXPECT_TRUE(names.count(r["command"].get<std::string>())) << r.dump();
}

TEST_F(Mcpwalk1, TheGuideIsReadBySection) {
  const json whole = ok("get_construction_guide", {{"system", "timber"}});
  for (const char* section : {"roles", "sections", "presets", "recipes", "hardware", "checks", "outputs", "wall_tables"})
    EXPECT_EQ(ok("get_construction_guide", {{"system", "timber"}, {"section", section}})["data"], whole["data"][section]) << section;
  refused("get_construction_guide", {{"system", "timber"}, {"section", "cooking"}});
}

TEST_F(Mcpwalk1, ACommandIsFoundByWords) {
  const auto first = [&](const std::string& query, const std::string& name, std::size_t within) {
    const json c = ok("find_commands", {{"query", query}, {"limit", within}})["commands"];
    for (const json& one : c)
      if (one["name"] == name) return true;
    ADD_FAILURE() << query << ": " << c.dump().substr(0, 900);
    return false;
  };
  first("delete opening", "delete_openings", 3);
  first("壁量", "check_wall_quantity", 10);
  first("roof", "create_roof", 5);
  first("採光", "apply_daylight_factors", 10);
  first("階段の上の床を開ける", "open_floor_for_stair", 10);  // a sentence, no spaces
  const json one = ok("find_commands", {{"names", {"create_roof", "no_such"}}});
  ASSERT_EQ(one["commands"].size(), 1u);
  EXPECT_TRUE(one["commands"][0].contains("input_schema"));
  EXPECT_EQ(one["unknown"], json::array({"no_such"}));
  refused("find_commands");
  const std::string asked = R"({"command":"find_commands","args":{"query":"x"}})";  // outside the macro (MSVC)
  EXPECT_EQ(api.effectOf(asked), api::CommandApi::Effect::Read);
}

TEST_F(Mcpwalk1, LongAnswersHaveAShortForm) {
  house();
  const json preview = ok("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}}}, {"brief", true}});
  EXPECT_TRUE(preview.contains("apply"));
  EXPECT_TRUE(preview.contains("left_out"));
  json apply = {{"from_walls", true}, {"inputs", {{"roof", "gable"}}}, {"brief", true}};
  apply.update(preview["apply"]);
  const std::string frame = ok("generate_frame", apply)["frame"];
  // the foundation's preview says how to apply it, as the frame's does
  json base = {{"inputs", {{"frame", frame}, {"type", "mat"}}}, {"brief", true}};
  const json trial = ok("generate_foundation", base);
  ASSERT_TRUE(trial.contains("apply")) << trial.dump().substr(0, 400);
  base.update(trial["apply"]);
  EXPECT_FALSE(ok("generate_foundation", base)["preview"].get<bool>());
  const json whole = run("list_objects"), brief = run("list_objects", {{"brief", true}});
  EXPECT_LT(brief.dump().size() * 20, whole.dump().size());
  EXPECT_TRUE(has(whole.value("notes", json::array()).dump(), "'brief': true")) << "a long answer says it has a short form";
  EXPECT_FALSE(brief.contains("notes"));
  EXPECT_EQ(brief["result"]["count"], whole["result"]["objects"].size());
  bool inside = false;
  for (const json& o : brief["result"]["objects"]) inside = inside || (o["id"] == frame && o["inside"].get<int>() > 100);
  EXPECT_TRUE(inside) << frame << brief.dump().substr(0, 3000);
  // the short forms change nothing and say what they left out; the schema of each names 'brief'
  const json full = ok("check_structure"), shortened = ok("check_structure", {{"brief", true}});
  EXPECT_EQ(shortened["verdict"], full["verdict"]);
  EXPECT_LT(shortened.dump().size(), full.dump().size());
  for (const char* name : {"check_wall_quantity", "structure_assist", "list_openings", "roof_types", "check_structure"}) {
    const json one = ok("find_commands", {{"names", {name}}})["commands"][0];
    EXPECT_TRUE(one["input_schema"]["properties"].contains("brief")) << name;
    EXPECT_TRUE(ok(name, {{"brief", true}}).contains("left_out")) << name;
  }
}

// base500 (docs/lanes/compare3.md): the frame and the foundation in one batch, with no preview of their own, answered short.
TEST_F(Mcpwalk1, ABatchAnswersShortAndItsStepsReadEachOtherWhole) {
  house();
  const auto step = [](const char* name, json args) { return json{{"command", name}, {"args", std::move(args)}}; };
  json steps = json::array();
  steps.push_back(step("generate_frame", {{"from_walls", true}, {"inputs", {{"roof", "gable"}}}, {"preview", false}}));
  steps.push_back(step("generate_foundation", {{"inputs", {{"frame", "$1.frame"}, {"type", "mat"}}}, {"preview", false}}));
  steps.push_back(step("list_objects", json::object()));
  steps.push_back(step("rename", {{"id", "$3.objects.0.id"}, {"name", "短い答え"}}));  // of a list the short answer leaves out
  const json whole = run("batch", {{"commands", steps}});
  ASSERT_TRUE(whole.value("ok", false)) << whole.dump().substr(0, 900);
  EXPECT_TRUE(has(whole.value("notes", json::array()).dump(), "'brief': true"));
  const int objects = whole["result"]["changes"]["added"].size();
  ok("undo");
  const json brief = ok("batch", {{"commands", steps}, {"brief", true}});
  EXPECT_LT(brief.dump().size() * 8, whole.dump().size());
  EXPECT_EQ(brief["changes"]["added"], objects) << "the same house, its changes counted";
  ASSERT_EQ(brief["results"].size(), 4u);
  EXPECT_TRUE(brief["results"][0]["result"]["frame"].is_string());
  EXPECT_TRUE(brief["results"][1]["result"]["foundation"].is_string());
  // Every warning is kept; the columns left out in openings, a line each before, are one line naming them all (lane wallsfirst2).
  const json kept = brief["results"][0]["result"].value("warnings", json::array());
  const std::string words = kept.dump();
  const std::string omitted = "開口の中の柱を省きました: ";
  std::size_t others = 0;
  for (const json& w : whole["result"]["results"][0]["result"].value("warnings", json::array())) {
    const std::string line = w.get<std::string>();
    if (line.rfind(omitted, 0) == 0) {
      EXPECT_TRUE(has(words, line.substr(omitted.size(), line.find(" / ") - omitted.size()))) << line;
    } else {
      ++others;
      EXPECT_NE(std::find(kept.begin(), kept.end(), w), kept.end()) << line;
    }
  }
  EXPECT_LE(kept.size(), others + 1);
  EXPECT_TRUE(brief["results"][2]["result"].contains("left_out"));
}

TEST_F(Mcpwalk1, TheWallCalculationIsChangedInPart) {
  const json floors = {{{"id", "1F"}, {"name", "1階"}, {"wind_x_m2", 30}, {"wind_y_m2", 40}, {"walls_complete", true}},
                       {{"id", "2F"}, {"name", "2階"}, {"wind_x_m2", 15}, {"wind_y_m2", 20}, {"walls_complete", true}}};
  ok("set_wall_calculation", {{"inputs", {{"height_m", 7.5}, {"wind_coefficient_cm_m2", 50}, {"floors", floors}}}});
  const json r = ok("set_wall_calculation", {{"merge", true}, {"inputs", {{"co_designated", false}, {"floors", {{{"id", "2F"}, {"wind_x_m2", 18}}}}}}});
  EXPECT_TRUE(r.contains("revision"));
  EXPECT_EQ(r["inputs"]["height_m"], 7.5);
  EXPECT_EQ(r["inputs"]["co_designated"], false);
  ASSERT_EQ(r["inputs"]["floors"].size(), 2u);
  EXPECT_EQ(r["inputs"]["floors"][0]["wind_x_m2"], 30);
  EXPECT_EQ(r["inputs"]["floors"][1]["wind_x_m2"], 18);
  EXPECT_EQ(r["inputs"]["floors"][1]["wind_y_m2"], 20);
  // without merge the whole is replaced, as before
  EXPECT_TRUE(ok("set_wall_calculation", {{"inputs", {{"floors", floors}}}})["inputs"].value("height_m", json()).is_null());
}

TEST_F(Mcpwalk1, SeveralGridsAreNamed) {
  for (int x : {0, 20000}) ok("create_grid", {{"origin", {x, 0, 0}}, {"x_spacings", {3640}}, {"y_spacings", {3640}}});
  std::vector<std::string> ids;
  for (const doc::Object& o : m.document().objects())
    if (m.gridSpec(o.id)) ids.push_back(o.id);
  ASSERT_EQ(ids.size(), 2u);
  const std::string e = refused("pin_to_grid");
  for (const std::string& id : ids) EXPECT_TRUE(has(e, id)) << e;
}

TEST_F(Mcpwalk1, TheListOfToolsHasAShortForm) {
  api::McpServer server([&](const std::string& r) { return api.execute(r); }, "test");
  const std::string ask = R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})";
  const std::string whole = *server.handle(ask);
#ifdef _WIN32
  _putenv_s("SBR_MCP_SHORT_TOOLS", "1");
#else
  setenv("SBR_MCP_SHORT_TOOLS", "1", 1);
#endif
  const std::string brief = *server.handle(ask);
#ifdef _WIN32
  _putenv_s("SBR_MCP_SHORT_TOOLS", "");
#else
  unsetenv("SBR_MCP_SHORT_TOOLS");
#endif
  EXPECT_LT(brief.size() * 5, whole.size() * 3);
  EXPECT_EQ(json::parse(brief)["result"]["tools"].size(), json::parse(whole)["result"]["tools"].size());
}

// What two AIs new to the program stumbled on (the trial of the short list, docs/lanes/mcpwalk1.md §6).
TEST_F(Mcpwalk1, WhatTheFirstTimersStumbledOn) {
  ok("set_site_boundary", {{"points", {{-2000, -4000}, {11000, -4000}, {11000, 9000}, {-2000, 9000}}}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {-2000, -4000}}, {"end", {11000, -4000}}, {"kind", "公道"}, {"width_m", 6}, {"source", "道路台帳"}});
  EXPECT_TRUE(has(refused("generate_foundation", {{"inputs", {{"frame", ""}, {"type", "mat"}}}}), "generate_frame"));
  house();
  const json all = run("permit_checks");
  ASSERT_TRUE(all["ok"].get<bool>());
  EXPECT_FALSE(all.contains("notes")) << all["notes"].dump();
  for (const json& s : all["result"]["stages"])
    for (const json& r : s["rows"]) {
      EXPECT_LE(r["details"].get<std::string>().size(), 370u);
      EXPECT_LE(r["targets"].size(), 5u);
    }
}

TEST_F(Mcpwalk1, TheShortListSaysWhatACommandIsForFirst) {
#ifndef _WIN32
  api::McpServer server([&](const std::string& r) { return api.execute(r); }, "test");
  setenv("SBR_MCP_SHORT_TOOLS", "1", 1);
  const json tools = json::parse(*server.handle(R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})"))["result"]["tools"];
  unsetenv("SBR_MCP_SHORT_TOOLS");
  for (const json& t : tools) {
    const std::string d = t["description"];
    EXPECT_NE(d.rfind("docs/lanes/", 0), 0u) << t["name"] << d;
    EXPECT_GT(d.size(), 10u) << t["name"];
    EXPECT_LE(d.size(), 340u) << t["name"];
  }
#endif
}
