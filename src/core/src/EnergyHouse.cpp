// docs/lanes/energy5.md (A3-2 段3 の続き): the 一次エネ (住宅版) equipment, XML, API answer and record. See EnergyHouse.h.
//
// The elements, attributes and values: エネルギー消費性能計算プログラム（住宅版）XML フォーマット仕様書 Ver.3.11.0
// (`https://house.lowenergy.mlit.go.jp/static/file/XML_energy_house_Ver.3.11.0.pdf`) §2.1 House, §2.2 Environment, §3.1
// Envelope, §3.2 Zones/Zone, §3.3 Heating, §3.5 RoomAirConditioningHeating, §3.6 FFHeating, §3.10 ElectricFloorHeating,
// §3.11 ElectricRoomHeaterWithThermalStorage, §3.14 OtherHeatingDevice, §3.17 Cooling, §3.19 RoomAirConditioningCooling,
// §3.20 OtherCoolingDevice, §4.1 Ventilation, §5.1 Hotwater, §5.2 WaterHeater, §5.9 Bath, §5.10 Pipe, §5.11 Tap, §6.1
// Lighting/LightingZone, §7.1 Photovoltaic, §7.2 PhotovoltaicPanel. docs/lanes/energy6.md §2 (the same document): §3.4
// ElectricHeatPumpCentralHeating, §3.7 PanelRadiator, §3.8 HotWaterFloorHeatingRadiator, §3.9 FanConvectorRadiator, §3.12
// HotwaterHeatSource, §3.13 FloorHeatingWithRAC, §3.16 PelletStove, §3.18 ElectricHeatPumpCentralCooling, §5.3
// ElectricHeatPumpParameters, §5.4 HybridParameters, §5.5-5.8 SolarWaterHeater, §7.3-7.4 CogenerationUnit, §8.1-8.2
// AirBasedSolarSystem. Which goes with which: the input guide (house.lowenergy.mlit.go.jp/dictionary). The answer: API 仕様書 Ver.3.11.0 §3.1.
#include "sbr/doc/EnergyHouse.h"

#include <algorithm>
#include <set>
#include <sstream>
#include <nlohmann/json.hpp>

#include "EnergyWebText.h"
#include "sbr/doc/EnergyHouseCandidates.h"
#include "sbr/doc/EnergyHouseHistory.h"
#include "sbr/doc/EnergyWeb.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {

using json = nlohmann::json;

