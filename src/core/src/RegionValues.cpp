#include "sbr/doc/RegionValues.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/FoundationGround.h"
#include "sbr/doc/Object.h"

namespace sbr::embedded {
extern const char* const kNationalValues[];
extern const unsigned kNationalValues_parts;
}  // namespace sbr::embedded

namespace sbr::doc {

using nlohmann::json;

namespace {

const json& table() {
  static const json all = [] {
    std::string text;
    for (unsigned i = 0; i < embedded::kNationalValues_parts; ++i) text += embedded::kNationalValues[i];
    return json::parse(text);
  }();
  return all;
}

std::string str(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}

MunicipalValue valueOf(const std::string& key, const json& v) {
  MunicipalValue out;
  out.sourceKey = key;
  if (v.is_number()) {
    out.value = v.get<double>();
    return out;
  }
  if (!v.is_object()) return out;
  if (v.contains("split") && v.at("split").is_array())
    for (const auto& p : v.at("split"))
      if (p.is_array() && p.size() == 2 && p[0].is_string() && p[1].is_number())
        out.parts.emplace_back(p[0].get<std::string>(), p[1].get<double>());
  out.unverified = str(v, "unverified");
  out.none = v.value("none", false);
  if (v.contains("value_m") && v.at("value_m").is_number()) out.value = v.at("value_m").get<double>();
  if (v.contains("value_mm") && v.at("value_mm").is_number()) out.value = v.at("value_mm").get<double>();
  for (const auto& n : v.value("needs", json::array()))
    if (n.is_string()) out.needs.push_back(n.get<std::string>());
  out.note = str(v, "note");
  out.heavySnow = str(v, "heavy");
  if (!str(v, "source").empty()) out.sourceKey = str(v, "source");
  return out;
}

std::string number(double v, int places) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) {
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
  }
  return s;
}

// Whether a 垂直積雪量 of `depth` metres (none: not decided) is in a 多雪区域, by what the 特定行政庁 says of it.
std::optional<bool> heavySnowAt(const std::string& rule, const std::optional<double>& depth) {
  if (rule == "none") return false;
  if (rule == "all") return true;
  if (rule == "1m" && depth) return *depth >= 1.0 - 1e-9;
  return std::nullopt;
}

std::string valueWords(const std::string& key, double v) {
  if (key == "seismic_z") {  // 1.0, 0.9: as the notice writes them
    char b[16];
    std::snprintf(b, sizeof b, "%.1f", v);
    return b;
  }
  if (key == "wind_v0") return number(v, 0) + " m/s";
  if (key == "energy_zone") return number(v, 0) + " 地域";
  if (key == "snow") return number(v * 100, 0) + " cm";
  if (key == "frost") return number(v, 0) + " mm";
  return number(v, 3);
}

json regionValuesJson(const Document& document) {
  const json outline = json::parse(document.settings().projectOutline, nullptr, false);
  if (outline.is_object() && outline.contains("region_values") && outline.at("region_values").is_object())
    return outline.at("region_values");
  return json::object();
}

std::string outlineText(const Document& document, const char* key) {
  const json outline = json::parse(document.settings().projectOutline, nullptr, false);
  return str(outline, key);
}

const Municipality* siteMunicipality(const Document& document, const json& rv, std::string* how) {
  const std::string chosen = str(rv, "municipality");
  if (!chosen.empty())
    if (const Municipality* m = municipalityByCode(chosen)) {
      *how = "選択";
      return m;
    }
  // the region's own data file (jp-14100 ...): its municipality, found the same way
  const RegionChoice choice = regionChoiceOf(document);
  if (choice.region && choice.region->id.size() == 8 && choice.region->id.rfind("jp-", 0) == 0)
    if (const Municipality* m = municipalityByCode(choice.region->id.substr(3))) {
      *how = choice.how == "選択" ? std::string("地域のデータ（選択）から") : choice.how;
      return m;
    }
  if (const Municipality* m = municipalityOfAddress(outlineText(document, "address"))) {
    *how = "地名地番から";
    return m;
  }
  how->clear();
  return nullptr;
}

