#include "sbr/Probe.h"

#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>

namespace sbr::probe {
namespace {

struct Log {
  std::FILE* file = nullptr;
  double minMs = 5.0;
  std::chrono::steady_clock::time_point zero = std::chrono::steady_clock::now();
  std::mutex mutex;
  Log() {
    const char* path = std::getenv("SBR_PROBE");
    if (!path || !*path) return;
    file = std::fopen(path, "a");
    if (const char* min = std::getenv("SBR_PROBE_MIN_MS")) minMs = std::atof(min);
  }
};

Log& log() {
  static Log l;
  return l;
}

thread_local int depth = 0;

}  // namespace

bool on() {
  static const bool enabled = log().file != nullptr;
  return enabled;
}

void Scope::begin() {
  start_ = std::chrono::steady_clock::now();
  ++depth;
}

namespace {
void write(const char* name, const char* step, double ms, std::chrono::steady_clock::time_point now) {
  Log& l = log();
  if (ms < l.minMs) return;
  const double at = std::chrono::duration<double, std::milli>(now - l.zero).count();
  const std::lock_guard<std::mutex> lock(l.mutex);
  std::fprintf(l.file, "%10.1f %*s%s%s%s %.1f ms\n", at, depth * 2, "", name, step ? ": " : "", step ? step : "", ms);
  std::fflush(l.file);
}
}  // namespace

void Laps::lap(const char* step) {
  const auto now = std::chrono::steady_clock::now();
  write(name_, step, std::chrono::duration<double, std::milli>(now - last_).count(), now);
  last_ = now;
}

void Tally::add(double ms) {
  const std::lock_guard<std::mutex> lock(log().mutex);
  ms_ += ms;
  ++count_;
}

void Tally::flush() {
  if (!on()) return;
  double ms;
  long long count;
  {
    const std::lock_guard<std::mutex> lock(log().mutex);
    ms = ms_;
    count = count_;
    ms_ = 0.0;
    count_ = 0;
  }
  const std::string step = std::to_string(count) + " times";
  write(name_, step.c_str(), ms, std::chrono::steady_clock::now());
}

void Scope::end() {
  --depth;
  const auto now = std::chrono::steady_clock::now();
  write(name_, nullptr, std::chrono::duration<double, std::milli>(now - start_).count(), now);
}

}  // namespace sbr::probe
