// Lane stdspec1 (docs/lanes/stdspec1.md): standard specifications for what a drawing says 未入力 of. One data file
// (assets/standards/standard_specs.json, built in) of rows: the input a value goes in, the value, when it can be used, where
// it was read and what standing it has. Nothing is put in by itself: a person (or an AI told to) chooses a row; the input then
// keeps the value as if typed, with a mark of where it came from. A value typed over loses its mark; a row changed later does
// not change what was put in. What the law asks at least (law_minimum) is shown to compare with and never offered as a value.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
class Modeler;
struct DrawingSet;

struct StandardRow {
  std::string id, into;             // into: an input's id, "spec_inputs.temp_scaffold" (standardFields)
  std::string value, unit;          // as it is kept; a number's as its figures
  std::string when;                 // the conditions as the file writes them (JSON), "" none
  std::string source, version, at, url;  // the document, its edition, the clause and page
  std::string read, standing, note;  // the day read; law_minimum / public_standard / association / manufacturer / example
  std::string origin() const;        // 「公共建築木造工事標準仕様書 令和7年版 2.2.4（本文 12 頁）」
};
// What an 未入力 of the drawings is of: found by the table's name, its column and the row's name or by a note's words.
struct StandardPlace {
  std::string table, column, words;  // each a part of the text, "" any
  std::string field;                 // the input it is typed in, or
  std::string by;                    // structure / site / product / design / model / no_field: why no standard fills it
  std::string why, window, screen, command;
};
struct StandardTable {
  std::vector<StandardRow> rows;
  std::vector<StandardPlace> places;
  std::vector<std::string> problems;  // rows and places left out as wrong: none in the file built in (the tests)
};
StandardTable parseStandardSpecs(const std::string& json);
const StandardTable& standardSpecs();  // the file built in
std::string standardStandingWords(const std::string& standing);  // 公的な標準 ...

// The inputs a row can fill: every key of the families known here (特記仕様書の入力, 構造の仕様, 計画概要の外部仕上げ・設備,
// 基礎の配筋の数値).
struct StandardField {
  std::string id, label, window, screen, command;
  std::string item;  // screen "outline": the item's key
  bool number = false;
};
const std::vector<StandardField>& standardFields();
const StandardField* standardField(const std::string& id);
// What the input has now, "" empty; as the drawings write it (standardShown).
std::string standardFieldValue(const Document& document, const std::string& id);

// The project's facts the conditions ask, those known: storeys, foundation, concrete_fc, rebar_grade, column_mm, underfloor,
// exterior_vented, balcony.
std::map<std::string, std::string> standardFacts(const Document& document);
// "": the row can be used here. Else why not (a fact that differs, or one not given yet).
std::string standardRowProblem(const StandardRow& row, const std::map<std::string, std::string>& facts);

// The marks: which inputs hold a value put in from a row and still have it.
struct StandardMark {
  std::string field, value, row, source, at, url, standing;  // source with its edition; at: the clause and page
};
std::vector<StandardMark> standardMarks(const Document& document);

struct StandardPick {
  std::string field, row;
};
// Puts the picked rows in, all or none, in one undo step. Refused: an unknown field or row, a row of another field, one that
// cannot be used here or is the law's minimum, a field twice, a field a person has filled already.
Status applyStandards(Modeler& modeler, const std::vector<StandardPick>& picks, const StandardTable& table = standardSpecs());
// After a step: the marks whose input was typed over go, in the same undo step (Modeler's history tells).
void dropTypedOverMarks(Modeler& modeler);

struct StandardChoice {
  StandardRow row;
  std::string problem;  // why it cannot be used here ("": it can)
};
struct StandardOpen {
  std::string drawing;              // the kind of sheet it is first on: 特記仕様書 ...
  std::string what;                 // the item
  std::vector<std::string> where;   // the rows, the rooms ...
  std::vector<std::string> sheets;  // their numbers
  std::string field, label, window, screen, command, item;  // where it is typed ("": no place known)
  std::string state;                // standard (one row) / choose (several) / person (no row can be used)
  std::string why;                  // person: what decides it
  std::vector<StandardChoice> choices;  // every row of the input, those that can be used first; the law's minimum last
  int usable() const;
};
// Of the set's openInputs, by the kinds of drawings, in the set's order.
std::vector<StandardOpen> standardOpenInputs(const Document& document, const DrawingSet& set, const StandardTable& table = standardSpecs());
// The empty inputs with a row that no sheet says 未入力 of (written on the sheets only when given: 清掃, 塗装 ...).
std::vector<StandardOpen> standardExtras(const Document& document, const std::vector<StandardOpen>& open,
                                         const StandardTable& table = standardSpecs());

// 「標準の仕様による値：足場（公共建築木造工事標準仕様書 …）」: one note on a table or drawing that writes such a value; nothing
// without a mark.
void noteStandardValues(const Document& document, draw::Table& table);
void noteStandardValues(const Document& document, draw::View& view);
}  // namespace sbr::doc
