// Lane district: 地区計画 and 建築協定 — the case's inputs and the permit rows. See DistrictPlan.h.
#include "sbr/doc/DistrictPlan.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

#include <nlohmann/json.hpp>

#include "sbr/LimitText.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Region.h"
#include "sbr/doc/RegionOrdinances.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/SiteFence.h"
#include "sbr/doc/Zoning.h"

namespace sbr::doc {
namespace {
using json = nlohmann::json;

// Where the law was read (the rows' 根拠).
const char* kLawBasis =
    "根拠：建築基準法 第68条の2 第1項・第6条第1項、同法施行令 第136条の2の5 第1項、都市計画法 第58条の2（e-Gov、2026-12-07 に読んだ版）";
const char* kInputWhere = "入力：申請 › 敷地・配置図 › 地区計画・建築協定…（AI は set_district_plan）";

std::string fixed(double v, int digits) {
  char b[64];
  std::snprintf(b, sizeof b, "%.*f", digits, v);
  std::string s = b;
  return s;
}
// 1.0 → "1.0", 165 → "165", 0.65 → "0.65"
std::string num(double v) {
  std::string s = fixed(v, 3);
  while (!s.empty() && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  return s;
}
std::string grouped(double mm) {
  std::string d = fixed(std::round(mm), 0);
  const bool negative = !d.empty() && d[0] == '-';
  for (int i = static_cast<int>(d.size()) - 3; i > (negative ? 1 : 0); i -= 3) d.insert(static_cast<std::size_t>(i), ",");
  return d;
}

struct Fail {
  std::string message;
};

std::string oneLine(const json& v, const char* what, std::size_t max = 300) {
  if (v.is_null()) return {};
  if (!v.is_string()) throw Fail{std::string(what) + " は文字で入れます"};
  const std::string s = v.get<std::string>();
  if (s.find('\n') != std::string::npos || s.find('\r') != std::string::npos) throw Fail{std::string(what) + " は 1 行で入れます"};
  if (s.size() > max * 3) throw Fail{std::string(what) + " が長すぎます"};
  return s;
}
std::string text(const json& v, const char* what) {
  if (v.is_null()) return {};
  if (!v.is_string()) throw Fail{std::string(what) + " は文字で入れます"};
  const std::string s = v.get<std::string>();
  if (s.size() > 3000) throw Fail{std::string(what) + " が長すぎます"};
  return s;
}
double number(const json& v, const char* what, double min, double max) {
  if (!v.is_number()) throw Fail{std::string(what) + " は数で入れます"};
  const double d = v.get<double>();
  if (!std::isfinite(d) || d < min || d > max) throw Fail{std::string(what) + " は " + num(min) + "〜" + num(max) + " で入れます"};
  return d;
}
std::string choice(const json& v, const char* what, std::initializer_list<const char*> allowed) {
  const std::string s = v.is_null() ? std::string() : oneLine(v, what);
  for (const char* a : allowed)
    if (s == a) return s;
  std::string list;
  for (const char* a : allowed) list += std::string(list.empty() ? "" : " / ") + (*a ? a : "\"\"");
  throw Fail{std::string(what) + " は " + list + " のどれかです"};
}
void onlyKeys(const json& o, const char* what, std::initializer_list<const char*> keys) {
  if (!o.is_object()) throw Fail{std::string(what) + " は {…} で入れます"};
  for (const auto& [k, v] : o.items()) {
    (void)v;
    if (std::none_of(keys.begin(), keys.end(), [&](const char* key) { return k == key; }))
      throw Fail{std::string(what) + " に知らない項目「" + k + "」があります"};
  }
}

json normalizeSource(const json& v) {
  if (v.is_null()) return json();
  if (v.is_string()) return v.get<std::string>().empty() ? json() : json{{"title", oneLine(v, "出典")}};
  onlyKeys(v, "出典（source）", {"title", "url", "checked_on", "version", "note"});
  json out = json::object();
  for (const char* k : {"title", "url", "checked_on", "version"})
    if (v.contains(k)) {
      const std::string s = oneLine(v.at(k), "出典の欄", 500);
      if (!s.empty()) out[k] = s;
    }
  if (v.contains("note")) {
    const std::string s = text(v.at("note"), "出典の注");
    if (!s.empty()) out["note"] = s;
  }
  return out.empty() ? json() : out;
}

// An item: "none" (定めなし), null / absent (未入力) or its object.
bool isNone(const json& v) { return v.is_string() && v.get<std::string>() == "none"; }

json normalizeItems(const json& items) {
  onlyKeys(items, "項目（items）",
           {"use", "min_site_area", "wall_position", "max_height", "max_coverage_pct", "max_far_pct", "fence",
            "greening_min_pct", "design_text"});
  json out = json::object();
  const auto keep = [&](const char* key, const std::function<json(const json&)>& f) {
    if (!items.contains(key) || items.at(key).is_null()) return;
    const json& v = items.at(key);
    if (isNone(v)) {
      out[key] = "none";
      return;
    }
    out[key] = f(v);
  };
  keep("use", [](const json& v) {
    onlyKeys(v, "用途（use）", {"text", "verdict"});
    json o{{"text", text(v.value("text", json()), "用途の字")}};
    if (o["text"].get<std::string>().empty()) throw Fail{"用途の制限は条例の字（text）を入れます"};
    o["verdict"] = choice(v.value("verdict", json("")), "用途の判定（verdict）", {"", "ok", "ng"});
    return o;
  });
  keep("min_site_area", [](const json& v) {
    onlyKeys(v, "敷地面積の最低限度（min_site_area）", {"m2", "per_unit_m2", "units", "exempt_text"});
    json o{{"m2", number(v.value("m2", json()), "敷地面積の最低限度（m2）", 1, 100000)}};
    if (v.contains("per_unit_m2") && !v.at("per_unit_m2").is_null())
      o["per_unit_m2"] = number(v.at("per_unit_m2"), "住戸あたりの面積（per_unit_m2）", 0, 10000);
    if (v.contains("units") && !v.at("units").is_null())
      o["units"] = static_cast<int>(number(v.at("units"), "住戸の数（units）", 1, 1000));
    if (v.contains("exempt_text")) o["exempt_text"] = text(v.at("exempt_text"), "適用の除外");
    return o;
  });
  keep("wall_position", [](const json& v) {
    onlyKeys(v, "壁面の位置（wall_position）", {"road_m", "neighbor_m", "text", "exceptions", "exceptions_text"});
    json o = json::object();
    o["road_m"] = v.contains("road_m") && !v.at("road_m").is_null() ? number(v.at("road_m"), "道路側の後退（road_m）", 0, 20) : 0.0;
    o["neighbor_m"] =
        v.contains("neighbor_m") && !v.at("neighbor_m").is_null() ? number(v.at("neighbor_m"), "隣地側の後退（neighbor_m）", 0, 20) : 0.0;
    if (o["road_m"].get<double>() <= 0 && o["neighbor_m"].get<double>() <= 0)
      throw Fail{"壁面の位置は道路側（road_m）か隣地側（neighbor_m）の値を入れます（定めが無いなら \"none\"）"};
    if (v.contains("text")) o["text"] = text(v.at("text"), "壁面の位置の字");
    json ex = json::array();
    if (v.contains("exceptions")) {
      if (!v.at("exceptions").is_array()) throw Fail{"exceptions は [\"centerline_3m\", …] で入れます"};
      for (const json& e : v.at("exceptions"))
        ex.push_back(choice(e, "除外（exceptions）", {"centerline_3m", "storage_2_3m_5m2", "carport_2_3m"}));
    }
    o["exceptions"] = ex;
    if (v.contains("exceptions_text")) o["exceptions_text"] = text(v.at("exceptions_text"), "除外の字");
    return o;
  });
  keep("max_height", [](const json& v) {
    onlyKeys(v, "高さの最高限度（max_height）", {"abs_m", "north", "north_ground_relief", "exempt_text", "text"});
    json o = json::object();
    if (v.contains("abs_m") && !v.at("abs_m").is_null()) o["abs_m"] = number(v.at("abs_m"), "高さの最高限度（abs_m）", 1, 300);
    json north = json::array();
    if (v.contains("north") && !v.at("north").is_null()) {
      if (!v.at("north").is_array()) throw Fail{"north は [{eave_max_m, a, b_m}, …] で入れます"};
      for (const json& n : v.at("north")) {
        onlyKeys(n, "真北方向の限度（north）", {"eave_max_m", "eave_over_m", "a", "b_m"});
        json r{{"a", number(n.value("a", json()), "真北方向の勾配（a）", 0.01, 10)},
               {"b_m", number(n.value("b_m", json()), "真北方向の立上り（b_m）", 0, 100)}};
        if (n.contains("eave_max_m") && !n.at("eave_max_m").is_null())
          r["eave_max_m"] = number(n.at("eave_max_m"), "軒の高さ（eave_max_m）", 0, 100);
        if (n.contains("eave_over_m") && !n.at("eave_over_m").is_null())
          r["eave_over_m"] = number(n.at("eave_over_m"), "軒の高さ（eave_over_m）", 0, 100);
        if (r.contains("eave_max_m") && r.contains("eave_over_m")) throw Fail{"north の 1 行には eave_max_m か eave_over_m の一つだけ"};
        north.push_back(r);
      }
    }
    o["north"] = north;
    if (!o.contains("abs_m") && north.empty()) throw Fail{"高さの最高限度は abs_m か north を入れます（定めが無いなら \"none\"）"};
    o["north_ground_relief"] = v.value("north_ground_relief", false);
    if (!o["north_ground_relief"].is_boolean()) throw Fail{"north_ground_relief は true / false です"};
    if (v.contains("exempt_text")) o["exempt_text"] = text(v.at("exempt_text"), "適用の除外");
    if (v.contains("text")) o["text"] = text(v.at("text"), "高さの字");
    return o;
  });
  keep("max_coverage_pct", [](const json& v) { return json(number(v, "建蔽率の最高限度（%）", 1, 100)); });
  keep("max_far_pct", [](const json& v) { return json(number(v, "容積率の最高限度（%）", 1, 2000)); });
  keep("fence", [](const json& v) {
    onlyKeys(v, "垣又はさく（fence）", {"open_required", "road_only", "text"});
    json o{{"open_required", v.value("open_required", true)}, {"road_only", v.value("road_only", false)}};
    if (!o["open_required"].is_boolean() || !o["road_only"].is_boolean()) throw Fail{"open_required・road_only は true / false です"};
    if (v.contains("text")) o["text"] = text(v.at("text"), "垣・さくの字");
    return o;
  });
  keep("greening_min_pct", [](const json& v) { return json(number(v, "緑化率の最低限度（%）", 0.1, 100)); });
  keep("design_text", [](const json& v) { return json(text(v, "形態又は意匠（design_text）")); });
  return out;
}

json normalizeDistrict(const json& v) {
  if (v.is_null() || (v.is_object() && v.empty())) return json();
  onlyKeys(v, "地区計画", {"status", "name", "subarea", "ordinance", "source", "items", "notification_only", "procedures", "straddle"});
  json o{{"status", choice(v.value("status", json("unchecked")), "status", {"unchecked", "outside", "inside_no_rules", "inside"})}};
  for (const char* k : {"name", "subarea", "ordinance"})
    if (v.contains(k)) {
      const std::string s = oneLine(v.at(k), k);
      if (!s.empty()) o[k] = s;
    }
  if (const json s = normalizeSource(v.value("source", json())); !s.is_null()) o["source"] = s;
  if (v.contains("items") && !v.at("items").is_null()) o["items"] = normalizeItems(v.at("items"));
  if (v.contains("notification_only") && !v.at("notification_only").is_null()) {
    if (!v.at("notification_only").is_array()) throw Fail{"notification_only は [{item, text}, …] で入れます"};
    json list = json::array();
    for (const json& n : v.at("notification_only")) {
      onlyKeys(n, "届出だけの項目", {"item", "text"});
      list.push_back({{"item", oneLine(n.value("item", json("")), "届出だけの項目の名前")}, {"text", text(n.value("text", json("")), "届出だけの項目の字")}});
    }
    if (!list.empty()) o["notification_only"] = list;
  }
  if (v.contains("procedures") && !v.at("procedures").is_null()) {
    const json& p = v.at("procedures");
    onlyKeys(p, "手続（procedures）", {"notification", "notification_month"});
    json q = json::object();
    q["notification"] = choice(p.value("notification", json("")), "届出（notification）", {"", "done", "planned", "not_required"});
    if (p.contains("notification_month")) q["notification_month"] = oneLine(p.at("notification_month"), "届出の予定");
    o["procedures"] = q;
  }
  // Lane district2 (横浜市地区計画条例 第11条): the site across the district's edge or two subareas.
  if (v.contains("straddle") && !v.at("straddle").is_null()) {
    const json& s = v.at("straddle");
    onlyKeys(s, "区域・地区にまたがる敷地（straddle）", {"other", "majority", "line", "note"});
    json q = json::object();
    q["other"] = oneLine(s.value("other", json("")), "もう一方（other：outside か地区の名前）");
    if (q["other"].get<std::string>().empty()) throw Fail{"straddle.other は \"outside\"（区域外）か、もう一方の地区の名前を入れます"};
    q["majority"] = choice(s.value("majority", json("")), "敷地の過半（majority）", {"this", "other"});
    if (s.contains("line") && !s.at("line").is_null()) {
      if (!s.at("line").is_array() || s.at("line").size() < 2) throw Fail{"straddle.line は敷地を横切る線の点 [[x, y], …]（mm、2 点以上）です"};
      json line = json::array();
      for (const json& p : s.at("line")) {
        if (!p.is_array() || p.size() != 2 || !p[0].is_number() || !p[1].is_number())
          throw Fail{"straddle.line の点は [x, y]（mm）です"};
        line.push_back({p[0].get<double>(), p[1].get<double>()});
      }
      q["line"] = line;
    }
    if (s.contains("note")) q["note"] = text(s.at("note"), "またがりの注");
    o["straddle"] = q;
  }
  if (o["status"] == "unchecked" && o.size() == 1) return json();
  return o;
}

json normalizeAgreement(const json& v) {
  if (v.is_null() || (v.is_object() && v.empty())) return json();
  onlyKeys(v, "建築協定", {"status", "name", "consulted", "source"});
  json o{{"status", choice(v.value("status", json("unchecked")), "status", {"unchecked", "outside", "inside"})}};
  if (v.contains("name")) {
    const std::string s = oneLine(v.at("name"), "協定名");
    if (!s.empty()) o["name"] = s;
  }
  o["consulted"] = choice(v.value("consulted", json("")), "協議の状況（consulted）", {"", "done", "in_progress"});
  if (o["consulted"] == "") o.erase("consulted");
  if (const json s = normalizeSource(v.value("source", json())); !s.is_null()) o["source"] = s;
  if (o["status"] == "unchecked" && o.size() == 1) return json();
  return o;
}

json keptOf(const Document& document) {
  json all = json::parse(document.settings().districtPlan, nullptr, false);
  return all.is_object() ? all : json::object();
}
json districtOf(const Document& document) {
  const json all = keptOf(document);
  return all.contains("district") && all.at("district").is_object() ? all.at("district") : json::object();
}
json agreementOf(const Document& document) {
  const json all = keptOf(document);
  return all.contains("agreement") && all.at("agreement").is_object() ? all.at("agreement") : json::object();
}

std::string sourceText(const json& d) {
  if (!d.contains("source")) return {};
  const json& s = d.at("source");
  std::string out = s.value("title", std::string());
  if (s.contains("version")) out += "（" + s.at("version").get<std::string>() + "）";
  if (s.contains("url")) out += " " + s.at("url").get<std::string>();
  if (s.contains("checked_on")) out += "、" + s.at("checked_on").get<std::string>() + " に確かめた";
  if (s.contains("note")) out += "。" + s.at("note").get<std::string>();
  return out;
}
bool hasSource(const json& d) { return d.contains("source") && !d.at("source").value("title", std::string()).empty(); }

std::string districtName(const json& d) {
  std::string n = d.value("name", std::string());
  if (d.contains("subarea")) n += (n.empty() ? "" : "　") + d.at("subarea").get<std::string>();
  return n.empty() ? std::string("（地区計画の名前は未入力）") : n;
}

const json* item(const json& d, const char* key) {
  if (!d.contains("items") || !d.at("items").contains(key)) return nullptr;
  return &d.at("items").at(key);
}

std::string sitePrefix(const json& d) { return districtName(d) + "。"; }

// The site's area (the outline's, as the 計画概要 gives it) in m².
std::optional<double> siteAreaM2(const Document& document) {
  const auto& site = document.settings().siteBoundary;
  if (!site) return std::nullopt;
  const auto g = document.siteBoundaryGeometry(site->outline);
  if (!g || g->areaMm2 <= 0) return std::nullopt;
  return g->areaMm2 / 1e6;
}

PermitCheck siteAreaRow(const Document& document, const json& d, const json& v) {
  const double min = v.at("m2").get<double>();
  const double perUnit = v.value("per_unit_m2", 0.0);
  const bool unitsGiven = v.contains("units");
  const int units = v.value("units", 1);
  const double need = std::max(min, perUnit * units);
  std::string law = num(min) + " ㎡ 以上";
  if (perUnit > 0) law += "、かつ住戸の数 × " + num(perUnit) + " ㎡ 以上";
  std::string details = sitePrefix(d) + "条例の値：" + law + "。";
  if (perUnit > 0)
    details += unitsGiven ? "\n住戸の数 " + std::to_string(units) + "（入力）。"
                          : "\n住戸の数は入力が無いので 1 として計算（一戸建ての住宅。共同住宅などは住戸の数を入れます）。";
  if (v.contains("exempt_text") && !v.at("exempt_text").get<std::string>().empty())
    details += "\n適用の除外（条例の字）：" + v.at("exempt_text").get<std::string>() + "（当たるかは人が確かめる）";
  const auto area = siteAreaM2(document);
  if (!area) {
    details += "\n敷地境界が無いので、敷地面積と比べられません。";
    return {kDistrictSiteAreaItem, "未評価", details + "\n" + kLawBasis, {}, true};
  }
  const bool ok = *area + 1e-6 >= need;
  details += "\n敷地面積 " + fixed(*area, 2) + " ㎡ " + (ok ? "≧ " : "＜ ") + fixed(need, 2) + " ㎡";
  if (!ok) details += "（" + fixed(need - *area, 2) + " ㎡ 足りない）";
  details += "。敷地面積は指定した敷地境界の輪郭の面積（計画概要と同じ）。\n" + std::string(kLawBasis) + "。比べただけで、適合の判断ではありません。";
  return {kDistrictSiteAreaItem, ok ? "参考値内" : "規定外", details, {}, !ok};
}

PermitCheck useRow(const Document& document, const json& d, const json& v) {
  const auto outline = projectOutline(document);
  const std::string mainUse = outline.count("main_use") ? outline.at("main_use") : std::string();
  const std::string verdict = v.value("verdict", std::string());
  std::string details = sitePrefix(d) + "条例の字：" + v.value("text", std::string()) + "\n計画の主要用途：" +
                        (mainUse.empty() ? std::string("未入力（計画概要の項目）") : mainUse) +
                        "\n用途は字で照らすので、当たるかは人が判定します（AI は set_district_plan の items.use.verdict に人の答えを入れます）。"
                        "\n確認で照らすのは条例の字です（地区計画の計画書と字が違う事があります）。\n" + kLawBasis;
  if (verdict == "ok") return {kDistrictUseItem, "適合（人の判定）", details, {}, false};
  if (verdict == "ng") return {kDistrictUseItem, "規定外", details + "\n人の判定：当たらない（建てられない用途）。", {}, true};
  return {kDistrictUseItem, "要確認", details + "\n人の判定が未入力です。", {}, true};
}

PermitCheck ratioRow(const Document& document, const json& d) {
  const json* cov = item(d, "max_coverage_pct");
  const json* far = item(d, "max_far_pct");
  const auto area = siteAreaM2(document);
  const AreaTable areas = areaTable(document);
  std::string details = sitePrefix(d);
  std::string state = "参考値内";
  bool attention = false;
  const auto one = [&](const json* v, const char* name, bool known, double value) {
    if (!v) {
      details += std::string("\n") + name + "の最高限度：未入力（定めが無いなら「定めなし」）。";
      state = "未入力";
      attention = true;
      return;
    }
    if (isNone(*v)) {
      details += std::string("\n") + name + "の最高限度：定めなし（入力）。";
      return;
    }
    const double limit = v->get<double>();
    if (!area || !known) {
      details += std::string("\n") + name + "の最高限度 " + num(limit) + " %：敷地面積か面積の表が無く、比べられません。";
      if (state != "未入力") state = "未評価";
      attention = true;
      return;
    }
    const double actual = permitRatioPercent(document, value, *area * 1e6);  // lane sheets3 (N-3): as the other papers
    const bool ok = actual <= limit + 1e-9;
    details += std::string("\n") + name + " " + permitRatioText(actual) + " " + (ok ? "≦ " : "＞ ") + num(limit) + " %（条例）";
    if (!ok) {
      state = "規定外";
      attention = true;
    }
  };
  const OtherSiteBuildings others = otherSiteBuildings(document);  // lane formcheck1
  one(cov, "建蔽率", areas.buildingKnown && others.known, areas.buildingArea + others.buildingMm2);
  one(far, "容積率", areas.ratioKnown && others.known, permitRatioFloorArea(document, areas) * 1e6 + others.floorMm2);  // lane persona5 (C-4): as written
  details += "\n用途地域の指定の値（計画概要の項目）とも照らし、厳しい方が掛かります（法68条の8：区域の内外にわたる時は面積で按分）。"
             "緩和は見ていません。\n" + std::string(kLawBasis);
  return {kDistrictRatioItem, state, details, {}, attention};
}

PermitCheck noticeRow(const json& d) {
  std::string details = sitePrefix(d) + "確認の対象でない事（満たす・満たさないを付けません）：";
  bool any = false;
  if (d.contains("notification_only"))
    for (const json& n : d.at("notification_only")) {
      details += "\n・" + n.value("item", std::string()) + "（届出で確認）：" + n.value("text", std::string());
      any = true;
    }
  if (const json* v = item(d, "design_text"); v && !isNone(*v) && !v->get<std::string>().empty()) {
    details += "\n・形態又は意匠（条例。景観法の条例による時は市長の認定が要る）：" + v->get<std::string>();
    any = true;
  }
  if (!any) details += "\n・（届出だけの項目の入力はありません。計画書にあって条例に無い項目があれば入れます。AI は notification_only）";
  if (const json* v = item(d, "greening_min_pct"); v && !isNone(*v))
    details += "\n緑化率の最低限度 " + num(v->get<double>()) + " %（都市緑地法 第39条・第41条：確認の対象）。確認申請の前に緑化率の適合の証明が要る事があります。";
  const json p = d.value("procedures", json::object());
  const std::string n = p.value("notification", std::string());
  details += "\n地区計画の区域内の行為の届出（都市計画法 第58条の2、着手の 30 日前まで。確認申請を伴う時は確認申請の前）：";
  details += n == "done"           ? std::string("届出済")
             : n == "planned"      ? "届出予定" + (p.contains("notification_month") ? "（" + p.at("notification_month").get<std::string>() + "）" : std::string())
             : n == "not_required" ? std::string("不要（入力）")
                                   : std::string("未入力");
  details += "\n届出の内容が条例にした部分に合わないと、確認の審査が通りません。";
  const bool attention = n.empty();
  return {kDistrictNoticeItem, attention ? "要確認" : "知らせ", details, {}, attention};
}

std::string missingRow(const char* what) {
  return std::string(what) + "の値が未入力です。条例の別表から写して入れます（定めが無いなら「定めなし」）。推測では入れません。\n" + kInputWhere;
}

// The fences along a road: a piece of the fence whose middle is within 1 m of a road's edge (a fence that only ends at
// the road's corner does not face it).
bool fenceOnRoad(const Document& document, const SiteFence& f) {
  const auto& site = document.settings().siteBoundary;
  if (!site) return false;
  const auto g = document.siteBoundaryGeometry(site->outline);
  if (!g) return false;
  for (const auto& r : document.siteRoadEdges(*g)) {
    if (!r.road) continue;
    const double ax = r.edge[0].X(), ay = r.edge[0].Y(), bx = r.edge[1].X(), by = r.edge[1].Y();
    const double dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    if (len2 < 1e-9) continue;
    for (std::size_t i = 1; i < f.points.size(); ++i) {
      const double px = (f.points[i - 1][0] + f.points[i][0]) / 2, py = (f.points[i - 1][1] + f.points[i][1]) / 2;
      const double t = std::clamp(((px - ax) * dx + (py - ay) * dy) / len2, 0.0, 1.0);
      if (std::hypot(px - ax - dx * t, py - ay - dy * t) <= 1000.0) return true;
    }
  }
  return false;
}

PermitCheck fenceRow(const Document& document, const json& d, const json& v) {
  const bool roadOnly = v.value("road_only", false);
  std::string details = sitePrefix(d) + "条例の字：" +
                        (v.contains("text") && !v.at("text").get<std::string>().empty() ? v.at("text").get<std::string>()
                                                                                         : std::string("開放性のある物（生け垣・フェンスなど）")) +
                        (roadOnly ? "（道路に面する物だけ）" : "") + "。";
  const SiteFences fences = siteFencesOf(document);
  if (fences.none) return {kDistrictFenceItem, "対象外", details + "\n塀は無い（塀の入力）。", {}, false};
  if (fences.fences.empty())
    return {kDistrictFenceItem, "未入力", details + "\n塀の入力がありません（申請 › 敷地・配置図 › 塀を描く。無いなら「塀なし」）。", {}, true};
  int open = 0, review = 0, outside = 0;
  for (const SiteFence& f : fences.fences) {
    if (f.status == "remove") continue;
    const std::string label = fenceLabel(f);
    if (roadOnly && !fenceOnRoad(document, f)) {
      ++outside;
      details += "\n・" + label + "：道路に面しないので対象外";
      continue;
    }
    if (f.structure == "fence") {
      ++open;
      details += "\n・" + label + "：フェンス（開放性のある物の候補）";
    } else {
      ++review;
      details += "\n・" + label + "：ブロック・組積の部分がある。開放性の数値（段数・高さ）は条例に無いので、申請先・地区の決まりに確かめる";
      if (f.status == "existing") details += "（既存の塀の扱いも確かめる）";
    }
  }
  details += "\n" + std::string(kLawBasis) + "（令136条の2の5 第1項第10号）。比べただけで、適合の判断ではありません。";
  if (review > 0) return {kDistrictFenceItem, "要確認", details, {}, true};
  if (open == 0) return {kDistrictFenceItem, "対象外", details, {}, false};
  (void)outside;
  return {kDistrictFenceItem, "参考値内", details, {}, false};
}

PermitCheck wallRow(const Document& document, const json& d, const json& v) {
  const double road = v.value("road_m", 0.0) * 1000.0, neighbor = v.value("neighbor_m", 0.0) * 1000.0;
  std::set<std::string> exceptions;
  for (const json& e : v.value("exceptions", json::array())) exceptions.insert(e.get<std::string>());
  std::string details = sitePrefix(d) + "条例の値：道路側 " + (road > 0 ? num(road / 1000) + " m" : std::string("定めなし")) + "・隣地側 " +
                        (neighbor > 0 ? num(neighbor / 1000) + " m" : std::string("定めなし")) +
                        "（外壁又はこれに代わる柱の面、高さ 2 m を超える門・塀から敷地境界線まで）。";
  if (v.contains("text") && !v.at("text").get<std::string>().empty()) details += "\n条例の字：" + v.at("text").get<std::string>();
  const WallSetbackResult r = measureWallPosition(document, road, neighbor, true);
  if (!r.state.empty()) return {kDistrictWallItem, "未評価", details + "\n" + r.summary + "。", {}, true};
  if (r.closest)
    details += "\n外壁・柱の面から敷地境界線までの最短 " + besideLimitMm(r.closest->distanceMm, r.closest->limitMm, r.closest->distanceMm < r.closest->limitMm - kLimitAgreementMm) + " mm（" + r.closest->name + "、" +
               (r.closest->road ? "道路側" : "隣地側") + "の限度 " + grouped(r.closest->limitMm) + " mm）。";
  for (const auto& l : r.lines) details += "\n" + l;
  const auto kindName = [](const std::string& k) {
    return k == "wall" ? "壁" : k == "column" ? "柱" : k == "baywindow" ? "出窓" : k == "balcony" ? "バルコニー" : k == "fence" ? "門・塀（高さ 2 m 超）" : "ポーチの柱・袖壁";
  };
  std::vector<ObjectId> targets;
  bool wallsUnder = false, othersUnder = false;
  for (const WallSetbackPart& p : r.under) {
    details += "\n・" + std::string(kindName(p.kind)) + "「" + p.name + "」 " + besideLimitMm(p.againstMm, p.limitMm, true) + " mm ＜ " + (p.road ? "道路側 " : "隣地側 ") +
               grouped(p.limitMm) + " mm";
    if (!p.id.empty()) targets.push_back(p.id);
    if (p.kind == "wall" || p.kind == "column") wallsUnder = true;
    else othersUnder = true;
  }
  if (r.closest && targets.empty()) targets.push_back(r.closest->id);
  std::string state;
  if (r.under.empty() && !r.hiddenUnder.empty()) {  // lane lawsafe1
    state = "要確認";
    details += "\n隠している壁「" + r.hiddenUnder.front().name + "」が限度に満たない（" + besideLimitMm(r.hiddenUnder.front().againstMm, r.hiddenUnder.front().limitMm, true) +
               " mm）：表示して確かめる。";
    targets.assign(1, r.hiddenUnder.front().id);
  } else if (r.under.empty()) {
    state = "参考値内";
  } else if (wallsUnder && exceptions.count("centerline_3m") && r.underLengthMm <= 3000.0 + kLimitAgreementMm) {
    state = "要確認";
    details += "\n限度に満たない所の外壁の中心線の長さ " + fixed(r.underLengthMm / 1000.0, 2) + " m ≦ 3 m：条例の除外（中心線の長さの合計 3 m 以下）の候補。";
  } else if (wallsUnder) {
    state = "規定外";
    details += "\n限度に満たない所の外壁の中心線の長さ " + besideLimit(r.underLengthMm / 1000.0, 3.0, 2, r.underLengthMm > 3000.0 + kLimitAgreementMm) + " m" +
               (exceptions.count("centerline_3m") ? " ＞ 3 m。" : "（中心線 3 m の除外の入力なし）。");
  } else {
    state = "要確認";
    (void)othersUnder;
    details += "\n外壁・柱は限度以上。出窓・バルコニー・ポーチ・門塀などの取扱いを申請先に確かめる。";
  }
  if (exceptions.count("storage_2_3m_5m2") || exceptions.count("carport_2_3m"))
    details += "\n条例の除外（物置等 軒 2.3 m 以下・5 ㎡ 以内、車庫 軒 2.3 m 以下）は用途を読まないので照らしていない。";
  if (v.contains("exceptions_text") && !v.at("exceptions_text").get<std::string>().empty())
    details += "\n除外（条例の字）：" + v.at("exceptions_text").get<std::string>();
  details += "\n" + std::string(kLawBasis) + "（令136条の2の5 第1項第5号）。法54条の外壁の後退と両方掛かる時は、厳しい方。比べただけで、適合の判断ではありません。";
  return {kDistrictWallItem, state, details, targets, state != "参考値内"};
}

struct HeightFigures {
  std::optional<double> heightMm, eaveMm;
  std::optional<double> mostHeightMm;  // lane lawsafe1: with the hidden parts, from the lowest ground (ShadowMeasure)
  bool groundUnknown = false;
  std::optional<json> clause;     // the north clause chosen by the eave
  std::string clauseText;
  double reliefMm = 0;
};

HeightFigures heightFigures(const Document& document, const json& v) {
  HeightFigures f;
  const ShadowMeasure m = shadowMeasure(document);
  if (m.known) {
    f.heightMm = m.heightMm;
    f.mostHeightMm = m.mostHeightMm();
    f.groundUnknown = m.groundUnknown;
    f.eaveMm = m.eaveMm;
  }
  const json north = v.value("north", json::array());
  for (const json& n : north) {
    if (n.contains("eave_max_m") || n.contains("eave_over_m")) {
      if (!f.eaveMm) continue;
      const double e = *f.eaveMm / 1000.0;
      if (n.contains("eave_max_m") && e > n.at("eave_max_m").get<double>() + 1e-9) continue;
      if (n.contains("eave_over_m") && e <= n.at("eave_over_m").get<double>() + 1e-9) continue;
    }
    f.clause = n;
    break;
  }
  if (f.clause) {
    const json& n = *f.clause;
    f.clauseText = "真北方向の水平距離 × " + num(n.at("a").get<double>()) + " ＋ " + num(n.at("b_m").get<double>()) + " m";
    if (n.contains("eave_max_m")) f.clauseText += "（軒の高さ " + num(n.at("eave_max_m").get<double>()) + " m 以下）";
    if (n.contains("eave_over_m")) f.clauseText += "（軒の高さ " + num(n.at("eave_over_m").get<double>()) + " m を超える）";
  }
  if (v.value("north_ground_relief", false)) {
    const double higher = siteOrdinanceInputs(document).northGroundHigherMm;
    if (higher >= 1000.0) f.reliefMm = (higher - 1000.0) / 2;
  }
  return f;
}

PermitCheck heightRow(const Document& document, const json& d, const json& v) {
  std::string details = sitePrefix(d) + "条例の値：";
  const bool abs = v.contains("abs_m");
  const json north = v.value("north", json::array());
  {
    std::string law;
    if (abs) law = "高さ " + num(v.at("abs_m").get<double>()) + " m 以下";
    for (const json& n : north) {
      law += std::string(law.empty() ? "" : "、") + "真北方向 " + num(n.at("a").get<double>()) + " × 距離 ＋ " + num(n.at("b_m").get<double>()) + " m";
      if (n.contains("eave_max_m")) law += "（軒 ≦ " + num(n.at("eave_max_m").get<double>()) + " m）";
      if (n.contains("eave_over_m")) law += "（軒 ＞ " + num(n.at("eave_over_m").get<double>()) + " m）";
    }
    details += law + "。";
  }
  if (v.contains("text") && !v.at("text").get<std::string>().empty()) details += "\n条例の字：" + v.at("text").get<std::string>();
  const HeightFigures f = heightFigures(document, v);
  details += "\n建物の高さ " + (f.heightMm ? grouped(*f.heightMm) + " mm" : std::string("（測れない）")) + "・軒の高さ " +
             (f.eaveMm ? grouped(*f.eaveMm) + " mm" : std::string("（測れない）")) + "（地盤面から。日影規制と同じ測り方）。";
  std::string state = "参考値内";
  bool attention = false;
  std::vector<ObjectId> targets;
  const auto worse = [&](const std::string& s) {
    static const std::vector<std::string> order{"参考値内", "要確認", "未評価", "規定外"};
    const auto rank = [&](const std::string& x) { return std::find(order.begin(), order.end(), x) - order.begin(); };
    if (rank(s) > rank(state)) state = s;
    attention = attention || s != "参考値内";
  };
  if (abs) {
    const double cap = v.at("abs_m").get<double>() * 1000.0;
    if (!f.heightMm) {
      details += "\n絶対高さ：建物の高さを測れないので比べられません。";
      worse("未評価");
    } else {
      const bool ok = *f.heightMm <= cap + kLimitAgreementMm;
      details += "\n絶対高さ：" + besideLimitMm(*f.heightMm, cap, !ok) + (ok ? " ≦ " : " ＞ ") + grouped(cap) + " mm" +
                 "（屋上部分・棟飾の不算入は見ていない：高い側で比べた）。";
      if (!ok) {
        worse("規定外");
      } else if (f.groundUnknown) {  // lane lawsafe1
        details += "\n地盤面が決まりません：GL のレベルか、建物の接地外周・高さを入れます。";
        worse("要確認");
      } else if (*f.mostHeightMm > cap + kLimitAgreementMm) {
        details += "\n隠している部分か、いちばん低い地面・GL まで見ると高さは " + besideLimitMm(*f.mostHeightMm, cap, true) + " mm：隠している部分を表示し、地盤面を確かめます。";
        worse("要確認");
      }
    }
  }
  if (!north.empty()) {
    if (!f.clause) {
      details += "\n真北方向の限度：軒の高さが測れず、どの行が掛かるか決められません。";
      worse("未評価");
    } else {
      details += "\n真北方向の限度：" + f.clauseText + "。";
      if (f.reliefMm > 0) details += "北側の地盤が高い緩和（(差−1 m)/2 = " + grouped(f.reliefMm) + " mm、条例の定めの入力）を足した。";
      const auto study = document.settings().siteBoundary ? savedHeightStudy(document) : std::nullopt;
      if (!study) {
        details += "\n高さの検討（set_height_study：地盤面・隣地境界・北側の道路）が無いので、部分ごとの比べはしていません。";
        worse("未評価");
      } else {
        HeightDistrictRule rule;
        rule.heightCapMm = abs ? v.at("abs_m").get<double>() * 1000.0 : 0;
        const double b = f.clause->at("b_m").get<double>() * 1000.0 + f.reliefMm;
        rule.northRiseMm = b;
        rule.slant = {RegionSlantSegment{0, b, f.clause->at("a").get<double>()}};
        rule.roadOppositeSide = false;  // 前面道路の中心線から (the half width, on the study's word)
        rule.name = "地区計画の高さの最高限度";
        std::vector<ObjectId> parts, hidden;  // hidden (lane lawsafe1): not compared, so said, as 高さ制限との照合 does
        for (const Object& o : document.objects()) {
          const auto it = o.attributes.find("kind");
          const std::string kind = it == o.attributes.end() ? std::string() : it->second;
          if ((kind == "wall" || kind == "roof" || kind == "balcony" || kind == "canopy" || kind == "baywindow") && !o.shape.IsNull())
            (document.isVisible(o.id) ? parts : hidden).push_back(o.id);
        }
        const auto rows = parts.empty() ? Result<std::vector<NorthHeightPartRow>>::failure("壁・屋根がありません")
                                        : compareHeightDistrictRule(document, rule, study->boundaries, parts, study->groundZMm,
                                                                    study->singleNorthRoadConfirmed);
        if (!rows) {
          details += "\n部分ごとに比べられません：" + rows.error();
          worse("未評価");
        } else {
          int over = 0, review = 0;
          for (const auto& p : *rows) {
            if (p.state.rfind("超過", 0) == 0) {
              ++over;
              targets.push_back(p.id);
              details += "\n・" + p.name + "　" + (p.excessMm ? grouped(*p.excessMm) : std::string("?")) + " mm 超える";
            } else if (p.state == "要確認") {
              ++review;
              targets.push_back(p.id);
              details += "\n・" + p.name + "　要確認（確かめていない範囲にかかる）";
            }
          }
          details += "\n照らした部分 " + std::to_string(rows->size()) + "：超過 " + std::to_string(over) + "、要確認 " + std::to_string(review) +
                     "（高さの検討の地盤面・隣地境界・北側の道路の値で。北側が道路の時は道路の中心線から）。";
          if (!hidden.empty()) details += "\n隠している部分 " + std::to_string(hidden.size()) + " は比べていません。表示して確かめます。";
          if (over > 0) worse("規定外");
          else if (review > 0 || !hidden.empty()) worse("要確認");
        }
      }
    }
  }
  if (v.contains("exempt_text") && !v.at("exempt_text").get<std::string>().empty())
    details += "\n適用の除外（条例の字）：" + v.at("exempt_text").get<std::string>();
  details += "\n高度地区と両方掛かる時は両方で照らす（地区計画で高度地区が除かれるかは、申請先で確かめる）。\n" + std::string(kLawBasis) +
             "（令136条の2の5 第1項第6号）。比べただけで、適合の判断ではありません。";
  return {kDistrictHeightItem, state, details, targets, attention};
}

// Lane district2 (条例11条): the site across the district's edge or two subareas. Its words for the rows.
std::string straddleText(const json& d) {
  if (!d.contains("straddle")) return {};
  const json& s = d.at("straddle");
  const std::string other = s.value("other", std::string());
  return std::string("敷地が") + (other == "outside" ? "地区計画の区域の内外" : "地区（" + other + "）") + "にまたがる（入力）。敷地の過半は" +
         (s.value("majority", std::string()) == "this" ? "この地区" : other == "outside" ? "区域外" : other) + "。";
}
// 条例11条: 用途（5条）・敷地面積（8条）・建築面積（10条の2）は敷地の過半の属する区域・地区の規定を敷地の全部に（過半が区域外なら
// 掛からない）. The other items: the ordinance says nothing (未確定; read as 部分ごと) — a row that passes is 要確認 then.
void straddleWholeSite(PermitCheck& row, const json& d) {
  if (!d.contains("straddle")) return;
  const json& s = d.at("straddle");
  const std::string other = s.value("other", std::string());
  if (s.value("majority", std::string()) == "this") {
    row.details += "\n" + straddleText(d) + "条例第11条：過半がこの地区なので、この地区の規定を敷地の全部に。";
    return;
  }
  if (other == "outside") {
    row = {row.item, "対象外", sitePrefix(d) + straddleText(d) + "\n条例第11条：敷地の過半が区域外なので、この項目は掛かりません（入力による）。\n" + kLawBasis, {}, false};
  } else {
    row.details += "\n" + straddleText(d) + "条例第11条：敷地の過半が別の地区（" + other + "）なので、その地区の規定を敷地の全部に。ここの値では決まりません。";
    row.state = "要確認";
    row.attention = true;
  }
}
void straddleByParts(PermitCheck& row, const json& d, const char* how) {
  if (!d.contains("straddle")) return;
  row.details += "\n" + straddleText(d) + how;
  if (row.state == "参考値内" || row.state == "知らせ") {
    row.state = "要確認";
    row.attention = true;
  }
}
const char* kStraddleParts = "この項目の扱いは条例第11条に無い（未確定。部分ごとと読む案）。申請先に確かめます。配置図に区域・地区の境界線を描きます。";

}  // namespace

std::string districtStatusName(const std::string& status) {
  return status == "outside"           ? "区域外"
         : status == "inside_no_rules" ? "区域内（地区整備計画なし）"
         : status == "inside"          ? "区域内"
                                       : "確かめていない";
}
std::string agreementStatusName(const std::string& status) {
  return status == "outside" ? "区域外" : status == "inside" ? "区域内" : "確かめていない";
}

Result<std::string> normalizeDistrictPlan(const std::string& text) {
  const json in = json::parse(text, nullptr, false);
  if (in.is_discarded() || !(in.is_object() || in.is_null())) return Result<std::string>::failure("地区計画の入力は {…} の JSON です");
  try {
    json out = json::object();
    if (in.is_object()) {
      onlyKeys(in, "地区計画・建築協定", {"district", "agreement"});
      if (const json d = normalizeDistrict(in.value("district", json())); !d.is_null()) out["district"] = d;
      if (const json a = normalizeAgreement(in.value("agreement", json())); !a.is_null()) out["agreement"] = a;
    }
    return out.dump();
  } catch (const Fail& f) {
    return Result<std::string>::failure(f.message);
  } catch (const json::exception& e) {
    return Result<std::string>::failure(std::string("地区計画の入力を読めません：") + e.what());
  }
}

Result<std::string> withDistrictSection(const std::string& keptJson, const std::string& key, const std::string& section) {
  json all = json::parse(keptJson, nullptr, false);
  if (!all.is_object()) all = json::object();
  const json s = json::parse(section, nullptr, false);
  if (s.is_discarded()) return Result<std::string>::failure("入力を JSON で読めません");
  if (s.is_null() || (s.is_object() && s.empty())) all.erase(key);
  else all[key] = s;
  return normalizeDistrictPlan(all.dump());
}

std::string districtStatus(const Document& document) { return districtOf(document).value("status", std::string("unchecked")); }
std::string agreementStatus(const Document& document) { return agreementOf(document).value("status", std::string("unchecked")); }

std::vector<PermitCheck> districtSiteChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const json d = districtOf(document);
  const std::string status = d.value("status", std::string("unchecked"));
  const std::string source = sourceText(d);
  if (status == "unchecked") {
    out.push_back({kDistrictAreaItem, "未入力",
                   "敷地が地区計画の区域に入るかを確かめていません。都市計画図・市の地図（横浜市は iマッピーの「地区計画・建築協定の範囲」）で"
                   "確かめて、区域外か、区域内なら地区計画の名前・地区・出典と、条例の値を入れます。推測では入れません。\n" +
                       std::string(kInputWhere),
                   {}, true});
  } else if (status == "outside") {
    const bool src = hasSource(d);
    out.push_back({kDistrictAreaItem, src ? "対象外" : "入力不足",
                   "地区計画の区域外（入力）。" + (src ? "出典：" + source : std::string("出典が未入力です（何で確かめたかを入れます）。")), {}, !src});
  } else if (status == "inside_no_rules") {
    const bool src = hasSource(d);
    out.push_back({kDistrictAreaItem, src ? "対象外" : "入力不足",
                   districtName(d) + "。区域内だが地区整備計画が定められていない（入力）ので、建築物の制限・届出はありません（都市計画法 第12条の5 第8項）。" +
                       (src ? "\n出典：" + source : std::string("\n出典が未入力です。")),
                   {}, !src});
  } else {
    const bool src = hasSource(d);
    std::string details = districtName(d) + "（区域内）";
    if (d.contains("ordinance")) details += "\n条例：" + d.at("ordinance").get<std::string>();
    details += src ? "\n出典：" + source : std::string("\n出典が未入力です（条例の別表の名前・版・確かめた日を入れます）。");
    std::string none, missing;
    for (const auto& [key, label] : std::vector<std::pair<const char*, const char*>>{
             {"use", "用途"}, {"min_site_area", "敷地面積"}, {"wall_position", "壁面の位置"}, {"max_height", "高さ"},
             {"max_coverage_pct", "建蔽率"}, {"max_far_pct", "容積率"}, {"fence", "垣・さく"}}) {
      const json* v = item(d, key);
      if (!v) missing += std::string(missing.empty() ? "" : "・") + label;
      else if (isNone(*v)) none += std::string(none.empty() ? "" : "・") + label;
    }
    if (!none.empty()) details += "\n定めなし（入力）：" + none;
    if (!missing.empty()) details += "\n未入力：" + missing + "（それぞれの行）";
    if (d.contains("straddle"))
      details += "\n" + straddleText(d) + "条例第11条：用途・敷地面積の最低限度は敷地の過半の属する区域・地区の規定を敷地の全部に。"
                 "ほかの項目は条例に無い（未確定）。" + (d.at("straddle").contains("line") ? "" : "配置図の境界線は straddle.line を入れると描きます。");
    details += "\n確認で照らすのは条例の字・値です（地区計画の計画書と違う事があります）。条例に無い項目は届出だけです。\n" + std::string(kLawBasis);
    out.push_back({kDistrictAreaItem, src ? "区域内" : "入力不足", details, {}, !src});
    if (const json* v = item(d, "min_site_area"); !v)
      out.push_back({kDistrictSiteAreaItem, "未入力", missingRow("敷地面積の最低限度"), {}, true});
    else if (!isNone(*v)) {
      out.push_back(siteAreaRow(document, d, *v));
      straddleWholeSite(out.back(), d);
    }
    if (const json* v = item(d, "use"); !v)
      out.push_back({kDistrictUseItem, "未入力", missingRow("建築物の用途の制限"), {}, true});
    else if (!isNone(*v)) {
      out.push_back(useRow(document, d, *v));
      straddleWholeSite(out.back(), d);
    }
    {
      const json* c = item(d, "max_coverage_pct");
      const json* f = item(d, "max_far_pct");
      if (!(c && isNone(*c) && f && isNone(*f))) {
        out.push_back(ratioRow(document, d));
        straddleByParts(out.back(), d, "建蔽率・容積率は法第68条の8 により敷地の部分の面積で按分します（この行は按分していません）。");
      }
    }
    out.push_back(noticeRow(d));
  }
  // 建築協定: not a permit item (法6条1項の建築基準関係規定でない); its state and a notice.
  const json a = agreementOf(document);
  const std::string as = a.value("status", std::string("unchecked"));
  const std::string notice = "\n建築協定は確認の対象外（建築基準法 第69条〜第77条の協定で、法6条1項の建築基準関係規定ではない）。"
                             "協定の基準は協定書・運営委員会に確かめます。満たす・満たさないは付けません。";
  if (as == "unchecked") {
    out.push_back({kAgreementItem, "未確認", "敷地が建築協定の区域に入るかを確かめていません。" + notice + "\n入力：申請 › 敷地・配置図 › 地区計画・建築協定…（AI は set_building_agreement）",
                   {}, true});
  } else if (as == "outside") {
    out.push_back({kAgreementItem, "対象外", "建築協定の区域外（入力）。" + (hasSource(a) ? "出典：" + sourceText(a) : std::string()) + notice, {}, false});
  } else {
    const std::string consulted = a.value("consulted", std::string());
    std::string details = "建築協定の区域内：" + a.value("name", std::string("（協定名は未入力）")) + "。協議：" +
                          (consulted == "done" ? "協議済" : consulted == "in_progress" ? "協議中" : "未入力") + "。";
    if (hasSource(a)) details += "\n出典：" + sourceText(a);
    out.push_back({kAgreementItem, consulted.empty() ? "要確認" : "知らせ", details + notice, {}, consulted.empty()});
  }
  return out;
}

std::vector<PermitCheck> districtElevationChecks(const Document& document) {
  std::vector<PermitCheck> out;
  const json d = districtOf(document);
  if (d.value("status", std::string()) != "inside") return out;
  if (const json* v = item(d, "wall_position"); !v)
    out.push_back({kDistrictWallItem, "未入力", missingRow("壁面の位置の制限"), {}, true});
  else if (!isNone(*v))
    out.push_back(wallRow(document, d, *v));
  if (const json* v = item(d, "max_height"); !v)
    out.push_back({kDistrictHeightItem, "未入力", missingRow("高さの最高限度"), {}, true});
  else if (!isNone(*v))
    out.push_back(heightRow(document, d, *v));
  if (const json* v = item(d, "fence"); !v)
    out.push_back({kDistrictFenceItem, "未入力", missingRow("垣又はさくの構造"), {}, true});
  else if (!isNone(*v))
    out.push_back(fenceRow(document, d, *v));
  for (PermitCheck& row : out)
    if (row.state != "未入力") straddleByParts(row, d, kStraddleParts);  // lane district2 (条例11条)
  return out;
}

std::string districtPlanJson(const Document& document) {
  const json kept = keptOf(document);
  json out{{"district", kept.value("district", json::object())}, {"agreement", kept.value("agreement", json::object())},
           {"status", districtStatus(document)}, {"status_name", districtStatusName(districtStatus(document))},
           {"agreement_status", agreementStatus(document)}};
  const auto rowsOf = [](const std::vector<PermitCheck>& rows) {
    json list = json::array();
    for (const auto& c : rows)
      list.push_back({{"item", c.item}, {"state", c.state}, {"details", c.details}, {"targets", c.targets}, {"attention", c.attention}});
    return list;
  };
  out["stage1_rows"] = rowsOf(districtSiteChecks(document));
  out["stage10_rows"] = rowsOf(districtElevationChecks(document));
  const json d = districtOf(document);
  if (const json* v = item(d, "wall_position"); v && !isNone(*v) && d.value("status", std::string()) == "inside") {
    const WallSetbackResult r = measureWallPosition(document, v->value("road_m", 0.0) * 1000, v->value("neighbor_m", 0.0) * 1000, true);
    json w{{"road_mm", v->value("road_m", 0.0) * 1000}, {"neighbor_mm", v->value("neighbor_m", 0.0) * 1000},
           {"under_length_mm", std::round(r.underLengthMm)}};
    json line = json::array();
    for (const gp_Pnt& p : r.limitLine) line.push_back({p.X(), p.Y()});
    w["limit_line"] = line;  // lane B: the 壁面の位置の限度の線 on the site plan (細則 別表第1 (65))
    if (r.closest) w["closest"] = {{"id", r.closest->id}, {"name", r.closest->name}, {"distance_mm", std::round(r.closest->distanceMm)},
                                    {"road", r.closest->road}};
    json under = json::array();
    for (const auto& p : r.under)
      under.push_back({{"id", p.id}, {"name", p.name}, {"kind", p.kind}, {"distance_mm", std::round(p.againstMm)},
                       {"limit_mm", p.limitMm}, {"road", p.road}});
    w["under"] = under;
    out["wall_position"] = w;
  }
  if (const json* v = item(d, "max_height"); v && !isNone(*v) && d.value("status", std::string()) == "inside") {
    const HeightFigures f = heightFigures(document, *v);
    json h = json::object();
    h["height_mm"] = f.heightMm ? json(std::round(*f.heightMm)) : json();
    h["eave_mm"] = f.eaveMm ? json(std::round(*f.eaveMm)) : json();
    h["north_clause"] = f.clause ? *f.clause : json();
    h["north_clause_text"] = f.clauseText;
    h["relief_mm"] = f.reliefMm;
    out["height"] = h;
  }
  out["input"] = "set_district_plan（地区計画）・set_building_agreement（建築協定）。画面：申請 › 敷地・配置図 › 地区計画・建築協定…";
  // Lane district2: what the papers show (配置図・断面図・立面図・計画概要・照合表・届出書 第二面・提出図書).
  {
    json papers = json::object();
    const auto row = districtOutlineRow(document);
    papers["outline_row"] = {{"item", row[0]}, {"value", row[1]}, {"basis", row[2]}};
    const auto given = projectOutline(document);
    papers["other_zones"] = districtOtherZones(document, given.count("other_zones") ? given.at("other_zones") : std::string());
    if (const auto w = districtWallLimits(document)) papers["site_plan_wall_limit"] = {{"road_mm", w->roadMm}, {"neighbor_mm", w->neighborMm}};
    std::string why;
    if (const auto h = districtHeightRule(document, &why))
      papers["section_height_limit"] = {{"abs_mm", h->heightCapMm}, {"north_b_mm", h->northRiseMm ? json(*h->northRiseMm) : json()},
                                        {"north_a", h->slant.empty() ? json() : json(h->slant.front().slope)}};
    else if (!why.empty())
      papers["section_height_limit"] = {{"not_drawn", why}};
    if (const auto s = districtStraddle(document)) papers["straddle_line_points"] = s->line.size();
    const draw::Table table = districtCheckTable(document);
    if (!table.rows.empty()) papers["check_table"] = {{"title", table.title}, {"headers", table.headers}, {"rows", table.rows}};
    json side2 = json::object();
    for (const auto& [k, v] : agreementFormSide2(document)) side2[k] = v;
    papers["agreement_form_side2"] = side2;
    json subs = json::array();
    for (const auto& s : districtSubmissions(document)) subs.push_back({{"name", s.name}, {"notes", s.notes}, {"url", s.url}});
    papers["submissions"] = subs;
    out["papers"] = papers;
  }
  return out.dump();
}

// ---- Lane district2 ----

std::string districtTitle(const Document& document) {
  const json d = districtOf(document);
  if (d.value("status", std::string()) != "inside") return {};
  std::string n = d.value("name", std::string());
  if (d.contains("subarea")) n += (n.empty() ? "" : "　") + d.at("subarea").get<std::string>();
  return n;
}

std::optional<DistrictWallLimits> districtWallLimits(const Document& document) {
  const json d = districtOf(document);
  if (d.value("status", std::string()) != "inside") return std::nullopt;
  const json* v = item(d, "wall_position");
  if (!v || isNone(*v)) return std::nullopt;
  return DistrictWallLimits{v->value("road_m", 0.0) * 1000.0, v->value("neighbor_m", 0.0) * 1000.0};
}

std::optional<HeightDistrictRule> districtHeightRule(const Document& document, std::string* why) {
  const json d = districtOf(document);
  if (d.value("status", std::string()) != "inside") return std::nullopt;
  const json* v = item(d, "max_height");
  if (!v || isNone(*v)) return std::nullopt;
  HeightDistrictRule rule;
  rule.name = kDistrictHeightSource;
  rule.roadOppositeSide = false;  // 前面道路の中心線から (the half width, on the study's word), as the stage 10 row
  if (v->contains("abs_m")) rule.heightCapMm = v->at("abs_m").get<double>() * 1000.0;
  if (!v->value("north", json::array()).empty()) {
    const HeightFigures f = heightFigures(document, *v);
    if (!f.clause) {
      if (why) *why = "軒の高さが測れず、真北方向の限度のどの行が掛かるか決められない";
      if (rule.heightCapMm <= 0) return std::nullopt;
    } else {
      const double b = f.clause->at("b_m").get<double>() * 1000.0 + f.reliefMm;
      rule.northRiseMm = b;
      rule.slant = {RegionSlantSegment{0, b, f.clause->at("a").get<double>()}};
      rule.label = f.clauseText;
    }
  }
  return rule;
}

std::optional<DistrictFenceRule> districtFenceRule(const Document& document) {
  const json d = districtOf(document);
  if (d.value("status", std::string()) != "inside") return std::nullopt;
  const json* v = item(d, "fence");
  if (!v || isNone(*v)) return std::nullopt;
  DistrictFenceRule r;
  r.text = v->value("text", std::string());
  if (r.text.empty()) r.text = "開放性のある物（生け垣・フェンスなど）";
  r.roadOnly = v->value("road_only", false);
  return r;
}

std::optional<DistrictStraddle> districtStraddle(const Document& document) {
  const json d = districtOf(document);
  if (d.value("status", std::string()) != "inside" || !d.contains("straddle")) return std::nullopt;
  const json& s = d.at("straddle");
  DistrictStraddle out;
  out.other = s.value("other", std::string());
  out.majority = s.value("majority", std::string());
  double z = 0;
  if (const auto& site = document.settings().siteBoundary)
    if (const auto g = document.siteBoundaryGeometry(site->outline); g && !g->vertices.empty()) z = g->vertices.front().Z();
  for (const json& p : s.value("line", json::array())) out.line.emplace_back(p[0].get<double>(), p[1].get<double>(), z);
  out.label = out.other == "outside" ? "地区計画の区域の境界（向こう側：区域外）" : "地区の境界（向こう側：" + out.other + "）";
  return out;
}

std::vector<std::string> districtOutlineRow(const Document& document) {
  const json d = districtOf(document);
  const std::string status = d.value("status", std::string("unchecked"));
  // Short: the name goes in その他の区域 (districtOtherZones); this says the state.
  std::string value = std::string("地区計画 ") +
                      (status == "inside" ? "区域内" + (d.contains("subarea") ? "（" + d.at("subarea").get<std::string>() + "）" : std::string())
                       : status == "inside_no_rules" ? std::string("区域内（地区整備計画なし）")
                       : status == "outside" ? std::string("区域外")
                                             : std::string("未確認"));
  if (status == "inside") {
    if (d.contains("straddle")) value += "（敷地の一部）";
    const std::string n = d.value("procedures", json::object()).value("notification", std::string());
    value += n == "done" ? "・届出済" : n == "planned" ? "・届出予定" : "";
  }
  const std::string a = agreementStatus(document);
  value += "／建築協定 " + (a == "inside" ? agreementOf(document).value("name", std::string("区域内")) : a == "outside" ? std::string("区域外") : std::string("未確認"));
  std::string basis = "地区計画・建築協定の入力";
  if (status == "inside" || status == "outside" || status == "inside_no_rules") {
    const std::string title = d.contains("source") ? d.at("source").value("title", std::string()) : std::string();
    if (!title.empty()) basis += "。出典 " + title;
  }
  return {"地区計画・建築協定", value, basis};
}

std::string districtOtherZones(const Document& document, const std::string& given) {
  const json d = districtOf(document);
  const std::string status = d.value("status", std::string());
  if (status != "inside" && status != "inside_no_rules") return given;
  std::string name = d.value("name", std::string());
  if (name.empty()) return given;
  // 「栄長尾台地区地区計画（A地区）」: the subarea in brackets (調べ物 §3.1 の読みの案).
  std::string words = name + (d.contains("subarea") ? "（" + d.at("subarea").get<std::string>() + "）" : std::string());
  if (given.find(name) != std::string::npos) return given;
  return given.empty() ? words : given + "、" + words;
}

bool districtFenceFacesRoad(const Document& document, const SiteFence& fence) { return fenceOnRoad(document, fence); }

namespace {
// The first `max` characters of UTF-8 words (a table's cell is one line).
std::string shortWords(const std::string& s, std::size_t max, bool* cut = nullptr) {
  std::size_t chars = 0, i = 0;
  while (i < s.size() && chars < max) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    i += c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    ++chars;
  }
  if (cut) *cut = i < s.size();
  return i < s.size() ? s.substr(0, i) + "…" : s;
}
}  // namespace

