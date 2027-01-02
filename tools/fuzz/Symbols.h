// Lane fuzz1 (docs/lanes/fuzz1.md): the ids in a command's arguments said by what they are ("@wall:2" the third wall of the
// model, "@opening:0", "@level:1", "@material:0", "@definition:0"), so that steps mean the same in another run (ids are made
// at random) and in a shorter list of steps. Counted round: "@wall:7" of a model with three walls is the second.
#pragma once

#include <cctype>
#include <cstdlib>
#include <string>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

#include "sbr/doc/Modeler.h"

namespace sbr::fuzz {
using json = nlohmann::json;

inline std::string categoryOf(const doc::Object& o) {
  const auto kind = o.attributes.find("kind");
  if (kind != o.attributes.end() && !kind->second.empty()) return kind->second;
  return doc::toString(o.kind());
}

inline std::vector<std::string> idsOf(const doc::Modeler& m, const std::string& category) {
  const doc::Document& d = m.document();
  std::vector<std::string> out;
  if (category == "level") {
    for (const auto& l : d.settings().levels) out.push_back(l.id);
  } else if (category == "material") {
    for (const auto& one : d.materials()) out.push_back(one.id);
  } else if (category == "definition") {
    for (const auto& one : d.definitions()) out.push_back(one.id);
  } else if (category == "opening") {
    for (const auto& o : d.objects())
      for (const auto& step : o.recipe.modifiers)
        if (const auto* hole = std::get_if<doc::HoleOp>(&step)) out.push_back(hole->outline.name);
  } else {
    for (const auto& o : d.objects())
      if (category == "object" || categoryOf(o) == category) out.push_back(o.id);
  }
  return out;
}

// "@wall:2" as {"wall", 2}; false for any other text.
inline bool symbolParts(const std::string& s, std::string& category, std::size_t& index) {
  const std::size_t colon = s.rfind(':');
  if (s.size() < 4 || s[0] != '@' || colon == std::string::npos || colon < 2 || colon + 1 >= s.size() || s.size() - colon > 8) return false;
  for (std::size_t i = colon + 1; i < s.size(); ++i)
    if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
  category = s.substr(1, colon - 1);
  index = static_cast<std::size_t>(std::atol(s.c_str() + colon + 1));
  return true;
}

// The arguments with the model's own ids in place of the symbols.
inline json resolved(const json& v, const doc::Modeler& m) {
  if (v.is_string()) {
    if (v == "@revision") return const_cast<doc::Modeler&>(m).history().revision();  // what a preview of this moment returns
    std::string category;
    std::size_t index = 0;
    if (!symbolParts(v.get_ref<const std::string&>(), category, index)) return v;
    const auto found = idsOf(m, category);
    return found.empty() ? json("no-such-" + category) : json(found[index % found.size()]);
  }
  if (v.is_array()) {
    json out = json::array();
    for (const auto& one : v) out.push_back(resolved(one, m));
    return out;
  }
  if (v.is_object()) {
    json out = json::object();
    for (const auto& [k, one] : v.items()) {
      const json key = resolved(json(k), m);
      out[key.get<std::string>()] = resolved(one, m);
    }
    return out;
  }
  return v;
}

// The other way: a real call's arguments with symbols in place of the ids (tools/fuzz/corpus.jsonl was gathered so).
inline json symbolic(const json& v, const doc::Modeler& m) {
  if (v.is_string()) {
    const std::string& s = v.get_ref<const std::string&>();
    if (s.size() < 8) return v;
    if (const auto* o = m.document().find(s)) {
      const std::string category = categoryOf(*o);
      const auto all = idsOf(m, category);
      for (std::size_t i = 0; i < all.size(); ++i)
        if (all[i] == s) return "@" + category + ":" + std::to_string(i);
    }
    for (const char* category : {"opening", "level", "material", "definition"}) {
      const auto all = idsOf(m, category);
      for (std::size_t i = 0; i < all.size(); ++i)
        if (all[i] == s) return std::string("@") + category + ":" + std::to_string(i);
    }
    return v;
  }
  if (v.is_array()) {
    json out = json::array();
    for (const auto& one : v) out.push_back(symbolic(one, m));
    return out;
  }
  if (v.is_object()) {
    json out = json::object();
    for (const auto& [k, one] : v.items()) out[symbolic(json(k), m).get<std::string>()] = symbolic(one, m);
    return out;
  }
  return v;
}
}  // namespace sbr::fuzz
