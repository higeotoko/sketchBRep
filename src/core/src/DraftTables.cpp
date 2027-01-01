// Lane draftfix2 (docs/lanes/draftfix2.md): the permit's tables as drafters write them (製図レビュー A-10・C).
#include "sbr/doc/DraftTables.h"

#include <cstdio>
#include <optional>

#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/doc/ShadowRegulation.h"
#include "sbr/doc/Zoning.h"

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
  // Lane lawsafe1 (法第52条第1項・第2項): the 容積率 against the smaller of the 指定 and the 前面道路's, as the 計画概要.
  const StraddledZones zones = straddledZones(document);  // lane wronganswer1: 法第52条第7項・法第53条第2項
  if (zones.two && zones.open.empty()) far = ratioLimitText(zones.farPercent);
  const RoadFloorAreaRatio road = roadFloorAreaRatio(document);
  double designated = 0;
  try {
    designated = far.empty() ? 0 : std::stod(far);
  } catch (...) {
  }
  const bool byRoad = road.applies && designated > 0 && road.percent < designated - 1e-9;
  std::string limitNote;  // lane houses3 (家 B-3・C-4)
  if (byRoad) {
    far = ratioLimitText(road.percent);
    limitNote += "容積率の限度は、前面道路の幅員による値（法第52条第2項。指定 " + ratioLimitText(designated) + " % より小さい）。";
  }
  std::string coverage = value("designated_coverage");  // after its relief when the 申請書 has it
  if (const CoverageLimit covered = coverageLimit(document); covered.relieved) {
    coverage = ratioLimitText(covered.percent);
    limitNote += "建蔽率の限度は、申請書に入れた緩和などの後の値。";
  } else if (zones.two && zones.open.empty()) {
    coverage = ratioLimitText(covered.percent);
    limitNote += "建蔽率の限度は" + covered.straddle + "。";
  }
  if (zones.two) limitNote += zones.open.empty() ? "容積率の限度は" + zones.farText + "。" : "要確認：" + zones.open + "。";
  const bool roadOpen = (!road.known || road.lengthOpen) && !far.empty(), siteOpen = setbackNotTaken(*site) || !zones.open.empty();
  const auto ratioCell = [&](bool known, double mm2, const std::string& limit, bool open) {
    if (!known) return std::string("未評価");
    // As the 申請書 writes them: the areas as written (permitArea's rule), divided.
    const double planned = permitRatioPercent(document, mm2, siteMm2);  // lane sheets3 (N-3): the one rule
    double l = 0;
    try {
      l = limit.empty() ? 0 : std::stod(limit);
    } catch (...) {
    }
    if (limit.empty()) return permitRatioText(planned) + "（指定 未入力）";
    if (!(l > 0)) return permitRatioText(planned) + "（指定 " + limit + "）";
    if (open && planned <= l + 1e-9) return permitRatioText(planned) + "（指定 " + ratioLimitText(l) + " %、要確認）";
    return permitRatioText(planned) + (planned <= l + 1e-9 ? " ≦ " : " ＞ ") + ratioLimitText(l) + " %";
  };
  const auto row = [&](const std::string& label, const std::string& v) {
    std::vector<std::string> r(table.headers.size(), kDash);
    r.front() = label;
    r.back() = v;
    table.rows.push_back(std::move(r));
  };
  row("敷地面積", permitArea(document, siteMm2, false) + (siteOpen ? "（要確認）" : ""));
  // Short labels (the table sits beside a plan when the set asks for it: docs/131), the formulas in the note.
  row("建蔽率", ratioCell(buildingKnown, buildingMm2, coverage, siteOpen));
  row("容積率", ratioCell(ratioKnown, ratioMm2, far, siteOpen || roadOpen));
  if (roadOpen) table.notes.push_back("要確認：容積率は、前面道路による限度（建築基準法第52条第2項）が定まらない。" + road.note + "。");
  if (siteOpen) table.notes.push_back("要確認：2項道路の幅員が無いので、敷地面積から後退部分を引いていない。敷地 › 道路で幅員を入れます。");
  if (geometry->setbackMm2 > 0)  // lane draw5
    table.notes.push_back("敷地面積は、登録した敷地境界の輪郭 " + permitArea(document, geometry->outlineAreaMm2, false) +
                          " から法42条2項道路の後退部分 " + permitArea(document, geometry->setbackMm2, false) +
                          " を除いた値（令第2条第1項第1号ただし書、敷地面積求積図）。");
  table.notes.push_back(std::string("敷地面積は登録した敷地境界の輪郭（敷地面積求積図）。建蔽率＝建築面積÷敷地面積、容積率＝容積率の算定の延べ面積÷"
                        "敷地面積（申請の紙の面積どうしで割り、小数第3位を切り上げた値。緩和は見ていない）。"
                        "指定の値は計画概要に入れた物（指定建蔽率・指定容積率。未入力の時は「指定 未入力」）。") + limitNote);
}

}  // namespace sbr::doc
