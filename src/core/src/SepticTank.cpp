// Lane septic (docs/lanes/septic.md): the septic tank's rows and table (SepticTank.h). The law's words and figures as
// read on e-Gov (建築基準法 第31条, 施行令 第32条・第33条・第35条, 施行規則 第1条の3 第4項 表一（四）（十八）・表二, 浄化槽法
// 第2条・第3条・第3条の2; read 2026-12-20) and JIS A 3302-2000 表 2-イ as a 特定行政庁 quotes it (静岡県 住安第3117号, read 2026-12-24); nothing else.
#include "sbr/doc/SepticTank.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <nlohmann/json.hpp>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"

namespace sbr::doc {
namespace {
using nlohmann::json;

std::string number(double v, int decimals = 1) {
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.*f", decimals, v);
  std::string s = buf;
  if (s.find('.') != std::string::npos) {
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
  }
  return s;
}

const char* const kLaw =
    "建築基準法施行規則 第1条の3 第4項 表一（四）（e-Gov、2026-11-24 施行の版、2026-12-20 確認）";

// The worst of the states of the tanks' rows.
std::string worse(const std::string& a, const std::string& b) {
  static const std::vector<std::string> order = {"令の値外", "要確認", "入力不足", "未入力", "未評価", "令の値内", "入力済み"};
  const auto rank = [&](const std::string& s) {
    const auto it = std::find(order.begin(), order.end(), s);
    return it == order.end() ? static_cast<long>(order.size()) : static_cast<long>(it - order.begin());
  };
  if (a.empty()) return b;
  return rank(a) <= rank(b) ? a : b;
}

struct Performance {
  std::string state, words;
};
// The tank's figures against 令第32条第1項.
Performance performanceOf(const SepticTank& t) {
  Performance p;
  std::vector<std::string> given;
  if (t.bodRemoval) given.push_back("BOD 除去率 " + number(*t.bodRemoval) + "%");
  if (t.bodOut) given.push_back("放流水の BOD " + number(*t.bodOut) + " mg/L");
  if (t.coliform) given.push_back("放流水の大腸菌数 " + number(*t.coliform, 0) + " CFU/mL");
  for (std::size_t i = 0; i < given.size(); ++i) p.words += (i ? "・" : "") + given[i];
  if (!t.bodRemoval && !t.bodOut) {
    p.state = "未入力";
    p.words = "BOD の除去率・放流水の BOD（型式の認定書・メーカーの資料の値）が未入力";
    return p;
  }
  const SepticRequirement need = septicRequirement(t.zone, t.people);
  if (!need.known) {
    p.state = "未評価";
    p.words += "。令第32条第1項の表の行が決まらない（" +
               std::string(t.zone.empty() ? "区域が未入力" : "処理対象人員が未入力") + "）";
    return p;
  }
  bool out = false;
  std::vector<std::string> checks;
  if (t.bodRemoval) {
    const bool ok = *t.bodRemoval >= need.minRemoval - 1e-9;
    out = out || !ok;
    checks.push_back("除去率 " + number(need.minRemoval, 0) + "% 以上" + (ok ? "（値内）" : "（下回る）"));
  }
  if (t.bodOut) {
    const bool ok = *t.bodOut <= need.maxBod + 1e-9;
    out = out || !ok;
    checks.push_back("放流水の BOD " + number(need.maxBod, 0) + " mg/L 以下" + (ok ? "（値内）" : "（超える）"));
  }
  if (t.coliform) {
    const bool ok = *t.coliform <= kSepticColiformMax + 1e-9;
    out = out || !ok;
    checks.push_back("大腸菌数 800 CFU/mL 以下" + std::string(ok ? "（値内）" : "（超える）"));
  }
  p.words += "。令第32条（" + need.words.substr(0, need.words.find("：")) + "）：";
  for (std::size_t i = 0; i < checks.size(); ++i) p.words += (i ? "・" : "") + checks[i];
  std::vector<std::string> missing;
  if (!t.bodRemoval) missing.push_back("BOD の除去率");
  if (!t.bodOut) missing.push_back("放流水の BOD");
  if (!t.coliform) missing.push_back("放流水の大腸菌数（同項第二号）");
  if (out) p.state = "令の値外";
  else if (!missing.empty()) p.state = "入力不足";
  else p.state = "令の値内";
  if (!missing.empty()) {
    p.words += "。未入力：";
    for (std::size_t i = 0; i < missing.size(); ++i) p.words += (i ? "・" : "") + missing[i];
  }
  return p;
}
}  // namespace

const char* const kSepticSpecTitle = "浄化槽の仕様書";

std::string sewageDisposalOf(const Document& document) {
  const SiteDrainage d = siteDrainageOf(document);
  if (!d.disposal.empty()) return d.disposal;
  if (!d.sewers.empty() ||
      std::any_of(d.points.begin(), d.points.end(), [](const DrainagePoint& p) { return p.kind == "public_basin"; }))
    return "public_sewer";
  return {};
}

std::string septicZoneLabel(const std::string& zone) {
  if (zone == "special") return "特定行政庁が衛生上特に支障があると認めて規則で指定する区域";
  if (zone == "lenient") return "特定行政庁が衛生上特に支障がないと認めて規則で指定する区域";
  if (zone == "other") return "その他の区域";
  return "未入力";
}

SepticRequirement septicRequirement(const std::string& zone, std::optional<double> people) {
  SepticRequirement r;
  if (zone == "lenient") {
    r = {true, 55, 120, "特に支障がないと指定する区域：除去率 55% 以上・放流水 120 mg/L 以下"};
    return r;
  }
  if (!people || (zone != "special" && zone != "other")) return r;
  const double n = *people;
  if (zone == "special") {
    if (n <= 50) r = {true, 65, 90, "特に支障があると指定する区域・50 人以下"};
    else if (n <= 500) r = {true, 70, 60, "特に支障があると指定する区域・51 人以上 500 人以下"};
    else r = {true, 85, 30, "特に支障があると指定する区域・501 人以上"};
  } else {
    if (n <= 500) r = {true, 65, 90, "その他の区域・500 人以下"};
    else if (n <= 2000) r = {true, 70, 60, "その他の区域・501 人以上 2,000 人以下"};
    else r = {true, 85, 30, "その他の区域・2,001 人以上"};
  }
  r.words += "：除去率 " + number(r.minRemoval, 0) + "% 以上・放流水 " + number(r.maxBod, 0) + " mg/L 以下";
  return r;
}

SepticPeopleReference septicPeopleReference(const Document& document) {
  SepticPeopleReference r;
  const AreaTable areas = areaTable(document);
  r.area = legalFloorKnown(areas) ? permitTotalFloorArea(document, areas) : 0.0;  // lane codereview3
  if (r.area <= 0) {
    r.words = "延べ面積が出ない（床・室が無い）ので、JIS A 3302 の住宅の式の参考値は出せない";
    return r;
  }
  // Lane lawaudit1: 告示3184号 names JIS A 3302 without a year: the edition now used is the 2000 one (静岡県 住安第3117号 quotes its 表 2-イ
  // 住宅: 130 m² 以下 5 人, 超える 7 人). The 1988 edition's formula (n = 5 + (A − 100) / 30) was used here before.
  const double n = r.area <= 130 ? 5.0 : 7.0;
  r.people = n;
  r.words = "参考：JIS A 3302-2000 表 2-イ 住宅（延べ面積 A ≤ 130 m² は 5 人、130 m² を超えると 7 人）で 延べ面積 " + number(r.area, 2) + " m² → " +
            number(n, 0) +
            " 人（一戸建ての住宅として。境の 130 m² は地域の平均の延べ面積で増減でき、特定行政庁が決めた値がある時はそれによる：例 静岡県は 145 m²。"
            "二世帯の住宅・共同住宅・他の用途は人が算定）";
  return r;
}

std::string septicTankLabel(const SepticTank& tank, int index, int count) {
  if (!tank.name.empty()) return "浄化槽 " + tank.name;
  return count > 1 ? "浄化槽 " + std::to_string(index + 1) : std::string("浄化槽");
}

std::vector<MepReviewRow> septicReview(const Document& document) {
  std::vector<MepReviewRow> out;
  const SiteDrainage site = siteDrainageOf(document);
  const std::string disposal = sewageDisposalOf(document);
  if (disposal.empty()) {
    out.push_back({"", "汚水の処理（公共下水道か浄化槽か）", "配置図", "未入力",
                   "敷地の排水（set_site_drainage の disposal、配置図の排水・擁壁の画面）で公共下水道か浄化槽かを選ぶ"
                   "（終末処理場を有する公共下水道以外に放流する時は屎尿浄化槽：法第31条第2項）"});
    return out;
  }
  if (disposal != "septic") return out;
  const auto& tanks = site.septicTanks;
  const int count = static_cast<int>(tanks.size());
  const std::string spec = kSepticSpecTitle;
  if (tanks.empty()) {
    out.push_back({"", "浄化槽の位置及び当該浄化槽からの放流水の放流先又は放流方法", "配置図", "未入力",
                   "汚水の処理が浄化槽：位置（set_site_drainage の septic_tanks）を入れる（表一（四）・（十八））"});
    for (const char* item : {"浄化槽の汚物処理性能", "浄化槽の処理対象人員及びその算出方法", "浄化槽の処理方式", "浄化槽の各槽の有効容量"})
      out.push_back({"", item, spec, "未入力", "浄化槽が未入力"});
    out.push_back({"", "浄化槽の構造", "浄化槽の構造詳細図", "未入力", "浄化槽が未入力"});
    return out;
  }
  const SepticPeopleReference reference = septicPeopleReference(document);
  MepReviewRow place{"", "浄化槽の位置及び当該浄化槽からの放流水の放流先又は放流方法", "配置図", "", ""};
  MepReviewRow performance{"", "浄化槽の汚物処理性能", spec, "", ""};
  MepReviewRow people{"", "浄化槽の処理対象人員及びその算出方法", spec, "", ""};
  MepReviewRow method{"", "浄化槽の処理方式", spec, "", ""};
  MepReviewRow volumes{"", "浄化槽の各槽の有効容量", spec, "", ""};
  MepReviewRow structure{"", "浄化槽の構造", "浄化槽の構造詳細図", "", ""};
  MepReviewRow model{"", "浄化槽の型式（告示の構造方法か国土交通大臣の認定：法第31条第2項）", spec, "", ""};
  const auto add = [&](MepReviewRow& row, const std::string& state, const std::string& label, const std::string& words) {
    row.state = worse(row.state, state);
    row.details += (row.details.empty() ? "" : "\n") + (count > 1 ? label + "：" : std::string()) + words;
  };
  const bool sewerToo = !site.sewers.empty() ||
                        std::any_of(site.points.begin(), site.points.end(), [](const DrainagePoint& p) { return p.kind == "public_basin"; });
  for (int i = 0; i < count; ++i) {
    const SepticTank& t = tanks[static_cast<std::size_t>(i)];
    const std::string label = septicTankLabel(t, i, count);
    const std::string at = "位置 (" + number(t.at[0], 0) + ", " + number(t.at[1], 0) + ")";
    if (t.discharge.empty()) add(place, "入力不足", label, at + "・放流先又は放流方法が未入力");
    else add(place, sewerToo ? "要確認" : "入力済み", label, at + "・放流先 " + t.discharge);
    const Performance p = performanceOf(t);
    add(performance, p.state, label, p.words);
    // 処理対象人員
    if (!t.people && t.peopleMethod.empty()) {
      add(people, "未入力", label, "処理対象人員と算出方法が未入力。" + reference.words);
    } else if (!t.people) {
      add(people, "入力不足", label, "処理対象人員が未入力（算出方法：" + t.peopleMethod + "）。" + reference.words);
    } else if (t.peopleMethod.empty()) {
      add(people, "入力不足", label, number(*t.people) + " 人。算出方法が未入力。" + reference.words);
    } else {
      std::string words = number(*t.people) + " 人（" + t.peopleMethod + "）";
      std::string state = "入力済み";
      if (reference.people && std::abs(*reference.people - *t.people) > 0.05) {
        words += "。" + reference.words + "。違いは算出方法で説明する（JIS 2 ただし書・令和8年7月3日の通知の平均など）";
        state = "要確認";
      }
      add(people, state, label, words);
    }
    add(method, t.method.empty() ? "未入力" : "入力済み", label, t.method.empty() ? std::string("処理方式が未入力") : t.method);
    add(volumes, t.volumes.empty() ? "未入力" : "入力済み", label,
        t.volumes.empty() ? std::string("各槽の有効容量が未入力（型式の資料の値）") : t.volumes);
    add(structure, t.structure.empty() ? "未入力" : "入力済み", label,
        t.structure.empty() ? std::string("浄化槽の構造詳細図（メーカーの図面など）が未入力") : "添付：" + t.structure);
    add(model, t.model.empty() ? "未入力" : "入力済み", label,
        t.model.empty() ? std::string("型式・認定番号が未入力")
                        : t.model + "（国土交通大臣の認定を受けた構造なら認定書の写しを添える：規則第1条の3 第4項 表二（一）（八））");
  }
  if (sewerToo)
    place.details += "\n公共下水道の本管・公共ますも入っている。処理区域内（下水道法第2条第8号）なら、便所は公共下水道に連結した"
                     "水洗便所（法第31条第1項）";
  performance.details += "\n令第32条第2項（地下浸透方式）・第3項（水質汚濁防止法の排水基準・浄化槽法第4条第1項の技術上の基準が"
                         "より厳しい時）は照らしていない";
  for (MepReviewRow* r : {&place, &performance, &people, &method, &volumes, &structure, &model}) out.push_back(*r);
  return out;
}

draw::Table septicSpecTable(const Document& document) {
  draw::Table t;
  t.title = kSepticSpecTitle;
  t.headers = {"明示すべき事項（表一（四））", "内容", "状態"};
  const SiteDrainage site = siteDrainageOf(document);
  const int count = static_cast<int>(site.septicTanks.size());
  const SepticPeopleReference reference = septicPeopleReference(document);
  if (count == 0) {
    for (const char* item : {"浄化槽の汚物処理性能", "浄化槽の処理対象人員及びその算出方法", "浄化槽の処理方式", "浄化槽の各槽の有効容量"})
      t.rows.push_back({item, "未入力", "未入力"});
  }
  for (int i = 0; i < count; ++i) {
    const SepticTank& k = site.septicTanks[static_cast<std::size_t>(i)];
    const std::string prefix = count > 1 ? septicTankLabel(k, i, count) + "：" : std::string();
    // The performance in short rows (a long cell makes the table wider than the paper): the area's row of 令第32条, then
    // each figure against it.
    const Performance p = performanceOf(k);
    const SepticRequirement need = septicRequirement(k.zone, k.people);
    std::string row = need.known ? need.words.substr(0, need.words.find("：")) + "（令第32条第1項の表）"
                                 : k.zone.empty() ? std::string("区域が未入力") : std::string("処理対象人員が未入力");
    t.rows.push_back({prefix + "浄化槽の汚物処理性能", row, p.state});
    const auto figure = [&](const std::string& what, const std::optional<double>& v, const std::string& unit,
                            std::optional<double> limit, bool atLeast) {
      std::string words = v ? number(*v, unit == "CFU/mL" ? 0 : 1) + " " + unit : std::string("未入力");
      std::string state = v ? "未評価" : "未入力";
      if (v && limit) {
        const bool ok = atLeast ? *v >= *limit - 1e-9 : *v <= *limit + 1e-9;
        words += "（" + number(*limit, 0) + " " + unit + (atLeast ? " 以上" : " 以下") + "）";
        state = ok ? "令の値内" : "令の値外";
      }
      t.rows.push_back({"　" + what, words, state});
    };
    figure("BOD の除去率", k.bodRemoval, "%", need.known ? std::optional<double>(need.minRemoval) : std::nullopt, true);
    figure("放流水の BOD", k.bodOut, "mg/L", need.known ? std::optional<double>(need.maxBod) : std::nullopt, false);
    figure("放流水の大腸菌数（同項第二号）", k.coliform, "CFU/mL", kSepticColiformMax, false);
    std::string people = k.people ? number(*k.people) + " 人" : std::string("未入力");
    people += "。算出方法：" + (k.peopleMethod.empty() ? std::string("未入力") : k.peopleMethod);
    t.rows.push_back({prefix + "浄化槽の処理対象人員及びその算出方法", people,
                      k.people && !k.peopleMethod.empty() ? "入力済み" : !k.people && k.peopleMethod.empty() ? "未入力" : "入力不足"});
    t.rows.push_back({prefix + "浄化槽の処理方式", k.method.empty() ? "未入力" : k.method, k.method.empty() ? "未入力" : "入力済み"});
    t.rows.push_back({prefix + "浄化槽の各槽の有効容量", k.volumes.empty() ? "未入力" : k.volumes, k.volumes.empty() ? "未入力" : "入力済み"});
    t.rows.push_back({prefix + "型式・認定番号", k.model.empty() ? "未入力" : k.model, k.model.empty() ? "未入力" : "入力済み"});
    t.rows.push_back({prefix + "放流水の放流先又は放流方法（配置図）", k.discharge.empty() ? "未入力" : k.discharge,
                      k.discharge.empty() ? "未入力" : "入力済み"});
    t.rows.push_back({prefix + "浄化槽の構造（構造詳細図）", k.structure.empty() ? "未入力" : "添付：" + k.structure,
                      k.structure.empty() ? "未入力" : "入力済み"});
  }
  t.notes.push_back(std::string(kLaw) + "「浄化槽の仕様書」。値は人が入れたまま。");
  t.notes.push_back("性能は令第32条第1項（表と第二号）に照らした。第2項・第3項は照らしていない。審査の合否ではありません。");
  if (reference.people)
    t.notes.push_back("処理対象人員の参考：JIS A 3302-2000 の住宅の表で " + number(*reference.people) + " 人（延べ面積 " +
                      number(reference.area, 2) + " m²。昭和44年建設省告示第3184号）。");
  return t;
}

std::string septicInfoJson(const Document& document) {
  const SiteDrainage site = siteDrainageOf(document);
  json out = json::object();
  out["disposal"] = sewageDisposalOf(document);
  out["disposal_given"] = site.disposal;
  json tanks = json::array();
  const int count = static_cast<int>(site.septicTanks.size());
  for (int i = 0; i < count; ++i) {
    const SepticTank& t = site.septicTanks[static_cast<std::size_t>(i)];
    const auto opt = [](const std::optional<double>& v) { return v ? json(*v) : json(nullptr); };
    const SepticRequirement need = septicRequirement(t.zone, t.people);
    const Performance p = performanceOf(t);
    tanks.push_back({{"label", septicTankLabel(t, i, count)}, {"at", t.at}, {"width_mm", t.widthMm}, {"length_mm", t.lengthMm},
                     {"people", opt(t.people)}, {"people_method", t.peopleMethod}, {"model", t.model}, {"method", t.method},
                     {"bod_removal", opt(t.bodRemoval)}, {"bod_out", opt(t.bodOut)}, {"coliform", opt(t.coliform)},
                     {"zone", t.zone}, {"zone_label", septicZoneLabel(t.zone)}, {"volumes", t.volumes},
                     {"discharge", t.discharge}, {"structure", t.structure}, {"note", t.note},
                     {"requirement", need.known ? json{{"min_bod_removal", need.minRemoval}, {"max_bod", need.maxBod},
                                                       {"max_coliform", kSepticColiformMax}, {"row", need.words}}
                                                : json(nullptr)},
                     {"performance", {{"state", p.state}, {"words", p.words}}}});
  }
  out["tanks"] = std::move(tanks);
  const SepticPeopleReference r = septicPeopleReference(document);
  out["people_reference"] = {{"people", r.people ? json(*r.people) : json(nullptr)}, {"area_m2", r.area}, {"words", r.words}};
  out["basis"] = "建築基準法 第31条、施行令 第32条・第33条・第35条、施行規則 第1条の3 第4項 表一（四）（十八）・表二（一）（八）、"
                 "浄化槽法 第3条の2（e-Gov、2026-12-20 確認）。処理対象人員の参考値は JIS A 3302-2000 表 2-イ 住宅（静岡県 令和3年2月1日 住安第3117号の引用、2026-12-24 確認）";
  return out.dump();
}

}  // namespace sbr::doc
