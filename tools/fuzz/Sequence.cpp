#include "Sequence.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

#include "Symbols.h"
#include "sbr/doc/NativeFormat.h"

namespace sbr::fuzz {
namespace {
// Not in a random run: what replaces the model or reads another program's file (sbr_fuzz file does), what waits for a person
// or the network.
const std::set<std::string>& leftOut() {
  static const std::set<std::string> names = {"open", "new_document", "describe", "sync_skp", "import_skp", "import_step", "import_iges", "import_brep",
                                              "import_3dm", "import_dxf", "import_jww", "import_dae", "batch", "preview", "edit_each"};
  return names;
}

// Where two shape texts part: the line of each.
std::string lineDifference(const std::string& a, const std::string& b) {
  std::size_t at = 0, line = 0;
  while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
  if (at > 0) line = a.rfind('\n', at - 1);
  if (line == std::string::npos) line = 0;
  const auto one = [&](const std::string& s) { return s.substr(line + 1, std::min<std::size_t>(s.find('\n', line + 1) - line - 1, 90)); };
  return "'" + one(a) + "' -> '" + one(b) + "'";
}

// The first places where two saved models differ, ids and numbers aside.
std::string difference(const std::string& a, const std::string& b) {
  if (a == b) return {};
  const json x = json::parse(a, nullptr, false), y = json::parse(b, nullptr, false);
  if (x.is_discarded() || y.is_discarded()) return "not JSON";
  std::string out;
  int said = 0;
  for (const auto& [k, v] : x.items()) {
    if (!y.contains(k)) { out += " " + k + " gone;"; continue; }
    const json& w = y[k];
    if (v == w) continue;
    if (++said > 4) break;
    if (k == "shapes" || k == "recipes") {
      out += " " + k + " " + std::to_string(v.size()) + " -> " + std::to_string(w.size());
      for (std::size_t i = 0; k == "shapes" && v.size() == w.size() && i < v.size(); ++i)
        if (v[i] != w[i]) { out += " " + lineDifference(v[i].value("brep", std::string()), w[i].value("brep", std::string())); break; }
      out += ";";
      continue;
    }
    if (v.is_array() && w.is_array() && v.size() != w.size()) { out += " " + k + ": " + std::to_string(v.size()) + " -> " + std::to_string(w.size()) + ";"; continue; }
    const json patch = json::diff(v, w);
    out += " " + k;
    for (std::size_t i = 0; i < patch.size() && i < 3; ++i) {
      const std::string path = patch[i].value("path", std::string());
      std::string to = patch[i].contains("value") ? patch[i]["value"].dump(-1, ' ', false, json::error_handler_t::replace) : "";
      if (path.size() > 5 && path.compare(path.size() - 5, 5, "/brep") == 0 && patch[i].value("op", std::string()) == "replace") {
        out += " " + path + " " + lineDifference(v.at(json::json_pointer(path)).get<std::string>(), patch[i]["value"].get<std::string>());
        continue;
      }
      out += " " + patch[i].value("op", std::string()) + " " + patch[i].value("path", std::string()) + " " + to.substr(0, 60);
    }
    out += ";";
  }
  for (const auto& [k, v] : y.items())
    if (!x.contains(k)) out += " " + k + " new;";
  return out.empty() ? " (the same JSON, other text)" : out;
}

// The saved file opened and saved again is the same but for the last digits: the kernel's text gives a rotated direction with
// 15 digits, read back and turned again (a second time nothing moves). Everything else must be the same byte for byte.
bool closeNumbers(double a, double b) { return a == b || std::abs(a - b) <= 1e-9 * std::max({1.0, std::abs(a), std::abs(b)}); }

bool sameShapeText(const std::string& a, const std::string& b) {
  const char *x = a.c_str(), *y = b.c_str();
  const auto blank = [](char c) { return c == ' ' || c == '\n' || c == '\r'; };
  for (;;) {
    while (blank(*x)) ++x;
    while (blank(*y)) ++y;
    if (!*x || !*y) return !*x && !*y;
    const char *p = x, *q = y;
    while (*p && !blank(*p)) ++p;
    while (*q && !blank(*q)) ++q;
    if (p - x != q - y || !std::equal(x, p, y)) {
      char *numberEnd = nullptr, *otherEnd = nullptr;
      const double v = std::strtod(x, &numberEnd), w = std::strtod(y, &otherEnd);
      if (numberEnd != p || otherEnd != q || !closeNumbers(v, w)) return false;
    }
    x = p;
    y = q;
  }
}

bool sameSaved(const json& a, const json& b, std::string& where) {
  if (a == b) return true;
  if (a.is_number() && b.is_number()) return closeNumbers(a.get<double>(), b.get<double>());
  if (a.is_string() && b.is_string())
    return a.get_ref<const std::string&>().find("CASCADE Topology") != std::string::npos && sameShapeText(a.get_ref<const std::string&>(), b.get_ref<const std::string&>());
  if (a.type() != b.type() || !a.is_structured() || a.size() != b.size()) return false;
  if (a.is_array()) {
    for (std::size_t i = 0; i < a.size(); ++i)
      if (!sameSaved(a[i], b[i], where)) { where = "/" + std::to_string(i) + where; return false; }
    return true;
  }
  for (const auto& [k, v] : a.items())
    if (!b.contains(k) || !sameSaved(v, b[k], where)) { where = "/" + k + where; return false; }
  return true;
}

// Words of the program's inside, not for the one who asked.
bool insideWords(const std::string& s) {
  for (const char* w : {"json.exception", "internal error", "basic_string", "map::at", "_Map_base", "vector::", "stoi", "stod", "stoul", "std::",
                        "bad_alloc", "bad optional", "bad_variant", "geometry kernel error", "Standard_", "gp_Dir()", "gp_Vec", "TopoDS", "NCollection"})
    if (s.find(w) != std::string::npos) return true;
  return false;
}
}  // namespace

std::vector<Step> readSteps(const std::string& path) {
  std::vector<Step> out;
  std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
  std::string line;
  while (std::getline(in, line)) {
    const json j = json::parse(line, nullptr, false);
    if (j.is_object() && j.contains("command")) out.push_back({j["command"].get<std::string>(), j.value("args", json::object())});
  }
  return out;
}

std::string stepLine(const Step& step) {
  return json{{"command", step.command}, {"args", step.args}}.dump(-1, ' ', false, json::error_handler_t::replace);
}

std::string findLine(const Find& f) {
  std::string what = f.what;
  std::replace(what.begin(), what.end(), '\n', ' ');
  return "FIND " + f.kind + " | " + f.command + " | step " + std::to_string(f.step) + " | " + what.substr(0, 700);
}

Run::Run(std::string folder)
    : folder_(std::move(folder)), api_(m_), server_([this](const std::string& q) { (void)api_.effectOf(q); return api_.execute(q); }, "fuzz") {
  now_ = start_ = doc::serializeDocument(m_.document());
}

Status Run::open(const std::string& path) {
  const Status read = m_.load(path, nullptr, false);
  now_ = start_ = doc::serializeDocument(m_.document());
  startUndo_ = m_.history().undoCount();
  return read;
}

void Run::found(const std::string& kind, const std::string& command, const std::string& what) { finds_.push_back({step_, kind, command, what}); }

bool Run::ask(const std::string& command, const json& args) {
  const json request = {{"jsonrpc", "2.0"}, {"id", step_}, {"method", "tools/call"}, {"params", {{"name", command}, {"arguments", args}}}};
  const auto began = std::chrono::steady_clock::now();
  const auto response = server_.handle(request.dump(-1, ' ', false, json::error_handler_t::replace));
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
  if (seconds > 60.0) found("SLOW", command, std::to_string(static_cast<int>(seconds)) + " s");
  answer_.clear();
  const json answer = response ? json::parse(*response, nullptr, false) : json();
  if (!answer.is_object()) { found("ANSWER", command, "no JSON answer"); return false; }
  if (!answer.contains("result")) {
    answer_ = answer.dump(-1, ' ', false, json::error_handler_t::replace);
    found("ANSWER", command, answer_);
    return false;
  }
  answer_ = answer["result"]["content"][0].value("text", std::string());
  const bool ok = !answer["result"].value("isError", true);
  if (!ok && insideWords(answer_)) found("WORDS", command, answer_);
  if (!ok && answer_.empty()) found("WORDS", command, "refused without a word");
  return ok;
}

void Run::readBack(const std::string& command, bool rebuilt) {
  try {
    doc::Document back;
    std::vector<std::string> warnings;
    const Status read = doc::deserializeDocument(now_, back, &warnings, rebuilt);
    if (!read) { found("SAVE", command, "cannot be opened: " + read.message()); return; }
    if (rebuilt) {
      if (!warnings.empty()) found("RECIPE", command, warnings.front());
      return;
    }
    if (const std::string again = doc::serializeDocument(back); again != now_) {
      std::string where;
      if (!sameSaved(json::parse(now_), json::parse(again), where)) found("SAVE", command, "opened, another file at " + where + ":" + difference(now_, again));
    }
  } catch (const std::exception& e) {
    found("SAVE", command, std::string("threw: ") + e.what());
  }
}

bool Run::take(const Step& step) {
  ++step_;
  json args = resolved(step.args, m_);
  if (args.is_object()) {  // files only in the run's own folder
    if (args.contains("path") && args["path"].is_string()) {
      const auto name = std::filesystem::u8path(args["path"].get<std::string>()).filename().u8string();
      args["path"] = folder_ + "/" + (name.empty() || name.size() > 80 ? std::string("out.txt") : std::string(name.begin(), name.end()));
    }
    if (args.contains("folder") && args["folder"].is_string()) args["folder"] = folder_;
  }
  auto& history = m_.history();
  const std::size_t undoBefore = history.undoCount();
  const bool redoBefore = history.canRedo();
  const long long revisionBefore = history.revision();
  const std::string before = now_;
  const bool ok = ask(step.command, args);
  const std::string answer = answer_;
  if (history.inGroup()) { found("ANSWER", step.command, "a step left open"); history.abortGroup(); }
  now_ = doc::serializeDocument(m_.document());
  accepted_ += ok;
  if (!ok) {
    if (now_ != before) found("REFUSED_CHANGED", step.command, answer.substr(0, 160) + " =>" + difference(before, now_));
    else if (history.undoCount() != undoBefore || history.canRedo() != redoBefore || history.revision() != revisionBefore)
      found("REFUSED_HISTORY", step.command, answer.substr(0, 200) + " => undo steps " + std::to_string(undoBefore) + " -> " + std::to_string(history.undoCount()));
    return false;
  }
  if (step.command == "undo" || step.command == "redo") {
    const bool back = step.command == "undo";
    if (history.undoCount() == undoBefore) return true;
    back ? m_.redo() : m_.undo();
    if (const std::string there = doc::serializeDocument(m_.document()); there != before) found(back ? "REDO" : "UNDO", step.command, difference(before, there));
    back ? m_.undo() : m_.redo();
    if (const std::string here = doc::serializeDocument(m_.document()); here != now_) found(back ? "UNDO" : "REDO", step.command, difference(now_, here));
    now_ = doc::serializeDocument(m_.document());
    return true;
  }
  if (now_ == before) {
    if (history.undoCount() != undoBefore) found("EMPTY_UNDO", step.command, "an undo step that changes nothing");
    return true;
  }
  const json request = {{"command", step.command}, {"args", args}};
  if (api_.effectOf(request.dump(-1, ' ', false, json::error_handler_t::replace)) == api::CommandApi::Effect::Read) {
    found("READ_CHANGED", step.command, difference(before, now_));
  }
  const std::size_t made = history.undoCount() > undoBefore ? history.undoCount() - undoBefore : 0;
  if (made == 0 && undoBefore < 500) {
    found("NO_UNDO", step.command, difference(before, now_));
  } else if (made > 0) {
    if (made > 1) found("MANY_UNDO", step.command, std::to_string(made) + " undo steps for one command");
    for (std::size_t i = 0; i < made; ++i) m_.undo();
    if (const std::string there = doc::serializeDocument(m_.document()); there != before) found("UNDO", step.command, difference(before, there));
    for (std::size_t i = 0; i < made; ++i) m_.redo();
    if (const std::string here = doc::serializeDocument(m_.document()); here != now_) {
      found("REDO", step.command, difference(now_, here));
      now_ = here;
    }
  }
  if (++changes_ % saveEvery_ == 0) readBack(step.command, false);
  return true;
}

void Run::finish(bool drawings) {
  ++step_;
  readBack("(end)", false);
  readBack("(end)", true);
  for (const char* c : {"list_objects", "site_info", "area_table", "list_rooms", "opening_schedule", "room_schedule", "layer_quantities", "take_off", "permit_checks",
                        "check_frame", "check_structure", "check_foundation", "check_wall_quantity", "check_beams", "column_n_values", "check_interference",
                        "fire_envelope", "ventilation_calc", "envelope_inputs", "seismic_load", "wind_load", "member_checks", "ground_stress", "roof_parts", "mep_review"}) {
    if (!ask(c, json::object())) found("CHECK", c, answer_);
  }
  if (drawings) {
    if (!ask("check_drawing_set", json::object())) found("CHECK", "check_drawing_set", answer_);
    for (const char* purpose : {"all", "construction"}) {
      const std::string place = folder_ + "/" + purpose;
      std::filesystem::create_directories(std::filesystem::u8path(place));
      if (!ask("export_drawing_set", {{"folder", place}, {"purpose", purpose}})) found("CHECK", std::string("export_drawing_set ") + purpose, answer_);
    }
  }
  if (const std::string here = doc::serializeDocument(m_.document()); here != now_) found("READ_CHANGED", "(checks)", difference(now_, here));
  auto& history = m_.history();
  std::size_t back = 0;
  if (history.undoCount() >= 500) return;  // (the first steps are no longer kept)
  while (history.undoCount() > startUndo_ && m_.undo()) ++back;
  const bool allUndone = std::none_of(finds_.begin(), finds_.end(), [](const Find& f) { return f.kind == "NO_UNDO" || f.kind == "READ_CHANGED" || f.kind == "REFUSED_CHANGED" || f.kind == "UNDO"; });
  if (const std::string there = doc::serializeDocument(m_.document()); allUndone && there != start_) found("UNDO", "(all)", difference(start_, there));
  while (back-- > 0) m_.redo();
  if (const std::string here = doc::serializeDocument(m_.document()); allUndone && here != now_) found("REDO", "(all)", difference(now_, here));
}

// --- what to do next --------------------------------------------------------------------------------------------------

Chooser::Chooser(unsigned seed, const std::vector<Step>& corpus) : random_(seed * 7919u + 13u) {
  for (const Step& s : corpus)
    if (!leftOut().count(s.command)) known_[s.command].push_back(&s);
  for (const auto& [name, list] : known_) knownNames_.push_back(name);
  doc::Modeler none;
  for (const json& c : json::parse(api::CommandApi(none).schemaJson()))
    if (!leftOut().count(c["name"].get<std::string>())) schemas_.emplace_back(c["name"].get<std::string>(), c["input_schema"]);
}

json Chooser::oddNumber(const json& was) {
  static const double values[] = {0, -1, 1, 0.5, 1e-9, 1e-4, 1e6, 1e9, 2147483647, -2147483647, 910, 100000, 3e9, 1e300, 360, 90, 0.001, -0.0};
  const double v = was.is_number() ? was.get<double>() : 910;
  switch (pick(6)) {
    case 0: return -v;
    case 1: return v * 1000;
    case 2: return v / 1000;
    case 3: return was.is_number_integer() ? json(was.get<long long>() + (pick(2) ? 1 : -1)) : json(v + 0.5);
    default: return values[pick(std::size(values))];
  }
}

json Chooser::oddValue() {
  switch (pick(10)) {
    case 0: return nullptr;
    case 1: return "";
    case 2: return "no-such-id";
    case 3: return json::array();
    case 4: return json::object();
    case 5: return pick(2) == 0;
    case 6: return "棟 <\"&'> 🏠\n2";
    case 7: return anyId();
    case 8: return std::string(300, 'x');
    default: return oddNumber(json());
  }
}

std::string Chooser::anyId() {
  static const char* const kinds[] = {"object", "wall", "wall", "slab", "roof", "room", "opening", "column", "beam", "stair", "Group", "Solid", "Face", "Curve", "Instance",
                                      "level", "material", "definition", "grid", "Guide", "Annotation"};
  return std::string("@") + kinds[pick(std::size(kinds))] + ":" + std::to_string(pick(40));
}

void Chooser::retarget(json& v) {
  std::string category;
  std::size_t index = 0;
  if (v.is_string() && symbolParts(v.get_ref<const std::string&>(), category, index)) {
    v = "@" + category + ":" + std::to_string(pick(40));
  } else if (v.is_structured()) {
    for (auto& one : v) retarget(one);
  }
}

void Chooser::spoil(json& v) {
  if (v.is_structured() && !v.empty() && pick(6) != 0) {
    auto at = v.begin();
    std::advance(at, static_cast<std::ptrdiff_t>(pick(v.size())));
    if (v.is_object() && pick(8) == 0) { v.erase(at); return; }
    if (v.is_array() && pick(10) == 0) { const json twice = *at; v.push_back(twice); return; }
    if (v.is_array() && pick(12) == 0) { v.erase(at); return; }
    spoil(*at);
    return;
  }
  if (v.is_number() && pick(4) != 0) v = oddNumber(v);
  else if (v.is_boolean() && pick(3) != 0) v = !v.get<bool>();
  else v = oddValue();
}

json Chooser::fromSchema(const json& schema, const std::string& key, int depth) {
  if (depth > 5 || !schema.is_object()) return 1;
  if (pick(16) == 0) return oddValue();
  if (schema.contains("enum") && !schema["enum"].empty()) return schema["enum"][pick(schema["enum"].size())];
  if (schema.contains("anyOf") && !schema["anyOf"].empty()) return fromSchema(schema["anyOf"][pick(schema["anyOf"].size())], key, depth + 1);
  std::string type;
  if (schema.contains("type")) {
    const json& t = schema["type"];
    if (t.is_array() && !t.empty()) type = t[pick(t.size())].get<std::string>();
    else if (t.is_string()) type = t.get<std::string>();
  }
  if (type == "number") return pick(4) == 0 ? oddNumber(json()) : json(static_cast<double>(pick(40)) * 91.0);
  if (type == "integer") return pick(4) == 0 ? oddNumber(json(1)) : json(static_cast<int>(pick(6)));
  if (type == "boolean") return pick(2) == 0;
  if (type == "string") {
    if (key == "path") return "out.sbr";
    if (key == "name" || key == "text") return "名前";
    return pick(6) == 0 ? oddValue() : json(anyId());
  }
  if (type == "array") {
    json out = json::array();
    if (key == "points" || key == "outline" || key == "polygon") return {{0, 0, 0}, {3640, 0, 0}, {3640, 2730, 0}, {0, 2730, 0}};
    if (schema.contains("items") && schema["items"].is_object() && !schema["items"].empty()) {
      for (std::size_t i = pick(4); i-- > 0;) out.push_back(fromSchema(schema["items"], key, depth + 1));
    } else {
      for (std::size_t i = pick(6) == 0 ? pick(5) : 3; i-- > 0;) out.push_back(pick(6) == 0 ? oddNumber(json()) : json(static_cast<double>(pick(8)) * 910));
    }
    return out;
  }
  if (type == "object") {
    json out = json::object();
    if (schema.contains("properties"))
      for (const auto& [k, v] : schema["properties"].items())
        if (pick(2)) out[k] = fromSchema(v, k, depth + 1);
    return out;
  }
  return pick(2) ? json(anyId()) : oddValue();
}

Step Chooser::one() {
  // The whole drawing set and all the permit's rows take tens of seconds on a house: one time in ten of theirs.
  Step out = any();
  for (int again = 0; again < 5 && (out.command.find("drawing_set") != std::string::npos || out.command == "permit_checks" || out.command == "permit_changes" ||
                                    out.command == "freeze_permit_set") && pick(10) != 0; ++again)
    out = any();
  return out;
}

Step Chooser::any() {
  if (!knownNames_.empty() && pick(100) < 82) {
    const auto& list = known_[knownNames_[pick(knownNames_.size())]];
    Step out = *list[pick(list.size())];
    if (pick(10) < 7) retarget(out.args);
    if (pick(10) < 4)
      for (std::size_t i = 1 + pick(2); i-- > 0;) spoil(out.args);
    if (!out.args.is_object() && pick(4) != 0) out.args = json::object();
    return out;
  }
  const auto& [name, schema] = schemas_[pick(schemas_.size())];
  Step out{name, json::object()};
  std::set<std::string> required;
  if (schema.contains("required"))
    for (const json& k : schema["required"]) required.insert(k.get<std::string>());
  if (schema.contains("properties"))
    for (const auto& [k, v] : schema["properties"].items())
      if (required.count(k) ? pick(25) != 0 : pick(5) < 2) out.args[k] = fromSchema(v, k, 0);
  return out;
}

Step Chooser::next() {
  const std::size_t roll = pick(100);
  if (roll < 5) return {"undo", json::object()};
  if (roll < 9) return {"redo", json::object()};
  if (roll < 14) {
    json list = json::array();
    for (std::size_t i = 2 + pick(3); i-- > 0;) {
      const Step s = one();
      list.push_back({{"command", s.command}, {"args", s.args}});
    }
    if (roll == 9) return {"preview", {{"commands", list}}};
    json args = {{"commands", list}};
    if (pick(4) == 0) args["atomic"] = false;
    return {"batch", args};
  }
  if (roll < 16) {
    static const char* const kinds[] = {"wall", "opening", "room", "slab", "roof", "column"};
    const Step s = one();
    json args = s.args;
    if (args.is_object() && args.contains("id")) args["id"] = "$id";
    return {"edit_each", {{"where", {{"attributes", {{"kind", kinds[pick(std::size(kinds))]}}}}}, {"commands", json::array({{{"command", s.command}, {"args", args}}})}}};
  }
  return one();
}
}  // namespace sbr::fuzz
