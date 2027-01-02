// docs/lanes/mcp-thick.md: the AI can read back everything it writes (every writing command names its read-back,
// and the read-backs give the keys the writing commands take); place_openings finds the wall at a point; the
// devices are listed.
#include <algorithm>
#include <gtest/gtest.h>
#include <gp_Pnt.hxx>
#include <nlohmann/json.hpp>
#include <set>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

using json = nlohmann::json;
using sbr::api::CommandApi;

namespace {
struct McpThick : testing::Test {
  sbr::doc::Modeler modeler;
  CommandApi api{modeler};
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  std::string refused(const std::string& command, json args) {
    json r = call(command, args);
    EXPECT_FALSE(r.value("ok", true)) << command << ": " << r.dump();
    return r.value("error", std::string());
  }
};
}  // namespace

// 5. Every command that writes the model names the command that reads it back, and that one reads.
TEST_F(McpThick, EveryWritingCommandHasAReadBack) {
  CommandApi withApp{modeler};
  for (CommandApi::Extension e : CommandApi::appCommandSpecs()) withApp.addExtension(std::move(e));
  const json list = json::parse(withApp.schemaJson());
  std::map<std::string, std::string> effect;
  for (const json& c : list) effect[c.at("name")] = c.at("effect");
  int writes = 0;
  std::vector<std::string> missing, wrong;
  for (const json& c : list) {
    const std::string name = c.at("name");
    if (c.at("effect") != "model_write") continue;
    ++writes;
    if (!c.contains("read_back")) {
      missing.push_back(name);
      continue;
    }
    const std::string back = c.at("read_back");
    // set_drawing_pen with none of its keys says what the pen is; other_laws (lane otherlaw1) without 'set' only reads.
    if (back == name && (name == "set_drawing_pen" || name == "other_laws")) continue;
    if (!effect.count(back) || effect.at(back) != "read") wrong.push_back(name + " -> " + back);
  }
  EXPECT_GT(writes, 150);
  std::string names;
  for (const auto& n : missing) names += n + " ";
  EXPECT_TRUE(missing.empty()) << "writing commands without a read-back (add them to readBacks() in CommandApi.cpp "
                                  "and to docs/lanes/mcp-thick.md): " << names;
  names.clear();
  for (const auto& n : wrong) names += n + " ";
  EXPECT_TRUE(wrong.empty()) << "read-backs that are not reading commands: " << names;
}

// Commands named as reads are reads (the AI's client runs them without asking; docs/lanes/mcp-thick.md found
// list_rooms, get_levels, roof_info and others marked as writing).
TEST_F(McpThick, ReadingCommandsAreMarkedAsReads) {
  const json list = json::parse(api.schemaJson());
  std::vector<std::string> wrong;
  for (const json& c : list) {
    const std::string name = c.at("name");
    const auto ends = [&](const std::string& s) {
      return name.size() > s.size() && name.compare(name.size() - s.size(), s.size(), s) == 0;
    };
    if (c.at("effect") == "external_io") continue;  // export_schedule writes a file
    const bool reading = name.rfind("list_", 0) == 0 || name.rfind("get_", 0) == 0 || ends("_info") ||
                         ends("_table") || ends("_review") || ends("_schedule") || ends("_types") ||
                         name == "site_info" || name == "fire_spread_conditions";
    if (reading && c.at("effect") != "read") wrong.push_back(name);
  }
  std::string names;
  for (const auto& n : wrong) names += n + " ";
  EXPECT_TRUE(wrong.empty()) << names;
  EXPECT_EQ(api.effectOf(R"({"command":"site_info"})"), CommandApi::Effect::Read);
  EXPECT_EQ(api.effectOf(R"({"command":"list_devices"})"), CommandApi::Effect::Read);
}

