#pragma once
// Lane sitefix1b (docs/lanes/sitefix1b.md): what does not fit (doc/SiteFit.h) put right on the spot, where the program can work out
// the value: a 床下点検口 to the nearest free place, a 人通口 along its stem clear of the bolts and the posts, a beam's joint kept off
// the post on it (the frame made again), a レンジフード to its wall. Each is tried on a copy first and offered only when the thing
// told is gone and nothing else is worse: the other things told, stage 3's rows, the frame's fails, the foundation's state and
// the 人通口 against the guide's example. What has no one answer (a kitchen before a door, a drain under the steps) is not
// offered: it says so. Nothing changes until apply.
// Lane sitefix1fix: gone is that very one (its kind and its place), not one fewer of its kind. A frame of another version made again is
// cut elsewhere: how many of each kind and which are elsewhere is said in `changes`; with a value a person put on a part that would be
// gone there is no proposal.
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/SiteFit.h"

namespace sbr::doc { class Modeler; }

namespace sbr::construction {
struct SiteFitFix {
  bool ok = false;
  std::string key, title;            // which one (doc::siteFitKeys), what would be done
  std::string why;                   // not ok: why there is no proposal (a sentence or two)
  std::vector<std::string> changes;  // what else changes (the wall quantity's figures, the N values ...); empty: nothing
  nlohmann::json commands = nlohmann::json::array();  // the program's own commands, in order
};
// The proposal for one of them, tried on a copy of the model (which is not changed). Throws when there is no such one.
SiteFitFix siteFitFix(doc::Modeler& m, const std::string& key);
// site_fit_fixes {fit?}: every one told, with its proposal or why there is none.
nlohmann::json siteFitFixes(doc::Modeler& m, const nlohmann::json& args);
// apply_site_fit_fix {fit, preview?}: one undo step, all or nothing.
nlohmann::json applySiteFitFix(doc::Modeler& m, const nlohmann::json& args);
}  // namespace sbr::construction
