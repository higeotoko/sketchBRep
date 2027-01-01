// docs/lanes/region2.md. See RegionOrdinances.h.
#include "sbr/doc/RegionOrdinances.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include <Bnd_Box.hxx>
#include <nlohmann/json.hpp>

#include "sbr/doc/Basement.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/MemberCheck.h"  // lane houses6b
#include "sbr/doc/Modeler.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionValues.h"  // lane region1
#include "sbr/doc/SheetNotes.h"
#include "sbr/doc/Zoning.h"  // lane twozones1

namespace sbr::doc {
namespace {

using json = nlohmann::json;
constexpr const char* kAttribute = "site_ordinance";
constexpr double kPi = 3.14159265358979323846;

std::string metres(double mm) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", mm / 1000.0);
  std::string t = b;
  t.erase(t.find_last_not_of('0') + 1);
  if (!t.empty() && t.back() == '.') t.pop_back();
  return t + " m";
}
std::string plain(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", v);
  std::string t = b;
  t.erase(t.find_last_not_of('0') + 1);
  if (!t.empty() && t.back() == '.') t.pop_back();
  return t;
}

json rawOf(const Region* region, const char* key) {
  if (!region) return json();
  const auto it = region->raw.find(key);
  if (it == region->raw.end()) return json();
  json j = json::parse(it->second, nullptr, false);
  return j.is_discarded() ? json() : j;
}
std::string text(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string();
}
double num(const json& j, const char* key) {
  return j.is_object() && j.contains(key) && j.at(key).is_number() ? j.at(key).get<double>() : 0.0;
}
// How the rows name a source: its citation, else its title.
std::string lawOf(const json& source) {
  const std::string c = text(source, "citation");
  return c.empty() ? text(source, "title") : c;
}
// A small factor in full (0.0036), no trailing zeros.
std::string fine(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.6f", v);
  std::string t = b;
  t.erase(t.find_last_not_of('0') + 1);
  if (!t.empty() && t.back() == '.') t.pop_back();
  return t;
}
// docs/lanes/regionhiro.md: "snow_formula": {"do_m", "base_elevation_m", "alpha", "min_m", "article"}.
RegionSnowFormula snowFormulaOf(const json& j) {
  RegionSnowFormula f;
  if (!j.is_object()) return f;
  f.doM = num(j, "do_m");
  f.baseElevationM = num(j, "base_elevation_m");
  f.alpha = num(j, "alpha");
  f.minM = num(j, "min_m");
  f.article = text(j, "article");
  return f;
}
// The building ordinance's name as the rows say it, with the layer it came from when that is not the region itself.
// 「東京都建築安全条例 第3条（令和7年4月1日施行の版、例規集 2026-10-15 内容現在。東京都の層）」: the article right after
// the name, the edition and the layer after it.
std::string ordinanceName(const Region& region, const json& bo, const std::string& article = {}) {
  const json src = bo.contains("text_source") ? bo.at("text_source") : bo.value("source", json());
  const std::string layer = region.layerOf("building_ordinance");
  const std::string full = lawOf(src), open = "（";
  const auto at = full.find(open);
  std::string name = at == std::string::npos ? full : full.substr(0, at);
  std::string edition = at == std::string::npos ? std::string() : full.substr(at + open.size());
  if (const std::string close = "）"; edition.size() >= close.size() && edition.compare(edition.size() - close.size(), close.size(), close) == 0)
    edition.erase(edition.size() - close.size());
  if (!layer.empty() && layer != region.name) edition += (edition.empty() ? "" : "。") + layer + "の層";
  return name + (article.empty() ? std::string() : " " + article) + (edition.empty() ? std::string() : "（" + edition + "）");
}

json inputsAsJson(const SiteOrdinanceInputs& i) {
  json out = json::object();
  const auto put = [](json& section, const char* key, const std::string& v) {
    if (!v.empty()) section[key] = v;
  };
  const auto putMm = [](json& section, const char* key, double v) {
    if (v > 0) section[key] = v;
  };
  json flag = json::object(), cliff = json::object(), corner = json::object(), height = json::object();
  put(flag, "is", i.flagLot);
  putMm(flag, "length_mm", i.flagLengthMm);
  putMm(flag, "width_mm", i.flagWidthMm);
  put(cliff, "is", i.cliff);
  putMm(cliff, "height_mm", i.cliffHeightMm);
  putMm(cliff, "distance_mm", i.cliffDistanceMm);
  put(cliff, "side", i.cliffSide);
  put(cliff, "measure", i.cliffMeasure);
  put(cliff, "place", i.cliffPlace);
  put(corner, "cut", i.cornerCut);
  putMm(height, "north_water_mm", i.northWaterMm);
  putMm(height, "north_ground_higher_mm", i.northGroundHigherMm);
  put(height, "minimum_area", i.minimumHeightArea);
  json area = json::object();
  put(area, "id", i.area);
  if (!area.empty()) out["area"] = area;
  if (i.siteElevationM) out["snow"] = {{"site_elevation_m", *i.siteElevationM}};  // docs/lanes/regionhiro.md
  if (!flag.empty()) out["flag_lot"] = flag;
  if (!cliff.empty()) out["cliff"] = cliff;
  if (!corner.empty()) out["corner"] = corner;
  if (!height.empty()) out["height"] = height;
  if (!i.source.empty()) out["source"] = i.source;
  return out;
}

SiteOrdinanceInputs inputsOf(const json& j) {
  SiteOrdinanceInputs i;
  if (!j.is_object()) return i;
  const json flag = j.value("flag_lot", json::object()), cliff = j.value("cliff", json::object());
  const json corner = j.value("corner", json::object()), height = j.value("height", json::object());
  i.flagLot = text(flag, "is");
  i.flagLengthMm = num(flag, "length_mm");
  i.flagWidthMm = num(flag, "width_mm");
  i.cliff = text(cliff, "is");
  i.cliffHeightMm = num(cliff, "height_mm");
  i.cliffDistanceMm = num(cliff, "distance_mm");
  i.cliffSide = text(cliff, "side");
  i.cliffMeasure = text(cliff, "measure");
  i.cliffPlace = text(cliff, "place");
  i.cornerCut = text(corner, "cut");
  i.northWaterMm = num(height, "north_water_mm");
  i.northGroundHigherMm = num(height, "north_ground_higher_mm");
  i.minimumHeightArea = text(height, "minimum_area");
  i.area = text(j.value("area", json::object()), "id");
  i.source = text(j, "source");
  if (const json snow = j.value("snow", json::object()); snow.is_object() && snow.contains("site_elevation_m") &&
                                                          snow.at("site_elevation_m").is_number())
    i.siteElevationM = snow.at("site_elevation_m").get<double>();
  return i;
}

const char* kInputWhere = "入力：申請 › 敷地・配置図 › 敷地の条例の条件…（AI は set_site_ordinance）";

// The storeys (levels that are storeys).
int storeyCount(const Document& document) {
  const auto storeys = buildingStoreys(document);  // lane lawaudit1: one per storey, not RFL nor a loft's floor
  return static_cast<int>(storeys.empty() ? document.settings().levels.size() : storeys.size());
}
double groundZ(const Document& document) {
  for (const FloorLevel& l : document.settings().levels)
    if (isGroundLevelName(l.name) && l.name.find("平均") == std::string::npos) return l.elevation;
  return 0.0;
}

// Point in polygon (XY).
bool inside(const std::vector<gp_Pnt>& poly, double x, double y) {
  bool in = false;
  for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
    const double xi = poly[i].X(), yi = poly[i].Y(), xj = poly[j].X(), yj = poly[j].Y();
    if (((yi > y) != (yj > y)) && x < (xj - xi) * (y - yi) / (yj - yi) + xi) in = !in;
  }
  return in;
}
// Two convex polygons (XY) overlap with some area (separating axis; touching is not overlapping).
bool convexOverlap(const std::vector<gp_Pnt>& a, const std::vector<gp_Pnt>& b) {
  const auto separated = [](const std::vector<gp_Pnt>& p, const std::vector<gp_Pnt>& q) {
    for (std::size_t i = 0; i < p.size(); ++i) {
      const gp_Pnt& s = p[i];
      const gp_Pnt& e = p[(i + 1) % p.size()];
      const double nx = -(e.Y() - s.Y()), ny = e.X() - s.X();
      double pmin = 1e300, pmax = -1e300, qmin = 1e300, qmax = -1e300;
      for (const gp_Pnt& v : p) pmin = std::min(pmin, nx * v.X() + ny * v.Y()), pmax = std::max(pmax, nx * v.X() + ny * v.Y());
      for (const gp_Pnt& v : q) qmin = std::min(qmin, nx * v.X() + ny * v.Y()), qmax = std::max(qmax, nx * v.X() + ny * v.Y());
      const double scale = std::hypot(nx, ny);
      if (pmax <= qmin + 1.0 * scale || qmax <= pmin + 1.0 * scale) return true;
    }
    return false;
  };
  return !separated(a, b) && !separated(b, a);
}

// The width a flag lot's passage needs for its length, by the rows ({length_up_to_m, width_m}); 0: none.
// docs/lanes/kanto3.md: a row's bound is 「以下」 ("length_up_to_m": 東京都・横浜市) or 「未満」 ("length_under_m": 茨城県);
// a row with neither is the last (no bound).
double flagBound(const json& r, bool& under) {
  under = r.contains("length_under_m") && r.at("length_under_m").is_number();
  if (under) return r.at("length_under_m").get<double>();
  return r.contains("length_up_to_m") && r.at("length_up_to_m").is_number() ? r.at("length_up_to_m").get<double>() : -1;
}
double flagWidthFor(const json& rows, double lengthMm) {
  for (const auto& r : rows) {
    bool under = false;
    const double bound = flagBound(r, under);
    if (bound < 0 || (under ? lengthMm < bound * 1000 - 1e-6 : lengthMm <= bound * 1000 + 1e-6)) return num(r, "width_m") * 1000;
  }
  return 0;
}
std::string flagRowsText(const json& rows) {
  std::string out;
  double previous = 0;
  bool previousUnder = false;
  for (const auto& r : rows) {
    bool under = false;
    const double bound = flagBound(r, under);
    const bool last = bound < 0;
    const double w = num(r, "width_m");
    const std::string need = w > 0 ? "幅員 " + plain(w) + " m 以上" : std::string("上乗せなし");
    // After a 「未満」 row the next starts at 「以上」; after a 「以下」 row at 「を超え」.
    const std::string from = previous > 0 ? plain(previous) + (previousUnder ? " m 以上 " : " m を超え ") : std::string();
    if (!out.empty()) out += "、";
    out += last ? plain(previous) + (previousUnder ? " m 以上は" : " m を超えると") + need
                : "長さ " + from + plain(bound) + (under ? " m 未満は" : " m 以下は") + need;
    if (!last) previous = bound, previousUnder = under;
  }
  return out;
}

