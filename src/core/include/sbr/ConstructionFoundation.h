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
std::string foundationsOnFrame(const doc::Document& document, const std::string& frame);
// The same entries for the given foundation ids, read now (after the frame was made again); one missing: dropped.
std::string foundationsNow(const doc::Document& document, const std::string& before);
// Read-only base-face overlap and gaps; does not establish load transfer/capacity.
Result<std::string> foundationSupports(const doc::Document& document, const std::string& options = "{}");
}
