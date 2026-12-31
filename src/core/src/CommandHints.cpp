#include "CommandHints.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace sbr::api::help {
namespace {
using json = nlohmann::json;

std::string lowered(std::string s) {
  for (char& c : s) c = c == '-' || c == ' ' ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::size_t distance(const std::string& a, const std::string& b) {
  std::vector<std::size_t> row(b.size() + 1);
  for (std::size_t j = 0; j <= b.size(); ++j) row[j] = j;
  for (std::size_t i = 1; i <= a.size(); ++i) {
    std::size_t diagonal = row[0];
    row[0] = i;
    for (std::size_t j = 1; j <= b.size(); ++j) {
      const std::size_t above = row[j];
      row[j] = std::min({above + 1, row[j - 1] + 1, diagonal + (a[i - 1] == b[j - 1] ? 0u : 1u)});
      diagonal = above;
    }
  }
  return row[b.size()];
}

// The words of a name, without a plural's s (create_walls -> create, wall).
std::set<std::string> wordsOf(const std::string& name) {
  std::set<std::string> out;
  std::string word;
  const auto put = [&] {
    if (word.size() > 3 && word.back() == 's' && word[word.size() - 2] != 's') word.pop_back();
    if (!word.empty()) out.insert(word);
    word.clear();
  };
  for (const char c : name) {
    if (c == '_' || c == '.') put();
    else word += c;
  }
  put();
  return out;
}

// Verbs that say the same: a client tries the word it knows from other programs.
std::string sameVerb(const std::string& word) {
  for (const auto& [other, ours] : {std::pair{"add", "create"}, {"make", "create"}, {"new", "create"}, {"draw", "create"}, {"insert", "place"},
                                    {"remove", "delete"}, {"update", "change"}, {"edit", "change"}, {"modify", "change"}, {"read", "get"},
                                    {"show", "get"}})
    if (word == other) return ours;
  return word;
}

std::string shown(const json& v) {
  std::string s = v.dump(-1, ' ', false, json::error_handler_t::replace);
  if (s.size() <= 60) return s;
  std::size_t end = 60;
  while (end > 0 && (static_cast<unsigned char>(s[end]) & 0xC0) == 0x80) --end;
  return s.substr(0, end) + "…";
}

bool isA(const json& v, const std::string& type) {
  if (type == "number") return v.is_number();
  if (type == "integer") return v.is_number_integer() || (v.is_number() && v.get<double>() == static_cast<double>(static_cast<long long>(v.get<double>())));
  if (type == "string") return v.is_string();
  if (type == "boolean") return v.is_boolean();
  if (type == "array") return v.is_array();
  if (type == "object") return v.is_object();
  if (type == "null") return v.is_null();
  return true;
}

std::string aType(const std::string& type) {
  if (type == "integer") return "a whole number";
  if (type == "boolean") return "true or false";
  if (type == "array") return "a list [...]";
  if (type == "object") return "an object {...}";
  return "a " + type;
}

void misfitsIn(const json& value, const json& schema, const std::string& where, std::vector<std::string>& out) {
  if (!schema.is_object() || out.size() >= 5) return;
  std::vector<std::string> types;
  if (const auto it = schema.find("type"); it != schema.end()) {
    if (it->is_string()) types.push_back(it->get<std::string>());
    else if (it->is_array())
      for (const json& t : *it)
        if (t.is_string()) types.push_back(t.get<std::string>());
  }
  if (!types.empty() && std::none_of(types.begin(), types.end(), [&](const std::string& t) { return isA(value, t); })) {
    // A point may also be written as a reference to the model ({"id", "corner"}): not a misfit.
    if (value.is_object() && types.size() == 1 && types.front() == "array") return;
    std::string kinds;
    for (const std::string& t : types)
      if (t != "null") kinds += (kinds.empty() ? "" : " or ") + aType(t);
    out.push_back("'" + where + "' must be " + kinds + " (given: " + shown(value) + ")");
    return;
  }
  if (const auto it = schema.find("enum"); it != schema.end() && it->is_array() && std::find(it->begin(), it->end(), value) == it->end()) {
    std::string choices;
    for (const json& v : *it)
      if (!v.is_null()) choices += (choices.empty() ? "" : ", ") + (v.is_string() ? v.get<std::string>() : v.dump());
    out.push_back("'" + where + "' must be one of " + choices + " (given: " + shown(value) + ")");
    return;
  }
  if (value.is_array() && schema.contains("items")) {
    for (std::size_t i = 0; i < value.size(); ++i) misfitsIn(value[i], schema.at("items"), where + "[" + std::to_string(i) + "]", out);
  } else if (value.is_object() && schema.contains("properties") && schema.at("properties").is_object()) {
    const json& properties = schema.at("properties");
    for (const auto& [key, one] : value.items())
      if (properties.contains(key)) misfitsIn(one, properties.at(key), where.empty() ? key : where + "." + key, out);
  }
}

// The strings given anywhere in the arguments with the key they stand under, at most 200 of them.
void stringsIn(const json& v, const std::string& key, std::vector<std::pair<std::string, std::string>>& out) {
  if (out.size() >= 200) return;
  if (v.is_string()) out.push_back({key, v.get<std::string>()});
  else if (v.is_structured())
    for (const auto& [k, one] : v.items()) stringsIn(one, v.is_object() ? k : key, out);
}

// An object's id as the model writes it (generateObjectId), or what was given where one belongs.
bool meantAsId(const std::string& key, const std::string& value) {
  if (value.size() == 36 && value[8] == '-' && value[13] == '-' && value[18] == '-' && value[23] == '-') return true;
  return key == "id" || key == "ids" || key == "host" || key == "hosts" || key == "a" || key == "b";
}

bool says(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

std::string joined(const std::vector<std::string>& all) {
  std::string out;
  for (const std::string& one : all) out += (out.empty() ? "" : ", ") + one;
  return out;
}

}  // namespace

std::vector<std::string> nearest(const std::string& given, const std::vector<std::string>& names, std::size_t most) {
  const std::string asked = lowered(given).substr(0, 80);
  if (asked.empty()) return {};
  const std::set<std::string> words = wordsOf(asked);
  std::vector<std::pair<double, std::string>> found;
  for (const std::string& name : names) {
    const std::string one = lowered(name);
    const double close = 1.0 - static_cast<double>(distance(asked, one)) / static_cast<double>(std::max(asked.size(), one.size()));
    const std::set<std::string> theirs = wordsOf(one);
    double common = 0;
    for (const std::string& w : words) {
      if (theirs.count(w)) common += 1;
      else if (std::any_of(theirs.begin(), theirs.end(), [&](const std::string& t) { return sameVerb(t) == sameVerb(w); })) common += 0.8;
    }
    const double shared = common / static_cast<double>(std::max(words.size(), theirs.size()));
    const double part = asked.size() >= 3 && one.size() >= 3 && (one.find(asked) != std::string::npos || asked.find(one) != std::string::npos) ? 0.65 : 0.0;
    const double score = std::max({close, shared, part}) + 0.1 * std::min(close, shared);
    if (score >= 0.6) found.push_back({score, name});
  }
  std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
  std::vector<std::string> out;
  for (const auto& [score, name] : found)
    if (out.size() < most) out.push_back(name);
  return out;
}

std::string unknownCommand(const std::string& given, const std::vector<std::string>& names) {
  if (given.empty()) return "no command named: give {\"command\": name, \"args\": {...}} (find_commands {query} looks for one by words, Japanese or English)";
  const std::vector<std::string> near = nearest(given, names, 4);
  return "unknown command '" + given + "'" + (near.empty() ? "" : " — did you mean " + joined(near) + "?") +
         " (find_commands {query} looks for one by words, Japanese or English)";
}

std::vector<std::string> misfits(const json& args, const json& schema) {
  std::vector<std::string> out;
  misfitsIn(args, schema, "", out);
  return out;
}

std::vector<std::string> passedOver(const json& args, const json& schema, const std::function<bool(const std::string&)>& known) {
  std::vector<std::string> out;
  for (const std::string& one : misfits(args, schema)) out.push_back("引数の形が違います（使われていないかもしれません）：" + one);
  std::vector<std::string> absent;
  const bool oneId = args.contains("ids") && args.at("ids").is_string();  // one id not in a list is read as a list of it
  if (oneId) {
    out.erase(std::remove_if(out.begin(), out.end(), [](const std::string& s) { return s.find("'ids' must be") != std::string::npos; }), out.end());
    if (const std::string one = args.at("ids"); !known(one) && one.size() != 36) absent.push_back("'" + one + "'");
  }
  for (const char* key : {"id", "ids", "host", "hosts", "walls", "openings_of"}) {
    if (!args.contains(key)) continue;
    std::vector<std::pair<std::string, std::string>> given;
    stringsIn(args.at(key), key, given);
    for (const auto& [k, one] : given)
      if ((k == "id" || k == "ids" || k == "host" || k == "hosts" || k == key) && one.size() == 36 && one[8] == '-' && !known(one) && absent.size() < 5)
        absent.push_back("'" + one + "'");
  }
  if (!absent.empty()) out.push_back("モデルに無い id です（使われていません）：" + joined(absent) + "。list_objects {brief: true} で今の id が分かります");
  return out;
}

std::string advised(const std::string& why, const json& args, const json& schema, const Model& model) {
  std::string said = why;
  if (!args.is_object()) return said;
  // An argument of another kind is most often why, whatever the refusal says ("Nothing selected" for 'ids' given as a word).
  if (const std::vector<std::string> wrong = misfits(args, schema); !wrong.empty()) {
    const std::string all = joined(wrong);
    said = says(why, "invalid argument: ") || all.rfind(why, 0) == 0 ? all : says(why, all.c_str()) ? why : why + " — " + all;
  }
  // A name the command does not know is most often the one that is missing, written another way.
  const json properties = schema.value("properties", json::object());
  if (says(why, "missing argument") || says(why, "nothing to change") || says(why, "Give ") || says(why, "give ")) {
    std::vector<std::string> names;
    for (const auto& [key, property] : properties.items()) names.push_back(key);
    std::string unknown;
    for (const auto& [key, value] : args.items()) {
      if (properties.contains(key)) continue;
      const std::vector<std::string> near = nearest(key, names, 1);
      unknown += (unknown.empty() ? "" : ", ") + ("'" + key + "'") + (near.empty() ? "" : " (did you mean '" + near.front() + "'?)");
    }
    if (!unknown.empty()) said += ". Given but not known here: " + unknown;
  }
  if (says(why, "not found") || says(why, "no object with id") || says(why, "No such object") || says(why, "Nothing selected")) {
    std::vector<std::pair<std::string, std::string>> given;
    std::vector<std::string> absent;
    stringsIn(args, "", given);
    std::string byName;
    for (const auto& [key, one] : given) {
      if (one.empty() || model.has(one)) continue;
      const std::vector<std::string> ids = model.named(one);
      if (!ids.empty()) byName += (byName.empty() ? "" : "; ") + ("'" + one + "' is a name, its id is ") + joined({ids.begin(), ids.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(ids.size(), 3))});
      else if (meantAsId(key, one) && one.size() < 80 && absent.size() < 5) absent.push_back("'" + one + "'");
    }
    if (!byName.empty()) said += ". " + byName;
    else if ((why == "Object not found" || why == "Nothing selected") && !absent.empty()) said += ": not in the model: " + joined(absent);
    if (byName.empty()) said += ". list_objects {brief: true} or query_objects gives the ids there are (deleted, undone or made again: the id changes)";
  }
  return said;
}

namespace {
void lookKept(const json& given, const json& kept, const std::string& at, std::vector<std::string>& lost) {
  if (given.is_object() && kept.is_object()) {
    for (const auto& [key, value] : given.items()) {
      const bool empty = value.is_null() || value == false || value == 0 || value == "" || ((value.is_array() || value.is_object()) && value.empty());
      const std::string path = at.empty() ? key : at + "." + key;
      if (kept.contains(key)) lookKept(value, kept.at(key), path, lost);
      else if (!empty) lost.push_back(path);
    }
  } else if (given.is_array() && kept.is_array() && given.size() == kept.size()) {
    for (std::size_t i = 0; i < given.size(); ++i) lookKept(given[i], kept[i], at + "[" + std::to_string(i) + "]", lost);
  }
}
}  // namespace

std::vector<std::string> notKept(const json& given, const json& kept) {
  std::vector<std::string> lost;
  lookKept(given, kept, {}, lost);
  return lost;
}

}  // namespace sbr::api::help