PermitCheck flagLotCheck(const Document& document, const SiteOrdinanceInputs& in, const Region& region, const json& bo) {
  const json flag = bo.value("flag_lot", json());
  if (!flag.is_object())
    return {kFlagLotItem, "未確認", region.fullName + "の路地状敷地の決まり（幅員の上乗せ）は、地域のデータにまだありません。", {}, false};
  // docs/lanes/kanto1.md (川崎市): the region's ordinance has none (read through): not applicable, said so.
  if (flag.value("none", false))
    return {kFlagLotItem, "対象外", region.fullName + "：" + text(flag, "note") + "（" + ordinanceName(region, bo) + "）。", {}, false};
  const std::string law = ordinanceName(region, bo, text(flag, "article"));
  std::string details = "決まり（" + law + "）：路地状部分（道路に通じる細い通路の部分）の" + flagRowsText(flag.value("rows", json::array())) + "。";
  const json large = flag.value("large_non_fire", json());
  // docs/lanes/ordinance2.md (北海道・埼玉県・福島県): wider for a larger floor area, whatever the structure.
  const json largeAny = flag.value("large", json());
  if (largeAny.is_object())
    details += "延べ面積 " + plain(num(largeAny, "floor_area_over_m2")) + " ㎡ を超える時は、" +
               flagRowsText(largeAny.value("rows", json::array())) + "。";
  if (large.is_object())
    details += "耐火・準耐火建築物でなく延べ面積 " + plain(num(large, "floor_area_over_m2")) + " ㎡ を超える時は、" +
               flagRowsText(large.value("rows", json::array())) + "。";
  const json storeys = bo.value("flag_lot_storeys", json());
  if (storeys.is_object()) details += text(storeys, "note") + "（" + text(storeys, "article") + "）。";
  if (in.flagLot.empty())
    return {kFlagLotItem, "未入力",
            details + "\n敷地が路地状部分だけで道路に接するか（旗竿地か）を入れます。そうなら路地状部分の長さと、いちばん狭い所の幅員も。\n" + kInputWhere,
            {}, true};
  if (in.flagLot == "no") return {kFlagLotItem, "対象外", "路地状敷地ではない（入力）。\n" + details, {}, false};
  if (!(in.flagLengthMm > 0) || !(in.flagWidthMm > 0))
    return {kFlagLotItem, "入力不足", details + "\n路地状部分の長さと幅員を入れます。\n" + kInputWhere, {}, true};
  const double totalM2 = areaTable(document).legalTotal / 1e6;
  const bool isLarge = largeAny.is_object() && totalM2 > num(largeAny, "floor_area_over_m2") + 1e-9;
  const double need = flagWidthFor((isLarge ? largeAny : flag).value("rows", json::array()), in.flagLengthMm);
  std::string state = in.flagWidthMm + 1e-6 >= need ? "参考値内" : "要確認";
  std::string line = "\nこの敷地：路地状部分の長さ " + metres(in.flagLengthMm) + "・幅員 " + metres(in.flagWidthMm) + " → 要る幅員 " +
                     (need > 0 ? metres(need) : std::string("上乗せなし")) +
                     (state == "参考値内" ? "（足りています）" : "（" + metres(need - in.flagWidthMm) + " 足りません）");
  if (isLarge) line += "。延べ面積 " + plain(totalM2) + " ㎡ は " + plain(num(largeAny, "floor_area_over_m2")) + " ㎡ を超えるので、広い方の幅員です";
  else if (largeAny.is_object() && !(totalM2 > 0)) line += "。延べ面積がまだ無いので、広い方の幅員が要るかは見ていません";
  if (large.is_object()) {
    const double total = totalM2;
    if (total > num(large, "floor_area_over_m2")) {
      const double needLarge = flagWidthFor(large.value("rows", json::array()), in.flagLengthMm);
      line += "\n延べ面積 " + plain(total) + " ㎡ は " + plain(num(large, "floor_area_over_m2")) + " ㎡ を超えます。耐火・準耐火建築物でなければ要る幅員は " +
              metres(needLarge) + "。";
      if (in.flagWidthMm + 1e-6 < needLarge) state = "要確認";
    }
  }
  if (storeys.is_object() && in.flagWidthMm < num(storeys, "width_under_m") * 1000 - 1e-6) {
    const int n = storeyCount(document);
    line += "\n幅員が " + plain(num(storeys, "width_under_m")) + " m 未満：" +
            (n == 0 ? std::string("階（レベル）がまだ無いので階数は見ていません") : "階数 " + std::to_string(n)) +
            (n > num(storeys, "max_storeys") ? "（" + plain(num(storeys, "max_storeys")) + " を超える。耐火・準耐火なら " +
                                                   plain(num(storeys, "max_storeys_fire_resistive")) + " まで：構造を確かめます）"
                                             : "（" + plain(num(storeys, "max_storeys")) + " まで建てられます）");
    if (n > num(storeys, "max_storeys")) state = "要確認";
  }
  if (state != "参考値内" && !text(flag, "exempt").empty()) line += "\n除く場合：" + text(flag, "exempt");
  return {kFlagLotItem, state, details + line + (in.source.empty() ? std::string() : "\n確認資料　" + in.source), {}, state != "参考値内"};
}

// docs/lanes/regionhiro.md: the rule's height and factor for each side (see CliffThreshold in the header).
CliffRule cliffRuleOf(const json& cliff) {
  CliffRule r;
  if (!cliff.is_object() || cliff.value("none", false) || cliff.value("by_text", false)) return r;
  r.known = true;
  r.article = text(cliff, "article");
  const auto side = [&](const char* key) {
    CliffThreshold t{num(cliff, "height_over_m"), false, num(cliff, "distance_factor")};
    const json s = cliff.value(key, json());
    if (!s.is_object()) return t;
    if (s.contains("height_min_m")) t = {num(s, "height_min_m"), true, t.factor};
    else if (s.contains("height_over_m")) t = {num(s, "height_over_m"), false, t.factor};
    if (num(s, "distance_factor") > 0) t.factor = num(s, "distance_factor");
    return t;
  };
  r.above = side("above");
  r.below = side("below");
  // docs/lanes/kanto3.md: "from": "above_toe_below_top" (a building below the cliff measured from its top).
  r.belowFromTop = text(cliff, "from") == "above_toe_below_top";
  return r;
}

PermitCheck cliffCheck(const SiteOrdinanceInputs& in, const Region& region, const json& bo) {
  const json cliff = bo.value("cliff", json());
  if (!cliff.is_object())
    return {kCliffItem, "未確認", region.fullName + "のがけの決まり（擁壁の要る範囲）は、地域のデータにまだありません。", {}, false};
  // docs/lanes/ordinance2.md (大阪府・長野県): the ordinance was read through and has no rule of a distance.
  if (cliff.value("none", false))
    return {kCliffItem, "対象外", region.fullName + "：" + text(cliff, "note") + "（" + ordinanceName(region, bo) + "）。", {}, false};
  const json words = bo.value("cliff_text", json::object());
  const CliffRule rule = cliffRuleOf(cliff);
  const std::string law = ordinanceName(region, bo, text(cliff, "article"));
  // docs/lanes/ordinance2.md (青森県・岐阜県・兵庫県): the ordinance measures in a way the inputs (height, distance from
  // the foot or the top) do not carry: its words are shown and the person compares; no number is judged.
  if (cliff.value("by_text", false)) {
    const std::string details = "決まり（" + law + "）：" + text(words, "rule") + "。";
    if (in.cliff == "no") return {kCliffItem, "対象外", "がけは無い（入力）。\n" + details, {}, false};
    if (in.cliff.empty())
      return {kCliffItem, "未入力", details + "\n敷地やそのまわりにがけ（急な斜面・段差）があるかを入れます。\n" + kInputWhere, {}, true};
    return {kCliffItem, "要確認",
            details + "\nこの決まりは測り方がほかの地域と違うので、数字では判定していません（" + text(words, "why") +
                "）。条文と断面で照らします。" + (text(words, "exempt").empty() ? std::string() : "\n" + text(words, "exempt")) +
                (in.source.empty() ? std::string() : "\n確認資料　" + in.source),
            {}, true};
  }
  // The side's rule: the side given, else (the sides the same) either; the sides differing and no side: the lower one
  // says whether any rule can reach the cliff.
  const bool sideGiven = in.cliffSide == "above" || in.cliffSide == "below";
  const CliffThreshold& use = in.cliffSide == "below" ? rule.below : rule.above;
  const double over = use.heightM * 1000, factor = use.factor;
  std::string details = "決まり（" + law + "）：" +
                        (text(words, "rule").empty() ? "高さ " + metres(over) + " を超えるがけの下端から、がけの高さの " + plain(factor) +
                                                           " 倍以内に建てる時は擁壁などを設ける"
                                                     : text(words, "rule")) + "。";
  const std::string heights = rule.sidesDiffer() ? "がけの上に建てる時は高さ " + rule.above.text() + "がけ、下に建てる時は高さ " +
                                                       rule.below.text() + "がけ"
                                                 : "高さ " + use.text() + "がけ";
  const std::string distanceWords = rule.sidesDiffer() || rule.belowFromTop
                                        ? std::string("がけから建物までの水平距離（建物ががけの上なら下端から、下なら") +
                                              (rule.belowFromTop ? "上端" : "下端") + "から）"
                                        : std::string("がけの下端から建物までの水平距離");
  if (in.cliff.empty())
    return {kCliffItem, "未入力",
            details + "\n敷地やそのまわりに" + heights + "（急な斜面・段差）があるかを入れます。あれば高さと、" + distanceWords + "も。\n" +
                kInputWhere,
            {}, true};
  if (in.cliff == "no") return {kCliffItem, "対象外", "がけは無い（入力）。\n" + details, {}, false};
  if (!(in.cliffHeightMm > 0))
    return {kCliffItem, "入力不足", details + "\nがけの高さを入れます。\n" + kInputWhere, {}, true};
  const std::string where = in.cliffSide == "above" ? "（建物はがけの上）" : in.cliffSide == "below" ? "（建物はがけの下）" : "";
  if (rule.sidesDiffer() && !sideGiven) {
    if (!rule.above.reaches(in.cliffHeightMm) && !rule.below.reaches(in.cliffHeightMm))
      return {kCliffItem, "対象外", "がけの高さ " + metres(in.cliffHeightMm) + " は、上（" + rule.above.text() + "）にも下（" +
                                         rule.below.text() + "）にも当たらないので掛かりません。\n" + details, {}, false};
    return {kCliffItem, "入力不足",
            details + "\nこの地域の決まりは、" + heights + "で、高さが違います。建物ががけの上か下かを入れます（がけの高さ " +
                metres(in.cliffHeightMm) + "）。\n" + kInputWhere,
            {}, true};
  }
  if (!use.reaches(in.cliffHeightMm))
    return {kCliffItem, "対象外",
            "がけの高さ " + metres(in.cliffHeightMm) + " は " + (use.inclusive ? metres(over) + " 未満" : metres(over) + " 以下") +
                "なので掛かりません" + where + "。\n" + details,
            {}, false};
  // docs/lanes/kanto3.md: "from": "above_toe_below_top" (a building below the cliff measured from its top).
  const bool fromTop = rule.belowFromTop && in.cliffSide == "below";
  if (!(in.cliffDistanceMm > 0))
    return {kCliffItem, "入力不足", details + "\nがけの" + (fromTop ? "上端" : "下端") + "から建物までの水平距離を入れます" + where + "。\n" + kInputWhere, {}, true};
  const double reach = in.cliffHeightMm * factor;
  std::string line = "\nこの敷地：がけの高さ " + metres(in.cliffHeightMm) + "、" + (fromTop ? "上端" : "下端") + "から建物まで " +
                     metres(in.cliffDistanceMm) + where +
                     "。範囲（高さ×" + plain(factor) + "）は " + metres(reach) + "。";
  if (in.cliffDistanceMm > reach + 1e-6)
    return {kCliffItem, "対象外", details + line + "\n範囲の外なので掛かりません。", {}, false};
  std::string state;
  if (in.cliffMeasure == "retaining_wall") {
    state = "参考値内";
    line += "\n範囲の中：擁壁を設ける（入力）。擁壁の高さ・構造・水抜穴は見ていません（擁壁は配置図の排水・擁壁で描きます）。";
  } else if (in.cliffMeasure == "exempt") {
    state = "要確認";
    line += "\n範囲の中：除く場合に当たる（入力）。当たる事を資料で確かめます。";
  } else {
    state = "要確認";
    line += "\n範囲の中です。擁壁などを設けるか、除く場合に当たるかを決めて入れます。";
  }
  if (!text(words, "exempt").empty()) line += "\n" + text(words, "exempt");
  return {kCliffItem, state, details + line + (in.source.empty() ? std::string() : "\n確認資料　" + in.source), {}, state != "参考値内"};
}

