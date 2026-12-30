// docs/lanes/energy5.md (A3-2 段3 の続き): the 一次エネ (住宅版) equipment, XML, API answer and record. See EnergyHouse.h.
//
// The elements, attributes and values: エネルギー消費性能計算プログラム（住宅版）XML フォーマット仕様書 Ver.3.11.0
// (`https://house.lowenergy.mlit.go.jp/static/file/XML_energy_house_Ver.3.11.0.pdf`) §2.1 House, §2.2 Environment, §3.1
// Envelope, §3.2 Zones/Zone, §3.3 Heating, §3.5 RoomAirConditioningHeating, §3.6 FFHeating, §3.10 ElectricFloorHeating,
// §3.11 ElectricRoomHeaterWithThermalStorage, §3.14 OtherHeatingDevice, §3.17 Cooling, §3.19 RoomAirConditioningCooling,
// §3.20 OtherCoolingDevice, §4.1 Ventilation, §5.1 Hotwater, §5.2 WaterHeater, §5.9 Bath, §5.10 Pipe, §5.11 Tap, §6.1
// Lighting/LightingZone, §7.1 Photovoltaic, §7.2 PhotovoltaicPanel. The answer: API 仕様書 Ver.3.11.0 §3.1.
#include "sbr/doc/EnergyHouse.h"

#include <algorithm>
#include <set>
#include <sstream>
#include <nlohmann/json.hpp>

#include "EnergyWebText.h"
#include "sbr/doc/EnergyHouseCandidates.h"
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
                               {"other", "その他の暖房設備機器"}};
const Choices kCoolingKinds = {{"none", "設置しない"}, {"room_ac", "ルームエアコンディショナー"}, {"other", "その他の冷房設備機器"}};
const Choices kRacEfficiency = {{"I", "区分（い）"}, {"RO", "区分（ろ）"}, {"HA", "区分（は）"}};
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
    f.push_back({p + "upward_rate", section, std::string(zoneLabel) + "：床暖房の上面放熱率", "number", {}, "%", "1〜100 の整数。空なら入力しない", 1, 100});
  }
  f.push_back({p + "name", section, std::string(zoneLabel) + "：その他の機器の名前", "text"});
}