draw::Table districtCheckTable(const Document& document) {
  draw::Table t;
  const json d = districtOf(document);
  if (d.value("status", std::string()) != "inside") return t;
  t.title = "地区計画の照合表";
  t.headers = {"項目", "地区計画の値（" + d.value("subarea", std::string("地区")) + "）", "計画の値", "判定", "確認の対象"};
  std::map<std::string, std::string> states;
  for (const auto& rows : {districtSiteChecks(document), districtElevationChecks(document)})
    for (const auto& r : rows) states[r.item] = r.state;
  const auto stateOf = [&](const char* item) { return states.count(item) ? states.at(item) : std::string("―"); };
  std::vector<std::string> notes;
  const auto noted = [&](const std::string& words, std::size_t max = 30) {
    bool cut = false;
    std::string s = shortWords(words, max, &cut);
    if (cut) {
      notes.push_back("注" + std::to_string(notes.size() + 1) + "：" + words);
      s += "（注" + std::to_string(notes.size()) + "）";
    }
    return s;
  };
  const auto none = [&](const char* label) { t.rows.push_back({label, "定めなし", "―", "―", "○"}); };
  const auto missing = [&](const char* label) { t.rows.push_back({label, "未入力", "―", "未入力", "○"}); };
  // 用途
  if (const json* v = item(d, "use"); !v) missing("建築物の用途");
  else if (isNone(*v)) none("建築物の用途");
  else {
    const auto outline = projectOutline(document);
    t.rows.push_back({"建築物の用途", noted(v->value("text", std::string())), outline.count("main_use") ? outline.at("main_use") : std::string("未入力"),
                      stateOf(kDistrictUseItem), "○"});
  }
  // 敷地面積の最低限度
  if (const json* v = item(d, "min_site_area"); !v) missing("敷地面積の最低限度");
  else if (isNone(*v)) none("敷地面積の最低限度");
  else {
    std::string law = num(v->at("m2").get<double>()) + " ㎡";
    if (v->value("per_unit_m2", 0.0) > 0) law += "かつ住戸数×" + num(v->at("per_unit_m2").get<double>()) + " ㎡";
    const auto area = siteAreaM2(document);
    t.rows.push_back({"敷地面積の最低限度", law, area ? fixed(*area, 2) + " ㎡（住戸 " + std::to_string(v->value("units", 1)) + "）" : std::string("―"),
                      stateOf(kDistrictSiteAreaItem), "○"});
  }
  // 壁面の位置
  if (const json* v = item(d, "wall_position"); !v) missing("壁面の位置");
  else if (isNone(*v)) none("壁面の位置");
  else {
    const double road = v->value("road_m", 0.0), neighbor = v->value("neighbor_m", 0.0);
    std::string law = "道路側 " + (road > 0 ? fixed(road, 1) + " m" : std::string("なし")) + "・隣地側 " + (neighbor > 0 ? fixed(neighbor, 1) + " m" : std::string("なし"));
    const WallSetbackResult r = measureWallPosition(document, road * 1000, neighbor * 1000, true);
    std::string plan = "―";
    if (r.state.empty()) {
      plan = "外壁・柱の面から最短：";
      plan += r.closestRoad ? "道路側 " + grouped(r.closestRoad->roadMm) + " mm" : std::string("道路側 ―");
      plan += r.closestNeighbor ? "・隣地側 " + grouped(r.closestNeighbor->neighborMm) + " mm" : std::string("・隣地側 ―");
    }
    t.rows.push_back({"壁面の位置", law, plan, stateOf(kDistrictWallItem), "○"});
  }
  // 高さの最高限度
  if (const json* v = item(d, "max_height"); !v) missing("高さの最高限度");
  else if (isNone(*v)) none("高さの最高限度");
  else {
    std::string law;
    if (v->contains("abs_m")) law = num(v->at("abs_m").get<double>()) + " m";
    const HeightFigures fig = heightFigures(document, *v);
    if (!fig.clauseText.empty()) law += (law.empty() ? "" : "・") + fig.clauseText;
    else if (!v->value("north", json::array()).empty()) law += (law.empty() ? "" : "・") + std::string("真北方向の限度（軒で選ぶ）");
    std::string plan = std::string("高さ ") + (fig.heightMm ? grouped(*fig.heightMm) + " mm" : std::string("―")) + "・軒 " +
                       (fig.eaveMm ? grouped(*fig.eaveMm) + " mm" : std::string("―"));
    t.rows.push_back({"高さの最高限度", law, plan, stateOf(kDistrictHeightItem), "○"});
  }
  // 建蔽率・容積率
  {
    const json* c = item(d, "max_coverage_pct");
    const json* fa = item(d, "max_far_pct");
    if (c && isNone(*c) && fa && isNone(*fa)) {
      none("建蔽率・容積率の最高限度");
    } else {
      const auto pct = [&](const json* v) { return !v ? std::string("未入力") : isNone(*v) ? std::string("定めなし") : num(v->get<double>()) + " %"; };
      const AreaTable areas = areaTable(document);
      const auto area = siteAreaM2(document);
      std::string plan = "―";
      const OtherSiteBuildings others = otherSiteBuildings(document);  // lane formcheck1
      if (area && areas.buildingKnown && areas.ratioKnown && others.known)
        plan = permitRatioText(permitRatioPercent(document, areas.buildingArea + others.buildingMm2, *area * 1e6)) + "・" +  // lane persona5 (C-4)
               permitRatioText(permitRatioPercent(document, permitRatioFloorArea(document, areas) * 1e6 + others.floorMm2, *area * 1e6));
      t.rows.push_back({"建蔽率・容積率の最高限度", pct(c) + "・" + pct(fa), plan, stateOf(kDistrictRatioItem), "○"});
    }
  }
  // 垣又はさくの構造
  if (const json* v = item(d, "fence"); !v) missing("垣又はさくの構造");
  else if (isNone(*v)) none("垣又はさくの構造");
  else {
    std::string plan;
    const SiteFences fences = siteFencesOf(document);
    if (fences.none) plan = "塀なし";
    for (const SiteFence& fe : fences.fences) {
      if (fe.status == "remove") continue;
      if (v->value("road_only", false) && !fenceOnRoad(document, fe)) continue;
      plan += (plan.empty() ? "" : "・") + fenceLabel(fe);
    }
    if (plan.empty()) plan = v->value("road_only", false) ? "道路に面する塀なし" : "―";
    t.rows.push_back({"垣又はさくの構造", noted(v->value("text", std::string("開放性のある物")) + (v->value("road_only", false) ? "（道路に面する物）" : "")),
                      noted(plan, 40), stateOf(kDistrictFenceItem), "○"});
  }
  // 緑化率（都市緑地法：確認の対象）・形態意匠（認定）・届出だけの項目
  if (const json* v = item(d, "greening_min_pct"); v && !isNone(*v))
    t.rows.push_back({"緑化率の最低限度", num(v->get<double>()) + " %", "緑化率の適合証明で", "確認申請の前に証明", "○（都市緑地法）"});
  if (const json* v = item(d, "design_text"); v && !isNone(*v))
    t.rows.push_back({"形態又は意匠", noted(v->get<std::string>()), "―", "市長の認定で確認", "×（認定）"});
  for (const json& n : d.value("notification_only", json::array()))
    t.rows.push_back({n.value("item", std::string()), noted(n.value("text", std::string())), "―", "届出で確認", "×（届出）"});
  {
    const json p = d.value("procedures", json::object());
    const std::string n = p.value("notification", std::string());
    t.rows.push_back({"行為の届出（都市計画法 第58条の2）", "着手の 30 日前まで（確認申請の前）",
                      n == "done" ? "届出済" : n == "planned" ? "届出予定" + (p.contains("notification_month") ? "（" + p.at("notification_month").get<std::string>() + "）" : std::string())
                      : n == "not_required" ? "不要（入力）" : "未入力",
                      n.empty() ? "要確認" : "知らせ", "×（届出）"});
  }
  t.notes.push_back(districtTitle(document) + "。出典：" + sourceText(d));
  if (d.contains("straddle")) t.notes.push_back(straddleText(d) + "条例第11条（用途・敷地面積は過半の地区の規定を敷地の全部に。ほかの項目は部分ごと：未確定）。");
  t.notes.push_back("判定は入力した値と比べただけで、適合の判断ではありません。「届出で確認」は計画書にあって条例に無い項目：確認の対象でなく、届出で照らされます。");
  for (auto& n : notes) t.notes.push_back(std::move(n));
  t.notes.push_back(kLawBasis);
  return t;
}

