// Lane structfig1 (docs/lanes/structurecalc.md その 19): 「足りるまでまとめて足す案」: one proposal for every wall line that is over in the 許容応力度計算 (wall_lines), where
// the proposals of one member (MemberFixes.h) would be put in one by one, tens of times. For each storey and direction that is over, in this order, the first
// that is enough:
//   1. 耐力壁 of the kind the house has already, in bays of the drawn walls with no opening and no wall counted there (never a plan changed);
//   2. the walls that are there made better: a 面材 on a 筋かい (併用), or a better row for a 面材;
//   3. both; then the same with the stronger 面材.
// Which bay is chosen by what it does to every line of the storey: its share of the force, the 剛性 and the twist (偏心). The choice is made with the lines' own
// mechanics (WallLineCheck.h torsionOf), then everything is put on ONE copy and worked out by the whole calculation; what it says corrects the choice, a few
// times at most. Ends newly over by the pull get the 金物 that holds it, where its capacity is given.
// What the whole calculation says after it is given beside what it says now: each line, 偏心率, the pull, the foundation, what is newly over. When it is not
// enough it says so. Nothing changes until the proposal is put in (putMemberFix / apply_structure_fixes), as one undo step.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace sbr::doc {
class Modeler;
class Document;
}
namespace sbr::construction {
// A bay of a drawn wall between two crossings of the frame's grid, with no opening, no 筋かい and no 耐力壁 counted in it (a 準耐力壁等 there stays counted with it).
struct FreeWallBay {
  nlohmann::json args;   // add_bearing_wall's: wall, from, to
  int storey = 1;
  bool alongX = true;
  std::string from, to, line;      // "X3/Y1", "X4/Y1", "Y1"
  double at = 0, low = 0, high = 0;  // mm: the line's place, and its two ends along it
  double length = 0;
  bool placed = false;             // at, low, high are known
};
std::vector<FreeWallBay> freeWallBays(const doc::Modeler& m, const nlohmann::json& quantity);

// args {kinds?: [the wall kinds to add, the first first]}. {plan: "walls", status: enough | short | none, proposals: [at most one, in the form of a member's:
// {kind: "wall_plan", title, note, member: "", partial (short), commands, effect: {ratio_before, ratio_after, status_before, status_after, says_after, over_before, over_after,
// asks_after, mends, why_not?, changes}, plan: {lines: [{storey, direction, line, ratio_before, ratio_after, status_after}], eccentricity: [{storey, direction, before, after,
// status_after}], walls: [{act: add | raise, storey, direction, line, count, kind, kind_name, was?, places: [text]}], joints: [{key, was, mark, column}],
// checks: [{what, over_before, over_after, ratio_before, ratio_after}], newly_over: [text]}}], not_proposed: [{why, chapter}]}.
nlohmann::json wallPlan(const doc::Modeler& m, const nlohmann::json& args = nlohmann::json::object(), const std::function<void(int, const std::string&)>& progress = {});
}  // namespace sbr::construction
