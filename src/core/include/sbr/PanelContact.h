#pragma once

#include <string>
#include <vector>

#include "sbr/doc/Document.h"

// Lane outerface1 (docs/lanes/outerface1.md): whether the 面材 of the bearing walls lie against what they are nailed to.
// 昭和56年建設省告示第1100号 第一 第一号・第二号: 「柱及び間柱並びにはり、けた、土台その他の横架材の片面に…打ち付けた壁」. The notice
// has no number for a sheet standing off its timber, so any distance over the solids' own exactness is told.
namespace sbr::construction {

struct PanelGap {
  doc::ObjectId sheet, member;
  std::string wall;    // the sheet's bearing_wall ("" without one)
  std::string role;    // the member's kind
  double gap = 0;      // mm between the sheet's back and the member's face on that side
};

constexpr double kPanelGapTold = 0.05;  // mm: what is over the exactness of the solids

// The timbers each sheet lies over (columns, studs, the 横架材 along the wall, the wall's own 受け材) that its back does not touch,
// from the solids as they stand. scope: a frame ("" = all).
std::vector<PanelGap> panelGaps(const doc::Document& document, const doc::ObjectId& scope = "");
std::string panelMemberName(const std::string& role);           // 柱, 土台 …
std::string panelGapWords(const std::vector<PanelGap>& gaps);   // 「柱・間柱から 7.5 mm、桁から 3 mm」
std::string panelGapRemedy();                                   // what to do about it
extern const char* const kPanelContactBasis;

}  // namespace sbr::construction
