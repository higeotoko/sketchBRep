#pragma once
// Lane region1 (docs/lanes/region1.md): a site's region values from its municipality, each from its primary source, as
// candidates (候補) the person confirms. The national table (assets/national/jp-municipal-values.json, built in) holds,
// per today's municipality code (e-Stat 標準地域コード), the notices' values carried from the names they were written with
// to today's municipalities (e-Stat 廃置分合等): 地震地域係数 Z (昭55建告1793 第1), 基準風速 V0 (平12建告1454 第2), 省エネの
// 地域の区分 (平28国交告265 別表第10), and the 特定行政庁's 垂直積雪量 and 凍結深度 where they were read. A municipality the
// notice divides by its former municipalities lists the parts; a value by district or height above sea level says what it
// needs; a row not checked against the primary text is unverified and never a candidate.
//
// The person's word decides (set_site_region accept / former / municipality; the 敷地の条例の条件 dialog): a confirmed value
// is kept in the project outline (region_values) and used where the region's own data has none (siteWind, siteSnow,
// siteEnergyZone); a value typed by hand (the 省エネ region of set_energy_route, the frost depth of set_foundation_ground)
// wins over a candidate, and the two are told side by side when they differ.

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/doc/Region.h"

namespace sbr::doc {

class Document;

struct MunicipalValue {
  std::optional<double> value;                          // one value for the whole municipality
  std::vector<std::pair<std::string, double>> parts;    // by former municipality (the notice's names), when divided
  std::string unverified;                               // why it is not a candidate (not read against the primary text)
  bool none = false;                                    // the 特定行政庁 has no such rule (read: 定め無し)
  std::vector<std::string> needs;                       // what the person gives first (区域, 敷地の標高): 未判定
  std::string note, sourceKey;
  // Lane region2 (2 本目): 多雪区域 as the 特定行政庁 says it (snow only): "none" (it designates none), "1m" (where the
  // 垂直積雪量 is 1 m or more), "all" (the whole municipality); "" not read.
  std::string heavySnow;
};
struct Municipality {
  std::string code, prefecture, name;
  std::map<std::string, MunicipalValue> values;  // seismic_z, wind_v0, energy_zone, snow, frost
};
const std::vector<Municipality>& municipalities();
const Municipality* municipalityByCode(const std::string& code);
// The municipality an address names: 「熊本県熊本市北区…」「横浜市青葉区…」「北海道石狩郡当別町…」 (the prefecture when written,
// else a name found in one prefecture only; a 郡 skipped; a 政令市's ward is its city's). None when not found or not one.
const Municipality* municipalityOfAddress(const std::string& address);
// The source a value was read from (the table's "sources"): title, url, checked_on, citation, and how it was verified.
struct MunicipalSource {
  RegionSource source;
  std::string verification, verificationText, namesAsOf;
};
MunicipalSource municipalSource(const std::string& key);

// The keys in their order, and their words.
const std::vector<std::pair<std::string, std::string>>& regionValueKeys();

// One region value of the site, as the person reads it.
struct RegionCandidate {
  std::string key, label, unit;
  // 候補 / 確定 / 入力 / 入力と候補が違う / 旧市町村が要る / 区域が要る (snow by area) / 入力が要る / 未確認 / 定め無し / データ無し
  std::string state;
  std::optional<double> value;      // the candidate (the chosen part's when divided)
  std::optional<double> confirmed;  // confirmed by the person
  std::optional<double> given;      // typed by hand (energy route, foundation ground)
  std::optional<double> regionData; // the region's own data file says (siteWind's, siteSnow's …), when it has one
  std::string former;               // the former municipality chosen
  std::vector<std::pair<std::string, double>> parts;
  std::vector<std::string> needs;
  std::string text, source, url, verification, note;
  bool verified = false, confirmable = false;
  std::optional<bool> heavySnow;  // the site is in a 多雪区域 (snow; none: not read, or the value not decided yet)
};
struct SiteRegionValues {
  const Municipality* municipality = nullptr;
  std::string how;  // 選択 / 地域のデータから / 地名地番から / ""
  std::vector<RegionCandidate> items;
};
SiteRegionValues siteRegionValues(const Document& document);
// Lane codereview1: whether the site is in a 多雪区域 by the region's values, for a calculation: by what the 特定行政庁 designates,
// and where that turns on the 垂直積雪量, by the value the person confirmed (never by a candidate). None: not known.
std::optional<bool> confirmedHeavySnow(const SiteRegionValues& values);
// The value the person confirmed for a key (what is used where the region data has none), with its words. Only while the
// site is in the municipality it was confirmed for (lane region2: the address changed later does not carry it along).
std::optional<double> confirmedRegionValue(const Document& document, const std::string& key, std::string* basis = nullptr);
// The project outline's region_values after the person's word: `municipality` ("" keeps, "auto" from the address again),
// `formers` (key -> the former municipality; "" clears), `accept` (keys, or {"all"}: every confirmable one), `clear` (keys
// whose confirmation is taken back). The JSON to keep, or the reason it is refused (a key not confirmable).
struct RegionValuesEdit {
  std::optional<std::string> municipality;
  std::map<std::string, std::string> formers;
  std::vector<std::string> accept, clear;
};
struct RegionValuesResult {
  std::string json, error;
  std::optional<int> energyZone;   // a confirmed 省エネ region to put into the energy route (none typed yet)
  std::optional<double> frostMm;   // a confirmed frost depth to put into the foundation ground (none typed yet)
  std::string energySource, frostSource;
};
RegionValuesResult editRegionValues(const Document& document, const RegionValuesEdit& edit);

}  // namespace sbr::doc
