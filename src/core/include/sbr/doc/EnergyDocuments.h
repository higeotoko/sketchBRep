#pragma once

// docs/lanes/energy3.md (A3-2 段4, docs/research/energy_performance_route.md §4): the documents of the 省エネ適判 (the
// 建築物エネルギー消費性能確保計画) held up against the drawing set and the model: for each row of the table of
// 建築物のエネルギー消費性能の向上等に関する法律施行規則 第3条第1項 (（い）項, and for a dwelling the （は）項 機器表 in place of
// （ろ）), whether the drawing set shows what the row says is to be shown (明示すべき事項), and if not, what to give and where.
// What is found or missing only: nothing here judges the plan, and the 判定機関 decides. Nothing is sent anywhere.
//
// Source: 施行規則（平成28年国土交通省令第5号）第3条 (e-Gov 法令検索 v2, 版 428M60000800005_20250401_506M60000800111,
// 令和7年4月1日施行の版, read by the research lane on 2026-12-02 and again on 2026-12-03). 第3条第2項: a matter shown on
// another of the documents need not be shown again (so the 機器表's 位置 stands for the plans' and elevations').

#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/Document.h"
#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {

struct EnergyDocumentRow {
  std::string group;     // （い） / （は）
  std::string document;  // 図書の種類, the rule's words
  std::string matter;    // 明示すべき事項, the rule's words
  std::string where;     // where the drawing set shows it (sheets, tables), or what stands for it
  // shown (明示あり) / missing (抜け) / check (要確認) / outside (アプリ外: the person's) / if_used (該当時) /
  // set_unknown (図面一式を作って確かめる: no drawing set given)
  std::string state;
  std::string fix;       // what to give, in people's words ("" when shown)
  // The screen that takes it in: equipment / envelope / north / site / detail_drawings / rooms / insulation / openings /
  // devices / vicinity / foundation / energy_route / "" none; and the AI's command for it.
  std::string action, command;
  std::vector<ObjectId> targets;
};

struct EnergyDocumentReview {
  std::string route;      // energy_route (spec / performance / other / "")
  bool required = false;  // the route is not 仕様基準 (規則第2条第1項第1号イ: 仕様基準 for both needs no 適判), nor smallExempt
  bool smallExempt = false;  // 新3号・建築士の設計: out of the 適判 (法第11条第1項; lane lawaudit1)
  bool setKnown = false;  // the drawing set was given
  std::vector<EnergyDocumentRow> rows;
  int shown = 0, missing = 0, toCheck = 0;
  std::string source;
  std::vector<std::string> notes;
};

// `set`: the model's drawing set (drawingSet()), or nullptr to look at the model only (rows that only the sheets
// answer say set_unknown).
EnergyDocumentReview energyDocumentReview(const Document& document, const DrawingSet* set);
std::string energyDocumentStateLabel(const std::string& state);  // 明示あり / 抜け / 要確認 / アプリ外 / 該当時 / 図面一式で確認
draw::Table energyDocumentTable(const EnergyDocumentReview& review);
std::string energyDocumentReviewJson(const EnergyDocumentReview& review);
// Stage 9: 省エネ適判の図書（規則第3条）, when the route is not 仕様基準 (the model only; the rows of the sheets in the
// review's window and energy_document_review).
std::vector<PermitCheck> energyDocumentChecks(const Document& document);
// An equipment item's 位置 when none is given: the plans' marks of its kind (place_device), or 未入力.
std::string equipmentLocationGuess(const Document& document, const std::string& kind);
// docs/224 の機器表 (Schedules.cpp); 位置・制御方法 on the 性能基準 or once given (docs/lanes/energy3.md).
draw::Table equipmentTable(const Document& document);

}  // namespace sbr::doc
