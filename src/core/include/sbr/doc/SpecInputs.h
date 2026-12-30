// The 特記仕様書's own inputs (docs/lanes/interior1.md): what the sheet asks for and nothing else in the project keeps:
// the temporary works (足場・養生・仮設の電気と水 ...) and the few lines no other window has. Kept in one place, the
// project outline's JSON under "spec_inputs". A value that has a place elsewhere is not taken here: it is said where.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/doc/SpecClauses.h"

namespace sbr::doc {
class Document;
class Modeler;

struct SpecInputField {
  std::string key, work, item, hint;
  bool always = false;  // every house has it: on the sheet as 未入力 until it is given
};
const std::vector<SpecInputField>& specInputFields();

struct SpecInputRow {  // a row the person adds: any work, any item no other place has
  std::string work, item, words;
  bool operator==(const SpecInputRow& o) const { return work == o.work && item == o.item && words == o.words; }
};
struct SpecInputs {
  std::map<std::string, std::string> items;  // a field's key -> the words
  std::vector<SpecInputRow> rows;            // a row may also have a SpecClause's work and item: that item in the person's own words
  SpecChoices clauses;                       // lane finishspec1: the sentences chosen of the usual items, with their blanks
  bool operator==(const SpecInputs& o) const { return items == o.items && rows == o.rows && clauses == o.clauses; }
};
SpecInputs specInputsOf(const Document& document);
// The whole of them, in one undo step. Refused with nothing changed: an unknown key, words of more than one line or 100
// characters, a row without its work, item or words, a row twice, and a row the sheet has already (from where it is
// given: the message says where).
Status setSpecInputs(Modeler& modeler, const SpecInputs& inputs);

// Where a row of the sheet is given: the window (its name on the screen, a key for the app to open it by) and the
// command. For a field of its own, or a row of the person's: this window and set_spec_inputs.
struct SpecPlace {
  std::string window, screen, command;
};
SpecPlace specPlaceOf(const std::string& work, const std::string& item);
// The rows of the sheet that say 未入力, with their places.
struct SpecOpenRow {
  std::string work, item, words;
  SpecPlace place;
};
std::vector<SpecOpenRow> specOpenRows(const Document& document);
}  // namespace sbr::doc
