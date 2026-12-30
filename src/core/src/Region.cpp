#include "sbr/doc/Region.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <regex>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/RegionValues.h"
#include "sbr/doc/Schedules.h"

namespace sbr::embedded {
// docs/lanes/region-layers.md: every assets/regions/*.json, listed by src/core/CMakeLists.txt (RegionFiles.cpp).
struct RegionFile {
  const char* const* parts;
  const unsigned* count;
};
const std::vector<RegionFile>& regionFiles();
}  // namespace sbr::embedded

namespace sbr::doc {
namespace {

using json = nlohmann::json;

RegionSource sourceOf(const json& j) {
  RegionSource s;
  if (!j.is_object()) return s;
  s.title = j.value("title", std::string());
  s.url = j.value("url", std::string());
  s.checkedOn = j.value("checked_on", std::string());
  s.record = j.value("record", std::string());
  s.citation = j.value("citation", std::string());
  return s;
}

std::vector<RegionSlantSegment> slantOf(const json& list) {
  std::vector<RegionSlantSegment> out;
  for (const auto& p : list)
    out.push_back({p.value("from_m", 0.0) * 1000, p.value("base_m", 0.0) * 1000, p.value("slope", 0.0)});
  std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.fromMm < b.fromMm; });
  return out;
}

// Lane persona4 (U-05): the region files say where their values were read in the repository's records
// (「docs/research/yokohama_home_fire_alarms.md §2.3、」 in an exemption's text): kept in "record", taken out of the words the
// screen and the papers show (the 工程 3 row showed the file's place).
std::string withoutRepositoryPlaces(std::string s) {
  static const std::regex place(
      R"((^|[^A-Za-z0-9_])docs/[A-Za-z0-9_./\-]*[A-Za-z0-9_]( ?§[0-9][0-9.]*(・§?[0-9][0-9.]*)*)?( ?その ?[0-9]+)?( [A-Z]-[0-9]+)?(、|：|: |:|・| )?)");
  if (s.find("docs/") == std::string::npos) return s;
  s = std::regex_replace(s, place, "$1");
  for (const char* empty : {"（）", "（、", "（・"})
    for (auto at = s.find(empty); at != std::string::npos; at = s.find(empty, at))
      s.replace(at, std::string(empty).size(), std::string(empty) == "（）" ? "" : "（");
  for (auto at = s.find(" （"); at != std::string::npos; at = s.find(" （", at)) s.erase(at, 1);
  return s;
}
void dropRepositoryPlaces(json& j, const std::string& key = std::string()) {
  if (j.is_string()) {
    if (key != "record" && key != "url") j = withoutRepositoryPlaces(j.get<std::string>());
  } else if (j.is_object()) {
    for (auto& [k, v] : j.items()) dropRepositoryPlaces(v, k);
  } else if (j.is_array()) {
    for (auto& v : j) dropRepositoryPlaces(v, key);
  }
}

