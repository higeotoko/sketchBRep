#pragma once
// Lane fix1 (docs/lanes/fix1.md): proposals for the structural fails (NG) of the timber frame, each tried on a copy first
// with its effect, applied only when asked (by ids), as one undo step.
//
// - 壁量 (LAT-01, check_wall_quantity's row of a storey and direction short) and 四分割法 (LAT-02, a side's ratio
//   under 1): a bearing wall (add_bearing_wall) in a bay of a drawn wall of that storey and direction (on the short side
//   for 四分割法), of the wall kind the project's wall calculation uses most (a row of its table), else 筋かい45×90.
//   Its effect: the row's existing / required before and after, the fails before / after and those it fixes, and the end
//   columns' 柱頭・柱脚 joints by the N value (告示1460号 表三: the 接合方法 the 金物 must meet; no product is chosen).
// - check_frame's fails at a point (BRC-01 a brace's end with no column, TMB-01 an upper column over nothing, COM-02 /
//   TMB-02 a member's end with no bearing): a column of the frame at that grid crossing (add_frame_column).
// - What has no proposal is told with the check's own fix (e.g. the N value rows: they choose the 接合方法 and are
//   never a fail; a fail with no point).
// Never a bigger section: walls, columns and the joints they need only. Nothing changes until apply.
#include <functional>
#include <string>

#include <nlohmann/json.hpp>

namespace sbr::doc { class Modeler; }

namespace sbr::construction {
// propose_structure_fixes: args {max_per_ng (default 3), max_trials (default 6, bays tried per fail), kinds?: [wall
// kinds to try]}. {revision, fails_before, ngs: [{id, rule, text, floor?, direction?, side?, need_m?, have_m?, at?}],
// proposals: [{id, ngs, kind: bearing_wall | column, title, command, effect, spec?}], not_proposed: [{ng, why, fix}]}.
// Lane fix2: told what is being done (percent, the step's name) for the screen's progress bar.
using Progress = std::function<void(int, const std::string&)>;
// Lane fix2: the walls' effects are counted from the wall calculation's rows (no frame made again; under a few seconds);
// the N value's 金物 put lower than needed (set_column_joints) are fails with a proposal to raise them (a mark of 表三).
// Lane structview1 (docs/lanes/structurecalc.md): args {member: id}: for that member alone, over in the 許容応力度計算 (MemberFixes.h).
nlohmann::json proposeStructureFixes(doc::Modeler& m, const nlohmann::json& args, const Progress& progress = {});
// Lane structview2: the same proposals without 'member', nothing kept for apply (for a copy, beside the screen).
nlohmann::json structureFixCandidates(doc::Modeler& m, const nlohmann::json& args, const Progress& progress = {});
// apply_structure_fixes: args {ids, preview (default false)}: the proposals of the last propose_structure_fixes on this
// model (refused when the model changed since), in the order given, as ONE undo step (all or nothing). preview: the same
// on a copy, nothing changed. {applied, fails_before, fails_after, rows: wall quantity after, ...}.
// Lane fix2: the bearing walls of the chosen proposals together, the frame made again ONCE (add_bearing_walls).
nlohmann::json applyStructureFixes(doc::Modeler& m, const nlohmann::json& args, const Progress& progress = {});
}  // namespace sbr::construction
