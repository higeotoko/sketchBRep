// sbr_fuzz — broken input made by machine (docs/lanes/robust1.md).
//
//   sbr_fuzz file <kind> <seed file> <first> <count> <seconds per case>
//   sbr_fuzz mcp <seed.sbr> <first> <count> <seconds per case>
//   sbr_fuzz seq <seed.sbr|empty> <first> <count> <seconds per step> <steps> <corpus.jsonl> <drawings every n-th run, 0 never>
//   sbr_fuzz replay <seed.sbr|empty> <steps.jsonl> <seconds per step> <none|remake|finish|drawings>
//
// seq and replay (docs/lanes/fuzz1.md): commands one after another (Sequence.h). Each run writes its steps to
// run_<n>.jsonl as it goes (what replay and tools/fuzz/shrink.py read) and removes it when nothing was found.
//
// Case n is always the same input (the number is the random seed), so a find is run again by its number. The case under
// way is written to stderr ("case n"); a case past its time ends the program ("HANG n"). Files are written in the
// current folder: run it in an empty one. After a file that opens (or a command that succeeds) the model must still save
// and read back with as many objects: otherwise "LOST n: why".

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <random>
#include <set>
#include <string>
#include <vector>

#ifndef _WIN32
#include <unistd.h>
#endif

#include <Standard_Failure.hxx>
#include <nlohmann/json.hpp>

#include "sbr/KernelError.h"
#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/geom/Dxf.h"
#include "sbr/geom/Jww.h"

#include "Each.h"
#include "Sequence.h"