Region parse(const json& j) {
  Region r;
  r.id = j.at("id").get<std::string>();
  r.name = j.at("name").get<std::string>();
  if (j.contains("confirmation_fee")) {
    const json& f = j.at("confirmation_fee");
    r.feeSource = sourceOf(f.value("source", json()));
    for (const auto& b : f.value("brackets", json::array())) {
      RegionFeeBracket bracket;
      if (b.contains("up_to_m2") && b.at("up_to_m2").is_number()) bracket.upToM2 = b.at("up_to_m2").get<double>();
      bracket.text = b.value("text", std::string());
      bracket.fee = b.value("fee", 0);
      r.confirmationFees.push_back(std::move(bracket));
    }
  }
  if (j.contains("height_districts")) {
    const json& h = j.at("height_districts");
    r.heightDistrictSource = sourceOf(h.value("source", json()));
    r.heightDistrictNorthSlope = h.value("north_slope", 0.0);
    r.heightDistrictLabel = h.value("label", std::string("高度地区"));
    r.heightDistrictNorthRoad = h.value("north_road", std::string("half_width_single_north_road"));
    r.heightDistrictNote = h.value("note", std::string());
    const json types = h.value("slant_types", json::object());
    for (const auto& d : h.value("rules", json::array())) {
      RegionHeightDistrict district;
      district.code = d.value("code", std::string());
      district.name = d.value("name", std::string());
      if (d.contains("height_cap_mm") && d.at("height_cap_mm").is_number()) district.heightCapMm = d.at("height_cap_mm").get<double>();
      // docs/lanes/region-layers.md: a named slant of the file's (世田谷区), else one piece: 立上り＋north_slope (横浜市).
      if (d.contains("slant") && d.at("slant").is_string() && types.contains(d.at("slant").get<std::string>()))
        district.slant = slantOf(types.at(d.at("slant").get<std::string>()));
      else if (d.contains("north_rise_mm") && d.at("north_rise_mm").is_number())
        district.slant = {{0, d.at("north_rise_mm").get<double>(), r.heightDistrictNorthSlope}};
      if (!district.slant.empty()) district.northRiseMm = district.slant.front().baseMm;
      r.heightDistricts.push_back(std::move(district));
    }
  }
  if (j.contains("fire_spread")) r.fireSpreadSource = sourceOf(j.at("fire_spread").value("source", json()));
  if (j.contains("intake_forms")) {
    const json& forms = j.at("intake_forms");
    r.intakeFormsSource = sourceOf(forms.value("source", json()));
    r.drawingListForm = forms.value("drawing_list_form", std::string());
    for (const auto& row : forms.value("rows", json::array()))
      r.intakeRows.push_back({row.value("form", std::string()), row.value("group", std::string()),
                              row.value("kind", std::string()), row.value("need", std::string()),
                              row.value("note", std::string()), row.value("check", std::string())});
    // A5-3 (docs/lanes/intake.md): the fields the case fills in.
    for (const auto& f : forms.value("fields", json::array())) {
      RegionIntakeField field{f.value("form", std::string()), f.value("field", std::string()), f.value("check", std::string()),
                              f.value("line", std::string()), f.value("note", std::string()), {}};
      for (const auto& b : f.value("brackets", json::array()))
        field.brackets.push_back({b.contains("up_to_m2") && b.at("up_to_m2").is_number()
                                      ? std::optional<double>(b.at("up_to_m2").get<double>()) : std::nullopt,
                                  b.value("text", std::string()), b.value("fee", 0)});
      r.intakeFields.push_back(std::move(field));
    }
  }
  if (j.contains("confirmation_fee")) {
    const json& f = j.at("confirmation_fee");
    r.feeNote = f.value("note", std::string());
    // docs/394 (A5-4)
    r.feeOrdinance = sourceOf(f.value("ordinance_source", json()));
    r.changeFactor = f.value("change_factor", 0.0);
    r.changeNote = f.value("change_note", std::string());
    const auto table = [](const json& list) {
      std::vector<RegionFeeBracket> out;
      for (const auto& b : list) {
        RegionFeeBracket bracket;
        if (b.contains("up_to_m2") && b.at("up_to_m2").is_number()) bracket.upToM2 = b.at("up_to_m2").get<double>();
        bracket.text = b.value("text", std::string());
        bracket.fee = b.value("fee", 0);
        out.push_back(std::move(bracket));
      }
      return out;
    };
    if (f.contains("interim_inspection")) {
      r.interimFees = table(f.at("interim_inspection").value("brackets", json::array()));
      r.interimNote = f.at("interim_inspection").value("note", std::string());
    }
    if (f.contains("completion_inspection")) {
      const json& c = f.at("completion_inspection");
      r.completionFees = table(c.value("brackets", json::array()));
      r.completionFeesAfterInterim = table(c.value("after_interim", json::array()));
      r.completionNote = c.value("note", std::string());
      r.completionEnergyDetachedAdd = c.value("energy_detached_add", 0);
      r.completionEnergyDetachedBrackets = table(c.value("energy_detached_add_brackets", json::array()));  // docs/lanes/kanto2.md
      r.completionEnergyNote = c.value("energy_note", std::string());
    }
    if (f.contains("energy_review")) {  // docs/400
      const json& e = f.at("energy_review");
      r.energyReviewNote = e.value("note", std::string());
      r.energyReviewEdgeM2 = e.value("area_edge_m2", 0.0);
      const json detached = e.value("detached", json::object());  // kept: items() of a temporary dangles
      for (const auto& [key, pair] : detached.items())
        if (pair.is_array() && pair.size() == 2) r.energyReviewDetached[key] = {pair[0].get<int>(), pair[1].get<int>()};
    }
  }
  if (j.contains("building_ordinance")) r.buildingOrdinance = sourceOf(j.at("building_ordinance").value("source", json()));
  for (const auto& link : j.value("links", json::array())) r.links.push_back(sourceOf(link));
  if (j.contains("district_procedures") && j.at("district_procedures").is_object())  // lane district2
    for (const auto& [key, page] : j.at("district_procedures").items()) r.districtProcedures[key] = sourceOf(page);
  // docs/lanes/rules-fire.md
  if (j.contains("home_fire_alarms")) {
    const json& h = j.at("home_fire_alarms");
    r.homeFireAlarms.source = sourceOf(h.value("source", json()));
    // "extra_places" (横浜市: the places added to the national ones) and "places" (東京都: its own list).
    for (const char* key : {"extra_places", "places"})
      for (const auto& p : h.value(key, json::array()))
        r.homeFireAlarms.extraPlaces.push_back({p.value("place", std::string()), p.value("article", std::string()),
                                                p.value("kind", std::string()), p.value("fallback_kind", std::string()),
                                                p.value("fallback_note", std::string()), p.value("alt_kind", std::string()),
                                                p.value("alt_note", std::string())});
    const json pos = h.value("position", json::object());
    r.homeFireAlarms.ceilingFromWallM = pos.value("ceiling_from_wall_or_beam_m", 0.0);
    if (pos.contains("wall_below_ceiling_m") && pos.at("wall_below_ceiling_m").size() == 2) {
      r.homeFireAlarms.wallBelowCeilingMinM = pos.at("wall_below_ceiling_m")[0].get<double>();
      r.homeFireAlarms.wallBelowCeilingMaxM = pos.at("wall_below_ceiling_m")[1].get<double>();
    }
    r.homeFireAlarms.fromAirOutletM = pos.value("from_air_outlet_m", 0.0);
    const json guide = h.value("guidance", json::object());
    r.homeFireAlarms.guidanceSource = sourceOf(guide.value("source", json()));
    r.homeFireAlarms.guidanceCeilingFromWallM = guide.value("ceiling_from_wall_or_beam_m", 0.0);
    r.homeFireAlarms.guidanceFromAirOutletM = guide.value("from_air_outlet_m", 0.0);
    r.homeFireAlarms.note = h.value("note", std::string());
    // docs/lanes/smallfix4.md (A2-4): the ordinance's exemption, when the data holds its text.
    const json ex = h.value("exemption", json::object());
    r.homeFireAlarms.exemption.article = ex.value("article", std::string());
    r.homeFireAlarms.exemption.text = ex.value("text", std::string());
    for (const auto& e : ex.value("equipment", json::array()))
      r.homeFireAlarms.exemption.equipment.push_back({e.value("code", std::string()), e.value("label", std::string())});
  }
  // docs/lanes/height2.md: 日影規制 (the prefecture's or the city's table) and a municipality's exceptions to it.
  const auto ints = [](const json& o, const char* key) {
    std::vector<int> out;
    for (const auto& v : o.value(key, json::array()))
      if (v.is_number()) out.push_back(v.get<int>());
    return out;
  };
  const auto strings = [](const json& o, const char* key) {
    std::vector<std::string> out;
    for (const auto& v : o.value(key, json::array()))
      if (v.is_string()) out.push_back(v.get<std::string>());
    return out;
  };
  if (j.contains("shadow_regulation")) {
    const json& h = j.at("shadow_regulation");
    r.shadow.source = sourceOf(h.value("source", json()));
    r.shadow.inputs = strings(h, "inputs");
    r.shadow.defaultPlaneM = h.value("default_plane_m", 0.0);
    r.shadow.excludedNote = h.value("excluded_areas_note", std::string());
    r.shadow.note = h.value("note", std::string());
    for (const auto& row : h.value("rows", json::array())) {
      RegionShadowRow out;
      out.zones = strings(row, "zones");
      out.heightDistrict = strings(row, "height_district");
      out.ratios = ints(row, "far");
      out.building = row.value("building", std::string());
      out.item = row.value("item", 0);
      out.planeM = row.value("plane_m", 0.0);
      out.note = row.value("note", std::string());
      for (const std::string& key : r.shadow.inputs)
        if (row.contains(key) && row.at(key).is_string()) out.inputs[key] = row.at(key).get<std::string>();
      r.shadow.rows.push_back(std::move(out));
    }
  }
  if (j.contains("shadow_regulation_exceptions")) {
    const json& h = j.at("shadow_regulation_exceptions");
    r.shadow.exceptionsSource = sourceOf(h.value("source", json()));
    r.shadow.exceptionsNote = h.value("note", std::string());
    const json classes = h.value("district_class", json::object());  // kept: items() of a temporary dangles
    for (const auto& [code, cls] : classes.items())
      if (cls.is_string()) r.shadow.districtClass[code] = cls.get<std::string>();
    for (const auto& e : h.value("exceptions", json::array())) {
      RegionShadowException out;
      out.kind = e.value("kind", std::string());
      out.article = e.value("article", std::string());
      out.area = e.value("area", std::string());
      out.zones = strings(e, "zones");
      out.heightDistrict = strings(e, "height_district");
      out.ratios = ints(e, "far");
      out.item = e.value("item", 0);
      out.planeM = e.value("plane_m", 0.0);
      r.shadow.exceptions.push_back(std::move(out));
    }
  }
  if (j.contains("wind")) {  // docs/lanes/smallrules.md
    const json& w = j.at("wind");
    r.wind.source = sourceOf(w.value("source", json()));
    r.wind.v0Mps = w.value("v0_mps", 0.0);
    r.wind.note = w.value("note", std::string());
  }
  if (j.contains("basement_ground")) {
    const json& b = j.at("basement_ground");
    r.basementGround.source = sourceOf(b.value("source", json()));
    r.basementGround.handling = sourceOf(b.value("handling_source", json()));
    r.basementGround.zones = b.value("zones", std::vector<std::string>());
    r.basementGround.uses = b.value("uses", std::vector<std::string>());
    r.basementGround.rule = b.value("rule", std::string());
    r.basementGround.lowestBandM = b.value("lowest_band_m", 0.0);
    r.basementGround.note = b.value("note", std::string());
  }
  return r;
}

