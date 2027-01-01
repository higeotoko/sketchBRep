// docs/lanes/energy5.md (lane energy5): A3-2 段3 の続き, the 一次エネ (住宅版) — the equipment as the program's choices, what
// is missing (with the field to give), the XML (エネルギー消費性能計算プログラム（住宅版）XML フォーマット仕様書 Ver.3.11.0),
// the API's answer (made up in the shape of API 仕様書 §3.1; the network is never used here), the record and stage 9,
// and the AI's energy_house_info / set_energy_house / export_house_xml.
#include <gtest/gtest.h>

#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include <nlohmann/json.hpp>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/EnergyHouse.h"
#include "sbr/doc/EnergyWeb.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Schedules.h"

using json = nlohmann::json;
using sbr::api::CommandApi;
using namespace sbr::doc;

namespace {

bool has(const std::string& s, const std::string& w) { return s.find(w) != std::string::npos; }

struct EnergyHouseModel : testing::Test {
  Modeler modeler;
  CommandApi api{modeler};
  std::string slab;
  json walls;
  json call(const std::string& command, json args = json::object()) {
    return json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
  }
  json ok(const std::string& command, json args = json::object()) {
    json r = call(command, args);
    EXPECT_TRUE(r.value("ok", false)) << command << ": " << r.dump();
    return r.value("result", json());
  }
  // A box (8 × 6 m, no openings) on the performance route, 6 地域; LDK 36 m² and a bedroom 12 m² (a wall at x 2000).
  void SetUp() override {
    ASSERT_TRUE(modeler.setLevels({{"", "GL", -500}, {"", "1FL", 0}, {"", "2FL", 3000}}));
    walls = ok("create_wall", {{"points", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}, {0, 0}}}, {"thickness", 200}, {"height", 3000}})["ids"];
    ok("create_wall", {{"points", {{2000, 0}, {2000, 6000}}}, {"thickness", 100}, {"height", 3000}});
    slab = ok("create_slab", {{"outline", {{0, 0}, {8000, 0}, {8000, 6000}, {0, 6000}}}, {"top", 0}, {"thickness", 200}})["id"];
    const std::string bed = ok("create_room", {{"at", {1000, 3000}}, {"name", "寝室"}})["id"];
    const std::string ldk = ok("create_room", {{"at", {5000, 3000}}, {"name", "LDK"}})["id"];
    ok("set_room_finish", {{"id", bed}, {"kind", "bedroom"}});
    ok("set_room_finish", {{"id", ldk}, {"kind", "living"}});
    const std::string outline = ok("create_polygon", {{"points", {{-2000, -2000, 0}, {14000, -2000, 0}, {14000, 10000, 0}, {-2000, 10000, 0}}}})["id"];
    ok("set_site_boundary", {{"outline", outline}, {"source", "架空の測量図"}});
    ok("set_energy_route", {{"route", "performance"}, {"region", 6}, {"source", "架空の案内"}});
    ok("set_site_north", {{"angle", 0}, {"source", "架空の測量図"}});
    ok("set_insulation", {{"ids", walls}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 105}, {"conductivity", 0.038},
                          {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_insulation", {{"ids", {slab}}, {"material", "押出法ポリスチレンフォーム 3種"}, {"thickness_mm", 65},
                          {"conductivity", 0.028}, {"placement", "fill"}, {"source", "架空のカタログ"}});
    ok("set_envelope_inputs", {{"items", {{{"id", slab}, {"method", "rigid"}}}}});
  }
  // The envelope program's answer kept (as energy4 does after a send), for the current model.
  void envelopeSent() {
    EnvelopeWebResult r;
    r.ok = true;
    r.httpStatus = 200;
    r.ua = 0.52;
    r.uaStandard = 0.87;
    r.etaAC = 1.4;
    r.etaACStandard = 2.8;
    r.etaAH = 2.1;
    r.totalArea = 171.84;
    ASSERT_TRUE(recordEnvelopeWebResult(modeler, envelopeXml(modeler.document()), r, "2026-12-04T09:00:00", kEnvelopeEvalUrl));
  }
  json everything() {
    return {{"zone.ldk.wind", "0"}, {"zone.other.wind", "5"}, {"envelope.method", "Real"},
            {"heating.ldk.kind", "room_ac"}, {"heating.ldk.rac_efficiency", "RO"}, {"heating.ldk.compressor", "Variable"},
            {"heating.other.kind", "ff"}, {"heating.other.ff_efficiency", "86"},
            {"cooling.ldk.kind", "room_ac"}, {"cooling.ldk.compressor", "Single"}, {"cooling.other.kind", "none"},
            {"vent.type", "DuctVentilation2or3"}, {"vent.sfp", "0.3"}, {"vent.frequency", "HalfPerHour"}, {"vent.heat_exchanger", "None"},
            {"hw.type", "GasLatentHeatRecovery"}, {"hw.install", "TapAndBath"}, {"hw.efficiency_type", "Other"}, {"hw.jis_efficiency", "94.5"},
            {"hw.bath_function", "BathReheating"}, {"hw.bath_insulation", "HighInsulation"}, {"hw.pipe", "Header"}, {"hw.pipe_saving", "Saving"},
            {"hw.tap.bath_shower", "SavingA"}, {"hw.tap.kitchen", "SavingA,SavingC"}, {"hw.tap.wash_bowl", "SavingC"},
            {"light.main.kind", "LED"}, {"light.main.multi", "Single"}, {"light.main.dimming", "None"},
            {"light.other.kind", "LED"}, {"light.other.dimming", "None"}, {"light.non.kind", "LED"}, {"light.non.sensor", "None"},
            {"pv.use", "yes"}, {"pv.solar_level", "A3"}, {"pv.pcs_efficiency", "95.5"},
            {"pv.1.capacity", "4.5"}, {"pv.1.cell", "Silicon"}, {"pv.1.setup", "RoofMount"}, {"pv.1.direction", "EastWest15"}, {"pv.1.angle", "20"}};
  }
  std::map<std::string, json> stage9() {
    std::map<std::string, json> out;
    for (const json& r : ok("permit_checks", {{"stage", 9}}).value("rows", json::array())) out[r["item"]] = r;
    return out;
  }
};

