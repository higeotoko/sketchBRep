#pragma once

// Lane permitread2 (docs/lanes/permitread2.md): the ground the height limits are measured from, as the submitted sheets
// have it (令2条1項6号・2項). An absolute height (法55条, a 地区計画's) is held against the building's height from the
// 平均地盤面 of the 地盤面算出表; a height study given from another level says so where its limits are written.

#include <optional>
#include <string>

namespace sbr::doc {

class Document;

// For an absolute height: the 地盤面算出表's level when there is one, else the height study's, else the building
// measure's; none when nothing gives it.
std::optional<double> absoluteHeightGroundZ(const Document& document);
// How far the height study's ground lies above (+) the 平均地盤面 worked out, in mm; none when they agree (5 mm), or when
// either is not given or no limit of the study is measured from the ground.
std::optional<double> heightStudyGroundOverMm(const Document& document);
// The same in words, for the notes beside the study's limits; empty when they agree.
std::string heightStudyGroundNote(const Document& document);
// 法56条1項二号 (隣地斜線) and 三号 (北側斜線) when the height study has them not (so no line of theirs is on the sections): that
// the zone has none, that the building is under the height they start from, that the 高度地区's slant is the lower everywhere, or
// 未入力. Empty without a zone or a building measured, or when the study has both.
std::string article56RestNote(const Document& document);

}  // namespace sbr::doc
