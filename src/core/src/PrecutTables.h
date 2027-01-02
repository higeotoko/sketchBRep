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
struct JointMark {
  std::string id;  // the mark's own object (lane jointsize1)
  gp_Pnt at;
};
std::map<std::string, std::vector<JointMark>> jointMarksInMembers(const Document& document);

// The set's 部材符号表 made whole: every row's count and lengths from the whole model (a drawing's rows count what is of its own
// tags), a joined member's length with its pieces (「7280（3790＋3490）」), and a row for each mark of the names in the table
// that no drawing's leader has (a mark under 「R01ほか」, a stud left out where the marks crowd).
void completeMemberMarks(const Document& document, draw::Table& table, bool whole = true);

// The 接合金物の一覧 of a drawing set: the marks as its drawings draw them (○), the M16 of the hold-downs with the
// columns they are at, and the joints that no 伏図 marks (根太・垂木) told where they are.
// Lane drawreview5: every set's; `construction` false: its 伏図 have no note of those joints' places (the 実施図's have).
void hardwareForWork(const Document& document, draw::Table& table, bool construction = true);

// The grid lines (family 0: X, 1: Y; the axis's index) that need a 軸組図 besides those `has` says have one, so that every
// column, lintel, window sill and brace of the frame is on one. `toWorld`: the grid's place.
std::set<std::pair<int, std::size_t>> linesNotShown(const Document& document, const std::vector<double>& x, const std::vector<double>& y,
                                                    const gp_Trsf& toWorld, double half, const std::set<std::pair<int, std::size_t>>& has);

// The M16 row of the 接合金物の一覧 (OtherColumns.cpp holdDownBoltRows): its words, and its place as the submitted sheets say it.
inline constexpr char kHoldDownBoltRow[] = "（引き寄せ金物用）";  // after 「アンカーボルト M16」 (its size as given: anchorSpecOf)
inline constexpr char kHoldDownBoltPlace[] = "N値計算の柱脚が（へ）〜（ぬ）の柱";

// A place on the plan by the first grid's names: 「X4・Y5」, 「X4+150・Y5」.
std::string gridPlace(const Document& document, double x, double y);
}  // namespace sbr::doc