PermitCheck cornerCheck(const Document& document, const SiteOrdinanceInputs& in, const Region& region, const json& bo) {
  const json corner = bo.value("corner_cut", json());
  if (!corner.is_object())
    return {kCornerItem, "未確認", region.fullName + "の角敷地の隅切りの決まりは、地域のデータにまだありません。", {}, false};
  if (corner.value("none", false))
    return {kCornerItem, "対象外", region.fullName + "：" + text(corner, "note") + "（" + ordinanceName(region, bo) + "）。", {}, false};
  const json words = bo.value("corner_text", json::object());
  const std::string law = ordinanceName(region, bo, text(corner, "article"));
  std::string details = "決まり（" + law + "）：" + text(words, "rule") + "。" +
                        (text(words, "exempt").empty() ? std::string() : text(words, "exempt") + "。");
  // docs/lanes/ordinance2.md: 「隅角をはさむ辺の長さ 2 m」 (leg_m) or 「底辺 2 m」 (base_m); no height given: all heights.
  const bool byLeg = num(corner, "leg_m") > 0;
  const std::string cutWords = byLeg ? "隅角をはさむ辺 " + plain(num(corner, "leg_m")) + " m の二等辺三角形"
                                     : "底辺 " + plain(num(corner, "base_m")) + " m の二等辺三角形";
  const std::string partWords = num(corner, "clear_above_m") > 0 ? "建物（地盤から " + plain(num(corner, "clear_above_m")) + " m までの部分）"
                                                                 : std::string("建物");
  const std::string wideWords =
      corner.value("either_road", false)              ? "どの道路も幅員が " + plain(num(corner, "road_width_under_m")) + " m 以上"
      : num(corner, "other_road_width_under_m") > 0 ? "幅員が " + plain(num(corner, "road_width_under_m")) + " m 未満と " +
                                                          plain(num(corner, "other_road_width_under_m")) + " m 未満の組でない"
                                                    : "幅員が " + plain(num(corner, "road_width_under_m")) + " m 以上の道路がある";
  if (!document.settings().siteBoundary)
    return {kCornerItem, "敷地境界待ち", "敷地境界と道路を登録すると、道路の交わる角を探します。\n" + details, {}, false};
  const auto corners = siteCorners(document, region);
  if (corners.empty())
    return {kCornerItem, "対象外", "道路が交わる敷地の角がありません（道路の辺が隣り合っていない）。角敷地なら、2 本目の道路も「道路・接道」で入れます。\n" + details, {}, false};
  std::string state = "参考値内";
  std::string lines;
  bool anyNeeded = false;
  int n = 0;
  for (const SiteCorner& c : corners) {
    lines += "\n角 " + std::to_string(++n) + "：(" + plain(c.at.X()) + ", " + plain(c.at.Y()) + ") の内角 " + plain(c.angleDeg) + "°、道路の幅員 " +
             (c.widthA > 0 ? metres(c.widthA) : std::string("未入力")) + "・" + (c.widthB > 0 ? metres(c.widthB) : std::string("未入力"));
    if (!(c.widthA > 0) || !(c.widthB > 0)) {
      lines += " → 幅員が未入力で決められません（道路・接道で入れます）";
      state = "要確認";
      continue;
    }
    if (!c.needsCut) {
      lines += " → 掛からない（" + std::string(c.angleDeg >= num(corner, "angle_under_deg") ? "内角が " + plain(num(corner, "angle_under_deg")) + "° 以上"
                                                                                           : wideWords) + "）";
      continue;
    }
    anyNeeded = true;
    lines += " → 隅切り（" + cutWords + "）が要ります";
    if (c.buildingInside) {
      lines += "。" + partWords + "が隅切りに入っています";
      state = "要確認";
    } else if (!c.buildingKnown) {
      lines += "。建物がまだ無いので、隅切りに入るかは見ていません";
    } else {
      lines += "。建物は隅切りに入っていません";
    }
  }
  if (anyNeeded) {
    if (in.cornerCut == "yes") lines += "\n隅切りを道路状にする（入力）。配置図に隅切りを描きます。";
    else {
      lines += in.cornerCut == "no" ? "\n隅切りを設けない（入力）：条例に合いません。" : "\n隅切りを道路状にするかを入れます。";
      state = "要確認";
    }
  }
  if (state == "参考値内" && !anyNeeded) state = "対象外";
  return {kCornerItem, state, details + lines + "\n" + kInputWhere, {}, state == "要確認"};
}

// A kanji or Arabic (half/full width) number at the start of `s` (UTF-8): its value and its length in bytes.
std::pair<int, std::size_t> leadingNumber(const std::string& s) {
  static const std::vector<std::pair<std::string, int>> kanji = {{"一", 1}, {"二", 2}, {"三", 3}, {"四", 4}, {"五", 5},
                                                                 {"六", 6}, {"七", 7}, {"八", 8}, {"九", 9}, {"十", 10}};
  std::size_t at = 0;
  int value = 0, current = 0;
  bool any = false, isKanji = false;
  while (at < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[at]);
    if (c >= '0' && c <= '9' && !isKanji) {
      value = value * 10 + (c - '0');
      ++at;
      any = true;
      continue;
    }
    // Full-width digits: EF BC 90..99.
    if (!isKanji && at + 2 < s.size() + 0 && c == 0xEF && static_cast<unsigned char>(s[at + 1]) == 0xBC) {
      const unsigned char d = static_cast<unsigned char>(s[at + 2]);
      if (d >= 0x90 && d <= 0x99) {
        value = value * 10 + (d - 0x90);
        at += 3;
        any = true;
        continue;
      }
    }
    bool matched = false;
    if (value == 0 || isKanji)
      for (const auto& [k, v] : kanji)
        if (s.compare(at, k.size(), k) == 0) {
          isKanji = true;
          if (v == 10) current = (current == 0 ? 1 : current) * 10, value += current, current = 0;
          else current = v;
          at += k.size();
          matched = any = true;
          break;
        }
    if (!matched) break;
  }
  if (isKanji) value += current;
  return {any ? value : 0, any ? at : 0};
}

// The region's name taken off the front of an address.
std::string afterRegion(const std::string& address, const Region* region) {
  if (!region) return address;
  for (const std::string& name : {region->fullName, region->name})
    if (!name.empty()) {
      const auto at = address.find(name);
      if (at != std::string::npos) return address.substr(at + name.size());
    }
  return address;
}

std::string zoneName(const std::string& code) {
  for (const auto& [c, name] : heightZoneChoices())
    if (c == code) return name;
  return code;
}

std::string chomeText(int n) {
  static const char* kanji[] = {"", "一", "二", "三", "四", "五", "六", "七", "八", "九", "十"};
  return (n >= 1 && n <= 10 ? std::string(kanji[n]) : std::to_string(n)) + "丁目";
}

}  // namespace

namespace {
const RegionSubArea* chosenArea(const RegionSubAreas& parts, const std::string& id);  // docs/lanes/kanto2.md (below)
PermitCheck subAreaCheck(const Document& document, const Region& region);
PermitCheck energyZoneCheck(const Document& document);  // docs/lanes/regionhiro.md (below)
PermitCheck snowCheck(const Document& document);
}  // namespace

bool CliffThreshold::reaches(double cliffHeightMm) const {
  const double t = heightM * 1000;
  return inclusive ? cliffHeightMm + 1e-6 >= t : cliffHeightMm > t + 1e-6;
}
std::string CliffThreshold::text() const { return metres(heightM * 1000) + (inclusive ? " 以上の" : " を超える"); }
bool CliffRule::sidesDiffer() const {
  return std::abs(above.heightM - below.heightM) > 1e-9 || above.inclusive != below.inclusive || std::abs(above.factor - below.factor) > 1e-9;
}
CliffRule siteCliffRule(const Document& document) {
  const json bo = rawOf(ordinanceRegionOf(document), "building_ordinance");
  if (!bo.is_object() || bo.value("unknown", false)) return {};
  return cliffRuleOf(bo.value("cliff", json()));
}

SiteOrdinanceInputs siteOrdinanceInputs(const Document& document) {
  const auto& site = document.settings().siteBoundary;
  const Object* outline = site ? document.find(site->outline) : nullptr;
  if (!outline) return {};
  const auto it = outline->attributes.find(kAttribute);
  if (it == outline->attributes.end()) return {};
  return inputsOf(json::parse(it->second, nullptr, false));
}

std::string cliffPlanNote(const Document& document) {
  const SiteOrdinanceInputs in = siteOrdinanceInputs(document);
  if (in.cliff != "yes") return {};
  return "がけ：高さ " + (in.cliffHeightMm > 0 ? metres(in.cliffHeightMm) : std::string("未入力")) + "、位置 " +
         (in.cliffPlace.empty() ? std::string("未入力") : in.cliffPlace);
}

std::string cliffSectionNote(const Document& document) {
  const SiteOrdinanceInputs in = siteOrdinanceInputs(document);
  if (in.cliff != "yes") return {};
  const CliffRule rule = siteCliffRule(document);
  const std::string from = rule.belowFromTop && in.cliffSide == "below"  ? "がけの上端から建物まで "
                           : rule.belowFromTop && in.cliffSide.empty() ? "がけから建物まで "
                                                                       : "がけの下端から建物まで ";
  return "がけ：高さ " + (in.cliffHeightMm > 0 ? metres(in.cliffHeightMm) : std::string("未入力")) + "、" + from +
         (in.cliffDistanceMm > 0 ? metres(in.cliffDistanceMm) : std::string("未入力")) + "、建物は" +
         (in.cliffSide == "above" ? "がけの上" : in.cliffSide == "below" ? "がけの下" : "がけの上か下か未入力") + "。位置：" +
         (in.cliffPlace.empty() ? std::string("未入力") : in.cliffPlace) + "（入力した値。がけの線は描いていない）";
}

std::string siteOrdinanceInputsJson(const SiteOrdinanceInputs& inputs) { return inputsAsJson(inputs).dump(); }

