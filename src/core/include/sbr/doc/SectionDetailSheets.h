// Lane workdraw1 (docs/lanes/workdraw1.md): the construction set's sections (断面詳細図): the same cuts as the 断面図 of the
// other sets, the whole width of the building at 1:50 (1:60 when 1:50 does not fit the paper), the parts pointed at with the
// 部位の構成表's symbols (BuildUps.h), a small key plan of where it is cut. Everything is the model's: a part with no symbol or
// not in the model has no leader.
#pragma once
#include <optional>
#include <string>
#include <vector>

#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

struct SectionDetailDrawing {
  std::string name;    // 「A-A 断面詳細図」
  draw::View view;     // made for `scale`
  double scale = 50.0;
  std::string paper;   // "": the set's; a larger one when 1:60 does not fit it either
  std::string problem;  // why there is no view; "" when there is
};
std::string sectionDetailTitle(const std::string& section);  // 「A-A 断面図」 -> 「A-A 断面詳細図」
// `section`: the 断面図's own spec (draw::sectionView, its title and heights); `label` "A"; `paper` the set's ("A3", "auto").
SectionDetailDrawing sectionDetailDrawing(const Document& document, const draw::ViewSpec& section, const std::string& label, const std::string& paper);

// The leaders of a view made for `scale` (model view units), as sectionDetailDrawing puts them on it.
// Lane drawpolish1: the braces the frame's plane cuts, each at its cut with its name and size: in the wall's insulation the
// cut of one was a box nobody could name.
std::vector<draw::View::MemberMark> cutBraceMarks(const Document& document, const gp_Ax3& frame);
std::vector<draw::View::MemberMark> sectionDetailMarks(const Document& document, const draw::View& view);
// The key plan (paper mm, its top right corner at (0, 0)): the lowest storey's walls as cut, the section's line, the way it looks.
std::vector<draw::Item> sectionKeyPlan(const Document& document, const draw::ViewSpec& section, const std::string& label,
                                       std::optional<double> onFloor = std::nullopt);
}  // namespace sbr::doc
