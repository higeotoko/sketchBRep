#pragma once

#include <optional>
#include <string>
#include <vector>

namespace sbr::doc {

class Document;

// docs/388: the rules that change with the city (市町村・特定行政庁) are data, one file per region in assets/regions
// (docs/research/regional_rules_layer.md): the national rules stay in the code and are always checked; a region's own
// values (its fees, its height districts ...) come from its file, each with its source and the day it was checked.
// Where a region has no data, the results say so (未確認), never a pass. 横浜市 (jp-14100) is the first.
struct RegionSource {
  std::string title, url, checkedOn, record;
  std::string citation;  // how the drawings and tables name it (e.g. the leaflet and its edition)
};
struct RegionFeeBracket {
  std::optional<double> upToM2;  // inclusive; none: no upper bound
  std::string text;
  int fee = 0;
};
struct RegionHeightDistrict {
  std::string code;
  std::string name;  // e.g. 第1種高度地区 (shown after the region's name)
  double heightCapMm = 0;
  std::optional<double> northRiseMm;
};
struct Region {
  std::string id, name;
  RegionSource feeSource;
  std::vector<RegionFeeBracket> confirmationFees;  // empty: the region's fees are not in the data
  RegionSource heightDistrictSource;
  double heightDistrictNorthSlope = 0;
  std::vector<RegionHeightDistrict> heightDistricts;
  RegionSource fireSpreadSource;   // the region's own handling of 延焼のおそれのある部分 (url empty: none)
  RegionSource intakeFormsSource;  // the region's intake forms (受付書式)
};

// Every region with data (built into the program from assets/regions).
const std::vector<Region>& regions();
const Region* regionById(const std::string& id);
// The region of the site: the first whose name the project outline's 地名地番 starts with (or holds); else the one
// whose height district the site is given; else none (the national rules only).
const Region* regionOf(const Document& document);
// A height district's rule by its code, in whichever region has it.
const RegionHeightDistrict* heightDistrictByCode(const std::string& code, const Region** region = nullptr);
// The height districts the data knows, for a message: e.g. 「横浜市の第1種〜第7種高度地区」.
std::string heightDistrictsKnown();

}  // namespace sbr::doc
