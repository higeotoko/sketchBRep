// Lane draftfix2 (docs/lanes/draftfix2.md): the permit's tables as drafters write them (製図レビュー A-10・C).
#include "sbr/doc/DraftTables.h"

#include <cstdio>
#include <optional>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/Zoning.h"  // lane houses3

namespace sbr::doc {

namespace {
const char* const kDash = "―";  // U+2015: in Shift_JIS (the DXF and JWW writers), U+2014 is not

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
  for (std::size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
}
}  // namespace

void tidyTableCells(draw::Table& table, const std::set<std::string>& keep, const std::set<std::string>& unentered,
                    const std::string& unenteredWhere, bool dashNote) {
  // The columns empty on every row (of the headers' width), right to left so the places hold.
  for (std::size_t c = table.headers.size(); c-- > 1;) {
    if (keep.count(table.headers[c])) continue;
    const std::size_t n = table.headers.size();
    bool empty = true;
    for (const auto& row : table.rows)
      if (row.size() == n && !row[c].empty()) empty = false;
    if (!empty) continue;
    table.headers.erase(table.headers.begin() + static_cast<std::ptrdiff_t>(c));
    for (auto& row : table.rows)
      if (row.size() == n) row.erase(row.begin() + static_cast<std::ptrdiff_t>(c));
  }
  bool dashed = false, missing = false;
  for (auto& row : table.rows) {
    if (row.size() != table.headers.size()) continue;
    const bool total = !row.empty() && row.front().rfind("合計", 0) == 0;
    for (std::size_t c = 0; c < row.size(); ++c) {
      if (!row[c].empty()) continue;
      if (!total && (unentered.count("*") || unentered.count(table.headers[c]))) {
        row[c] = "未入力";
        missing = true;
      } else {
        row[c] = kDash;
        dashed = true;
      }
    }
  }
  if (dashed && dashNote) table.notes.push_back(std::string(kDash) + "：該当なし。");
  if (missing)
    table.notes.push_back(std::string("未入力：値をまだ入れていない") + (unenteredWhere.empty() ? "" : "（" + unenteredWhere + "で入れる）") + "。");
}

void squareMetres(draw::Table& table) {
  for (std::string& h : table.headers) replaceAll(h, "m2", "m²");
  for (auto& row : table.rows)
    for (std::string& cell : row) replaceAll(cell, "m2", "m²");
  for (std::string& note : table.notes) replaceAll(note, "m2", "m²");
}

void addSiteRatioRows(const Document& document, bool buildingKnown, double buildingMm2, bool ratioKnown, double ratioMm2,
                      draw::Table& table) {
  const auto& site = document.settings().siteBoundary;
  if (!site || table.headers.size() < 2) return;
  const auto geometry = document.siteBoundaryGeometry(site->outline);
  if (!geometry || !(geometry->areaMm2 > 0)) return;
  const double siteMm2 = geometry->areaMm2;
  const auto given = projectOutline(document);
  const auto value = [&](const char* key) { return given.count(key) ? given.at(key) : std::string(); };
  std::string far = value("designated_far");
  if (far.empty()) {
    const ShadowConditions shadow = shadowConditions(document);
    if (shadow.farPercent > 0) far = std::to_string(shadow.farPercent);
  }
  // Lane houses3 (家 B-3・C-4): against the limits the 計画概要 is: the smaller of the designated 容積率 and 法第52条第2項's (the
  // road's width), the 建蔽率 after its relief when the 申請書 has it.
  std::string limitNote;
  if (const RoadFloorAreaRatio road = roadFloorAreaRatio(document); road.applies && !far.empty()) {
    double l = 0;
    try {
      l = std::stod(far);
    } catch (...) {
    }
    if (l > 0 && road.percent < l - 1e-9) {
      far = ratioLimitText(road.percent);
      limitNote += "容積率の限度は、前面道路の幅員による値（法第52条第2項。指定 " + ratioLimitText(l) + " % より小さい）。";
    }
  }
  std::string coverage = value("designated_coverage");
  if (const CoverageLimit covered = coverageLimit(document); covered.relieved) {
    coverage = ratioLimitText(covered.percent);
    limitNote += "建蔽率の限度は、申請書に入れた緩和などの後の値。";
  }
  const auto ratioCell = [&](bool known, double mm2, const std::string& limit) {
    if (!known) return std::string("未評価");
    // As the 申請書 writes them: the areas as written (permitArea's rule), divided.
    const double planned = permitRatioPercent(document, mm2, siteMm2);  // lane sheets3 (N-3): the one rule
    double l = 0;
    try {
      l = limit.empty() ? 0 : std::stod(limit);
    } catch (...) {
    }
    if (limit.empty()) return permitRatioText(planned) + "（指定 未入力）";
    char d[32];
    std::snprintf(d, sizeof d, "%g %%", l);
    if (!(l > 0)) return permitRatioText(planned) + "（指定 " + limit + "）";
    return permitRatioText(planned) + (planned <= l + 1e-9 ? " ≦ " : " ＞ ") + d;
  };
  const auto row = [&](const std::string& label, const std::string& v) {
    std::vector<std::string> r(table.headers.size(), kDash);
    r.front() = label;
    r.back() = v;
    table.rows.push_back(std::move(r));
  };
  row("敷地面積", permitArea(document, siteMm2, false));
  // Short labels (the table sits beside a plan when the set asks for it: docs/131), the formulas in the note.
  row("建蔽率", ratioCell(buildingKnown, buildingMm2, coverage));
  row("容積率", ratioCell(ratioKnown, ratioMm2, far));
  if (geometry->setbackMm2 > 0)  // lane draw5
    table.notes.push_back("敷地面積は、登録した敷地境界の輪郭 " + permitArea(document, geometry->outlineAreaMm2, false) +
                          " から法42条2項道路の後退部分 " + permitArea(document, geometry->setbackMm2, false) +
                          " を除いた値（令第2条第1項第1号ただし書、敷地面積求積図）。");
  table.notes.push_back(std::string("敷地面積は登録した敷地境界の輪郭（敷地面積求積図）。建蔽率＝建築面積÷敷地面積、容積率＝容積率の算定の延べ面積÷"
                        "敷地面積（申請の紙の面積どうしで割り、小数第3位を切り上げた値。緩和は見ていない）。"
                        "指定の値は計画概要に入れた物（指定建蔽率・指定容積率。未入力の時は「指定 未入力」）。") + limitNote);
}

}  // namespace sbr::doc
