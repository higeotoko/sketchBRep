#pragma once
// Lane mcpaudit2 (docs/lanes/mcpaudit2.md): what to do next, said in a refusal: the command or argument that was probably
// meant, the argument whose kind is wrong (the JSON library says only that one is), the id that is not in the model and,
// when a name was given for it, the id of the object so named. Refusals only: a call that works is not looked at.

#include <functional>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace sbr::api::help {

// The names most like `given`, best first (none when none is like it).
std::vector<std::string> nearest(const std::string& given, const std::vector<std::string>& names, std::size_t most = 3);

// "unknown command 'x'": the commands with a name like it, and how to look for one.
std::string unknownCommand(const std::string& given, const std::vector<std::string>& names);

// The arguments that are not of the kind the schema says: "'width' must be a number (given: \"3m\")".
std::vector<std::string> misfits(const nlohmann::json& args, const nlohmann::json& schema);

// What a command that answered ok may have passed over: the misfits, and the ids ('id', 'ids', 'host' ... written as an id)
// `known` does not find. Read before the command runs (it may delete what it was given).
std::vector<std::string> passedOver(const nlohmann::json& args, const nlohmann::json& schema,
                                    const std::function<bool(const std::string&)>& known);

struct Model {
  std::function<bool(const std::string& id)> has;
  std::function<std::vector<std::string>(const std::string& name)> named;  // the ids of the objects of that name
};

// `why` with what the arguments tell about it added at its end.
std::string advised(const std::string& why, const nlohmann::json& args, const nlohmann::json& schema, const Model& model);

// ---- short answers (CommandBriefs.cpp): the long ones CommandHelp's own table does not have
using ShortForm = nlohmann::json (*)(nlohmann::json, nlohmann::json& left);
const std::map<std::string, std::pair<ShortForm, const char*>>& moreShorts();

// ---- units (CommandUnits.cpp): each number argument whose name does not end in its unit (width; not width_mm) says it in
// its own description ("mm", "degrees", "a ratio (1 = as it is)").
void addUnits(const std::string& command, nlohmann::json& schema);
// The unit of `key` of `command` (`path`: the keys above it, dots between); empty when the name says it or it has none.
std::string unitOf(const std::string& command, const std::string& path, const std::string& key);

// Lane mcpgap1: the values given that are not in what the model kept of them ("fences[1].hight_mm"): the commands whose
// answer is the whole input as kept. Empty ones (0, "", false, null) are left out: not kept is what they mean.
std::vector<std::string> notKept(const nlohmann::json& given, const nlohmann::json& kept);

}  // namespace sbr::api::help
