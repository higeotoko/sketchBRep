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
#include "sbr/doc/EnergyHouseHistory.h"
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
  // (lane codereview16) two with values of their own: neither is the house's by itself (the first, the better one, was taken)
  const json both = {item("ventilation", "ダクト式第一種 熱交換型", "温度交換効率 90%・有効換気量率 0.95", "", "24時間"),
                     item("ventilation", "ダクト式第一種 熱交換型 2", "温度交換効率 65%・有効換気量率 0.90", "", "24時間")};
  EXPECT_EQ(field(both, "vent.hx_efficiency").rfind("?", 0), 0u);
  EXPECT_EQ(field(both, "vent.efficiency").rfind("?", 0), 0u);
  const json half = {item("ventilation", "ダクト式第一種 熱交換型", "温度交換効率 90%", "", "24時間"), item("ventilation", "ダクト式第一種 熱交換型 2", "", "", "24時間")};
  EXPECT_EQ(field(half, "vent.hx_efficiency").rfind("?", 0), 0u);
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

// ---- §2: the equipment added, each as the specification's own example or table has it

// Hot water heating: the radiators, the heat source, and only the fields what is chosen asks for.
TEST_F(EnergyHouse6, HotWaterHeating) {
  spec({{"heating.ldk.kind", "hotwater_floor"}, {"heating.other.kind", "none"}});
  EXPECT_TRUE(missing().count("heating.ldk.upward_rate"));
  EXPECT_TRUE(missing().count("heating.source.type"));
  spec({{"heating.ldk.area_rate", "60"}, {"heating.ldk.upward_rate", "70"}, {"heating.ldk.open_space", "Input"}, {"heating.ldk.area_rate_net", "75"},
        {"heating.source.type", "GasLatentHeatRecovery"}, {"heating.source.efficiency", "87"}, {"heating.source.pipe", "Insulated"},
        {"heating.source.pipe_space", "AllInsulatedCompartment"}, {"heating.source.low_power", "Evaluate"}});
  std::string x = house();
  EXPECT_TRUE(has(x, "<HotWaterFloorHeatingRadiator Zone=\"LDK\" AreaRate=\"60.0\" UpwardHeatFlowRate=\"70\" InputOpenCeilingSpace=\"Input\" AreaRateWithoutOpenCeilingSpace=\"75.0\"/>")) << x;
  EXPECT_TRUE(has(x, "<HotwaterHeatSource Type=\"GasLatentHeatRecovery\" Efficiency=\"87.0\" Pipe=\"Insulated,AllInsulatedCompartment\" LowPowerMode=\"Evaluate\"/>")) << x;
  // a radiator in the other rooms too: no low power mode (§3.12, the guide); radiators have the zone only
  spec({{"heating.other.kind", "panel"}});
  x = house();
  EXPECT_TRUE(has(x, "<PanelRadiator Zone=\"Other\"/>"));
  EXPECT_FALSE(has(x, "LowPowerMode"));
  // the ground source's exchanger; the source without its pipe is missing
  spec({{"heating.source.type", "GeothermalHeatPump"}, {"heating.source.exchanger", "Type3"}, {"heating.source.pipe", ""}, {"heating.source.pipe_space", ""}});
  EXPECT_TRUE(missing().count("heating.source.pipe"));
  spec({{"heating.source.pipe", "Normal"}, {"heating.ldk.kind", "fan_convector"}});
  EXPECT_TRUE(has(house(), "<FanConvectorRadiator Zone=\"LDK\"/>"));
  EXPECT_TRUE(has(house(), "<HotwaterHeatSource Type=\"GeothermalHeatPump\" HeatExchanger=\"Type3\" Pipe=\"Normal\"/>")) << house();
  // the others: an air conditioner's floor heating, a pellet stove; no radiator left: no heat source
  spec({{"heating.ldk.kind", "floor_rac"}, {"heating.ldk.floor_pipe", "Insulated"}, {"heating.ldk.open_space", "NotInput"}, {"heating.other.kind", "pellet"},
        {"heating.other.pellet_capacity", "12.5"}, {"heating.other.pellet_efficiency", "63.7"}, {"heating.other.pellet_ignition", "155"}, {"heating.other.pellet_steady", "134"}});
  x = house();
  EXPECT_TRUE(has(x, "<FloorHeatingWithRAC Zone=\"LDK\" AreaRate=\"60.0\" UpwardHeatFlowRate=\"70\" Pipe=\"Insulated\" InputOpenCeilingSpace=\"NotInput\"/>")) << x;
  EXPECT_TRUE(has(x, "<PelletStove Zone=\"Other\" Capacity=\"12.5\" Efficiency=\"63.7\" IgnitionEnergy=\"155\" SteadyPower=\"134\"/>")) << x;
  EXPECT_FALSE(has(x, "HotwaterHeatSource"));
}

