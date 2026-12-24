// Lane precut1 (docs/lanes/precut1.md): the construction set's (実施図) structure sheets read by who cuts the timber and who
// builds the foundation: every member counted, its pieces between the joints, its grid line's 軸組図.
#pragma once

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gp_Pnt.hxx>
#include <gp_Trsf.hxx>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The frame's joint marks (継手) by the member each is in (its object's id): their middles. A member cut into pieces (土台)
// has a joint at its end, not in it: only the ones within a member are given.
std::map<std::string, std::vector<gp_Pnt>> jointsInMembers(const Document& document);

// The set's 部材符号表: each row's count from the whole model (the rows come from the drawings, each counting its own).
void countMarksInModel(const Document& document, draw::Table& table);

// The set's 部材符号表 made whole: every row's count and lengths from the whole model (a drawing's rows count what is of its own
// tags), a joined member's length with its pieces (「7280（3790＋3490）」), and a row for each mark of the names in the table
// that no drawing's leader has (a mark under 「R01ほか」, a stud left out where the marks crowd).
void completeMemberMarks(const Document& document, draw::Table& table);

// The 接合金物の一覧 for the construction set: the marks as its drawings draw them (○), the M16 of the hold-downs with the
// columns they are at, and the joints that no 伏図 marks (根太・垂木) told where they are.
void hardwareForWork(const Document& document, draw::Table& table);
void holdDownBoltRow(const Document& document, draw::Table& table);  // lane review10: the M16 of the 引き寄せ金物, after the M12

// The grid lines (family 0: X, 1: Y; the axis's index) that need a 軸組図 besides those `has` says have one, so that every
// column, lintel, window sill and brace of the frame is on one. `toWorld`: the grid's place.
std::set<std::pair<int, std::size_t>> linesNotShown(const Document& document, const std::vector<double>& x, const std::vector<double>& y,
                                                    const gp_Trsf& toWorld, double half, const std::set<std::pair<int, std::size_t>>& has);

// A place on the plan by the first grid's names: 「X4・Y5」, 「X4+150・Y5」.
std::string gridPlace(const Document& document, double x, double y);
}  // namespace sbr::doc