namespace {
using json = nlohmann::json;
using Random = std::mt19937;

volatile int running = 0;

#ifndef _WIN32
void onAlarm(int) {
  char line[64];
  const int n = std::snprintf(line, sizeof line, "HANG %d\n", running);
  if (n > 0 && write(2, line, static_cast<std::size_t>(n)) < 0) _exit(97);
  std::signal(SIGABRT, SIG_DFL);
  std::abort();  // the stack where it stands, from the sanitizer or a debugger
}
#endif

void begin(int n, int seconds) {
  running = n;
  std::cerr << "case " << n << "\n" << std::flush;
#ifndef _WIN32
  std::signal(SIGALRM, onAlarm);
  alarm(static_cast<unsigned>(seconds));
#else
  (void)seconds;
#endif
}

std::size_t pick(Random& r, std::size_t n) { return n == 0 ? 0 : std::uniform_int_distribution<std::size_t>(0, n - 1)(r); }

std::string readAll(const std::string& path) {
  std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
void writeAll(const std::string& path, const std::string& bytes) {
  std::ofstream(std::filesystem::u8path(path), std::ios::binary | std::ios::trunc) << bytes;
}

double strangeNumber(Random& r) {
  static const double values[] = {0,    -0.0,  -1,         1,          2,           3,      1e-9,    1e-300, 1e300, -1e300, 1.7e308, 1e12,
                                  -1e12, 1e9,  2147483647, 2147483648., -2147483649., 4294967296., 1e19,  -1e19, 0.5,  1e6, 100000, 910};
  return values[pick(r, std::size(values))];
}
std::string strangeText(Random& r) {
  switch (pick(r, 9)) {
    case 0: return {};
    case 1: return "-1";
    case 2: return "1e999";
    case 3: return "nan";
    case 4: return "{}";
    case 5: return "\xE6\xA3\x9F \xF0\x9F\x8F\xA0";
    case 6: return std::string(2000, 'x');
    case 7: return "../x";
    default: return "[[[[";
  }
}
json strangeValue(Random& r) {
  switch (pick(r, 8)) {
    case 0: return nullptr;
    case 1: return strangeText(r);
    case 2: return json::array();
    case 3: return json::object();
    case 4: return true;
    case 5: return static_cast<long long>(strangeNumber(r) > 1e18 ? 4611686018427387904LL : -7);
    default: return strangeNumber(r);
  }
}

// --- broken bytes --------------------------------------------------------------------

std::string breakBytes(std::string s, Random& r) {
  const int times = 1 + static_cast<int>(pick(r, 4));
  for (int i = 0; i < times && !s.empty(); ++i) {
    const std::size_t at = pick(r, s.size());
    switch (pick(r, 9)) {
      case 0: s.resize(at); break;                                             // cut off
      case 1: s[at] = static_cast<char>(pick(r, 256)); break;                  // one byte
      case 2: s.erase(at, 1 + pick(r, 64)); break;                             // a hole
      case 3: s.insert(at, s.substr(pick(r, s.size()), 1 + pick(r, 200))); break;  // a part twice
      case 4: for (std::size_t k = at; k < std::min(s.size(), at + 4); ++k) s[k] = '\xFF'; break;
      case 5: for (std::size_t k = at; k < std::min(s.size(), at + 8); ++k) s[k] = '\0'; break;
      case 6: {  // a double / whole number in place (binary files)
        const double v = pick(r, 3) == 0 ? std::numeric_limits<double>::quiet_NaN() : strangeNumber(r);
        if (at + 8 <= s.size()) std::memcpy(&s[at], &v, 8);
        break;
      }
      default: {  // a number in the text made another
        std::size_t a = s.find_first_of("0123456789", at);
        if (a == std::string::npos) break;
        std::size_t b = s.find_first_not_of("0123456789.eE+-", a);
        if (b == std::string::npos) b = s.size();
        char number[64];
        const double v = strangeNumber(r);
        if (pick(r, 6) == 0) std::snprintf(number, sizeof number, "nan");
        else if (pick(r, 2) == 0 && std::abs(v) < 1e18) std::snprintf(number, sizeof number, "%lld", static_cast<long long>(v));
        else std::snprintf(number, sizeof number, "%.17g", v);
        s.replace(a, b - a, number);
      }
    }
  }
  return s;
}

// --- a broken project file: the JSON stays JSON, one of its values does not stay what it was ------------------------

json* place(json& root, Random& r, json** parentOut, std::string* keyOut) {
  json* at = &root;
  *parentOut = nullptr;
  for (int depth = 0; depth < 40; ++depth) {
    if ((!at->is_object() && !at->is_array()) || at->empty()) return at;
    if (depth > 1 && pick(r, 7) == 0) return at;
    *parentOut = at;
    auto it = at->begin();
    std::advance(it, static_cast<std::ptrdiff_t>(pick(r, at->size())));
    *keyOut = at->is_object() ? it.key() : std::string();
    at = &*it;
  }
  return at;
}

std::string breakProject(const json& seed, Random& r) {
  json root = seed;
  const int times = 1 + static_cast<int>(pick(r, 3));
  for (int i = 0; i < times; ++i) {
    json* parent = nullptr;
    std::string key;
    json* at = place(root, r, &parent, &key);
    if (!parent) continue;
    switch (pick(r, 8)) {
      case 0: if (parent->is_object()) parent->erase(key); break;
      case 1: { const json copy = *at; if (parent->is_array()) parent->push_back(copy); else (*parent)[key + "2"] = copy; break; }
      case 2: {  // another part of the file in its place
        json *otherParent = nullptr; std::string otherKey;
        const json other = *place(root, r, &otherParent, &otherKey);
        if (other.dump().size() < 100000) *at = other;
        break;
      }
      case 3:
        if (at->is_string()) { *at = breakBytes(at->get<std::string>(), r); break; }
        [[fallthrough]];
      default: *at = at->is_number() ? json(strangeNumber(r)) : strangeValue(r);
    }
  }
  // References: a parent, a host, a shared recipe or a definition pointing to another one (loops among them).
  if (pick(r, 3) == 0 && root.contains("objects") && root["objects"].is_array() && root["objects"].size() > 1) {
    json& objects = root["objects"];
    json& a = objects[pick(r, objects.size())];
    json& b = objects[pick(r, objects.size())];
    if (a.is_object() && b.is_object() && a.contains("id") && b.contains("id")) switch (pick(r, 4)) {
      case 0: a["parent"] = b["id"]; b["parent"] = a["id"]; break;
      case 1: a["parent"] = a["id"]; break;
      case 2: a["id"] = b["id"]; break;
      default: a["follow"] = {{"host", b["id"]}, {"offset", {1,0,0,0, 0,1,0,0, 0,0,1,0}}};
               b["follow"] = {{"host", a["id"]}, {"offset", {1,0,0,0, 0,1,0,0, 0,0,1,0}}};
    }
  }
  if (pick(r, 4) == 0 && root.contains("recipes") && root["recipes"].is_array() && !root["recipes"].empty()) {
    const std::size_t n = root["recipes"].size();
    root["recipes"][pick(r, n)] = {{"base", {{"type", "boolean"}, {"kind", "Union"}, {"operands", {{{"name", ""}, {"ref", pick(r, n)},
        {"placement", {1,0,0,0, 0,1,0,0, 0,0,1,0}}}}}}}, {"modifiers", json::array()}};
  }
  return root.dump(1, ' ', false, json::error_handler_t::replace);
}

// --- what must still be true of a model ------------------------------------------------

void mustSave(const sbr::doc::Modeler& m, int n, const std::string& what) {
  const std::string path = "again.sbr";
  std::string why;
  try {
    const auto saved = sbr::doc::saveDocument(m.document(), path);
    if (!saved) why = "cannot be saved: " + saved.message();
    sbr::doc::Document back;
    if (why.empty()) {
      const auto read = sbr::doc::loadDocument(back, path, nullptr, false);
      if (!read) why = "saved, cannot be opened: " + read.message();
      else if (back.objects().size() != m.document().objects().size()) why = "objects lost";
    }
  } catch (const std::exception& e) {
    why = std::string("the save threw: ") + e.what();
  } catch (const Standard_Failure& e) {
    why = "the save threw (kernel): " + sbr::kernelMessage(e);
  }
  if (!why.empty()) std::cerr << "LOST " << n << ": " << what << ": " << why.substr(0, 300) << "\n";
}

void look(sbr::doc::Modeler& m) {
  const auto& d = m.document();
  for (const auto& o : d.objects()) {
    (void)d.subtree(o.id);
    (void)d.displayColor(o);
    (void)d.isVisible(o.id);
    (void)d.rootOf(o.id);
    try { (void)d.worldBounds(o); } catch (const Standard_Failure&) {}
  }
  sbr::api::CommandApi::Options options;
  sbr::api::CommandApi api(m, options);
  for (const char* c : {"list_objects", "list_materials", "list_tags", "site_info", "get_levels", "drawing_choices", "check_frame", "take_off", "area_table", "list_rooms"})
    (void)api.execute(json{{"command", c}}.dump());
}

int fuzzFiles(const std::string& kind, const std::string& seedPath, int first, int count, int seconds) {
  const std::string seed = readAll(seedPath);
  json parsed;
  if (kind == "sbr") parsed = json::parse(seed);
  const std::string path = "broken." + kind;
  int opened = 0;
  for (int n = first; n < first + count; ++n) {
    Random r(static_cast<unsigned>(n) * 7919u + 13u);
    writeAll(path, kind == "sbr" && n % 5 != 0 ? breakProject(parsed, r) : breakBytes(seed, r));
    begin(n, seconds);
    sbr::doc::Modeler m;
    sbr::api::CommandApi api(m);
    if (kind == "sbr") {
      std::vector<std::string> warnings;
      bool ok = false;
      ok = m.load(path, &warnings, n % 2 == 0).ok();
      if (!ok) continue;
      look(m);
    } else {
      if (kind == "stp") {  // as the app's File menu (and import_step)
        if (!m.importStep(path).ok()) continue;
        ++opened;
        mustSave(m, n, kind);
        continue;
      }
      const std::string command = kind == "brp" ? "import_brep" : kind == "igs" ? "import_iges" : "import_" + kind;
      json args = {{"path", path}};
      if (kind == "dxf" || kind == "jww" || kind == "3dm") args["allow_partial"] = true;
      if ((kind == "dxf" || kind == "jww") && n % 2) args["group_by_layer"] = true;
      const json answer = json::parse(api.execute(json{{"command", command}, {"args", args}}.dump()));
      if (!answer.value("ok", false)) continue;
      if (m.document().objects().empty()) std::cerr << "LOST " << n << ": said ok, nothing imported\n";
    }
    ++opened;
    mustSave(m, n, kind);
  }
  std::cerr << "done; opened " << opened << " of " << count << "\n";
  return 0;
}

// --- command arguments ------------------------------------------------------------------

json valueFor(const json& schema, const std::string& key, Random& r, const std::vector<std::string>& ids, int depth) {
  if (depth > 5) return 1;
  if (pick(r, 14) == 0) return strangeValue(r);
  if (schema.contains("enum") && schema["enum"].is_array() && !schema["enum"].empty()) return schema["enum"][pick(r, schema["enum"].size())];
  if (schema.contains("anyOf") && schema["anyOf"].is_array() && !schema["anyOf"].empty()) return valueFor(schema["anyOf"][pick(r, schema["anyOf"].size())], key, r, ids, depth + 1);
  std::string type;
  if (schema.contains("type")) type = schema["type"].is_array() && !schema["type"].empty() ? schema["type"][pick(r, schema["type"].size())].get<std::string>() : schema["type"].is_string() ? schema["type"].get<std::string>() : "";
  if (type == "number" || type == "integer") return pick(r, 3) == 0 ? json(strangeNumber(r)) : type == "integer" ? json(static_cast<int>(pick(r, 6))) : json(static_cast<double>(pick(r, 40)) * 91.0);
  if (type == "boolean") return pick(r, 2) == 0;
  if (type == "string") {
    const bool id = !ids.empty() && (key == "id" || key == "ids" || key == "host" || key.find("id") != std::string::npos || pick(r, 3) == 0);
    if (key == "path") return "out." + std::string(pick(r, 2) ? "sbr" : "txt");
    if (id) return ids[pick(r, ids.size())];
    return strangeText(r);
  }
  if (type == "array") {
    json out = json::array();
    if (schema.contains("items") && schema["items"].is_object() && !schema["items"].empty()) {
      for (std::size_t i = pick(r, 4); i-- > 0;) out.push_back(valueFor(schema["items"], key, r, ids, depth + 1));
    } else if (key == "points" || key == "outline" || key == "holes") {
      const double w = pick(r, 4) == 0 ? strangeNumber(r) : 3640;
      out = {{0, 0, 0}, {w, 0, 0}, {w, 2730, 0}, {0, 2730, 0}};
    } else {
      for (std::size_t i = pick(r, 6) == 0 ? pick(r, 5) : 3; i-- > 0;) out.push_back(pick(r, 4) == 0 ? strangeNumber(r) : static_cast<double>(pick(r, 5)) * 910);
    }
    return out;
  }
  if (type == "object") {
    json out = json::object();
    if (schema.contains("properties")) for (const auto& [k, v] : schema["properties"].items()) if (pick(r, 2)) out[k] = valueFor(v, k, r, ids, depth + 1);
    return out;
  }
  return strangeValue(r);
}

int fuzzCommands(const std::string& seedPath, int first, int count, int seconds) {
  sbr::doc::Modeler base;
  if (const auto s = base.load(seedPath); !s) { std::cerr << s.message() << "\n"; return 1; }
  std::vector<std::string> ids;
  for (const auto& o : base.document().objects()) ids.push_back(o.id);
  json commands = json::array();
  {
    sbr::api::CommandApi api(base);
    // Not here: what reads a file of its own (the file cases do) and what replaces the model.
    static const std::set<std::string> left = {"open", "describe", "new_document"};
    for (const json& c : json::parse(api.schemaJson())) if (!left.count(c["name"].get<std::string>())) commands.push_back(c);
  }
  int ok = 0;
  for (int n = first; n < first + count; ++n) {
    Random r(static_cast<unsigned>(n) * 104729u + 7u);
    const json& c = commands[static_cast<std::size_t>(n) % commands.size()];
    const std::string name = c["name"];
    json args = json::object();
    const json& schema = c["input_schema"];
    std::set<std::string> required;
    if (schema.contains("required")) for (const json& k : schema["required"]) required.insert(k.get<std::string>());
    if (schema.contains("properties"))
      for (const auto& [k, v] : schema["properties"].items())
        if (required.count(k) ? pick(r, 25) != 0 : pick(r, 5) < 2) args[k] = valueFor(v, k, r, ids, 0);
    json request = {{"jsonrpc", "2.0"}, {"id", n}, {"method", "tools/call"}, {"params", {{"name", name}, {"arguments", args}}}};
    std::string message = request.dump(-1, ' ', false, json::error_handler_t::replace);
    if (n % 11 == 0) message = breakBytes(message, r);
    sbr::doc::Modeler m;
    m.copyFrom(base);
    begin(n, seconds);
    std::cerr << "  " << message.substr(0, 1500) << "\n" << std::flush;
    sbr::api::CommandApi api(m);
    sbr::api::McpServer server([&api](const std::string& q) { (void)api.effectOf(q); return api.execute(q); }, "fuzz");
    const auto response = server.handle(message);
    if (!response) continue;
    const json answer = json::parse(*response, nullptr, false);
    if (answer.is_discarded()) std::cerr << "LOST " << n << ": the answer is not JSON\n";
    if (answer.is_object() && answer.contains("result") && answer["result"].value("isError", true) == false) {
      ++ok;
      mustSave(m, n, name);
      m.undo();
      if (m.document().objects().size() != ids.size()) std::cerr << "LOST " << n << ": " << name << ": objects differ after undo\n";
    } else if (m.document().objects().size() != ids.size()) {
      std::cerr << "LOST " << n << ": " << name << ": failed, but the objects changed\n";
    }
  }
  std::cerr << "done; ok " << ok << " of " << count << "\n";
  return 0;
}

// --- commands one after another (docs/lanes/fuzz1.md) -----------------------------------

// Second round: SBR_FUZZ_WATCH=1 looks at more after each step (Watch.h), SBR_FUZZ_CLI=<sbr_cli> opens the end in another process.
bool watched() { return std::getenv("SBR_FUZZ_WATCH") != nullptr; }
std::string cliPath() { const char* at = std::getenv("SBR_FUZZ_CLI"); return at ? at : ""; }

int fuzzSequences(const std::string& seedPath, int first, int count, int seconds, int steps, const std::string& corpusPath, int drawingsEvery) {
  const auto corpus = sbr::fuzz::readSteps(corpusPath);
  if (corpus.empty()) { std::cerr << "no corpus\n"; return 1; }
  int commandsRun = 0, accepted = 0;
  for (int n = first; n < first + count; ++n) {
    begin(n, seconds * 4);
    const std::string folder = "files";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directory(folder);
    sbr::fuzz::Run run(std::filesystem::absolute(folder).u8string());
    if (seedPath != "empty") {
      if (const auto read = run.open(seedPath); !read) { std::cerr << read.message() << "\n"; return 1; }
      run.setSaveEvery(5);
    }
    sbr::fuzz::Chooser chooser(static_cast<unsigned>(n), corpus);
    if (watched()) {  // each run about one part of the house (the number says which), one in seven about anything
      static const std::vector<std::vector<std::string>> parts = {
          {},
          {"frame", "foundation", "column", "bearing", "brace", "beam", "timber", "joint", "member", "floor_post", "structur", "pile", "earth_floor"},
          {"opening", "wall", "sash", "fitting", "canopy", "baywindow", "bay_window", "joinery"},
          {"roof", "eave", "gable", "canopy", "skylight", "ceiling", "rafter", "attic", "balcony", "porch"},
          {"site", "road", "ground", "height", "zone", "shadow", "drain", "district", "fence", "exterior", "level"},
          {"room", "stair", "slab", "device", "fixture", "pipe", "ventilation", "light", "circuit", "furniture", "equipment", "envelope", "insulation"},
          {"move", "copy", "rotate", "mirror", "scale", "component", "group", "definition", "delete", "material", "tag", "attribute", "visible", "locked", "level", "grid", "stretch"}};
      chooser.setFocus(parts[static_cast<std::size_t>(n) % parts.size()]);
      run.setWatch(true, cliPath());
    }
    const std::string log = "run_" + std::to_string(n) + ".jsonl";
    std::ofstream out(log, std::ios::binary | std::ios::trunc);
    for (int i = 0; i < steps; ++i) {
      const auto step = chooser.next();
      out << sbr::fuzz::stepLine(step) << "\n" << std::flush;
#ifndef _WIN32
      alarm(static_cast<unsigned>(seconds));
#endif
      run.take(step);
      ++commandsRun;
    }
    out.close();
#ifndef _WIN32
    alarm(static_cast<unsigned>(seconds * 10));
#endif
    run.finish(drawingsEvery > 0 && n % drawingsEvery == 0);
    accepted += run.accepted();
    for (const auto& f : run.finds()) std::cerr << sbr::fuzz::findLine(f) << "\n";
    if (run.finds().empty()) std::filesystem::remove(log);
    std::cerr << "ran " << steps << " accepted " << run.accepted() << "\n" << std::flush;
  }
  std::cerr << "done; " << commandsRun << " commands, " << accepted << " accepted\n";
  return 0;
}

int replay(const std::string& seedPath, const std::string& stepsPath, int seconds, const std::string& end) {
  const std::string folder = "files";
  std::filesystem::create_directories(folder);
  sbr::fuzz::Run run(std::filesystem::absolute(folder).u8string());
  if (seedPath != "empty")
    if (const auto read = run.open(seedPath); !read) { std::cerr << read.message() << "\n"; return 1; }
  run.setWatch(watched(), cliPath());
  const bool say = std::getenv("SBR_FUZZ_SAY") != nullptr;  // every step and its answer
  int n = 0;
  for (const auto& step : sbr::fuzz::readSteps(stepsPath)) {
    begin(++n, seconds);
    const bool ok = run.take(step);
    if (say) std::cerr << (ok ? "  ok " : "  -- ") << sbr::fuzz::stepLine(step).substr(0, 400) << "\n     " << run.lastAnswer().substr(0, 400) << "\n";
  }
  begin(++n, seconds * 10);
  if (end == "remake") run.makeAgain();
  else if (end != "none") run.finish(end == "drawings");
  for (const auto& f : run.finds()) std::cerr << sbr::fuzz::findLine(f) << "\n";
  std::cerr << "done; " << run.accepted() << " accepted\n";
  return 0;
}
}  // namespace

int main(int argc, char** argv) {
  // docs/lanes/importfuzz1.md: a right file broken in one place, each in a process of its own (Each.h).
  if (argc == 3 && std::string(argv[1]) == "seeds") return sbr::fuzz::makeSeeds(argv[2]);
  if (argc == 9 && std::string(argv[1]) == "each")
    return sbr::fuzz::fuzzEach(argv[2], argv[3], std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]), std::atoi(argv[7]), argv[8]);
  if (argc == 6 && std::string(argv[1]) == "one") return sbr::fuzz::readOne(argv[2], argv[3], std::atoi(argv[4]), std::atoi(argv[5]));
  if (argc == 9 && std::string(argv[1]) == "seq")
    return fuzzSequences(argv[2], std::atoi(argv[3]), std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]), argv[7], std::atoi(argv[8]));
  if (argc == 6 && std::string(argv[1]) == "replay") return replay(argv[2], argv[3], std::atoi(argv[4]), argv[5]);
  if (argc == 7 && std::string(argv[1]) == "file")
    return fuzzFiles(argv[2], argv[3], std::atoi(argv[4]), std::atoi(argv[5]), std::atoi(argv[6]));
  if (argc == 6 && std::string(argv[1]) == "mcp")
    return fuzzCommands(argv[2], std::atoi(argv[3]), std::atoi(argv[4]), std::atoi(argv[5]));
  std::cerr << "usage: sbr_fuzz file <sbr|dxf|jww|dae|brp|stp|igs|3dm> <seed file> <first> <count> <seconds per case>\n"
               "       sbr_fuzz mcp <seed.sbr> <first> <count> <seconds per case>\n"
               "       sbr_fuzz seq <seed.sbr|empty> <first> <count> <seconds per step> <steps> <corpus.jsonl> <drawings every n-th run>\n"
               "       sbr_fuzz seeds <folder>\n"
               "       sbr_fuzz each <sbr|dxf|jww|dae|brp|stp|igs|3dm|image|wall|fixture|sash|mcp> <seed file> <first> <count> <seconds> <MB> <out.jsonl>\n"
               "       sbr_fuzz one <kind> <file> <seconds> <MB>\n"
               "       sbr_fuzz replay <seed.sbr|empty> <steps.jsonl> <seconds per step> <none|remake|finish|drawings>\n";
  return 2;
}
