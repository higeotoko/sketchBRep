// Lane structgui3 (docs/lanes/structurecalc.md): the 許容応力度計算 as one road for the person who does it the first time, and for the AI.
// - structuralSteps: what the four groups of MemberResults.h wait for, as one list in the order to give it: the same thing asked by several
//   chapters is one step (the 天井の重さ was asked five times), what follows by itself is told apart from what a person types, and so is
//   what is no input at all (the shape of the model, what this program does not work out yet). Nothing is worked out here.
// - memberStates / memberChanges: the members before and after an edit, told by what stays when the frame is made again: which changed, from
//   which 検定比 to which.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/MemberResults.h"

namespace sbr::doc {

struct StructuralStepText {
  std::string text, chapter;     // as the chapter says it, and the chapter it is typed in
  std::vector<ObjectId> members; // of every group
  std::vector<ObjectId> own;     // MemberNeed::own of every group
};
struct StructuralStep {
  std::string id, title, how;           // how: one line: where the value is found
  std::string kind;                     // input | model (the shape is to be put right) | beyond (not worked out here yet) | follows (by itself, from the steps before)
  std::string state;                    // todo | done | quiet (nothing asks for it now; it may, once the steps before are in)
  std::vector<std::string> commands;    // the AI's, that take it
  std::vector<StructuralStepText> texts;
  std::map<std::string, int> waiting;   // group -> how many of its members wait for it
  int members = 0;                      // of all the groups together
};
struct StructuralSteps {
  std::vector<StructuralStep> steps;    // in order; kind input first, then model, beyond, follows
  int todo = 0;                         // the inputs' steps still to do
  int within = 0, over = 0, open = 0;   // the members of all the groups
  const StructuralStep* next() const;   // the first input still to do, else what is left of the others; nullptr: nothing
};
StructuralSteps structuralSteps(const std::vector<MemberResults>& groups);
// The step a missing text belongs to: its id.
std::string structuralStepOf(const std::string& text, const std::string& chapter);
// {status: over | within | not_evaluated, counts, todo, next: id | null, steps: [{number, id, title, how, kind, state, commands, members, waiting, asks:
// [{text, chapter, chapter_title, members: n}]}], notice}. `brief`: without asks.
std::string structuralStepsJson(const StructuralSteps& steps, bool brief = false);

struct MemberState {
  std::string key;  // the same before and after the frame was made again
  std::string group, name, storey, place, section, status, says;
  ObjectId id;
  std::optional<double> ratio;
};
// The key alone: the frame_key; a 耐力壁's and a part of the 基礎's name and place; else the object.
std::string memberKey(const Document& document, const MemberResult& member);
std::vector<MemberState> memberStates(const Document& document, const MemberResults& results);

struct MemberChange {
  // mended (超える -> not), broken (-> 超える), evaluated (未評価 -> 以内), opened (-> 未評価), better / worse (the ratio, same status), section (that
  // alone), new, gone
  std::string kind;
  std::optional<MemberState> before, after;  // not both missing
  const MemberState& any() const { return after ? *after : *before; }
};
// broken and opened first, then mended, evaluated, the ratios by how much; a ratio that reads the same with two decimals is no change.
std::vector<MemberChange> memberChanges(const std::vector<MemberState>& before, const std::vector<MemberState>& after);
std::string memberChangeWord(const std::string& kind);  // 直った / 新しく超えた / …
// {counts: {kind: n}, changed: n, members: [{kind, word, id, group, name, storey, place, section_before, section_after, ratio_before, ratio_after,
// status_before, status_after}]}; `most` members are listed.
std::string memberChangesJson(const std::vector<MemberChange>& changes, std::size_t most = 40);

}  // namespace sbr::doc