// The keys that say what a file is; every other top key is an item of the rules (docs/lanes/region-layers.md).
bool isItemKey(const std::string& key) {
  static const std::vector<std::string> meta{"id", "name", "full_name", "kind", "layers", "authorities", "note"};
  return std::find(meta.begin(), meta.end(), key) == meta.end();
}

std::string kindOf(const json& j) {
  if (j.contains("kind") && j.at("kind").is_string()) return j.at("kind").get<std::string>();
  return "municipality";
}

}  // namespace

double slantHeightAt(const std::vector<RegionSlantSegment>& slant, double distanceMm) {
  if (slant.empty()) return 0;
  const RegionSlantSegment* at = &slant.front();
  for (const RegionSlantSegment& s : slant)
    if (distanceMm >= s.fromMm) at = &s;
  return at->baseMm + at->slope * (distanceMm - at->fromMm);
}

std::string slantText(const std::vector<RegionSlantSegment>& slant) {
  const auto num = [](double v, int digits) {
    char b[32];
    std::snprintf(b, sizeof b, "%.*f", digits, v);
    return std::string(b);
  };
  const auto plain = [&](double v) {  // 0.6, 1.25, 8 (no trailing zeros)
    std::string t = num(v, 3);
    t.erase(t.find_last_not_of('0') + 1);
    if (!t.empty() && t.back() == '.') t.pop_back();
    return t;
  };
  if (slant.empty()) return {};
  if (slant.size() == 1) return "立上り " + num(slant.front().baseMm / 1000, 1) + " m・勾配 " + plain(slant.front().slope);  // 1.25 (川崎市), not 1.2
  std::string out = "真北方向の距離";
  for (std::size_t i = 0; i < slant.size(); ++i) {
    const RegionSlantSegment& s = slant[i];
    if (i > 0) out += "、" + plain(s.fromMm / 1000) + " m から";
    else if (slant.size() > 1) out += " " + plain(slant[1].fromMm / 1000) + " m まで";
    out += " ×" + plain(s.slope) + "＋" + plain(s.baseMm / 1000) + " m";
  }
  return out;
}