// §3.3-3.4, §3.18: the central air conditioner, its test values, and what the guide asks of the rest.
TEST_F(EnergyHouse6, CentralAirConditioner) {
  spec({{"heating.method", "Central"}, {"cooling.method", "Central"}, {"zone.ldk.wind", "5"}, {"zone.other.wind", "0"}, {"heating.ldk.kind", "room_ac"},
        {"heating.central.vav", "Installed"}, {"heating.central.duct", "AllInsulatedCompartment"}, {"heating.central.ventilation", "NotInstalled"},
        {"heating.central.spec", "InputRatedOnly"}, {"heating.central.rated_power", "333"}, {"heating.central.rated_capacity", "10000"},
        {"heating.central.rated_air", "222"}, {"heating.central.rated_fan", "111"}, {"heating.central.design_air_input", "Input"}, {"heating.central.design_air", "444"},
        {"cooling.central.vav", "NotInstalled"}, {"cooling.central.duct", "NotAllInsulatedCompartment"}, {"cooling.central.ventilation", "Installed"},
        {"cooling.central.spec", "NotInput"}, {"cooling.central.design_air_input", "NotInput"}});
  const std::string x = house();
  EXPECT_TRUE(has(x, "<Heating Type=\"Central\">\n    <ElectricHeatPumpCentralHeating VAV=\"Installed\" Duct=\"AllInsulatedCompartment\" GeneralVentilation=\"NotInstalled\" "
                     "InputSpec=\"InputRatedOnly\" RatedPower=\"333\" RatedCapacity=\"10000\" RatedAirVolume=\"222.0\" RatedFanPower=\"111\" "
                     "InputDesignAirVolume=\"Input\" DesignAirVolume=\"444.0\"/>")) << x;
  EXPECT_TRUE(has(x, "<ElectricHeatPumpCentralCooling VAV=\"NotInstalled\" Duct=\"NotAllInsulatedCompartment\" GeneralVentilation=\"Installed\" InputSpec=\"NotInput\" "
                     "InputDesignAirVolume=\"NotInput\"/>")) << x;
  EXPECT_FALSE(has(x, "RoomAirConditioningHeating"));
  EXPECT_TRUE(missing().count("zone.ldk.wind"));  // no cross ventilation with the whole dwelling cooled
  EXPECT_TRUE(missing().count("vent.type"));
  EXPECT_FALSE(missing().count("heating.other.kind"));
  spec({{"zone.ldk.wind", "0"}, {"vent.type", "DuctVentilation1"}, {"vent.sfp", "0.7"}});
  EXPECT_FALSE(missing().count("zone.ldk.wind"));
  EXPECT_FALSE(missing().count("vent.sfp"));
  // out of the table's range: refused
  EXPECT_FALSE(call("set_energy_house", {{"items", {{"heating.central.rated_capacity", "900"}}}}).value("ok", true));
}

