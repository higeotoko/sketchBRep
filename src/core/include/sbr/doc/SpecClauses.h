// Lane finishspec1 (docs/lanes/finishspec1.md): the 特記仕様書's usual items as sentences to choose, with blanks for the figures: concrete
// (its tests, curing, forms), the frame's accuracy, what is in the ground, the neighbours, the papers handed over, the warranty. The
// sentences are the app's own; a figure is only ever the person's (a blank left open reads 未入力). Kept with SpecInputs.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {
struct SpecBlank {
  std::string key, label, example;  // the example says what kind of answer, never a usual figure
};
struct SpecSentence {
  std::string key, text;  // 「打込みの後 {days} 日以上…」
  std::vector<SpecBlank> blanks;
};
struct SpecClause {
  std::string key, work, item;
  std::vector<SpecSentence> sentences;  // any number of them may be chosen
};
const std::vector<SpecClause>& specClauses();
const SpecSentence* specSentence(const std::string& key);

using SpecChoices = std::map<std::string, std::map<std::string, std::string>>;  // a chosen sentence's key -> its blanks
std::string specSentenceWords(const SpecSentence& sentence, const std::map<std::string, std::string>& values);
// Trimmed and looked at: an unknown sentence or blank, a value of more than one line or 40 characters.
Result<SpecChoices> checkedSpecChoices(const SpecChoices& choices);
}  // namespace sbr::doc