const std::string kAnswer =
    "<response xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">\n  <E_T_gn_du>50053</E_T_gn_du>\n  <E_H>13383</E_H>\n"
    "  <E_C>5634</E_C>\n  <E_SH>13383</E_SH>\n  <U_A>0.52</U_A>\n  <E_T_gn_du_GJ>50.1</E_T_gn_du_GJ>\n  <E_T_gn_du_GJ_WO>28.9</E_T_gn_du_GJ_WO>\n"
    "  <E_ST_gn_du_p_GJ>55.6</E_ST_gn_du_p_GJ>\n  <E_ST_gn_du_GJ_WO>34.4</E_ST_gn_du_GJ_WO>\n  <STATUS_gn_p>達成</STATUS_gn_p>\n"
    "  <BEI_gn_du>0.85</BEI_gn_du>\n  <BEI_indc_du>0.85</BEI_indc_du>\n  <ProgramName>住宅版</ProgramName>\n"
    "  <ProgramVersion>3.11.0</ProgramVersion>\n  <OutputDate>2026/12/04 09:10:00</OutputDate>\n  <E_S_sell/>\n</response>";

}  // namespace

// Nothing given: every part asks, in words, with the field to go to; the envelope asks for the envelope program's result.
TEST_F(EnergyHouseModel, WhatIsMissingAndWhereToGiveIt) {
  json info = ok("energy_house_info");
  EXPECT_FALSE(info["can_send"].get<bool>());
  EXPECT_EQ(info["url"], "https://api.lowenergy.mlit.go.jp/house/1/v3110/eval");
  std::set<std::string> fields;
  for (const json& m : info["missing"]) fields.insert(m["field"].get<std::string>());
  for (const char* f : {"zone.ldk.wind", "envelope.method", "heating.ldk.kind", "cooling.other.kind", "vent.type", "hw.type",
                        "light.main.kind", "pv.use"})
    EXPECT_TRUE(fields.count(f)) << f;
  EXPECT_DOUBLE_EQ(info["floor_areas"]["main_m2"].get<double>(), 36.0);
  EXPECT_DOUBLE_EQ(info["floor_areas"]["other_m2"].get<double>(), 12.0);
  EXPECT_EQ(stage9()["国の Web プログラム（一次エネ）"]["state"], "未入力");
  // everything but the envelope's result: the envelope is the one left, said in words (no field: elsewhere)
  ok("set_energy_house", {{"items", everything()}});
  info = ok("energy_house_info");
  ASSERT_EQ(info["missing"].size(), 1u) << info["missing"].dump(1);
  EXPECT_EQ(info["missing"][0]["field"], "");
  EXPECT_TRUE(has(info["missing"][0]["words"].get<std::string>(), "外皮の Web プログラムの結果が無い"));
  envelopeSent();
  info = ok("energy_house_info");
  EXPECT_TRUE(info["can_send"].get<bool>()) << info["missing"].dump(1);
  EXPECT_EQ(stage9()["国の Web プログラム（一次エネ）"]["state"], "未送信");
  // the model changes after the envelope's send: its result is old, so the 一次エネ cannot go either
  ok("set_insulation", {{"ids", walls}, {"material", "高性能グラスウール 16K"}, {"thickness_mm", 120}, {"conductivity", 0.038},
                        {"placement", "fill"}, {"source", "架空のカタログ"}});
  info = ok("energy_house_info");
  EXPECT_FALSE(info["can_send"].get<bool>());
  EXPECT_TRUE(has(info["missing"][0]["words"].get<std::string>(), "結果が古い"));
  // 仕様基準 for the envelope needs no result
  ok("set_energy_house", {{"items", {{"envelope.method", "SpecStandard"}}}});
  EXPECT_TRUE(ok("energy_house_info")["can_send"].get<bool>());
  // conditional fields: a heat pump water heater needs its efficiency and 昼間沸上げ; header pipes their saving
  ok("set_energy_house", {{"items", {{"hw.type", "ElectricHeatPump"}, {"hw.jis_efficiency", ""}, {"hw.pipe_saving", ""}}}});
  fields.clear();
  info = ok("energy_house_info");
  for (const json& m : info["missing"]) fields.insert(m["field"].get<std::string>());
  EXPECT_TRUE(fields.count("hw.jis_efficiency"));
  EXPECT_TRUE(fields.count("hw.daytime_heating"));
  EXPECT_TRUE(fields.count("hw.pipe_saving"));
}

