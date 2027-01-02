#pragma once

// Lane oneanswer1 (docs/lanes/oneanswer1.md; docs/lanes/fatalcheck1.md B-5): what the app did not check, on a sheet for the
// designer's own file beside the application set (提出用), never one of its sheets. The application set's words stay as
// docs/406 and submitset.md S-6 settled them (the app's disclaimers left out); what was left out, the sheets left out and the
// checks not evaluated are gathered here from the set and the checks as they came out, each with a box for the designer's mark.

#include "sbr/doc/Schedules.h"

#include <string>
#include <vector>

namespace sbr::doc {

struct SubmissionControlRow {
  std::string kind;   // このままでは納まらない所 / 図で消した断り書き / 一式から外れた図書 / 未評価の点検 / 計算していない項目
  std::string what;   // what was not checked
  std::string where;  // the sheets' numbers, the stage, or the place of the check
  std::string found;  // what is known of it (the check's own words, the states of a table left out)
};
struct SubmissionControl {
  std::string title;  // of the paper: controlPaperTitle
  std::vector<SubmissionControlRow> rows;
  draw::Table table;
  std::vector<draw::Sheet> sheets;  // as few as hold it
  std::vector<std::string> numbers, names;  // 控え-1 ..., never of the set's own
};
// For a set of purpose "submit" (`set` made with `spec`: its title, paper).
Result<SubmissionControl> submissionControl(const Document& document, const DrawingSet& set, const DrawingSetSpec& spec);
// Lane plainset1: the construction set has one too: 「着工前に確かめる事」 and what was left out of it, never bound in the set.
bool hasControlPaper(const DrawingSet& set);
const char* controlPaperTitle(const std::string& purpose);
extern const char* const kSubmissionControlTitle;  // 「アプリが照らしていない物の一覧」
// Lane wronganswer1 (docs/406 その 46, G): what does not fit when built as drawn (SiteFit.h, the application's own ones): the head of
// the control sheet, and told on the screen before the set is written.
std::vector<std::string> doesNotFit(const Document& document);
std::string doesNotFitLine(const std::vector<std::string>& fits);  // "": none
// The one line the screen says after the set is written, with where the control sheet is.
std::string submissionControlLine(const SubmissionControl& control, const std::string& place);

}  // namespace sbr::doc