std::vector<DistrictSubmission> districtSubmissions(const Document& document) {
  std::vector<DistrictSubmission> out;
  const json d = districtOf(document);
  if (d.value("status", std::string()) != "inside") return out;
  const Region* region = regionOf(document);
  const auto url = [&](const char* key) {
    if (!region) return std::string();
    const auto it = region->districtProcedures.find(key);
    return it == region->districtProcedures.end() ? std::string() : it->second.url;
  };
  const json p = d.value("procedures", json::object());
  const std::string n = p.value("notification", std::string());
  if (n != "not_required")
    out.push_back({"地区計画の区域内における行為の届出書（都市計画法 第58条の2）", "地区計画.*届出|行為の届出", "地区計画の照合表",
                   std::string("確認申請の前に届出（") + (n == "done" ? "届出済" : n == "planned" ? "届出予定" : "状況は未入力") +
                       "）。添付に照合表（制限に適合している状況）・配置図・立面図。届出先は地区ごとの担当課",
                   url("notification")});
  if (const json* v = item(d, "greening_min_pct"); v && !isNone(*v))
    out.push_back({"緑化率の適合証明（都市緑地法 第41条）", "緑化", {}, "緑化率 " + num(v->get<double>()) + " % 以上。確認申請の前に証明を受ける",
                   url("greening")});
  if (const json* v = item(d, "design_text"); v && !isNone(*v))
    out.push_back({"形態意匠の認定証（景観法 第76条の条例）", "形態意匠|認定", {}, "市長の認定。認定証の交付後でなければ工事できない", url("design")});
  return out;
}

