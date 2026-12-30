// docs/lanes/energy6.md §3. See the header.
#include "sbr/doc/EnergyHouseHistory.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <nlohmann/json.hpp>

#include "sbr/doc/EnergyWeb.h"
#include "sbr/doc/EnvelopeInputs.h"
#include "sbr/doc/Modeler.h"

namespace sbr::doc {
using json = nlohmann::json;

namespace {
constexpr const char* kKey = "energy_house_history";

std::string fixed(double v, int digits) {
  char text[64];
  std::snprintf(text, sizeof text, "%.*f", digits, v);
  return text;
}
std::optional<double> numberOf(const std::string& s) {
  if (s.empty()) return std::nullopt;
  char* end = nullptr;
  const double v = std::strtod(s.c_str(), &end);
  return *end == '\0' ? std::optional<double>(v) : std::nullopt;
}
int digitsOf(const std::string& s) {
  const std::size_t dot = s.find('.');
  return dot == std::string::npos ? 0 : static_cast<int>(s.size() - dot - 1);
}
std::string changeOf(const std::string& before, const std::string& after) {
  const auto a = numberOf(before), b = numberOf(after);
  if (!a || !b) return {};
  const int digits = std::max(digitsOf(before), digitsOf(after));
  const std::string text = fixed(std::abs(*b - *a), digits);
  if (text.find_first_not_of("0.") == std::string::npos) return "±0";
  return (*b > *a ? "+" : "-") + text;
}
std::string when(const HouseRun& run) {
  std::string t = run.sentAt.substr(0, 16);
  std::replace(t.begin(), t.end(), 'T', ' ');
  return t;
}
json toJson(const HouseRun& run) {
  json j = {{"sent_at", run.sentAt}, {"version", run.version}, {"hash", run.hash}, {"values", run.values}, {"conditions", run.conditions}};
  if (run.spec) j["fields"] = *run.spec;
  return j;
}
std::map<std::string, std::string> stringsOf(const json& j, const char* key) {
  std::map<std::string, std::string> out;
  if (j.contains(key) && j.at(key).is_object())
    for (const auto& [k, v] : j.at(key).items())
      if (v.is_string()) out[k] = v.get<std::string>();
  return out;
}
std::string textOf(const json& j, const char* key) { return j.contains(key) && j.at(key).is_string() ? j.at(key).get<std::string>() : std::string(); }
HouseRun fromJson(const json& j) {
  HouseRun run;
  run.sentAt = textOf(j, "sent_at");
  run.version = textOf(j, "version");
  run.hash = textOf(j, "hash");
  run.values = stringsOf(j, "values");
  run.conditions = stringsOf(j, "conditions");
  if (j.contains("fields") && j.at("fields").is_object()) run.spec = stringsOf(j, "fields");
  return run;
}
std::vector<HouseRun> kept(const Document& document) {
  std::vector<HouseRun> out;
  const json all = json::parse(document.settings().projectOutline, nullptr, false);
  if (!all.is_object() || !all.contains(kKey) || !all.at(kKey).is_object()) return out;
  const json& j = all.at(kKey);
  if (!j.contains("runs") || !j.at("runs").is_array()) return out;
  for (const json& r : j.at("runs"))
    if (r.is_object() && !textOf(r, "sent_at").empty()) out.push_back(fromJson(r));
  return out;
}
Status keep(Modeler& modeler, std::vector<HouseRun> runs) {
  if (runs.size() > kHouseRunsKept) runs.resize(kHouseRunsKept);
  json list = json::array();
  for (const HouseRun& r : runs) list.push_back(toJson(r));
  return modeler.setProjectOutlineData(kKey, json{{"runs", list}}.dump(), "", "", "Energy House Result");
}
}  // namespace

std::string HouseRun::value(const std::string& key) const {
  const auto it = values.find(key);
  return it == values.end() ? std::string() : it->second;
}

const std::vector<HouseResultLine>& houseConditionLines() {
  static const std::vector<HouseResultLine> lines = {{"region", "地域の区分", ""},
                                                     {"main_m2", "主たる居室の床面積", "m²"},
                                                     {"other_m2", "その他の居室の床面積", "m²"},
                                                     {"total_m2", "床面積の合計", "m²"},
                                                     {"envelope_m2", "外皮の面積", "m²"},
                                                     {"ua", "外皮の UA", "W/m²K"},
                                                     {"eta_ac", "外皮の ηAC", ""},
                                                     {"eta_ah", "外皮の ηAH", ""}};
  return lines;
}

std::vector<HouseRun> houseRuns(const Document& document) {
  std::vector<HouseRun> out = kept(document);
  const auto last = houseWebRecord(document);
  if (!last) return out;
  if (!out.empty() && out.front().hash == last->hash && out.front().sentAt == last->sentAt) return out;
  // a file an earlier version of the app sent from (or sent from after this one): the last result is the first here
  HouseRun run;
  run.sentAt = last->sentAt;
  run.version = last->version;
  run.hash = last->hash;
  run.values = last->values;
  out.insert(out.begin(), std::move(run));
  if (out.size() > kHouseRunsKept) out.resize(kHouseRunsKept);
  return out;
}

HouseRun houseRunNow(const Document& document) {
  HouseRun run;
  run.hash = energyHouseXml(document).hash;
  run.spec = energyHouseSpec(document);
  const EnvelopeInputs in = envelopeInputs(document);
  if (!in.region.empty()) run.conditions["region"] = in.region;
  run.conditions["main_m2"] = fixed(in.floors.mainM2, 2);
  run.conditions["other_m2"] = fixed(in.floors.otherM2, 2);
  run.conditions["total_m2"] = fixed(in.floors.totalM2, 2);
  const auto method = run.spec->find("envelope.method");
  if (method != run.spec->end() && method->second == "Real")  // the others send no value of the envelope
    if (const auto e = energyWebRecord(document)) {
      if (e->totalArea) run.conditions["envelope_m2"] = fixed(*e->totalArea, 2);
      if (e->ua) run.conditions["ua"] = fixed(*e->ua, 2);
      if (e->etaAC) run.conditions["eta_ac"] = fixed(*e->etaAC, 1);
      if (e->etaAH) run.conditions["eta_ah"] = fixed(*e->etaAH, 1);
    }
  return run;
}

HouseComparison compareHouseRuns(const HouseRun& before, const HouseRun& after) {
  HouseComparison out;
  static const std::vector<HouseResultLine> uses = {{"BEI_gn_du", "BEI（省エネ基準）", ""},
                                                    {"STATUS_gn_p", "省エネ基準の適合", ""},
                                                    {"E_T_gn_du_GJ_WO", "設計一次エネ（その他を除く）", "GJ/年"},
                                                    {"E_ST_gn_du_GJ_WO", "基準一次エネ（その他を除く）", "GJ/年"},
                                                    {"E_H", "暖房", "MJ/年"},
                                                    {"E_C", "冷房", "MJ/年"},
                                                    {"E_V", "換気", "MJ/年"},
                                                    {"E_W", "給湯", "MJ/年"},
                                                    {"E_L", "照明", "MJ/年"},
                                                    {"E_M", "その他（家電など）", "MJ/年"},
                                                    {"E_S_PV_h", "太陽光の自家消費（引く分）", "MJ/年"},
                                                    {"E_S_CG_h", "コージェネの自家消費（引く分）", "MJ/年"},
                                                    {"E_S_sell", "コージェネの売電（引く分）", "MJ/年"}};
  if (!after.values.empty())
    for (const HouseResultLine& l : uses) {
      const bool deduction = l.key.rfind("E_S_", 0) == 0;
      const auto get = [&](const HouseRun& run) {  // a deduction not kept is 0, unless an earlier version did not keep it
        const std::string v = run.value(l.key);
        const bool none = deduction && run.spec && (l.key != "E_S_PV_h" || std::atof(run.value("E_PV_gen").c_str()) == 0);
        return v.empty() && none ? std::string("0") : v;
      };
      const std::string a = get(before), b = get(after);
      if ((a.empty() && b.empty()) || (deduction && std::atof(a.c_str()) == 0 && std::atof(b.c_str()) == 0)) continue;
      out.results.push_back({l.key, l.label, l.unit, a, b, changeOf(a, b)});
    }
  if (const auto a = numberOf(before.value("BEI_gn_du")), b = numberOf(after.value("BEI_gn_du")); a && b) {
    const std::string change = changeOf(before.value("BEI_gn_du"), after.value("BEI_gn_du"));
    out.line = "BEI 前回 " + before.value("BEI_gn_du") + " → 今回 " + after.value("BEI_gn_du") +
               (change == "±0" ? "（同じ）" : "（" + change.substr(1) + (*b < *a ? " 下がった＝良くなった）" : " 上がった＝悪くなった）"));
  }
  if (before.spec && after.spec) {
    for (const HouseField& f : houseFields()) {
      const auto get = [&](const std::map<std::string, std::string>& spec) {
        const auto it = spec.find(f.key);
        return it != spec.end() && houseFieldApplies(f.key, spec) ? it->second : std::string();
      };
      const std::string a = get(*before.spec), b = get(*after.spec);
      const auto na = numberOf(a), nb = numberOf(b);
      if (a == b || (f.kind == "number" && na && nb && std::abs(*na - *nb) < 1e-9)) continue;
      out.fields.push_back({f.key, f.section + "：" + f.label, f.unit, a.empty() ? a : houseValueText(f, a), b.empty() ? b : houseValueText(f, b),
                            f.kind == "number" ? changeOf(a, b) : std::string()});
    }
  } else {
    out.notes.push_back("前のアプリで送った結果なので、その時の設備の欄は残っていません（変えた欄は比べられない）。");
  }
  if (before.conditions.empty() || after.conditions.empty()) {
    if (before.spec && after.spec) out.notes.push_back("その時の外皮の値と床面積は残っていません。");
  } else {
    for (const HouseResultLine& l : houseConditionLines()) {
      const auto a = before.conditions.find(l.key), b = after.conditions.find(l.key);
      const std::string x = a == before.conditions.end() ? std::string() : a->second, y = b == after.conditions.end() ? std::string() : b->second;
      if (x != y) out.conditions.push_back({l.key, l.label, l.unit, x, y, l.key == "region" ? std::string() : changeOf(x, y)});
    }
    if (before.spec && after.spec && out.fields.empty() && out.conditions.empty() && before.hash != after.hash)
      out.notes.push_back("設備の欄と外皮・床面積の値は同じですが、送る XML のほかの所が違います。");
  }
  if (!before.version.empty() && !after.version.empty() && before.version != after.version)
    out.notes.push_back("Web プログラムの版が違います（前回 Ver." + before.version + "、今回 Ver." + after.version + "）。版の違いでも結果は変わります。");
  return out;
}

std::string staleHouseResult(const Document& document) {
  const std::vector<HouseRun> runs = houseRuns(document);
  if (runs.empty()) return {};
  const HouseRun now = houseRunNow(document);
  if (runs.front().hash == now.hash) return {};
  std::string t = "この結果は古い：送った後（" + when(runs.front()) + "）に変わりました。今の設定の BEI は、送るまで分かりません。";
  const HouseComparison c = compareHouseRuns(runs.front(), now);
  std::string changed;
  int count = 0;
  for (const auto* list : {&c.fields, &c.conditions})
    for (const HouseChange& h : *list) {
      if (++count > 6) continue;
      changed += "\n・" + h.label + "：" + (h.before.empty() ? "（空）" : h.before) + " → " + (h.after.empty() ? "（空）" : h.after);
    }
  if (count > 6) changed += "\nほか " + std::to_string(count - 6) + " 件";
  if (count > 0) t += "\n変えた所：" + changed;
  for (std::size_t i = 1; i < runs.size(); ++i)
    if (runs[i].hash == now.hash) {
      t += "\n同じ内容で送った結果が前にあります（" + when(runs[i]) + "、BEI " + runs[i].value("BEI_gn_du") +
           "）。図面・計画概要に使うには、もう一度送ります。";
      break;
    }
  return t;
}

Status restoreHouseRun(Modeler& modeler, std::size_t run, std::string* words) {
  const std::vector<HouseRun> runs = houseRuns(modeler.document());
  if (run >= runs.size()) return Status::failure("その番号の結果はありません（残っている結果は " + std::to_string(runs.size()) + " 件）");
  if (!runs[run].spec) return Status::failure("前のアプリで送った結果なので、その時の設備の欄が残っていません（戻せない）");
  std::map<std::string, std::string> items;
  const auto now = energyHouseSpec(modeler.document());
  bool changes = false;
  for (const HouseField& f : houseFields()) {
    const auto a = now.find(f.key), b = runs[run].spec->find(f.key);
    const std::string x = a == now.end() ? std::string() : a->second, y = b == runs[run].spec->end() ? std::string() : b->second;
    if (x == y) continue;
    items[f.key] = y;
    changes = true;
  }
  if (!changes) return Status::failure("設備の欄は、もうその時（" + when(runs[run]) + "）と同じです");
  if (const Status s = setEnergyHouseSpec(modeler, items); !s) return s;
  if (words) {
    *words = "設備の欄を " + when(runs[run]) + " に送った時（BEI " + runs[run].value("BEI_gn_du") + "）に戻しました（" + std::to_string(items.size()) + " 欄）。";
    HouseRun current = houseRunNow(modeler.document());
    if (current.hash == runs.front().hash) *words += "最後に送った結果と同じ内容です。";
    else *words += "図面・計画概要に使う結果は最後に送った物のままなので、もう一度送ります。";
    const auto conditions = compareHouseRuns(runs[run], current).conditions;
    if (!conditions.empty()) {
      *words += "外皮の値・床面積・地域は今のモデルのままです（その時と違う：";
      for (std::size_t i = 0; i < conditions.size(); ++i) *words += (i ? "・" : "") + conditions[i].label;
      *words += "）。";
    }
  }
  return Status::success();
}

Status addHouseRun(Modeler& modeler, const HouseRun& run) {
  std::vector<HouseRun> runs = houseRuns(modeler.document());
  if (!runs.empty() && runs.front().hash == run.hash && runs.front().version == run.version) runs.erase(runs.begin());
  runs.insert(runs.begin(), run);
  return keep(modeler, std::move(runs));
}

Status keepFieldsOfOldResult(Modeler& modeler) {
  std::vector<HouseRun> runs = houseRuns(modeler.document());
  if (runs.empty() || runs.front().spec) return Status::success();
  const HouseRun now = houseRunNow(modeler.document());
  if (now.hash != runs.front().hash) return Status::success();
  runs.front().spec = now.spec;
  runs.front().conditions = now.conditions;
  return keep(modeler, std::move(runs));
}

namespace {
json changesJson(const std::vector<HouseChange>& list) {
  json out = json::array();
  for (const HouseChange& c : list) {
    json j = {{"key", c.key}, {"label", c.label}, {"before", c.before}, {"after", c.after}};
    if (!c.unit.empty()) j["unit"] = c.unit;
    if (!c.change.empty()) j["change"] = c.change;
    out.push_back(std::move(j));
  }
  return out;
}
}  // namespace

std::string houseHistoryJson(const Document& document, std::size_t before, std::size_t after) {
  const std::vector<HouseRun> runs = houseRuns(document);
  const HouseRun now = houseRunNow(document);
  json list = json::array();
  for (std::size_t i = 0; i < runs.size(); ++i) {
    json j = {{"run", i}, {"sent_at", runs[i].sentAt}, {"version", runs[i].version}, {"bei", runs[i].value("BEI_gn_du")},
              {"status", runs[i].value("STATUS_gn_p")}, {"same_as_now", runs[i].hash == now.hash}, {"values", runs[i].values},
              {"conditions", runs[i].conditions}, {"can_restore", runs[i].spec.has_value()}};
    if (runs[i].spec) j["fields"] = *runs[i].spec;
    list.push_back(std::move(j));
  }
  json out = {{"runs", list},
              {"last_is_current", !runs.empty() && runs.front().hash == now.hash},
              {"stale", staleHouseResult(document)},
              {"comparison", nullptr},
              {"how", "Run 0 is the last result sent (the only one the drawings, the outline and stage 9 use). 'comparison' is "
                      "run 'before' (1) against run 'after' (0). When the last is not current, say so and send again after a "
                      "yes: the BEI of what was changed is not known before, never estimate it. An earlier setting back: "
                      "restore_energy_house {run} (one undo step; the fields only)."}};
  if (before < runs.size() && after < runs.size() && before != after) {
    const HouseComparison c = compareHouseRuns(runs[before], runs[after]);
    out["comparison"] = {{"before", before}, {"after", after}, {"line", c.line}, {"results", changesJson(c.results)},
                         {"fields", changesJson(c.fields)}, {"conditions", changesJson(c.conditions)}, {"notes", c.notes}};
  }
  return out.dump();
}

}  // namespace sbr::doc
