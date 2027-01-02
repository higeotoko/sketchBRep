// Lane mep1 (docs/lanes/mep1.md): the building services drawings, stage 1: the points (place_device of the services'
// kinds), the 配管設備の使用材料表・仕様書 and the electricity's supply as given, each fixture's drain going to the nearest
// basin (or stack) unless chosen, the system from the connections, the review against 表一, and the drawing set's sheets.
#include <algorithm>
#include <cmath>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Mep.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"
#include "sbr/draw/SheetCheck.h"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>

using json = nlohmann::json;
using sbr::api::CommandApi;
namespace doc = sbr::doc;
namespace draw = sbr::draw;

namespace {

struct Mep : testing::Test {
  doc::Modeler modeler;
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
  std::string toilet, kitchen, bath, toilet2;
  // A 2-storey box 7280 × 5460 with a toilet and a kitchen on 1FL, a unit bath on 1FL and a toilet on 2FL.
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}, {0, 0}}}, {"thickness", 120}, {"height", 2800}});
    ok("create_slab", {{"outline", {{0, 0}, {7280, 0}, {7280, 5460}, {0, 5460}}}, {"top", 0}, {"thickness", 200}});
    toilet = ok("place_fixture", {{"product", "amage-tank"}, {"position", {600, 500, 0}}})["id"];
    kitchen = ok("place_fixture", {{"product", "sierra-wall-2550"}, {"position", {5000, 5000, 0}}})["id"];
    bath = ok("place_fixture", {{"product", "lidea-1616"}, {"position", {1000, 4500, 0}}})["id"];
    toilet2 = ok("place_fixture", {{"product", "amage-tank"}, {"position", {600, 500, 3000}}})["id"];
  }
  void drainage() {
    ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {-600, 300}}, {"name", "No.1"}},
                                         {{"kind", "rain_basin"}, {"at", {500, 6000}}},
                                         {{"kind", "sewage_basin"}, {"at", {7800, 5200}}, {"name", "No.2"}},
                                         {{"kind", "public_basin"}, {"at", {7800, -1500}}}}},
                             {"source", "架空（例題）"}});
  }
  json fixtureOf(const json& info, const std::string& id) {
    for (const json& f : info["fixtures"])
      if (f["id"] == id) return f;
    return {};
  }
  doc::MepReviewRow review(const std::string& item) {
    for (const auto& r : doc::mepReview(modeler.document()))
      if (r.item == item) return r;
    return {};
  }
};

}  // namespace

// The services' points are devices of more kinds: placed, read back with their system, drawn on the services plans only.
TEST_F(Mep, ThePointsAreDevicesOfTheirSystem) {
  const std::string board = ok("place_device", {{"kind", "distribution_board"}, {"position", {7000, 2000, 1800}}})["id"];
  ok("place_device", {{"kind", "water_meter"}, {"position", {7600, -800, 0}}});
  ok("place_device", {{"kind", "stop_valve"}, {"position", {7400, -600, 0}}, {"note", "φ20"}});
  ok("place_device", {{"kind", "gas_cock"}, {"position", {5000, 5300, 600}}});
  json list = ok("list_devices")["devices"];
  ASSERT_EQ(list.size(), 4u);
  std::map<std::string, std::string> system;
  for (const json& d : list) system[d["kind"]] = d["system"];
  EXPECT_EQ(system["distribution_board"], "electrical");
  EXPECT_EQ(system["water_meter"], "plumbing");
  EXPECT_EQ(system["gas_cock"], "gas");
  // Moved and taken away like any device (one undo step each).
  ok("change_device", {{"id", board}, {"position", {7000, 2500, 1800}}});
  EXPECT_NEAR(doc::Modeler::devicesIn(modeler.document()).front().position.Y(), 2500, 1e-6);
  ASSERT_TRUE(modeler.undo());
  EXPECT_NEAR(doc::Modeler::devicesIn(modeler.document()).front().position.Y(), 2000, 1e-6);
  refused("place_device", {{"kind", "boiler"}, {"position", {0, 0, 0}}});
  // The plan of the storey leaves them out; the services plan draws them, with the fixtures' marks and the legend.
  draw::ViewSpec plan = draw::planView(1100);
  plan.depth = 1500;
  const auto ordinary = draw::makeView(modeler.document(), plan);
  ASSERT_TRUE(ordinary);
  EXPECT_FALSE(std::any_of(ordinary->symbols.begin(), ordinary->symbols.end(),
                           [](const std::string& s) { return s.rfind("device:distribution_board", 0) == 0; }));
  plan.mep = true;
  const auto services = draw::makeView(modeler.document(), plan);
  ASSERT_TRUE(services);
  EXPECT_TRUE(std::any_of(services->symbols.begin(), services->symbols.end(),
                          [](const std::string& s) { return s.rfind("device:distribution_board", 0) == 0; }));
  EXPECT_TRUE(services->symbols.count("mep_mark:mixed_tap"));  // the kitchen
  EXPECT_TRUE(services->symbols.count("mep_mark:tap"));        // the toilet
  EXPECT_TRUE(services->symbols.count("mep_mark:drain"));
  EXPECT_FALSE(services->symbols.count("mep_mark:reheat"));   // no water heater yet
  // Each fixture of the storey says where it drains (no basin yet: 未入力).
  int marks = 0;
  for (const auto& m : services->bracingMarks)
    if (m.text.rfind("排水→", 0) == 0) {
      ++marks;
      EXPECT_EQ(m.text, "排水→未入力");
    }
  EXPECT_EQ(marks, 3);  // 1FL: toilet, kitchen, bath
}

