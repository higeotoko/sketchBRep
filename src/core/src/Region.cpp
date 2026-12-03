#include "sbr/doc/Region.h"

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

namespace sbr::embedded {
extern const char* const kRegion_jp_14100[];
extern const unsigned kRegion_jp_14100_parts;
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

Region parse(const char* const* parts, unsigned count) {
  std::string text;
  for (unsigned i = 0; i < count; ++i) text += parts[i];
  const json j = json::parse(text);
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
    for (const auto& d : h.value("rules", json::array())) {
      RegionHeightDistrict district;
      district.code = d.value("code", std::string());
      district.name = d.value("name", std::string());
      district.heightCapMm = d.value("height_cap_mm", 0.0);
      if (d.contains("north_rise_mm") && d.at("north_rise_mm").is_number()) district.northRiseMm = d.at("north_rise_mm").get<double>();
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
  // docs/lanes/rules-fire.md
  if (j.contains("home_fire_alarms")) {
    const json& h = j.at("home_fire_alarms");
    r.homeFireAlarms.source = sourceOf(h.value("source", json()));
    for (const auto& p : h.value("extra_places", json::array()))
      r.homeFireAlarms.extraPlaces.push_back({p.value("place", std::string()), p.value("article", std::string()),
                                              p.value("kind", std::string()), p.value("fallback_kind", std::string()),
                                              p.value("fallback_note", std::string())});
    const json pos = h.value("position", json::object());
    r.homeFireAlarms.ceilingFromWallM = pos.value("ceiling_from_wall_or_beam_m", 0.0);
    if (pos.contains("wall_below_ceiling_m") && pos.at("wall_below_ceiling_m").size() == 2) {
      r.homeFireAlarms.wallBelowCeilingMinM = pos.at("wall_below_ceiling_m")[0].get<double>();
      r.homeFireAlarms.wallBelowCeilingMaxM = pos.at("wall_below_ceiling_m")[1].get<double>();
    }
    r.homeFireAlarms.fromAirOutletM = pos.value("from_air_outlet_m", 0.0);
    r.homeFireAlarms.note = h.value("note", std::string());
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

}  // namespace

const std::vector<Region>& regions() {
  static const std::vector<Region> all = [] {
    std::vector<Region> out;
    out.push_back(parse(embedded::kRegion_jp_14100, embedded::kRegion_jp_14100_parts));
    return out;
  }();
  return all;
}

const Region* regionById(const std::string& id) {
  for (const Region& r : regions())
    if (r.id == id) return &r;
  return nullptr;
}

const RegionHeightDistrict* heightDistrictByCode(const std::string& code, const Region** region) {
  for (const Region& r : regions())
    for (const RegionHeightDistrict& d : r.heightDistricts)
      if (d.code == code) {
        if (region) *region = &r;
        return &d;
      }
  return nullptr;
}

std::string heightDistrictsKnown() {
  std::string out;
  for (const Region& r : regions()) {
    if (r.heightDistricts.empty()) continue;
    if (!out.empty()) out += "・";
    const std::string first = r.heightDistricts.front().name, last = r.heightDistricts.back().name;
    // 第1種高度地区 .. 第7種高度地区 -> 第1種〜第7種高度地区
    const std::string tail = "高度地区";
    const bool common = first.size() > tail.size() && last.size() > tail.size() &&
                        first.compare(first.size() - tail.size(), tail.size(), tail) == 0 &&
                        last.compare(last.size() - tail.size(), tail.size(), tail) == 0;
    out += r.name + "の" +
           (r.heightDistricts.size() == 1 ? first
                                          : common ? first.substr(0, first.size() - tail.size()) + "〜" + last : first + "〜" + last);
  }
  return out;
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
    if (const Region* r = regionById(chosen)) return {r, "選択"};
  const std::string address = text("address");
  if (!address.empty()) {
    for (const Region& r : regions())
      if (address.rfind(r.name, 0) == 0) return {&r, "地名地番から"};
    for (const Region& r : regions())
      if (address.find(r.name) != std::string::npos) return {&r, "地名地番から"};
  }
  const Region* byDistrict = nullptr;
  if (heightDistrictByCode(siteHeightConditions(document).district, &byDistrict)) return {byDistrict, "高度地区から"};
  return {nullptr, "該当なし"};
}

const Region* regionOf(const Document& document) { return regionChoiceOf(document).region; }

std::vector<std::pair<std::string, std::string>> regionOutlineChoices() {
  std::vector<std::pair<std::string, std::string>> out;
  for (const Region& r : regions()) out.emplace_back(r.id, r.name);
  out.emplace_back("none", "使わない（国の決まりだけ）");
  return out;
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
