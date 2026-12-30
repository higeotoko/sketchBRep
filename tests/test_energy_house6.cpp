// docs/lanes/energy6.md (lane energy6): the 一次エネ's candidates from the equipment list and the devices placed, the
// equipment added (温水暖房・セントラル・太陽熱・コージェネ・空気集熱 …) as the XML specification has it, and the results kept with
// their differences. The network is never used: the answers are made up in the shape of the API specification.
#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnergyHouse.h"
#include "sbr/doc/EnergyHouseCandidates.h"
#include "sbr/doc/EnergyWeb.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using namespace sbr::doc;

namespace {

bool has(const std::string& s, const std::string& w) { return s.find(w) != std::string::npos; }

struct EnergyHouse6 : testing::Test {
  Modeler modeler;
  CommandApi api{modeler};
  std::string bed, ldk, toilet;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // A box 8 × 6 m on the performance route, 6 地域: 寝室 12 m², LDK 24 m², トイレ 12 m².
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}});
    ok("create_wall", {{"points", {{2000, 0}, {2000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    ok("create_wall", {{"points", {{6000, 0}, {6000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    bed = ok("create_room", {{"at", {1000, 3000}}, {"name", "寝室"}})["id"];
    ldk = ok("create_room", {{"at", {4000, 3000}}, {"name", "LDK"}})["id"];
    toilet = ok("create_room", {{"at", {7000, 3000}}, {"name", "トイレ"}})["id"];
    ok("set_room_finish", {{"id", bed}, {"kind", "bedroom"}});
    ok("set_room_finish", {{"id", ldk}, {"kind", "living"}});
    ok("set_room_finish", {{"id", toilet}, {"kind", "toilet"}});
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
  }
  // `items`: the rows, or one row alone ({item} of one is that item for some compilers)
  void equipment(const json& items) { ok("set_equipment", {{"items", items.is_object() ? json::array({items}) : items}}); }
  std::map<std::string, json> byField(const json& all, const char* list) {
    std::map<std::string, json> out;
    for (const json& c : all[list]) out[c["field"]] = c;
    return out;
  }
  void spec(const json& items) { ok("set_energy_house", {{"items", items}}); }
  std::string house() { return energyHouseXml(modeler.document()).house; }
  std::set<std::string> missing() {
    std::set<std::string> out;
    for (const HouseMissing& m : energyHouseXml(modeler.document()).missing) out.insert(m.field.empty() ? m.words : m.field);
    return out;
  }
  bool noted(const std::string& w) {
    for (const std::string& n : energyHouseXml(modeler.document()).notes)
      if (has(n, w)) return true;
    return false;
  }
  std::map<std::string, json> stage9() {
    std::map<std::string, json> out;
    for (const json& r : ok("permit_checks", {{"stage", 9}}).value("rows", json::array())) out[r["item"]] = r;
    return out;
  }
};

}  // namespace

// What the list's words settle comes as a candidate with its row; nothing goes in until it is taken, in one undo step.
TEST_F(EnergyHouse6, CandidatesFromTheEquipmentList) {
  equipment({{{"kind", "heating_cooling"}, {"name", "ルームエアコン"}, {"value", "エネルギー消費効率の区分（い）"}, {"location", "LDK 壁付け"}},
             {{"kind", "heating_cooling"}, {"name", "ルームエアコン"}, {"value", "区分（ろ）・小能力時高効率型コンプレッサー搭載"}, {"location", "寝室"}},
             {{"kind", "ventilation"}, {"name", "壁付け第3種換気"}, {"value", "比消費電力 0.3 W/(m3/h)・0.5 回/h"}, {"control", "24時間連続運転"}},
             {{"kind", "ventilation"}, {"name", "浴室換気扇"}, {"control", "壁スイッチ"}},
             {{"kind", "hot_water"}, {"name", "ガス潜熱回収型給湯器（架空）"}, {"value", "モード熱効率 0.92・追い焚きあり"}},
             {{"kind", "water_saving"}, {"name", "台所水栓"}, {"value", "手元止水・水優先吐水"}},
             {{"kind", "water_saving"}, {"name", "洗面水栓"}, {"value", "節湯C1"}},
             {{"kind", "lighting"}, {"name", "LED 照明"}, {"value", "全室 ＬＥＤ"}, {"control", "トイレは人感センサー"}},
             {{"kind", "solar"}, {"name", "太陽光発電"}, {"value", "単結晶 4.5 kW・屋根置き"}}});
  ok("set_pipe_materials", {{"rows", {{{"system", "hot_water"}, {"place", "さや管ヘッダー"}, {"material", "架橋ポリエチレン管"}, {"diameter", "10A・13A"}}}}});
  const auto steps = modeler.history().undoCount();
  json all = ok("energy_house_candidates");
  auto c = byField(all, "candidates");
  const std::map<std::string, std::string> want = {
      {"heating.ldk.kind", "room_ac"}, {"heating.ldk.rac_efficiency", "I"}, {"cooling.ldk.kind", "room_ac"},
      {"heating.other.kind", "room_ac"}, {"heating.other.rac_efficiency", "RO"}, {"heating.other.compressor", "Variable"},
      {"vent.type", "WallMount2or3"}, {"vent.sfp", "0.3"}, {"vent.frequency", "HalfPerHour"}, {"vent.heat_exchanger", "None"},
      {"hw.type", "GasLatentHeatRecovery"}, {"hw.efficiency_type", "Mode"}, {"hw.jis_efficiency", "92"}, {"hw.bath_function", "BathReheating"},
      {"hw.pipe", "Header"}, {"hw.pipe_saving", "Saving"}, {"hw.tap.kitchen", "SavingA,SavingC"}, {"hw.tap.wash_bowl", "SavingC"},
      {"light.main.kind", "LED"}, {"light.other.kind", "LED"}, {"light.non.kind", "LED"}, {"light.non.sensor", "Sensor"},
      {"pv.use", "yes"}, {"pv.1.capacity", "4.5"}, {"pv.1.cell", "Silicon"}, {"pv.1.setup", "RoofMount"}};
  for (const auto& [field, value] : want) {
    ASSERT_TRUE(c.count(field)) << field << "\n" << all.dump(1);
    EXPECT_EQ(c[field]["value"], value) << field;
    EXPECT_EQ(c[field]["state"], "new") << field;
    EXPECT_FALSE(c[field]["source"].get<std::string>().empty()) << field;
  }
  EXPECT_TRUE(has(c["heating.ldk.rac_efficiency"]["source"].get<std::string>(), "機器表 1 行目"));
  EXPECT_TRUE(has(c["hw.pipe"]["source"].get<std::string>(), "使用材料表"));
  // not settled by the words: no candidate, what would settle it
  auto open = byField(all, "undecided");
  for (const char* f : {"heating.ldk.compressor", "light.main.dimming", "light.main.multi", "pv.1.direction", "hw.tap.bath_shower"}) {
    EXPECT_FALSE(c.count(f)) << f;
    ASSERT_TRUE(open.count(f)) << f;
    EXPECT_FALSE(open[f]["needs"].get<std::string>().empty());
  }
  // nothing went in
  EXPECT_TRUE(energyHouseSpec(modeler.document()).empty());
  EXPECT_EQ(modeler.history().undoCount(), steps);
  // one field, then the rest of the empty ones: one step each
  ok("take_energy_house_candidates", {{"fields", {"vent.type"}}});
  EXPECT_EQ(energyHouseSpec(modeler.document()).size(), 1u);
  EXPECT_FALSE(call("take_energy_house_candidates", {{"fields", {"vent.type"}}}).value("ok", true));    // the same already
  EXPECT_FALSE(call("take_energy_house_candidates", {{"fields", {"pv.1.angle"}}}).value("ok", true));  // no candidate
  spec({{"light.main.kind", "HighEfficiency"}});
  ok("take_energy_house_candidates");
  EXPECT_EQ(modeler.history().undoCount(), steps + 3);
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("hw.type"), "GasLatentHeatRecovery");
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("light.main.kind"), "HighEfficiency");  // given by a person: stays
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(energyHouseSpec(modeler.document()).size(), 2u);
}

// The rules of the input guide, and what is left open rather than guessed.
TEST_F(EnergyHouse6, CandidatesByTheGuidesRules) {
  const auto field = [&](const json& items, const std::string& key) -> std::string {
    equipment(items);
    const HouseCandidates all = houseCandidates(modeler.document());
    if (const HouseCandidate* c = all.of(key)) return c->value;
    for (const HouseOpenPoint& o : all.open)
      if (o.field == key) return "?" + o.words;
    return "";
  };
  const auto item = [](const char* kind, const char* name, const char* value = "", const char* location = "", const char* control = "") {
    return json{{"kind", kind}, {"name", name}, {"value", value}, {"location", location}, {"control", control}};
  };
  // two air conditioners in one zone: the worse class; an FF heater goes before them for heating only
  const json two = {item("heating_cooling", "エアコン", "区分（い）", "LDK"), item("heating_cooling", "エアコン", "区分（は）", "LDK")};
  EXPECT_EQ(field(two, "cooling.ldk.rac_efficiency"), "HA");
  const json ff = {item("heating_cooling", "エアコン", "区分（い）", "LDK"), item("heating_cooling", "FF暖房機", "熱効率 86%", "LDK")};
  EXPECT_EQ(field(ff, "heating.ldk.kind"), "ff");
  EXPECT_EQ(field(ff, "heating.ldk.ff_efficiency"), "86");
  EXPECT_EQ(field(ff, "cooling.ldk.kind"), "room_ac");
  // no place: which rooms?
  EXPECT_TRUE(has(field({item("heating_cooling", "エアコン")}, "heating.ldk.kind"), "位置"));
  // a multi split is not the program's room air conditioner
  EXPECT_EQ(field({item("heating_cooling", "マルチエアコン", "", "LDK")}, "cooling.ldk.kind").rfind("?", 0), 0u);
  // latent, but which fuel?; gas, but which kind?
  EXPECT_TRUE(has(field({item("hot_water", "潜熱回収型給湯器", "モード熱効率 92%")}, "hw.type"), "燃料"));
  EXPECT_TRUE(has(field({item("hot_water", "ガス給湯器（LPG）")}, "hw.type"), "従来型"));
  // a heat pump: the plain JIS value, not the cold region's nor the one with ふろ熱回収
  const json eco = {item("hot_water", "エコキュート", "寒冷地年間給湯保温効率 2.9・年間給湯保温効率（JIS）風呂熱回収あり 4.2／風呂熱回収なし 4.0")};
  EXPECT_EQ(field(eco, "hw.type"), "ElectricHeatPump");
  EXPECT_EQ(field(eco, "hw.jis_efficiency"), "4");
  // ventilation: only the 24 hour one; first kind says whether it exchanges heat
  EXPECT_EQ(field({item("ventilation", "局所換気扇", "", "", "壁スイッチ")}, "vent.type").rfind("?", 0), 0u);
  EXPECT_EQ(field({item("ventilation", "非ダクト式第三種", "", "", "24時間")}, "vent.type"), "WallMount2or3");
  EXPECT_EQ(field({item("ventilation", "ダクト式第一種 熱交換型", "温度交換効率 85%", "", "24時間")}, "vent.hx_efficiency"), "85");
  EXPECT_EQ(field({item("ventilation", "第1種換気", "", "", "24時間")}, "vent.type").rfind("?", 0), 0u);
  // two kitchens' taps: only what both have; one two-valve tap decides
  EXPECT_EQ(field({item("water_saving", "台所水栓", "手元止水・水優先吐水"), item("water_saving", "台所水栓 2", "手元止水")}, "hw.tap.kitchen"), "SavingA");
  EXPECT_EQ(field({item("water_saving", "台所水栓", "手元止水"), item("water_saving", "台所水栓 2", "2バルブ")}, "hw.tap.kitchen"), "TwoValve");
  // LED lights, but all of them?
  EXPECT_EQ(field({item("lighting", "LED 照明")}, "light.main.kind").rfind("?", 0), 0u);
  EXPECT_EQ(field({item("lighting", "照明", "非居室すべて LED")}, "light.non.kind"), "LED");
  EXPECT_EQ(field({item("lighting", "照明", "非居室すべて LED")}, "light.main.kind").rfind("?", 0), 0u);
  // header pipes with one over 13A: the guide's 先分岐
  ok("set_pipe_materials", {{"rows", {{{"system", "hot_water"}, {"place", "ヘッダーまで"}, {"material", "樹脂管"}, {"diameter", "20A"}},
                                           {{"system", "hot_water"}, {"place", "ヘッダーから先"}, {"material", "樹脂管"}, {"diameter", "13A"}}}}});
  EXPECT_EQ(field(json::array(), "hw.pipe"), "Header");
  EXPECT_EQ(field(json::array(), "hw.pipe_saving"), "Saving");
  ok("set_pipe_materials", {{"rows", {{{"system", "hot_water"}, {"place", "ヘッダーから先"}, {"material", "樹脂管"}, {"diameter", "10A・16A"}}}}});
  EXPECT_EQ(field(json::array(), "hw.pipe"), "Branch");
}

// The list changed after the fields were taken: said on stage 9 with both values; the other way, what the list lacks.
TEST_F(EnergyHouse6, TheListAndTheFieldsDisagree) {
  equipment({{{"kind", "hot_water"}, {"name", "ガス潜熱回収型給湯器"}, {"value", "モード熱効率 92%"}}});
  ok("take_energy_house_candidates");
  EXPECT_FALSE(stage9().count("一次エネの設備と機器表"));
  equipment({{{"kind", "hot_water"}, {"name", "ガス潜熱回収型給湯器"}, {"value", "モード熱効率 87%"}}});
  json row = stage9()["一次エネの設備と機器表"];
  EXPECT_EQ(row["state"], "要確認");
  EXPECT_TRUE(has(row["details"].get<std::string>(), "「92」")) << row.dump();
  EXPECT_TRUE(has(row["details"].get<std::string>(), "「87」"));
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("hw.jis_efficiency"), "92");  // never by itself
  EXPECT_EQ(ok("energy_house_candidates")["differs"], 1);
  ok("take_energy_house_candidates", {{"fields", {"hw.jis_efficiency"}}});
  EXPECT_FALSE(stage9().count("一次エネの設備と機器表"));
  // the other way: said, not written
  spec({{"vent.type", "WallMount2or3"}, {"light.main.kind", "LED"}, {"pv.use", "yes"}, {"heating.ldk.kind", "room_ac"}});
  std::string lacks;
  const json now = ok("energy_house_candidates");
  for (const json& l : now["equipment_list_lacks"]) lacks += l["words"].get<std::string>() + "\n";
  for (const char* w : {"24 時間換気", "照明の行が無い", "太陽光発電の行が無い", "主たる居室の「ルームエアコンディショナー」の行が無い"}) EXPECT_TRUE(has(lacks, w)) << w << "\n" << lacks;
  EXPECT_EQ(Modeler::equipmentOf(modeler.document()).size(), 1u);
}
