#pragma once

// Lane hfinish (docs/406 その 11 の 2, docs/438): two parts of the drawing set.
// - The cover (表紙): a sheet of its own before the sheet list, as 熊本県's example 0-0: the project's name, its client,
//   place and designer, how many sheets, and the set's purpose and the legend of the tables' words (before: the list's
//   notes).
// - The member marks' table (部材符号表): on a framing plan or frame elevation whose member marks crowd (they were put
//   over the grid's marks and dimensions, docs/lanes/gridframe.md), the marks are written as their symbols only
//   (「B09」) and the symbols' sections and pitches are in a table beside the drawing.

#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The cover: `spec` gives the paper, the title block (its number and name are set by the set) and `sheets` how many
// sheets the set has after it; `listNumber` the sheet list's number.
Result<draw::Sheet> coverSheet(const Document& document, const draw::SheetSpec& spec, std::size_t sheets, const std::string& listNumber);
// The words of the cover's table (項目, 内容) and its notes (目的・凡例), for the AI and the tests.
draw::Table coverTable(const Document& document, const std::string& project, const std::string& date, std::size_t sheets,
                       const std::string& listNumber);

// When the drawing's member marks crowd at `scale` on `paper` (the layout's note), the marks as symbols and the table
// of the symbols put in `beside`. Returns whether it did.
bool memberMarksAsTable(std::optional<draw::View>& made, std::vector<draw::Table>& beside, double scale, const std::string& paper);
// The same on a view: the symbols' table (empty when there are no marks); the marks are left as their symbols.
draw::Table memberMarkTable(draw::View& view);

}  // namespace sbr::doc
