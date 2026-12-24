// Lane perf4: see ExampleHouse.h.
#include "ExampleHouse.h"


#include <gtest/gtest.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

#include "sbr/api/CommandApi.h"
#include "sbr/doc/Modeler.h"

std::vector<std::string> sbr::test::otherErrorsOfHouseH(const nlohmann::json& check) {
  std::vector<std::string> out;
  int told = 0, listed = 0;
  const auto look = [&](const nlohmann::json& findings) {
    for (const auto& f : findings) {
      if (f.value("severity", std::string()) != "error") continue;
      ++listed;
      const std::string text = f.value("text", std::string());
      if (f.value("kind", std::string()) == "outside_rule" && text.find("根入れの深さが規定外") != std::string::npos) ++told;
      else out.push_back(f.value("kind", std::string()) + ": " + text);
    }
  };
  for (const auto& sheet : check.value("sheets", nlohmann::json::array())) look(sheet.value("findings", nlohmann::json::array()));
  look(check.value("model", nlohmann::json::array()));
  if (told != 1) out.push_back("the foundation's depth in the low ground told " + std::to_string(told) + " times");
  if (check.value("errors", -1) != listed)
    out.push_back("errors " + std::to_string(check.value("errors", -1)) + ", listed " + std::to_string(listed));
  return out;
}

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace sbr::test {
namespace {
using json = nlohmann::json;

json lookup(const json& saved, const std::string& path) {
  std::stringstream in(path);
  std::string part;
  std::getline(in, part, '.');
  json v = saved.at(part);
  while (std::getline(in, part, '.')) v = v.is_array() ? json(v.at(std::stoul(part))) : json(v.at(part));
  return v;
}
json substitute(const json& v, const json& saved) {
  if (v.is_string() && !v.get<std::string>().empty() && v.get<std::string>()[0] == '$') return lookup(saved, v.get<std::string>().substr(1));
  if (v.is_array()) {
    json out = json::array();
    for (const auto& x : v) out.push_back(substitute(x, saved));
    return out;
  }
  if (v.is_object()) {
    json out = json::object();
    for (const auto& [k, x] : v.items()) out[k] = substitute(x, saved);
    return out;
  }
  return v;
}
// The house as its script makes it (the drawing, export and check steps skipped), as test_bugfix1_examples.cpp makes it.
void make(doc::Modeler& m, const json& calls) {
  static const std::set<std::string> skippedNames = {"save", "save_copy", "open", "select", "set_view", "preview", "permit_checks",
                                                     "check_drawing_set", "check_frame", "check_structure", "check_foundation",
                                                     "check_wall_quantity", "column_n_values", "take_off", "area_table"};
  api::CommandApi api(m);
  json saved = json::object();
  for (const auto& c : calls) {
    const std::string tool = c.at("tool");
    bool skip = skippedNames.count(tool) > 0;
    for (const char* p : {"ui_", "export_", "capture_", "render_", "send_"}) skip = skip || tool.rfind(p, 0) == 0;
    if (skip) continue;
    json args;
    try {
      args = substitute(c.value("args", json::object()), saved);
    } catch (const std::exception&) {
      continue;
    }
    const json r = json::parse(api.execute(json{{"command", tool}, {"args", args}}.dump()));
    if (!r.value("ok", false)) continue;
    if (c.contains("save")) saved[c.at("save").get<std::string>()] = r.value("result", json());
  }
}

// The program running this test (empty: not known, and the house is made for each test).
std::filesystem::path program() {
#ifdef _WIN32
  wchar_t name[32768];
  const DWORD n = GetModuleFileNameW(nullptr, name, 32768);
  return n > 0 && n < 32768 ? std::filesystem::path(std::wstring(name, n)) : std::filesystem::path();
#else
  std::error_code none;
  return std::filesystem::read_symlink("/proc/self/exe", none);
#endif
}

// One process at a time while it lives (the system lets go of it if the process ends in the middle).
class Lock {
 public:
  explicit Lock(const std::filesystem::path& file) {
#ifdef _WIN32
    for (;;) {
      handle_ = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
      if (handle_ != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION) break;
      Sleep(100);
    }
#else
    handle_ = ::open(file.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0644);
    if (handle_ >= 0) (void)::flock(handle_, LOCK_EX);
#endif
  }
  ~Lock() {
#ifdef _WIN32
    if (handle_ != INVALID_HANDLE_VALUE) CloseHandle(handle_);
#else
    if (handle_ >= 0) ::close(handle_);
#endif
  }
  Lock(const Lock&) = delete;
  Lock& operator=(const Lock&) = delete;

 private:
#ifdef _WIN32
  HANDLE handle_ = INVALID_HANDLE_VALUE;
#else
  int handle_ = -1;
#endif
};

json run(doc::Modeler& m, const char* command, const std::filesystem::path& path) {
  api::CommandApi api(m);
  return json::parse(api.execute(json{{"command", command}, {"args", {{"path", path.u8string()}}}}.dump()));
}

// Where the house of this script, made by this program, is kept.
struct Place {
  std::filesystem::path folder, file;  // file empty: not known, the house is made for each test
  std::string prefix;
  json calls;
};
void placeOf(const std::string& name, Place& out) {
  namespace fs = std::filesystem;
  const fs::path script = fs::path(SBR_SOURCE_DIR) / "tools" / "examples" / ("example_" + name + "_calls.json");
  std::ifstream in(script, std::ios::binary);
  ASSERT_TRUE(in) << script.string();
  const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  out.calls = json::parse(text);
  const fs::path exe = program();
  if (exe.empty()) return;
  std::error_code failed;
  const auto size = fs::file_size(exe, failed);
  if (failed) return;
  const auto when = fs::last_write_time(exe, failed).time_since_epoch().count();
  if (failed) return;
  std::uint64_t key = 1469598103934665603ULL;
  const auto add = [&](const std::string& bytes) {
    for (const unsigned char c : bytes) key = (key ^ c) * 1099511628211ULL;
  };
  add(std::to_string(size) + "|" + std::to_string(when) + "|" + text);
  char hex[24];
  std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(key));
  const fs::path folder = exe.parent_path() / "example_houses";
  fs::create_directories(folder, failed);
  if (failed) return;
  out.folder = folder;
  out.prefix = "example_" + name + "-";
  out.file = folder / (out.prefix + hex + ".sbr");
}

// `made` saved as the house's file (the lock held). What the file gives is the house made: every object, in its order,
// with what is written on it.
void keep(doc::Modeler& made, const Place& at) {
  namespace fs = std::filesystem;
  std::error_code failed;
  std::vector<fs::path> before;  // of programs built before
  for (const auto& old : fs::directory_iterator(at.folder, failed))
    if (old.path().filename().string().rfind(at.prefix, 0) == 0) before.push_back(old.path());
  for (const auto& old : before) fs::remove(old, failed);
  const fs::path making = at.folder / (at.prefix + "making.sbr");
  const json saved = run(made, "save_copy", making);
  ASSERT_TRUE(saved.value("ok", false)) << saved.dump().substr(0, 400);
  doc::Modeler opened;
  const json r = run(opened, "open", making);
  ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 400);
  const auto& a = made.document().objects();
  const auto& b = opened.document().objects();
  ASSERT_FALSE(a.empty());
  ASSERT_EQ(a.size(), b.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    ASSERT_EQ(a[i].id, b[i].id);
    ASSERT_EQ(a[i].name, b[i].name);
    ASSERT_EQ(a[i].attributes, b[i].attributes) << a[i].name;
  }
  fs::rename(making, at.file, failed);
  ASSERT_FALSE(failed) << failed.message();
}
}  // namespace

void exampleHouse(doc::Modeler& m, const std::string& name) {
  Place at;
  ASSERT_NO_FATAL_FAILURE(placeOf(name, at));
  if (at.file.empty()) return make(m, at.calls);
  {
    const Lock oneMakes(at.folder / ("example_" + name + ".lock"));
    if (!std::filesystem::exists(at.file)) {
      doc::Modeler made;
      make(made, at.calls);
      ASSERT_NO_FATAL_FAILURE(keep(made, at));
    }
  }
  const json r = run(m, "open", at.file);
  ASSERT_TRUE(r.value("ok", false)) << r.dump().substr(0, 400);
}

void keepExampleHouse(doc::Modeler& m, const std::string& name) {
  Place at;
  ASSERT_NO_FATAL_FAILURE(placeOf(name, at));
  if (at.file.empty()) return;
  const Lock oneMakes(at.folder / ("example_" + name + ".lock"));
  if (!std::filesystem::exists(at.file)) ASSERT_NO_FATAL_FAILURE(keep(m, at));
}

}  // namespace sbr::test