Status setSiteOrdinance(Modeler& modeler, const std::string& patchJson) {
  const Document& document = modeler.document();
  const auto& site = document.settings().siteBoundary;
  if (!site) return Status::failure("敷地境界を先に登録します");
  const Object* outline = document.find(site->outline);
  if (!outline) return Status::failure("敷地境界の輪郭が見つかりません");
  if (outline->locked) return Status::failure("The object is locked");
  const json patch = json::parse(patchJson, nullptr, false);
  if (!patch.is_object()) return Status::failure("敷地の条例の条件は JSON のオブジェクトで渡します");
  json current = inputsAsJson(siteOrdinanceInputs(document));
  static const std::map<std::string, std::vector<std::string>> keys = {
      {"flag_lot", {"is", "length_mm", "width_mm"}},
      {"cliff", {"is", "height_mm", "distance_mm", "side", "measure", "place"}},
      {"corner", {"cut"}},
      {"height", {"north_water_mm", "north_ground_higher_mm", "minimum_area"}},
      {"area", {"id"}}};  // docs/lanes/kanto2.md
  const auto choice = [](const std::string& key, const std::string& v) {
    if (key == "is" || key == "cut" || key == "minimum_area") return v.empty() || v == "yes" || v == "no";
    if (key == "side") return v.empty() || v == "above" || v == "below";
    if (key == "measure") return v.empty() || v == "retaining_wall" || v == "exempt" || v == "none";
    if (key == "id") return true;  // checked against the region's parts below
    return false;
  };
  for (const auto& [section, value] : patch.items()) {
    if (section == "source") {
      if (!value.is_string()) return Status::failure("source は文字で渡します");
      const std::string s = value.get<std::string>();
      if (s.size() > 300 || s.find('\n') != std::string::npos) return Status::failure("確認資料は1行、100 字までです");
      if (s.empty()) current.erase("source");
      else current["source"] = s;
      continue;
    }
    if (section == "snow") {  // docs/lanes/regionhiro.md: the site's height above sea level (m; may be 0 or below)
      if (!value.is_object()) return Status::failure("snow はオブジェクトで渡します");
      json merged = current.value("snow", json::object());
      for (const auto& [key, v] : value.items()) {
        if (key != "site_elevation_m") return Status::failure("snow に " + key + " はありません（site_elevation_m）");
        if (v.is_null()) {
          merged.erase(key);
          continue;
        }
        if (!v.is_number() || !(v.get<double>() >= -500) || v.get<double>() > 4000)
          return Status::failure("snow.site_elevation_m は敷地の標高（m、-500〜4,000）です。消す時は null");
        merged[key] = v.get<double>();
      }
      if (merged.empty()) current.erase("snow");
      else current["snow"] = merged;
      continue;
    }
    const auto known = keys.find(section);
    if (known == keys.end())
      return Status::failure("敷地の条例の条件に " + section + " はありません（flag_lot・cliff・corner・height・area・snow・source）");
    if (!value.is_object()) return Status::failure(section + " はオブジェクトで渡します");
    json merged = current.value(section, json::object());
    for (const auto& [key, v] : value.items()) {
      if (std::find(known->second.begin(), known->second.end(), key) == known->second.end())
        return Status::failure(section + " に " + key + " はありません");
      if (key == "place") {  // lane tablefix 9: free words, one line
        if (!v.is_string()) return Status::failure("cliff.place は文字で渡します");
        const std::string s = v.get<std::string>();
        if (s.size() > 180 || s.find('\n') != std::string::npos) return Status::failure("がけの位置は1行、60 字までです");
        if (s.empty()) merged.erase(key);
        else merged[key] = s;
        continue;
      }
      if (key.size() > 3 && key.compare(key.size() - 3, 3, "_mm") == 0) {
        if (v.is_null()) {
          merged.erase(key);
          continue;
        }
        if (!v.is_number() || !(v.get<double>() >= 0) || v.get<double>() > 1.0e6)
          return Status::failure(section + "." + key + " は 0 以上の mm の数（1,000 m まで）です");
        if (v.get<double>() == 0) merged.erase(key);
        else merged[key] = v.get<double>();
        continue;
      }
      if (!v.is_string() || !choice(key, v.get<std::string>()))
        return Status::failure(section + "." + key + " の値が違います（" +
                               std::string(key == "side" ? "above / below / \"\"" : key == "measure" ? "retaining_wall / exempt / none / \"\""
                                                                                                    : "yes / no / \"\"") + "）");
      if (v.get<std::string>().empty()) merged.erase(key);
      else merged[key] = v.get<std::string>();
    }
    if (merged.empty()) current.erase(section);
    else current[section] = merged;
  }
  // docs/lanes/kanto2.md: a part of the city must be one of the region's.
  if (const std::string id = text(current.value("area", json::object()), "id"); !id.empty()) {
    const RegionSubAreas parts = regionSubAreas(regionOf(document));
    if (!chosenArea(parts, id)) {
      std::string ids;
      for (const RegionSubArea& a : parts.areas) ids += (ids.empty() ? "" : " / ") + a.id;
      return Status::failure("area.id は敷地の地域の区域から選びます（" + (ids.empty() ? std::string("この地域は市の中で分かれない") : ids) + "）");
    }
  }
  return modeler.setAttribute({site->outline}, kAttribute, current.empty() ? std::string() : current.dump());
}

std::vector<SiteCorner> siteCorners(const Document& document) {
  const Region* region = ordinanceRegionOf(document);
  return region ? siteCorners(document, *region) : siteCorners(document, Region{});
}

std::vector<SiteCorner> siteCorners(const Document& document, const Region& region) {
  std::vector<SiteCorner> out;
  const auto& site = document.settings().siteBoundary;
  if (!site) return out;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry) return out;
  const json bo = rawOf(&region, "building_ordinance");
  const json rule = bo.is_object() ? bo.value("corner_cut", json()) : json();
  const bool hasRule = rule.is_object() && !rule.value("none", false);
  const auto roads = document.siteRoadEdges(*geometry);
  const auto& poly = geometry->vertices;
  // The building's parts low enough to stand in the cut (their plan boxes).
  // No height in the rule (docs/lanes/ordinance2.md): the whole building.
  const double clearM = hasRule ? num(rule, "clear_above_m") : 0;
  const double clear = hasRule && !(clearM > 0) ? 1e12 : groundZ(document) + clearM * 1000;
  std::vector<std::vector<gp_Pnt>> parts;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end()) continue;
    const std::string kind = k->second;
    if (kind != "wall" && kind != "column" && kind != "balcony" && kind != "canopy" && kind != "roof" && kind != "slab" &&
        kind != "stair")
      continue;
    const Bnd_Box box = document.worldBounds(o);
    if (box.IsVoid() || box.CornerMin().Z() >= clear) continue;
    const gp_Pnt lo = box.CornerMin(), hi = box.CornerMax();
    parts.push_back({gp_Pnt(lo.X(), lo.Y(), 0), gp_Pnt(hi.X(), lo.Y(), 0), gp_Pnt(hi.X(), hi.Y(), 0), gp_Pnt(lo.X(), hi.Y(), 0)});
  }
  for (std::size_t i = 0; i < roads.size(); ++i)
    for (std::size_t j = i + 1; j < roads.size(); ++j) {
      const auto& a = roads[i].edge;
      const auto& b = roads[j].edge;
      for (int ai = 0; ai < 2; ++ai)
        for (int bi = 0; bi < 2; ++bi) {
          if (a[ai].Distance(b[bi]) > 1.0) continue;
          const gp_Pnt p = a[ai], pa = a[1 - ai], pb = b[1 - bi];
          gp_Vec ua(pa.X() - p.X(), pa.Y() - p.Y(), 0), ub(pb.X() - p.X(), pb.Y() - p.Y(), 0);
          if (ua.Magnitude() < 1 || ub.Magnitude() < 1) continue;
          ua.Normalize();
          ub.Normalize();
          double angle = std::acos(std::clamp(ua.Dot(ub), -1.0, 1.0)) * 180.0 / kPi;
          gp_Vec bis = ua + ub;
          if (bis.Magnitude() > 1e-9) {
            bis.Normalize();
            if (!inside(poly, p.X() + bis.X() * 10, p.Y() + bis.Y() * 10)) angle = 360 - angle;
          }
          SiteCorner c;
          c.at = p;
          c.angleDeg = angle;
          c.widthA = roads[i].road ? roads[i].road->widthMm : 0;
          c.widthB = roads[j].road ? roads[j].road->widthMm : 0;
          if (hasRule) {
            const double under = num(rule, "road_width_under_m") * 1000;
            // Both under the width; or (docs/lanes/ordinance2.md) either one (福島県), or one under it and the other
            // under a second width (大阪府: 6 m と 10 m).
            const double other = num(rule, "other_road_width_under_m") * 1000;
            const double narrow = std::min(c.widthA, c.widthB), wide = std::max(c.widthA, c.widthB);
            c.needsCut = c.widthA > 0 && c.widthB > 0 && narrow < under - 1e-6 &&
                         (rule.value("either_road", false) || wide < std::max(under, other) - 1e-6) &&
                         angle < num(rule, "angle_under_deg") - 1e-6;
            if (c.needsCut) {
              const double half = angle * kPi / 360.0;
              const double leg = num(rule, "leg_m") > 0 ? num(rule, "leg_m") * 1000 : num(rule, "base_m") * 1000 / (2 * std::sin(half));
              c.triangle = {gp_Pnt(p.X(), p.Y(), 0), gp_Pnt(p.X() + ua.X() * leg, p.Y() + ua.Y() * leg, 0),
                            gp_Pnt(p.X() + ub.X() * leg, p.Y() + ub.Y() * leg, 0)};
              c.buildingKnown = !parts.empty();
              for (const auto& part : parts) c.buildingInside = c.buildingInside || convexOverlap(c.triangle, part);
            }
          }
          out.push_back(std::move(c));
        }
    }
  return out;
}

AddressChome addressChome(const std::string& address) {
  AddressChome out;
  const std::string tail = afterRegion(address, regionOfAddress(address));
  // 「太子堂二丁目…」: the number before 丁目.
  const std::string mark = "丁目";
  if (const auto at = tail.find(mark); at != std::string::npos) {
    for (std::size_t start = 0; start < at; ++start) {
      if ((static_cast<unsigned char>(tail[start]) & 0xC0) == 0x80) continue;  // inside a character
      const auto [value, length] = leadingNumber(tail.substr(start, at - start));
      if (value > 0 && start + length == at) {
        out.town = tail.substr(0, start);
        out.chome = value;
        return out;
      }
    }
  }
  // 「太子堂2-3-4」「太子堂２番地」: the first number after the town's name.
  for (std::size_t start = 0; start < tail.size(); ++start) {
    if ((static_cast<unsigned char>(tail[start]) & 0xC0) == 0x80) continue;
    const auto [value, length] = leadingNumber(tail.substr(start));
    if (value > 0 && start > 0) {
      const unsigned char c = static_cast<unsigned char>(tail[start]);
      if (c >= '0' && c <= '9' || c == 0xEF) {
        out.town = tail.substr(0, start);
        out.chome = value;
      }
      return out;
    }
  }
  return out;
}

double flagLotWidthFor(const std::string& rowsJson, double lengthMm) {
  return flagWidthFor(json::parse(rowsJson, nullptr, false), lengthMm);
}
std::string flagLotRowsText(const std::string& rowsJson) { return flagRowsText(json::parse(rowsJson, nullptr, false)); }