// A fixture drains to the nearest 汚水ます (not a 雨水ます), an upper storey's down the nearest stack; the person may
// choose another, one undo step; a basin taken away leaves the choice "missing".
TEST_F(Mep, EachFixtureDrainsToTheNearestBasinUnlessChosen) {
  drainage();
  json info = ok("plumbing_info");
  EXPECT_EQ(fixtureOf(info, toilet)["drain_to"], "basin:1");
  EXPECT_EQ(fixtureOf(info, toilet)["drain_name"], "汚水ます No.1");
  EXPECT_EQ(fixtureOf(info, kitchen)["drain_to"], "basin:3");
  EXPECT_EQ(fixtureOf(info, bath)["drain_to"], "basin:1");  // the rain basin at (500, 6000) is nearer, but not taken
  EXPECT_EQ(fixtureOf(info, toilet2)["drain_to"], "basin:1");  // no stack: the nearest basin
  EXPECT_FALSE(fixtureOf(info, toilet)["hot"].get<bool>());
  EXPECT_TRUE(fixtureOf(info, kitchen)["hot"].get<bool>());
  const std::string stack = ok("place_device", {{"kind", "drain_stack"}, {"position", {2000, 300, 0}}, {"note", "PS1"}})["id"];
  info = ok("plumbing_info");
  EXPECT_EQ(fixtureOf(info, toilet2)["drain_to"], stack);  // 2FL: down the stack
  EXPECT_EQ(fixtureOf(info, toilet)["drain_to"], "basin:1");  // 1FL stays
  ok("set_fixture_plumbing", {{"id", toilet}, {"drain_to", "basin:3"}, {"hot", "yes"}});
  info = ok("plumbing_info");
  EXPECT_EQ(fixtureOf(info, toilet)["drain_to"], "basin:3");
  EXPECT_TRUE(fixtureOf(info, toilet)["drain_given"].get<bool>());
  EXPECT_TRUE(fixtureOf(info, toilet)["hot"].get<bool>());
  ASSERT_TRUE(modeler.undo());  // both at once
  info = ok("plumbing_info");
  EXPECT_EQ(fixtureOf(info, toilet)["drain_to"], "basin:1");
  EXPECT_FALSE(fixtureOf(info, toilet)["hot"].get<bool>());
  EXPECT_NE(refused("set_fixture_plumbing", {{"id", toilet}, {"drain_to", "basin:2"}}).find("雨水ます"), std::string::npos);
  refused("set_fixture_plumbing", {{"id", toilet}, {"drain_to", "basin:9"}});
  refused("set_fixture_plumbing", {{"id", stack}, {"drain_to", "auto"}});  // not a fixture
  // Chosen, then the basin is gone: missing (nothing guessed in its place).
  ok("set_fixture_plumbing", {{"id", toilet}, {"drain_to", "basin:3"}});
  ok("set_site_drainage", {{"points", {{{"kind", "sewage_basin"}, {"at", {-600, 300}}}}}, {"source", "架空（例題）"}});
  info = ok("plumbing_info");
  EXPECT_TRUE(fixtureOf(info, toilet)["drain_missing"].get<bool>());
  EXPECT_TRUE(fixtureOf(info, toilet)["drain_to"].is_null());
}

