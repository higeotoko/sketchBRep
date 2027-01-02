// Lane houses4 (docs/lanes/houses4.md): the places where an AI that saw the commands for the first time got lost while it made
// the four houses of houses3: what a refusal says, what an answer says first, what is taken in one form only.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/RegionalRules.h"

using namespace sbr;
using namespace sbr::doc;
using nlohmann::json;

namespace {
bool has(const std::string& text, const std::string& word) { return text.find(word) != std::string::npos; }

struct Houses4 : testing::Test {
  Modeler m;
  api::CommandApi api{m};
  json run(const std::string& command, const json& args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("result", json::object());
  }
  std::string refused(const std::string& command, const json& args = json::object()) {
    const json r = run(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump().substr(0, 2000);
    return r.value("error", std::string());
  }
  static json parsed(const char* text) { return json::parse(text); }
};
}  // namespace

// query_objects {where: ...} answered with every object: 'where' holds the filters now, and one not known is refused.
TEST_F(Houses4, AFilterNotKnownIsRefusedAndWhereHoldsTheFilters) {
  ok("create_wall", parsed(R"({"points": [[0, 0], [3000, 0]], "thickness": 120, "height": 2400})"));
  ok("create_box", parsed(R"({"origin": [9000, 0, 0], "width": 100, "depth": 100, "height": 100})"));
  const json wall = parsed(R"({"attributes": {"kind": "wall"}})");
  EXPECT_EQ(ok("query_objects").at("total"), 2);
  EXPECT_EQ(ok("query_objects", wall).at("total"), 1);
  EXPECT_EQ(ok("query_objects", {{"where", wall}}).at("total"), 1);
  EXPECT_EQ(ok("aggregate", {{"where", wall}}).at("count"), 1);
  for (const json& bad : {json{{"role", "wall"}}, json{{"where", {{"role", "wall"}}}}}) {
    const std::string why = refused("query_objects", bad);
    EXPECT_TRUE(has(why, "'role'")) << why;
    EXPECT_TRUE(has(why, "attributes")) << why;
  }
  // The set-based edit would have changed them all.
  const json all = parsed(R"({"where": {"role": "wall"}, "commands": [{"command": "rename", "args": {"id": "$id", "name": "x"}}]})");
  EXPECT_TRUE(has(refused("edit_each", all), "'role'"));
}

// The keys inside a list are looked at as well.
TEST_F(Houses4, AnArgumentNotKnownInsideAListIsSaid) {
  const json r = run("layout_storey", parsed(R"({"base": 0, "height": 2800, "preview": true, "rooms": [
      {"name": "居間", "rect": [0, 0, 3640, 3640], "openings": [{"side": "south", "wide": 1200}]}]})"));
  ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 1000);
  const std::string notes = r.value("notes", json::array()).dump();
  EXPECT_TRUE(has(notes, "知らない引数")) << notes;
  EXPECT_TRUE(has(notes, "rooms[].openings[].wide")) << notes;
}

// Every opening that does not go in, with the widths, in one refusal; nothing is made.
TEST_F(Houses4, AllTheOpeningsThatDoNotFitAreSaidTogether) {
  const json plan = parsed(R"({"base": 0, "height": 2800, "rooms": [
      {"name": "居間", "rect": [0, 0, 3640, 3640], "openings": [{"to": "寝室", "width": 3600, "name": "D1"}]},
      {"name": "寝室", "rect": [3640, 0, 7280, 3640], "openings": [{"side": "east", "width": 4000, "name": "W9"},
                                                                   {"side": "south", "width": 1650, "name": "W2"}]}]})");
  const std::string why = refused("layout_storey", plan);
  EXPECT_TRUE(has(why, "2 つ")) << why;
  EXPECT_TRUE(has(why, "D1")) << why;
  EXPECT_TRUE(has(why, "W9")) << why;
  EXPECT_FALSE(has(why, "W2")) << why;
  EXPECT_TRUE(has(why, "壁の面の幅")) << why;
  EXPECT_TRUE(has(why, "3600 mm")) << why;
  EXPECT_FALSE(has(why, "does not fit")) << why;
  EXPECT_TRUE(m.document().objects().empty());
}

// The site's edges are given as [x, y] or [x, y, z], the same everywhere.
TEST_F(Houses4, TheBoundarysPointsAreTakenInPlan) {
  ok("set_site_boundary", parsed(R"({"points": [[0, 0], [12000, 0], [12000, 14000], [0, 14000]], "source": "架空の測量図"})"));
  ok("set_site_road", parsed(R"({"start": [0, 0], "end": [12000, 0], "width_m": 6, "frontage_m": 12, "kind": "42-1-1", "source": "架空"})"));
  ok("set_fire_spread_conditions", parsed(R"({"boundaries": [{"start": [12000, 0], "end": [12000, 14000]}], "source": "架空"})"));
  ok("set_fire_spread_conditions", parsed(R"({"boundaries": [{"start": [12000, 0, 0], "end": [12000, 14000, 0]}], "source": "架空"})"));
  const json half = parsed(R"({"boundaries": [{"start": [12000], "end": [12000, 14000]}], "source": "架空"})");
  EXPECT_TRUE(has(refused("set_fire_spread_conditions", half), "[x, y]"));
}

