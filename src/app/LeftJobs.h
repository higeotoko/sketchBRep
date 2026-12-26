#pragma once
// Lane uifuzz1 (docs/lanes/uifuzz1.md): work on another thread whose window was closed before it ended. A std::async's
// future waits for its work when it goes, so closing 図面一式 while its sheets were being made stopped the screen for
// 17-74 s on a whole house. The work reads a copy of the model of its own: it is left to end by itself, and the main
// window waits for what is left when the program ends. For the screen's thread alone.
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <vector>

namespace sbr::app {

namespace detail {
struct LeftJob {
  std::function<bool()> ended;
  std::shared_ptr<void> job;
};
inline std::vector<LeftJob>& leftJobs() {
  static std::vector<LeftJob> jobs;
  return jobs;
}
}  // namespace detail

// The number still at work.
inline std::size_t jobsLeft() {
  auto& jobs = detail::leftJobs();
  for (std::size_t i = jobs.size(); i-- > 0;)
    if (jobs[i].ended()) jobs.erase(jobs.begin() + static_cast<std::ptrdiff_t>(i));
  return jobs.size();
}

// The work must hold all it uses (nothing of the window that is going).
template <typename T>
void leaveJob(std::future<T>&& job) {
  jobsLeft();
  if (!job.valid() || job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) return;
  auto kept = std::make_shared<std::future<T>>(std::move(job));
  detail::leftJobs().push_back({[kept] { return kept->wait_for(std::chrono::seconds(0)) == std::future_status::ready; }, kept});
}

inline void waitForLeftJobs() { detail::leftJobs().clear(); }

}  // namespace sbr::app