std::string Region::layerOf(const std::string& key) const {
  const auto it = itemFrom.find(key);
  if (it == itemFrom.end()) return {};
  for (const RegionLayer& l : stack)
    if (l.id == it->second) return l.name;
  return it->second;
}

const std::vector<Region>& regions() {
  static const std::vector<Region> all = [] {
    // Each file as it is, by its id.
    std::map<std::string, json> files;
    for (const auto& f : embedded::regionFiles()) {
      std::string text;
      for (unsigned i = 0; i < *f.count; ++i) text += f.parts[i];
      json j = json::parse(text);
      dropRepositoryPlaces(j);  // lane persona4 (U-05)
      const std::string id = j.at("id").get<std::string>();
      files[id] = std::move(j);
    }
    std::vector<Region> out;
    for (const auto& [id, own] : files) {
      // docs/research/regional_layers_nationwide.md §2.3: the layers in their order, then the file itself; a later
      // layer's top key takes the place of an earlier one's whole.
      std::vector<std::string> order;
      for (const auto& layer : own.value("layers", json::array()))
        if (layer.is_string() && files.count(layer.get<std::string>()) && layer.get<std::string>() != id)
          order.push_back(layer.get<std::string>());
      order.push_back(id);
      json merged = json::object();
      merged["id"] = id;
      merged["name"] = own.at("name");
      std::map<std::string, std::string> from;
      std::vector<std::string> none;
      std::vector<RegionLayer> stack;
      for (const std::string& layerId : order) {
        const json& layer = files.at(layerId);
        stack.push_back({layerId, layer.at("name").get<std::string>(), kindOf(layer)});
        for (const auto& [key, value] : layer.items()) {
          if (!isItemKey(key)) continue;
          merged[key] = value;
          from[key] = layerId;
          none.erase(std::remove(none.begin(), none.end(), key), none.end());
          if (value.is_object() && value.value("none", false)) none.push_back(key);
        }
      }
      Region r = parse(merged);
      for (const auto& [key, value] : merged.items())  // docs/lanes/region2.md
        if (isItemKey(key)) r.raw[key] = value.dump();
      r.fullName = own.value("full_name", r.name);
      r.kind = kindOf(own);
      r.stack = std::move(stack);
      r.itemFrom = std::move(from);
      r.itemNone = std::move(none);
      const json authorities = own.value("authorities", json::object());  // kept: items() of a temporary dangles
      for (const auto& [key, value] : authorities.items())
        if (value.is_string()) r.authorities[key] = value.get<std::string>();
      out.push_back(std::move(r));
    }
    return out;
  }();
  return all;
}

std::vector<const Region*> siteRegions() {
  std::vector<const Region*> out;
  for (const Region& r : regions())
    if (r.isSite()) out.push_back(&r);
  return out;
}