// The XML as the specification has it: House / Environment / Zones / Envelope (the envelope program's values) / Heating
// Individual / Cooling / Ventilation / Hotwater / Lighting / Photovoltaic, the request wrapping, no names.
TEST_F(EnergyHouseModel, TheXmlAsTheSpecificationHasIt) {
  ok("set_energy_house", {{"items", everything()}});
  envelopeSent();
  const HouseXml xml = energyHouseXml(modeler.document());
  ASSERT_TRUE(xml.complete());
  const std::string& x = xml.house;
  for (const char* want :
       {"<House Name=\"住宅\" Type=\"Standard,Independent\" EvaluationMethod=\"EntireDwellingUnit\" TotalArea=\"48.00\">",
        "<Environment Region=\"6\" AnnualSolarLevel=\"A3\"/>", "<Zone Type=\"LDK\" Area=\"36.00\" NaturalWind=\"0\"/>",
        "<Zone Type=\"Other\" Area=\"12.00\" NaturalWind=\"5\"/>",
        "<Envelope EvaluationMethod=\"Real\" TotalEnvelopeArea=\"171.84\" UAValue=\"0.52\" WinterHAValue=\"2.1\" SummerHAValue=\"1.4\"/>",
        "<Heating Type=\"Individual\">", "<RoomAirConditioningHeating Zone=\"LDK\" Efficiency=\"RO\" Compressor=\"Variable\"/>",
        "<FFHeating Zone=\"Other\" Efficiency=\"86.0\"/>", "<Cooling Type=\"Individual\">",
        "<RoomAirConditioningCooling Zone=\"LDK\" Compressor=\"Single\"/>",
        "<Ventilation Type=\"DuctVentilation2or3\" SFP=\"0.30\" HeatExchanger=\"None\" Frequency=\"HalfPerHour\"/>",
        "<WaterHeater Install=\"TapAndBath\" Type=\"GasLatentHeatRecovery\" EfficiencyType=\"Other\" JISEfficiency=\"94.5\"/>",
        "<Bath Function=\"BathReheating\" Insulation=\"HighInsulation\"/>", "<Pipe Type=\"Header\" Saving=\"Saving\"/>",
        "<Tap Type=\"BathShower\" Saving=\"SavingA\"/>", "<Tap Type=\"Kitchen\" Saving=\"SavingA,SavingC\"/>",
        "<LightingZone Zone=\"MainZone\" Efficiency=\"LED\" Multi=\"Single\" Dimming=\"None\"/>",
        "<LightingZone Zone=\"NonLivingZone\" Efficiency=\"LED\" Sensor=\"None\"/>",
        "<Photovoltaic PowerConditionerEfficiency=\"95.50\">",
        "<PhotovoltaicPanel Capacity=\"4.50\" Cell=\"Silicon\" Setup=\"RoofMount\" Direction=\"EastWest15\" Angle=\"20\"/>"})
    EXPECT_TRUE(has(x, want)) << want << "\n" << x;
  EXPECT_FALSE(has(x, "OtherZone\" Efficiency=\"LED\" Multi"));  // 多灯分散 is the main rooms' only
  EXPECT_FALSE(has(x, "RoomAirConditioningCooling Zone=\"Other\""));  // その他の居室 none
  EXPECT_EQ(xml.body.rfind("<request><model>\n<House", 0), 0u);
  EXPECT_TRUE(has(xml.body, "</House>\n</model></request>"));
  EXPECT_EQ(xml.file.rfind("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<House", 0), 0u);
  EXPECT_FALSE(has(x, "LDK\"") && has(x, "寝室"));
  // none of anything: NotInstalled, no Hotwater, an empty Lighting, no Photovoltaic
  ok("set_energy_house", {{"items", {{"heating.ldk.kind", "none"}, {"heating.other.kind", "none"}, {"cooling.ldk.kind", "none"},
                                     {"hw.type", "none"}, {"light.main.kind", "none"}, {"light.other.kind", "none"},
                                     {"light.non.kind", "none"}, {"pv.use", "no"}}}});
  const std::string y = energyHouseXml(modeler.document()).house;
  EXPECT_TRUE(has(y, "<Heating Type=\"NotInstalled\"/>")) << y;
  EXPECT_TRUE(has(y, "<Cooling Type=\"NotInstalled\"/>"));
  EXPECT_FALSE(has(y, "<Hotwater"));
  EXPECT_TRUE(has(y, "<Lighting/>"));
  EXPECT_FALSE(has(y, "<Photovoltaic"));
  EXPECT_FALSE(has(y, "AnnualSolarLevel"));
  // no bath: two taps, no Insulation
  ok("set_energy_house", {{"items", {{"hw.type", "ElectricHeater"}, {"hw.install", "TapOnly"}}}});
  const std::string z = energyHouseXml(modeler.document()).house;
  EXPECT_FALSE(has(z, "BathShower")) << z;
  EXPECT_TRUE(has(z, "<Bath Function=\"BathReheating\"/>"));
}