std::optional<double> givenValue(const Document& document, const std::string& key) {
  if (key == "energy_zone") {
    const auto& site = document.settings().siteBoundary;
    if (!site) return std::nullopt;
    const Object* outline = document.find(site->outline);
    if (!outline) return std::nullopt;
    const auto it = outline->attributes.find("energy_region");
    if (it == outline->attributes.end()) return std::nullopt;
    try {
      const int zone = std::stoi(it->second);
      if (zone >= 1 && zone <= 8) return zone;
    } catch (...) {
    }
    return std::nullopt;
  }
  if (key == "frost") {
    const FoundationGround g = foundationGroundOf(document);
    if (g.frostDepthMm) return *g.frostDepthMm;
  }
  return std::nullopt;
}

std::optional<double> regionDataValue(const Document& document, const std::string& key) {
  const Region* region = regionOf(document);
  if (!region) return std::nullopt;
  if (key == "wind_v0" && region->wind.v0Mps > 0) return region->wind.v0Mps;
  return std::nullopt;
}

// Lane region2 (2 本目): what the person picked and confirmed holds for the municipality it was said of only (「ほかの区域」 is
// an area of many towns; a value of 横浜市 is not one of 札幌市): for another one it is kept, not used.
json formersFor(const json& rv, const Municipality* m) {
  const std::string place = str(rv, "formers_of");
  if (!m || (!place.empty() && place != m->code)) return json::object();
  return rv.value("formers", json::object());
}
json confirmedFor(const json& rv, const Municipality* m) {
  json out = json::object();
  if (!m) return out;
  const json all = rv.value("confirmed", json::object());
  for (const auto& [key, k] : all.items())
    if (k.is_object() && str(k, "where") == m->prefecture + m->name) out[key] = k;
  return out;
}