namespace {

using namespace web_text;

using Choices = std::vector<std::pair<std::string, std::string>>;

const Choices kWind = {{"0", "利用しない"}, {"5", "利用する（5 回/h 相当以上）"}, {"20", "利用する（20 回/h 相当以上）"}};
const Choices kYesNo = {{"yes", "あり"}, {"no", "なし"}};
const Choices kHeatingKinds = {{"none", "設置しない"},
                               {"room_ac", "ルームエアコンディショナー"},
                               {"ff", "FF 暖房機"},
                               {"electric_floor", "電気ヒーター床暖房"},
                               {"electric_storage", "電気蓄熱暖房器"},
                               {"panel", "パネルラジエーター（温水暖房）"},
                               {"hotwater_floor", "温水床暖房"},
                               {"fan_convector", "ファンコンベクター（温水暖房）"},
                               {"floor_rac", "ルームエアコンディショナー付温水床暖房機"},
                               {"pellet", "ペレットストーブ"},
                               {"other", "その他の暖房設備機器"}};
const Choices kCoolingKinds = {{"none", "設置しない"}, {"room_ac", "ルームエアコンディショナー"}, {"other", "その他の冷房設備機器"}};
const Choices kRacEfficiency = {{"I", "区分（い）"}, {"RO", "区分（ろ）"}, {"HA", "区分（は）"}};
const Choices kUseNotUse = {{"yes", "設置する"}, {"no", "設置しない"}};
const Choices kEvaluate = {{"Evaluate", "評価する"}, {"NotEvaluate", "評価しない"}};
const Choices kPipeInsulation = {{"Insulated", "断熱配管を採用する"}, {"Normal", "採用しない"}};
const Choices kUnderFloor = {{"Insulated", "断熱区画内"}, {"None", "断熱区画外"}};

using Words = std::vector<std::string>;
bool one(const std::string& value, const Words& of) { return std::find(of.begin(), of.end(), value) != of.end(); }
const Words kHotWaterRadiators = {"panel", "hotwater_floor", "fan_convector"};
const Words kFloorHeating = {"electric_floor", "hotwater_floor", "floor_rac"};
const Words kGasOil = {"GasClassic", "GasLatentHeatRecovery", "OilClassic", "OilLatentHeatRecovery"};
const Words kIntegratedGasOil = {"IntegratedGasClassic", "IntegratedGasLatentHeatRecovery", "IntegratedOil", "IntegratedOilLatentHeatRecovery"};
const Words kHybrids = {"Hybrid", "Hybrid_Gas", "Hybrid_Gas_TankLess", "Hybrid_Hybrid", "Gas_Hybrid"};
bool integrated(const std::string& type) {  // 給湯・温水暖房一体型
  return one(type, kIntegratedGasOil) || type == "IntegratedElectricHeater" || (one(type, kHybrids) && type != "Hybrid");
}

// The number attributes of the elements that take a product's values one by one (the specification's tables, in order).
struct HouseParameter {
  std::string attribute, label, unit;
  int digits = 0;
};
const std::vector<HouseParameter>& parametersOf(const std::string& group) {
  static const std::map<std::string, std::vector<HouseParameter>> all = {
      {"hw.hp.",  // §5.3.2
       {{"P_HP_imd_std_test", "中間期加熱条件のヒートポンプの消費電力", "kW", 3},
        {"P_HP_sum_std_test", "夏期加熱条件のヒートポンプの消費電力", "kW", 3},
        {"P_HP_win_std_test", "冬期加熱条件のヒートポンプの消費電力", "kW", 3},
        {"q_HP_imd_std_test", "中間期標準加熱条件の加熱能力", "kW", 2},
        {"q_HP_sum_std_test", "夏期標準加熱条件の加熱能力", "kW", 2},
        {"q_HP_win_std_test", "冬期標準加熱条件の加熱能力", "kW", 2},
        {"e_HP_def_high_test", "着霜期高温加熱条件の効率（除霜運転を含む）", "", 2},
        {"e_HP_frst_high_test", "着霜期高温加熱条件の効率（除霜運転を除く）", "", 2},
        {"theta_bw_frst_high_test", "着霜期高温加熱条件の沸き上げ温度", "℃", 1},
        {"theta_bw_imd_std_test", "中間期標準加熱条件の沸き上げ温度", "℃", 1},
        {"theta_bw_sum_std_test", "夏期標準加熱条件の沸き上げ温度", "℃", 1},
        {"theta_bw_win_std_test", "冬期標準加熱条件の沸き上げ温度", "℃", 1},
        {"A_p", "消費電力を求める回帰式の傾き", "kW/K", 4},
        {"B_p", "消費電力を求める回帰式の切片", "kW", 4},
        {"P_aux_HP_on_test", "ヒートポンプ運転時の補機の消費電力", "W", 0},
        {"P_aux_HP_off_test", "ヒートポンプ停止時の補機の消費電力", "W", 0},
        {"Q_loss_test", "冬期給湯保温モード条件の貯湯熱損失量", "MJ/d", 1},
        {"R_tnk_test", "貯湯タンク総括熱抵抗", "K/W", 2},
        {"theta_hat_bw_win_cm_test_first", "ファーストモードの冬期の沸き上げ温度", "℃", 0},
        {"theta_hat_bw_win_cm_test_second", "セカンドモードの冬期の沸き上げ温度", "℃", 0}}},
      {"hw.hybrid.",  // §5.4.2
       {{"a_HP", "ヒートポンプ加熱量の式の係数 1", "", 4},
        {"b_HP", "ヒートポンプ加熱量の式の係数 2", "", 4},
        {"a_TU", "貯湯ユニット消費電力量の式の係数 1", "", 4},
        {"b_TU", "貯湯ユニット消費電力量の式の係数 2", "", 4},
        {"e_HPstd_m7", "ヒートポンプ基準加熱効率（外気 -7℃）", "", 4},
        {"e_HPstd_2", "ヒートポンプ基準加熱効率（外気 2℃）", "", 4},
        {"e_HPstd_7", "ヒートポンプ基準加熱効率（外気 7℃）", "", 4},
        {"e_HPstd_25", "ヒートポンプ基準加熱効率（外気 25℃）", "", 4},
        {"Q_HP_max", "最大ヒートポンプ加熱量", "MJ/d", 4},
        {"eta_loss_TU", "年平均貯湯槽熱損失率", "", 4},
        {"theta_ex_min_HP", "ヒートポンプ運転下限外気温", "℃", 4},
        {"e_BB_jis", "補助熱源機の給湯モード熱効率（JIS）", "", 3},
        {"R_day", "ヒートポンプ昼間沸上率", "", 4}}},
      {"shw.open.",  // §5.6.2
       {{"b_0", "集熱部効率係数 b0", "", 2},
        {"b_1", "集熱部損失係数 b1", "W/(m²・K)", 2},
        {"g_htm", "循環流量係数", "(kg/h)/(W/m²)", 3},
        {"eta_r_tank", "有効出湯効率", "%", 1},
        {"UA_tank", "熱損失係数", "W/K", 2}}},
      {"shw.enclosed.",  // §5.7.2
       {{"b_0", "集熱部効率係数 b0", "", 2},
        {"b_1", "集熱部損失係数 b1", "W/(m²・K)", 2},
        {"g_htm", "循環流量係数", "(kg/h)/(W/m²)", 3},
        {"UA_hx", "熱交換器伝熱係数", "W/K", 0},
        {"eta_r_tank", "有効出湯効率", "%", 1},
        {"UA_tank", "熱損失係数", "W/K", 2}}},
      {"shw.system.",  // §5.8.2
       {{"b_0", "集熱部効率係数 b0", "", 2},
        {"b_1", "集熱部損失係数 b1", "W/(m²・K)", 2},
        {"G_s_htm", "基準循環流量", "kg/h", 0},
        {"c_p_htm", "熱媒の定圧比熱", "kJ/(kg・K)", 2},
        {"UA_stp", "集熱配管の線熱通過率", "W/(m・K)", 3},
        {"UA_hx", "熱交換器伝熱係数", "W/K", 0},
        {"P_pump_hc", "循環ポンプ連続運転時電力", "W", 1},
        {"P_pump_non_hc", "循環ポンプ集熱判定時電力", "W", 1},
        {"eta_r_tank", "有効出湯効率", "%", 1},
        {"UA_tank", "蓄熱槽熱損失係数", "W/K", 2}}},
      {"cg.p.",  // §7.4.2 (the attributes' spelling is the table's)
       {{"PUVirtualGenCoeff_a_PU", "仮想発電量 係数 a_PU", "", 4},
        {"PUVirtualGenCoeff_a_DHW", "仮想発電量 係数 a_DHW", "", 4},
        {"PUVirtualGenCoeff_a_HWH", "仮想発電量 係数 a_HWH", "", 4},
        {"PUVirtualGenCoeff_b", "仮想発電量 係数 b", "", 4},
        {"PUVirtualGenCoeff_c", "仮想発電量 係数 c", "", 4},
        {"PUVirtualFuelCoeff_a_DHW", "仮想ガス消費量 係数 a_DHW", "", 4},
        {"PUVirtualFuelCoeff_a_HWH", "仮想ガス消費量 係数 a_HWH", "", 4},
        {"PUVirtualExhaustHeatCoeff_a_DHW", "仮想排熱量上限比 係数 a_DHW", "", 4},
        {"PUVirtualExhaustHeatCoeff_a_HWH", "仮想排熱量上限比 係数 a_HWH", "", 4},
        {"PUVirtualExhaustHeatCoeff_b", "仮想排熱量上限比 係数 b", "", 4},
        {"PUGenEfficiencyCoeff_a_PU", "発電効率 係数 a_PU", "", 6},
        {"PUGenEfficiencyCoeff_a_DHW", "発電効率 係数 a_DHW", "", 6},
        {"PUGenEfficiencyCoeff_a_HWH", "発電効率 係数 a_HWH", "", 6},
        {"PUGenEfficiencyCoeff_b", "発電効率 係数 b", "", 4},
        {"PUGenEfficiencyCoeff_max", "発電効率 上限値", "", 4},
        {"PUGenEfficiencyCoeff_min", "発電効率 下限値", "", 4},
        {"PUExhaustHeatEfficnecyCoeff_a_PU", "排熱効率 係数 a_PU", "", 6},
        {"PUExhaustHeatEfficnecyCoeff_a_DHW", "排熱効率 係数 a_DHW", "", 6},
        {"PUExhaustHeatEfficnecyCoeff_a_HWH", "排熱効率 係数 a_HWH", "", 6},
        {"PUExhaustHeatEfficnecyCoeff_b", "排熱効率 係数 b", "", 4},
        {"PUExhaustHeatEfficnecyCoeff_max", "排熱効率 上限値", "", 4},
        {"PUExhaustHeatEfficnecyCoeff_min", "排熱効率 下限値", "", 4},
        {"PUHotwaterExhaustHeatUsingRate", "給湯排熱利用率", "", 4},
        {"PUHotwaterHeatingExhaustHeatUsingRate", "温水暖房排熱利用率", "", 4},
        {"TankUnitHotwaterAuxPower", "給湯タンクユニットの補機消費電力", "W", 1},
        {"TankUnitHotwaterHeatingAuxPower", "温水暖房タンクユニットの補機消費電力", "W", 1},
        {"RatedPower", "定格発電出力", "W", 0}}}};
  static const std::vector<HouseParameter> none;
  const auto it = all.find(group);
  return it == all.end() ? none : it->second;
}
void addParameters(std::vector<HouseField>& f, const char* section, const std::string& group, const std::string& name) {
  for (const HouseParameter& p : parametersOf(group))
    f.push_back({group + p.attribute, section, name + "：" + p.label, "number", {}, p.unit,
                 "仕様書の " + p.attribute + "（小数点以下 " + std::to_string(p.digits) + " 桁まで）", -100000, 100000});
}
// What the table says is not needed for SOFC, and what its SOFC example leaves out: written only when given.
bool leftOutForSofc(const std::string& attribute) {
  return one(attribute, {"PUVirtualFuelCoeff_a_DHW", "PUVirtualFuelCoeff_a_HWH", "PUVirtualExhaustHeatCoeff_a_DHW",
                         "PUVirtualExhaustHeatCoeff_a_HWH", "PUVirtualExhaustHeatCoeff_b", "PUHotwaterHeatingExhaustHeatUsingRate",
                         "TankUnitHotwaterHeatingAuxPower"});
}

// §3.4 / §3.18: the central air conditioner, for heating or for cooling
void addCentral(std::vector<HouseField>& f, const std::string& use, const char* section, const char* word) {
  const std::string p = use + ".central.", l = "セントラル空調機：";
  f.push_back({p + "vav", section, l + "VAV 方式", "choice", {{"Installed", "採用する"}, {"NotInstalled", "採用しない"}}});
  f.push_back({p + "duct", section, l + "ダクトが通過する空間", "choice",
               {{"AllInsulatedCompartment", "全て断熱区画内である"}, {"NotAllInsulatedCompartment", "全てもしくは一部が断熱区画外である"}}});
  f.push_back({p + "ventilation", section, l + "全般換気機能", "choice", {{"Installed", "あり"}, {"NotInstalled", "なし"}}});
  f.push_back({p + "spec", section, l + "機器の仕様", "choice",
               {{"NotInput", "入力しない（規定値）"}, {"InputRatedOnly", "定格能力試験の値を入力する"}, {"InputRatedAndMiddle", "定格と中間能力試験の値を入力する"}}});
  for (const auto& [code, name] : {std::pair<std::string, std::string>{"rated_", "定格"}, {"middle_", "中間"}}) {
    const std::string n = l + name + word;
    f.push_back({p + code + "power", section, n + "能力試験の消費電力", "number", {}, "W", "整数", 100, 15000});
    f.push_back({p + code + "capacity", section, n + "能力", "number", {}, "W", "整数", 1000, 30000});
    f.push_back({p + code + "air", section, n + "能力試験の風量", "number", {}, "m³/h", "", 100, 10000});
    f.push_back({p + code + "fan", section, n + "能力試験の室内側送風機の消費電力", "number", {}, "W", "整数", 100, 15000});
  }
  f.push_back({p + "design_air_input", section, l + "設計風量", "choice", {{"NotInput", "入力しない（規定値）"}, {"Input", "入力する"}}});
  f.push_back({p + "design_air", section, l + "設計風量の値", "number", {}, "m³/h", "", 100, 10000});
}

const Choices kCompressor = {{"Single", "小能力時高効率型コンプレッサーを搭載しない"}, {"Variable", "小能力時高効率型コンプレッサーを搭載する"}};

void addZoneDevice(std::vector<HouseField>& f, const std::string& use, const char* section, const std::string& zone,
                   const char* zoneLabel) {
  const std::string p = use + "." + zone + ".";
  const bool heating = use == "heating";
  f.push_back({p + "kind", section, std::string(zoneLabel) + "：機器", "choice", heating ? kHeatingKinds : kCoolingKinds});
  f.push_back({p + "rac_efficiency", section, std::string(zoneLabel) + "：エアコンのエネルギー消費効率の区分", "choice", kRacEfficiency, "",
               "空なら入力しない（規定値）"});
  f.push_back({p + "compressor", section, std::string(zoneLabel) + "：エアコンのコンプレッサー", "choice", kCompressor});
  if (heating) {
    f.push_back({p + "ff_efficiency", section, std::string(zoneLabel) + "：FF 暖房機の効率", "number", {}, "%", "空なら入力しない", 0, 100});
    f.push_back({p + "area_rate", section, std::string(zoneLabel) + "：床暖房の敷設率", "number", {}, "%", "空なら入力しない", 0, 100});
    f.push_back({p + "upward_rate", section, std::string(zoneLabel) + "：床暖房の上面放熱率", "number", {}, "%", "1〜100 の整数。温水床暖房では要る（床の断熱から求める。国の簡易計算ツール）", 1, 100});
  }
  if (heating) {
    if (zone == "ldk") {
      f.push_back({p + "open_space", section, std::string(zoneLabel) + "：仮想床（吹抜け）を除いた敷設率", "choice",
                   {{"NotInput", "入力しない"}, {"Input", "入力する"}}, "", "空なら入力しない"});
      f.push_back({p + "area_rate_net", section, std::string(zoneLabel) + "：仮想床を除いた敷設率の値", "number", {}, "%", "", 0, 100});
    }
    f.push_back({p + "floor_low_power", section, std::string(zoneLabel) + "：電気ヒーター床暖房の低出力モード", "choice", kEvaluate, "", "空なら評価しない"});
    f.push_back({p + "floor_pipe", section, std::string(zoneLabel) + "：エアコン付温水床暖房機の配管", "choice", kPipeInsulation});
    f.push_back({p + "pellet_capacity", section, std::string(zoneLabel) + "：ペレットストーブの熱出力", "number", {}, "kW",
                 "JFSA/PSJ-01 の試験の値。無ければ規定値 12.5", 0.1, 100});
    f.push_back({p + "pellet_efficiency", section, std::string(zoneLabel) + "：ペレットストーブの熱効率", "number", {}, "%",
                 "JFSA/PSJ-01 の試験の値。無ければ規定値 63.7", 0.1, 100});
    f.push_back({p + "pellet_ignition", section, std::string(zoneLabel) + "：ペレットストーブの点火時消費電力量", "number", {}, "Wh",
                 "整数。無ければ規定値 155", 1, 1000});
    f.push_back({p + "pellet_steady", section, std::string(zoneLabel) + "：ペレットストーブの定常時消費電力", "number", {}, "W",
                 "整数。無ければ規定値 134", 1, 1000});
  }
  f.push_back({p + "name", section, std::string(zoneLabel) + "：その他の機器の名前", "text"});
}

std::vector<HouseField> makeFields() {
  std::vector<HouseField> f;
  const char* basic = "基本・外皮";
  f.push_back({"zone.ldk.wind", basic, "通風の利用（主たる居室）", "choice", kWind});
  f.push_back({"zone.other.wind", basic, "通風の利用（その他の居室）", "choice", kWind});
  f.push_back({"envelope.method", basic, "外皮性能の評価方法", "choice",
               {{"Real", "外皮面積を用いて評価（外皮の Web プログラムの結果を写す）"}, {"SpecStandard", "仕様基準により評価"},
                {"IndcSpecStandard", "誘導仕様基準により評価（住戸全体）"}}});
  f.push_back({"envelope.heat_storage", basic, "蓄熱の利用", "choice", {{"HeatStorage", "利用する"}, {"None", "利用しない"}}, "", "空なら利用しない"});
  f.push_back({"envelope.underfloor", basic, "床下換気システム（床下を経由して外気を入れる）", "choice", {{"AlwaysOn", "通年利用する"}, {"None", "利用しない"}}, "",
               "空なら利用しない"});
  f.push_back({"envelope.underfloor_rate", basic, "外気が経由する床下の面積の割合", "number", {}, "%", "整数", 1, 100});
  f.push_back({"envelope.underfloor_insulation", basic, "床下空間の断熱", "choice", kUnderFloor});
  f.push_back({"pv.solar_level", basic, "年間の日射地域区分（太陽光・太陽熱給湯の時）", "choice",
               {{"A1", "A1（特に少ない）"}, {"A2", "A2（少ない）"}, {"A3", "A3（中程度）"}, {"A4", "A4（多い）"}, {"A5", "A5（特に多い）"}}});
  f.push_back({"heating.method", "暖房", "暖房方式", "choice",
               {{"Individual", "居室のみを暖房する（設置しない時も）"}, {"Central", "住戸全体を暖房する（ダクト式セントラル空調機）"}}, "", "空なら居室のみ"});
  addCentral(f, "heating", "暖房", "暖房");
  addZoneDevice(f, "heating", "暖房", "ldk", "主たる居室");
  addZoneDevice(f, "heating", "暖房", "other", "その他の居室");
  f.push_back({"heating.source.type", "暖房", "温水暖房：熱源機", "choice",
               {{"GasLatentHeatRecovery", "ガス潜熱回収型温水暖房機"},
                {"GasClassic", "ガス従来型温水暖房機"},
                {"OilLatentHeatRecovery", "石油潜熱回収型温水暖房機"},
                {"OilClassic", "石油従来型温水暖房機"},
                {"ElectricHeatPump", "電気ヒートポンプ式温水暖房機（フロン系冷媒）"},
                {"ElectricHeater", "電気ヒーター式温水暖房機"},
                {"GeothermalHeatPump", "地中熱ヒートポンプ温水暖房機"},
                {"Integrated", "給湯・温水暖房一体型熱源機（給湯の欄で選ぶ）"},
                {"Cogeneration", "コージェネレーション"},
                {"Other", "その他の温水暖房機"},
                {"NotUsed", "設置しない"}}});
  f.push_back({"heating.source.efficiency", "暖房", "温水暖房：定格能力におけるエネルギー消費効率", "number", {}, "%", "空なら入力しない（規定値）", 0.1, 200});
  f.push_back({"heating.source.exchanger", "暖房", "温水暖房：地中熱交換器タイプ", "choice",
               {{"Type1", "タイプ 1"}, {"Type2", "タイプ 2"}, {"Type3", "タイプ 3"}, {"Type4", "タイプ 4"}, {"Type5", "タイプ 5"}}, "", "空なら入力しない"});
  f.push_back({"heating.source.pipe", "暖房", "温水暖房：配管の断熱", "choice", kPipeInsulation});
  f.push_back({"heating.source.pipe_space", "暖房", "温水暖房：配管が通過する空間", "choice",
               {{"AllInsulatedCompartment", "全て断熱区画内である"}, {"NotAllInsulatedCompartment", "全てもしくは一部が断熱区画外である"}}, "",
               "空なら入力しない"});
  f.push_back({"heating.source.low_power", "暖房", "温水暖房：低出力モード", "choice", kEvaluate, "", "空なら評価しない"});
  f.push_back({"cooling.method", "冷房", "冷房方式", "choice",
               {{"Individual", "居室のみを冷房する（設置しない時も）"}, {"Central", "住戸全体を冷房する（ダクト式セントラル空調機）"}}, "", "空なら居室のみ"});
  addCentral(f, "cooling", "冷房", "冷房");
  addZoneDevice(f, "cooling", "冷房", "ldk", "主たる居室");
  addZoneDevice(f, "cooling", "冷房", "other", "その他の居室");
  const char* vent = "換気";
  f.push_back({"vent.type", vent, "換気設備の方式", "choice",
               {{"DuctVentilation1", "ダクト式第一種換気設備"},
                {"DuctVentilation2or3", "ダクト式第二種又は第三種換気設備"},
                {"WallMount1", "壁付け式第一種換気設備"},
                {"WallMount2or3", "壁付け式第二種又は第三種換気設備"}}});
  f.push_back({"vent.sfp", vent, "比消費電力", "number", {}, "W/(m³/h)", "空なら省エネ手法か、入力しない（規定値）", 0, 5});
  f.push_back({"vent.saving", vent, "省エネ手法（ダクト式、比消費電力を入れない時）", "choice",
               {{"ThickDuctOnly", "径の太いダクトを使用する"}, {"ThickDuctAndDCMotor", "径の太いダクトと DC モーター"}}, "", "空なら採用しない"});
  f.push_back({"vent.frequency", vent, "換気回数", "choice",
               {{"HalfPerHour", "0.5 回/h"}, {"ZeroPointSavenPerHour", "0.7 回/h"}, {"Zero", "0.0 回/h"}}});
  f.push_back({"vent.heat_exchanger", vent, "熱交換型換気設備", "choice", {{"HeatExchanger", "採用する"}, {"None", "採用しない"}}});
  f.push_back({"vent.hx_efficiency", vent, "温度交換効率", "number", {}, "%", "整数", 1, 100});
  f.push_back({"vent.hx_bal", vent, "温度交換効率の補正係数（給気と排気の比率）", "number", {}, "", "空なら入力しない", 0, 1});
  f.push_back({"vent.hx_leak", vent, "温度交換効率の補正係数（排気過多時の漏気）", "number", {}, "", "空なら入力しない。入れるなら上の係数も要る", 0, 1});
  f.push_back({"vent.efficiency", vent, "有効換気量率（第一種）", "number", {}, "", "空なら入力しない", 0, 1});
  const char* hw = "給湯";
  f.push_back({"hw.type", hw, "給湯熱源機", "choice",
               {{"none", "給湯設備がない"},
                {"GasClassic", "ガス従来型給湯機"},
                {"GasLatentHeatRecovery", "ガス潜熱回収型給湯機"},
                {"OilClassic", "石油従来型給湯機"},
                {"OilLatentHeatRecovery", "石油潜熱回収型給湯機"},
                {"ElectricHeater", "電気ヒーター給湯器"},
                {"ElectricHeatPump", "電気ヒートポンプ給湯機（CO2・R32、太陽熱なし）"},
                {"Hybrid", "電気ヒートポンプ・ガス併用型給湯機（給湯専用）"},
                {"IntegratedGasLatentHeatRecovery", "一体型：ガス潜熱回収型給湯温水暖房機"},
                {"IntegratedGasClassic", "一体型：ガス従来型給湯温水暖房機"},
                {"IntegratedOilLatentHeatRecovery", "一体型：石油潜熱回収型給湯温水暖房機"},
                {"IntegratedOil", "一体型：石油従来型給湯温水暖房機"},
                {"IntegratedElectricHeater", "一体型：電気ヒーター給湯温水暖房機"},
                {"Hybrid_Hybrid", "一体型：併用型（暖房＝ヒートポンプ・ガス、給湯＝ヒートポンプ・ガス）"},
                {"Gas_Hybrid", "一体型：併用型（暖房＝ガス、給湯＝ヒートポンプ・ガス）"},
                {"Hybrid_Gas", "一体型：併用型（暖房＝ヒートポンプ・ガス、給湯＝ガス、貯湯タンクあり）"},
                {"Hybrid_Gas_TankLess", "一体型：併用型（暖房＝ヒートポンプ・ガス、給湯＝ガス、貯湯タンクなし）"},
                {"Cogeneration", "コージェネレーションを使用する"},
                {"Other", "その他の給湯設備機器"},
                {"NotUsed", "給湯設備機器を設置しない（配管・水栓はある）"}}});
  f.push_back({"hw.install", hw, "給湯設備・浴室等の有無", "choice", {{"TapAndBath", "浴室等がある"}, {"TapOnly", "浴室等がない"}}});
  f.push_back({"hw.efficiency_type", hw, "効率の種類（ガス・石油）", "choice", {{"Mode", "モード熱効率"}, {"Other", "熱効率・JIS 効率・エネルギー消費効率"}}});
  f.push_back({"hw.jis_efficiency", hw, "効率（ガス・石油は %、電気ヒートポンプは JIS C 9220 の値）", "number", {}, "", "", 0, 200});
  f.push_back({"hw.heating_efficiency", hw, "一体型の暖房部の効率", "number", {}, "%", "カタログの暖房部の熱効率", 0.1, 200});
  f.push_back({"hw.hp_spec", hw, "電気ヒートポンプの指定", "choice",
               {{"Jis", "品番を指定しない（JIS 効率を入力する）"}, {"Number", "品番を指定する"}, {"Parameters", "品番を指定しない（パラメータを入力する）"}}, "",
               "空なら JIS 効率。届出に使う時は JIS 効率か品番（入力の手引き）"});
  f.push_back({"hw.hybrid_spec", hw, "併用型の指定", "choice",
               {{"Refrigerant", "品番を指定しない（冷媒の種類で選ぶ）"}, {"Number", "品番を指定する"}, {"Parameters", "パラメータを入力する（給湯専用だけ）"}}, "",
               "空なら冷媒の種類で選ぶ"});
  f.push_back({"hw.refrigerant", hw, "併用型の冷媒", "choice", {{"HFC", "フロン系冷媒"}, {"Propane", "プロパン系冷媒"}}});
  f.push_back({"hw.tank_capacity", hw, "併用型のタンクユニット容量", "choice", {{"Small", "小（95 L 未満）"}, {"Large", "大（95 L 以上）"}}});
  f.push_back({"hw.hybrid_class", hw, "併用型給湯温水暖房機の区分", "choice", {{"Small", "区分 1"}, {"Large", "区分 2"}}});
  f.push_back({"hw.tank_place", hw, "タンクユニットの設置場所", "choice", {{"Inside", "屋内"}, {"Outside", "屋外"}}});
  f.push_back({"hw.system_number", hw, "品番：システム", "text"});
  f.push_back({"hw.heat_pump_unit", hw, "品番：ヒートポンプユニット", "text"});
  f.push_back({"hw.tank_unit", hw, "品番：貯湯ユニット", "text"});
  f.push_back({"hw.backup_boiler", hw, "品番：補助熱源機", "text"});
  f.push_back({"hw.daytime_heating", hw, "昼間沸上げ（電気ヒートポンプ）", "choice", {{"Evaluate", "評価する"}, {"NotEvaluate", "評価しない・昼間沸上げ形でない"}}});
  f.push_back({"hw.daytime_spec", hw, "昼間沸上げの仕様の入力", "choice", {{"NotInput", "入力しない"}, {"Input", "入力する"}}, "", "空なら入力しない"});
  f.push_back({"hw.daytime_control", hw, "昼間沸上げ時間帯の制御", "choice",
               {{"StartTimeControl", "開始時刻制御"}, {"CenterTimeControl", "中心時刻制御"}, {"EndTimeControl", "終了時刻制御"}}});
  f.push_back({"hw.daytime_rate", hw, "昼間消費電力量比率", "number", {}, "%", "整数", 0, 100});
  f.push_back({"hw.name", hw, "その他の給湯機の名前", "text"});
  f.push_back({"hw.bath_function", hw, "ふろ機能", "choice",
               {{"SingleFunction", "給湯単機能"}, {"BathNoReheating", "ふろ給湯器（追い焚きなし）"}, {"BathReheating", "ふろ給湯器（追い焚きあり）"}}});
  f.push_back({"hw.bath_insulation", hw, "浴槽の保温措置", "choice", {{"HighInsulation", "高断熱浴槽を使用する"}, {"Normal", "使用しない"}}});
  f.push_back({"hw.pipe", hw, "配管方式", "choice", {{"Branch", "先分岐方式"}, {"Header", "ヘッダー方式"}}});
  f.push_back({"hw.pipe_saving", hw, "ヘッダー分岐後の配管径", "choice", {{"Saving", "すべて 13A 以下"}, {"Normal", "いずれかが 13A より大きい"}}});
  const Choices taps = {{"TwoValve", "2 バルブ水栓・節湯の機能なし"}, {"SavingA", "手元止水機能"}, {"SavingB", "小流量吐水機能"}, {"SavingC", "水優先吐水機能"}};
  f.push_back({"hw.tap.bath_shower", hw, "浴室シャワー水栓", "multi", taps});
  f.push_back({"hw.tap.kitchen", hw, "台所水栓", "multi", taps});
  f.push_back({"hw.tap.wash_bowl", hw, "洗面水栓", "multi", taps});
  addParameters(f, hw, "hw.hp.", "ヒートポンプ");
  addParameters(f, hw, "hw.hybrid.", "併用型");
  const char* light = "照明";
  const Choices lamps = {{"none", "設置しない"}, {"LED", "すべて LED"}, {"HighEfficiency", "すべて白熱灯以外"}, {"LowEfficiency", "白熱灯がある"}};
  f.push_back({"light.main.kind", light, "主たる居室：照明器具", "choice", lamps});
  f.push_back({"light.main.multi", light, "主たる居室：多灯分散照明方式", "choice", {{"Multi", "採用する"}, {"Single", "採用しない"}}});
  f.push_back({"light.main.dimming", light, "主たる居室：調光が可能な制御", "choice", {{"Dimming", "採用する"}, {"None", "採用しない"}}});
  f.push_back({"light.other.kind", light, "その他の居室：照明器具", "choice", lamps});
  f.push_back({"light.other.dimming", light, "その他の居室：調光が可能な制御", "choice", {{"Dimming", "採用する"}, {"None", "採用しない"}}});
  f.push_back({"light.non.kind", light, "非居室：照明器具", "choice", lamps});
  f.push_back({"light.non.sensor", light, "非居室：人感センサー", "choice", {{"Sensor", "採用する"}, {"None", "採用しない"}}});
  const char* pv = "太陽光";
  f.push_back({"pv.use", pv, "太陽光発電設備", "choice", kYesNo});
  f.push_back({"pv.evaluate", pv, "発電の評価", "choice", {{"Evaluate", "評価する"}, {"NotEvaluate", "評価しない（全量売電など）"}}, "", "空なら評価する"});
  f.push_back({"pv.pcs_efficiency", pv, "パワーコンディショナの定格負荷効率", "number", {}, "%", "空なら入力しない", 0, 100});
  const Choices directions = {{"EastWest15", "真南から東西へ 15 度未満"}, {"East45", "東へ 15〜45 度"}, {"East75", "東へ 45〜75 度"},
                              {"East105", "東へ 75〜105 度"}, {"East135", "東へ 105〜135 度"}, {"Est165", "東へ 135〜165 度"},
                              {"EastWest180", "東西へ 165 度以上（真北まで）"}, {"West165", "西へ 135〜165 度"}, {"West135", "西へ 105〜135 度"},
                              {"West105", "西へ 75〜105 度"}, {"West75", "西へ 45〜75 度"}, {"West45", "西へ 15〜45 度"}};
  Choices angles;
  for (int a = 0; a <= 90; a += 10) angles.push_back({std::to_string(a), std::to_string(a) + " 度"});
  for (int n = 1; n <= 4; ++n) {
    const std::string p = "pv." + std::to_string(n) + ".", l = "パネル " + std::to_string(n) + "：";
    f.push_back({p + "capacity", pv, l + "システム容量", "number", {}, "kW", n == 1 ? "" : "空ならこのパネルは無し", 0, 1000});
    f.push_back({p + "cell", pv, l + "太陽電池の種類", "choice", {{"Silicon", "結晶系"}, {"Other", "結晶系以外"}}});
    f.push_back({p + "setup", pv, l + "設置方式", "choice", {{"Frame", "架台設置形"}, {"RoofMount", "屋根置き形"}, {"Other", "その他"}}});
    f.push_back({p + "direction", pv, l + "設置方位角", "choice", directions});
    f.push_back({p + "angle", pv, l + "設置傾斜角", "choice", angles});
  }
  // §5.5 液体集熱式太陽熱利用給湯設備 (its 東 135〜165 is East165; the photovoltaic's and the air system's Est165)
  const char* shw = "太陽熱給湯";
  Choices solarDirections = directions;
  for (auto& [code, label] : solarDirections)
    if (code == "Est165") code = "East165";
  f.push_back({"shw.use", shw, "液体集熱式太陽熱利用給湯設備", "choice", kUseNotUse, "", "空なら設置しない"});
  f.push_back({"shw.type", shw, "種類", "choice",
               {{"OpenSolarWaterHeater", "開放形太陽熱温水器"}, {"EnclosedSolarWaterHeater", "密閉形太陽熱温水器（直圧式）"}, {"SolarSystem", "ソーラーシステム"}}});
  f.push_back({"shw.connection", shw, "給湯接続方式", "choice",
               {{"ConnectionUnit", "接続ユニット方式"}, {"PreHeat", "給水予熱方式（密閉形だけ）"}, {"ThreeWayValve", "三方弁方式（ソーラーシステムだけ）"}}});
  f.push_back({"shw.tap", shw, "太陽熱用水栓（浴槽落とし込み方式）", "choice", {{"ShowerAndBathtubTap", "シャワー・浴槽水栓"}, {"BathtubTap", "浴槽水栓"}}});
  f.push_back({"shw.area", shw, "集熱面積", "number", {}, "m²", "", 0.01, 1000});
  f.push_back({"shw.direction", shw, "設置方位角", "choice", solarDirections});
  f.push_back({"shw.angle", shw, "設置傾斜角", "choice", angles});
  f.push_back({"shw.tank", shw, "貯湯タンクの容量", "number", {}, "L", "整数", 1, 1000});
  f.push_back({"shw.spec", shw, "機器の指定", "choice",
               {{"Default", "品番を指定しない（規定値を用いる）"}, {"Number", "品番を指定する"}, {"Parameters", "パラメータを入力する"}}, "", "空なら規定値"});
  f.push_back({"shw.system_number", shw, "品番：システム", "text"});
  f.push_back({"shw.collector", shw, "品番：集熱器", "text"});
  f.push_back({"shw.storage", shw, "品番：蓄熱槽", "text"});
  addParameters(f, shw, "shw.open.", "開放形");
  addParameters(f, shw, "shw.enclosed.", "密閉形");
  addParameters(f, shw, "shw.system.", "ソーラーシステム");
  // §7.3 コージェネレーション
  const char* cg = "コージェネ";
  f.push_back({"cg.use", cg, "コージェネレーション設備", "choice", kUseNotUse, "", "空なら設置しない"});
  f.push_back({"cg.unit", cg, "種類", "choice",
               {{"PEFC", "PEFC（固体高分子形燃料電池）"}, {"SOFC", "SOFC（固体酸化物形燃料電池）"}, {"GEC", "GEC（ガスエンジン。パラメータの入力が要る）"},
                {"Number", "品番を指定する"}, {"PEFC1", "PEFC1（2015 年以前の評価方法）"}, {"PEFC2", "PEFC2（同）"}, {"PEFC3", "PEFC3（同）"},
                {"PEFC4", "PEFC4（同）"}, {"PEFC5", "PEFC5（同）"}, {"PEFC6", "PEFC6（同）"}, {"SOFC1", "SOFC1（同）"}, {"SOFC2", "SOFC2（同）"},
                {"GEC1", "GEC1（同）"}, {"GEC2", "GEC2（同）"}}});
  f.push_back({"cg.unit_number", cg, "品番：発電ユニット", "text"});
  f.push_back({"cg.tank_unit", cg, "品番：貯湯ユニット", "text"});
  f.push_back({"cg.backup_boiler", cg, "品番：バックアップボイラー", "text"});
  f.push_back({"cg.spec", cg, "機器の仕様", "choice", {{"Default", "規定値を用いる"}, {"Parameters", "パラメータを入力する"}}, "",
               "空なら規定値（GEC はパラメータが要る）"});
  f.push_back({"cg.reverse", cg, "逆潮流の評価", "choice", {{"ReversePowerFlow", "評価する"}, {"None", "評価しない"}}, "", "空なら評価しない"});
  f.push_back({"cg.boiler_type", cg, "バックアップボイラーの種類", "choice", {{"GasClassic", "ガス従来型"}, {"GasLatentHeatRecovery", "ガス潜熱回収型"}}});
  f.push_back({"cg.exhaust", cg, "温水暖房への排熱利用", "choice", {{"Yes", "あり"}, {"No", "なし"}}});
  f.push_back({"cg.exhaust_type", cg, "排熱利用方式", "choice", {{"HotwaterPriority", "給湯優先"}, {"HeatingPriority", "暖房優先"}}});
  f.push_back({"cg.has_reverse", cg, "逆潮流（機器の仕様）", "choice", {{"Yes", "あり"}, {"No", "なし"}}});
  addParameters(f, cg, "cg.p.", "仕様");
  // §8.1 空気集熱式太陽熱利用設備
  const char* air = "空気集熱";
  f.push_back({"air.use", air, "空気集熱式太陽熱利用設備", "choice", kUseNotUse, "", "空なら設置しない"});
  f.push_back({"air.direction", air, "集熱部の設置方位角", "choice", directions});
  f.push_back({"air.fan_pv", air, "空気搬送ファンの自立運転用太陽光発電装置", "choice", {{"Photovoltaic", "採用する"}, {"None", "採用しない"}}});
  f.push_back({"air.fan", air, "空気搬送ファンの種別", "choice", {{"DC", "DC ファン"}, {"AC", "AC ファン"}}});
  f.push_back({"air.fan_volume", air, "空気搬送ファンの風量（機外静圧 0 の時）", "number", {}, "m³/h", "", 0.1, 100000});
  f.push_back({"air.hotwater", air, "集熱した熱の給湯への利用", "choice", {{"HotwaterHeating", "利用する"}, {"None", "利用しない"}}});
  f.push_back({"air.pump_pv", air, "循環ポンプの自立運転用太陽光発電装置", "choice", {{"Photovoltaic", "採用する"}, {"None", "採用しない"}}});
  f.push_back({"air.tank", air, "給湯部のタンク容量", "number", {}, "L", "整数", 1, 10000});
  f.push_back({"air.target", air, "集熱後の空気を供給する空間", "choice", {{"UnderFloor", "床下"}, {"Room", "居室"}}});
  f.push_back({"air.floor_rate", air, "空気を供給する床下の面積の割合", "number", {}, "%", "整数", 1, 100});
  f.push_back({"air.floor_insulation", air, "床下空間の断熱", "choice", kUnderFloor});
  for (int n = 1; n <= 4; ++n) {
    const std::string p = "air." + std::to_string(n) + ".", l = "集熱器群 " + std::to_string(n) + "：";
    f.push_back({p + "area", air, l + "面積", "number", {}, "m²", n == 1 ? "" : "空ならこの集熱器群は無し", 0.1, 1000});
    f.push_back({p + "angle", air, l + "設置傾斜角", "choice", angles});
    f.push_back({p + "intercept", air, l + "集熱効率特性線図一次近似式の切片", "number", {}, "", "カタログ・試験成績の値", -100, 100});
    f.push_back({p + "slope", air, l + "集熱効率特性線図一次近似式の傾き", "number", {}, "W/(m²・K)",
                 "仕様書の例は負の数（-2.0）、入力の手引きは絶対値。符号は書いたまま送る", -1000, 1000});
    f.push_back({p + "flow", air, l + "試験時の単位面積当たりの空気の質量流量", "number", {}, "仕様書の単位 kg/(h・m²)",
                 "例は 0.0107（建築研究所の技術情報の単位は kg/(s・m²)）", 0, 1000});
  }
  return f;
}

std::string plainNumber(double v) {  // 「0.1」「15000」
  std::string s = fixed(v, 2);
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s;
}

std::string escapeAttr(const std::string& name, const std::string& value) { return " " + name + "=\"" + escape(value) + "\""; }

std::string choiceLabel(const std::string& key, const std::string& value) {
  if (const HouseField* f = houseField(key))
    for (const auto& [code, label] : f->choices)
      if (code == value) return label;
  return value;
}

constexpr const char* kToTheFile =
    "Web プログラムで計算するには、「XML を書き出す…」でファイルに保存して残すか、時間をおいてもう一度送ります。";

}  // namespace

