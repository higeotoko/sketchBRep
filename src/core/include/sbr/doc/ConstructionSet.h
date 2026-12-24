// Lane ceiling1 (docs/lanes/ceiling1.md, docs/428 F5): the construction drawings' set (実施図の一式), a purpose of the drawing
// set beside 全部・提出用・保存用: which of the sheets made belong in it, their order and their own numbers by discipline
// (意匠 A-, 構造 S-, 設備 M-), and what is left out with why.
//
// The one place these are decided: the drawing office's own way (its order, its letters) is changed here.
#pragma once
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
inline constexpr const char* kConstructionPurpose = "construction";

struct ConstructionSheet {
  bool in = true;            // of the set; a sheet not known here is (nothing goes without a word)
  char discipline = 'A';     // 'A' 意匠, 'S' 構造, 'M' 設備
  int order = 0;             // within the set: the sheets of one order keep the order they were made in
  std::string reason;        // why it is left out, a group's words (the 図面リスト's note)
};
// By the sheet's name (a table's page 「…（1/2）」 as its table).
ConstructionSheet constructionSheet(const std::string& name);

// The sheets' numbers, in the set's order: `prefix` with the 意匠's running number (from 02: the cover 00, the list 01), S-01…
// and M-01…. A name repeated on end (drawings put on one sheet) is the caller's.
std::vector<std::string> constructionNumbers(const std::vector<std::string>& names, const std::string& prefix);

struct LeftOutSheet {
  std::string name, reason;
};
// The 図面リスト's notes: what the numbers' letters mean, the sheets left out by reason, the ones a trade looks for that the
// model has no input for (`notMade`: sheetsNotMade, WorkSetWords.h), what is not made yet.
// `furnishings`: the model has 造作 (lane furniture1).
std::vector<std::string> constructionListNotes(const std::vector<LeftOutSheet>& leftOut, bool furnishings,
                                               const std::vector<std::string>& notMade = {});
// The cover's words: what the set is for (the permit sets' cover says the application).
void asConstructionCover(draw::Table& cover);
}  // namespace sbr::doc