std::vector<RegionCandidate> candidatesFor(const Document& document, const json& rv, const Municipality* m) {
  std::vector<RegionCandidate> out;
  const json formers = formersFor(rv, m), confirmed = confirmedFor(rv, m);
  for (const auto& [key, label] : regionValueKeys()) {
    RegionCandidate c;
    bool noneRule = false;
    std::string heavyRule;
    c.key = key;
    c.label = label;
    c.unit = key == "seismic_z" ? "" : key == "wind_v0" ? "m/s" : key == "energy_zone" ? "地域" : key == "snow" ? "m" : "mm";
    c.given = givenValue(document, key);
    c.regionData = regionDataValue(document, key);
    const MunicipalValue* found = nullptr;
    if (m)
      if (const auto at = m->values.find(key); at != m->values.end()) found = &at->second;
    if (!found) {
      c.state = "データ無し";
      c.text = m ? m->prefecture + m->name + "の" + label + "は、表にまだ無い（未確認）"
                 : "敷地の市区町村が分からない（地名地番を入れるか、市区町村を選ぶ）";
    } else {
      const MunicipalValue& v = *found;
      const MunicipalSource ms = municipalSource(v.sourceKey);
      c.source = ms.source.title;
      c.url = ms.source.url;
      c.verification = ms.verificationText;
      c.note = v.note;
      c.parts = v.parts;
      c.needs = v.needs;
      c.verified = v.unverified.empty() && (ms.verification == "primary" || ms.verification == "copy_checked");
      const std::string where = m->prefecture + m->name;
      heavyRule = v.heavySnow;
      if (!v.unverified.empty()) {
        c.state = "未確認";
        c.text = where + "の" + label + "は未確認：" + v.unverified + "。判定に使わない";
      } else if (v.none) {
        noneRule = true;
        c.state = "定め無し";
        c.confirmable = true;
        c.text = where + "：" + ms.source.title;
      } else if (!v.needs.empty()) {
        std::string needs;
        for (const auto& n : v.needs) needs += (needs.empty() ? "" : "・") + n;
        c.state = "入力が要る";
        c.text = where + "の" + label + "は" + needs + "で決まる（" + ms.source.citation + "）。" + v.note;
      } else if (!v.parts.empty()) {
        c.former = str(formers, key.c_str());
        const auto part = std::find_if(v.parts.begin(), v.parts.end(), [&](const auto& p) { return p.first == c.former; });
        std::string list;
        for (const auto& p : v.parts) list += (list.empty() ? "" : "・") + p.first + " " + valueWords(key, p.second);
        const bool areas = key == "snow";  // the 細則's own areas, named as it names them (「旧七山村」「ほかの区域」)
        if (part == v.parts.end()) {
          c.former.clear();
          c.state = areas ? "区域が要る" : "旧市町村が要る";
          c.text = areas ? where + "の" + label + "は区域で分かれる（" + list + "。" + ms.source.citation + "）。敷地の区域を選ぶまで未判定"
                         : where + "の" + label + "は旧市町村で分かれる（" + ms.namesAsOf + "の区域：" + list + "）。敷地の旧市町村を選ぶまで未判定";
        } else {
          c.value = part->second;
          c.state = "候補";
          c.confirmable = true;
          c.text = "候補 " + valueWords(key, part->second) + "（" + where + "のうち" + (areas ? "" : "旧") + c.former + "、" + ms.source.citation + "）";
          if (!v.note.empty()) c.text += "。" + v.note;
        }
      } else if (v.value) {
        c.value = v.value;
        c.state = "候補";
        c.confirmable = true;
        c.text = "候補 " + valueWords(key, *v.value) + "（" + where + "、" + ms.source.citation + "）";
        if (!v.note.empty()) c.text += "。" + v.note;
      } else {
        c.state = "データ無し";
        c.text = where + "の" + label + "は、表にまだ無い（未確認）";
      }
    }
    if (confirmed.contains(key) && confirmed.at(key).is_object()) {
      const json& k = confirmed.at(key);
      if (k.contains("value") && k.at("value").is_number()) c.confirmed = k.at("value").get<double>();
      if (c.state == "候補" || c.state == "定め無し") c.state = "確定";
      c.text = "確定：" + (c.confirmed ? valueWords(key, *c.confirmed) : std::string("定め無し")) + "（" + str(k, "source") + "）";
    }
    if (c.given) {
      const bool same = c.value && std::abs(*c.value - *c.given) < 1e-9;
      c.state = c.value && !same ? "入力と候補が違う" : "入力";
      c.text = "入力 " + valueWords(key, *c.given) + "（手で入れた値が優先）" +
               (c.value ? "。候補 " + valueWords(key, *c.value) + (same ? "（同じ）" : "（違う：確かめる）")
                        : noneRule ? "。" + c.source : std::string());
    }
    if (c.regionData && c.value && std::abs(*c.regionData - *c.value) > 1e-9)
      c.text += "。地域のデータ（" + valueWords(key, *c.regionData) + "）と違う：確かめる";
    if (key == "snow" && !heavyRule.empty()) {
      c.heavySnow = heavySnowAt(heavyRule, c.confirmed ? c.confirmed : c.value);
      c.text += heavyRule == "none"   ? "。多雪区域の指定は無い"
                : heavyRule == "all" ? "。多雪区域"
                : !c.heavySnow       ? "。1 m 以上になる時は多雪区域"
                : *c.heavySnow       ? "。多雪区域（垂直積雪量 1 m 以上）"
                                     : "。多雪区域（1 m 以上）にはあたらない";
    }
    out.push_back(std::move(c));
  }
  return out;
}

}  // namespace

const std::vector<std::pair<std::string, std::string>>& regionValueKeys() {
  static const std::vector<std::pair<std::string, std::string>> keys = {
      {"seismic_z", "地震地域係数 Z（昭55建告1793 第1）"},
      {"wind_v0", "基準風速 V0（平12建告1454 第2）"},
      {"energy_zone", "省エネの地域の区分（平28国交告265 別表第10）"},
      {"snow", "垂直積雪量（特定行政庁の細則）"},
      {"frost", "凍結深度（特定行政庁の定め）"}};
  return keys;
}

