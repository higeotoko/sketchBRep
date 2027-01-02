// Lane structview1 (docs/lanes/structurecalc.md): what the 許容応力度計算 says of each member, in ONE shape: which object, which chapter, what was
// compared, the 検定比, 以内 / 超える / 未評価, what is still missing, and one line for a person. The screen (the colours in 3D, the table) and
// the AI (member_results) read only this, never a chapter's own answer: when a chapter changes its answer or an example gets more inputs, only
// the readers in MemberResults.cpp follow. A new kind of member is one more row of memberResultGroups(). Lane structview2: 柱, 耐力壁 and 基礎 are
// there beside the beams. A 耐力壁 is shown by its 筋かい, 面材 or 間柱; the 基礎梁 of a plan are one member and its 底盤 one, as they are in the model.
//
// A reference (参考値): not a 構造計算書, never a pass. A member is 以内 only when every chapter that looks at it has worked everything out;
// one thing missing and it is 未評価, whatever the ratios known so far.
#pragma once

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Object.h"

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
class StructuralChain;

struct MemberFinding {
  std::string chapter, chapterTitle;  // StructuralChain's id and its name on the screen
  std::string what;                   // 曲げ・せん断・たわみ …
  std::string load;                   // the combination (長期・常時 …), "" when it has none
  std::string where;                  // the place on the member, "" for the whole
  std::optional<double> ratio;        // 検定比; nothing: not worked out
  std::string status;                 // within | over | not_evaluated
  std::string why;                    // lane structbase2: why its force is not the one of the same beam in another chapter, "" when it is
  int part = -1;                      // lane structfig1: the place in MemberResult::parts, -1: of the whole member
};
// Lane structfig1: one 基礎 of the model is few objects, and its 検定 is span by span and 区画 by 区画: the parts of such a member, each with its own
// word and where it is. The member's own word is of them all together, as it was. A part is 以内 only when nothing of it, or of the whole, is waited for.
struct MemberPart {
  struct Prism {                                            // mm: the loops (the first the outline, the others holes) from `low` to `high`
    std::vector<std::vector<std::array<double, 2>>> loops;
    double low = 0, high = 0;
  };
  std::string name;                     // X1・Y4〜X5・Y4, 区画 X1・Y1〜X5・Y4, 全体
  bool wide = false;                    // it lies over the other parts: shown when it is over or in the hand
  std::string status;                   // within | over | not_evaluated
  std::optional<double> ratio;
  std::string says;                     // one line, without the place (name)
  std::vector<std::string> missing;
  std::vector<Prism> prisms;            // none: the member's own objects show it
};
struct MemberResult {
  ObjectId id;                 // the first of ids
  std::vector<ObjectId> ids;   // every object it is made of (a beam of several pieces)
  std::string group;           // beam | column | wall | foundation
  std::string kind, name, storey, place, section;
  std::string status;          // within | over | not_evaluated
  std::optional<double> ratio; // the greatest worked out so far (of a member still 未評価 too)
  std::string says;            // one line
  std::vector<MemberFinding> findings;  // the worst first
  std::vector<std::string> missing;     // what it waits for
  std::vector<MemberPart> parts;        // over first, then 未評価, then 以内, each the greatest first; none: the member is one
};
// One input to give, and how many members wait for it: the first is the one to ask for first.
struct MemberNeed {
  std::string text;
  std::string chapter, chapterTitle;  // where it is typed
  std::vector<ObjectId> members;      // MemberResult::id of those that wait for it
  std::vector<ObjectId> own;          // lane structux1: of those, the ones a chapter says it of itself (one beam without a second support holds up the whole house)
};
struct MemberResults {
  std::string group, title;
  std::vector<MemberResult> members;  // over first, then 未評価, then 以内; each by its ratio, the greatest first
  std::vector<MemberNeed> needs;
  int within = 0, over = 0, open = 0;
  std::string notice;
  std::vector<std::string> missing;   // why there is no member at all (lane structcalc1); empty when there are some
  std::string without;  // what the 以内 of this group does not speak of
  const MemberResult* find(const ObjectId& object) const;  // the member an object belongs to
};

struct MemberGroup {
  std::string id, title;
  std::vector<std::string> chapters;  // the chapters it is read from
};
const std::vector<MemberGroup>& memberResultGroups();

// The word on the screen: 以内 / 超える / 未評価, and its mark (a colour is never told alone): ○ / × / ？.
std::string memberStatusWord(const std::string& status);
std::string memberStatusMark(const std::string& status);

// Lane structview2: the member an object pressed in 3D (or given by the AI) means: its own; else, for a drawn wall, the first (so the worst off) of
// the 耐力壁 whose parts stand inside it. nullptr: none.
const MemberResult* memberOf(const Document& document, const MemberResults& results, const ObjectId& object);

// An unknown group gives no members and a notice that says so.
MemberResults memberResults(const Document& document, const std::string& group = "beam");
MemberResults memberResults(StructuralChain& chain, const std::string& group = "beam");
// The same from the chapters' answers alone (chapter id -> its JSON as text): what the tests give.
MemberResults memberResultsFrom(const std::string& group, const std::function<std::string(const std::string&)>& answer);
// {"group", "title", "notice", "counts": {within, over, not_evaluated}, "members": [{id, ids, group, kind, name, storey, place, section, status,
// ratio, says, findings: [{chapter, chapter_title, what, load, where, ratio, status}], missing, parts: [{name, status, ratio, says, missing, at_mm}] (a 基礎's spans and 区画)}], "needs": [{text, chapter, chapter_title,
// count, members}]}.
std::string memberResultsJson(const MemberResults& results);

}  // namespace sbr::doc
