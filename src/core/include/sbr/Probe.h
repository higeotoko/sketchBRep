#pragma once
// Lane perfprobe (docs/lanes/perfprobe.md): a time log for finding where the time goes, off unless the environment asks.
// SBR_PROBE=<file> writes one line per scope that took at least SBR_PROBE_MIN_MS (default 5) ms: the time since the first
// line, the depth, the name and the milliseconds. Nothing is written, and next to nothing is spent, when SBR_PROBE is not set.

#include <chrono>

namespace sbr::probe {

bool on();

class Scope {
 public:
  explicit Scope(const char* name) : name_(on() ? name : nullptr) {
    if (name_) begin();
  }
  ~Scope() {
    if (name_) end();
  }
  Scope(const Scope&) = delete;
  Scope& operator=(const Scope&) = delete;

 private:
  void begin();
  void end();
  const char* name_;
  std::chrono::steady_clock::time_point start_{};
};

// Steps of one long piece of work, each logged with the time since the step before (`laps("parsed")`).
class Laps {
 public:
  explicit Laps(const char* name) : name_(on() ? name : nullptr) {
    if (name_) last_ = std::chrono::steady_clock::now();
  }
  void operator()(const char* step) {
    if (name_) lap(step);
  }

 private:
  void lap(const char* step);
  const char* name_;
  std::chrono::steady_clock::time_point last_{};
};

// Many short pieces of one kind added up (`Tally::Timed timed(tally);` around each), written by flush().
class Tally {
 public:
  explicit Tally(const char* name) : name_(name) {}
  class Timed {
   public:
    explicit Timed(Tally& tally) : tally_(on() ? &tally : nullptr) {
      if (tally_) start_ = std::chrono::steady_clock::now();
    }
    ~Timed() {
      if (tally_) tally_->add(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start_).count());
    }
    Timed(const Timed&) = delete;
    Timed& operator=(const Timed&) = delete;

   private:
    Tally* tally_;
    std::chrono::steady_clock::time_point start_{};
  };
  void add(double ms);
  void flush();  // written and set to zero

 private:
  const char* name_;
  double ms_ = 0.0;
  long long count_ = 0;
};

}  // namespace sbr::probe

#define SBR_PROBE_JOIN2(a, b) a##b
#define SBR_PROBE_JOIN(a, b) SBR_PROBE_JOIN2(a, b)
#define SBR_PROBE(name) ::sbr::probe::Scope SBR_PROBE_JOIN(sbrProbe_, __LINE__)(name)