// §5.2-5.4: the water heaters that heat the rooms too, the hybrids, a heat pump by its number or its values.
TEST_F(EnergyHouse6, WaterHeaters) {
  spec({{"hw.type", "IntegratedGasLatentHeatRecovery"}, {"hw.install", "TapAndBath"}, {"hw.efficiency_type", "Mode"}, {"hw.jis_efficiency", "92.5"},
        {"heating.ldk.kind", "panel"}, {"heating.other.kind", "none"}, {"heating.source.type", "GasClassic"}, {"heating.source.pipe", "Insulated"}});
  EXPECT_TRUE(missing().count("hw.heating_efficiency"));
  EXPECT_TRUE(missing().count("heating.source.type"));  // the heat source is the integrated one
  spec({{"hw.heating_efficiency", "87"}, {"heating.source.type", "Integrated"}});
  EXPECT_FALSE(missing().count("heating.source.type"));
  EXPECT_TRUE(has(house(), "<WaterHeater Install=\"TapAndBath\" Type=\"IntegratedGasLatentHeatRecovery\" EfficiencyType=\"Mode\" JISEfficiency=\"92.5\" HeatingJISEfficiency=\"87.0\"/>")) << house();
  spec({{"hw.type", "GasClassic"}});
  EXPECT_TRUE(missing().count("hw.type"));  // the other way round
  // hybrids: by the refrigerant, by number, by the values; the bath's function is not asked
  spec({{"heating.ldk.kind", "none"}, {"hw.type", "Hybrid"}, {"hw.refrigerant", "HFC"}});
  EXPECT_TRUE(missing().count("hw.tank_capacity"));
  EXPECT_FALSE(missing().count("hw.jis_efficiency"));
  spec({{"hw.tank_capacity", "Large"}});
  EXPECT_TRUE(has(house(), "Type=\"Hybrid\" HeatPumpUnit=\"HFC\" TankCapacity=\"Large\"/>")) << house();
  EXPECT_FALSE(missing().count("hw.bath_function"));
  EXPECT_TRUE(has(house(), "<Bath Function=\"BathReheating\""));
  spec({{"hw.refrigerant", "Propane"}});
  EXPECT_TRUE(has(house(), "HeatPumpUnit=\"Propane\"/>"));
  spec({{"hw.type", "Gas_Hybrid"}, {"hw.hybrid_spec", "Number"}, {"hw.heat_pump_unit", "HP-1"}, {"hw.tank_unit", "TU-1"}, {"hw.backup_boiler", "BB-1"}});
  EXPECT_TRUE(has(house(), "Type=\"Gas_Hybrid\" HeatPumpUnit=\"HP-1\" TankUnit=\"TU-1\" BackupBoiler=\"BB-1\"/>")) << house();
  spec({{"hw.type", "Hybrid"}, {"hw.hybrid_spec", "Parameters"}, {"hw.hybrid.a_HP", "0.7048"}, {"hw.hybrid.theta_ex_min_HP", "-7"}});
  EXPECT_TRUE(missing().count("hw.hybrid.b_HP"));
  EXPECT_TRUE(has(house(), "<HybridParameters a_HP=\"0.7048\" theta_ex_min_HP=\"-7.0000\"/>\n    </WaterHeater>")) << house();
  spec({{"hw.type", "Hybrid_Hybrid"}, {"hw.hybrid_class", "Small"}});
  EXPECT_TRUE(has(house(), "Type=\"Hybrid_Hybrid\" TankCapacity=\"Small\"/>"));
  spec({{"hw.type", "Hybrid_Gas"}, {"hw.tank_place", "Outside"}});
  EXPECT_TRUE(has(house(), "Type=\"Hybrid_Gas\" TankPlace=\"Outside\"/>"));
  // a heat pump: its number instead of the JIS value; its values; the daytime heating's detail
  spec({{"hw.type", "ElectricHeatPump"}, {"hw.hp_spec", "Number"}, {"hw.system_number", "S-1"}});
  EXPECT_FALSE(missing().count("hw.daytime_heating"));
  EXPECT_TRUE(has(house(), "Type=\"ElectricHeatPump\" SystemNumber=\"S-1\" HeatPumpUnit=\"HP-1\" TankUnit=\"TU-1\"/>")) << house();
  spec({{"hw.hp_spec", "Parameters"}, {"hw.hp.P_HP_imd_std_test", "0.983"}});
  EXPECT_TRUE(has(house(), "<ElectricHeatPumpParameters P_HP_imd_std_test=\"0.983\""));
  spec({{"hw.hp_spec", ""}, {"hw.jis_efficiency", "3.8"}, {"hw.daytime_heating", "Evaluate"}, {"hw.daytime_spec", "Input"}, {"hw.daytime_control", "EndTimeControl"}, {"hw.daytime_rate", "60"}});
  EXPECT_TRUE(has(house(), "JISEfficiency=\"3.8\" DaytimeHeating=\"Evaluate\" InputDaytimeHeatingSpec=\"Input\" DaytimeHeatingControl=\"EndTimeControl\" DaytimePowerRate=\"60\"/>")) << house();
}