// The tables as given: checked, one undo step, kept in the file; nothing filled in by guess.
TEST_F(Mep, TheTablesAreAsGivenAndKept) {
  EXPECT_EQ(doc::pipeMaterialTable(modeler.document()).rows.front()[2], "未入力");
  ok("set_pipe_materials", {{"rows", {{{"system", "water"}, {"material", "水道用硬質ポリ塩化ビニル管"}, {"diameter", "20φ"},
                                       {"measure", "防露 GW 厚 20"}, {"source", "架空（例題）"}},
                                      {{"system", "drain"}, {"material", "硬質ポリ塩化ビニル管"}, {"place", "屋外埋設"}}}}});
  EXPECT_NE(refused("set_pipe_materials", {{"rows", {{{"system", "steam"}, {"material", "x"}}}}}).find("系統"), std::string::npos);
  EXPECT_NE(refused("set_pipe_materials", {{"rows", {{{"system", "water"}, {"material", ""}}}}}).find("材料"), std::string::npos);
  refused("set_pipe_materials", {{"rows", {{{"system", "water"}, {"material", "a\nb"}}}}});
  ok("set_plumbing_spec", {{"items", {{"backflow", "有効な吐水口空間を確保する"}, {"water_hammer", "水撃防止器を設ける"}}}});
  ok("set_plumbing_spec", {{"items", {{"water_hammer", ""}, {"trap", "封水深 50〜100mm（架空：例題）"}}}});
  EXPECT_NE(refused("set_plumbing_spec", {{"items", {{"colour", "x"}}}}).find("ありません"), std::string::npos);
  ok("set_electrical_service", {{"supply", "単相3線式 100V/200V"}, {"service", "架空引込み"}, {"source", "架空（例題）"}});
  const json info = ok("plumbing_info");
  ASSERT_EQ(info["materials"].size(), 2u);
  EXPECT_EQ(info["materials"][0]["diameter"], "20φ");
  EXPECT_EQ(info["spec"].size(), 2u);
  EXPECT_FALSE(info["spec"].contains("water_hammer"));
  EXPECT_EQ(info["electrical"]["supply"], "単相3線式 100V/200V");
  ASSERT_EQ(info["spec_items"].size(), 9u);
  EXPECT_TRUE(info["spec_items"][0]["value"].is_null());  // corrosion: not given, no default
  const auto table = doc::pipeMaterialTable(modeler.document());
  ASSERT_EQ(table.rows.size(), 2u);
  EXPECT_EQ(table.rows[0][0], "給水管");
  EXPECT_EQ(table.rows[1][0], "排水管");
  const auto spec = doc::plumbingSpecTable(modeler.document());
  ASSERT_EQ(spec.rows.size(), 9u);
  EXPECT_EQ(spec.rows[0][2], "未入力");
  EXPECT_EQ(spec.rows[2][1], "有効な吐水口空間を確保する");
  // Kept in the file and read again; one undo step takes the supply back.
  const std::string path = ::testing::TempDir() + "mep.sbr";
  ASSERT_TRUE(modeler.save(path));
  doc::Modeler again;
  ASSERT_TRUE(again.load(path));
  EXPECT_EQ(again.document().settings().plumbing, modeler.document().settings().plumbing);
  ASSERT_TRUE(modeler.undo());
  EXPECT_TRUE(doc::plumbingOf(modeler.document()).electrical.empty());
}

// The system from the connections: 水道 → メーター → 止水弁 → 給湯器 → 器具, 器具 → ます → 公共ます → 公共下水道, and the
// review says what is given (never a pass).
TEST_F(Mep, TheSystemAndTheReviewFollowTheConnections) {
  EXPECT_EQ(review("配管設備の末端の連結先").state, "入力不足");
  EXPECT_EQ(review("給水管の止水弁の位置").state, "未入力");
  EXPECT_EQ(review("常用の電源の種類及び位置").state, "未入力");
  drainage();
  ok("set_site_drainage", json::parse(R"({"points": [{"kind": "sewage_basin", "at": [-600, 300], "name": "No.1"},
                                                      {"kind": "public_basin", "at": [7800, -1500]}],
                                           "sewers": [{"points": [[-3000, -3000], [12000, -3000]], "label": "公共下水道（分流式・汚水）φ200"}],
                                           "source": "架空（例題）"})"));
  const std::string meter = ok("place_device", {{"kind", "water_meter"}, {"position", {7600, -800, 0}}})["id"];
  const std::string valve = ok("place_device", {{"kind", "stop_valve"}, {"position", {7400, -600, 0}}})["id"];
  const std::string heater = ok("place_device", {{"kind", "water_heater"}, {"position", {7400, 3000, 0}}})["id"];
  ok("place_device", {{"kind", "vent_pipe"}, {"position", {700, 300, 0}}});
  ok("place_device", {{"kind", "service_point"}, {"position", {0, 2000, 5000}}});
  ok("place_device", {{"kind", "distribution_board"}, {"position", {200, 2000, 1800}}});
  ok("set_electrical_service", {{"supply", "単相3線式 100V/200V"}});
  const doc::PlumbingSystem s = doc::plumbingSystem(modeler.document());
  const auto node = [](const std::vector<doc::SystemNode>& list, const std::string& id) {
    for (const auto& n : list)
      if (n.id == id) return n;
    return doc::SystemNode{};
  };
  EXPECT_EQ(node(s.supply, meter).parent, "main");
  EXPECT_EQ(node(s.supply, valve).parent, meter);
  EXPECT_EQ(node(s.supply, heater).parent, valve);
  EXPECT_EQ(node(s.supply, kitchen + "#cold").parent, valve);
  EXPECT_EQ(node(s.supply, kitchen + "#hot").parent, heater);
  EXPECT_TRUE(node(s.supply, kitchen + "#hot").hot);
  EXPECT_EQ(node(s.supply, toilet + "#hot").id, "");  // a toilet: cold only
  EXPECT_NE(node(s.supply, bath + "#hot").label.find("追焚き"), std::string::npos);
  EXPECT_EQ(node(s.drain, toilet + "#drain").parent, "basin:1");
  EXPECT_EQ(node(s.drain, "basin:1").parent, "basin:2");  // the 汚水ます into the 公共ます
  EXPECT_EQ(node(s.drain, "basin:2").parent, "end");
  EXPECT_EQ(s.end, "公共下水道（分流式・汚水）φ200");
  EXPECT_EQ(s.electrical.size(), 3u);
  EXPECT_EQ(review("排水ます及び公共下水道の位置").state, "入力済み");
  EXPECT_EQ(review("配管設備の末端の連結先").state, "入力済み");
  EXPECT_EQ(review("給水管の止水弁の位置").state, "入力済み");
  EXPECT_EQ(review("常用の電源の種類及び位置").state, "入力済み");
  EXPECT_EQ(review("排水トラップ、阻集器及び通気管の位置").state, "入力済み");
  // Without the routes, the pipes' 配置 is for the person to confirm, never 入力済み; the calculation is not made.
  EXPECT_EQ(review("配管設備の種類、配置及び構造").state, "要確認");
  EXPECT_EQ(review("排水のための配管設備の容量及び傾斜並びにそれらの算出方法").state, "未入力");  // no drain run yet
  for (const auto& r : doc::mepReview(modeler.document())) EXPECT_EQ(r.state.find("合格"), std::string::npos);
  const json back = ok("mep_review");
  EXPECT_GE(back["rows"].size(), 10u);
}

