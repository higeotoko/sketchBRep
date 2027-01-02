#pragma once
#include <optional>
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/doc/Document.h"

namespace sbr::construction {
// Lane framecheck (docs/lanes/framecheck.md, framerules §5.2 C-1・C-3, §5.3 W-1・W-2): what stands at each end of
// a timber brace (筋かい) - the columns (柱・通し柱) whose axis is at the end in plan, the horizontal members (土台・
// 胴差・梁・桁) the end touches. 建築基準法施行令 第45条第3項 (e-Gov, read 2026-12-11): both ends fastened to a
// column or a 横架材, one of them at the joint of a column and a 横架材; 平12建告1460号 第一号 ロ〜ニ fasten the end
// to the column and the 横架材 each. Geometry only: the joint, its hardware and its strength are not looked at.
struct BraceEnd {
  gp_Pnt at;                             // the brace's axis end (world mm)
  std::vector<std::string> posts;        // columns at it in plan, standing through the brace's storey
  std::vector<std::string> horizontals;  // sills / beams the end touches
  // Of the posts: the highest top and the lowest foot (world mm), to see the brace's end lie on the post.
  std::optional<double> postTop, postFoot;
};
struct FrameBrace {
  std::string id, name;
  bool evaluable = false;  // an unedited linear member with an axis
  gp_Pnt a, b;             // axis ends, world mm
  BraceEnd low, high;      // the lower and the upper end
  bool alongX = true;      // in plan
  double zMin = 0, zMax = 0;
};
// Every timber brace (attribute kind "brace") of the document, or under the group `within` when it is not empty.
// Columns and horizontal members are searched over the whole document (a brace may stand on another frame's sill).
std::vector<FrameBrace> frameBraces(const doc::Document& document, const std::string& within = "");
// Whether the document has timber frame members (columns or braces) under `within` (whole document when empty).
bool hasTimberFrame(const doc::Document& document, const std::string& within = "");
}  // namespace sbr::construction