PermitCheck fireAreaCheck(const Document& document) {
  const Region* region = regionOf(document);
  const json law22 = rawOf(region, "law22_area"), areas = rawOf(region, "new_fire_rule_areas");
  const auto outline = projectOutline(document);
  const auto value = [&](const char* key) { return outline.count(key) ? outline.at(key) : std::string(); };
  const std::string zone = strictFireZone(document), address = value("address");
  const std::string zoneText = zone.empty() ? "未入力" : projectOutlineText("fire_zone", zone);
  if (!region)
    return {kFireAreaItem, "未確認", "敷地の地域が分からないので、法22条区域・新たな防火規制の区域は照らしていません。計画概要の「防火地域」（" + zoneText +
                                        "）のまま防火の照合をします。", {}, false};
  if (!law22.is_object() && !areas.is_object())
    return {kFireAreaItem, "未確認",
            region->fullName + "の法22条区域・新たな防火規制などの区域は、地域のデータにまだありません。計画概要の「防火地域」（" + zoneText +
                "）のまま防火の照合をします（区市の都市計画・告示で確かめます）。",
            {}, false};
  std::string details;
  bool missing = false, review = false;
  const auto worse = [&](const std::string& s) { (s == "未入力" ? missing : review) = true; };
  details += "計画概要の防火地域　" + zoneText;
  if (law22.is_object()) {
    details += "\n法22条区域（" + lawOf(law22.value("source", json())) + "）：" + text(law22, "text") + "。";
    if (text(law22, "rule") == "figure") {  // docs/lanes/kanto2.md (相模原市): the area is on a figure only
      details += "\n→ 区域は図で示されていて、地名地番からは決められません。" + text(law22, "where") +
                 "で確かめ、計画概要の「防火地域」に入れます（法22条区域なら「指定なし（法22条区域）」）。";
      worse(zone.empty() ? "未入力" : "要確認");
    } else if (text(law22, "rule") == "outside_fire_districts") {
      if (zone.empty()) {
        details += "\n→ 防火地域・準防火地域でなければ法22条区域です。計画概要の「防火地域」を都市計画図で確かめて入れます。";
        worse("未入力");
      } else if (zone == "fire" || zone == "quasi_fire") {
        details += "\n→ " + zoneText + "なので、法22条区域の決まりではなく " + zoneText + "の決まりで照らします。";
      } else if (zone == "article22") {
        details += "\n→ 入力（法22条区域）と合っています。";
      } else {
        details += "\n→ 防火・準防火の指定が無い所は法22条区域です。計画概要の「防火地域」を「指定なし（法22条区域）」にします。";
        worse("要確認");
      }
    }
  }
  if (areas.is_object()) {
    const json src = areas.value("source", json());
    // Lane sitedraw: a region's own name for its rule (横浜市「不燃化推進地域」); 東京都 is 「新たな防火規制」.
    const std::string ruleName = text(areas, "name").empty() ? std::string("新たな防火規制") : text(areas, "name");
    details += "\n" + ruleName + "（" + lawOf(src) + "）：" + text(areas, "rule") + "。";
    const AddressChome where = addressChome(address);
    // Lane sitedraw (横浜市): an area that is a whole town without 丁目 (「旭ケ丘」) or a town's part (「各一部」) is
    // matched on the address's town (after the region's name, ヶ read as ケ) whatever number follows.
    const auto plain = [](std::string s) {
      for (std::size_t at; (at = s.find("ヶ")) != std::string::npos;) s.replace(at, std::string("ヶ").size(), "ケ");
      return s;
    };
    const std::string tail = plain(afterRegion(address, regionOfAddress(address)));
    const json* townMatch = nullptr;
    const json areaList = areas.value("areas", json::array());  // named: townMatch points into it
    for (const auto& a : areaList)
      if (!a.contains("chome") && !text(a, "town").empty() && tail.rfind(plain(text(a, "town")), 0) == 0) townMatch = &a;
    if (address.empty()) {
      details += "\n→ 計画概要の地名地番を入れると、区域の候補か分かります。";
      worse("未入力");
    } else if (townMatch) {
      const std::string place = text(*townMatch, "town");
      if (zone == "fire") {
        details += "\n→ " + place + "は区域の一覧にありますが、" +
                   (text(areas, "in_fire_district").empty() ? std::string("防火地域です") : text(areas, "in_fire_district")) + "。";
      } else {
        details += "\n→ " + place + "は区域の" + std::string(townMatch->value("part", false) ? "候補です（" : "一覧にあります（") +
                   text(*townMatch, "area") + (text(*townMatch, "from").empty() ? "" : "、" + text(*townMatch, "from") + " から") + "）。" +
                   (townMatch->value("part", false) ? text(areas, "partial_note") : text(areas, "whole_note")) + "。" +
                   (text(areas, "applies").empty() ? "区域なら、延べ面積 500 ㎡ 以下でも準耐火建築物相当以上にします。" : text(areas, "applies") + "。");
        if (const json page = areas.value("page", json()); page.is_object())
          details += "\n区域図：" + text(page, "title") + "（" + text(page, "url") + "）";
        worse("要確認");
      }
    } else if (where.chome == 0) {
      details += "\n→ 地名地番（" + address + "）から丁目を読めません。「〇〇二丁目」か「〇〇2-3」の形で入れると、区域の候補か分かります。";
      worse("要確認");
    } else {
      std::string from;
      const json* entry = nullptr;
      const json list = areas.value("areas", json::array());
      for (const auto& a : list) {
        if (plain(text(a, "town")) != plain(where.town)) continue;
        for (const auto& c : a.value("chome", json::array()))
          if (c.is_number_integer() && c.get<int>() == where.chome) from = text(a, "from"), entry = &a;
      }
      const std::string place = where.town + chomeText(where.chome);
      // Lane sitedraw: the region's own words when its data has them (横浜市); 東京都's otherwise.
      // A whole 丁目 of a region whose data tells whole from part (横浜市); 東京都's list is of candidates only.
      const bool wholeListed = entry && !entry->value("part", false) && !text(areas, "whole_note").empty();
      const std::string note = wholeListed ? text(areas, "whole_note") : text(areas, "partial_note");
      if (from.empty()) {
        details += "\n→ " + place + "は区域の一覧（" + std::to_string(list.size()) + " 件）にありません。";
      } else if (zone == "fire") {
        details += "\n→ " + place + "は区域の一覧にありますが（" + from + " から）、" +
                   (text(areas, "in_fire_district").empty() ? std::string("防火地域なので第7条の3（準防火地域の決まり）は掛かりません")
                                                            : text(areas, "in_fire_district")) + "。";
      } else {
        details += "\n→ " + place + "は区域の" + (wholeListed ? "一覧にあります（" : "候補です（") +
                   (entry && !text(*entry, "area").empty() ? text(*entry, "area") + "、" : std::string()) + from + " から）。" + note + "。" +
                   (text(areas, "applies").empty() ? std::string("区域なら、延べ面積 500 ㎡ 以下でも準耐火建築物相当以上にします")
                                                   : text(areas, "applies")) + "。";
        if (const json page = areas.value("page", json()); page.is_object())
          details += "\n区域図：" + text(page, "title") + "（" + text(page, "url") + "）";
        worse("要確認");
      }
    }
  }
  details += "\n入力：計画概要の「防火地域」「地名地番」。";
  return {kFireAreaItem, missing ? "未入力" : review ? "要確認" : "参考値内", details, {}, missing || review};
}

std::vector<PermitCheck> buildingOrdinanceChecks(const Document& document, const Region& of) {
  std::vector<PermitCheck> out;
  const Region* region = &of;
  {
    const json bo = rawOf(region, "building_ordinance");
    if (bo.is_object() && bo.value("unknown", false)) {
      // docs/lanes/kanto3.md: the city takes the prefecture's key away until it is known whether it reaches the city.
      for (const char* item : {kFlagLotItem, kCliffItem, kCornerItem})
        out.push_back({item, "未確認", region->fullName + "：" + text(bo, "note") + "。がけ・路地状・角敷地の条例の値は照らしていません。", {}, false});
    } else if (!bo.is_object()) {
      for (const char* item : {kFlagLotItem, kCliffItem, kCornerItem})
        out.push_back({item, "未確認", region->fullName + "の建築の条例（がけ・路地状・角敷地）は、地域のデータにまだありません。", {}, false});
    } else {
      const SiteOrdinanceInputs in = siteOrdinanceInputs(document);
      out.push_back(flagLotCheck(document, in, *region, bo));
      out.push_back(cliffCheck(in, *region, bo));
      if (in.cliff == "yes")  // lane tablefix 9
        out.back().details += in.cliffPlace.empty() ? "\nがけの位置：未入力（配置図・断面図の注に「未入力」と出ます）。" : "\nがけの位置：" + in.cliffPlace + "（配置図・断面図の注に出ます）。";
      out.push_back(cornerCheck(document, in, *region, bo));
    }
  }
  return out;
}

namespace {
// The prefecture's rows for a town whose own ordinance is not checked: never 「参考値内」, and 「対象外」 only where the
// person's own answer or the site itself says so (no cliff, not a flag lot, no corner), whatever the ordinance.
std::vector<PermitCheck> prefectureOrdinanceChecks(const Document& document, const PrefectureOrdinance& p) {
  std::vector<PermitCheck> out = buildingOrdinanceChecks(document, *p.region);
  const SiteOrdinanceInputs in = siteOrdinanceInputs(document);
  const json bo = rawOf(p.region, "building_ordinance");
  for (PermitCheck& c : out) {
    if (c.state == "未確認") continue;  // the prefecture's own value is not in the data either: said there
    const bool flag = c.item == kFlagLotItem, cliff = c.item == kCliffItem;
    const json rule = bo.is_object() ? bo.value(flag ? "flag_lot" : cliff ? "cliff" : "corner_cut", json()) : json();
    const bool none = rule.is_object() && rule.value("none", false);
    const bool byFact = flag    ? in.flagLot == "no"
                        : cliff ? in.cliff == "no"
                                : document.settings().siteBoundary && siteCorners(document, *p.region).empty();
    if (c.state == "対象外" && !byFact) {
      c.state = none ? "未確認" : "要確認";
      c.attention = !none;
      c.details += none ? "\n→ 都道府県の条例には無くても、市町村の条例にあることがあるので、対象外とは言いません。"
                        : "\n→ 都道府県の条例では掛かりませんが、市町村の条例を確かめるまで対象外とは言いません。";
    } else if (c.state == "参考値内") {
      c.state = "要確認";
      c.attention = true;
      c.details += "\n→ 都道府県の条例の値には合っていますが、市町村の条例を確かめるまで参考値内とは言いません。";
    }
    c.details += "\n" + p.caution;
  }
  return out;
}
}  // namespace

std::vector<PermitCheck> siteOrdinanceChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const Region* region = regionOf(document);
  if (region) out = buildingOrdinanceChecks(document, *region);
  // docs/lanes/ordinance2.md §7: the prefecture's ordinance, where the town has no file.
  else if (const PrefectureOrdinance p = prefectureOrdinanceOf(document); p.region) out = prefectureOrdinanceChecks(document, p);
  if (region && !regionSubAreas(region).areas.empty()) out.push_back(subAreaCheck(document, *region));  // docs/lanes/kanto2.md
  // docs/lanes/regionhiro.md: only where the region's data has them (a region without says so in 地域のデータ's items).
  if (region) {
    bool zoneData = rawOf(region, "energy_zone").is_object() && !rawOf(region, "energy_zone").value("unknown", false);
    for (const RegionSubArea& a : regionSubAreas(region).areas) zoneData = zoneData || a.energyZone > 0;
    if (zoneData) out.push_back(energyZoneCheck(document));
  }
  // Lane houses6b (C-3): a snow depth the person gave is told where the region has no data file too.
  if (siteSnow(document).hasData || snowSetting(document).given) out.push_back(snowCheck(document));
  out.push_back(fireAreaCheck(document));
  for (PermitCheck& c : twoZoneChecks(document)) out.push_back(std::move(c));  // lane twozones1
  return out;
}

