#pragma once
// Lane calcspeed1 (docs/lanes/calcspeed1.md): the same work on many things, a few at a time. Only for work on shapes: a thread here
// must not read the document (what a thread reads of the devices is counted by the thread: Document::keptButDevices).
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <exception>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>

#include "sbr/KeptThread.h"

namespace sbr::construction {
template <class Work>
void sideBySide(std::size_t count, const Work& work, std::size_t most = 4) {
  const std::size_t hands = std::min<std::size_t>({count, most, std::max(1u, std::thread::hardware_concurrency())});
  std::atomic<std::size_t> next{0};
  std::exception_ptr thrown;
  std::mutex lock;
  const auto run = [&] {
    for (std::size_t i = next++; i < count; i = next++) {
      try {
        work(i);
      } catch (...) {
        const std::lock_guard<std::mutex> guard(lock);
        if (!thrown) thrown = std::current_exception();
        next = count;
      }
    }
  };
  std::vector<KeptThread> others;
  others.reserve(hands);
  for (std::size_t k = 1; k < hands; ++k) {
    try {
      others.emplace_back(run);
    } catch (const std::system_error&) {  // no more threads to be had: with those there are
      break;
    }
  }
  run();
  for (auto& t : others) t.join();
  if (thrown) std::rethrow_exception(thrown);
}
}  // namespace sbr::construction