const std::vector<HouseField>& houseFields() {
  static const std::vector<HouseField> fields = makeFields();
  return fields;
}

const HouseField* houseField(const std::string& key) {
  for (const HouseField& f : houseFields())
    if (f.key == key) return &f;
  return nullptr;
}

std::string houseValueText(const HouseField& f, const std::string& value) {
  if (value.empty()) return "未入力";
  if (f.kind == "number") return f.unit.empty() ? value : value + " " + f.unit;
  if (f.kind == "text") return value;
  std::string out, part;
  std::stringstream in(value);
  while (std::getline(in, part, ',')) {
    for (const auto& [code, label] : f.choices)
      if (code == part) part = label;
    out += (out.empty() ? "" : "・") + part;
  }
  return out;
}

bool houseFieldApplies(const std::string& key, const std::map<std::string, std::string>& spec) {
  const auto get = [&](const std::string& k) {
    const auto it = spec.find(k);
    return it == spec.end() ? std::string() : it->second;
  };
  const auto starts = [&](const std::string& p) { return key.rfind(p, 0) == 0; };
  const auto rest = [&](const std::string& p) { return key.substr(p.size()); };
  if (key == "envelope.underfloor_rate" || key == "envelope.underfloor_insulation") return get("envelope.underfloor") == "AlwaysOn";
  if (key == "pv.solar_level") return (get("pv.use") == "yes" && get("pv.evaluate") != "NotEvaluate") || get("shw.use") == "yes";
  if (starts("zone.") || starts("envelope.") || key == "heating.method" || key == "cooling.method") return true;
  // --- 暖房・冷房
  for (const std::string use : {"heating", "cooling"}) {
    const bool central = get(use + ".method") == "Central";
    const std::string c = use + ".central.";
    if (starts(c)) {
      if (!central) return false;
      const std::string r = rest(c), input = get(c + "spec");
      if (r.rfind("rated_", 0) == 0) return input == "InputRatedOnly" || input == "InputRatedAndMiddle";
      if (r.rfind("middle_", 0) == 0) return input == "InputRatedAndMiddle";
      if (r == "design_air") return get(c + "design_air_input") == "Input";
      return true;
    }
    for (const std::string zone : {"ldk", "other"}) {
      const std::string p = use + "." + zone + ".";
      if (!starts(p)) continue;
      if (central) return false;
      const std::string r = rest(p), kind = get(p + "kind");
      if (r == "kind") return true;
      if (r == "rac_efficiency" || r == "compressor") return kind == "room_ac";
      if (r == "ff_efficiency") return kind == "ff";
      if (r == "area_rate" || r == "upward_rate" || r == "open_space") return one(kind, kFloorHeating);
      if (r == "area_rate_net") return one(kind, kFloorHeating) && get(p + "open_space") == "Input";
      if (r == "floor_low_power") return kind == "electric_floor";
      if (r == "floor_pipe") return kind == "floor_rac";
      if (r.rfind("pellet_", 0) == 0) return kind == "pellet";
      return kind == "other";  // name
    }
  }
  if (starts("heating.source.")) {
    const bool ldk = one(get("heating.ldk.kind"), kHotWaterRadiators), other = one(get("heating.other.kind"), kHotWaterRadiators);
    if (get("heating.method") == "Central" || (!ldk && !other)) return false;
    const std::string r = rest("heating.source."), type = get("heating.source.type");
    if (r == "type") return true;
    if (type.empty() || type == "NotUsed") return false;
    if (r == "efficiency") return one(type, {"OilClassic", "GasClassic", "GasLatentHeatRecovery"});
    if (r == "exchanger") return type == "GeothermalHeatPump";
    if (r == "low_power")
      return get("heating.ldk.kind") == "hotwater_floor" && !other &&
             one(type, {"GasLatentHeatRecovery", "ElectricHeatPump", "Integrated", "Cogeneration"});
    return true;
  }
  // --- 換気
  if (starts("vent.")) {
    const std::string type = get("vent.type");
    if (key == "vent.saving") return get("vent.sfp").empty() && (type.empty() || type.rfind("Duct", 0) == 0);
    if (starts("vent.hx_")) return get("vent.heat_exchanger") == "HeatExchanger";
    if (key == "vent.efficiency") return type == "DuctVentilation1" || type == "WallMount1";
    return true;
  }
  // --- 給湯
  if (starts("hw.")) {
    const std::string type = get("hw.type"), hp = get("hw.hp_spec"), hybrid = get("hw.hybrid_spec");
    if (key == "hw.type") return true;
    if (type.empty() || type == "none") return false;
    const bool pump = type == "ElectricHeatPump", jis = pump && (hp.empty() || hp == "Jis"), both = type == "Hybrid" || type == "Gas_Hybrid";
    if (key == "hw.name") return type == "Other";
    if (key == "hw.efficiency_type") return one(type, kGasOil) || one(type, kIntegratedGasOil);
    if (key == "hw.jis_efficiency") return one(type, kGasOil) || one(type, kIntegratedGasOil) || jis;
    if (key == "hw.heating_efficiency") return one(type, kIntegratedGasOil);
    if (key == "hw.hp_spec") return pump;
    if (starts("hw.hp.")) return pump && hp == "Parameters";
    if (key == "hw.hybrid_spec") return both;
    if (starts("hw.hybrid.")) return type == "Hybrid" && hybrid == "Parameters";
    if (key == "hw.refrigerant") return both && (hybrid.empty() || hybrid == "Refrigerant");
    if (key == "hw.tank_capacity") return both && (hybrid.empty() || hybrid == "Refrigerant") && get("hw.refrigerant") == "HFC";
    if (key == "hw.hybrid_class") return type == "Hybrid_Hybrid";
    if (key == "hw.tank_place") return type == "Hybrid_Gas";
    if (key == "hw.system_number") return pump && hp == "Number";
    if (key == "hw.heat_pump_unit" || key == "hw.tank_unit") return (pump && hp == "Number") || (both && hybrid == "Number");
    if (key == "hw.backup_boiler") return both && hybrid == "Number";
    if (key == "hw.daytime_heating") return jis;
    if (key == "hw.daytime_spec") return jis && get("hw.daytime_heating") == "Evaluate";
    if (key == "hw.daytime_control" || key == "hw.daytime_rate")
      return jis && get("hw.daytime_heating") == "Evaluate" && get("hw.daytime_spec") == "Input";
    if (key == "hw.bath_insulation" || key == "hw.tap.bath_shower") return get("hw.install") != "TapOnly";
    if (key == "hw.pipe_saving") return get("hw.pipe") == "Header";
    return true;
  }
  // --- 照明
  if (starts("light.")) {
    const std::string zone = key.substr(0, key.rfind('.') + 1), kind = get(zone + "kind"), r = rest(zone);
    if (r == "kind") return true;
    if (kind.empty() || kind == "none") return false;
    return r != "multi" || kind != "LowEfficiency";
  }
  // --- 太陽光・太陽熱給湯・コージェネ・空気集熱
  if (starts("pv.")) {
    if (key == "pv.use") return true;
    if (get("pv.use") != "yes") return false;
    if (key == "pv.evaluate") return true;
    if (get("pv.evaluate") == "NotEvaluate") return false;
    const std::size_t dot = key.rfind('.');
    if (dot > 3 && key.substr(3, dot - 3) != "1" && key.substr(dot + 1) != "capacity") return !get(key.substr(0, dot + 1) + "capacity").empty();
    return true;
  }
  if (starts("shw.")) {
    if (key == "shw.use") return true;
    if (get("shw.use") != "yes") return false;
    const std::string type = get("shw.type"), own = get("shw.spec");
    if (key == "shw.connection") return type == "EnclosedSolarWaterHeater" || type == "SolarSystem";
    if (key == "shw.tap") return type == "OpenSolarWaterHeater";
    if (key == "shw.system_number") return own == "Number" && type != "OpenSolarWaterHeater";
    if (key == "shw.collector" || key == "shw.storage") return own == "Number" && type == "SolarSystem";
    if (starts("shw.open.")) return own == "Parameters" && type == "OpenSolarWaterHeater";
    if (starts("shw.enclosed.")) return own == "Parameters" && type == "EnclosedSolarWaterHeater";
    if (starts("shw.system.")) return own == "Parameters" && type == "SolarSystem";
    return true;
  }
  if (starts("cg.")) {
    if (key == "cg.use") return true;
    if (get("cg.use") != "yes") return false;
    const std::string unit = get("cg.unit");
    const bool number = unit == "Number", own = !number && (get("cg.spec") == "Parameters" || unit == "GEC");
    if (key == "cg.unit") return true;
    if (key == "cg.unit_number" || key == "cg.tank_unit" || key == "cg.backup_boiler") return number;
    if (key == "cg.spec") return !number && !unit.empty() && unit != "GEC";
    if (key == "cg.reverse") return number || own;
    if (key == "cg.exhaust_type") return own && get("cg.exhaust") == "Yes";
    return own;
  }
  if (starts("air.")) {
    if (key == "air.use") return true;
    if (get("air.use") != "yes") return false;
    if (key == "air.pump_pv" || key == "air.tank") return get("air.hotwater") == "HotwaterHeating";
    if (key == "air.floor_rate" || key == "air.floor_insulation") return get("air.target") == "UnderFloor";
    const std::size_t dot = key.rfind('.');
    if (dot > 4 && key.substr(4, dot - 4) != "1" && key.substr(dot + 1) != "area") return !get(key.substr(0, dot + 1) + "area").empty();
    return true;
  }
  return true;
}