void addBasementDwellingCheck(const Document& document, std::vector<PermitCheck>& out) {
  const AreaTable areas = areaTable(document);
  std::set<std::string> basements;
  for (const AreaRow& r : areas.rows)
    if (r.enclosedKnown && (r.judgement.basement || r.basement)) basements.insert(r.level);
  if (basements.empty()) return;
  const Region* region = regionOf(document);
  const json rule = rawOf(region, "basement_dwelling");
  if (!rule.is_object()) {
    out.push_back({kBasementDwellingItem, "未確認",
                   (region ? region->fullName : std::string("この敷地の市町村")) +
                       "に、地階の住戸の居室を地上の階に設ける決まり（世田谷区斜面地条例 第9条など）があるかは、地域のデータにまだありません。",
                   {}, false});
    return;
  }
  const std::string law = lawOf(rule.value("source", json()));
  std::string details = "決まり（" + law + "）：" + text(rule, "rule") + "。";
  const std::string zone = siteHeightConditions(document).zone;
  const auto zones = rule.value("zones", std::vector<std::string>());
  const StraddledZones straddled = straddledZones(document);  // lane twozones1: the other part may be in one of its zones
  const bool other = straddled.two && (straddled.zone[1].empty() || std::find(zones.begin(), zones.end(), straddled.zone[1]) != zones.end());
  if (!zone.empty() && !other && std::find(zones.begin(), zones.end(), zone) == zones.end()) {
    out.push_back({kBasementDwellingItem, "対象外", "用途地域（" + zoneName(zone) + "）は、この決まりの地域の外です。\n" + details, {}, false});
    return;
  }
  const std::string mainUse = areas.dwelling.mainUse;
  const std::string kind = dwellingUseKind(mainUse);
  if (!mainUse.empty() && kind != "住宅") {
    out.push_back({kBasementDwellingItem, "対象外", "主要用途「" + mainUse + "」は住宅でないので、住戸はありません。\n" + details, {}, false});
    return;
  }
  std::vector<ObjectId> below;
  int above = 0;
  for (const RoomRow& r : roomSchedule(document).rows) {
    if (!r.counted) continue;
    const RoomKind* k = findRoomKind(r.kind);
    if (!k || !k->habitable) continue;
    if (basements.count(r.level)) below.push_back(r.id);
    else if (!r.level.empty()) ++above;
  }
  std::string where;
  for (const std::string& b : basements) where += (where.empty() ? "" : "・") + b;
  if (below.empty()) {
    out.push_back({kBasementDwellingItem, "対象外", "地階（" + where + "）に居室がありません。\n" + details, {}, false});
    return;
  }
  details += "\nこの建物：地階（" + where + "）の居室 " + std::to_string(below.size()) + " 室、地階でない階の居室 " + std::to_string(above) +
             " 室（一戸建てを 1 つの住戸として数えた。室の種類で居室かを見ています）。";
  if (zone.empty()) details += "\n用途地域が未入力：決まりの地域（住居系）なら掛かります。";
  if (above > 0) {
    out.push_back({kBasementDwellingItem, "参考値内", details + "\n→ 地上の階に居室が 1 以上あります（掛かる時も合っています）。", {}, false});
    return;
  }
  details += "\n→ 地上の階に居室がありません。居室の 1 以上を地階以外の階に設けるか、ただし書きに当たるかを確かめます。\n" + text(rule, "exempt");
  out.push_back({kBasementDwellingItem, "要確認", details, below, true});
}

std::optional<HeightDistrictRule> siteHeightDistrictRule(const Document& document) {
  return relievedHeightDistrictRule(document, siteHeightConditions(document).district);
}

std::optional<HeightDistrictRule> relievedHeightDistrictRule(const Document& document, const std::string& code) {
  auto rule = heightDistrictRule(code);
  if (!rule || rule->slant.empty()) return rule;
  const Region* region = nullptr;
  heightDistrictByCode(code, &region);
  const json districts = rawOf(region, "height_districts");
  const json relief = districts.is_object() ? districts.value("relief", json()) : json();
  if (!relief.is_object()) return rule;
  const SiteOrdinanceInputs in = siteOrdinanceInputs(document);
  const double shift = relief.value("water_half_width", false) && in.northWaterMm > 0 ? in.northWaterMm / 2 : 0;
  const double edge = num(relief, "lower_site_m") * 1000;
  const double raise = edge > 0 && in.northGroundHigherMm >= edge - 1e-6 ? (in.northGroundHigherMm - edge) * num(relief, "lower_site_factor") : 0;
  if (!(shift > 0) && !(raise > 0)) return rule;
  // The slant at d is the original's at d + shift, raised by `raise`: the pieces start shift earlier.
  const std::vector<RegionSlantSegment> original = rule->slant;
  std::vector<RegionSlantSegment> moved;
  for (std::size_t i = 0; i < original.size(); ++i) {
    if (i + 1 < original.size() && original[i + 1].fromMm - shift <= 0) continue;
    const double from = std::max(0.0, original[i].fromMm - shift);
    moved.push_back({from, slantHeightAt(original, from + shift) + raise, original[i].slope});
  }
  rule->slant = moved;
  rule->northRiseMm = moved.front().baseMm;
  return rule;
}

std::string heightDistrictReliefText(const Document& document) {
  const std::string code = siteHeightConditions(document).district;
  const Region* region = nullptr;
  if (!heightDistrictByCode(code, &region)) return {};
  const json districts = rawOf(region, "height_districts");
  const json relief = districts.is_object() ? districts.value("relief", json()) : json();
  const SiteOrdinanceInputs in = siteOrdinanceInputs(document);
  if (!relief.is_object()) {
    if (in.northWaterMm > 0 || in.northGroundHigherMm > 0)
      return "緩和：" + region->name + "の高度地区の緩和は地域のデータにまだ無いので、入れた北側の水面・地盤の値は使っていません（未確認）。";
    return {};
  }
  std::string out = "緩和（" + region->name + "）";
  if (relief.value("water_half_width", false))
    out += "\n・水面・線路敷など：" + text(relief, "water_text") + "。" +
           (in.northWaterMm > 0 ? "入力 幅 " + metres(in.northWaterMm) + " → 北側の距離を " + metres(in.northWaterMm / 2) + " 足して照らしています。"
                                : std::string("北側に無ければそのまま（入力：敷地の条例の条件）。"));
  if (num(relief, "lower_site_m") > 0) {
    const double edge = num(relief, "lower_site_m") * 1000;
    out += "\n・北側の地盤が高い時：" + text(relief, "lower_site_text") + "。";
    if (in.northGroundHigherMm >= edge - 1e-6)
      out += "入力 " + metres(in.northGroundHigherMm) + " 高い → 斜線を " + metres((in.northGroundHigherMm - edge) * num(relief, "lower_site_factor")) +
             " 上げて照らしています。";
    else if (in.northGroundHigherMm > 0)
      out += "入力 " + metres(in.northGroundHigherMm) + " は " + metres(edge) + " に届かないので、緩和はありません。";
    else
      out += "北側の地盤の高さの差を入れると照らします（入力：敷地の条例の条件）。";
  }
  return out;
}

void addMinimumHeightCheck(const Document& document, std::vector<PermitCheck>& out) {
  const Region* region = regionOf(document);
  const json districts = rawOf(region, "height_districts");
  const json minimum = districts.is_object() ? districts.value("minimum_height", json()) : json();
  if (!minimum.is_object()) return;
  const std::string law = lawOf(districts.value("source", json()));
  std::string details = "決まり（" + law + "）：" + text(minimum, "text") + "。区域：" + text(minimum, "where") + "。";
  const SiteOrdinanceInputs in = siteOrdinanceInputs(document);
  if (in.minimumHeightArea.empty()) {
    out.push_back({kMinimumHeightItem, "未入力", details + "\n敷地がこの区域かを、都市計画図で確かめて入れます。\n" + kInputWhere, {}, true});
    return;
  }
  if (in.minimumHeightArea == "no") {
    out.push_back({kMinimumHeightItem, "対象外", "敷地はこの区域ではない（入力）。\n" + details, {}, false});
    return;
  }
  double top = -1e300;
  for (const Object& o : document.objects()) {
    const auto k = o.attributes.find("kind");
    if (k == o.attributes.end()) continue;
    const std::string kind = k->second;
    if (kind != "wall" && kind != "roof" && kind != "slab" && kind != "balcony" && kind != "canopy" && kind != "stair" &&
        kind != "column" && kind != "beam")
      continue;
    const Bnd_Box box = document.worldBounds(o);
    if (!box.IsVoid()) top = std::max(top, box.CornerMax().Z());
  }
  if (top < -1e299) {
    out.push_back({kMinimumHeightItem, "未評価", details + "\n敷地はこの区域（入力）。壁・屋根がまだ無いので比べていません。", {}, true});
    return;
  }
  const double height = top - groundZ(document), need = num(minimum, "value_m") * 1000;
  const bool ok = height + 1e-6 >= need;
  details += "\n敷地はこの区域（入力）。いちばん高い所 " + metres(height) + "（GL から。法の高さの測り方ではない）→ " + metres(need) +
             (ok ? " 以上です。" : " に足りません。除外の決まりに当たるかを計画書で確かめます。");
  out.push_back({kMinimumHeightItem, ok ? "参考値内" : "要確認", details, {}, !ok});
}

RegionSubAreas regionSubAreas(const Region* region) {
  RegionSubAreas out;
  const json j = rawOf(region, "sub_areas");
  if (!j.is_object()) return out;
  out.label = text(j, "label");
  out.question = text(j, "question");
  out.note = text(j, "note");
  out.sourceText = lawOf(j.value("source", json()));
  out.townsSource = lawOf(j.value("towns_source", json()));
  const json areas = j.value("areas", json::array());  // kept: a temporary's member dangles
  for (const auto& a : areas) {
    RegionSubArea area{text(a, "id"), text(a, "name"), num(a, "wind_v0_mps"), num(a, "snow_depth_m"), text(a, "note")};
    area.energyZone = static_cast<int>(num(a, "energy_zone"));  // docs/lanes/regionhiro.md
    area.snowFormula = snowFormulaOf(a.value("snow_formula", json()));
    for (const auto& t : a.value("towns", json::array()))
      if (t.is_string() && !t.get<std::string>().empty()) area.towns.push_back(t.get<std::string>());
    out.areas.push_back(std::move(area));
  }
  return out;
}

std::string addressAfterRegion(const Region& region, const std::string& address) {
  for (const std::string& name : {region.fullName, region.name}) {
    if (name.empty()) continue;
    const auto at = address.find(name);
    if (at != std::string::npos) return address.substr(at + name.size());
  }
  return {};
}

namespace {
const RegionSubArea* chosenArea(const RegionSubAreas& parts, const std::string& id) {
  for (const RegionSubArea& a : parts.areas)
    if (a.id == id) return &a;
  return nullptr;
}
}  // namespace