const Region* regionById(const std::string& id) {
  for (const Region& r : regions())
    if (r.id == id) return &r;
  return nullptr;
}

const RegionHeightDistrict* heightDistrictByCode(const std::string& code, const Region** region) {
  for (const Region* r : siteRegions())
    for (const RegionHeightDistrict& d : r->heightDistricts)
      if (d.code == code) {
        if (region) *region = r;
        return &d;
      }
  return nullptr;
}

std::string heightDistrictsKnown() {
  std::string out;
  for (const Region* r : siteRegions()) {
    if (r->heightDistricts.empty()) continue;
    if (!out.empty()) out += "・";
    const std::string first = r->heightDistricts.front().name, last = r->heightDistricts.back().name;
    // 第1種高度地区 .. 第7種高度地区 -> 第1種〜第7種高度地区
    const std::string tail = "高度地区";
    const bool common = first.size() > tail.size() && last.size() > tail.size() &&
                        first.compare(first.size() - tail.size(), tail.size(), tail) == 0 &&
                        last.compare(last.size() - tail.size(), tail.size(), tail) == 0;
    out += r->name + "の" +
           (r->heightDistricts.size() == 1 ? first
                                           : common ? first.substr(0, first.size() - tail.size()) + "〜" + last : first + "〜" + last);
  }
  return out;
}

const Region* regionOfAddress(const std::string& address) {
  if (address.empty()) return nullptr;
  const auto sites = siteRegions();
  // 「東京都世田谷区…」: the full name at the start, then anywhere.
  for (const Region* r : sites)
    if (!r->fullName.empty() && address.rfind(r->fullName, 0) == 0) return r;
  // 「世田谷区…」: the name, where nothing before it names another prefecture (a 府中市 of 東京都 is not one of 広島県).
  const auto prefectureOf = [](const Region& r) {
    return r.fullName.size() > r.name.size() && r.fullName.compare(r.fullName.size() - r.name.size(), r.name.size(), r.name) == 0
               ? r.fullName.substr(0, r.fullName.size() - r.name.size())
               : std::string();
  };
  for (const bool atStart : {true, false})
    for (const Region* r : sites) {
      const auto at = address.find(r->name);
      if (at == std::string::npos || (atStart && at != 0)) continue;
      const std::string before = address.substr(0, at);
      if (before.empty() || before == prefectureOf(*r)) return r;
      bool otherPrefecture = false;
      for (const char* mark : {"都", "道", "府", "県"})
        otherPrefecture = otherPrefecture || before.find(mark) != std::string::npos;
      if (!otherPrefecture) return r;
    }
  return nullptr;
}

RegionChoice regionChoiceOf(const Document& document) {
  const json outline = json::parse(document.settings().projectOutline, nullptr, false);
  const auto text = [&](const char* key) {
    return outline.is_object() && outline.contains(key) && outline.at(key).is_string() ? outline.at(key).get<std::string>()
                                                                                       : std::string();
  };
  const std::string chosen = text("region");
  if (chosen == "none") return {nullptr, "使わない（選択）"};
  if (!chosen.empty())
    if (const Region* r = regionById(chosen); r && r->isSite()) return {r, "選択"};
  if (const Region* r = regionOfAddress(text("address"))) return {r, "地名地番から"};
  const Region* byDistrict = nullptr;
  if (heightDistrictByCode(siteHeightConditions(document).district, &byDistrict)) return {byDistrict, "高度地区から"};
  return {nullptr, "該当なし"};
}

const Region* regionOf(const Document& document) { return regionChoiceOf(document).region; }

