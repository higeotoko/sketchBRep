// Lane drawspeed1 (docs/lanes/drawspeed1.md): several drawings on the way at once, one of them going at a time.
//
// The cuts and the hidden lines of the drawings are worked out in worker processes (DrawHiddenJobs.h). A drawing that waits
// for them left the thread that makes the set idle, unless its views were asked for in one list (lane perfdrawings3's
// baton). Here whole steps of the set (the 部分詳細図, the 展開図, the 平面詳細図 ...) are each on a thread of their own, and
// a step hands its turn on only where it waits for the workers. Never two of them at once: the document, the store and OCCT
// in this process are used as by one thread, and the hand-over is under a lock (what one wrote, the next reads).
//
// What a step makes does not depend on the turns: a drawing is made of the document and of what the store keeps by key, and
// what is kept under a key is the same whoever made it. A thing two steps ask for is made by the first (Making): the other
// waits, and is given it.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "DrawHiddenJobs.h"
#include "DrawKeys.h"
#include "DrawMemo.h"

namespace sbr::draw::detail {

// The steps, each once, in turns (inside a step: its own steps, as part of the ones on the way). false: none was begun (one
// thread, no worker program, no store): the caller does each itself. A step that throws is only not done: the caller sees that
// it left nothing, and does it itself (there it throws as it would have).
bool together(const std::vector<std::function<void()>>& steps);
// Whether this thread is a step's.
bool inTogether();
// In a step: the turn handed on until `ready` (asked by whoever has the turn).
void waitUntil(std::function<bool()> ready);
// In a step whose workers these are: the ticket's answer, the turn handed on meanwhile. Else as WorkerPool::answer.
std::string answerInTurn(WorkerPool& pool, const WorkerPool::Ticket& ticket);
bool stepOf(const WorkerPool* pool);

// While alive, this step makes what is kept under these keys. Outside of a step: nothing.
class Making {
 public:
  Making() = default;
  explicit Making(const keys::Key& key);  // waits first while another step makes it: ask the store again after
  ~Making();
  Making(const Making&) = delete;
  Making& operator=(const Making&) = delete;
  bool begin(const keys::Key& key);  // false: another step makes it
  void end();

 private:
  std::vector<keys::Key> mine_;
};
// Waits while another step makes one of these.
void waitForMade(const std::vector<keys::Key>& keys);

// `make()` of each, in turns; an empty one: not made (see above).
template <class T>
std::vector<std::optional<T>> madeTogether(const std::vector<std::function<T()>>& makes) {
  std::vector<std::optional<T>> made(makes.size());
  std::vector<std::function<void()>> steps;
  for (std::size_t k = 0; k < makes.size(); ++k) steps.push_back([&made, &makes, k] { made[k] = makes[k](); });
  (void)together(steps);
  return made;
}

}  // namespace sbr::draw::detail
