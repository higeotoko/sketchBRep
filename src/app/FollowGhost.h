#pragma once
// Lane perf6 (docs/lanes/perf6.md): the shadow of the walls that go along with what is being moved (Modeler::followPreview),
// without the screen waiting for it. On a whole house it takes from half a second to two, and it was worked out at every
// step of the mouse. Now the moved objects' own shadow follows the mouse at once; where the walls that go along are quick
// (a small model) theirs comes with it as before, else it is worked out on another thread, of a copy of the model, for the
// last place the mouse came to, and shown when it is done if the mouse is still there.
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <vector>

#include <QTimer>

#include <TopoDS_Shape.hxx>
#include <gp_Trsf.hxx>

#include "sbr/doc/Modeler.h"

namespace sbr::app {

class FollowGhost {
 public:
  // Called when a shadow asked for is ready (on the window's thread).
  explicit FollowGhost(std::function<void()> ready);
  ~FollowGhost();
  FollowGhost(const FollowGhost&) = delete;
  FollowGhost& operator=(const FollowGhost&) = delete;

  // The walls that go along when `ids` are moved by `delta`: their shadow (null: none go along), or nothing yet (it is
  // being worked out: `ready` is called).
  std::optional<TopoDS_Shape> at(const doc::Modeler& modeler, const std::vector<doc::ObjectId>& ids, const gp_Trsf& delta);
  // Before the move itself is made by `delta`: the work on the other thread is over when this returns (finished when it is
  // for that same place - the move takes the walls it made -, else stopped).
  void settle(const gp_Trsf& delta);
  // Nothing is being moved any more.
  void stop();

  // For the tests and tools/bench/window.cpp: how long a shadow may take (ms) and still be made while the mouse waits
  // (infinite: always, as before this lane); the shadows made on the other thread so far.
  static void setQuickMs(double ms);
  static int madeBeside();

 private:
  struct Place {
    std::uint64_t sequence = 0;  // of the document
    std::vector<doc::ObjectId> ids;
    gp_Trsf delta;
  };
  struct Job;
  static bool same(const Place& a, const Place& b);
  void start(const doc::Modeler& modeler);  // of wanted_
  void poll();
  void finish(bool wait);

  std::function<void()> ready_;
  QTimer poll_;
  std::optional<Place> wanted_;  // what was asked for last, not made yet
  std::chrono::steady_clock::time_point wantedAt_;
  std::optional<Place> made_;    // what shape_ is of
  TopoDS_Shape shape_;
  std::shared_ptr<Job> job_;
  const doc::Modeler* modeler_ = nullptr;
  std::vector<doc::ObjectId> costOf_;  // the objects cost_ is of
  double cost_ = 0.0;                  // ms: what the last shadow of them took
};

}  // namespace sbr::app