// 2. site_info: what set_site_* (and set_energy_route, set_vicinity_map, set_fire_spread_conditions) keep, with
// their keys.
TEST_F(McpThick, SiteInfoReadsBackTheSiteCommandsWithTheirKeys) {
  json empty = ok("site_info");
  EXPECT_TRUE(empty["boundary"].is_null());
  EXPECT_TRUE(empty["north"].is_null());
  EXPECT_FALSE(empty["fire_spread_conditions"]["configured"].get<bool>());

  const std::string site =
      ok("create_polygon", {{"points", {{-3000, -500, 0}, {11000, -500, 0}, {11000, 12000, 0}, {-3000, 12000, 0}}}})["id"];
  ok("set_site_boundary", {{"outline", site}, {"source", "測量図"}});
  ok("set_site_road", {{"start", {-3000, -500, 0}}, {"end", {11000, -500, 0}}, {"kind", "法42条1項1号"},
                       {"source", "道路台帳"}, {"width_m", 4}, {"frontage_m", 14}});
  ok("set_site_north", {{"angle", 12.5}, {"source", "測量図"}, {"checked_on", "2026-12-03"}});
  ok("set_site_zone", {{"zone", "residential"}, {"source", "都市計画図"}});
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "地域区分の告示"}});
  ok("set_vicinity_map", {{"lat", 35.6}, {"lon", 139.6}, {"zoom", 17}, {"layer", "pale"},
                          {"marks", {{{"name", "駅"}, {"lat", 35.61}, {"lon", 139.61}}}}});
  ok("set_fire_spread_conditions", {{"boundaries", {{{"start", {11000, -500, 0}}, {"end", {11000, 12000, 0}}}}},
                                    {"source", "現況測量図"}});

  const json s = ok("site_info");
  EXPECT_EQ(s["boundary"]["outline"], site);
  EXPECT_EQ(s["boundary"]["source"], "測量図");
  EXPECT_NEAR(s["boundary"]["area_m2"].get<double>(), 14.0 * 12.5, 1e-6);
  EXPECT_EQ(s["boundary"]["vertices"].size(), 4u);
  ASSERT_EQ(s["roads"].size(), 1u);
  const json& road = s["roads"][0];
  EXPECT_EQ(road["kind"], "法42条1項1号");
  EXPECT_EQ(road["source"], "道路台帳");
  EXPECT_DOUBLE_EQ(road["width_m"].get<double>(), 4.0);
  EXPECT_DOUBLE_EQ(road["frontage_m"].get<double>(), 14.0);
  EXPECT_TRUE(road["first"].get<bool>());
  EXPECT_NEAR(road["start"][1].get<double>(), -500, 1e-6);
  EXPECT_NEAR(road["end"][1].get<double>(), -500, 1e-6);
  EXPECT_DOUBLE_EQ(s["north"]["angle"].get<double>(), 12.5);
  EXPECT_EQ(s["north"]["source"], "測量図");
  EXPECT_EQ(s["north"]["checked_on"], "2026-12-03");
  EXPECT_EQ(s["zone"]["zone"], "residential");
  EXPECT_EQ(s["zone"]["source"], "都市計画図");
  EXPECT_EQ(s["energy_route"]["route"], "spec");
  EXPECT_EQ(s["energy_route"]["region"], 6);
  EXPECT_EQ(s["vicinity_map"]["zoom"], 17);
  EXPECT_EQ(s["vicinity_map"]["layer"], "pale");
  ASSERT_EQ(s["vicinity_map"]["marks"].size(), 1u);
  EXPECT_EQ(s["vicinity_map"]["marks"][0]["name"], "駅");
  EXPECT_TRUE(s["ground"].is_null());

  // The fire spread base lines as set_fire_spread_conditions takes them; the same from its own read-back.
  const json f = ok("fire_spread_conditions");
  EXPECT_EQ(f, s["fire_spread_conditions"]);
  EXPECT_TRUE(f["configured"].get<bool>());
  EXPECT_FALSE(f["basis_changed"].get<bool>());
  EXPECT_EQ(f["source"], "現況測量図");
  EXPECT_FALSE(f["parallel_road_confirmed"].get<bool>());
  ASSERT_EQ(f["boundaries"].size(), 1u);
  const json& edge = f["boundaries"][0];
  EXPECT_NEAR(edge["start"][0].get<double>(), 11000, 1e-6);
  EXPECT_NEAR(edge["end"][0].get<double>(), 11000, 1e-6);
  // Written again from what was read: nothing changes (the keys are the same).
  const long long before = modeler.history().revision();
  ok("set_fire_spread_conditions", {{"boundaries", f["boundaries"]}, {"source", f["source"]},
                                    {"parallel_road_confirmed", f["parallel_road_confirmed"]}});
  EXPECT_EQ(ok("fire_spread_conditions"), f);
  EXPECT_EQ(modeler.history().revision(), before);

  // The drainage as set_site_drainage keeps it.
  const json drainage = ok("set_site_drainage", {{"points", {{{"kind", "rain_basin"}, {"at", {1000, 1000}}}}},
                                                {"source", "現況測量図"}});
  EXPECT_EQ(ok("site_info")["drainage"], drainage);
}

