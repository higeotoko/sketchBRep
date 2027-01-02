// Lane plainset1 (docs/lanes/plainset1.md; the owner's 2027-01「普通の図面に」): how the drawings of a set are put together as
// an ordinary set is: their order and their numbers by discipline (A 意匠, M 設備, S 構造; the application's forms apart), the
// names as they are written on the sheets, which of them share a sheet, and what is not said twice.
//
// A sheet keeps its own name inside the program (DrawingSet::names: the words moved by hand, the scales chosen and the checks
// go by it); what is written and answered is DrawingSet::title.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {

struct PlainSheet {
  char discipline = 'A';  // 'F': the application's forms, 'A', 'M', 'S'
  int order = 0;          // within the whole set (the forms, 意匠, 設備, 構造)
  std::string group;      // the tables of one group may share a sheet; empty: on its own
};
// The place of a sheet of the application's sets (all, submit, keep) by its name.
PlainSheet plainSheet(const std::string& name);
// The numbers of the sheets after the list (A-01), in the set's order: A-02, ..., M-01, ..., S-01, ...; the forms 申-01, ...
std::vector<std::string> plainNumbers(const std::vector<std::string>& names, const std::string& prefix);

// A sheet's name, and any words that name sheets, as they are written: 「1FL 平面図」→「1階平面図」, 「面積の表」→「面積表」.
std::string shownSheetWords(const std::string& text);
// One name for the sheets put on one: 「立面図（南・東・北・西）」, 「断面図（A-A・B-B）」; else the names joined with 「・」.
std::string sharedSheetTitle(const std::vector<std::string>& names);

// A cell or words of an application sheet with no 「未入力」「要確認」: what the rules ask for and is not decided is 「未定」.
std::string undecidedWords(const std::string& text);

// A table as it is written for the application: the notes that are the program's (where a value comes from, what was not
// evaluated, how to enter it, the sources' addresses) left off, and a 資料・理由 column that says one thing once as a note.
// What was left off and is still open goes to `leftOutWords` (the control sheet).
void asPlainTable(draw::Table& table);
// The notes alone (a drawing's).
void plainNotes(std::vector<std::string>& notes, std::vector<std::string>& leftOutWords);

// Whether every row of `table` is said by a row of `other` (the same item with the same figures).
bool saidBy(const draw::Table& table, const draw::Table& other);
// The 仕様表's rows that only repeat what the sheet they point at says (施行規則 第1条の3 第6項): each run of them as one row
// 「…のとおり」. `tables`: the set's tables by their titles.
void withoutRepeatedRows(draw::Table& specification, const std::map<std::string, const draw::Table*>& tables);

// A sheet of the application's set that only repeats others: the sheets it repeats (all must be in the set).
struct RepeatedSheet {
  const char* name;                  // the start of its name
  std::vector<std::string> saidIn;  // parts of the other sheets' names
};
const std::vector<RepeatedSheet>& repeatedSheets();

}  // namespace sbr::doc