// §5.5-5.8: the solar water heater, and what it cannot go with.
TEST_F(EnergyHouse6, SolarWaterHeater) {
  spec({{"hw.type", "GasLatentHeatRecovery"}, {"hw.install", "TapAndBath"}, {"shw.use", "yes"}, {"shw.type", "SolarSystem"}, {"shw.connection", "ConnectionUnit"},
        {"shw.area", "3"}, {"shw.direction", "East165"}, {"shw.angle", "20"}, {"shw.tank", "150"}});
  EXPECT_TRUE(missing().count("pv.solar_level"));
  spec({{"pv.solar_level", "A3"}});
  EXPECT_TRUE(has(house(), "AnnualSolarLevel=\"A3\""));
  EXPECT_TRUE(has(house(), "<SolarWaterHeater Type=\"SolarSystem\" HotWaterConnectionType=\"ConnectionUnit\" Area=\"3.00\" Direction=\"East165\" Angle=\"20\" TankCapacity=\"150\"/>")) << house();
  spec({{"shw.connection", "PreHeat"}});
  EXPECT_TRUE(missing().count("shw.connection"));
  // open: into the bath tub, its tap; its values as a child
  spec({{"shw.type", "OpenSolarWaterHeater"}, {"shw.tap", "ShowerAndBathtubTap"}, {"shw.spec", "Parameters"}, {"shw.open.b_0", "0.74"}, {"shw.open.b_1", "8.55"},
        {"shw.open.g_htm", "0.19"}, {"shw.open.eta_r_tank", "85.5"}, {"shw.open.UA_tank", "4.8"}});
  EXPECT_FALSE(missing().count("shw.connection"));
  EXPECT_TRUE(has(house(), "HotWaterConnectionType=\"DirectToBathtub\" SolarWaterTap=\"ShowerAndBathtubTap\""));
  EXPECT_TRUE(has(house(), "<OpenSolarWaterHeaterParameters b_0=\"0.74\" b_1=\"8.55\" g_htm=\"0.190\" eta_r_tank=\"85.5\" UA_tank=\"4.80\"/>\n    </SolarWaterHeater>")) << house();
  spec({{"hw.type", "ElectricHeater"}});
  EXPECT_TRUE(missing().count("shw.type"));  // the tub's way: gas and oil only
  spec({{"hw.type", "ElectricHeatPump"}, {"shw.type", "EnclosedSolarWaterHeater"}, {"shw.connection", "PreHeat"}});
  EXPECT_TRUE(missing().count("shw.use"));
}

// §7.3-7.4: the cogeneration by its kind, its number, its values (the table's spelling).
TEST_F(EnergyHouse6, Cogeneration) {
  spec({{"cg.use", "yes"}, {"cg.unit", "PEFC"}, {"hw.type", "GasClassic"}});
  EXPECT_TRUE(missing().count("hw.type"));
  spec({{"hw.type", "Cogeneration"}, {"hw.install", "TapAndBath"}});
  EXPECT_FALSE(missing().count("hw.type"));
  EXPECT_TRUE(has(house(), "<CogenerationUnit PowerUnit=\"PEFC\"/>")) << house();
  EXPECT_TRUE(has(house(), "<WaterHeater Install=\"TapAndBath\" Type=\"Cogeneration\"/>"));
  spec({{"cg.unit", "Number"}, {"cg.unit_number", "PU-1"}, {"cg.tank_unit", "TU-1"}, {"cg.backup_boiler", "BB-1"}, {"cg.reverse", "ReversePowerFlow"}});
  EXPECT_TRUE(has(house(), "<CogenerationUnit ReversePowerFlow=\"ReversePowerFlow\" PowerUnit=\"PU-1\" TankUnit=\"TU-1\" BackupBoiler=\"BB-1\"/>")) << house();
  spec({{"cg.unit", "GEC"}});
  EXPECT_TRUE(missing().count("cg.p.RatedPower"));  // GEC needs its values
  EXPECT_TRUE(missing().count("cg.p.PUVirtualFuelCoeff_a_DHW"));
  spec({{"cg.unit", "SOFC"}, {"cg.spec", "Parameters"}, {"cg.boiler_type", "GasLatentHeatRecovery"}, {"cg.exhaust", "No"}, {"cg.has_reverse", "No"},
        {"cg.p.PUExhaustHeatEfficnecyCoeff_a_PU", "0.0028"}, {"cg.p.PUVirtualGenCoeff_b", "-6.5572"}, {"cg.p.RatedPower", "700"}});
  EXPECT_FALSE(missing().count("cg.p.PUVirtualFuelCoeff_a_DHW"));
  const std::string x = house();
  EXPECT_TRUE(has(x, "<CogenerationUnitParameters BackupBoilerType=\"GasLatentHeatRecovery\" UseExhaust=\"No\" HasReversePowerFlow=\"No\" PUVirtualGenCoeff_b=\"-6.5572\" "
                     "PUExhaustHeatEfficnecyCoeff_a_PU=\"0.002800\" RatedPower=\"700\"/>\n  </CogenerationUnit>")) << x;
}