std::map<std::string, std::string> energyHouseSpec(const Document& document) {
  std::map<std::string, std::string> out;
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains("energy_house") || !all.at("energy_house").is_object()) return out;
  for (const auto& [key, value] : all.at("energy_house").items())
    if (value.is_string() && !value.get<std::string>().empty() && houseField(key)) out[key] = value.get<std::string>();
  return out;
}

Status setEnergyHouseSpec(Modeler& modeler, const std::map<std::string, std::string>& items) {
  auto spec = energyHouseSpec(modeler.document());
  for (const auto& [key, value] : items) {
    const HouseField* f = houseField(key);
    if (!f) return Status::failure("一次エネの設備の欄に " + key + " はありません");
    if (value.empty()) {
      spec.erase(key);
      continue;
    }
    if (f->kind == "choice") {
      if (std::none_of(f->choices.begin(), f->choices.end(), [&](const auto& c) { return c.first == value; }))
        return Status::failure(f->label + " は決まった値から選びます（" + key + "）");
    } else if (f->kind == "multi") {
      std::stringstream in(value);
      std::string part;
      while (std::getline(in, part, ','))
        if (std::none_of(f->choices.begin(), f->choices.end(), [&](const auto& c) { return c.first == part; }))
          return Status::failure(f->label + " は TwoValve・SavingA・SavingB・SavingC をカンマで区切ります（" + key + "）");
    } else if (f->kind == "number") {
      char* end = nullptr;
      const double v = std::strtod(value.c_str(), &end);
      if (end == value.c_str() || *end != '\0') return Status::failure(f->label + " は数で入れます（" + key + "）");
      if (v < f->min || (f->max > 0 && v > f->max))
        return Status::failure(f->label + " は " + plainNumber(f->min) + "〜" + plainNumber(f->max) + " です（" + key + "）");
    } else if (value.size() > 300 || value.find_first_of("\r\n") != std::string::npos) {
      return Status::failure(f->label + " は1行、100 字までです");
    }
    spec[key] = value;
  }
  json j = json::object();
  for (const auto& [key, value] : spec) j[key] = value;
  modeler.history().beginGroup("Energy House");  // docs/lanes/energy6.md §3
  Status s = keepFieldsOfOldResult(modeler);
  if (s) s = modeler.setProjectOutlineData("energy_house", j.dump(), "", "", "Energy House");
  if (s) modeler.history().endGroup();
  else modeler.history().abortGroup();
  return s;
}