SiteSubArea siteSubArea(const Document& document) {
  const Region* region = regionOf(document);
  const RegionSubAreas parts = regionSubAreas(region);
  if (parts.areas.empty()) return {};
  if (const RegionSubArea* a = chosenArea(parts, siteOrdinanceInputs(document).area)) return {*a, "入力"};
  // docs/lanes/regionhiro.md: the town the 地名地番 names after the city's name (the longest town that fits).
  const auto outline = projectOutline(document);
  const std::string rest = addressAfterRegion(*region, outline.count("address") ? outline.at("address") : std::string());
  const RegionSubArea* best = nullptr;
  std::size_t bestLength = 0;
  for (const RegionSubArea& a : parts.areas)
    for (const std::string& town : a.towns)
      if (town.size() > bestLength && rest.rfind(town, 0) == 0) best = &a, bestLength = town.size();
  if (best) return {*best, "地名地番から"};
  // Lane wallsfirst2: the former municipality the person confirmed for the 基準風速 (set_site_region former) is the same answer:
  // the one part whose name has it (「旧大宮市・旧与野市の区域」), so it is not asked twice.
  std::string basis;
  if (confirmedRegionValue(document, "wind_v0", &basis)) {
    const std::size_t from = basis.find("（旧"), to = from == std::string::npos ? from : basis.find("）", from);
    if (to != std::string::npos) {
      const std::string former = basis.substr(from + std::string("（").size(), to - from - std::string("（").size());
      const RegionSubArea* only = nullptr;
      int hits = 0;
      for (const RegionSubArea& a : parts.areas)
        if (a.name.find(former) != std::string::npos) only = &a, ++hits;
      if (hits == 1) return {*only, "確定した基準風速の旧市から"};
    }
  }
  return {};
}

namespace {
// Lane region1: the region's own data has no value: the one the person confirmed from the national table, if any.
template <class Out>
bool fromConfirmed(const Document& document, const char* key, Out& out, double& value) {
  std::string basis;
  const auto v = confirmedRegionValue(document, key, &basis);
  if (!v) return false;
  value = *v;
  out.basis = basis;
  out.missing.clear();
  return true;
}
}  // namespace

SiteEnergyZone siteEnergyZone(const Document& document) {
  SiteEnergyZone out = siteEnergyZoneOfRegion(document);
  double v = 0;
  if (out.zone == 0 && fromConfirmed(document, "energy_zone", out, v)) out.zone = static_cast<int>(std::lround(v));
  return out;
}

SiteEnergyZone siteEnergyZoneOfRegion(const Document& document) {
  SiteEnergyZone out;
  const Region* region = regionOf(document);
  if (!region) {
    out.missing = "敷地の地域のデータが無く、省エネの地域の区分（告示265号 別表第10）を出せません";
    return out;
  }
  const json ez = rawOf(region, "energy_zone");
  const RegionSubAreas parts = regionSubAreas(region);
  bool split = false;
  for (const RegionSubArea& a : parts.areas) split = split || a.energyZone > 0;
  if ((!ez.is_object() || ez.value("unknown", false)) && !split) {
    out.missing = region->fullName + "の省エネの地域の区分（告示265号 別表第10）は、地域のデータにまだありません";
    return out;
  }
  const std::string law = ez.is_object() ? lawOf(ez.value("source", json())) : std::string();
  const int whole = ez.is_object() ? static_cast<int>(num(ez, "value")) : 0;
  if (split) {
    const SiteSubArea site = siteSubArea(document);
    if (!site.area) {
      out.missing = region->name + "の省エネの地域の区分は市の中で分かれ（" + parts.label + "）、敷地の区域がまだ決まっていません（申請 › 敷地・配置図 › 敷地の条例の条件…の「市の中の区域」）";
      return out;
    }
    out.zone = site.area->energyZone > 0 ? site.area->energyZone : whole;
    out.part = site.area->name;
    out.basis = region->name + "（" + site.area->name + "、" + site.how + "）　" + (law.empty() ? std::string("告示265号 別表第10") : law);
  } else {
    out.zone = whole;
    out.basis = region->name + "　" + (law.empty() ? std::string("告示265号 別表第10") : law);
  }
  if (out.zone < 1 || out.zone > 8) {
    out.zone = 0;
    out.missing = region->fullName + (out.part.empty() ? std::string() : "（" + out.part + "）") + "の省エネの地域の区分は、地域のデータにまだありません";
  }
  return out;
}

SiteSnow siteSnow(const Document& document) {
  SiteSnow out = siteSnowOfRegion(document);
  double v = 0;
  if (!out.hasData && fromConfirmed(document, "snow", out, v)) {
    out.depthM = v;
    out.hasData = true;
  }
  return out;
}

SiteSnow siteSnowOfRegion(const Document& document) {
  SiteSnow out;
  const Region* region = regionOf(document);
  if (!region) {
    out.missing = "敷地の地域のデータが無く、垂直積雪量（特定行政庁の細則）を出せません";
    return out;
  }
  const json lr = rawOf(region, "local_regulations");
  const RegionSnowFormula regionFormula = snowFormulaOf(lr.is_object() ? lr.value("snow_formula", json()) : json());
  const double regionDepth = num(lr, "snow_depth_m");
  const RegionSubAreas parts = regionSubAreas(region);
  bool split = false;
  for (const RegionSubArea& a : parts.areas) split = split || a.snowDepthM > 0 || a.snowFormula.known();
  out.hasData = split || regionFormula.known() || regionDepth > 0;
  if (!out.hasData) {
    out.missing = region->fullName + "の垂直積雪量（特定行政庁の細則）は、地域のデータにまだありません";
    return out;
  }
  const std::string regionLaw = lr.is_object() ? lawOf(lr.value("source", json())) : std::string();
  RegionSnowFormula formula = regionFormula;
  double depth = regionDepth;
  std::string law = regionLaw, who = region->name;
  if (split) {
    const SiteSubArea site = siteSubArea(document);
    if (!site.area) {
      out.missing = region->name + "の垂直積雪量は市の中で分かれ（" + parts.label + "）、敷地の区域がまだ決まっていません（申請 › 敷地・配置図 › 敷地の条例の条件…の「市の中の区域」）";
      return out;
    }
    out.part = site.area->name;
    who = region->name + "（" + site.area->name + "）";
    if (site.area->snowFormula.known()) {
      formula = site.area->snowFormula;
      depth = 0;
      law = formula.article.empty() ? parts.sourceText : formula.article;
    } else if (site.area->snowDepthM > 0) {
      formula = {};
      depth = site.area->snowDepthM;
      law = parts.sourceText;
    }
    if (!formula.known() && !(depth > 0)) {
      out.missing = who + "の垂直積雪量は、地域のデータにまだありません（未確認）";
      return out;
    }
  } else if (formula.known() && !formula.article.empty()) {
    law = formula.article;
  }
  if (formula.known()) {
    out.byFormula = true;
    out.formula = "d ＝ " + plain(formula.doM) + " ＋ " + fine(formula.alpha) + " ×（敷地の標高 − " +
                  plain(formula.baseElevationM) + " m）" + (formula.minM > 0 ? "、" + plain(formula.minM) + " m を下回る時は " + plain(formula.minM) + " m" : std::string());
    const std::optional<double> elevation = siteOrdinanceInputs(document).siteElevationM;
    if (!elevation) {
      out.missing = who + "の垂直積雪量は敷地の標高から出す式（" + out.formula + "）なので、敷地の標高の入力が要ります（申請 › 敷地・配置図 › 敷地の条例の条件…の「敷地の標高」、AI は set_site_ordinance の snow.site_elevation_m）";
      out.basis = who + "　" + law;
      return out;
    }
    out.depthM = std::max(formula.minM, formula.doM + formula.alpha * (*elevation - formula.baseElevationM));
    out.basis = who + "　" + law + "（敷地の標高 " + plain(*elevation) + " m）";
    return out;
  }
  out.depthM = depth;
  out.basis = who + "　" + law;
  return out;
}

SiteWind siteWind(const Document& document) {
  SiteWind out = siteWindOfRegion(document);
  double v = 0;
  if (!(out.v0 > 0) && fromConfirmed(document, "wind_v0", out, v)) out.v0 = v;
  return out;
}

SiteWind siteWindOfRegion(const Document& document) {
  SiteWind out;
  const Region* region = regionOf(document);
  if (!region) {
    out.missing = "この敷地の市町村の基準風速 V0（平成12年建設省告示第1454号 第2）が地域のデータに無く";
    return out;
  }
  const std::string law = region->wind.source.citation.empty() ? std::string("告示1454号 第2") : region->wind.source.citation;
  const RegionSubAreas parts = regionSubAreas(region);
  bool split = false;
  for (const RegionSubArea& a : parts.areas) split = split || a.windV0 > 0;
  if (split) {
    const SiteSubArea site = siteSubArea(document);  // docs/lanes/regionhiro.md: also found from the 地名地番's town
    if (!site.area || !(site.area->windV0 > 0)) {
      out.missing = region->name + "の基準風速 V0 は市の中で分かれ（" + parts.label + "）、敷地の区域がまだ選ばれていない（申請 › 敷地・配置図 › 敷地の条例の条件…の「市の中の区域」）ので";
      return out;
    }
    out.v0 = site.area->windV0;
    out.basis = region->name + "（" + site.area->name + "）　" + law;
    out.part = site.area->name;
    return out;
  }
  if (!(region->wind.v0Mps > 0)) {
    out.missing = region->name + "の基準風速 V0（平成12年建設省告示第1454号 第2）が地域のデータに無く";
    return out;
  }
  out.v0 = region->wind.v0Mps;
  out.basis = region->name + "　" + law;
  return out;
}