// Refused as a whole: a key that is not a field, a value that is not a choice, a number out of range, taps' words.
TEST_F(EnergyHouseModel, InputsCheckedAndOneUndoStep) {
  const auto steps = modeler.history().undoCount();
  ok("set_energy_house", {{"items", {{"vent.type", "WallMount2or3"}, {"vent.frequency", "HalfPerHour"}}}});
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("vent.type"), "WallMount2or3");
  for (const json& bad : {json{{"vent.kind", "x"}}, json{{"vent.type", "Window"}}, json{{"vent.sfp", "abc"}}, json{{"vent.sfp", "9"}},
                          json{{"hw.tap.kitchen", "SavingA,SavingX"}}, json{{"vent.type", "DuctVentilation1"}, {"pv.use", "maybe"}}})
    EXPECT_FALSE(call("set_energy_house", {{"items", bad}}).value("ok", true)) << bad.dump();
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("vent.type"), "WallMount2or3");  // nothing changed
  EXPECT_EQ(modeler.history().undoCount(), steps + 1);
  ok("set_energy_house", {{"items", {{"vent.type", ""}}}});
  EXPECT_FALSE(energyHouseSpec(modeler.document()).count("vent.type"));
  ASSERT_TRUE(modeler.undo());
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("vent.type"), "WallMount2or3");
  // the project outline dialog's save keeps the spec
  ok("set_project_outline", {{"items", {{"client", "架空の建築主"}}}});
  EXPECT_EQ(energyHouseSpec(modeler.document()).at("vent.type"), "WallMount2or3");
}