PrefectureOrdinance prefectureOrdinanceOf(const Document& document) {
  PrefectureOrdinance out;
  if (const RegionChoice choice = regionChoiceOf(document); choice.region || choice.how != "該当なし") return out;
  const json outline = json::parse(document.settings().projectOutline, nullptr, false);
  if (!outline.is_object()) return out;
  const std::string address = outline.contains("address") && outline.at("address").is_string() ? outline.at("address").get<std::string>()
                                                                                                : std::string();
  // The town the person picked (region_values), else the address's (「高岡市…」 without its prefecture is found too).
  const Municipality* town = nullptr;
  if (const json values = outline.value("region_values", json()); values.is_object() && values.contains("municipality") &&
                                                                  values.at("municipality").is_string())
    town = municipalityByCode(values.at("municipality").get<std::string>());
  if (!town) town = municipalityOfAddress(address);
  std::string id;
  if (town) {
    if (regionById("jp-" + town->code)) return out;  // the town has its own file: chosen there, never the prefecture's
    id = "jp-" + town->code.substr(0, 2);
    out.municipality = town->name;
  }
  // The prefecture's layer with only its ordinance's keys.
  static const std::vector<Region> layers = [] {
    std::vector<Region> list;
    for (const Region& r : regions()) {
      if (r.kind != "prefecture") continue;
      json kept{{"id", r.id}, {"name", r.name}};
      Region only;
      std::map<std::string, std::string> raw, from;
      std::vector<std::string> none;
      for (const char* key : {"building_ordinance", "shadow_regulation", "corner_coverage"}) {
        const auto it = r.raw.find(key);
        if (it == r.raw.end()) continue;
        kept[key] = json::parse(it->second);
        raw[key] = it->second;
        from[key] = r.id;
        if (kept[key].is_object() && kept[key].value("none", false)) none.push_back(key);
      }
      if (raw.empty()) continue;
      only = parse(kept);
      only.fullName = r.name;
      only.kind = r.kind;
      only.stack = r.stack;
      only.raw = std::move(raw);
      only.itemFrom = std::move(from);
      only.itemNone = std::move(none);
      list.push_back(std::move(only));
    }
    return list;
  }();
  for (const Region& r : layers)
    if (town ? r.id == id : !address.empty() && address.rfind(r.name, 0) == 0) out.region = &r;
  if (!out.region) return {};
  out.caution = "この値は" + out.region->name + "の条例のものです。" +
                (out.municipality.empty() ? std::string("敷地の市町村") : out.municipality) +
                "の条例・細則は未確認です：市町村が自分の条例を定めた所では、都道府県の条例が掛からないことや、もっと厳しい決まりがあることがあります。"
                "市町村の建築の窓口で確かめます。";
  // docs/lanes/lawaudit2.md: what the ordinance itself says of where it does not apply (大津市・京都市 by name ...).
  const auto it = out.region->raw.find("building_ordinance");
  const json ordinance = it == out.region->raw.end() ? json() : json::parse(it->second, nullptr, false);
  if (const std::string applies = ordinance.is_object() ? ordinance.value("applies", std::string()) : std::string(); !applies.empty())
    out.caution += "条例の適用の決まり：" + applies + "。";
  return out;
}

const Region* ordinanceRegionOf(const Document& document) {
  if (const Region* region = regionOf(document)) return region;
  return prefectureOrdinanceOf(document).region;
}

std::string kanagawaRuleAside(const Document& document) {
  const json outline = json::parse(document.settings().projectOutline, nullptr, false);
  std::string place;
  if (outline.is_object() && outline.contains("address") && outline.at("address").is_string()) place = outline.at("address").get<std::string>();
  const bool names = place.find("県") != std::string::npos || place.find("東京都") != std::string::npos ||
                     place.find("北海道") != std::string::npos || place.find("大阪府") != std::string::npos ||
                     place.find("京都府") != std::string::npos;
  if (!names) {  // 「横浜市…」, 「世田谷区…」: by the region's data
    const Region* r = regionOf(document);
    if (!r) return {};
    place = r->fullName;
  }
  if (place.empty() || place.find("神奈川県") != std::string::npos) return {};
  return "〔参考：敷地は神奈川県の外。扱いは申請先に確かめる〕";
}

std::vector<std::pair<std::string, std::string>> regionOutlineChoices() {
  std::vector<std::pair<std::string, std::string>> out;
  for (const Region* r : siteRegions()) out.emplace_back(r->id, r->fullName);
  out.emplace_back("none", "使わない（国の決まりだけ）");
  return out;
}