namespace {
PermitCheck subAreaCheck(const Document& document, const Region& region) {
  const RegionSubAreas parts = regionSubAreas(&region);
  std::string choices;
  for (const RegionSubArea& a : parts.areas) {
    choices += "\n・" + a.name + "：";
    std::string values;
    if (a.windV0 > 0) values += "基準風速 V0 " + plain(a.windV0) + " m/s";
    if (a.snowDepthM > 0) values += std::string(values.empty() ? "" : "・") + "垂直積雪量 " + plain(a.snowDepthM * 100) + " cm";
    // docs/lanes/regionhiro.md: the 省エネ 地域の区分 and a 垂直積雪量 by formula.
    if (a.energyZone > 0) values += std::string(values.empty() ? "" : "・") + "省エネの地域の区分 " + std::to_string(a.energyZone) + " 地域";
    if (a.snowFormula.known())
      values += std::string(values.empty() ? "" : "・") + "垂直積雪量 敷地の標高の式（do " + plain(a.snowFormula.doM) + " m・基準の標高 " +
                plain(a.snowFormula.baseElevationM) + " m・α " + fine(a.snowFormula.alpha) + "）";
    if (!a.note.empty()) values += (values.empty() ? "" : "・") + a.note;  // docs/lanes/kanto3.md
    choices += values.empty() ? std::string("市の値") : values;
    if (!a.towns.empty()) {
      std::string towns;
      for (const std::string& t : a.towns) towns += (towns.empty() ? "" : "・") + t;
      choices += "（地名地番の町名 " + towns + " から決まります）";
    }
  }
  const std::string head = region.fullName + "は、" + parts.label + "で値が分かれます（" + parts.sourceText + "）。";
  const std::string towns = parts.townsSource.empty() ? std::string() : "\n町名の出典：" + parts.townsSource;
  const SiteSubArea site = siteSubArea(document);
  if (!site.area)
    return {kSubAreaItem, "未入力",
            head + "\n" + parts.question + choices + (parts.note.empty() ? std::string() : "\n" + parts.note) + towns +
                "\n入力：申請 › 敷地・配置図 › 敷地の条例の条件…の「市の中の区域」（AI は set_site_ordinance の area）",
            {}, true};
  return {kSubAreaItem, site.how == "入力" ? "入力済み" : "自動",
          "敷地の区域：" + site.area->name + "（" + site.how + "）\n" + head + choices + (parts.note.empty() ? std::string() : "\n" + parts.note) +
              towns + (site.how == "入力" ? std::string() : "\n違う時は、申請 › 敷地・配置図 › 敷地の条例の条件…の「市の中の区域」で選びます。"),
          {}, false};
}

// docs/lanes/regionhiro.md: the 省エネ 地域の区分 of the region's data against the one given (省エネの適用ルート・地域).
PermitCheck energyZoneCheck(const Document& document) {
  const SiteEnergyZone zone = siteEnergyZone(document);
  if (!zone.zone)
    return {kEnergyZoneItem, "未入力", zone.missing + "。", {}, true};
  const int given = energyRegion(document);
  const std::string data = "地域のデータ：" + std::to_string(zone.zone) + " 地域（" + zone.basis + "）。";
  if (given == 0)
    return {kEnergyZoneItem, "未入力",
            data + "\n省エネの地域の区分がまだ入っていません。省エネ › 省エネの適用ルート・地域…で入れます（AI は set_energy_route の region）。",
            {}, true};
  if (given != zone.zone)
    return {kEnergyZoneItem, "要確認",
            data + "\n入れた地域の区分は " + std::to_string(given) + " 地域で、データと違います。告示の別表第10 と敷地の区域を確かめます。", {}, true};
  return {kEnergyZoneItem, "参考値内", data + "\n入れた地域の区分（" + std::to_string(given) + " 地域）と合っています。", {}, false};
}

// Lane houses6fix: which calculations have the snow in them. The wall quantity has it where a person ticked lw_options.snow, on
// the storeys whose weight comes from the model (lane lw1): it was said to have none there too.
std::string snowUsedWords(const Document& document) {
  const json wall = json::parse(document.settings().wallCalculation, nullptr, false);
  std::string in, out;
  if (wall.is_object() && wall.contains("lw_options") && wall.at("lw_options").is_object() && wall.at("lw_options").value("snow", false) &&
      wall.contains("floors") && wall.at("floors").is_array())
    for (const json& f : wall.at("floors")) {
      if (!f.is_object()) continue;
      const auto given = [&](const char* key) { return f.contains(key) && f.at(key).is_number(); };
      const std::string id = f.contains("id") ? (f.at("id").is_string() ? f.at("id").get<std::string>() : f.at("id").dump()) : std::string();
      const std::string name = f.contains("name") && f.at("name").is_string() ? f.at("name").get<std::string>() : id;
      std::string& list = given("snow_kn") && !given("weight_kn") && !given("lw_cm_m2") ? in : out;
      list += (list.empty() ? "" : "・") + name;
    }
  if (in.empty()) return "\n積雪荷重を入れる計算は「部材の検定」（member_checks）だけです。壁量計算・横架材の検討（固定＋積載）・基礎の検討には入っていません。";
  return "\n積雪荷重を入れる計算は「部材の検定」（member_checks）と、壁量計算（地震力の重さに積雪荷重を足す選び方：法ではない（安全側の選び方）" +
         (out.empty() ? std::string() : "。" + in + " だけ。" + out + " は、重さか Lw が入力の値か、積雪荷重が未入力なので入りません") +
         "）です。横架材の検討（固定＋積載）・基礎の検討には入っていません。";
}

// docs/lanes/regionhiro.md: the 垂直積雪量 of the region's 細則 (a number, or a formula of the site's height).
PermitCheck snowCheck(const Document& document) {
  const SiteSnow snow = siteSnow(document);
  // Lane houses6b (C-3): what is given for 部材の検定, against the region's; and which calculations have the snow in them.
  const SnowSetting given = snowSetting(document);
  const std::string used = snowUsedWords(document);
  if (given.given) {
    const bool differs = snow.depthM > 0 && given.depthCm > 0 && std::abs(snow.depthM * 100 - given.depthCm) > 0.5;
    const bool open = given.region.empty() || (given.depthCm <= 0 && snow.depthM <= 0);
    return {kSnowItem, differs ? "要確認" : open ? "入力不足" : "入力済み",
            given.text + (differs ? "\n地域のデータの垂直積雪量は " + plain(snow.depthM * 100) + " cm（" + snow.basis + "）で、入れた値と違います。どちらかを確かめます。" : std::string()) + used,
            {}, differs || open};
  }
  if (snow.depthM > 0)
    return {kSnowItem, "値あり",
            "垂直積雪量 " + plain(snow.depthM) + " m（" + plain(snow.depthM * 100) + " cm）　" + snow.basis +
                (snow.byFormula ? "\n式：" + snow.formula : std::string()) +
                used,
            {}, false};
  const bool needArea = snow.missing.find("区域がまだ") != std::string::npos;
  return {kSnowItem, needArea ? "未入力" : snow.byFormula ? "入力不足" : "未確認", snow.missing + "。", {}, needArea || snow.byFormula};
}
}  // namespace

std::string siteOrdinanceJson(const Document& document) {
  json out = json::object();
  const Region* region = regionOf(document);
  out["region"] = region ? json(region->fullName) : json(nullptr);
  out["inputs"] = inputsAsJson(siteOrdinanceInputs(document));
  const PrefectureOrdinance prefecture = prefectureOrdinanceOf(document);  // docs/lanes/ordinance2.md §7
  out["prefecture"] = prefecture.region ? json{{"id", prefecture.region->id}, {"name", prefecture.region->name},
                                                {"municipality", prefecture.municipality}, {"caution", prefecture.caution}}
                                         : json(nullptr);
  const json bo = rawOf(region ? region : prefecture.region, "building_ordinance");
  out["building_ordinance"] = bo.is_object() ? bo : json(nullptr);
  json corners = json::array();
  for (const SiteCorner& c : siteCorners(document)) {
    json tri = json::array();
    for (const gp_Pnt& p : c.triangle) tri.push_back({p.X(), p.Y()});
    corners.push_back({{"at", {c.at.X(), c.at.Y()}}, {"angle_deg", c.angleDeg}, {"road_widths_mm", {c.widthA, c.widthB}},
                       {"needs_cut", c.needsCut}, {"cut", tri}, {"building_inside", c.buildingInside}, {"building_known", c.buildingKnown}});
  }
  out["corners"] = corners;
  json rows = json::array();
  std::vector<PermitCheck> checks = siteOrdinanceChecks(document);
  addBasementDwellingCheck(document, checks);
  addMinimumHeightCheck(document, checks);
  for (const PermitCheck& c : checks) rows.push_back({{"item", c.item}, {"state", c.state}, {"details", c.details}, {"targets", c.targets}});
  out["rows"] = rows;
  const AddressChome where = addressChome(projectOutline(document).count("address") ? projectOutline(document).at("address") : std::string());
  out["address_chome"] = {{"town", where.town}, {"chome", where.chome}};
  out["height_relief"] = heightDistrictReliefText(document);
  // docs/lanes/kanto2.md: the city's parts and the site's 基準風速.
  json parts = json::array();
  for (const RegionSubArea& a : regionSubAreas(region).areas) {
    json part{{"id", a.id}, {"name", a.name}, {"wind_v0_mps", a.windV0 > 0 ? json(a.windV0) : json(nullptr)},
              {"snow_depth_m", a.snowDepthM > 0 ? json(a.snowDepthM) : json(nullptr)}};
    // docs/lanes/regionhiro.md
    part["energy_zone"] = a.energyZone > 0 ? json(a.energyZone) : json(nullptr);
    part["snow_formula"] = a.snowFormula.known() ? json{{"do_m", a.snowFormula.doM}, {"base_elevation_m", a.snowFormula.baseElevationM},
                                                         {"alpha", a.snowFormula.alpha}, {"min_m", a.snowFormula.minM}}
                                                 : json(nullptr);
    part["towns"] = a.towns;
    parts.push_back(std::move(part));
  }
  out["areas"] = parts;
  const SiteWind wind = siteWind(document);
  out["wind"] = {{"v0_mps", wind.v0 > 0 ? json(wind.v0) : json(nullptr)}, {"basis", wind.basis}, {"missing", wind.missing}};
  // docs/lanes/regionhiro.md: the part found (chosen or from the address), the 省エネ 地域の区分, the 垂直積雪量 and the
  // cliff rule by the building's side.
  const SiteSubArea site = siteSubArea(document);
  out["site_area"] = site.area ? json{{"id", site.area->id}, {"name", site.area->name}, {"how", site.how}} : json(nullptr);
  const SiteEnergyZone zone = siteEnergyZone(document);
  out["energy_zone"] = {{"zone", zone.zone > 0 ? json(zone.zone) : json(nullptr)}, {"basis", zone.basis}, {"missing", zone.missing},
                        {"given", energyRegion(document) > 0 ? json(energyRegion(document)) : json(nullptr)}};
  const SiteSnow snow = siteSnow(document);
  out["snow"] = {{"depth_m", snow.depthM > 0 ? json(snow.depthM) : json(nullptr)}, {"basis", snow.basis}, {"missing", snow.missing},
                 {"formula", snow.formula}, {"by_formula", snow.byFormula}};
  // Lane houses4: where the region's data has no value, what site_region answers (the national table's candidate) is said here as
  // well: one read said 「まだありません」 of what the other gave.
  for (const RegionCandidate& c : siteRegionValues(document).items) {
    const char* part = c.key == "energy_zone" ? "energy_zone" : c.key == "snow" ? "snow" : c.key == "wind_v0" ? "wind" : nullptr;
    if (!part) continue;
    json& here = out[part];
    if (!here.at(c.key == "energy_zone" ? "zone" : c.key == "snow" ? "depth_m" : "v0_mps").is_null()) continue;
    here["site_region"] = {{"state", c.state}, {"candidate", c.value ? json(*c.value) : json(nullptr)}, {"confirmed", c.confirmed ? json(*c.confirmed) : json(nullptr)},
                           {"text", c.text}, {"next", "国の告示の表の候補です。確かめて set_site_region {accept: [\"" + c.key + "\"]} で確定します"}};
  }
  const CliffRule cliff = siteCliffRule(document);
  const auto sideJson = [](const CliffThreshold& t) {
    return json{{"height_m", t.heightM}, {"inclusive", t.inclusive}, {"distance_factor", t.factor}, {"text", t.text()}};
  };
  out["cliff_rule"] = cliff.known ? json{{"article", cliff.article}, {"above", sideJson(cliff.above)}, {"below", sideJson(cliff.below)},
                                         {"sides_differ", cliff.sidesDiffer()}, {"below_from", cliff.belowFromTop ? "top" : "toe"}}
                                  : json(nullptr);
  return out.dump();
}

}  // namespace sbr::doc