std::map<std::string, std::string> agreementFormSide2(const Document& document) {
  std::map<std::string, std::string> v;
  const json a = agreementOf(document);
  const std::string as = a.value("status", std::string());
  if (as == "outside") v["check_agreement_not_required"] = "1";
  if (as == "inside") {
    const std::string c = a.value("consulted", std::string());
    if (c == "done") v["check_agreement_consulted_done"] = "1";
    if (c == "in_progress") v["check_agreement_consulted_in_progress"] = "1";
    if (a.contains("name")) v["agreement_name"] = a.at("name").get<std::string>();
  }
  const json d = districtOf(document);
  const std::string ds = d.value("status", std::string());
  if (ds == "outside" || ds == "inside_no_rules") v["check_district_not_required"] = "1";
  if (ds == "inside") {
    const json p = d.value("procedures", json::object());
    const std::string n = p.value("notification", std::string());
    if (n == "done") v["check_district_notified"] = "1";
    if (n == "planned") {
      v["check_district_planned"] = "1";
      if (p.contains("notification_month")) v["district_planned_month"] = p.at("notification_month").get<std::string>();
    }
    if (n == "not_required") v["check_district_not_required"] = "1";
    const std::string title = districtTitle(document);
    if (!title.empty()) v["district_area_name"] = title;
  }
  return v;
}

}  // namespace sbr::doc
