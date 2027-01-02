#pragma once
// Lane memgrow1 (docs/lanes/memgrow1.md): used as std::thread (made with its work, then joined), but the thread itself is kept for the
// next work. An OpenGL driver in the program may keep a little for each thread that ever began (NVIDIA's: about 70 KB), and with
// threads made anew at every save and every change that never came to an end.
// A work always has a thread of its own, at once: an idle one, else a new one. So it may wait for another work, as with std::thread.
// What a work leaves in thread_local variables is there for the next one: put back what was changed (the scopes here do).
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <exception>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace sbr {
class KeptThread {
 public:
  KeptThread() = default;
  // As std::thread: std::system_error when no thread is to be had; an exception out of `work` ends the program.
  explicit KeptThread(std::function<void()> work) : task_(std::make_shared<Task>()) {
    task_->work = std::move(work);
    All& a = all();
    std::unique_lock<std::mutex> lock(a.mutex);
    if (!a.idle.empty()) {
      Hand* const hand = a.idle.back();
      a.idle.pop_back();
      hand->task = task_;
      hand->wake.notify_one();
      return;
    }
    lock.unlock();
    std::thread([task = task_]() mutable { live(std::move(task)); }).detach();
    lock.lock();
    ++a.begun;
  }
  KeptThread(KeptThread&&) = default;
  KeptThread& operator=(KeptThread&&) = default;
  KeptThread(const KeptThread&) = delete;
  KeptThread& operator=(const KeptThread&) = delete;
  ~KeptThread() {
    if (joinable()) std::terminate();  // as std::thread
  }
  bool joinable() const { return task_ != nullptr; }
  void join() {
    const auto task = std::move(task_);
    std::unique_lock<std::mutex> lock(task->mutex);
    task->over.wait(lock, [&] { return task->done; });
  }
  // How many threads were begun so far (for the tests).
  static std::size_t begun() {
    const std::lock_guard<std::mutex> lock(all().mutex);
    return all().begun;
  }

 private:
  static constexpr std::size_t kMost = 32;  // idle ones kept; more than that end
  struct Task {
    std::function<void()> work;
    std::mutex mutex;
    std::condition_variable over;
    bool done = false;
  };
  struct Hand {
    std::condition_variable wake;
    std::shared_ptr<Task> task;
  };
  struct All {
    std::mutex mutex;
    std::vector<Hand*> idle;
    std::size_t begun = 0;
  };
  static All& all() {
    static All* const a = new All;  // never taken down: the idle threads wait on it until the program is gone
    return *a;
  }
  static void live(std::shared_ptr<Task> task) {
    Hand hand;
    for (;;) {
      task->work();
      task->work = nullptr;  // what it held goes before it is said to be over
      All& a = all();
      std::unique_lock<std::mutex> lock(a.mutex);
      const bool stays = a.idle.size() < kMost;
      if (stays) a.idle.push_back(&hand);  // idle first, then over: who joined it and begins another finds this one
      {
        const std::lock_guard<std::mutex> guard(task->mutex);
        task->done = true;
        task->over.notify_all();
      }
      task.reset();
      if (!stays) return;
      hand.wake.wait(lock, [&] { return hand.task != nullptr; });
      task = std::move(hand.task);
      hand.task = nullptr;
    }
  }
  std::shared_ptr<Task> task_;
};
}  // namespace sbr