// §8.1-8.2: the air based solar system, its groups, and what it cannot go with; §3.1's and §4.1's added attributes.
TEST_F(EnergyHouse6, AirBasedSolarAndTheRest) {
  spec({{"air.use", "yes"}, {"air.direction", "EastWest15"}, {"air.fan_pv", "Photovoltaic"}, {"air.fan", "DC"}, {"air.hotwater", "None"}, {"air.fan_volume", "1"},
        {"air.target", "UnderFloor"}, {"air.floor_rate", "70"}, {"air.floor_insulation", "Insulated"}, {"air.1.area", "1"}, {"air.1.angle", "30"},
        {"air.1.intercept", "0.1"}, {"air.1.slope", "-2"}, {"air.1.flow", "0.0107"}, {"air.2.area", "2"}});
  EXPECT_TRUE(missing().count("air.2.angle"));
  EXPECT_FALSE(missing().count("air.3.angle"));
  const std::string x = house();
  EXPECT_TRUE(has(x, "<AirBasedSolarSystem Direction=\"EastWest15\" FanPhotovoltaicType=\"Photovoltaic\" FanType=\"DC\" HotwaterHeating=\"None\" FanAirVolume=\"1.0\" "
                     "AirSupplyTarget=\"UnderFloor\" UnderFloorAreaRate=\"70\" UnderFloorInsulation=\"Insulated\">\n"
                     "    <AirBasedSolarPanel Area=\"1.0\" Angle=\"30\" Intercept=\"0.1\" Slope=\"-2.0\" MassFlowRate=\"0.0107\"/>")) << x;
  EXPECT_FALSE(missing().count("air.use"));
  spec({{"heating.ldk.kind", "electric_floor"}});
  EXPECT_TRUE(missing().count("air.use"));
  spec({{"heating.ldk.kind", "none"}, {"air.hotwater", "HotwaterHeating"}, {"hw.type", "ElectricHeatPump"}});
  EXPECT_TRUE(missing().count("air.pump_pv"));
  EXPECT_TRUE(missing().count("air.use"));
  EXPECT_TRUE(noted("空気集熱"));
  // the envelope's and the ventilation's
  spec({{"air.use", ""}, {"envelope.method", "IndcSpecStandard"}, {"envelope.heat_storage", "None"}, {"envelope.underfloor", "AlwaysOn"}, {"envelope.underfloor_rate", "70"},
        {"envelope.underfloor_insulation", "Insulated"}, {"vent.type", "DuctVentilation1"}, {"vent.heat_exchanger", "HeatExchanger"}, {"vent.hx_efficiency", "65"}, {"vent.hx_leak", "1"}});
  EXPECT_TRUE(missing().count("vent.hx_bal"));
  spec({{"vent.hx_bal", "0.9"}});
  EXPECT_TRUE(has(house(), "<Envelope EvaluationMethod=\"IndcSpecStandard\" HeatStorage=\"None\" UnderFloorVentilation=\"AlwaysOn\" UnderFloorVentilationAreaRate=\"70\" UnderFloorInsulation=\"Insulated\"/>")) << house();
  EXPECT_TRUE(has(house(), "HeatExchangerEfficiency=\"65\" HeatExchangerBal=\"0.90\" HeatExchangerLeak=\"1.00\"")) << house();
}

