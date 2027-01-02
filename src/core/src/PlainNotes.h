#pragma once
// Lane plainelev1 (docs/lanes/plainelev1.md): the words of the elevations, the sections, the 矩計図 and the eave's section as drawings
// have them: short, only what the reader of the paper needs. What is taken away is kept beside the drawing (View::asideNotes), and
// check_drawing_set tells it with the sheet's number: nothing left open goes without a word.
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc::detail {
// One note: as it is printed ("" not at all). `aside` is given what it said when something of it is not on the paper any more.
std::string plainNote(const std::string& note, std::vector<std::string>& aside);
void plainNotes(draw::View& view);
void plainNotes(draw::Table& table);
bool plainDrawing(const draw::ViewSpec& spec);  // whether the drawing is one of those
}  // namespace sbr::doc::detail
