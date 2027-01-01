#pragma once
// Lane guispeed2 (docs/lanes/guispeed2.md): work that ends in files (a drawing set's PDF, its DXF), done on another thread with
// how far it is and 中止: written on the screen's thread it stopped everything for 3 s and more on a whole house.
// The caller is given the answer when it is over, as if it had done it itself: nothing else can be pressed meanwhile, but the
// window is drawn and 中止 answers. What `work` reads must not change until then; it may not touch a widget.
#include <atomic>
#include <chrono>
#include <exception>
#include <functional>
#include <future>

#include <QString>

class QWidget;

namespace sbr::app {

struct Aside {
  std::atomic<bool> stop{false};  // 中止 was pressed: to be looked at between two pieces of the work
  std::atomic<int> done{0};       // pieces done, of `all` (0: not known)
  std::atomic<int> all{0};
};

// Waits with the window of the wait until `ended`. `words`: what is done; `name`: the window's object name.
void waitAside(QWidget* parent, const QString& name, const QString& title, const QString& words, Aside& state, const std::function<bool()>& ended);

// How long the program only waits before it says so (ms): with the drawing of the window behind it under 0.3 s on a slow screen.
inline constexpr int kQuietWaitMs = 120;

template <class T>
T workAside(QWidget* parent, const QString& name, const QString& title, const QString& words, const std::function<T(Aside&)>& work) {
  Aside state;
  std::future<T> job = std::async(std::launch::async, [&] { return work(state); });
  if (job.wait_for(std::chrono::milliseconds(kQuietWaitMs)) != std::future_status::ready)
    waitAside(parent, name, title, words, state, [&] { return job.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
  return job.get();
}

}  // namespace sbr::app