// Whatever is missing is a field that is asked for; the AI's list has only those, or all; an old file's choices give the
// same XML as before (energy5's test has it word by word), so a result kept there stays current.
TEST_F(EnergyHouse6, OnlyTheFieldsAsked) {
  const std::vector<json> choices = {json::object(), {{"heating.method", "Central"}, {"heating.central.spec", "InputRatedAndMiddle"}, {"heating.central.design_air_input", "Input"}},
                                     {{"heating.method", ""}, {"heating.ldk.kind", "floor_rac"}, {"heating.other.kind", "panel"}, {"heating.source.type", "Cogeneration"}, {"cg.use", "yes"}, {"cg.unit", "GEC"}},
                                     {{"cg.unit", "Number"}, {"heating.ldk.kind", "pellet"}, {"hw.type", "Cogeneration"}},
                                     {{"hw.type", "Hybrid"}, {"hw.hybrid_spec", "Parameters"}, {"shw.use", "yes"}, {"shw.type", "SolarSystem"}, {"shw.spec", "Parameters"}},
                                     {{"hw.type", "ElectricHeatPump"}, {"hw.hp_spec", "Number"}, {"shw.type", "EnclosedSolarWaterHeater"}, {"shw.spec", "Number"}},
                                     {{"air.use", "yes"}, {"air.hotwater", "HotwaterHeating"}, {"air.target", "UnderFloor"}, {"air.2.area", "3"}, {"pv.use", "yes"}, {"pv.3.capacity", "2"}},
                                     {{"light.main.kind", "LED"}, {"light.other.kind", "LED"}, {"light.non.kind", "LED"}, {"vent.heat_exchanger", "HeatExchanger"}, {"envelope.underfloor", "AlwaysOn"}}};
  for (const json& c : choices) {
    spec(c);
    const auto now = energyHouseSpec(modeler.document());
    for (const HouseMissing& m : energyHouseXml(modeler.document()).missing)
      if (!m.field.empty()) EXPECT_TRUE(houseFieldApplies(m.field, now)) << m.field << "\n" << c.dump();
  }
  spec({{"pv.use", "no"}, {"air.use", "no"}, {"cg.use", "no"}, {"shw.use", "no"}});
  json info = ok("energy_house_info", {{"xml", false}});
  std::set<std::string> keys;
  for (const json& f : info["fields"]) keys.insert(f["key"]);
  EXPECT_FALSE(keys.count("cg.p.RatedPower"));
  EXPECT_FALSE(keys.count("pv.1.capacity"));
  EXPECT_TRUE(keys.count("cg.use"));
  EXPECT_EQ(ok("energy_house_info", {{"xml", false}, {"all_fields", true}})["fields"].size(), houseFields().size());
  EXPECT_EQ(info["fields"].size() + info["fields_not_asked"].get<std::size_t>(), houseFields().size());
  // every key once
  std::set<std::string> all;
  for (const HouseField& f : houseFields()) EXPECT_TRUE(all.insert(f.key).second) << f.key;
}

// The equipment added comes from the list too.
TEST_F(EnergyHouse6, CandidatesForTheEquipmentAdded) {
  equipment({{{"kind", "heating_cooling"}, {"name", "温水床暖房"}, {"location", "LDK"}},
             {{"kind", "hot_water"}, {"name", "ガス潜熱回収型給湯温水暖房機"}, {"value", "モード熱効率 92.5%"}},
             {{"kind", "solar_hot_water"}, {"name", "ソーラーシステム"}, {"value", "集熱面積 4.0 m²・200 L"}}});
  auto c = byField(ok("energy_house_candidates"), "candidates");
  EXPECT_EQ(c["heating.ldk.kind"]["value"], "hotwater_floor");
  EXPECT_EQ(c["hw.type"]["value"], "IntegratedGasLatentHeatRecovery");
  EXPECT_EQ(c["heating.source.type"]["value"], "Integrated");
  EXPECT_EQ(c["shw.type"]["value"], "SolarSystem");
  EXPECT_EQ(c["shw.area"]["value"], "4");
  EXPECT_EQ(c["shw.tank"]["value"], "200");
  EXPECT_TRUE(byField(ok("energy_house_candidates"), "undecided").count("heating.ldk.upward_rate"));
  equipment({{{"kind", "hot_water"}, {"name", "エネファーム"}, {"value", "SOFC"}}, {{"kind", "heating_cooling"}, {"name", "全館空調（ヒートポンプ式・ダクト式セントラル）"}}});
  c = byField(ok("energy_house_candidates"), "candidates");
  EXPECT_EQ(c["cg.use"]["value"], "yes");
  EXPECT_EQ(c["cg.unit"]["value"], "SOFC");
  EXPECT_EQ(c["hw.type"]["value"], "Cogeneration");
  EXPECT_EQ(c["heating.method"]["value"], "Central");
}

// ---- §3: the results kept, one against the other