// The answer read (made up in the spec's shape), the errors in words, the record in the outline and on stage 9.
TEST_F(EnergyHouseModel, TheAnswerAndTheRecord) {
  HouseWebResult r = parseHouseWebResult(200, kAnswer, "");
  ASSERT_TRUE(r.ok) << r.error;
  EXPECT_DOUBLE_EQ(*r.number("BEI_gn_du"), 0.85);
  EXPECT_EQ(r.text("STATUS_gn_p"), "達成");
  EXPECT_DOUBLE_EQ(*r.number("E_T_gn_du_GJ_WO"), 28.9);
  EXPECT_EQ(r.text("ProgramVersion"), "3.11.0");
  EXPECT_EQ(r.text("E_S_sell"), "");
  const HouseWebResult bad = parseHouseWebResult(
      400, "<response><error><Message>「床面積／主たる居室」の値は小さすぎます。(最小値:1.00)</Message></error></response>", "");
  EXPECT_FALSE(bad.ok);
  EXPECT_TRUE(has(bad.error, "「床面積／主たる居室」の値は小さすぎます")) << bad.error;
  EXPECT_TRUE(has(bad.error, "XML を書き出す"));
  EXPECT_TRUE(has(parseHouseWebResult(0, "", "timeout").error, "届きませんでした（timeout）"));
  EXPECT_FALSE(parseHouseWebResult(200, "<response><E_H>1</E_H></response>", "").ok);
  // kept: the outline line, stage 9, the AI's last_result; old when the inputs change; 非達成 is 要確認
  ok("set_energy_house", {{"items", everything()}});
  envelopeSent();
  ASSERT_TRUE(recordHouseWebResult(modeler, energyHouseXml(modeler.document()), r, "2026-12-04T09:10:00", kHouseEvalUrl));
  const auto outline = projectOutline(modeler.document());
  ASSERT_TRUE(outline.count("energy_house_result"));
  EXPECT_EQ(outline.at("energy_house_result"), "一次エネ BEI 0.85（達成）・設計 28.9／基準 34.4 GJ（その他を除く）／Ver.3.11.0／2026-12-04 09:10");
  EXPECT_EQ(stage9()["国の Web プログラム（一次エネ）"]["state"], "結果あり");
  json info = ok("energy_house_info", {{"xml", false}});
  EXPECT_TRUE(info["last_result"]["current"].get<bool>());
  EXPECT_EQ(info["last_result"]["values"]["BEI_gn_du"], "0.85");
  bool line = false;
  for (const auto& row : scheduleTable(modeler.document(), 10).rows) line = line || (row[0] == "省エネ計算の結果（一次エネ）" && has(row[1], "BEI 0.85"));
  EXPECT_TRUE(line);
  ok("set_energy_house", {{"items", {{"light.main.kind", "HighEfficiency"}}}});
  EXPECT_EQ(stage9()["国の Web プログラム（一次エネ）"]["state"], "古い結果");
  r.values["STATUS_gn_p"] = "非達成";
  ASSERT_TRUE(recordHouseWebResult(modeler, energyHouseXml(modeler.document()), r, "2026-12-04T09:20:00", kHouseEvalUrl));
  EXPECT_EQ(stage9()["国の Web プログラム（一次エネ）"]["state"], "要確認");
  // the file
  const std::string path = ::testing::TempDir() + "/house_energy5.xml";
  EXPECT_TRUE(ok("export_house_xml", {{"replace", true}, {"path", path}})["complete"].get<bool>());
  std::ifstream file(path, std::ios::binary);
  std::stringstream text;
  text << file.rdbuf();
  EXPECT_EQ(text.str(), energyHouseXml(modeler.document()).file);
  // 仕様基準: no row
  ok("set_energy_route", {{"route", "spec"}, {"region", 6}, {"source", "架空の案内"}});
  EXPECT_FALSE(stage9().count("国の Web プログラム（一次エネ）"));
}

TEST_F(EnergyHouseModel, TheCommandsAsTheAiSeesThem) {
  CommandApi withApp{modeler};
  for (CommandApi::Extension e : CommandApi::appCommandSpecs()) withApp.addExtension(std::move(e));
  std::map<std::string, json> by;
  for (const json& c : json::parse(withApp.schemaJson())) by[c["name"]] = c;
  EXPECT_EQ(by["energy_house_info"]["effect"], "read");
  EXPECT_EQ(by["set_energy_house"]["effect"], "model_write");
  EXPECT_EQ(by["set_energy_house"]["read_back"], "energy_house_info");
  EXPECT_EQ(by["export_house_xml"]["effect"], "external_io");
  EXPECT_EQ(by["send_house_xml"]["effect"], "model_write");
  EXPECT_EQ(by["send_house_xml"]["read_back"], "energy_house_info");
  // every choice field's values are what the AI is told
  const json info = ok("energy_house_info");
  for (const json& f : info["fields"])
    if (f["kind"] == "choice") EXPECT_FALSE(f["choices"].empty()) << f["key"];
}