const std::vector<Municipality>& municipalities() {
  static const std::vector<Municipality> all = [] {
    std::vector<Municipality> out;
    for (const auto& [code, row] : table().at("municipalities").items()) {
      Municipality m{code, str(row, "p"), str(row, "n"), {}};
      for (const auto& [key, label] : regionValueKeys())
        if (row.contains(key)) m.values[key] = valueOf(key, row.at(key));
      out.push_back(std::move(m));
    }
    return out;
  }();
  return all;
}

const Municipality* municipalityByCode(const std::string& code) {
  for (const Municipality& m : municipalities())
    if (m.code == code) return &m;
  return nullptr;
}

const Municipality* municipalityOfAddress(const std::string& address) {
  if (address.empty()) return nullptr;
  std::set<std::string> prefectures;
  for (const Municipality& m : municipalities()) prefectures.insert(m.prefecture);
  std::string rest = address, prefecture;
  for (const std::string& p : prefectures)
    if (rest.rfind(p, 0) == 0) {
      prefecture = p;
      rest = rest.substr(p.size());
      break;
    }
  // 「石狩郡当別町」: the 郡 is skipped (no 市・区・町・村 before it)
  if (const auto gun = rest.find("郡"); gun != std::string::npos && gun > 0 && gun <= 18) {
    const std::string before = rest.substr(0, gun);
    bool plain = true;
    for (const char* mark : {"市", "区", "町", "村"}) plain = plain && before.find(mark) == std::string::npos;
    if (plain) rest = rest.substr(gun + std::string("郡").size());
  }
  const Municipality* best = nullptr;
  bool tie = false;
  for (const Municipality& m : municipalities()) {
    if (!prefecture.empty() && m.prefecture != prefecture) continue;
    if (m.code >= "01695" && m.code <= "01700" && m.name == "泊村") continue;  // 古宇郡泊村, not 国後郡's (北方領土)
    if (m.name.empty() || rest.rfind(m.name, 0) != 0) continue;
    if (!best || m.name.size() > best->name.size()) {
      best = &m;
      tie = false;
    } else if (m.name.size() == best->name.size()) {
      tie = true;  // the same name in two prefectures (府中市, 伊達市 ...): the prefecture is needed
    }
  }
  return tie ? nullptr : best;
}

MunicipalSource municipalSource(const std::string& key) {
  MunicipalSource out;
  const json sources = table().value("sources", json::object());
  if (!sources.contains(key)) return out;
  const json& s = sources.at(key);
  out.source.title = str(s, "title");
  out.source.url = str(s, "url");
  out.source.checkedOn = str(s, "checked_on");
  out.source.record = str(s, "record");
  out.source.citation = str(s, "citation").empty() ? out.source.title : str(s, "citation");
  out.verification = str(s, "verification");
  out.verificationText = str(s, "verification_text");
  out.namesAsOf = str(s, "names_as_of");
  return out;
}

SiteRegionValues siteRegionValues(const Document& document) {
  SiteRegionValues out;
  const json rv = regionValuesJson(document);
  out.municipality = siteMunicipality(document, rv, &out.how);
  out.items = candidatesFor(document, rv, out.municipality);
  return out;
}

std::optional<bool> confirmedHeavySnow(const SiteRegionValues& values) {
  if (!values.municipality) return std::nullopt;
  const auto at = values.municipality->values.find("snow");
  if (at == values.municipality->values.end() || !at->second.unverified.empty()) return std::nullopt;
  if (at->second.heavySnow == "none") return false;
  if (at->second.heavySnow == "all") return true;
  for (const RegionCandidate& c : values.items)
    if (c.key == "snow" && c.confirmed) return c.heavySnow;
  return std::nullopt;
}

std::optional<double> confirmedRegionValue(const Document& document, const std::string& key, std::string* basis) {
  const json rv = regionValuesJson(document);
  if (!rv.contains("confirmed")) return std::nullopt;
  std::string how;
  const json confirmed = confirmedFor(rv, siteMunicipality(document, rv, &how));
  if (!confirmed.contains(key)) return std::nullopt;
  const json& k = confirmed.at(key);
  if (!k.contains("value") || !k.at("value").is_number()) return std::nullopt;
  if (basis) {
    std::string where = str(k, "where");
    if (!str(k, "former").empty()) where += std::string(key == "snow" ? "（" : "（旧") + str(k, "former") + "）";
    *basis = where + "　" + str(k, "source") + "（候補を確定した値）";
  }
  return k.at("value").get<double>();
}

