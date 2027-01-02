// Lane plainplan1 (docs/lanes/plainplan1.md): the words of the plans, the 建具表, the 展開図 and the services' drawings as a drawing
// has them: no 「未入力」「要確認」「未評価」, nothing of the program (the model, its screens, where a law was read), no excuses for how
// a thing was worked out. What a rule asks for and is not decided yet says 「未定」 in its place. Every sentence taken off or changed is
// kept in the view's (the table's) leftOutWords: the answer of check_drawing_set (`left_off_sheets`), the control list of the
// application and 「着工前に確かめる事」 have it from there.
#pragma once
#include <string>

#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
bool plainSheet(const std::string& name);  // whether the sheet of that name is one of those
// An opening with no fitting, chosen so, under the program's own mark (O1): not in the 建具表, so no mark on the plans and the 展開図.
bool bareOpening(const OpeningRow& opening);
void plainWords(draw::View& view);
void plainWords(draw::Table& table);
}  // namespace sbr::doc
