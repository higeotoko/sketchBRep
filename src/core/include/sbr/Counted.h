#pragma once
// Lane guispeed2 (docs/lanes/guispeed2.md): how many times a heavy thing was really worked out (not found kept), by its name:
// for the tests and the table of the record. A time depends on the machine; this does not.
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

namespace sbr {
class Counted {
 public:
  static void add(const char* name) {
    const std::lock_guard<std::mutex> lock(all().mutex);
    ++all().times[name];
  }
  static std::uint64_t times(const std::string& name) {
    const std::lock_guard<std::mutex> lock(all().mutex);
    const auto it = all().times.find(name);
    return it == all().times.end() ? 0 : it->second;
  }

 private:
  struct All {
    std::mutex mutex;
    std::map<std::string, std::uint64_t> times;
  };
  static All& all() {
    static All a;
    return a;
  }
};
}  // namespace sbr
