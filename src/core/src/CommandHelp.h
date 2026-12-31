#pragma once
// Lane mcpwalk1 (docs/lanes/mcpwalk1.md): what helps an AI that sees the commands for the first time, kept out of the
// commands themselves: finding a command, short answers ('brief'), refusals that say what the command takes, arguments
// the command does not know, the order a house is made in, and the command behind each permit row.

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace sbr::api::help {

using json = nlohmann::json;

// ---- short answers: 'brief': true, an argument every command with a long answer takes
bool hasBrief(const std::string& command);
// The property (and the sentence in the description) of 'brief', added to the command's schema entry.
void addBrief(json& entry);
// The short form of `command`'s answer; what it left out is named in "left_out".
json brief(const std::string& command, json result);
// base500: one step's answer inside a batch {brief: true}: the short form above where there is one, then ids, numbers, short words and
// everything that warns; a long list or table is told by its size.
json briefStep(const std::string& command, json result);

// ---- refusals and arguments
// "set_site_ground takes: outline (string), datum (string, required), ..."
std::string argumentLine(const std::string& command, const json& schema);
// The arguments given that neither the schema nor (for the keys of 'inputs') the description names.
std::vector<std::string> unknownArguments(const json& args, const json& schema, const std::string& description);
// A refusal said so that the next call can be right: the missing argument by name and what the command takes.
std::string refusal(const std::string& command, const std::string& why, const json& schema);
// "[json.exception.out_of_range.403] key 'x' not found" -> "missing argument 'x'"; others without the library's prefix.
std::string plainJsonError(const std::string& what);
// Lane fuzz1: the same prefix taken out wherever a refusal quotes it.
std::string withoutInsideNames(std::string said);

// Lane mcpgap1: beside the answer of a command that changes the model, when nothing of it changed.
std::string nothingChanged(const std::string& command);
// Beside a reading with rows 未評価 / 未入力 in it: the commands their inputs go in by (the readings whose
// own rows name none). "" when every row is evaluated or the reading is not one of those.
std::string howToEvaluate(const std::string& command, const json& result);

// ---- finding a command
// `list`: the entries of describe. {names: [...]}: those, whole; {query, limit?}: the best matches, one line each.
json findCommands(const json& list, const json& args);

// ---- the order a two-storey timber house is made in (get_construction_guide {section: "work_order"})
const json& workOrder();
std::string workOrderMarkdown();
// Lane wallsfirst2: the shortest way from walls alone to a frame that stands, with arguments to use as they are.
std::string wallsToFrameMarkdown();

// ---- the command that answers a permit row ("" when none does: a comparison, or a person's work)
std::string permitRowCommand(int stage, const std::string& item);
std::string permitStageTitle(int stage);

}  // namespace sbr::api::help