std::vector<RegionItem> regionItems(const Region& r) {
  std::vector<RegionItem> out;
  const auto title = [](const RegionSource& s) {
    std::string t = s.citation.empty() ? (s.title.empty() ? s.url : s.title) : s.citation;
    if (!s.checkedOn.empty()) t += "（" + s.checkedOn + " 確認）";
    return t;
  };
  const auto item = [&](const char* key, const char* label, bool has, const RegionSource& s, const std::string& missing,
                        bool linkOnly = false) {
    RegionItem i{key, label, "", r.layerOf(key), ""};
    // docs/lanes/region2.md: a building ordinance with its values (路地状・がけ・角敷地) is checked, not only named.
    if (linkOnly && r.raw.count(key)) {
      const json values = json::parse(r.raw.at(key), nullptr, false);
      if (values.is_object() && (values.contains("flag_lot") || values.contains("cliff") || values.contains("corner_cut")))
        linkOnly = false;
    }
    if (std::find(r.itemNone.begin(), r.itemNone.end(), key) != r.itemNone.end()) {
      i.state = "無し（確かめ済み）";
      i.text = title(s);
    } else if (const json values = r.raw.count(key) ? json::parse(r.raw.at(key), nullptr, false) : json();
               values.is_object() && values.value("unknown", false)) {
      // docs/lanes/regionhiro.md: a layer says it was looked for and not confirmed ("unknown": true, with why).
      i.state = "未確認";
      i.text = "調べたが確かめていない：" + values.value("note", std::string("（理由の記載なし）"));
    } else if (has) {
      i.state = linkOnly ? "出典だけ" : "データあり";
      i.text = title(s) + (linkOnly ? "。値の照合はまだ（未確認）" : "");
    } else {
      i.state = "未確認";
      i.from.clear();
      i.text = "この地域のデータにまだ無い：" + missing;
    }
    out.push_back(std::move(i));
  };
  item("confirmation_fee", "確認申請の手数料", !r.confirmationFees.empty(), r.feeSource,
       "区市（特定行政庁）の手数料条例の額");
  item("height_districts", "高度地区", !r.heightDistricts.empty(), r.heightDistrictSource,
       "都市計画の高度地区（斜線と絶対高さ）の値");
  item("home_fire_alarms", "住宅用火災警報器（火災予防条例）", !r.homeFireAlarms.source.url.empty(), r.homeFireAlarms.source,
       "消防の火災予防条例で警報器を付ける所（国の基準の寝室・階段だけを見ます）");
  item("fire_spread", "延焼のおそれのある部分の取扱い", !r.fireSpreadSource.url.empty(), r.fireSpreadSource,
       "特定行政庁の取扱いの資料");
  item("intake_forms", "受付書式（受付チェックシート）", !r.intakeRows.empty(), r.intakeFormsSource,
       "受付チェックシートの行（提出図書は国の規則の図書の種類だけで照らします）");
  item("basement_ground", "地下室の地盤面の条例（法52条5項）", !r.basementGround.source.url.empty(), r.basementGround.source,
       "条例で地盤面を別に定めるか、その区域・用途・高低差の条件");
  item("shadow_regulation", "日影規制の条例（法56条の2）", r.shadow.known(), r.shadow.source,
       "日影規制の条例の表（対象区域・号・測定面）。軒の高さ 7 m 以下・地上 2 階以下・高さ 10 m 以下の建物は条例によらず対象外と出します");
  item("building_ordinance", "建築の上乗せの条例（がけ・路地状・角敷地など）", !r.buildingOrdinance.url.empty(), r.buildingOrdinance,
       "都道府県・区市の建築の条例", true);
  // docs/research/regional_layers_nationwide.md §5 の 5〜10・12: the shapes the code does not read yet (オーナー
  // 2026-12-03: 未確認 for now, whatever the region).
  const auto pending = [&](const char* key, const char* label, const char* missing) {
    out.push_back({key, label, "未確認", "", std::string("この地域のデータにまだ無い：") + missing});
  };
  if (r.energyReviewDetached.empty())
    pending("energy_review", "省エネ適合判定・仕様基準の審査の手数料", "評価方法ごとの額と、確認と一緒に審査する時の額");
  // docs/lanes/region2.md: read where the region has them (RegionOrdinances.cpp); still 未確認 where it has not.
  const auto rawSource = [&](const char* key) {
    const json values = r.raw.count(key) ? json::parse(r.raw.at(key), nullptr, false) : json();
    return values.is_object() ? sourceOf(values.value("source", json())) : RegionSource{};
  };
  item("basement_dwelling", "地階の住戸の居室の条例", r.raw.count("basement_dwelling") > 0, rawSource("basement_dwelling"),
       "地階に住戸がある時、居室の 1 以上を地上の階に設ける決まり（世田谷区など）");
  item("law22_area", "法22条区域", r.raw.count("law22_area") > 0, rawSource("law22_area"),
       "屋根の構造の制限区域の指定（防火・準防火以外の全域、など）");
  item("new_fire_rule_areas", "新たな防火規制の区域", r.raw.count("new_fire_rule_areas") > 0, rawSource("new_fire_rule_areas"),
       "東京都建築安全条例 第7条の3 などの区域（丁目の一覧）");
  // docs/lanes/kanto1.md: the 細則's values where the region has them (川崎市: 垂直積雪量 30cm; shown, not yet used).
  item("local_regulations", "区市の細則（垂直積雪量・道路の高低差の緩和）", r.raw.count("local_regulations") > 0,
       rawSource("local_regulations"), "特定行政庁の施行細則の値");
  // docs/lanes/ordinance2.md: the 角地 whose 建蔽率 may rise by 1/10 (法53条3項2号: 特定行政庁の細則). Shown, not judged.
  item("corner_coverage", "角地の建蔽率の緩和（法53条3項2号の指定）", r.raw.count("corner_coverage") > 0, rawSource("corner_coverage"),
       "特定行政庁の施行細則の、角地などの条件");
  if (out.back().state == "データあり")
    if (const json values = json::parse(r.raw.at("corner_coverage"), nullptr, false); values.is_object())
      out.back().text += "　" + values.value("article", std::string()) + "：" + values.value("text", std::string()) + "（当たるかの判定はしていません）";
  // docs/lanes/rebarloft.md: the 特定行政庁's handling of a 小屋裏物置 (床面積・窓・固定階段).
  item("attic_storage", "小屋裏物置等の取扱い（床面積・窓・固定階段）", r.raw.count("attic_storage") > 0, rawSource("attic_storage"),
       "特定行政庁の取扱い（小屋裏物置を床面積に入れない条件、窓の上限、固定階段の可否）");
  // docs/lanes/regionhiro.md: the 省エネ 地域の区分 (告示265号 別表第10; by the part of the city where it differs) and
  // the 地震地域係数 Z (告示1793号), each with its source where the region has them.
  {
    const json zone = r.raw.count("energy_zone") ? json::parse(r.raw.at("energy_zone"), nullptr, false) : json();
    bool byArea = false;
    if (r.raw.count("sub_areas")) {
      const json parts = json::parse(r.raw.at("sub_areas"), nullptr, false);
      const json areas = parts.is_object() ? parts.value("areas", json::array()) : json::array();
      for (const auto& a : areas) byArea = byArea || (a.is_object() && a.value("energy_zone", 0) > 0);
    }
    item("energy_zone", "省エネの地域の区分（告示の別表第10）",
         zone.is_object() && !zone.value("unknown", false) && (zone.value("value", 0) > 0 || byArea), rawSource("energy_zone"),
         "市町村（市の中で分かれる時は区域ごと）の地域の区分");
  }
  item("seismic_z", "地震地域係数 Z（告示1793号）", r.raw.count("seismic_z") > 0, rawSource("seismic_z"), "都道府県・市町村の Z の値");
  pending("application_fee_other", "指定確認検査機関の料金", "地域の層ではなく申請先ごとの料金（区市の額は区市に出す時の額）");
  // docs/lanes/regionhiro.md: what a layer looked for and could not confirm, beyond the items above ("unconfirmed":
  // [{"label", "note"}]), each a 未確認 line with the layer's name.
  if (r.raw.count("unconfirmed")) {
    const json list = json::parse(r.raw.at("unconfirmed"), nullptr, false);
    if (list.is_array())
      for (const auto& u : list)
        if (u.is_object())
          out.push_back({"unconfirmed", u.value("label", std::string()), "未確認", r.layerOf("unconfirmed"),
                         "調べたが確かめていない：" + u.value("note", std::string())});
  }
  return out;
}

