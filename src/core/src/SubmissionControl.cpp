// Lane oneanswer1: SubmissionControl.h.
#include "sbr/doc/SubmissionControl.h"

#include "sbr/ConstructionDiagnostics.h"
#include "sbr/Counted.h"
#include "sbr/doc/SiteFit.h"

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <set>

namespace sbr::doc {
const char* const kSubmissionControlTitle = "アプリが照らしていない物の一覧";

namespace {
using nlohmann::json;

std::string oneLine(std::string s) {
  for (std::size_t at = s.find('\n'); at != std::string::npos; at = s.find('\n', at)) s.replace(at, 1, "　");
  return s;
}
// The first sentence of a check's words, no longer than `most` characters.
std::string firstWords(const std::string& s, std::size_t most = 70) {
  std::string out = s.substr(0, s.find('\n'));
  if (const auto stop = out.find("。"); stop != std::string::npos) out.resize(stop);
  std::size_t chars = 0, at = 0;
  while (at < out.size() && chars < most) {
    ++at;
    while (at < out.size() && (static_cast<unsigned char>(out[at]) & 0xC0) == 0x80) ++at;
    ++chars;
  }
  return at < out.size() ? out.substr(0, at) + "…" : out;
}
// The words for an AI (「（AI は column_n_values）」) are not for this paper.
std::string withoutCommands(std::string s) {
  for (std::size_t at = s.find("（AI は"); at != std::string::npos; at = s.find("（AI は")) {
    const std::size_t end = s.find("）", at);
    s.erase(at, end == std::string::npos ? std::string::npos : end + std::string("）").size() - at);
  }
  return s;
}
const char* stageName(int stage) {
  static const char* const names[] = {"敷地", "通り芯", "平面", "居室・採光・換気", "階段", "屋根", "耐力壁", "基礎", "省エネ・設備", "立面・断面"};
  return stage >= 1 && stage <= 10 ? names[stage - 1] : "";
}
}  // namespace

bool hasControlPaper(const DrawingSet& set) { return set.purpose == "submit" || (set.purpose == "construction" && !set.officeTables.empty()); }
const char* controlPaperTitle(const std::string& purpose) { return purpose == "construction" ? "着工前に確かめる事" : kSubmissionControlTitle; }

Result<SubmissionControl> submissionControl(const Document& document, const DrawingSet& set, const DrawingSetSpec& spec) {
  SubmissionControl out;
  out.title = controlPaperTitle(set.purpose);
  // Lane plainset1: the office's papers made with the set (what is left to decide and to check, what was left out of the set).
  const auto office = [&]() -> Status {
    draw::SheetSpec sheet;
    sheet.title = spec.title;
    sheet.paper = spec.paper == "auto" ? std::string("A3") : spec.paper;
    for (const draw::Table& t : set.officeTables)
      for (const draw::Table& page : draw::fitTable(t, sheet)) {
        sheet.title.drawing = page.title;
        sheet.title.number = "控え-" + std::to_string(out.sheets.size() + 1);
        auto made = draw::tableSheet(page, sheet);
        if (!made) return Status::failure(made.error());
        out.sheets.push_back(std::move(*made));
        out.numbers.push_back(sheet.title.number);
        out.names.push_back(page.title);
      }
    return Status::success();
  };
  if (set.purpose != "submit") {
    for (const draw::Table& t : set.officeTables) {
      if (out.table.rows.empty()) out.table = t;
      for (const auto& row : t.rows) {  // 状態・何が・どれ・書いてある図, or 番号・内容
        const auto cell = [&](std::size_t c) { return c < row.size() ? oneLine(row[c]) : std::string(); };
        if (t.headers.size() > 3) out.rows.push_back({cell(0), cell(1), cell(3), cell(2)});
        else out.rows.push_back({t.title, cell(1), "", ""});
      }
    }
    if (const Status s = office(); !s) return Result<SubmissionControl>::failure(s.message());
    return out;
  }
  // 0. Lane wronganswer1: what does not fit when built as drawn, before all the rest.
  for (const SiteFit& f : siteFits(document))
    if (!f.workOnly) out.rows.push_back({"このままでは納まらない所", oneLine(f.text), siteFitTitle(document, f), oneLine(f.todo)});
  // 1. The sentences the application's sheets leave out (asSubmittedCalculation), once each, with the sheets they were on.
  {
    std::vector<std::string> order;
    std::map<std::string, std::vector<std::string>> on;
    for (std::size_t i = 0; i < set.sheets.size() && i < set.numbers.size(); ++i)
      for (const std::string& words : set.sheets[i].leftOutWords) {
        auto [it, fresh] = on.try_emplace(oneLine(words));
        if (fresh) order.push_back(it->first);
        if (it->second.empty() || it->second.back() != set.numbers[i]) it->second.push_back(set.numbers[i]);
      }
    // (those of the same sheets in one row: one sheet of paper is enough for the list)
    std::map<std::string, std::size_t> rowOf;
    for (const std::string& words : order) {
      std::string where;
      for (const std::string& n : on[words]) where += (where.empty() ? "" : "・") + n;
      const auto [it, fresh] = rowOf.try_emplace(where, out.rows.size());
      if (fresh) out.rows.push_back({"図で消した断り書き", words, where, "提出する紙には書いていない"});
      else out.rows[it->second].what += "／" + words;
    }
  }
  // 2. The sheets left out: a table of checks by itself with what its rows came to, the others together by their rule.
  {
    std::vector<std::string> order;
    std::map<std::string, std::string> byRule;
    for (const auto& l : set.leftOutSheets) {
      if (!l.found.empty()) {
        out.rows.push_back({"一式から外れた図書", l.name, "保存用の一式", l.found + (l.basis.empty() ? "" : "（" + l.basis + "）")});
        continue;
      }
      auto [it, fresh] = byRule.try_emplace(l.basis);
      if (fresh) order.push_back(l.basis);
      it->second += (it->second.empty() ? "" : "・") + l.name;
    }
    for (const std::string& basis : order) out.rows.push_back({"一式から外れた図書", byRule[basis], "保存用の一式", basis.empty() ? "提出用には付かない" : basis});
  }
  // 3. The checks not evaluated: the stages' rows, and the structure's.
  for (int stage = 1; stage <= 10; ++stage)
    for (const PermitCheck& c : permitChecks(document, stage))
      if (c.state == "未評価" || c.state == "未判定")
        out.rows.push_back({"未評価の点検", c.item, "工程 " + std::to_string(stage) + " " + stageName(stage), firstWords(withoutCommands(c.details))});
  // (kept: the set written as a PDF, then as DXF, asks twice; the marks of the permit's list are among what it may read)
  if (const auto made = document.kept<Result<std::string>>("submission_diagnostics", [&] {
        Counted::add("submission diagnostics");
        return construction::structuralDiagnostics(document);
      }, true)) {
    const json report = json::parse(*made, nullptr, false);
    if (report.is_object()) {
      struct Found { int count = 0; std::string rules, found; };
      std::vector<std::pair<std::string, Found>> items;  // the rules of one item together
      for (const json& c : report.value("checks", json::array())) {
        const std::string rule = c.value("rule", std::string());
        if (c.value("status", std::string()) != "not_evaluated") continue;
        const std::string name = c.value("item", rule), found = firstWords(withoutCommands(c.value("message", std::string())), 48);
        // (壁量・四分割: the stage's rows above say the ones not evaluated; the ones to be confirmed are said here)
        if ((rule == "LAT-01" || rule == "LAT-02") && found.find("要確認") == std::string::npos) continue;
        auto it = std::find_if(items.begin(), items.end(), [&](const auto& i) { return i.first == name; });
        if (it == items.end()) it = items.insert(items.end(), {name, {}});
        Found& f = it->second;
        f.count = std::max(f.count, c.value("count", 1));
        if (("・" + f.rules + "・").find("・" + rule + "・") == std::string::npos) f.rules += (f.rules.empty() ? "" : "・") + rule;
        if (f.found.find(found) == std::string::npos) f.found += (f.found.empty() ? "" : "／") + found;
      }
      for (const auto& [name, f] : items)
        out.rows.push_back({"未評価の点検", name + (f.count > 1 ? "（" + std::to_string(f.count) + " か所）" : ""), "構造の点検 " + f.rules, f.found});
      std::string open;
      for (const json& u : report.value("unassessed", json::array())) open += (open.empty() ? "" : "・") + u.get<std::string>();
      if (!open.empty()) out.rows.push_back({"計算していない項目", open, "構造の点検", "アプリは計算しない"});
    }
  }

  draw::Table& t = out.table;
  t.title = std::string(kSubmissionControlTitle) + "（控え・提出しない）";
  t.headers = {"番号", "区分", "照らしていない物", "どこ", "分かっている事", "確かめた印", "メモ"};
  const auto wrapped = [](const std::string& s, std::size_t most) {  // lines of `most` characters
    std::string line;
    std::size_t halves = 0;  // (a full-width character is two)
    for (std::size_t at = 0; at < s.size();) {
      std::size_t next = at + 1;
      while (next < s.size() && (static_cast<unsigned char>(s[next]) & 0xC0) == 0x80) ++next;
      if (halves >= most * 2) line += "\n", halves = 0;
      line += s.substr(at, next - at);
      halves += next - at > 1 ? 2 : 1;
      at = next;
    }
    return line;
  };
  for (std::size_t i = 0; i < out.rows.size(); ++i) {
    const auto& r = out.rows[i];
    t.rows.push_back({std::to_string(i + 1), r.kind, wrapped(r.what, 40), wrapped(r.where, 24), wrapped(r.found, 36), "□", "　　　　　　　　"});
  }
  t.notes = {"提出用の図面一式（" + std::to_string(set.sheets.size()) + " 枚）を書き出した時の、点検と図面の結果から集めました。提出する図書ではありません。",
             "設計者が別に確かめた物に印を付けて、設計図書と一緒に保存します。ここに無い物も、アプリが法への適合を判定したという意味ではありません。"};
  if (out.rows.empty()) t.rows.push_back({"―", "―", "集めた物はありません", "―", "―", "□", ""});

  draw::SheetSpec sheet;
  sheet.title = spec.title;
  sheet.paper = spec.paper == "auto" ? std::string("A3") : spec.paper;
  // One sheet: on the next paper up when its rows are too many for the set's.
  auto pages = draw::fitTable(t, sheet);
  for (const char* larger : {"A2", "A1"}) {
    if (pages.size() <= 1) break;
    if (sheet.paper == "A1" || sheet.paper == larger) continue;
    draw::SheetSpec next = sheet;
    next.paper = larger;
    if (auto fewer = draw::fitTable(t, next); fewer.size() < pages.size()) pages = std::move(fewer), sheet.paper = larger;
  }
  for (std::size_t i = 0; i < pages.size(); ++i) {
    const std::string number = "控え-" + std::to_string(i + 1);
    sheet.title.drawing = pages[i].title;
    sheet.title.number = number;
    auto made = draw::tableSheet(pages[i], sheet);
    if (!made) return Result<SubmissionControl>::failure(made.error());
    out.sheets.push_back(std::move(*made));
    out.numbers.push_back(number);
    out.names.push_back(pages[i].title);
  }
  if (const Status s = office(); !s) return Result<SubmissionControl>::failure(s.message());  // lane plainset1
  return out;
}

std::vector<std::string> doesNotFit(const Document& document) {
  std::vector<std::string> out;
  for (const SiteFit& f : siteFits(document))
    if (!f.workOnly) out.push_back(oneLine(f.text));
  return out;
}
std::string doesNotFitLine(const std::vector<std::string>& fits) {
  return fits.empty() ? std::string() : "このままでは納まらない所が " + std::to_string(fits.size()) + " か所あります（控えの一覧の先頭に載ります）。最初の物：" + firstWords(fits.front());
}

std::string submissionControlLine(const SubmissionControl& control, const std::string& place) {
  return (control.title == kSubmissionControlTitle ? "提出しない控え「" : "図面に綴じない控え「") + control.title + "」（" + std::to_string(control.rows.size()) + " 件）も書きました：" + place;
}

}  // namespace sbr::doc