// 3. place_openings finds the wall at the point, refuses with the reason, and names the neighbour on the same line.
TEST_F(McpThick, PlaceOpeningsFindsTheWallAtThePoint) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  // One line of wall drawn as two (as walls split where another crosses, docs/410).
  const json lower = ok("create_wall", {{"points", {{0, 0}, {4000, 0}, {8000, 0}}}, {"thickness", 120}, {"height", 3000}});
  ASSERT_EQ(lower["ids"].size(), 2u);
  const std::string west = lower["ids"][0], east = lower["ids"][1];
  const json upper = ok("create_wall", {{"points", {{0, 0}, {8000, 0}}}, {"base", 3000}, {"thickness", 120}, {"height", 2800}});
  const std::string up = upper["ids"][0];

  // No host: the wall the point is in.
  json r = ok("place_openings", {{"at", {6000, 0, 1000}}, {"width", 800}, {"height", 2000}});
  EXPECT_EQ(r["host"], east);
  EXPECT_TRUE(r["found_by_point"].get<bool>());
  ASSERT_EQ(r["face_normal"].size(), 3u);
  json openings = ok("list_openings", {{"ids", {east}}})["hosts"];
  ASSERT_EQ(openings.size(), 1u);
  ASSERT_EQ(openings[0]["openings"].size(), 1u);
  EXPECT_NEAR(openings[0]["openings"][0]["center"][0].get<double>(), 6000, 1.0);

  // On the second storey's floor: the wall standing on it, not the one below.
  r = ok("place_openings", {{"at", {2000, 0, 3000}}, {"width", 1600}, {"height", 1100}, {"sill", 900}});
  EXPECT_EQ(r["host"], up);

  // Nothing there, or two walls (the end of one is the start of the other): refused with the reason.
  std::string why = refused("place_openings", {{"at", {2000, 3000, 1000}}, {"width", 800}, {"height", 2000}});
  EXPECT_NE(why.find("通る壁がありません"), std::string::npos) << why;
  why = refused("place_openings", {{"at", {4000, 0, 1000}}, {"width", 800}, {"height", 2000}});
  EXPECT_NE(why.find("2 枚以上の壁"), std::string::npos) << why;
  EXPECT_NE(why.find(west), std::string::npos) << why;
  EXPECT_NE(why.find(east), std::string::npos) << why;

  // The host named, the point in the next wall on its line: the reason names that wall.
  why = refused("place_openings", {{"host", west}, {"at", {5000, 0, 1000}}, {"face_normal", {0, -1, 0}},
                                   {"width", 800}, {"height", 2000}});
  EXPECT_NE(why.find("同じ線の隣の壁 " + east), std::string::npos) << why;
  // The host named, the opening running past its end into the next wall: said in the reason.
  why = refused("place_openings", {{"host", west}, {"at", {3700, 0, 1000}}, {"face_normal", {0, -1, 0}},
                                   {"width", 1200}, {"height", 2000}});
  EXPECT_NE(why.find("同じ線の隣の壁 " + east), std::string::npos) << why;

  // The host and the point as before (docs/410's script): unchanged.
  r = ok("place_openings", {{"host", west}, {"at", {1500, 0, 0}}, {"face_normal", {0, -1, 0}}, {"width", 800},
                            {"height", 2000}});
  EXPECT_EQ(r["host"], west);
  EXPECT_FALSE(r.contains("found_by_point"));
}

