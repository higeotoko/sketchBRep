#pragma once
// Lane smalltools (docs/lanes/smalltools.md): the interference check (干渉検査). Finds where the solids of the model
// overlap (share a volume), between the selected objects or over the whole model, read-only.
//
// - Pairs of timber frame members (material_class "timber", not display_only) are COM-01's (check_structure) and are
//   left to it: this check counts them as "covered_by_com01" and never computes them.
// - Pairs that are drawn overlapping on purpose (a wall and the members inside it, hardware in the wood, the parts of
//   one foundation, ...) are left out by the table interferenceAllowances(), each row with its reason. They are counted
//   per row, never computed: an overlap there is not reported.
// - What is not a closed solid (faces, lines, open shells, notes) cannot share a volume and is counted as not solid.
// - An overlap smaller than min_volume (mm3, default 1,000 = 1 cm3) is a touch, not a clash.
// - A pair whose Boolean fails is told as not evaluated, never dropped.

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace sbr::doc {
class Document;
using ObjectId = std::string;
}  // namespace sbr::doc

namespace sbr::interference {

struct Allowance {
  std::string id;              // AL-01, ...
  std::vector<std::string> a;  // matchers of one side ("frame", "hardware", "foundation", "kind:wall", ...)
  std::vector<std::string> b;  // of the other side
  std::string reason;          // why the overlap is drawn on purpose (Japanese, shown to the person)
};
// The table of the pairs that may overlap. Matchers: "frame" (timber, not display only), "hardware" (steel),
// "foundation" (kind foundation_* or material_class rc / fill), "kind:<kind>" (the attribute kind),
// "role:<kind>" (a frame member whose kind is that role).
const std::vector<Allowance>& interferenceAllowances();

struct Options {
  // Empty: the whole model. Otherwise the objects (groups: what is in them). Pairs are among them, or, when they are a
  // single object or `againstModel`, between them and everything else.
  std::vector<doc::ObjectId> ids;
  bool againstModel = false;
  bool includeHidden = false;
  double minVolume = 1000;  // mm3
  int limit = 500;          // clashes listed (all are counted)
  double timeLimitS = 60;   // for working out the overlaps together; pairs not reached are said (time_limit), not taken as clear
};

// {"clashes": [{"a", "b", "a_name", "b_name", "a_kind", "b_kind", "volume_mm3", "center": [x, y, z],
//   "bounds": {"min", "max"}, "method": "convex" | "boolean"}], "count", "listed", "scope", "checked_objects",
//  "pairs": {"box_overlap", "apart", "computed", "covered_by_com01", "allowed", "below_min_volume"},
//  "allowed": [{"id", "reason", "pairs"}], "not_solid": n, "skipped": {"hidden", "display_only"},
//  "not_evaluated": [{"a", "b", "reason"}], "min_volume_mm3", "sequence", "note"}
// Throws std::runtime_error on an unknown id.
nlohmann::json checkInterference(const doc::Document& document, const Options& options);

// The options from the MCP command's arguments (ids, against: "selection" | "model", include_hidden, min_volume,
// limit). Throws std::runtime_error on a bad value.
Options optionsFromJson(const nlohmann::json& args);

}  // namespace sbr::interference