namespace {
HouseWebResult answer(const char* bei, const char* total, const char* heat, const char* water, const char* pv = "0") {
  return parseHouseWebResult(200, std::string("<response><BEI_gn_du>") + bei + "</BEI_gn_du><STATUS_gn_p>達成</STATUS_gn_p><E_T_gn_du_GJ_WO>" + total +
                                      "</E_T_gn_du_GJ_WO><E_ST_gn_du_GJ_WO>34.4</E_ST_gn_du_GJ_WO><E_H>" + heat + "</E_H><E_C>5634</E_C><E_W>" + water +
                                      "</E_W><E_S_PV_h>" + pv + "</E_S_PV_h><ProgramVersion>3.11.0</ProgramVersion></response>", "");
}
std::string changed(const std::vector<HouseChange>& list, const std::string& key) {
  for (const HouseChange& c : list)
    if (c.key == key) return c.before + " → " + c.after + " (" + c.change + ")";
  return "";
}
}  // namespace

TEST_F(EnergyHouse6, TheResultBeforeAndNow) {
  const auto send = [&](const HouseWebResult& r, const std::string& at) {
    ASSERT_TRUE(r.ok) << r.error;
    ASSERT_TRUE(recordHouseWebResult(modeler, energyHouseXml(modeler.document()), r, at, kHouseEvalUrl));
  };
  EXPECT_TRUE(ok("energy_house_history")["runs"].empty());
  EXPECT_FALSE(call("restore_energy_house", {{"run", 0}}).value("ok", true));
  spec({{"hw.type", "GasClassic"}, {"hw.install", "TapAndBath"}, {"hw.efficiency_type", "Mode"}, {"hw.jis_efficiency", "80"}});
  const auto steps = modeler.history().undoCount();
  send(answer("0.86", "29.6", "13383", "20000"), "2026-12-30T09:00:00");
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);  // the result and the run: one step
  json h = ok("energy_house_history");
  EXPECT_TRUE(h["comparison"].is_null());
  EXPECT_TRUE(h["last_is_current"].get<bool>());
  EXPECT_EQ(h["stale"], "");
  // changed, not sent: old, what was changed is said, no BEI is told for it
  spec({{"hw.type", "GasLatentHeatRecovery"}, {"hw.jis_efficiency", "92.5"}});
  h = ok("energy_house_history");
  EXPECT_FALSE(h["last_is_current"].get<bool>());
  const std::string stale = h["stale"];
  EXPECT_TRUE(has(stale, "この結果は古い")) << stale;
  EXPECT_TRUE(has(stale, "80 % → 92.5 %") || has(stale, "80 → 92.5")) << stale;
  EXPECT_TRUE(has(stale, "送るまで分かりません"));
  EXPECT_TRUE(has(stage9()["国の Web プログラム（一次エネ）"]["details"], "この結果は古い"));
  EXPECT_EQ(stage9()["国の Web プログラム（一次エネ）"]["state"], "古い結果");
  EXPECT_TRUE(has(projectOutline(modeler.document()).at("energy_house_result"), "BEI 0.86"));
  // sent: before and now
  send(answer("0.79", "27.2", "13383", "17600", "1200"), "2026-12-30T10:00:00");
  h = ok("energy_house_history");
  ASSERT_EQ(h["runs"].size(), 2u);
  EXPECT_EQ(h["comparison"]["line"], "BEI 前回 0.86 → 今回 0.79（0.07 下がった＝良くなった）");
  const HouseComparison c = compareHouseRuns(houseRuns(modeler.document())[1], houseRuns(modeler.document())[0]);
  EXPECT_EQ(changed(c.results, "E_W"), "20000 → 17600 (-2400)");
  EXPECT_EQ(changed(c.results, "E_H"), "13383 → 13383 (±0)");
  EXPECT_EQ(changed(c.results, "E_S_PV_h"), "0 → 1200 (+1200)");
  EXPECT_EQ(changed(c.results, "E_S_sell"), "");
  ASSERT_EQ(c.fields.size(), 2u);
  EXPECT_TRUE(has(changed(c.fields, "hw.type"), "ガス従来型"));
  EXPECT_TRUE(c.conditions.empty());
  // the first setting back: one step, the last result stays the last sent, and the earlier same content is said
  const auto before = modeler.history().undoCount();
  EXPECT_TRUE(has(ok("restore_energy_house", {{"run", 1}})["message"], "BEI 0.86"));
  EXPECT_EQ(modeler.history().undoCount(), before + 1);
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("hw.type"), "GasClassic");
  EXPECT_TRUE(has(projectOutline(modeler.document()).at("energy_house_result"), "BEI 0.79"));
  EXPECT_TRUE(has(staleHouseResult(modeler.document()), "同じ内容で送った結果が前にあります"));
  EXPECT_FALSE(call("restore_energy_house", {{"run", 1}}).value("ok", true));  // already so
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("hw.type"), "GasLatentHeatRecovery");
  EXPECT_EQ(staleHouseResult(modeler.document()), "");
  // the same content again takes its own place; the rooms changed: a condition; ten are kept
  send(answer("0.79", "27.2", "13383", "17600", "1200"), "2026-12-30T11:00:00");
  EXPECT_EQ(houseRuns(modeler.document()).size(), 2u);
  ok("set_room_finish", {{"id", bed}, {"kind", "toilet"}});
  EXPECT_TRUE(has(staleHouseResult(modeler.document()), "その他の居室の床面積")) << staleHouseResult(modeler.document());
  for (int i = 0; i < 12; ++i) {
    spec({{"hw.jis_efficiency", std::to_string(81 + i)}});
    send(answer("0.80", "27.5", "13000", "17000"), "2026-12-31T0" + std::to_string(i % 10) + ":00:00");
  }
  EXPECT_EQ(houseRuns(modeler.document()).size(), kHouseRunsKept);
  EXPECT_EQ(houseRuns(modeler.document()).front().spec->at("hw.jis_efficiency"), "92");
  EXPECT_EQ(houseWebRecord(modeler.document())->sentAt, houseRuns(modeler.document()).front().sentAt);
}

