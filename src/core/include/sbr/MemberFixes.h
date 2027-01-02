// Lane structview1 (docs/lanes/structurecalc.md): the proposals for ONE member the 許容応力度計算 finds 超える (MemberResults.h), each tried on a
// copy with everything worked out again: only one after which the member is no longer over, and no other member newly over, is given. They are proposeStructureFixes's
// ({"member": id}) and are put in by applyStructureFixes, as one undo step. For a beam:
// - a column of the frame under the span that is over (add_frame_column), at a free crossing of the grid;
// - a deeper section of the same width, from the timber sections of the guide (a part of a generated frame: inputs.member_sections, so it is
//   kept when the frame is made again; a beam drawn by itself: change_member). lane fix1's 「柱・梁を太くする案は出さない」 is for the 壁量's
//   fails: a beam over in bending has no wall to mend it. It says so in its title and comes after the columns.
// Lane structview2 (docs/lanes/structurecalc.md): "no other newly over" is of every group (梁・柱・壁・基礎), not of the member's alone. For a column: a
// bigger section of the guide's (not for a pull at its joint), and the 金物 raised that proposeStructureFixes has for its ends; for a 耐力壁: the walls
// proposeStructureFixes has for its storey and direction; for the 基礎 none: why, and where the value is typed.
#pragma once

#include <functional>
#include <string>

#include <nlohmann/json.hpp>

namespace sbr::doc {
class Modeler;
struct MemberResults;
}
namespace sbr::construction {
// {member, says, status, ratio, proposals: [{kind: column | section, title, member, commands: [{command, args}], effect: {ratio_before, ratio_after,
// status_before, status_after, says_after, over_before, over_after, asks_after: [text]}}], not_proposed: [{why, chapter?: where it is typed}]}. Nothing changes. `most`: how
// many to give. `group` (or known's): which result of the member is meant when an object is in two (a column at the end of a wall); "": the first over.
nlohmann::json memberFixes(const doc::Modeler& m, const std::string& member, int most, const std::function<void(int, const std::string&)>& progress, const doc::MemberResults* known = nullptr, const std::string& group = {},
                           const std::string& askedSection = {});
// Lane structgui3 (docs/lanes/structurecalc.md): effect has `mends` and `changes` (memberChangesJson of every group). askedSection ("TIMBER-120x300"): the one
// section a person chose for a beam or a column, tried on a copy and given with its numbers even when it does not mend (effect.mends false, why_not);
// for a member that is not over too. A column over at its joints and a wall over by its line have proposals of their own when the N値 and the 壁量 are enough.
// Lane structwalk1 (docs/lanes/structurecalc.md): with no proposal that mends it, the nearest one is given alone: partial: true, effect.mends false,
// why_not (with another member it puts over). It is a step on the way, and is said as one.
// (known: the results of this very model, when the caller has them: they take seconds on a real house)
// A proposal's commands as one undo step; nothing changes when one fails (throws with the reason).
void putMemberFix(doc::Modeler& m, const nlohmann::json& proposal);
// One of their commands on a model (generate_frame, generate_foundation, set_foundation_beams, add_frame_column, set_frame_member_sections, change_member, add_bearing_walls, set_column_joints); throws with the
// reason.
void runMemberFix(doc::Modeler& m, const nlohmann::json& command);
}  // namespace sbr::construction
