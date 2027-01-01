#pragma once
#include "sbr/doc/Document.h"
namespace sbr::construction {
// Read-only plan/geometry diagnostics; no soil, reinforcement or capacity verdict.
Result<std::string> checkFoundation(const doc::Document& document, const std::string& options = "{}");
// docs/lanes/smallfix4.md: the foundation plans made from a frame's sills or posts: by the frame (inputs.frame, can be
// made again from the same inputs: generate_foundation {replace}), by sills of it (sources) or by its posts (pads),
// with their status now. JSON array of {foundation, name, type, by: frame|sources|pads, status, regenerable, args
// (generate_foundation's, null when not regenerable), why (when not)}. Read before a frame is made again, as the
// sources' ids go with the old sills.
// Lane sameid1 (docs/lanes/sameid1.md): the plans made from sills picked one by one whose frame has sills now that it had not:
// nothing is under them. `args`: generate_foundation's, with them added.
struct FoundationSillsAdded {
  doc::ObjectId foundation;
  std::string name;
  std::vector<doc::ObjectId> sills;
  std::string args;
};
std::vector<FoundationSillsAdded> foundationSillsAdded(const doc::Document& document);
std::string foundationsOnFrame(const doc::Document& document, const std::string& frame);
// The same entries for the given foundation ids, read now (after the frame was made again); one missing: dropped.
std::string foundationsNow(const doc::Document& document, const std::string& before);
// Read-only base-face overlap and gaps; does not establish load transfer/capacity.
// Lane blankwalk5: the least and the greatest height (mm) from the concrete to the 大引 over the frame's steel floor posts, product
// or none; {0, 0}: no such post with both.
std::pair<double, double> floorPostHeights(const doc::Document& document);
Result<std::string> foundationSupports(const doc::Document& document, const std::string& options = "{}");
// Lane pile1 (docs/lanes/pile1.md): the piles (基礎ぐい) of the foundation plans ({foundation?} scopes one): each pile's
// number, place, head (the bottom of the concrete over it) and tip, what it is under, the spec as given (未入力 where not
// given: never guessed), the count and lengths, and the rows to compare them with the law (照合の行: what the notices
// say, what is 未入力 / 未評価 / 要確認). JSON {version, plans:[...]}. The rows are for the 基礎・地盤説明書 (lane pile2).
Result<std::string> foundationPiles(const doc::Document& document, const std::string& options = "{}");
}