// A file of the version before: its one result and its fields stay, and it is the first 「前回」.
TEST_F(EnergyHouse6, AFileOfTheVersionBefore) {
  spec({{"hw.type", "GasClassic"}, {"hw.install", "TapAndBath"}, {"hw.efficiency_type", "Mode"}, {"hw.jis_efficiency", "80"}});
  const std::string hash = energyHouseXml(modeler.document()).hash;
  const auto old = [&](const std::string& h) {
    json j = {{"sent_at", "2026-12-20T09:00:00"}, {"url", kHouseEvalUrl}, {"version", "3.11.0"}, {"output_date", ""}, {"hash", h},
              {"values", {{"BEI_gn_du", "0.86"}, {"STATUS_gn_p", "達成"}, {"E_H", "13383"}, {"E_T_gn_du_GJ_WO", "29.6"}}}};
    ASSERT_TRUE(modeler.setProjectOutlineData("energy_house_web", j.dump(), "energy_house_result", "一次エネ BEI 0.86", "Old"));
  };
  old(hash);
  const std::string path = ::testing::TempDir() + "/house_energy6.sbr";
  ok("save", {{"replace", true}, {"path", path}});
  ok("open", {{"path", path}, {"discard", true}});
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("hw.type"), "GasClassic");
  ASSERT_EQ(houseRuns(modeler.document()).size(), 1u);
  EXPECT_EQ(houseRuns(modeler.document())[0].value("BEI_gn_du"), "0.86");
  EXPECT_EQ(staleHouseResult(modeler.document()), "");
  // its fields were still the ones sent when one is changed: kept with it, in the change's own step
  const auto steps = modeler.history().undoCount();
  spec({{"hw.jis_efficiency", "92"}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  ASSERT_TRUE(recordHouseWebResult(modeler, energyHouseXml(modeler.document()), answer("0.79", "27.2", "13383", "17600"), "2026-12-30T10:00:00", kHouseEvalUrl));
  json c = ok("energy_house_history")["comparison"];
  EXPECT_TRUE(has(c["line"], "前回 0.86 → 今回 0.79"));
  ASSERT_EQ(c["fields"].size(), 1u);
  ok("restore_energy_house", {{"run", 1}});
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("hw.jis_efficiency"), "80");
  // sent from another content: the numbers compare, the fields cannot be known, and it cannot be put back
  ok("open", {{"path", path}, {"discard", true}});
  old("other");
  ASSERT_TRUE(recordHouseWebResult(modeler, energyHouseXml(modeler.document()), answer("0.79", "27.2", "13383", "17600"), "2026-12-30T10:00:00", kHouseEvalUrl));
  c = ok("energy_house_history")["comparison"];
  EXPECT_TRUE(has(c["line"], "前回 0.86 → 今回 0.79"));
  EXPECT_TRUE(c["fields"].empty());
  EXPECT_FALSE(c["notes"].empty());
  EXPECT_FALSE(call("restore_energy_house", {{"run", 1}}).value("ok", true));
}