HouseXml energyHouseXml(const Document& document) {
  HouseXml out;
  const auto spec = energyHouseSpec(document);
  const auto get = [&](const std::string& key) {
    const auto it = spec.find(key);
    return it == spec.end() ? std::string() : it->second;
  };
  const auto need = [&](const std::string& key, const std::string& words = {}) {
    if (!get(key).empty()) return true;
    const HouseField* f = houseField(key);
    out.missing.push_back({key, (f ? f->section + "：" + f->label : key) + (words.empty() ? std::string() : "（" + words + "）")});
    return false;
  };
  // docs/lanes/energy6.md §2: a combination the guide does not take: said at the field that can change it
  const auto refuse = [&](const std::string& key, const std::string& words) { out.missing.push_back({key, words}); };
  const auto real = [&](const std::string& key, int digits) { return fixed(std::atof(get(key).c_str()), digits); };
  const auto whole = [&](const std::string& key) { return fixed(std::round(std::atof(get(key).c_str())), 0); };
  // <name a="…" …/> with a group's number attributes; `optional`: written only when given
  const auto parameters = [&](const std::string& group, const std::string& name, const std::string& before, const auto& optional) {
    std::string a = before;
    for (const HouseParameter& p : parametersOf(group)) {
      const std::string key = group + p.attribute;
      if (get(key).empty() && optional(p.attribute)) continue;
      if (need(key)) a += escapeAttr(p.attribute, p.digits == 0 ? whole(key) : real(key, p.digits));
    }
    return "      <" + name + a + "/>\n";
  };
  const auto required = [](const std::string&) { return false; };
  const auto openSpace = [&](const std::string& p) {  // §3.8, §3.10, §3.13: the LDK's only
    if (p != "heating.ldk." || get(p + "open_space").empty()) return std::string();
    std::string a = escapeAttr("InputOpenCeilingSpace", get(p + "open_space"));
    if (get(p + "open_space") == "Input" && need(p + "area_rate_net")) a += escapeAttr("AreaRateWithoutOpenCeilingSpace", real(p + "area_rate_net", 1));
    return a;
  };
  const EnvelopeInputs in = envelopeInputs(document);
  // --- House, Environment, Zones (床面積の区分 from the rooms' kinds: docs/lanes/energy1.md) ---
  const FloorAreaClasses& floors = in.floors;
  if (floors.unclassifiedM2 > 0) out.missing.push_back({"", "床面積：種類の無い室がある（室の種類を入れる。外皮の入力表の「床面積の区分」）"});
  if (floors.mainM2 <= 0) out.missing.push_back({"", "床面積：主たる居室が無い（台所・居間食堂の室の種類）"});
  if (floors.totalM2 <= 0) out.missing.push_back({"", "床面積：閉じた室が無い（室ツール）"});
  int region = 0;
  if (!in.region.empty()) region = std::atoi(in.region.c_str());
  if (region < 1 || region > 8) out.missing.push_back({"", "地域の区分が無い（省エネ › 省エネの適用ルート・地域）"});
  std::string x = "<House" + escapeAttr("Name", "住宅") + escapeAttr("Type", "Standard,Independent") +
                  escapeAttr("EvaluationMethod", "EntireDwellingUnit") + escapeAttr("TotalArea", fixed(floors.totalM2, 2)) + ">\n";
  const bool pvUsed = get("pv.use") == "yes", solarWater = get("shw.use") == "yes", cogeneration = get("cg.use") == "yes",
             airSolar = get("air.use") == "yes";
  x += "  <Environment" + escapeAttr("Region", std::to_string(region)) +
       ((pvUsed || solarWater) && !get("pv.solar_level").empty() ? escapeAttr("AnnualSolarLevel", get("pv.solar_level")) : std::string()) + "/>\n";
  need("zone.ldk.wind");
  need("zone.other.wind");
  x += "  <Zones>\n    <Zone" + escapeAttr("Type", "LDK") + escapeAttr("Area", fixed(floors.mainM2, 2)) +
       escapeAttr("NaturalWind", get("zone.ldk.wind").empty() ? "0" : get("zone.ldk.wind")) + "/>\n    <Zone" +
       escapeAttr("Type", "Other") + escapeAttr("Area", fixed(floors.otherM2, 2)) +
       escapeAttr("NaturalWind", get("zone.other.wind").empty() ? "0" : get("zone.other.wind")) + "/>\n  </Zones>\n";
  if (floors.otherM2 <= 0)
    out.notes.push_back("その他の居室の床面積が 0（寝室などの室の種類が無い）。そのまま 0 を送る");
  // --- Envelope: the envelope program's result (docs/lanes/energy4.md), never the reference calculation ---
  // §3.1: left out when not chosen (the specification's 「存在しない場合は None」)
  std::string envelopeMore;
  if (!get("envelope.heat_storage").empty()) envelopeMore += escapeAttr("HeatStorage", get("envelope.heat_storage"));
  if (!get("envelope.underfloor").empty()) {
    envelopeMore += escapeAttr("UnderFloorVentilation", get("envelope.underfloor"));
    if (get("envelope.underfloor") == "AlwaysOn" && (need("envelope.underfloor_rate", "床下換気の時") & need("envelope.underfloor_insulation", "床下換気の時")))
      envelopeMore += escapeAttr("UnderFloorVentilationAreaRate", whole("envelope.underfloor_rate")) +
                      escapeAttr("UnderFloorInsulation", get("envelope.underfloor_insulation"));
  }
  if (need("envelope.method")) {
    if (get("envelope.method") != "Real") {  // 仕様基準, 誘導仕様基準
      x += "  <Envelope" + escapeAttr("EvaluationMethod", get("envelope.method")) + envelopeMore + "/>\n";
    } else {
      const auto record = energyWebRecord(document);
      const bool current = record && record->hash == envelopeXml(document).hash;
      if (!record || !record->ua || !record->totalArea || !record->etaAC)
        out.missing.push_back({"", "外皮：外皮の Web プログラムの結果が無い（先に外皮を Web プログラムで計算する。参考計算の値は使わない）"});
      else if (!current)
        out.missing.push_back({"", "外皮：外皮の Web プログラムの結果が古い（送った後にモデルが変わった。外皮を送り直す）"});
      else {
        if (!record->etaAH) out.notes.push_back("外皮の結果に ηAH が無い（8 地域など）。WinterHAValue を書いていない");
        x += "  <Envelope" + escapeAttr("EvaluationMethod", "Real") + escapeAttr("TotalEnvelopeArea", fixed(*record->totalArea, 2)) +
             escapeAttr("UAValue", fixed(*record->ua, 2)) +
             (record->etaAH ? escapeAttr("WinterHAValue", fixed(*record->etaAH, 1)) : std::string()) +
             escapeAttr("SummerHAValue", fixed(*record->etaAC, 1)) + envelopeMore + "/>\n";
      }
    }
  }
  // --- Heating, Cooling (Individual: 主たる居室・その他の居室) ---
  const bool radiatorMain = one(get("heating.ldk.kind"), kHotWaterRadiators), radiatorOther = one(get("heating.other.kind"), kHotWaterRadiators);
  for (const std::string use : {"heating", "cooling"}) {
    std::string devices;
    if (get(use + ".method") == "Central") {  // §3.4, §3.18
      const std::string p = use + ".central.", word = use == "heating" ? "暖房" : "冷房";
      std::string a;
      if (need(p + "vav") & need(p + "duct") & need(p + "ventilation") & need(p + "spec") & need(p + "design_air_input"))
        a = escapeAttr("VAV", get(p + "vav")) + escapeAttr("Duct", get(p + "duct")) + escapeAttr("GeneralVentilation", get(p + "ventilation")) +
            escapeAttr("InputSpec", get(p + "spec"));
      for (const auto& [code, name] : {std::pair<std::string, std::string>{"rated_", "Rated"}, {"middle_", "Middle"}}) {
        if (!houseFieldApplies(p + code + "power", spec)) continue;
        if (need(p + code + "power") & need(p + code + "capacity") & need(p + code + "air") & need(p + code + "fan"))
          a += escapeAttr(name + "Power", whole(p + code + "power")) + escapeAttr(name + "Capacity", whole(p + code + "capacity")) +
               escapeAttr(name + "AirVolume", real(p + code + "air", 1)) + escapeAttr(name + "FanPower", whole(p + code + "fan"));
      }
      if (!get(p + "design_air_input").empty()) {
        a += escapeAttr("InputDesignAirVolume", get(p + "design_air_input"));
        if (get(p + "design_air_input") == "Input" && need(p + "design_air")) a += escapeAttr("DesignAirVolume", real(p + "design_air", 1));
      }
      const std::string tag = use == "heating" ? "Heating" : "Cooling";
      x += "  <" + tag + escapeAttr("Type", "Central") + ">\n    <ElectricHeatPumpCentral" + tag + a + "/>\n  </" + tag + ">\n";
      if (floors.otherM2 <= 0 || floors.nonM2 <= 0)
        refuse(use + ".method", word + "：ダクト式セントラル空調機は、主たる居室・その他の居室・非居室の全てがある住戸だけ（入力の手引き）");
      if (use == "cooling")
        for (const char* zone : {"zone.ldk.wind", "zone.other.wind"})
          if (!get(zone).empty() && get(zone) != "0")
            refuse(zone, std::string("基本・外皮：") + houseField(zone)->label + "は「利用しない」にする（住戸全体を冷房する時は通風を評価しない＝入力の手引き）");
      if (get(p + "ventilation") == "Installed" &&
          (get("vent.type") != "DuctVentilation1" || std::abs(std::atof(get("vent.sfp").c_str()) - 0.70) > 1e-9))
        refuse(get("vent.type") != "DuctVentilation1" ? "vent.type" : "vent.sfp",
               "換気：セントラル空調機に全般換気機能がある時は、方式を「ダクト式第一種換気設備」、比消費電力を 0.70 にする（入力の手引き）");
      continue;
    }
    for (const auto& [zone, zoneXml] : {std::pair<std::string, std::string>{"ldk", "LDK"}, {"other", "Other"}}) {
      const std::string p = use + "." + zone + ".";
      if (!need(p + "kind")) continue;
      const std::string kind = get(p + "kind");
      if (kind == "none") continue;
      if (kind == "room_ac") {
        if (!need(p + "compressor")) continue;
        devices += "    <" + std::string(use == "heating" ? "RoomAirConditioningHeating" : "RoomAirConditioningCooling") +
                   escapeAttr("Zone", zoneXml) +
                   (get(p + "rac_efficiency").empty() ? std::string() : escapeAttr("Efficiency", get(p + "rac_efficiency"))) +
                   escapeAttr("Compressor", get(p + "compressor")) + "/>\n";
      } else if (kind == "ff") {
        devices += "    <FFHeating" + escapeAttr("Zone", zoneXml) +
                   (get(p + "ff_efficiency").empty() ? std::string()
                                                     : escapeAttr("Efficiency", fixed(std::atof(get(p + "ff_efficiency").c_str()), 1))) +
                   "/>\n";
      } else if (kind == "electric_floor") {
        devices += "    <ElectricFloorHeating" + escapeAttr("Zone", zoneXml) +
                   (get(p + "area_rate").empty() ? std::string()
                                                 : escapeAttr("AreaRate", fixed(std::atof(get(p + "area_rate").c_str()), 1))) +
                   (get(p + "upward_rate").empty()
                        ? std::string()
                        : escapeAttr("UpwardHeatFlowRate", fixed(std::round(std::atof(get(p + "upward_rate").c_str())), 0))) +
                   openSpace(p) + (get(p + "floor_low_power").empty() ? std::string() : escapeAttr("LowPowerMode", get(p + "floor_low_power"))) +
                   "/>\n";
        if (get(p + "upward_rate").empty()) out.notes.push_back("電気ヒーター床暖房の上面放熱率が空。書かずに送る（入力の手引きでは入れる欄）");
      } else if (kind == "hotwater_floor" || kind == "floor_rac") {  // §3.8, §3.13
        if (!(need(p + "upward_rate", "床暖房の時。上面放熱率の簡易計算ツールで求める") & (kind == "hotwater_floor" || need(p + "floor_pipe")))) continue;
        devices += "    <" + std::string(kind == "hotwater_floor" ? "HotWaterFloorHeatingRadiator" : "FloorHeatingWithRAC") +
                   escapeAttr("Zone", zoneXml) + (get(p + "area_rate").empty() ? std::string() : escapeAttr("AreaRate", real(p + "area_rate", 1))) +
                   escapeAttr("UpwardHeatFlowRate", whole(p + "upward_rate")) +
                   (kind == "floor_rac" ? escapeAttr("Pipe", get(p + "floor_pipe")) : std::string()) + openSpace(p) + "/>\n";
      } else if (kind == "panel" || kind == "fan_convector") {  // §3.7, §3.9
        devices += "    <" + std::string(kind == "panel" ? "PanelRadiator" : "FanConvectorRadiator") + escapeAttr("Zone", zoneXml) + "/>\n";
      } else if (kind == "pellet") {  // §3.16
        if (!(need(p + "pellet_capacity") & need(p + "pellet_efficiency") & need(p + "pellet_ignition") & need(p + "pellet_steady"))) continue;
        devices += "    <PelletStove" + escapeAttr("Zone", zoneXml) + escapeAttr("Capacity", real(p + "pellet_capacity", 1)) +
                   escapeAttr("Efficiency", real(p + "pellet_efficiency", 1)) + escapeAttr("IgnitionEnergy", whole(p + "pellet_ignition")) +
                   escapeAttr("SteadyPower", whole(p + "pellet_steady")) + "/>\n";
      } else if (kind == "electric_storage") {
        devices += "    <ElectricRoomHeaterWithThermalStorage" + escapeAttr("Zone", zoneXml) + "/>\n";
      } else if (kind == "other") {
        if (!need(p + "name")) continue;
        devices += "    <" + std::string(use == "heating" ? "OtherHeatingDevice" : "OtherCoolingDevice") + escapeAttr("Zone", zoneXml) +
                   escapeAttr("Name", get(p + "name")) + "/>\n";
      }
    }
    if (use == "heating" && (radiatorMain || radiatorOther) && need("heating.source.type", "温水暖房の時")) {  // §3.12
      const std::string type = get("heating.source.type");
      std::string a = escapeAttr("Type", type);
      if (houseFieldApplies("heating.source.efficiency", spec) && !get("heating.source.efficiency").empty())
        a += escapeAttr("Efficiency", real("heating.source.efficiency", 1));
      if (type == "GeothermalHeatPump" && !get("heating.source.exchanger").empty()) a += escapeAttr("HeatExchanger", get("heating.source.exchanger"));
      if (type != "NotUsed" && need("heating.source.pipe"))
        a += escapeAttr("Pipe", get("heating.source.pipe") +
                                    (get("heating.source.pipe_space").empty() ? std::string() : "," + get("heating.source.pipe_space")));
      if (houseFieldApplies("heating.source.low_power", spec) && !get("heating.source.low_power").empty())
        a += escapeAttr("LowPowerMode", get("heating.source.low_power"));
      devices += "    <HotwaterHeatSource" + a + "/>\n";
      const std::string water = get("hw.type");
      if (type == "Integrated" && !water.empty() && !integrated(water))
        refuse("hw.type", "給湯：温水暖房の熱源機が「給湯・温水暖房一体型」なので、給湯熱源機も一体型を選ぶ（入力の手引き）");
      if (type != "Integrated" && integrated(water))
        refuse("heating.source.type", "暖房：給湯熱源機が一体型なので、温水暖房の熱源機は「給湯・温水暖房一体型熱源機」を選ぶ（入力の手引き）");
      if (type == "Cogeneration" && !cogeneration) refuse("cg.use", "コージェネ：温水暖房の熱源機がコージェネレーションなので「設置する」を選ぶ");
      if (type == "Other") out.notes.push_back("「その他の温水暖房機」の名前の書き方は仕様書の表に無いので、名前は書いていない");
    }
    const std::string tag = use == "heating" ? "Heating" : "Cooling";
    x += devices.empty() ? "  <" + tag + escapeAttr("Type", "NotInstalled") + "/>\n"
                         : "  <" + tag + escapeAttr("Type", "Individual") + ">\n" + devices + "  </" + tag + ">\n";
  }
  // --- Ventilation (24 時間換気) ---
  if (need("vent.type")) {
    const std::string type = get("vent.type");
    std::string a = escapeAttr("Type", type);
    if (!get("vent.sfp").empty()) a += escapeAttr("SFP", fixed(std::atof(get("vent.sfp").c_str()), 2));
    else if (!get("vent.saving").empty()) {
      if (type.rfind("Duct", 0) == 0) a += escapeAttr("Saving", get("vent.saving"));
      else out.notes.push_back("省エネ手法（径の太いダクト）はダクト式だけ。壁付け式なので書いていない");
    }
    if (need("vent.heat_exchanger")) {
      a += escapeAttr("HeatExchanger", get("vent.heat_exchanger"));
      if (get("vent.heat_exchanger") == "HeatExchanger" && need("vent.hx_efficiency", "熱交換型の時"))
        a += escapeAttr("HeatExchangerEfficiency", fixed(std::round(std::atof(get("vent.hx_efficiency").c_str())), 0));
      if (get("vent.heat_exchanger") == "HeatExchanger") {
        if (!get("vent.hx_leak").empty()) need("vent.hx_bal", "漏気の補正係数を入れた時");
        if (!get("vent.hx_bal").empty()) a += escapeAttr("HeatExchangerBal", real("vent.hx_bal", 2));
        if (!get("vent.hx_leak").empty()) a += escapeAttr("HeatExchangerLeak", real("vent.hx_leak", 2));
      }
    }
    if (need("vent.frequency")) a += escapeAttr("Frequency", get("vent.frequency"));
    if (!get("vent.efficiency").empty() && (type == "DuctVentilation1" || type == "WallMount1"))
      a += escapeAttr("Efficiency", fixed(std::atof(get("vent.efficiency").c_str()), 2));
    x += "  <Ventilation" + a + "/>\n";
  }
  // --- Hotwater (none: no element, §5.1) ---
  if (need("hw.type") && get("hw.type") != "none") {
    const std::string type = get("hw.type");
    const bool gasOil = one(type, kGasOil) || one(type, kIntegratedGasOil);
    const bool jis = houseFieldApplies("hw.daytime_heating", spec);  // 電気ヒートポンプ, by its JIS value
    std::string a = escapeAttr("Install", need("hw.install") ? get("hw.install") : std::string("TapAndBath")) + escapeAttr("Type", type);
    if (type == "Other" && need("hw.name", "その他の時")) a += escapeAttr("Name", get("hw.name"));
    if (gasOil && need("hw.efficiency_type", "ガス・石油の時")) a += escapeAttr("EfficiencyType", get("hw.efficiency_type"));
    if ((gasOil || jis) && need("hw.jis_efficiency", "ガス・石油・電気ヒートポンプの時"))
      a += escapeAttr("JISEfficiency", fixed(std::atof(get("hw.jis_efficiency").c_str()), 1));
    if (jis && need("hw.daytime_heating", "電気ヒートポンプで JIS 効率の時"))
      a += escapeAttr("DaytimeHeating", get("hw.daytime_heating"));
    // docs/lanes/energy6.md §2
    if (houseFieldApplies("hw.daytime_spec", spec) && !get("hw.daytime_spec").empty()) {
      a += escapeAttr("InputDaytimeHeatingSpec", get("hw.daytime_spec"));
      if (get("hw.daytime_spec") == "Input" && (need("hw.daytime_control") & need("hw.daytime_rate")))
        a += escapeAttr("DaytimeHeatingControl", get("hw.daytime_control")) + escapeAttr("DaytimePowerRate", whole("hw.daytime_rate"));
    }
    if (one(type, kIntegratedGasOil)) {
      if (!get("hw.heating_efficiency").empty()) a += escapeAttr("HeatingJISEfficiency", real("hw.heating_efficiency", 1));
      else if (type != "IntegratedOilLatentHeatRecovery") need("hw.heating_efficiency", "一体型の時");
      else out.notes.push_back("石油潜熱回収型給湯温水暖房機の暖房部の効率は空のまま（入力の手引きは「規定値となる」、仕様書の表は「必須」。送って確かめる）");
      if (type == "IntegratedGasLatentHeatRecovery")
        out.notes.push_back("ガス潜熱回収型給湯温水暖房機の Type は IntegratedGasLatentHeatRecovery と書いた（仕様書の表は末尾が「Recoveryy」、更新履歴は「Recovery」。送って確かめる）");
    }
    if (type == "IntegratedElectricHeater")
      out.notes.push_back("電気ヒーター給湯温水暖房機の効率は書いていない（仕様書に単位と桁が無い）");
    std::string inner;
    if (type == "ElectricHeatPump" && get("hw.hp_spec") == "Number" && (need("hw.system_number") & need("hw.heat_pump_unit") & need("hw.tank_unit")))
      a += escapeAttr("SystemNumber", get("hw.system_number")) + escapeAttr("HeatPumpUnit", get("hw.heat_pump_unit")) + escapeAttr("TankUnit", get("hw.tank_unit"));
    if (type == "ElectricHeatPump" && get("hw.hp_spec") == "Parameters") inner = parameters("hw.hp.", "ElectricHeatPumpParameters", "", required);
    if (type == "Hybrid" || type == "Gas_Hybrid") {
      const std::string how = get("hw.hybrid_spec");
      if (how == "Number") {
        if (need("hw.heat_pump_unit") & need("hw.tank_unit") & need("hw.backup_boiler"))
          a += escapeAttr("HeatPumpUnit", get("hw.heat_pump_unit")) + escapeAttr("TankUnit", get("hw.tank_unit")) + escapeAttr("BackupBoiler", get("hw.backup_boiler"));
      } else if (how == "Parameters") {
        if (type == "Hybrid") inner = parameters("hw.hybrid.", "HybridParameters", "", required);
        else refuse("hw.hybrid_spec", "給湯：パラメータの入力は給湯専用の併用型だけ（仕様書 §5.4）。冷媒の種類か品番で選ぶ");
      } else if (need("hw.refrigerant", "併用型で品番を指定しない時")) {
        a += escapeAttr("HeatPumpUnit", get("hw.refrigerant"));
        if (get("hw.refrigerant") == "HFC" && need("hw.tank_capacity", "フロン系冷媒の時")) a += escapeAttr("TankCapacity", get("hw.tank_capacity"));
      }
    }
    if (type == "Hybrid_Hybrid" && need("hw.hybrid_class")) a += escapeAttr("TankCapacity", get("hw.hybrid_class"));
    if (type == "Hybrid_Gas" && need("hw.tank_place")) a += escapeAttr("TankPlace", get("hw.tank_place"));
    if (type == "Cogeneration" && !cogeneration) refuse("cg.use", "コージェネ：給湯熱源機がコージェネレーションなので「設置する」を選ぶ");
    if (type != "Cogeneration" && cogeneration) refuse("hw.type", "給湯：コージェネレーションを設置する時は、給湯熱源機に「コージェネレーションを使用する」を選ぶ（入力の手引き）");
    if (integrated(type) && !radiatorMain && !radiatorOther)
      out.notes.push_back("給湯熱源機が給湯・温水暖房一体型なのに、暖房に温水の放熱器（パネルラジエーター・温水床暖房・ファンコンベクター）が無い");
    std::string children = "    <WaterHeater" + a + (inner.empty() ? "/>\n" : ">\n" + inner + "    </WaterHeater>\n");
    if (solarWater && (need("shw.type") & need("shw.area") & need("shw.direction") & need("shw.angle") & need("shw.tank"))) {  // §5.5
      const std::string solar = get("shw.type"), how = get("shw.spec");
      const bool open = solar == "OpenSolarWaterHeater";
      std::string s = escapeAttr("Type", solar);
      if (open) {
        s += escapeAttr("HotWaterConnectionType", "DirectToBathtub");
        if (need("shw.tap")) s += escapeAttr("SolarWaterTap", get("shw.tap"));
        if (!gasOil || type == "IntegratedOilLatentHeatRecovery")
          refuse("shw.type", "太陽熱給湯：開放形（浴槽落とし込み方式）と一緒に使えるのは、ガス・石油の給湯機だけ（入力の手引き）");
      } else if (need("shw.connection")) {
        const std::string by = get("shw.connection");
        if (by == (solar == "SolarSystem" ? "PreHeat" : "ThreeWayValve"))
          refuse("shw.connection", "太陽熱給湯：この種類では選べない給湯接続方式（密閉形は接続ユニット・給水予熱、ソーラーシステムは接続ユニット・三方弁）");
        s += escapeAttr("HotWaterConnectionType", by);
      }
      s += escapeAttr("Area", real("shw.area", 2)) + escapeAttr("Direction", get("shw.direction")) + escapeAttr("Angle", get("shw.angle")) +
           escapeAttr("TankCapacity", whole("shw.tank"));
      std::string own;
      if (how == "Number") {
        if (open) refuse("shw.spec", "太陽熱給湯：開放形は品番の指定が無い（規定値かパラメータ）");
        else if (need("shw.system_number")) s += escapeAttr("SystemNumber", get("shw.system_number"));
        if (solar == "SolarSystem" && (need("shw.collector") & need("shw.storage")))
          s += escapeAttr("HeatCollector", get("shw.collector")) + escapeAttr("HeatStorageTank", get("shw.storage"));
      } else if (how == "Parameters") {
        own = open ? parameters("shw.open.", "OpenSolarWaterHeaterParameters", "", required)
              : solar == "SolarSystem" ? parameters("shw.system.", "SolarSystemParameters", "", required)
                                       : parameters("shw.enclosed.", "EnclosedSolarWaterHeaterParameters", "", required);
      }
      children += "    <SolarWaterHeater" + s + (own.empty() ? "/>\n" : ">\n" + own + "    </SolarWaterHeater>\n");
      if (type == "ElectricHeatPump") refuse("shw.use", "太陽熱給湯：電気ヒートポンプ給湯機とは一緒に評価できない（入力の手引き）");
      if (airSolar && get("air.hotwater") == "HotwaterHeating") refuse("shw.use", "太陽熱給湯：空気集熱の熱を給湯に使う時は「設置する」を選べない（入力の手引き）");
    }
    const bool bath = get("hw.install") != "TapOnly";
    const bool reheats = one(type, kHybrids) && get("hw.bath_function").empty();  // §5.9: 追い焚きありで計算される
    if (reheats || need("hw.bath_function"))
      children += "    <Bath" + escapeAttr("Function", reheats ? std::string("BathReheating") : get("hw.bath_function")) +
                  (bath && need("hw.bath_insulation", "浴室等がある時") ? escapeAttr("Insulation", get("hw.bath_insulation")) : std::string()) +
                  "/>\n";
    if (need("hw.pipe"))
      children += "    <Pipe" + escapeAttr("Type", get("hw.pipe")) +
                  (get("hw.pipe") == "Header" && need("hw.pipe_saving", "ヘッダー方式の時") ? escapeAttr("Saving", get("hw.pipe_saving"))
                                                                                         : std::string()) +
                  "/>\n";
    for (const auto& [key, tap] : {std::pair<std::string, std::string>{"hw.tap.bath_shower", "BathShower"},
                                   {"hw.tap.kitchen", "Kitchen"},
                                   {"hw.tap.wash_bowl", "WashBowl"}}) {
      if (tap == "BathShower" && !bath) continue;  // 浴室なし: 2 taps (§5.1)
      if (!need(key, "節湯の機能を選ぶ。どれも無ければ「2 バルブ水栓・節湯の機能なし」（同じ評価になる＝入力の手引き）")) continue;
      children += "    <Tap" + escapeAttr("Type", tap) + escapeAttr("Saving", get(key)) + "/>\n";
    }
    x += "  <Hotwater>\n" + children + "  </Hotwater>\n";
  }
  if (solarWater) {
    need("pv.solar_level", "太陽熱給湯の時");
    if (get("hw.type") == "none") refuse("shw.use", "太陽熱給湯：給湯設備がない時は設置できない（給湯の章の中の設備）");
  }
  if (cogeneration && get("hw.type") == "none") refuse("hw.type", "給湯：コージェネレーションを設置する時は、給湯熱源機に「コージェネレーションを使用する」を選ぶ（入力の手引き）");
  // --- Lighting (a zone without lights: no element) ---
  {
    std::string zones;
    for (const auto& [zone, zoneXml] : {std::pair<std::string, std::string>{"main", "MainZone"}, {"other", "OtherZone"}, {"non", "NonLivingZone"}}) {
      const std::string p = "light." + zone + ".";
      if (!need(p + "kind")) continue;
      const std::string kind = get(p + "kind");
      if (kind == "none") continue;
      std::string a = escapeAttr("Zone", zoneXml) + escapeAttr("Efficiency", kind);
      if (zone == "main" && kind != "LowEfficiency" && need(p + "multi", "白熱灯以外・LED の時")) a += escapeAttr("Multi", get(p + "multi"));
      if (zone != "non" && need(p + "dimming")) a += escapeAttr("Dimming", get(p + "dimming"));
      if (zone == "non" && need(p + "sensor")) a += escapeAttr("Sensor", get(p + "sensor"));
      zones += "    <LightingZone" + a + "/>\n";
    }
    x += zones.empty() ? std::string("  <Lighting/>\n") : "  <Lighting>\n" + zones + "  </Lighting>\n";
  }
  // --- Photovoltaic ---
  if (need("pv.use") && pvUsed) {
    const bool evaluate = get("pv.evaluate") != "NotEvaluate";
    std::string a = get("pv.evaluate").empty() ? std::string() : escapeAttr("GenerationEvaluation", get("pv.evaluate"));
    std::string panels;
    if (evaluate) {
      if (!solarWater) need("pv.solar_level", "太陽光の時");
      if (!get("pv.pcs_efficiency").empty())
        a += escapeAttr("PowerConditionerEfficiency", fixed(std::atof(get("pv.pcs_efficiency").c_str()), 2));
      int count = 0;
      for (int n = 1; n <= 4; ++n) {
        const std::string p = "pv." + std::to_string(n) + ".";
        if (n > 1 && get(p + "capacity").empty()) continue;
        if (!need(p + "capacity")) continue;
        const bool ok = need(p + "cell") & need(p + "setup") & need(p + "direction") & need(p + "angle");
        if (!ok) continue;
        ++count;
        panels += "    <PhotovoltaicPanel" + escapeAttr("Capacity", fixed(std::atof(get(p + "capacity").c_str()), 2)) +
                  escapeAttr("Cell", get(p + "cell")) + escapeAttr("Setup", get(p + "setup")) +
                  escapeAttr("Direction", get(p + "direction")) + escapeAttr("Angle", get(p + "angle")) + "/>\n";
        if (get(p + "direction") == "Est165")
          out.notes.push_back("方位「東へ 135〜165 度」は仕様書の表のまま Est165 と書いた（綴りは未確認。液体集熱の章は East165）");
      }
      (void)count;
    }
    x += panels.empty() ? "  <Photovoltaic" + a + "/>\n" : "  <Photovoltaic" + a + ">\n" + panels + "  </Photovoltaic>\n";
  }
  // --- AirBasedSolarSystem (§8.1) ---
  if (airSolar) {
    std::string a, groups;
    if (need("air.direction") & need("air.fan_pv") & need("air.fan") & need("air.hotwater") & need("air.fan_volume") & need("air.target"))
      a = escapeAttr("Direction", get("air.direction")) + escapeAttr("FanPhotovoltaicType", get("air.fan_pv")) + escapeAttr("FanType", get("air.fan")) +
          escapeAttr("HotwaterHeating", get("air.hotwater"));
    if (get("air.hotwater") == "HotwaterHeating" && (need("air.pump_pv", "給湯に使う時") & need("air.tank", "給湯に使う時")))
      a += escapeAttr("PumpPhotovoltaicType", get("air.pump_pv")) + escapeAttr("TankCapacity", whole("air.tank"));
    if (!get("air.fan_volume").empty()) a += escapeAttr("FanAirVolume", real("air.fan_volume", 1));
    if (!get("air.target").empty()) a += escapeAttr("AirSupplyTarget", get("air.target"));
    if (get("air.target") == "UnderFloor" && (need("air.floor_rate", "床下に供給する時") & need("air.floor_insulation", "床下に供給する時")))
      a += escapeAttr("UnderFloorAreaRate", whole("air.floor_rate")) + escapeAttr("UnderFloorInsulation", get("air.floor_insulation"));
    for (int n = 1; n <= 4; ++n) {
      const std::string p = "air." + std::to_string(n) + ".";
      if (n > 1 && get(p + "area").empty()) continue;
      if (!(need(p + "area") & need(p + "angle") & need(p + "intercept") & need(p + "slope") & need(p + "flow"))) continue;
      groups += "    <AirBasedSolarPanel" + escapeAttr("Area", real(p + "area", 1)) + escapeAttr("Angle", get(p + "angle")) +
                escapeAttr("Intercept", real(p + "intercept", 1)) + escapeAttr("Slope", real(p + "slope", 1)) +
                escapeAttr("MassFlowRate", real(p + "flow", 4)) + "/>\n";
    }
    x += "  <AirBasedSolarSystem" + a + ">\n" + groups + "  </AirBasedSolarSystem>\n";
    out.notes.push_back("空気集熱の「傾き」の符号と「質量流量」の単位は、仕様書と手引き・技術情報で違う。入れた数のまま書いた（送って確かめる）");
    if (region == 8) refuse("air.use", "空気集熱：8 地域は評価の対象外（入力の手引き）");
    if (get("envelope.underfloor") == "AlwaysOn") refuse("air.use", "空気集熱：床下換気システムとは一緒に評価できない（入力の手引き）");
    if (get("heating.method") != "Central" && (one(get("heating.ldk.kind"), kFloorHeating) || one(get("heating.other.kind"), kFloorHeating)))
      refuse("air.use", "空気集熱：床暖房（温水・電気ヒーター・エアコン付温水）とは一緒に評価できない。空気集熱を「設置しない」にして、暖房は「その他の暖房設備機器」にする（入力の手引き）");
    const std::string water = get("hw.type");
    if (get("air.hotwater") == "HotwaterHeating" &&
        (one(water, {"ElectricHeater", "ElectricHeatPump", "IntegratedElectricHeater", "Cogeneration"}) || one(water, kHybrids)))
      refuse("air.use", "空気集熱：給湯にも使う時、この給湯熱源機とは一緒に評価できない。空気集熱を「設置しない」にして、給湯は「その他の給湯設備機器」にする（入力の手引き）");
  }
  // --- CogenerationUnit (§7.3) ---
  if (cogeneration && need("cg.unit")) {
    const std::string unit = get("cg.unit");
    const bool own = houseFieldApplies("cg.has_reverse", spec), sofc = unit.rfind("SOFC", 0) == 0;
    std::string a = !get("cg.reverse").empty() && houseFieldApplies("cg.reverse", spec) ? escapeAttr("ReversePowerFlow", get("cg.reverse")) : std::string();
    if (unit != "Number") a += escapeAttr("PowerUnit", unit);
    else if (need("cg.unit_number") & need("cg.tank_unit") & need("cg.backup_boiler"))
      a += escapeAttr("PowerUnit", get("cg.unit_number")) + escapeAttr("TankUnit", get("cg.tank_unit")) + escapeAttr("BackupBoiler", get("cg.backup_boiler"));
    std::string inner;
    if (own) {
      std::string words;
      if (need("cg.boiler_type") & need("cg.exhaust") & need("cg.has_reverse")) {
        words = escapeAttr("BackupBoilerType", get("cg.boiler_type")) + escapeAttr("UseExhaust", get("cg.exhaust"));
        if (get("cg.exhaust") == "Yes" && need("cg.exhaust_type")) words += escapeAttr("ExhaustHeatType", get("cg.exhaust_type"));
        words += escapeAttr("HasReversePowerFlow", get("cg.has_reverse"));
      }
      inner = parameters("cg.p.", "CogenerationUnitParameters", words, [&](const std::string& attribute) { return sofc && leftOutForSofc(attribute); });
      if (sofc) out.notes.push_back("SOFC の仕様は、仕様書の表が「不要」とする係数と、SOFC の例に無い係数を、空なら書いていない");
    }
    x += "  <CogenerationUnit" + a + (inner.empty() ? "/>\n" : ">\n" + inner + "  </CogenerationUnit>\n");
  }
  x += "</House>\n";
  out.house = x;
  out.file = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" + x;
  out.body = "<request><model>\n" + x + "</model></request>\n";
  out.hash = fnv(x);
  out.notes.push_back("住宅版の XML フォーマット仕様書 Ver.3.11.0 の形。名前（House の Name）は「住宅」だけ（工事名・入力責任者は書かない）");
  out.notes.push_back("床面積は室の種類から（主たる居室・その他の居室・合計。非居室は合計との差）");
  out.notes.push_back("新築の住戸全体の評価。増改築の評価（増改築する部分だけを見る選択肢）は、このアプリではまだ選べない");
  return out;
}

