#pragma once
// Lane effects1 (docs/lanes/effects1.md): what an edit did to the checks. The rows of permit_checks (stages 1-10, with
// check_wall_quantity's rows as stage 7 has them) and what check_drawing_set finds, read before and after, and only the rows
// that differ: a problem more, a problem less, a row whose state or figures are others. The app's 工程 panel and the AI's
// 'effects' argument use these same functions (docs/90 B-09). A comparison of the checks' answers, never a judgement of the
// building; what was not read is named (EffectReading::notLooked).

#include <atomic>
#include <memory>
#include <string>
#include <vector>

#include "sbr/doc/Object.h"

namespace sbr::doc {

class Document;
struct DrawingSetCache;

// The rows check_drawing_set tells of the model alone ('model' in its answer, without the ones its sheets are needed for): a
// JSON array of {kind, severity, text, ...}. Kept with the document while it is the same.
std::string drawingSetModelFindings(const Document& document);

enum class EffectLevel {
  Quick,   // no drawing is made: stages 1-9 (stage 7 without the 見付面積 drawn again) and the model's findings
  Stages,  // also what stages 7 and 10 draw for themselves: all ten stages (what the 工程 panel counts anyway)
  All,     // also the drawing set, made and looked over (check_drawing_set)
};

struct EffectRow {
  std::string id;      // the same row before and after: its check, its item, its place where it has one
  std::string source;  // permit_checks / check_drawing_set
  int stage = 0;       // of permit_checks; 0: none
  std::string title;   // the row's item, the finding's kind, the sheet's name
  std::string state;   // the row's own words (要確認, 参考値内 …)
  std::string where;   // the grid lines of its things, when they are one or two
  std::string text;    // what it says, with how it is put right where the check says so
  std::vector<ObjectId> ids;
  int rank = 0;        // 0 nothing to do (参考値内, 済み, 対象外 …), 1 not evaluated, 2 to look at or to put right
};
struct EffectReading {
  std::vector<EffectRow> rows;
  std::vector<std::string> notLooked;  // in words: what was not read at this level, or could not be
  std::vector<std::string> unread;     // the beginnings of the ids of a part that could not be read: not compared
  double ms = 0;                       // what reading took
};
// Kept with the document while it is the same (not at All: the sheets have hand work the keeping does not see).
std::shared_ptr<const EffectReading> readEffects(const Document& document, EffectLevel level);
// The one kept for the document as it is; null when there is none. Nothing is worked out.
std::shared_ptr<const EffectReading> effectsRead(const Document& document, EffectLevel level);

struct EffectChange {
  EffectRow before, after;                 // the same row
  std::vector<std::string> was, is;        // the lines of its text that differ (the first few)
};
struct EditEffects {
  std::vector<EffectRow> added;            // a problem that was not there
  std::vector<EffectChange> worse;         // a row that was there and is a problem now, or a graver one
  std::vector<EffectRow> gone;             // a problem no longer there (its row is gone)
  std::vector<EffectChange> better;        // its row says nothing is to be done now
  std::vector<EffectChange> changed;       // another state or other figures, neither of these
  std::vector<std::string> notLooked;
  std::size_t more() const { return added.size() + worse.size(); }
  std::size_t less() const { return gone.size() + better.size(); }
  bool none() const { return more() + less() + changed.size() == 0; }
};
EditEffects compareEffects(const EffectReading& before, const EffectReading& after);

// Lane guide2 (OpeningFollow.h): the rows of the frame's checks alone (stages 7 and 8: 壁量, 筋かい, 四分割, 柱頭・柱脚の金物, the
// beams under the upper columns, the members' sizes), before and after an opening took a part of the frame along. In words for
// the screen: what became a problem, what is one no more, what has other figures; or that nothing of them changed.
// Both are read at once, each on a thread of its own; `stop`: told to stop (KeptStopped is thrown).
EditEffects compareFrameChecks(const Document& before, const Document& after, const std::atomic<bool>* stop = nullptr);
// What was read of `from` holds for `to`, the same model: the model after one edit is the one before the next.
void carryFrameChecks(const Document& from, const Document& to);
std::string frameCheckWords(const EditEffects& effects, std::size_t most = 3);

// How a row of permit_checks counts by its state: 0, 1 or 2 as EffectRow::rank. The words of the 工程 panel's groups.
const std::vector<std::string>& permitDoneStates();
const std::vector<std::string>& permitAsideStates();
int permitRowRank(const std::string& state, bool attention);

}  // namespace sbr::doc
