#include "Each.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <random>
#include <set>
#include <sstream>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <Bnd_Box.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <nlohmann/json.hpp>
#ifdef SBR_FUZZ_QT
#include <QByteArray>
#include <QImage>
#endif

#include "sbr/ConstructionWall.h"
#include "sbr/KernelError.h"
#include "sbr/api/CommandApi.h"
#include "sbr/api/McpServer.h"
#include "sbr/doc/Fixtures.h"
#include "sbr/doc/Modeler.h"
#include "sbr/doc/NativeFormat.h"
#include "sbr/doc/SashCatalog.h"
#include "sbr/geom/Measure.h"

namespace sbr::fuzz {
namespace {
namespace fs = std::filesystem;
using json = nlohmann::json;
using Random = std::mt19937;

std::size_t pick(Random& r, std::size_t n) { return n == 0 ? 0 : std::uniform_int_distribution<std::size_t>(0, n - 1)(r); }

std::string bytesOf(const std::string& path) {
  std::ifstream in(fs::u8path(path), std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
void put(const std::string& path, const std::string& bytes) {
  std::ofstream(fs::u8path(path), std::ios::binary | std::ios::trunc) << bytes;
}

// --- one place broken --------------------------------------------------------------------------------------------------

const char* const kNumbers[] = {"0", "-1", "1", "2", "3", "255", "65535", "65536", "1000000", "2147483647", "2147483648", "-2147483649",
                                "4294967295", "4294967296", "10000000000000000000", "1e300", "-1e300", "1e-300", "1e12", "nan", "inf", "1e999",
                                "0.5", "", "x", "--5", "1.5.5", "0x10", "1,5"};
const double kDoubles[] = {0, -1, 1, 1e-300, 1e300, -1e300, 1e12, 1e9, 4294967296.0, 1e19, 0.5};
const std::uint32_t kWholes[] = {0, 1, 2, 3, 255, 65535, 65536, 1000000, 0x7FFFFFFF, 0x80000000u, 0xFFFFFFFFu, 0xFFFFFFFEu};

// The places of a text: its numbers and its words, as [from, to).
std::vector<std::pair<std::size_t, std::size_t>> tokens(const std::string& s, std::size_t from, std::size_t to, bool numbersOnly) {
  std::vector<std::pair<std::size_t, std::size_t>> out;
  const auto letter = [&](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '+' || c == '_'; };
  for (std::size_t i = from; i < to;) {
    if (!letter(s[i])) { ++i; continue; }
    std::size_t e = i;
    while (e < to && letter(s[e])) ++e;
    const bool number = std::isdigit(static_cast<unsigned char>(s[i])) || s[i] == '-' || s[i] == '+' || s[i] == '.';
    if (number || !numbersOnly) out.emplace_back(i, e);
    i = e;
  }
  return out;
}

std::string breakText(std::string s, Random& r, std::string& how, std::size_t from = 0, std::size_t to = std::string::npos) {
  to = std::min(to, s.size());
  const auto all = tokens(s, from, to, pick(r, 4) != 0);
  if (all.empty()) return how = "nothing", s;
  const auto [a, b] = all[pick(r, all.size())];
  const std::string was = s.substr(a, std::min<std::size_t>(b - a, 40));
  const auto said = [&](const std::string& what) { how = "at " + std::to_string(a) + " '" + was + "' " + what; };
  const auto lineAt = [&](std::size_t at) {
    const std::size_t begin = at == 0 ? 0 : s.rfind('\n', at - 1) == std::string::npos ? 0 : s.rfind('\n', at - 1) + 1;
    const std::size_t end = s.find('\n', at);
    return std::make_pair(begin, end == std::string::npos ? s.size() : end + 1);
  };
  switch (pick(r, 12)) {
    case 0: s.erase(a, b - a); said("gone"); break;
    case 1: s.insert(b, " " + s.substr(a, b - a)); said("twice"); break;
    case 2: {  // another of the file's own in its place
      const auto [c, d] = all[pick(r, all.size())];
      const std::string other = s.substr(c, d - c);
      s.replace(a, b - a, other);
      said("-> '" + other.substr(0, 40) + "' (from " + std::to_string(c) + ")");
      break;
    }
    case 3: { const auto [c, d] = lineAt(a); s.erase(c, d - c); said("its line gone"); break; }
    case 4: { const auto [c, d] = lineAt(a); s.insert(d, s.substr(c, d - c)); said("its line twice"); break; }
    case 5: s.resize(a); said("cut off here"); break;
    case 6: { const std::size_t k = a + pick(r, b - a); s[k] = static_cast<char>(s[k] ^ (1 << pick(r, 8))); said("one bit"); break; }
    case 7: for (std::size_t k = a; k < std::min(s.size(), a + 512); ++k) s[k] = '\0'; said("512 zero bytes"); break;
    default: {
      const std::string v = kNumbers[pick(r, std::size(kNumbers))];
      s.replace(a, b - a, v);
      said("-> '" + v + "'");
    }
  }
  return s;
}

std::string breakBinary(std::string s, Random& r, std::string& how, std::size_t from) {
  if (s.size() <= from) return how = "nothing", s;
  const std::size_t at = from + pick(r, s.size() - from);
  const auto said = [&](const std::string& what) { how = "at " + std::to_string(at) + " " + what; };
  switch (pick(r, 10)) {
    case 0: s.resize(at); said("cut off"); break;
    case 1: s[at] = static_cast<char>(s[at] ^ (1 << pick(r, 8))); said("one bit"); break;
    case 2: { const std::size_t n = 1 + pick(r, 64); s.erase(at, n); said(std::to_string(n) + " bytes gone"); break; }
    case 3: { const std::size_t n = 1 + pick(r, 64); s.insert(at, s.substr(at, n)); said(std::to_string(n) + " bytes twice"); break; }
    case 4: for (std::size_t k = at; k < std::min(s.size(), at + 512); ++k) s[k] = '\0'; said("512 zero bytes"); break;
    case 5: {
      const double v = pick(r, 6) == 0 ? std::numeric_limits<double>::quiet_NaN() : kDoubles[pick(r, std::size(kDoubles))];
      if (at + 8 <= s.size()) std::memcpy(&s[at], &v, 8);
      said("double " + std::to_string(v).substr(0, 40));
      break;
    }
    case 6: case 7: { const auto v = kWholes[pick(r, std::size(kWholes))]; if (at + 4 <= s.size()) std::memcpy(&s[at], &v, 4); said("u32 " + std::to_string(v)); break; }
    case 8: { const auto v = static_cast<std::uint16_t>(kWholes[pick(r, std::size(kWholes))]); if (at + 2 <= s.size()) std::memcpy(&s[at], &v, 2); said("u16 " + std::to_string(v)); break; }
    default: s[at] = static_cast<char>(pick(r, 256)); said("one byte");
  }
  return s;
}

// A place in a JSON value: every value as likely, not every branch (the big lists would be reached seldom).
void places(json& j, std::vector<json*>& out) {
  if (j.is_structured())
    for (json& c : j) out.push_back(&c), places(c, out);
}
std::string breakJson(const json& seed, Random& r, std::string& how) {
  json root = seed;
  std::vector<json*> all;
  places(root, all);
  if (all.empty()) return how = "nothing", root.dump();
  json& at = *all[pick(r, all.size())];
  const std::string was = at.dump(-1, ' ', false, json::error_handler_t::replace).substr(0, 60);
  std::string what;
  if (at.is_string() && at.get_ref<const std::string&>().size() > 200) {  // a shape's text
    std::string inside;
    at = breakText(at.get<std::string>(), r, inside);
    what = "text " + inside;
  } else {
    switch (pick(r, 6)) {
      case 0: at = nullptr; break;
      case 1: { const json copy = *all[pick(r, all.size())]; at = copy.dump().size() < 100000 ? copy : json(7); break; }
      case 2: at = json::array(); break;
      case 3: at = at.is_string() ? json("") : json("x"); break;
      case 4: if (at.is_number()) { at = static_cast<std::int64_t>(kWholes[pick(r, std::size(kWholes))]); break; } [[fallthrough]];
      default: at = at.is_number() ? json(kDoubles[pick(r, std::size(kDoubles))]) : at.is_boolean() ? json(!at.get<bool>()) : json(-1);
    }
    what = "-> " + at.dump(-1, ' ', false, json::error_handler_t::replace).substr(0, 60);
  }
  how = was + " " + what;
  return root.dump(1, ' ', false, json::error_handler_t::replace);
}

// Long and deep requests, and right ones broken.
std::string brokenMessage(const std::vector<std::string>& right, int n, Random& r, std::string& how) {
  const auto call = [](const std::string& name, const std::string& args) {
    return R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":")" + name + R"(","arguments":)" + args + "}}";
  };
  if (n % 10 != 0) return breakText(right[pick(r, right.size())], r, how);
  const std::size_t deep = std::size_t{1} << (4 + pick(r, 17));
  how = "depth or length " + std::to_string(deep);
  const auto nested = [&](const std::string& open, const std::string& close, const std::string& inside) {
    std::string s;
    for (std::size_t i = 0; i < deep; ++i) s += open;
    s += inside;
    for (std::size_t i = 0; i < deep; ++i) s += close;
    return s;
  };
  switch (pick(r, 8)) {
    case 0: return how += " arrays", call("create_box", nested("[", "]", "1"));
    case 1: return how += " objects", call("create_box", nested("{\"a\":", "}", "1"));
    case 2: return how += " open only", std::string(deep, '[');
    case 3: return how += " batches", call("batch", nested(R"({"commands":[{"command":"batch","args":)", "}]}", "{}"));
    case 4: return how += " name", call("create_rectangle", R"({"origin":[0,0,0],"width":1000,"height":1000,"name":")" + std::string(deep * 4, 'x') + "\"}");
    case 5: return how += " points", [&] { std::string p; for (std::size_t i = 0; i < deep / 16 + 3; ++i) p += (i ? ",[" : "[") + std::to_string(i % 911) + "," + std::to_string(i) + ",0]"; return call("create_polygon", "{\"points\":[" + p + "]}"); }();
    case 6: return how += " steps", [&] { std::string p; for (std::size_t i = 0; i < deep / 64 + 1; ++i) p += std::string(i ? "," : "") + R"({"command":"list_objects","args":{}})"; return call("batch", "{\"commands\":[" + p + "]}"); }();
    default: return how += " ids", [&] { std::string p; for (std::size_t i = 0; i < deep; ++i) p += std::string(i ? "," : "") + "\"none\""; return call("delete", "{\"ids\":[" + p + "]}"); }();
  }
}

// --- read, as the app and the commands read it ---------------------------------------------------------------------------

// What is there: counted and measured.
json measureOf(const doc::Document& d, const std::set<std::string>& before) {
  std::int64_t objects = 0, faces = 0, edges = 0, corners = 0;
  double size = 0, length = 0;
  Bnd_Box all;
  for (const auto& o : d.objects()) {
    if (before.count(o.id)) continue;
    ++objects;
    if (o.shape.IsNull()) continue;
    TopTools_IndexedMapOfShape f, e, v;
    TopExp::MapShapes(o.shape, TopAbs_FACE, f);
    TopExp::MapShapes(o.shape, TopAbs_EDGE, e);
    TopExp::MapShapes(o.shape, TopAbs_VERTEX, v);
    faces += f.Extent(), edges += e.Extent(), corners += v.Extent();
    try {
      const Bnd_Box b = d.worldBounds(o);
      if (b.IsVoid()) continue;
      all.Add(b);
      size += std::sqrt(b.SquareExtent());
      length += b.CornerMin().X() + 2 * b.CornerMin().Y() + 3 * b.CornerMin().Z();
    } catch (const Standard_Failure&) {
    }
  }
  return {{"objects", objects}, {"faces", faces}, {"edges", edges}, {"corners", corners}, {"size", size}, {"place", length}};
}

const std::string kHome = "home_";  // the work that is open: it must stay

// What is said in the answer beside the plain counts.
json wordsOf(json answer) {
  if (!answer.is_object()) return answer;
  for (const char* k : {"ids", "id", "objects", "summary", "width", "height"}) answer.erase(k);
  if (answer.contains("report") && answer["report"].is_object())
    for (const char* k : {"imported", "parts", "solids", "faces", "lines", "objects", "summary"}) answer["report"].erase(k);
  return answer;
}

json readAs(const std::string& kind, const std::string& path) {
  json out;
  if (kind == "wall") {
    try {
      out["measure"] = json::parse(construction::normalizeWallInputs(json{{"table_snapshot", json::parse(bytesOf(path))}}.dump()));
      out["ok"] = true;
    } catch (const std::exception& e) {
      out["ok"] = false, out["why"] = e.what();
    }
    return out;
  }
  if (kind == "fixture" || kind == "sash") {  // a catalogue file beside the program: read when it is first asked for
    const fs::path folder = fs::absolute(fs::u8path(path)).parent_path() / "catalogue";
    fs::create_directories(folder);
    fs::copy_file(fs::u8path(path), folder / "a.json", fs::copy_options::overwrite_existing);
#ifndef _WIN32
    setenv(kind == "sash" ? "SBR_SASH_DIR" : "SBR_FIXTURE_DIR", folder.c_str(), 1);
#endif
    const std::size_t n = kind == "sash" ? doc::sashCatalog().size() : doc::fixtureCatalog().size();
    return {{"ok", n > 0}, {"measure", {{"families", n}}}, {"why", n > 0 ? "" : "no family"}};
  }
  doc::Modeler m;
  const auto home = m.createRectangle(geom::SketchPlane::ground(), 910, 1820, "home");
  if (!home || !m.extrude(*home, 2700)) return {{"ok", false}, {"why", "no home"}};
  std::set<std::string> before;
  for (const auto& o : m.document().objects()) before.insert(o.id);
  const std::string was = doc::serializeDocument(m.document());
  api::CommandApi api(m);
  json answer;
  if (kind == "mcp") {
    api::McpServer server([&api](const std::string& q) { (void)api.effectOf(q); return api.execute(q); }, "fuzz");
    const auto said = server.handle(bytesOf(path));
    answer = said ? json::parse(*said, nullptr, false) : json{{"result", {{"isError", false}}}};
    if (answer.is_discarded()) return {{"ok", false}, {"why", "the answer is not JSON"}, {"lost", "the answer is not JSON"}};
    const bool ok = answer.contains("result") && !(answer["result"].is_object() && answer["result"].value("isError", false));
    answer = {{"ok", ok}, {"result", json::object()}, {"error", answer.dump().substr(0, 300)}};
  } else {
    static const std::map<std::string, std::string> commands = {
        {"sbr", "open"}, {"brp", "import_brep"}, {"stp", "import_step"}, {"igs", "import_iges"}, {"image", "add_image_underlay"}};
    const auto c = commands.find(kind);
    json args = {{"path", path}};
    if (kind == "sbr") args["discard"] = true;
    if (kind == "dxf" || kind == "jww" || kind == "3dm") args["allow_partial"] = true;  // as a person who says yes
    answer = json::parse(api.execute(json{{"command", c == commands.end() ? "import_" + kind : c->second}, {"args", args}}.dump()));
  }
  out["ok"] = answer.value("ok", false);
  if (!out["ok"]) {
    out["why"] = answer.value("error", std::string()).substr(0, 400);
    if (doc::serializeDocument(m.document()) != was) out["lost"] = "refused, but the work that was open changed";
    return out;
  }
  if (kind == "sbr") before.clear();
  out["words"] = wordsOf(answer.value("result", json::object()));
  out["measure"] = measureOf(m.document(), before);
  for (const auto& id : before)
    if (!m.document().find(id) && kind != "mcp") out["lost"] = "the work that was open is gone";
#ifdef SBR_FUZZ_QT
  if (kind == "image") {  // the screen draws it each time
    const std::string bytes = bytesOf(path);
    out["measure"]["shown"] = !QImage::fromData(reinterpret_cast<const uchar*>(bytes.data()), static_cast<int>(bytes.size())).isNull();
  }
#endif
  // It must save, and read back whole.
  try {
    const auto saved = doc::saveDocument(m.document(), "again.sbr");
    doc::Document back;
    if (!saved) out["lost"] = "cannot be saved: " + saved.message();
    else if (const auto read = doc::loadDocument(back, "again.sbr", nullptr, false); !read) out["lost"] = "saved, cannot be opened: " + read.message();
    else if (back.objects().size() != m.document().objects().size()) out["lost"] = "objects lost in the save";
  } catch (const std::exception& e) {
    out["lost"] = std::string("the save threw: ") + e.what();
  } catch (const Standard_Failure& e) {
    out["lost"] = "the save threw (kernel): " + kernelMessage(e);
  }
  return out;
}

#ifndef _WIN32
double residentMb(pid_t pid) {
  std::ifstream in("/proc/" + std::to_string(pid) + "/statm");
  double all = 0, here = 0;
  in >> all >> here;
  return here * static_cast<double>(sysconf(_SC_PAGESIZE)) / (1 << 20);
}

// A child's children: a worker that reads is the app's memory and time too.
double familyMb(pid_t pid) {
  double sum = residentMb(pid);
  std::ifstream in("/proc/" + std::to_string(pid) + "/task/" + std::to_string(pid) + "/children");
  for (pid_t c; in >> c;) sum += familyMb(c);
  return sum;
}

json apart(const std::string& kind, const std::string& path, int seconds, int megabytes) {
  int ends[2];
  if (pipe(ends) != 0) return {{"end", "no pipe"}};
  const std::string log = "child.log";
  const auto from = std::chrono::steady_clock::now();
  std::cout.flush(), std::cerr.flush();
  const pid_t pid = fork();
  if (pid == 0) {
    setpgid(0, 0);
    close(ends[0]);
    const int f = open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    dup2(f, 1), dup2(f, 2);
    std::string said;
    try {
      said = readAs(kind, path).dump(-1, ' ', false, json::error_handler_t::replace);
    } catch (const std::exception& e) {
      said = json{{"thrown", e.what()}}.dump(-1, ' ', false, json::error_handler_t::replace);
    } catch (const Standard_Failure& e) {
      said = json{{"thrown", kernelMessage(e)}}.dump(-1, ' ', false, json::error_handler_t::replace);
    }
    for (std::size_t at = 0; at < said.size();) {
      const ssize_t n = write(ends[1], said.data() + at, said.size() - at);
      if (n <= 0) break;
      at += static_cast<std::size_t>(n);
    }
    _exit(0);
  }
  close(ends[1]);
  std::string said;
  double most = 0, took = 0;
  std::string stopped;
  for (bool open = true; open;) {
    pollfd p{ends[0], POLLIN, 0};
    if (poll(&p, 1, 20) > 0) {
      char some[65536];
      const ssize_t n = read(ends[0], some, sizeof some);
      if (n > 0) said.append(some, static_cast<std::size_t>(n));
      else open = false;
    }
    most = std::max(most, familyMb(pid));
    took = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
    if (took > seconds) stopped = "TIME";
    else if (most > megabytes) stopped = "MEMORY";
    if (!stopped.empty()) { kill(-pid, SIGKILL), kill(pid, SIGKILL); break; }
  }
  close(ends[0]);
  int status = 0;
  rusage used{};
  wait4(pid, &status, 0, &used);
  kill(-pid, SIGKILL);
  most = std::max(most, static_cast<double>(used.ru_maxrss) / 1024.0);
  json out = {{"seconds", std::round(took * 100) / 100}, {"mb", std::round(most)}};
  const std::string told = bytesOf(log);
  json read = json::parse(said, nullptr, false);
  if (!stopped.empty()) out["end"] = stopped;
  else if (WIFSIGNALED(status) || (WIFEXITED(status) && WEXITSTATUS(status) != 0) || read.is_discarded()) out["end"] = "CRASH";
  else if (read.contains("thrown")) out["end"] = "CRASH", out["why"] = "thrown: " + read["thrown"].get<std::string>();
  else {
    out["end"] = read.value("ok", false) ? "opened" : "refused";
    out.update(read);
  }
  if (out["end"] == "CRASH") {
    const auto at = told.find("ERROR: AddressSanitizer");
    out["log"] = at == std::string::npos ? told.substr(told.size() > 1500 ? told.size() - 1500 : 0) : told.substr(at, 3500);
    if (WIFSIGNALED(status)) out["signal"] = WTERMSIG(status);
  }
  for (std::size_t at = told.find("runtime error:"); at != std::string::npos; at = told.find("runtime error:", at + 1)) {
    const std::size_t a = told.rfind('\n', at) + 1;  // (npos + 1 is 0)
    const std::string line = told.substr(a, told.find('\n', at) - a);
    if (line.find("opennurbs") == std::string::npos) out["ub"].push_back(line.substr(0, 250));
  }
  return out;
}
#endif
}  // namespace

int readOne(const std::string& kind, const std::string& path, int seconds, int megabytes) {
#ifndef _WIN32
  std::cout << apart(kind, path, seconds, megabytes).dump(-1, ' ', false, json::error_handler_t::replace) << "\n";
  return 0;
#else
  (void)kind, (void)path, (void)seconds, (void)megabytes;
  return 2;
#endif
}

int fuzzEach(const std::string& kind, const std::string& seedPath, int first, int count, int seconds, int megabytes, const std::string& outPath) {
#ifndef _WIN32
  const std::string seed = bytesOf(seedPath);
  const bool asJson = kind == "sbr" || kind == "wall" || kind == "fixture" || kind == "sash";
  const json parsed = asJson ? json::parse(seed) : json();
  const std::string ending = kind == "image" ? fs::u8path(seedPath).extension().string() : "." + kind;
  std::vector<std::string> messages;
  if (kind == "mcp") {
    std::istringstream lines(seed);
    for (std::string line; std::getline(lines, line);) if (!line.empty()) messages.push_back(line);
  }
  // Where the drawing begins: before it is the head, which most breaks would only ever reach.
  std::size_t body = 0;
  if (kind == "dxf") body = seed.find("BLOCKS");
  if (kind == "jww") body = seed.find("CData") - 8;
  if (kind == "stp") body = seed.find("DATA;");
  if (kind == "dae") body = seed.find("<library_geometries");
  if (body == std::string::npos) body = 0;
  std::ofstream out(fs::u8path(outPath), std::ios::binary | std::ios::app);
  put("right" + ending, kind == "mcp" ? messages.at(0) : seed);
  const json right = apart(kind, "right" + ending, seconds * 4, megabytes * 4);
  if (right.value("end", std::string()) != "opened" && kind != "mcp") {
    std::cerr << "the right file is not read: " << right.dump() << "\n";
    return 1;
  }
  const std::string path = "broken" + ending;
  for (int n = first; n < first + count; ++n) {
    Random r(static_cast<unsigned>(n) * 7919u + 13u);
    std::string how, bytes;
    const std::size_t from = pick(r, 10) == 0 ? 0 : body;
    if (kind == "mcp") bytes = brokenMessage(messages, n, r, how);
    else if (kind == "image" || kind == "jww" || kind == "3dm") bytes = breakBinary(seed, r, how, from);
    else if (asJson && pick(r, 8) != 0) bytes = breakJson(parsed, r, how);
    else bytes = breakText(seed, r, how, from);
    put(path, bytes);
    json got = apart(kind, path, seconds, megabytes);
    got["n"] = n, got["how"] = how;
    if (got["end"] == "opened" && kind != "mcp") {
      const auto &a = right["measure"], &b = got["measure"];
      const auto counts = [](const json& m) { json c = m; c.erase("size"), c.erase("place"); return c; };
      const bool said = got.contains("words") && got["words"] != right["words"];
      const auto number = [](const json& m, const char* k) { return m.contains(k) && m[k].is_number() ? m[k].get<double>() : 1e300; };  // (past any number: null)
      const bool near = !a.contains("size") || (std::abs(number(a, "size") - number(b, "size")) < 0.01 && std::abs(number(a, "place") - number(b, "place")) < 0.01);
      got["as"] = said ? "said" : counts(a) != counts(b) ? "SILENT count" : !near ? "SILENT size" : "same";
    }
    out << got.dump(-1, ' ', false, json::error_handler_t::replace) << "\n" << std::flush;
  }
  return 0;
#else
  (void)kind, (void)seedPath, (void)first, (void)count, (void)seconds, (void)megabytes, (void)outPath;
  return 2;
#endif
}

// --- the right files -----------------------------------------------------------------------------------------------------

namespace {
// A Jw_cad file of version 3.00 (the oldest read: the shortest records), laid out by Jw_cad's own description of it.
struct Jww {
  std::string bytes = "JwwData.";
  std::map<std::string, int> classes;
  int count = 1;
  template <class T>
  Jww& put(T v) { bytes.append(reinterpret_cast<const char*>(&v), sizeof v); return *this; }
  Jww() {
    put<std::uint32_t>(300);
    bytes.append(1 + 8 + 16 * (8 + 8 + 4 + 128) + 21 * 4 + 28 + 44 + 256 + 16 + 28 + 16 + 4 + 48 + 8 * 28 + 24 + 32 + 88 + 80 + 160 + 73 * 4 +
                     16 * 4 + 72 + 8 + 257 * 8 + 257 * 17 + 33 * 16 + 33 * 85 + 280 + 32 + 20 + 48, '\0');
  }
  Jww& object(const std::string& name, std::uint16_t layer = 0) {
    if (const auto it = classes.find(name); it != classes.end()) put<std::uint16_t>(static_cast<std::uint16_t>(0x8000 | it->second));
    else {
      put<std::uint16_t>(0xFFFF).put<std::uint16_t>(300).put<std::uint16_t>(static_cast<std::uint16_t>(name.size()));
      bytes += name;
      classes[name] = count++;
    }
    ++count;
    return put<std::uint32_t>(0).put<std::uint8_t>(1).put<std::uint16_t>(1).put(layer).put<std::uint16_t>(0).put<std::uint16_t>(0);
  }
  Jww& line(double a, double b, double c, double d, std::uint16_t layer = 0) { return object("CDataSen", layer).put(a).put(b).put(c).put(d); }
  Jww& arc(double x, double y, double r, double from, double sweep, double tilt, double flat, bool full) {
    object("CDataEnko", 2);
    for (const double v : {x, y, r, from, sweep, tilt, flat}) put(v);
    return put<std::uint32_t>(full ? 1 : 0);
  }
  Jww& block(double x, double y, double turn, std::uint32_t number) { return object("CDataBlock").put(x).put(y).put(1.0).put(1.0).put(turn).put(number); }
};

std::string jwwSeed() {
  Jww f;
  f.put<std::uint16_t>(34);
  for (int i = 0; i < 12; ++i) f.line(i * 91.0, 0, i * 91.0, 728, 1);
  for (int i = 0; i < 9; ++i) f.line(0, i * 91.0, 1001, i * 91.0, 3);
  f.arc(200, 200, 45, 0, 1.5707963, 0, 1, false).arc(400, 200, 30, 0, 6.2831853, 0, 1, true).arc(600, 300, 80, 0, 6.2831853, 0.3, 0.5, true);
  for (int i = 0; i < 4; ++i) f.block(100.0 + 200 * i, 500, 0.5 * i, 1);
  f.block(700, 700, 0, 2);
  for (int i = 0; i < 4; ++i) f.line(0, 0, 50.0 + i, 90, 4);
  f.object("CDataMoji");
  for (int k = 0; k < 4; ++k) f.put(10.0 * k);
  f.put<std::uint32_t>(0);
  for (int k = 0; k < 4; ++k) f.put(3.0);
  f.put<std::uint8_t>(5).bytes += "Arial";
  f.put<std::uint8_t>(4).bytes += "room";
  f.put<std::uint16_t>(2);
  f.object("CDataList").put<std::uint32_t>(1).put<std::uint32_t>(0).put<std::uint32_t>(0).put<std::uint8_t>(4).bytes += "door";
  f.put<std::uint16_t>(3).line(0, 0, 80, 0).line(0, 0, 0, 80).arc(0, 0, 80, 0, 1.5707963, 0, 1, false);
  f.object("CDataList").put<std::uint32_t>(2).put<std::uint32_t>(0).put<std::uint32_t>(0).put<std::uint8_t>(3).bytes += "two";
  f.put<std::uint16_t>(2).block(0, 0, 0, 1).block(200, 0, 0, 1);
  return f.bytes;
}

std::string dxfSeed() {
  std::string s = "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n9\n$DWGCODEPAGE\n3\nUTF-8\n9\n$INSUNITS\n70\n4\n0\nENDSEC\n0\nSECTION\n2\nBLOCKS\n";
  const auto add = [&](std::initializer_list<std::pair<int, std::string>> pairs) { for (const auto& [c, v] : pairs) s += std::to_string(c) + "\n" + v + "\n"; };
  const auto line = [&](const std::string& layer, int a, int b, int c, int d) {
    add({{0, "LINE"}, {8, layer}, {10, std::to_string(a)}, {20, std::to_string(b)}, {30, "0"}, {11, std::to_string(c)}, {21, std::to_string(d)}, {31, "0"}});
  };
  add({{0, "BLOCK"}, {8, "0"}, {2, "door"}, {70, "0"}, {10, "0"}, {20, "0"}});
  line("0", 0, 0, 800, 0);
  add({{0, "ARC"}, {8, "0"}, {10, "0"}, {20, "0"}, {40, "800"}, {50, "0"}, {51, "90"}, {0, "ENDBLK"}});
  add({{0, "BLOCK"}, {8, "0"}, {2, "pair"}, {70, "0"}, {10, "0"}, {20, "0"}, {0, "INSERT"}, {8, "0"}, {2, "door"}, {10, "0"}, {20, "0"},
       {0, "INSERT"}, {8, "0"}, {2, "door"}, {10, "1600"}, {20, "0"}, {50, "90"}, {0, "ENDBLK"}});
  add({{0, "ENDSEC"}, {0, "SECTION"}, {2, "ENTITIES"}});
  for (int i = 0; i < 8; ++i) line("壁", i * 910, 0, i * 910, 7280);
  for (int i = 0; i < 8; ++i) line("grid", 0, i * 910, 6370, i * 910);
  add({{0, "CIRCLE"}, {8, "柱"}, {10, "3640"}, {20, "3640"}, {40, "120"}});
  add({{0, "ARC"}, {8, "柱"}, {10, "1820"}, {20, "1820"}, {40, "455"}, {50, "30"}, {51, "200"}});
  add({{0, "ELLIPSE"}, {8, "柱"}, {10, "5000"}, {20, "5000"}, {11, "600"}, {21, "0"}, {40, "0.5"}, {41, "0"}, {42, "6.283185307179586"}});
  add({{0, "LWPOLYLINE"}, {8, "壁"}, {90, "5"}, {70, "1"}, {10, "0"}, {20, "0"}, {10, "3640"}, {20, "0"}, {42, "0.5"}, {10, "3640"}, {20, "2730"}, {10, "1820"}, {20, "3640"}, {10, "0"}, {20, "2730"}});
  add({{0, "POLYLINE"}, {8, "壁"}, {66, "1"}, {70, "0"}, {0, "VERTEX"}, {8, "壁"}, {10, "0"}, {20, "0"}, {0, "VERTEX"}, {8, "壁"}, {10, "500"}, {20, "500"}, {0, "VERTEX"}, {8, "壁"}, {10, "900"}, {20, "100"}, {0, "SEQEND"}});
  add({{0, "SPLINE"}, {8, "庭"}, {70, "8"}, {71, "3"}, {72, "9"}, {73, "5"}, {40, "0"}, {40, "0"}, {40, "0"}, {40, "0"}, {40, "1"}, {40, "2"}, {40, "2"}, {40, "2"}, {40, "2"},
       {10, "0"}, {20, "0"}, {30, "0"}, {10, "500"}, {20, "900"}, {30, "0"}, {10, "1500"}, {20, "900"}, {30, "0"}, {10, "2000"}, {20, "0"}, {30, "0"}, {10, "2600"}, {20, "300"}, {30, "0"}});
  for (int i = 0; i < 4; ++i) add({{0, "INSERT"}, {8, "建具"}, {2, "door"}, {10, std::to_string(i * 910)}, {20, "2000"}, {41, "1"}, {42, "1"}, {43, "1"}, {50, std::to_string(i * 90)}});
  add({{0, "INSERT"}, {8, "建具"}, {2, "pair"}, {10, "4000"}, {20, "6000"}, {0, "ENDSEC"}, {0, "EOF"}});
  return s;
}
}  // namespace

int makeSeeds(const std::string& folder) {
  const fs::path to = fs::u8path(folder);
  fs::create_directories(to);
  const auto at = [&](const char* name) { return (to / name).u8string(); };
  put(at("a.dxf"), dxfSeed());
  put(at("a.jww"), jwwSeed());
  doc::Modeler m;
  api::CommandApi api(m);
  const auto run = [&](const char* command, json args) {
    const json a = json::parse(api.execute(json{{"command", command}, {"args", std::move(args)}}.dump()));
    if (!a.value("ok", false)) std::cerr << command << ": " << a.value("error", std::string()) << "\n";
    return a.value("result", json::object()).value("id", std::string());
  };
  // Every kind of surface and curve the kernel's files hold: planes, a cylinder, a torus (a rounded edge of it), a turned and a
  // lofted surface, a curve through points; a cut, a group, a shared component, colours.
  const auto box = run("create_box", {{"origin", {0, 0, 0}}, {"width", 1000}, {"depth", 800}, {"height", 600}});
  const auto disc = run("create_circle", {{"center", {500, 400, 0}}, {"radius", 150}});
  run("extrude", {{"id", disc}, {"distance", 900}});
  run("boolean", {{"operation", "subtract"}, {"ids", {box, disc}}});
  const auto post = run("create_circle", {{"center", {2000, 0, 0}}, {"radius", 200}});
  run("extrude", {{"id", post}, {"distance", 500}});
  run("fillet_edges", {{"id", post}, {"radius", 40}, {"edges", {1}}});
  const auto section = run("create_polygon", {{"points", {{3200, 0, 0}, {3500, 0, 0}, {3450, 0, 400}, {3250, 0, 300}}}});
  run("revolve", {{"id", section}, {"axis_origin", {3000, 0, 0}}, {"axis_direction", {0, 0, 1}}, {"angle", 200}});
  const auto low = run("create_circle", {{"center", {5000, 0, 0}}, {"radius", 300}});
  const auto high = run("create_rectangle", {{"origin", {4800, -200, 500}}, {"width", 400}, {"height", 400}});
  run("loft", {{"ids", {low, high}}});
  run("create_curve", {{"points", {{0, 2000, 0}, {500, 2500, 0}, {1000, 2000, 200}, {1500, 2500, 0}}}});
  const auto tile = run("create_box", {{"origin", {0, 3000, 0}}, {"width", 300}, {"depth", 300}, {"height", 20}});
  const auto other = run("create_box", {{"origin", {400, 3000, 0}}, {"width", 300}, {"depth", 300}, {"height", 20}});
  run("group", {{"ids", {tile, other}}});
  std::cerr << m.document().objects().size() << " objects\n";
  int bad = 0;
  const auto wrote = [&](const Status& s) { if (!s) std::cerr << s.message() << "\n", ++bad; };
  wrote(m.save(at("a.sbr")));
  wrote(m.exportBrep(at("a.brp")));
  wrote(m.exportIges(at("a.igs")));
  wrote(m.exportCollada(at("a.dae"), {}, {60.0, 1.0}));  // (coarse: a case is read in well under a second)
  if (const auto s = m.exportStep(at("a.stp"), {}); !s) std::cerr << s.message() << "\n", ++bad;
  if (const auto s = m.export3dm(at("a.3dm"), {}); !s) std::cerr << s.message() << "\n";
  put(at("a.wall"), construction::wallTables());
#ifdef SBR_FUZZ_QT
  QImage picture(320, 200, QImage::Format_RGB32);
  for (int y = 0; y < 200; ++y) for (int x = 0; x < 320; ++x) picture.setPixel(x, y, qRgb(x & 255, y, (x * y) & 255));
  for (const char* name : {"a.png", "a.jpg", "a.bmp"}) if (!picture.save(QString::fromStdString(at(name)))) std::cerr << name << " not written\n", ++bad;
#endif
  // A GIF of 8 x 4, all of one colour (clear codes, so no table grows).
  const unsigned char gif[] = {71,73,70,56,57,97,8,0,4,0,128,0,0,255,0,0,0,0,255,44,0,0,0,0,8,0,4,0,0,2,19,76,152,48,97,194,132,9,19,38,76,152,48,97,194,132,9,19,38,5,0,59};
  put(at("a.gif"), std::string(reinterpret_cast<const char*>(gif), sizeof gif));
  return bad ? 1 : 0;
}
}  // namespace sbr::fuzz