std::optional<double> HouseWebResult::number(const std::string& key) const {
  const auto it = values.find(key);
  if (it == values.end() || it->second.empty()) return std::nullopt;
  char* end = nullptr;
  const double v = std::strtod(it->second.c_str(), &end);
  if (end == it->second.c_str()) return std::nullopt;
  return v;
}

std::string HouseWebResult::text(const std::string& key) const {
  const auto it = values.find(key);
  return it == values.end() ? std::string() : it->second;
}

HouseWebResult parseHouseWebResult(int httpStatus, const std::string& body, const std::string& networkError) {
  HouseWebResult out;
  out.httpStatus = httpStatus;
  if (!networkError.empty() || httpStatus == 0) {
    out.error = "国の Web プログラムに届きませんでした（" + (networkError.empty() ? std::string("答えが無い") : networkError) +
                "）。インターネットにつながっているかを確かめます。" + kToTheFile;
    return out;
  }
  if (httpStatus != 200) {
    const std::string words = errorWords(body);
    out.error = "国の Web プログラムが受け付けませんでした（HTTP " + std::to_string(httpStatus) + "）" +
                (words.empty() ? std::string("。") : "：\n" + words + "\n") +
                (httpStatus >= 500 || httpStatus == 429 ? std::string("相手の側の都合（混んでいる・止まっている）かもしれません。")
                                                        : std::string("送った値の形が合っていないかもしれません。")) +
                kToTheFile;
    return out;
  }
  // <response …><NAME>text</NAME>…</response>: the simple elements under the root
  const std::size_t root = body.find("<response");
  std::size_t at = root == std::string::npos ? std::string::npos : body.find('>', root);
  while (at != std::string::npos) {
    const std::size_t open = body.find('<', at + 1);
    if (open == std::string::npos || body.compare(open, 2, "</") == 0) break;
    const std::size_t close = body.find('>', open);
    if (close == std::string::npos) break;
    std::string name = body.substr(open + 1, close - open - 1);
    const bool empty = !name.empty() && name.back() == '/';
    if (empty) name.pop_back();
    if (const std::size_t space = name.find(' '); space != std::string::npos) name = name.substr(0, space);
    if (empty) {
      out.values[name] = "";
      at = close;
      continue;
    }
    const std::string end = "</" + name + ">";
    const std::size_t stop = body.find(end, close);
    if (stop == std::string::npos) break;
    const std::string inner = body.substr(close + 1, stop - close - 1);
    if (inner.find('<') == std::string::npos) out.values[name] = unescape(inner);
    at = stop + end.size() - 1;
  }
  if (out.values.count("error") || body.find("<Message>") != std::string::npos) {
    out.error = "国の Web プログラムがエラーを返しました：\n" + errorWords(body) + "\n" + kToTheFile;
    return out;
  }
  if (!out.number("BEI_gn_du") && out.text("STATUS_gn_p").empty()) {
    const std::string words = errorWords(body);
    out.error = "国の Web プログラムの答えに BEI がありませんでした" + (words.empty() ? std::string("。") : "：\n" + words + "\n") + kToTheFile;
    return out;
  }
  out.ok = true;
  return out;
}