// 4. list_devices: kind, position, note, mount and the other inputs, and the room.
TEST_F(McpThick, ListDevicesGivesWhatPlaceAndChangeDeviceTake) {
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
  ok("create_wall", {{"points", {{0, 0}, {6000, 0}, {6000, 5000}, {0, 5000}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
  const std::string kitchen = ok("create_room", {{"at", {3000, 2500}}, {"name", "台所"}})["id"];
  const std::string smoke = ok("place_device", {{"kind", "smoke_detector"}, {"position", {3000, 2500, 2400}},
                                                {"note", "光電式"}, {"mount", "ceiling"}})["id"];
  const std::string stove = ok("place_device", {{"kind", "cooking_appliance"}, {"position", {1000, 600, 850}},
                                                {"note", "ガスこんろ 都市ガス 10.78kW"}})["id"];
  ok("change_device", {{"id", stove}, {"fuel", "city_gas"}, {"heat", 10.78}});
  const std::string fan = ok("place_device", {{"kind", "exhaust_fan"}, {"position", {8000, 2500, 2100}},
                                              {"airflow", {1, 0}}})["id"];

  const json all = ok("list_devices")["devices"];
  ASSERT_EQ(all.size(), 3u);
  const auto find = [&](const std::string& id) {
    for (const json& d : all)
      if (d["id"] == id) return d;
    return json();
  };
  const json s = find(smoke);
  EXPECT_EQ(s["kind"], "smoke_detector");
  EXPECT_FALSE(s["label"].get<std::string>().empty());
  EXPECT_EQ(s["note"], "光電式");
  EXPECT_EQ(s["mount"], "ceiling");
  EXPECT_NEAR(s["position"][2].get<double>(), 2400, 1e-6);
  EXPECT_EQ(s["room"]["id"], kitchen);
  EXPECT_EQ(s["room"]["name"], "台所");
  const json c = find(stove);
  EXPECT_EQ(c["fuel"], "city_gas");
  EXPECT_DOUBLE_EQ(c["heat"].get<double>(), 10.78);
  EXPECT_EQ(c["room"]["name"], "台所");
  const json f = find(fan);
  EXPECT_TRUE(f["room"].is_null());  // outside the walls
  EXPECT_NEAR(f["airflow"][0].get<double>(), 1.0, 1e-9);

  // 'kind' filters; change_device takes what was read.
  EXPECT_EQ(ok("list_devices", {{"kind", "smoke_detector"}})["devices"].size(), 1u);
  ok("change_device", {{"id", smoke}, {"position", s["position"]}, {"note", s["note"]}, {"mount", "wall"}});
  EXPECT_EQ(ok("list_devices", {{"kind", "smoke_detector"}})["devices"][0]["mount"], "wall");
}

// 2. The openings' marks, daylight, performance and fire equipment in list_openings, with the setters' keys.
TEST_F(McpThick, ListOpeningsReadsBackTheOpeningSetters) {
  const std::string wall =
      ok("create_wall", {{"points", {{0, 0}, {4000, 0}}}, {"thickness", 120}, {"height", 2800}})["ids"][0];
  ok("place_openings", {{"host", wall}, {"at", {2000, 0, 0}}, {"face_normal", {0, -1, 0}}, {"width", 1600},
                        {"height", 1100}, {"sill", 900}});
  ok("set_opening_mark", {{"host", wall}, {"mark", "AW-1"}, {"product", "APW330"}});
  ok("set_opening_daylight", {{"host", wall}, {"factor", 1.2}, {"basis", "D/H"}, {"ventilation_m2", 0.8}});
  ok("set_opening_veranda", {{"host", wall}, {"veranda", true}});
  ok("set_opening_performance", {{"host", wall}, {"u_value", 2.33}, {"glass", "Low-E 複層"}, {"source", "カタログ"},
                                 {"solar_gain", 0.4}});
  ok("set_opening_fire_equipment", {{"host", wall}, {"spec", "防火設備"}, {"certification", "EB-0001"}, {"source", "認定書"}});
  const json o = ok("list_openings", {{"ids", {wall}}})["hosts"][0]["openings"][0];
  EXPECT_EQ(o["mark"], "AW-1");
  EXPECT_EQ(o["product"], "APW330");
  EXPECT_DOUBLE_EQ(o["daylight"]["factor"].get<double>(), 1.2);
  EXPECT_EQ(o["daylight"]["basis"], "D/H");
  EXPECT_DOUBLE_EQ(o["daylight"]["ventilation_m2"].get<double>(), 0.8);
  EXPECT_TRUE(o["veranda"].get<bool>());
  EXPECT_DOUBLE_EQ(o["performance"]["u_value"].get<double>(), 2.33);
  EXPECT_EQ(o["performance"]["glass"], "Low-E 複層");
  EXPECT_DOUBLE_EQ(o["performance"]["solar_gain"].get<double>(), 0.4);
  EXPECT_EQ(o["fire_equipment"]["spec"], "防火設備");
  EXPECT_EQ(o["fire_equipment"]["certification"], "EB-0001");
}

// get_section (set_section), and get_object's 'locked' (set_locked).
TEST_F(McpThick, SectionAndLockedReadBack) {
  EXPECT_TRUE(ok("get_section")["section"].is_null());
  ok("set_section", {{"origin", {0, 0, 1100}}, {"normal", {0, 0, 1}}});
  const json s = ok("get_section");
  ASSERT_TRUE(s["section"].is_object());
  EXPECT_DOUBLE_EQ(s["section"]["origin"][2].get<double>(), 1100);
  EXPECT_DOUBLE_EQ(s["section"]["normal"][2].get<double>(), 1);
  ok("set_section");
  EXPECT_TRUE(ok("get_section")["section"].is_null());

  const std::string box = ok("create_box", {{"origin", {0, 0, 0}}, {"width", 100}, {"depth", 100}, {"height", 100}})["id"];
  EXPECT_FALSE(ok("get_object", {{"id", box}}).contains("locked"));
  ok("set_edges_hidden", {{"id", box}, {"edges", {3}}});
  EXPECT_EQ(ok("get_object", {{"id", box}})["hidden_edges"], json::array({3}));
  ok("set_locked", {{"ids", {box}}, {"locked", true}});
  EXPECT_TRUE(ok("get_object", {{"id", box}})["locked"].get<bool>());
}