// base504: a 給湯器 that burns gas, by the words given for the hot water: the gas goes to it, on the routes and on the system's sheet;
// with no meter, or with gas pipes that leave it out, it is told. An エコキュート beside a gas cooker takes none.
TEST_F(Mep, TheGasGoesToAGasWaterHeater) {
  const std::string heater = ok("place_device", {{"kind", "water_heater"}, {"position", {7400, 3000, 0}}})["id"];
  const auto notes = [&] {
    std::string all;
    for (const auto& n : doc::plumbingSystem(modeler.document()).notes) all += n + "\n";
    return all;
  };
  const auto runs = [&] {
    int n = 0;
    for (const auto& r : doc::proposePipeRoutes(modeler.document(), {"gas"}).runs) n += r.to == heater;
    return n;
  };
  EXPECT_TRUE(doc::gasHeaters(modeler.document()).empty());  // nothing said: not guessed
  ok("set_project_outline", {{"items", {{"supply_hot_water", "潜熱回収型給湯器（ガス）"}}}});
  EXPECT_NE(notes().find("ガスメーターの位置が未入力"), std::string::npos);
  EXPECT_EQ(runs(), 0);
  const std::string meter = ok("place_device", {{"kind", "gas_meter"}, {"position", {7600, 4000, 0}}})["id"];
  const std::string cock = ok("place_device", {{"kind", "gas_cock"}, {"position", {5000, 5300, 600}}})["id"];
  EXPECT_EQ(notes().find("給湯器はガス"), std::string::npos) << notes();  // no gas pipe is drawn yet
  ok("set_pipe_run", {{"system", "gas"}, {"points", {{7600, 4000, 0}, {5000, 5300, 0}}}, {"from", meter}, {"to", cock}});
  EXPECT_NE(notes().find("給湯器へのガス管"), std::string::npos) << notes();
  EXPECT_EQ(runs(), 1);
  ok("apply_pipe_routes", {{"systems", {"gas"}}});
  EXPECT_EQ(notes().find("給湯器はガス"), std::string::npos) << notes();
  std::string sheet;
  for (const auto& i : doc::plumbingSystemView(modeler.document(), 1).items) sheet += i.text + "\n";
  EXPECT_NE(sheet.find("ガス栓・給湯器"), std::string::npos);
  EXPECT_NE(sheet.find("給湯器（ガス）"), std::string::npos);
  ok("set_project_outline", {{"items", {{"supply_hot_water", "電気ヒートポンプ給湯機（エコキュート）"}, {"supply_gas", "都市ガス"}}}});
  EXPECT_TRUE(doc::gasHeaters(modeler.document()).empty());
  EXPECT_EQ(runs(), 0);
}