const std::vector<HouseResultLine>& houseResultLines() {
  // API 仕様書 Ver.3.11.0 §3.1 の応答パラメータ（表の組みが崩れて取り出されたので、名前と説明は並びの順で対にし、
  // 例の値（BEI_gn_du 0.85 ＝ E_T_gn_du_GJ_WO 28.9 ÷ E_ST_gn_du_GJ_WO 34.4）で筋を確かめた）。
  static const std::vector<HouseResultLine> lines = {
      {"BEI_gn_du", "BEI（省エネ基準）", ""},
      {"STATUS_gn_p", "省エネ基準の適合（新築）", ""},
      {"E_T_gn_du_GJ_WO", "設計一次エネルギー消費量（その他を除く）", "GJ/年"},
      {"E_ST_gn_du_GJ_WO", "基準一次エネルギー消費量（その他を除く）", "GJ/年"},
      {"E_T_gn_du_GJ", "設計一次エネルギー消費量", "GJ/年"},
      {"E_ST_gn_du_p_GJ", "基準一次エネルギー消費量（新築）", "GJ/年"},
      {"BEI_indc_du", "BEI（誘導基準、参考）", ""},
      {"STATUS_indc_p", "誘導基準の適合（新築、参考）", ""},
      {"E_H", "暖房 設計", "MJ/年"},
      {"E_SH", "暖房 基準", "MJ/年"},
      {"E_C", "冷房 設計", "MJ/年"},
      {"E_SC", "冷房 基準", "MJ/年"},
      {"E_V", "換気 設計", "MJ/年"},
      {"E_SV", "換気 基準", "MJ/年"},
      {"E_L", "照明 設計", "MJ/年"},
      {"E_SL", "照明 基準", "MJ/年"},
      {"E_W", "給湯 設計", "MJ/年"},
      {"E_SW", "給湯 基準", "MJ/年"},
      {"E_M", "その他 設計", "MJ/年"},
      {"E_PV_gen", "太陽光の発電量（一次エネルギー換算）", "MJ/年"},
      {"E_S_PV_h", "太陽光の自家消費による控除", "MJ/年"},
      {"E_CG_gen", "コージェネの発電量（一次エネルギー換算）", "MJ/年"},
      {"E_S_CG_h", "コージェネの自家消費による控除", "MJ/年"},
      {"E_S_sell", "コージェネの売電による控除", "MJ/年"},
      {"U_A", "UA（送った値）", "W/m²K"},
      {"ETA_AC", "ηAC（送った値）", ""}};
  return lines;
}