RegionValuesResult editRegionValues(const Document& document, const RegionValuesEdit& edit) {
  RegionValuesResult out;
  json rv = regionValuesJson(document);
  std::set<std::string> known;
  for (const auto& [key, label] : regionValueKeys()) known.insert(key);
  if (edit.municipality) {
    if (*edit.municipality == "auto" || edit.municipality->empty()) {
      rv.erase("municipality");
    } else if (!municipalityByCode(*edit.municipality)) {
      out.error = "市区町村コード " + *edit.municipality + " は表にありません";
      return out;
    } else {
      rv["municipality"] = *edit.municipality;
    }
  }
  std::string how;
  const Municipality* m = siteMunicipality(document, rv, &how);
  json formers = formersFor(rv, m);
  for (const auto& [key, former] : edit.formers) {
    if (!known.count(key)) {
      out.error = "地域の値に " + key + " はありません";
      return out;
    }
    if (former.empty()) {
      formers.erase(key);
      continue;
    }
    bool ok = false;
    if (m)
      if (const auto at = m->values.find(key); at != m->values.end())
        ok = std::any_of(at->second.parts.begin(), at->second.parts.end(), [&](const auto& p) { return p.first == former; });
    if (!ok) {
      // Lane houses2: the names to choose from, so the caller need not look them up (「旧浦和市」 for 「浦和市」 said no more).
      std::string names;
      if (m)
        if (const auto at = m->values.find(key); at != m->values.end())
          for (const auto& p : at->second.parts) names += (names.empty() ? "" : "・") + p.first;
      out.error = std::string("「") + former + "」は、この市区町村の" + key + "の区域（parts）にありません" +
                  (names.empty() ? "" : "（選べる区域：" + names + "）");
      return out;
    }
    formers[key] = former;
  }
  if (!edit.formers.empty()) {
    rv.erase("formers");
    rv.erase("formers_of");
    if (!formers.empty()) {
      rv["formers"] = formers;
      rv["formers_of"] = m->code;
    }
  }
  json confirmed = rv.value("confirmed", json::object());
  for (const std::string& key : edit.clear) confirmed.erase(key);
  if (confirmed.empty()) rv.erase("confirmed");
  else rv["confirmed"] = confirmed;
  if (!edit.accept.empty()) {
    const bool all = std::find(edit.accept.begin(), edit.accept.end(), "all") != edit.accept.end();
    const auto items = candidatesFor(document, rv, m);
    for (const RegionCandidate& c : items) {
      const bool asked = all || std::find(edit.accept.begin(), edit.accept.end(), c.key) != edit.accept.end();
      if (!asked) continue;
      if (!c.confirmable) {
        if (all) continue;
        out.error = c.label + "は確定できません（" + c.state + "）：" + c.text;
        return out;
      }
      const MunicipalValue& v = m->values.at(c.key);
      json k{{"source", municipalSource(v.sourceKey).source.citation}, {"where", m->prefecture + m->name}};
      if (c.value) k["value"] = *c.value;
      else k["none"] = true;
      if (!c.former.empty()) k["former"] = c.former;
      confirmed[c.key] = k;
      if (c.key == "energy_zone" && c.value && !c.given) {
        out.energyZone = static_cast<int>(std::lround(*c.value));
        out.energySource = m->prefecture + m->name + "：" + municipalSource(v.sourceKey).source.citation + "（地域の値の候補を確定）";
      }
      if (c.key == "frost" && c.value && !c.given) {
        out.frostMm = *c.value;
        out.frostSource = m->prefecture + m->name + "：" + municipalSource(v.sourceKey).source.citation + "（地域の値の候補を確定）";
      }
    }
    for (const std::string& key : edit.accept)
      if (key != "all" && !known.count(key)) {
        out.error = "地域の値に " + key + " はありません";
        return out;
      }
    rv["confirmed"] = confirmed;
  }
  out.json = rv.dump();
  return out;
}

}  // namespace sbr::doc