// The drawing set has the services sheets when the model has any services (a plan per storey, the system, the
// electricity's detail, the two tables), each marked as of the submission set; a model with none has none.
TEST_F(Mep, TheDrawingSetHasTheServicesSheets) {
  drainage();
  ok("place_device", {{"kind", "distribution_board"}, {"position", {200, 2000, 1800}}});
  const auto set = doc::drawingSet(modeler.document(), doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  std::vector<std::string> services;
  for (const std::string& name : set->names)
    if (doc::isMepSheet(name)) services.push_back(name);
  const auto has = [&](const std::string& n) { return std::find(services.begin(), services.end(), n) != services.end(); };
  EXPECT_TRUE(has("1FL 給排水衛生・電気設備図"));
  EXPECT_TRUE(has("2FL 給排水衛生・電気設備図"));
  EXPECT_TRUE(has("配管設備の系統図"));
  EXPECT_TRUE(has("電気設備の構造詳細図（受電設備の配線）"));
  EXPECT_TRUE(has("配管設備の使用材料表"));
  EXPECT_TRUE(has("配管設備の仕様書"));
  EXPECT_EQ(doc::mepSheetPurpose("配管設備の系統図"), "submission");
  EXPECT_EQ(doc::mepSheetPurpose("1FL 平面図"), "");
  EXPECT_FALSE(doc::isMepSheet("1FL 平面図"));
  // The diagram names the connections it draws.
  const draw::View system = doc::plumbingSystemView(modeler.document(), 100);
  const auto says = [&](const std::string& words) {
    return std::any_of(system.items.begin(), system.items.end(),
                       [&](const draw::Item& i) { return i.kind == draw::Item::Kind::Text && i.text.find(words) != std::string::npos; });
  };
  EXPECT_TRUE(says("汚水ます No.1"));
  EXPECT_TRUE(says("水道本管"));
  EXPECT_GT(system.maxU, system.minU);
}

// Lane drawreview7 (例題E・F・N 電気設備の構造詳細図): with the 引込み given and nothing placed, the sheet drew 「配電線」 alone and no
// longer said that the 受電点, the 電力量計 and the 分電盤 are missing.
TEST_F(Mep, TheWiringSaysWhatIsNotPlaced) {
  ok("set_electrical_service", {{"supply", "単相3線式 100V/200V"}, {"service", "架空引込み"}, {"source", "架空"}});
  const auto said = [&] {
    std::string all;
    for (const draw::Item& i : doc::electricalDetailView(modeler.document(), 100).items)
      if (i.kind == draw::Item::Kind::Text) all += i.text + "|";
    return all;
  };
  EXPECT_NE(said().find("受電点・電力量計・分電盤 未入力"), std::string::npos) << said();
  ok("place_device", {{"kind", "distribution_board"}, {"position", {200, 2000, 1800}}});
  EXPECT_NE(said().find("受電点・電力量計 未入力"), std::string::npos) << said();
  ok("place_device", {{"kind", "power_meter"}, {"position", {-100, 2000, 1800}}});
  ok("place_device", {{"kind", "service_point"}, {"position", {-100, 2000, 3000}}});
  EXPECT_EQ(said().find("未入力"), std::string::npos) << said();
}

// Lane drawreview7 (例題E・F・G・K・N 配管設備の使用材料表): a 排水管 row given took the 配置図's 雨水管 off the table with the 汚水管.
TEST_F(Mep, TheRainPipeStaysBesideTheDrains) {
  ok("set_site_drainage", {{"points", {{{"kind", "downspout"}, {"at", {-300, -300}}, {"name", "1"}}, {{"kind", "rain_basin"}, {"at", {-2500, 1000}}, {"name", "雨水1"}}}},
                           {"routes", {{{"kind", "rain"}, {"points", {{-300, -300}, {-2500, 1000}}}, {"pipe", "VUφ100"}}}},
                           {"rain_outlet", "敷地内浸透"}, {"source", "架空の台帳"}});
  const auto rain = [&] {
    int n = 0;
    for (const auto& r : doc::pipeMaterialTable(modeler.document()).rows) n += r[0] == "雨水管";
    return n;
  };
  EXPECT_EQ(rain(), 1);
  ok("set_pipe_materials", {{"rows", {{{"system", "drain"}, {"material", "硬質ポリ塩化ビニル管"}, {"place", "屋外埋設"}}}}});
  EXPECT_EQ(rain(), 1);
  ok("set_pipe_materials", {{"rows", {{{"system", "drain"}, {"material", "硬質ポリ塩化ビニル管"}, {"place", "屋外の雨水"}}}}});
  EXPECT_EQ(rain(), 0);
}

TEST(MepEmpty, AModelWithoutServicesHasNoServicesSheets) {
  doc::Modeler modeler;
  ASSERT_TRUE(modeler.setLevels({{"", "1FL", 0}}));
  CommandApi api{modeler};
  api.execute(R"({"command": "create_wall", "args": {"points": [[0, 0], [3640, 0], [3640, 3640], [0, 3640], [0, 0]], "thickness": 120, "height": 2800}})");
  EXPECT_FALSE(doc::hasMepInput(modeler.document()));
  const auto set = doc::drawingSet(modeler.document(), doc::DrawingSetSpec{});
  ASSERT_TRUE(set) << set.error();
  EXPECT_TRUE(std::none_of(set->names.begin(), set->names.end(), [](const std::string& n) { return doc::isMepSheet(n); }));
}

// Lane mep1 段 2: the runs. Proposed from the connections (square, under the floor, from / to joined), written as one
// undo step and replaced when proposed again (the person's stay); drawn by hand with their ends joined; changed (no
// longer a proposal); drawn on the services plans only, with the legend's words from the 使用材料表; the drain's
// calculation against the basis the person gives (none: 未評価; the law gives no figure).
TEST_F(Mep, RunsAreProposedDrawnAndCalculated) {
  drainage();
  ok("place_device", {{"kind", "water_meter"}, {"position", {7600, -800, 0}}});
  ok("place_device", {{"kind", "stop_valve"}, {"position", {7400, -600, 0}}});
  const std::string stack = ok("place_device", {{"kind", "drain_stack"}, {"position", {2000, 300, 0}}})["id"];
  ok("set_pipe_materials", {{"rows", {{{"system", "drain"}, {"material", "硬質ポリ塩化ビニル管（VP）"}, {"diameter", "75φ"}}}}});
  const json proposal = ok("propose_pipe_routes", {{"systems", {"drain"}}});
  // 4 fixtures (2FL's down the stack) and the stack itself.
  ASSERT_EQ(proposal["runs"].size(), 5u) << proposal.dump();
  for (const json& r : proposal["runs"]) {
    EXPECT_EQ(r["system"], "drain");
    EXPECT_EQ(r["size"], "75φ");  // the 使用材料表's
    const json& pts = r["points"];
    for (std::size_t i = 1; i < pts.size(); ++i) {  // square to the axes
      const int moved = (std::abs(pts[i][0].get<double>() - pts[i - 1][0].get<double>()) > 1) +
                        (std::abs(pts[i][1].get<double>() - pts[i - 1][1].get<double>()) > 1) +
                        (std::abs(pts[i][2].get<double>() - pts[i - 1][2].get<double>()) > 1);
      EXPECT_EQ(moved, 1) << r.dump();
    }
  }
  EXPECT_TRUE(ok("list_pipe_runs")["runs"].empty());  // proposing writes nothing
  const int before = modeler.history().undoCount();
  ok("apply_pipe_routes", {{"systems", {"drain", "water"}}});
  EXPECT_EQ(modeler.history().undoCount(), before + 1);
  json runs = ok("list_pipe_runs")["runs"];
  ASSERT_EQ(runs.size(), 5u + 1u + 4u) << runs.dump();  // drain 5, the meter to the valve, the valve to 4 fixtures
  int toStack = 0;
  for (const json& r : runs)
    if (r["system"] == "drain" && r["to"] == stack) ++toStack;
  EXPECT_EQ(toStack, 1);  // 2FL's toilet
  // Proposed again: the old proposal goes, nothing doubles.
  ok("apply_pipe_routes", {{"systems", {"drain", "water"}}});
  EXPECT_EQ(ok("list_pipe_runs")["runs"].size(), 10u);
  // Only the drain proposed again: the water's runs stay (base492: they went, and nobody was told).
  ok("apply_pipe_routes", {{"systems", {"drain"}}});
  EXPECT_EQ(ok("list_pipe_runs")["runs"].size(), 10u);
  // A run drawn by hand from the kitchen to the No.2 basin, its ends joined; then changed: the person's from then on.
  const std::string mine = ok("set_pipe_run", {{"system", "drain"}, {"points", {{5000, 5000, -300}, {7800, 5000, -300}, {7800, 5200, -300}}},
                                               {"size", "75φ"}})["id"];
  runs = ok("list_pipe_runs")["runs"];
  json drawn;
  for (const json& r : runs)
    if (r["id"] == mine) drawn = r;
  EXPECT_EQ(drawn["from"], kitchen);
  EXPECT_EQ(drawn["to"], "basin:3");
  EXPECT_FALSE(drawn["proposed"].get<bool>());
  EXPECT_NE(refused("set_pipe_run", {{"system", "steam"}, {"points", {{0, 0, 0}, {1000, 0, 0}}}}).find("系統"), std::string::npos);
  refused("set_pipe_run", {{"system", "drain"}, {"points", {{0, 0, 0}}}});
  refused("set_pipe_run", {{"id", mine}, {"slope", "急"}});
  // The calculation: no basis -> 未評価; with the basis, the slope compared (75φ needs 1/50 here, a made-up basis).
  for (const auto& c : doc::drainCalculation(modeler.document())) EXPECT_EQ(c.state, "未評価");
  ok("set_drain_basis", {{"name", "例題の基準（架空）"}, {"source", "架空（例題）"},
                         {"slopes", {{{"max_diameter", 75}, {"min_slope", "1/50"}}, {{"max_diameter", 150}, {"min_slope", "1/100"}}}}});
  refused("set_drain_basis", {{"slopes", {{{"max_diameter", 75}, {"min_slope", "1/50"}}}}});  // no name, no source
  ok("set_pipe_run", {{"id", mine}, {"slope", "1/100"}});
  ok("set_pipe_run", {{"id", mine}, {"points", {{5000, 5000, -300}, {7800, 5000, -340}, {7800, 5200, -344}}}});
  const json calc = ok("list_pipe_runs")["drain_calculation"];
  json row;
  for (const json& c : calc)
    if (c["run"] == mine) row = c;
  EXPECT_EQ(row["state"], "入力した基準より緩い") << row.dump();  // 1/100 given, 1/50 needed for 75φ
  EXPECT_EQ(row["required"], "1/50");
  EXPECT_EQ(row["slope_drawn"], "1/68");  // 44 mm over 3,000 mm drawn
  EXPECT_EQ(row["fixtures"], 1);
  ok("set_pipe_run", {{"id", mine}, {"slope", "1/50"}});
  for (const json& c : json(ok("list_pipe_runs")["drain_calculation"]))
    if (c["run"] == mine) EXPECT_EQ(c["state"], "入力した基準の値内");
  EXPECT_EQ(review("配管設備の種類、配置及び構造").state, "入力済み");
  // On the services plan only: the drain's lines with the legend's words; the ordinary plan has none.
  draw::ViewSpec plan = draw::planView(1100);
  plan.depth = 1500;
  const auto ordinary = draw::makeView(modeler.document(), plan);
  ASSERT_TRUE(ordinary);
  const auto legend = [](const draw::View& v, const std::string& words) {
    return std::any_of(v.items.begin(), v.items.end(), [&](const draw::Item& i) { return i.legend.rfind(words, 0) == 0; });
  };
  EXPECT_FALSE(legend(*ordinary, "排水管"));
  plan.mep = true;
  const auto services = draw::makeView(modeler.document(), plan);
  ASSERT_TRUE(services);
  EXPECT_TRUE(legend(*services, "排水管　硬質ポリ塩化ビニル管（VP） 75φ"));
  EXPECT_TRUE(legend(*services, "給水管"));
  EXPECT_TRUE(std::any_of(services->bracingMarks.begin(), services->bracingMarks.end(),
                          [](const auto& m) { return m.text == "75φ i=1/50"; }));
  // The drawing set has the calculation sheet.
  const auto table = doc::drainCalculationTable(modeler.document());
  EXPECT_EQ(table.title, std::string(doc::kDrainCalcTitle));
  EXPECT_TRUE(doc::isMepSheet(doc::kDrainCalcTitle));
}

// The examples G and H (tools/examples/example_*_calls.json) replayed in the process (no app), with the services added
// by lane mep1: the review rows, the services' sheets and what the sheet check finds on them. Slow (the whole example
// and its drawing set): only with SBR_MEP_EXAMPLES=1 (docs/lanes/mep1.md §9).
TEST(MepExamples, ExamplesGAndHHaveTheServicesSheets) {
  if (std::getenv("SBR_MEP_EXAMPLES") == nullptr) GTEST_SKIP() << "SBR_MEP_EXAMPLES=1 to replay the examples";
  for (const char* name : {"example_g", "example_h"}) {
    std::ifstream in(std::string(SBR_SOURCE_DIR "/tools/examples/") + name + "_calls.json");
    ASSERT_TRUE(in) << name;
    const json calls = json::parse(in);
    doc::Modeler modeler;
    CommandApi api{modeler};
    std::map<std::string, json> saved;
    const std::function<json(const json&)> resolve = [&](const json& v) -> json {
      if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') {
        std::stringstream path(v.get<std::string>().substr(1));
        std::string part;
        std::getline(path, part, '.');
        if (!saved.count(part)) return v;
        json at = saved.at(part);
        while (std::getline(path, part, '.')) at = at.is_array() ? at.at(std::stoul(part)) : at.at(part);
        return at;
      }
      if (v.is_array() || v.is_object()) {
        json out = v;
        for (auto& [k, item] : out.items()) item = resolve(item);
        return out;
      }
      return v;
    };
    int failed = 0;
    for (const auto& c : calls) {
      const std::string tool = c.at("tool");
      if (tool == "save" || tool.rfind("ui_", 0) == 0 || tool == "render_drawing_set" || tool == "check_drawing_set" ||
          tool.rfind("export_", 0) == 0 || tool.rfind("capture", 0) == 0 || tool == "permit_checks")
        continue;
      const json r = json::parse(api.execute(json{{"command", tool}, {"args", resolve(c.value("args", json::object()))}}.dump()));
      if (!r.value("ok", false)) {
        if (c.value("stop_on_error", true) && (tool.find("mep") != std::string::npos || tool.find("plumb") != std::string::npos ||
                                               tool == "place_device" || tool.find("pipe") != std::string::npos ||
                                               tool.find("electrical") != std::string::npos))
          ADD_FAILURE() << name << " " << tool << ": " << r.dump().substr(0, 400);
        ++failed;
        continue;
      }
      if (c.contains("save")) saved[c.at("save").get<std::string>()] = r.at("result");
    }
    std::cout << name << ": " << failed << " calls not ok (app-only or as before)\n";
    for (const auto& r : doc::mepReview(modeler.document()))
      std::cout << "  " << r.number << " " << r.item << "：" << r.state << "（" << r.details << "）\n";
    const doc::PlumbingSystem s = doc::plumbingSystem(modeler.document());
    for (const auto& n : s.drain) std::cout << "  drain " << n.id.substr(0, 8) << " <- " << n.label << " -> " << n.parent.substr(0, 12) << "\n";
    for (const auto& n : s.notes) std::cout << "  note " << n << "\n";
    const auto set = doc::drawingSet(modeler.document(), doc::DrawingSetSpec{});
    ASSERT_TRUE(set) << set.error();
    int sheets = 0;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      if (!doc::isMepSheet(set->names[i])) continue;
      ++sheets;
      std::map<std::string, int> counts;
      std::string first;
      for (const draw::SheetFinding& f : draw::checkSheet(set->sheets[i], 50)) {
        ++counts[f.kind];
        if (first.size() < 600) first += f.kind + "「" + f.text + "」(" + f.other + ") ";
        if (f.kind == "line_through_text")  // which lines (pen, dash, colour, legend, ends) are near the words
          for (const draw::Item& it : set->sheets[i].items)
            if (it.kind == draw::Item::Kind::Line && it.points.size() == 2) {
              const gp_Pnt2d& a = it.points[0];
              const gp_Pnt2d& b = it.points[1];
              const double dx = b.X() - a.X(), dy = b.Y() - a.Y(), len2 = dx * dx + dy * dy;
              const double t = len2 > 0 ? std::clamp(((f.at.X() - a.X()) * dx + (f.at.Y() - a.Y()) * dy) / len2, 0.0, 1.0) : 0.0;
              const double d = std::hypot(a.X() + dx * t - f.at.X(), a.Y() + dy * t - f.at.Y());
              if (d < 2.5)
                std::cout << "    near「" << f.text << "」 at " << f.at.X() << "," << f.at.Y() << ": pen " << static_cast<int>(it.pen)
                          << " dash " << it.dash << " rgb " << it.rgb << " legend 「" << it.legend << "」 " << a.X() << ","
                          << a.Y() << " -> " << b.X() << "," << b.Y() << "\n";
            }
      }
      std::cout << "  " << set->numbers[i] << " " << set->names[i] << ":";
      for (const auto& [k, n] : counts) std::cout << " " << k << "=" << n;
      std::cout << "\n    " << first << "\n";
    }
    EXPECT_GE(sheets, 6) << name;
  }
}