std::optional<HouseWebRecord> houseWebRecord(const Document& document) {
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains("energy_house_web") || !all.at("energy_house_web").is_object()) return std::nullopt;
  const json& j = all.at("energy_house_web");
  HouseWebRecord r;
  r.sentAt = j.value("sent_at", std::string());
  r.url = j.value("url", std::string());
  r.version = j.value("version", std::string());
  r.outputDate = j.value("output_date", std::string());
  r.hash = j.value("hash", std::string());
  if (j.contains("values") && j.at("values").is_object())
    for (const auto& [k, v] : j.at("values").items())
      if (v.is_string()) r.values[k] = v.get<std::string>();
  return r;
}

std::string houseWebResultLine(const HouseWebRecord& r) {
  const auto value = [&](const char* key) {
    const auto it = r.values.find(key);
    return it == r.values.end() || it->second.empty() ? std::string("―") : it->second;
  };
  std::string t = "一次エネ BEI " + value("BEI_gn_du") + "（" + value("STATUS_gn_p") + "）・設計 " + value("E_T_gn_du_GJ_WO") +
                  "／基準 " + value("E_ST_gn_du_GJ_WO") + " GJ（その他を除く）／Ver." + r.version + "／" + r.sentAt.substr(0, 16);
  for (char& c : t)
    if (c == 'T') c = ' ';
  return t;
}

Status recordHouseWebResult(Modeler& modeler, const HouseXml& xml, const HouseWebResult& result, const std::string& sentAt,
                            const std::string& url) {
  if (!result.ok) return Status::failure("答えに BEI が無いので残しません");
  json values = json::object();
  for (const HouseResultLine& l : houseResultLines())
    if (const auto it = result.values.find(l.key); it != result.values.end()) {
      // what the house does not have (the generation's rows) comes back as 0 or empty: not a row
      if ((l.key.rfind("E_S_", 0) == 0 || l.key == "E_CG_gen") && std::atof(it->second.c_str()) == 0) continue;
      values[l.key] = it->second;
    }
  for (const char* key : {"E_ST", "E_SM", "E_T_gn_du", "UPL"})
    if (const auto it = result.values.find(key); it != result.values.end()) values[key] = it->second;
  HouseWebRecord record;
  record.sentAt = sentAt;
  record.version = result.text("ProgramVersion").empty() ? std::string("3.11.0") : result.text("ProgramVersion");
  for (const auto& [k, v] : values.items()) record.values[k] = v.get<std::string>();
  const json j = {{"sent_at", sentAt}, {"url", url}, {"version", record.version}, {"output_date", result.text("OutputDate")},
                  {"hash", xml.hash}, {"values", values}};
  // docs/lanes/energy6.md §3: with the fields and the envelope's values of the moment, for 「前回 → 今回」
  HouseRun run = houseRunNow(modeler.document());
  run.sentAt = sentAt;
  run.version = record.version;
  run.values = record.values;
  if (run.hash != xml.hash) run.spec.reset(), run.conditions.clear();  // sent from another state than this one
  run.hash = xml.hash;
  modeler.history().beginGroup("Energy House Result");
  Status s = addHouseRun(modeler, run);
  if (s) s = modeler.setProjectOutlineData("energy_house_web", j.dump(), "energy_house_result", houseWebResultLine(record),
                                           "Energy House Result");
  if (s) modeler.history().endGroup();
  else modeler.history().abortGroup();
  return s;
}

std::vector<PermitCheck> energyHouseChecks(const Document& document) {
  std::vector<PermitCheck> out;
  if (envelopeRoute(document) == "spec") return out;  // 仕様基準: the stages stay as they were
  const EnvelopeInputs in = envelopeInputs(document);
  if (in.parts.empty() && in.floors.rooms.empty()) return out;
  const HouseXml xml = energyHouseXml(document);
  const auto record = houseWebRecord(document);
  std::string state, details;
  bool attention = true;
  if (!record) {
    state = xml.complete() ? "未送信" : "未入力";
    details = "一次エネルギー消費量を国の Web プログラム（住宅版 Ver.3.11.0 の API）で計算します。";
    if (xml.complete()) details += "送れます。";
    else {
      details += "未入力 " + std::to_string(xml.missing.size()) + " 件：";
      for (std::size_t i = 0; i < xml.missing.size() && i < 6; ++i) details += "\n・" + xml.missing[i].words;
      if (xml.missing.size() > 6) details += "\nほか " + std::to_string(xml.missing.size() - 6) + " 件";
    }
    details += "\n「一次エネの設備と計算…」で、Web プログラムの選択肢のとおりに設備を入れ、送る値を見てから送ります（XML の書き出しもできます。"
               "AI の energy_house_info・set_energy_house・send_house_xml・export_house_xml）。";
  } else {
    const bool current = record->hash == xml.hash;
    const auto status = record->values.find("STATUS_gn_p");
    const bool fails = status != record->values.end() && status->second != "達成";
    state = !current ? "古い結果" : fails ? "要確認" : "結果あり";
    attention = !current || fails;
    details = "Web プログラム：" + houseWebResultLine(*record);
    if (!current) details += "\n" + staleHouseResult(document) + "\nすること：送り直すか、XML を書き出します。";
    if (fails) details += "\n省エネ基準に適合していません（Web プログラムの判定）。";
  }
  const auto outline = projectOutline(document);
  const auto report = outline.find("energy_report");
  details += report == outline.end() ? "\n正式な計算書（住宅版の結果 PDF・適判用 PDF）は人が出します。在りかは計画概要の「省エネ計算書（PDF）の在りか」に。"
                                     : "\n計算書の在りか：" + report->second;
  out.push_back({"国の Web プログラム（一次エネ）", state, details, {}, attention});
  // docs/lanes/energy6.md §1: the fields and the equipment list, when both say something and it is not the same
  if (const HouseCandidates candidates = houseCandidates(document); candidates.differing() > 0) {
    std::string text;
    for (const HouseCandidate& c : candidates.candidates)
      if (c.differs())
        text += "・" + c.label + "：欄は「" + houseValueText(*houseField(c.field), c.now) + "」、" + c.source + " からは「" + c.text + "」\n";
    out.push_back({"一次エネの設備と機器表", "要確認",
                   text + "すること：違う方を直します（「一次エネの設備と計算…」で候補を欄に入れるか、「設備の機器...」で機器表を直す。AI は "
                          "take_energy_house_candidates・set_energy_house か set_equipment）。どちらが正しいかはアプリでは決めません。",
                   {}, true});
  }
  return out;
}

std::string energyHouseJson(const Document& document, bool withXml, bool allFields) {
  const auto spec = energyHouseSpec(document);
  const HouseXml xml = energyHouseXml(document);
  const EnvelopeInputs in = envelopeInputs(document);
  json fields = json::array();
  int hidden = 0;
  for (const HouseField& f : houseFields()) {
    const bool applies = houseFieldApplies(f.key, spec);
    if (!applies && !allFields) {
      ++hidden;
      continue;
    }
    json j = {{"key", f.key}, {"section", f.section}, {"label", f.label}, {"kind", f.kind}};
    if (const auto it = spec.find(f.key); it != spec.end()) {
      j["value"] = it->second;
      if (f.kind == "choice") j["text"] = choiceLabel(f.key, it->second);
    }
    if (!f.choices.empty()) {
      json c = json::object();
      for (const auto& [code, label] : f.choices) c[code] = label;
      j["choices"] = c;
    }
    if (!f.unit.empty()) j["unit"] = f.unit;
    if (!f.hint.empty()) j["hint"] = f.hint;
    if (f.kind == "number" && f.max > f.min && f.max < 100000) j["min"] = f.min, j["max"] = f.max;
    if (!applies) j["applies"] = false;
    fields.push_back(std::move(j));
  }
  json missing = json::array();
  for (const HouseMissing& m : xml.missing) missing.push_back({{"field", m.field}, {"words", m.words}});
  json out = {{"program", "エネルギー消費性能計算プログラム（住宅版）"},
              {"version", "3.11.0"},
              {"url", kHouseEvalUrl},
              {"credit", energyWebCredit()},
              {"fields", fields},
              {"fields_not_asked", hidden},  // what is chosen does not ask for them ('all_fields': true lists them)
              {"missing", missing},
              {"can_send", xml.complete()},
              {"notes", xml.notes},
              {"floor_areas", {{"main_m2", in.floors.mainM2}, {"other_m2", in.floors.otherM2}, {"total_m2", in.floors.totalM2}}},
              {"hash", xml.hash},
              {"how", "Fields: set_energy_house {items: {key: value}} (\"\" takes one away; one undo step). Send (the app "
                      "only, one at a time): send_house_xml with 'confirm': true after the person saw what goes where. The "
                      "file: export_house_xml {path}. The envelope's values are the envelope program's result "
                      "(send_envelope_xml first). The free-text equipment list (set_equipment) stays for the drawings."}};
  if (withXml) out["xml"] = xml.house;
  if (const auto record = houseWebRecord(document)) {
    json values = json::object();
    for (const auto& [k, v] : record->values) values[k] = v;
    out["last_result"] = {{"sent_at", record->sentAt}, {"url", record->url}, {"version", record->version},
                          {"output_date", record->outputDate}, {"current", record->hash == xml.hash},
                          {"line", houseWebResultLine(*record)}, {"values", values}};
    if (record->hash != xml.hash) out["last_result"]["stale"] = staleHouseResult(document);
  } else {
    out["last_result"] = nullptr;
  }
  return out.dump();
}

}  // namespace sbr::doc