// docs/390 (A10-2), docs/lanes/region-layers.md: stage 1's 地域のデータ row: which region the site is in and how it was
// found, the layers it is made of (国 → 都道府県 → 消防 → 市区町村), and each item with the layer it came from or what
// is missing.
PermitCheck regionCheck(const Document& document) {
  const RegionChoice choice = regionChoiceOf(document);
  if (!choice.region) {
    const std::string why = choice.how == "使わない（選択）" ? "地域のデータを使わない、と選んでいます。"
                                                             : "地名地番・高度地区から、データのある地域が見つかりません。";
    std::string known;
    for (const Region* r : siteRegions()) known += (known.empty() ? "" : "・") + r->fullName;
    // docs/lanes/ordinance2.md §7: the prefecture's ordinance alone, with the caution.
    if (const PrefectureOrdinance p = prefectureOrdinanceOf(document); p.region) {
      std::string details = p.region->name + "（地名地番から。" + (p.municipality.empty() ? std::string("市町村") : p.municipality) +
                            "のデータはまだ無い）\n" + p.caution;
      for (const RegionItem& i : regionItems(*p.region))
        if (i.key == "building_ordinance" || i.key == "shadow_regulation" || i.key == "corner_coverage")
          details += "\n" + i.label + "　" + (i.from.empty() ? i.state : i.from) + "：" + i.text;
      return {"地域のデータ", kPrefectureOnlyState,
              details + "\n市町村の決まり（確認申請の手数料・高度地区・延焼の取扱い・受付書式など）は照合していません。データのある地域：" + known, {}, true};
    }
    return {"地域のデータ", "地域データ無し（未確認）",
            why + "市町村の決まり（確認申請の手数料・高度地区・延焼の取扱い・受付書式など）は照合していません。国の決まりの照合は"
                  "このまま出ます。データのある地域：" + known + "（地名地番を入れるか、計画概要の「地域のデータ」で選びます）",
            {}, true};
  }
  const Region& r = *choice.region;
  std::string details = r.fullName + "（" + choice.how + "）";
  std::string layers = "国（法令）";
  for (const RegionLayer& l : r.stack) layers += " → " + l.name;
  details += "\n重ねた層　" + layers;
  for (const RegionItem& i : regionItems(r))
    details += "\n" + i.label + "　" + (i.from.empty() ? i.state : i.from) + "：" + i.text;
  return {"地域のデータ", choice.how == "選択" ? "選択済み" : "自動", details, {}};
}

int regionConfirmationFee(const Region& region, double squareMetres, std::string* bracket) {
  return bracketFee(region.confirmationFees, squareMetres, bracket);
}

int bracketFee(const std::vector<RegionFeeBracket>& table, double squareMetres, std::string* bracket) {
  if (!(squareMetres > 0)) return 0;
  for (const RegionFeeBracket& b : table)
    if (!b.upToM2 || squareMetres <= *b.upToM2) {
      if (bracket) *bracket = b.text;
      return b.fee;
    }
  return 0;
}

}  // namespace sbr::doc