// The coordinator's check (2026-12-18): every sheet of the examples' drawing sets looked over (check_drawing_set's
// findings), E loaded from its file (SBR_EXAMPLE_E), F・G・H・I・N replayed. Only with SBR_MEP_ALL=1 (slow).
namespace {
json replayCalls(doc::Modeler& modeler, const std::string& file) {
  std::ifstream in(file);
  if (!in) return json();
  const json calls = json::parse(in);
  CommandApi api{modeler};
  std::map<std::string, json> saved;
  const std::function<json(const json&)> resolve = [&](const json& v) -> json {
    if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') {
      std::stringstream path(v.get<std::string>().substr(1));
      std::string part;
      std::getline(path, part, '.');
      if (!saved.count(part)) return v;
      json at = saved.at(part);
      while (std::getline(path, part, '.')) at = at.is_array() ? at.at(std::stoul(part)) : at.at(part);
      return at;
    }
    if (v.is_array() || v.is_object()) {
      json out = v;
      for (auto& [k, item] : out.items()) item = resolve(item);
      return out;
    }
    return v;
  };
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    if (tool == "save" || tool == "open" || tool.rfind("ui_", 0) == 0 || tool == "render_drawing_set" || tool == "check_drawing_set" ||
        tool.rfind("export_", 0) == 0 || tool.rfind("capture", 0) == 0 || tool == "permit_checks")
      continue;
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", resolve(c.value("args", json::object()))}}.dump()));
    if (r.value("ok", false) && c.contains("save")) saved[c.at("save").get<std::string>()] = r.at("result");
  }
  return calls;
}
}  // namespace

