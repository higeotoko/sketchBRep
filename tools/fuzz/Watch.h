// Lane fuzz1, second round (docs/lanes/fuzz1.md): what an accepted command may do silently. Looked at on the saved text of the
// model before and after a step, so that anything written to the file is seen, whatever command made it.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/Modeler.h"

namespace sbr::fuzz {
using json = nlohmann::json;

// A saved model as far as it is a person's: each thing with what was given to it, the settings by path. JSON kept as text in a
// value is read too (an opening's fittings in its wall's attributes, ...).
struct Given {
  struct Thing {
    std::string kind, name, key;             // key: a frame part's frame_key
    std::string parent;
    std::map<std::string, std::string> has;  // path: value
  };
  std::map<std::string, Thing> things;       // by id
  std::map<std::string, std::string> settings;
};
Given givenIn(const std::string& saved);

// Numbers that are none ("nan", "inf"), a place farther than any building's (unless the steps gave such numbers: `wild`), a
// solid turned inside out. Empty: none. `known`: the shapes already looked at.
std::string oddNumbers(const doc::Modeler& m, const std::string& saved, bool wild, std::set<const void*>& known);
// The leaves of a value, by path; text that is JSON is gone into.
void flatten(const json& v, const std::string& path, std::map<std::string, std::string>& out);
bool textHasNaN(const std::string& text);
bool hasWildNumber(const json& args);  // beyond 1e6, or a size next to nothing

// What was there before and is not after: a line each, ids left out. `made`: things made again have new ids, so they are
// compared by their frame_key; else by id alone.
std::vector<std::string> goneBetween(const Given& before, const Given& after);

// Ids still written somewhere in `after` of things that were in `before` and are no more: "<where>: <what kind it was>".
std::vector<std::string> looseEnds(const std::string& before, const std::string& after);
}  // namespace sbr::fuzz