std::vector<HouseField> makeFields() {
  std::vector<HouseField> f;
  const char* basic = "基本・外皮";
  f.push_back({"zone.ldk.wind", basic, "通風の利用（主たる居室）", "choice", kWind});
  f.push_back({"zone.other.wind", basic, "通風の利用（その他の居室）", "choice", kWind});
  f.push_back({"envelope.method", basic, "外皮性能の評価方法", "choice",
               {{"Real", "外皮面積を用いて評価（外皮の Web プログラムの結果を写す）"}, {"SpecStandard", "仕様基準により評価"}}});
  addZoneDevice(f, "heating", "暖房", "ldk", "主たる居室");
  addZoneDevice(f, "heating", "暖房", "other", "その他の居室");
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
                {"Other", "その他の給湯設備機器"}}});
  f.push_back({"hw.install", hw, "給湯設備・浴室等の有無", "choice", {{"TapAndBath", "浴室等がある"}, {"TapOnly", "浴室等がない"}}});
  f.push_back({"hw.efficiency_type", hw, "効率の種類（ガス・石油）", "choice", {{"Mode", "モード熱効率"}, {"Other", "熱効率・JIS 効率・エネルギー消費効率"}}});
  f.push_back({"hw.jis_efficiency", hw, "効率（ガス・石油は %、電気ヒートポンプは JIS C 9220 の値）", "number", {}, "", "", 0, 200});
  f.push_back({"hw.daytime_heating", hw, "昼間沸上げ（電気ヒートポンプ）", "choice", {{"Evaluate", "評価する"}, {"NotEvaluate", "評価しない・昼間沸上げ形でない"}}});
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
  f.push_back({"pv.solar_level", pv, "年間の日射地域区分", "choice",
               {{"A1", "A1（特に少ない）"}, {"A2", "A2（少ない）"}, {"A3", "A3（中程度）"}, {"A4", "A4（多い）"}, {"A5", "A5（特に多い）"}}});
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
  return f;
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
        return Status::failure(f->label + " は " + fixed(f->min, 0) + "〜" + fixed(f->max, 0) + " です（" + key + "）");
    } else if (value.size() > 300 || value.find_first_of("\r\n") != std::string::npos) {
      return Status::failure(f->label + " は1行、100 字までです");
    }
    spec[key] = value;
  }
  json j = json::object();
  for (const auto& [key, value] : spec) j[key] = value;
  return modeler.setProjectOutlineData("energy_house", j.dump(), "", "", "Energy House");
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
  const bool pvUsed = get("pv.use") == "yes";
  x += "  <Environment" + escapeAttr("Region", std::to_string(region)) +
       (pvUsed && !get("pv.solar_level").empty() ? escapeAttr("AnnualSolarLevel", get("pv.solar_level")) : std::string()) + "/>\n";
  need("zone.ldk.wind");
  need("zone.other.wind");
  x += "  <Zones>\n    <Zone" + escapeAttr("Type", "LDK") + escapeAttr("Area", fixed(floors.mainM2, 2)) +
       escapeAttr("NaturalWind", get("zone.ldk.wind").empty() ? "0" : get("zone.ldk.wind")) + "/>\n    <Zone" +
       escapeAttr("Type", "Other") + escapeAttr("Area", fixed(floors.otherM2, 2)) +
       escapeAttr("NaturalWind", get("zone.other.wind").empty() ? "0" : get("zone.other.wind")) + "/>\n  </Zones>\n";
  if (floors.otherM2 <= 0)
    out.notes.push_back("その他の居室の床面積が 0（寝室などの室の種類が無い）。そのまま 0 を送る");
  // --- Envelope: the envelope program's result (docs/lanes/energy4.md), never the reference calculation ---
  if (need("envelope.method")) {
    if (get("envelope.method") == "SpecStandard") {
      x += "  <Envelope" + escapeAttr("EvaluationMethod", "SpecStandard") + "/>\n";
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
             escapeAttr("SummerHAValue", fixed(*record->etaAC, 1)) + "/>\n";
      }
    }
  }
  // --- Heating, Cooling (Individual: 主たる居室・その他の居室) ---
  for (const std::string use : {"heating", "cooling"}) {
    std::string devices;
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
                   "/>\n";
      } else if (kind == "electric_storage") {
        devices += "    <ElectricRoomHeaterWithThermalStorage" + escapeAttr("Zone", zoneXml) + "/>\n";
      } else if (kind == "other") {
        if (!need(p + "name")) continue;
        devices += "    <" + std::string(use == "heating" ? "OtherHeatingDevice" : "OtherCoolingDevice") + escapeAttr("Zone", zoneXml) +
                   escapeAttr("Name", get(p + "name")) + "/>\n";
      }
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
    }
    if (need("vent.frequency")) a += escapeAttr("Frequency", get("vent.frequency"));
    if (!get("vent.efficiency").empty() && (type == "DuctVentilation1" || type == "WallMount1"))
      a += escapeAttr("Efficiency", fixed(std::atof(get("vent.efficiency").c_str()), 2));
    x += "  <Ventilation" + a + "/>\n";
  }
  // --- Hotwater (none: no element, §5.1) ---
  if (need("hw.type") && get("hw.type") != "none") {
    const std::string type = get("hw.type");
    const bool gasOil = type.rfind("Gas", 0) == 0 || type.rfind("Oil", 0) == 0;
    std::string a = escapeAttr("Install", need("hw.install") ? get("hw.install") : std::string("TapAndBath")) + escapeAttr("Type", type);
    if (type == "Other" && need("hw.name", "その他の時")) a += escapeAttr("Name", get("hw.name"));
    if (gasOil && need("hw.efficiency_type", "ガス・石油の時")) a += escapeAttr("EfficiencyType", get("hw.efficiency_type"));
    if ((gasOil || type == "ElectricHeatPump") && need("hw.jis_efficiency", "ガス・石油・電気ヒートポンプの時"))
      a += escapeAttr("JISEfficiency", fixed(std::atof(get("hw.jis_efficiency").c_str()), 1));
    if (type == "ElectricHeatPump" && need("hw.daytime_heating", "電気ヒートポンプで JIS 効率の時"))
      a += escapeAttr("DaytimeHeating", get("hw.daytime_heating"));
    std::string children = "    <WaterHeater" + a + "/>\n";
    const bool bath = get("hw.install") != "TapOnly";
    if (need("hw.bath_function"))
      children += "    <Bath" + escapeAttr("Function", get("hw.bath_function")) +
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
      need("pv.solar_level", "太陽光の時");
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
  x += "</House>\n";
  out.house = x;
  out.file = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" + x;
  out.body = "<request><model>\n" + x + "</model></request>\n";
  out.hash = fnv(x);
  out.notes.push_back("住宅版の XML フォーマット仕様書 Ver.3.11.0 の形。名前（House の Name）は「住宅」だけ（工事名・入力責任者は書かない）");
  out.notes.push_back("床面積は室の種類から（主たる居室・その他の居室・合計。非居室は合計との差）");
  out.notes.push_back("暖房・冷房は「居室のみを暖冷房する」（ダクト式セントラル空調機・温水暖房は、このアプリではまだ選べない）");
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
    if (const auto it = result.values.find(l.key); it != result.values.end()) values[l.key] = it->second;
  for (const char* key : {"E_ST", "E_SM", "E_T_gn_du", "UPL"})
    if (const auto it = result.values.find(key); it != result.values.end()) values[key] = it->second;
  HouseWebRecord record;
  record.sentAt = sentAt;
  record.version = result.text("ProgramVersion").empty() ? std::string("3.11.0") : result.text("ProgramVersion");
  for (const auto& [k, v] : values.items()) record.values[k] = v.get<std::string>();
  const json j = {{"sent_at", sentAt}, {"url", url}, {"version", record.version}, {"output_date", result.text("OutputDate")},
                  {"hash", xml.hash}, {"values", values}};
  return modeler.setProjectOutlineData("energy_house_web", j.dump(), "energy_house_result", houseWebResultLine(record),
                                       "Energy House Result");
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
    if (!current) details += "\n送った後にモデルか設備の入力が変わりました。送り直すか、XML を書き出します。";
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

std::string energyHouseJson(const Document& document, bool withXml) {
  const auto spec = energyHouseSpec(document);
  const HouseXml xml = energyHouseXml(document);
  const EnvelopeInputs in = envelopeInputs(document);
  json fields = json::array();
  for (const HouseField& f : houseFields()) {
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
    fields.push_back(std::move(j));
  }
  json missing = json::array();
  for (const HouseMissing& m : xml.missing) missing.push_back({{"field", m.field}, {"words", m.words}});
  json out = {{"program", "エネルギー消費性能計算プログラム（住宅版）"},
              {"version", "3.11.0"},
              {"url", kHouseEvalUrl},
              {"credit", energyWebCredit()},
              {"fields", fields},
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
  } else {
    out["last_result"] = nullptr;
  }
  return out.dump();
}

}  // namespace sbr::doc