TEST(MepExamples, AllExamplesSheetCheck) {
  if (std::getenv("SBR_MEP_ALL") == nullptr) GTEST_SKIP() << "SBR_MEP_ALL=1 to check the examples' drawing sets";
  std::vector<std::string> names = {"E", "F", "G", "H", "I", "N"};
  if (const std::string only = std::getenv("SBR_MEP_ALL"); only != "1") {  // e.g. SBR_MEP_ALL=GI: those only
    names.clear();
    for (char c : only) names.push_back(std::string(1, c));
  }
  for (const std::string& name : names) {
    doc::Modeler modeler;
    if (name == "E") {
      const char* path = std::getenv("SBR_EXAMPLE_E");
      if (!path || !modeler.load(path)) {
        std::cout << "E: not loaded\n";
        continue;
      }
    } else {
      std::string lower = name;
      lower[0] = static_cast<char>(std::tolower(lower[0]));
      replayCalls(modeler, std::string(SBR_SOURCE_DIR "/tools/examples/example_") + lower + "_calls.json");
    }
    const auto set = doc::drawingSet(modeler.document(), doc::DrawingSetSpec{});
    ASSERT_TRUE(set) << name << set.error();
    int total = 0;
    for (std::size_t i = 0; i < set->sheets.size(); ++i) {
      const auto findings = draw::checkSheet(set->sheets[i], 50);
      total += static_cast<int>(findings.size());
      if (findings.empty()) continue;
      std::cout << "  " << name << " " << set->numbers[i] << " " << set->names[i] << ":";
      for (const auto& f : findings) std::cout << " " << f.kind << "「" << f.text.substr(0, 40) << "」(" << f.other << ")";
      std::cout << "\n";
    }
    std::cout << name << ": " << set->sheets.size() << " sheets, " << total << " findings\n";
  }
}