// A stair's 「ng」 says which size, by how much, and what to change.
TEST_F(Houses4, AStairSaysWhyItIsNotOk) {
  const json narrow = ok("create_stair", parsed(R"({"path": [[0, 0], [0, 960], [910, 960], [910, 0]], "width": 780, "rise": 2900})"));
  EXPECT_NEAR(narrow.at("tread_least").get<double>(), 142.5, 0.5);
  ASSERT_EQ(narrow.at("why_not_ok").size(), 1u) << narrow.dump();
  EXPECT_TRUE(has(narrow.at("why_not_ok")[0], "踏面")) << narrow.at("why_not_ok").dump();
  EXPECT_TRUE(has(narrow.at("why_not_ok")[0], "width"));
  // Lane blankwalk1: the 折り返し that was here (130 left between its turns) is one no more: the winders reach over it.
  const json turned = ok("create_stair", parsed(R"({"path": [[8000, 0], [8000, 1820], [8910, 1820], [8910, 0]], "width": 780, "rise": 2900})"));
  EXPECT_TRUE(turned.at("why_not_ok").empty()) << turned.at("why_not_ok").dump();
  EXPECT_GE(turned.at("tread_least").get<double>(), 150);
  ok("delete", {{"ids", {turned.at("id")}}});
  const json good = ok("create_stair", parsed(R"({"path": [[5000, 0], [5000, 1820], [5910, 1820], [5910, 0]], "width": 910, "rise": 2900})"));
  EXPECT_TRUE(good.at("why_not_ok").empty()) << good.at("why_not_ok").dump();
  // With two stairs the id is asked for with the two named; with one it is that one.
  const std::string both = refused("stair_info");
  EXPECT_TRUE(has(both, good.at("id").get<std::string>())) << both;
  EXPECT_TRUE(has(both, narrow.at("id").get<std::string>())) << both;
  ok("delete", {{"ids", {narrow.at("id")}}});
  EXPECT_EQ(ok("stair_info").at("id"), good.at("id"));
  EXPECT_TRUE(has(refused("roof_info"), "屋根がまだありません"));
}

// A name the sash catalog has not: refused with the names there are; the refusal of a 防火設備 names the argument.
TEST_F(Houses4, TheSashCatalogRefusesANameItHasNot) {
  const json families = ok("sash_catalog").at("families");
  ASSERT_FALSE(families.empty());
  const std::string first = families[0].at("family");
  EXPECT_TRUE(has(refused("sash_catalog", {{"family", "nashi"}}), first));
  EXPECT_TRUE(has(refused("sash_catalog", {{"product", "nashi"}}), first));
  EXPECT_TRUE(has(refused("sash_catalog", {{"product", first}}), "family"));
}

// 横浜市: the two reads of the region's values do not differ.
TEST_F(Houses4, TheOrdinancesReadSaysTheRegionsCandidates) {
  ok("set_site_boundary", parsed(R"({"points": [[0, 0], [12000, 0], [12000, 14000], [0, 14000]], "source": "架空の測量図"})"));
  ok("set_project_outline", parsed(R"({"items": {"address": "神奈川県横浜市西区架空町1番"}})"));
  const json r = ok("site_ordinance"), region = ok("site_region");  // kept: a loop over a temporary's member would dangle
  for (const auto& [part, key] : {std::pair{"energy_zone", "energy_zone"}, std::pair{"snow", "snow"}}) {
    double candidate = -1;
    for (const json& c : region.at("candidates"))
      if (c.at("key") == key && c.at("value").is_number()) candidate = c.at("value");
    ASSERT_TRUE(r.at(part).contains("site_region")) << r.at(part).dump();
    EXPECT_DOUBLE_EQ(r.at(part).at("site_region").at("candidate").get<double>(), candidate) << part;
  }
}

// The alarms' row says why it is 要確認 before anything else.
TEST_F(Houses4, TheAlarmsRowSaysItsReasonFirst) {
  ok("set_levels", parsed(R"({"levels": [{"name": "1FL", "elevation": 0}]})"));
  ok("set_project_outline", parsed(R"({"items": {"main_use": "一戸建ての住宅", "region": "jp-14100"}})"));
  ok("create_wall", parsed(R"({"points": [[0, 0], [8000, 0], [8000, 6000], [0, 6000], [0, 0]], "thickness": 200, "height": 2800})"));
  ok("create_room", parsed(R"({"at": [3000, 3000], "name": "寝室"})"));
  ok("place_device", parsed(R"({"kind": "smoke_detector", "position": [400, 3000, 2700]})"));
  const PermitCheck c = homeFireAlarmCheck(m.document());
  EXPECT_EQ(c.state, "要確認") << c.details;
  EXPECT_EQ(c.details.rfind("要確認の訳：", 0), 0u) << c.details;
  const std::size_t place = c.details.find("[400, 3000]");
  ASSERT_NE(place, std::string::npos) << c.details;
  EXPECT_LT(place, c.details.find("根拠："));
}

// The guide's order of work tells what the four AIs had to find by being refused.
TEST_F(Houses4, TheOrderOfWorkTellsTheLeanToTheSlopeAndTheRegion) {
  const std::string guide = ok("get_construction_guide", {{"system", "timber"}, {"section", "work_order"}}).at("markdown");
  for (const char* word : {"site_region", "高低差のある敷地", "split_at", "why_not_ok", "generate_frame の答えの frame", "下屋の屋根"})
    EXPECT_TRUE(has(guide, word)) << word;
}
