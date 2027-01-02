// Lane drawspeed1 (docs/lanes/drawspeed1.md): see DrawTogether.h.
#include "DrawTogether.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <list>
#include <memory>
#include <mutex>
#include <set>
#include <system_error>
#include <thread>

#include "sbr/KeptThread.h"
#include "sbr/Probe.h"
#include "sbr/doc/Document.h"
#include "sbr/draw/Drawing.h"

namespace sbr::draw::detail {
namespace {
struct Step {
  const std::function<void()>* work = nullptr;
  std::function<bool()> ready;  // what it waits for (empty: nothing)
  KeptThread thread;
  bool begun = false, done = false;
};
// The steps on the way. All but `going` (and the hand-over by it) is touched by the one whose turn it is.
struct Turns {
  WorkerPool* pool = nullptr;
  memo::Store* store = nullptr;
  const std::atomic<bool>* stop = nullptr;
  std::list<Step*> steps;  // the order they are asked in: a step's own steps after it, before the next one's
  std::set<keys::Key> making;
  std::size_t enough = 6;  // jobs in the line: no further step is begun (each holds its bodies as bytes)

  std::mutex lock;
  std::condition_variable wake;
  Step* going = nullptr;
};
thread_local Turns* tTurns = nullptr;
thread_local Step* tStep = nullptr;

void run(Turns& turns, Step& step);

// The first in the order that can go on. None: a job of the line is worked out here, or the next answer waited for.
Step& nextOf(Turns& turns) {
  for (;;) {
    const std::size_t seen = turns.pool->answers();
    const bool more = turns.pool->inLine() < turns.enough;
    for (Step* s : turns.steps) {
      if (s->done) continue;
      if (s->begun ? !s->ready || s->ready() : more) return *s;
    }
    turns.pool->help(seen);
  }
}
void give(Turns& turns, Step& to) {
  if (!to.begun) {
    to.begun = true;
    try {
      to.thread = KeptThread([&turns, &to] { run(turns, to); });  // (begins when it is given its turn, below)
    } catch (const std::system_error&) {  // no thread to be had: not done, the caller does it
      to.done = true;
      give(turns, nextOf(turns));
      return;
    }
  }
  {
    std::lock_guard<std::mutex> l(turns.lock);
    turns.going = &to;
  }
  turns.wake.notify_all();
}
void run(Turns& turns, Step& step) {
  {
    std::unique_lock<std::mutex> l(turns.lock);  // (what the one before wrote)
    turns.wake.wait(l, [&] { return turns.going == &step; });
  }
  tTurns = &turns, tStep = &step;
  {
    const memo::Borrow borrowed(turns.store);
    const doc::KeptStopScope stopped(turns.stop);
    try {
      (*step.work)();
    } catch (...) {
      // Not done: done again where it is asked for, and fails there as it would have.
    }
  }
  tTurns = nullptr, tStep = nullptr;
  step.done = true;
  give(turns, nextOf(turns));
}
}  // namespace

bool inTogether() { return tStep != nullptr; }
bool stepOf(const WorkerPool* pool) { return tStep && pool && tTurns->pool == pool; }

void waitUntil(std::function<bool()> ready) {
  if (!tStep || ready()) return;
  Turns& turns = *tTurns;
  Step& self = *tStep;
  self.ready = std::move(ready);
  Step& next = nextOf(turns);
  if (&next != &self) {
    give(turns, next);
    std::unique_lock<std::mutex> l(turns.lock);
    turns.wake.wait(l, [&] { return turns.going == &self; });
  }
  self.ready = nullptr;
}

std::string answerInTurn(WorkerPool& pool, const WorkerPool::Ticket& ticket) {
  if (stepOf(&pool)) waitUntil([&] { return pool.answered(ticket); });
  return pool.answer(ticket);
}

bool together(const std::vector<std::function<void()>>& works) {
  if (works.empty()) return true;
  std::list<Step> steps;
  for (const auto& w : works) steps.emplace_back().work = &w;
  const auto all = [&steps] { return std::all_of(steps.begin(), steps.end(), [](const Step& s) { return s.done; }); };
  const auto go = [&](Turns& turns) {
    auto at = std::next(std::find(turns.steps.begin(), turns.steps.end(), tStep));
    for (Step& s : steps) turns.steps.insert(at, &s);
    waitUntil(all);
    for (Step& s : steps) {
      turns.steps.remove(&s);
      if (s.thread.joinable()) s.thread.join();
    }
  };
  if (tStep) {  // the store of a step's own making (a helper's) has no part in the turns
    if (memo::current() != tTurns->store) return false;
    go(*tTurns);
    return true;
  }
  memo::Store* const store = memo::current();
  if (!store || drawingThreads() <= 1) return false;
  WorkerPool* const pool = workersOf(*store);
  if (!pool) return false;
  SBR_PROBE("steps together");
  Turns turns;
  turns.pool = pool, turns.store = store;
  turns.stop = doc::KeptStopScope::current();
  turns.enough = 2 * static_cast<std::size_t>(drawingThreads());
  Step self;
  self.begun = true;
  turns.steps.push_back(&self);
  turns.going = &self;
  tTurns = &turns, tStep = &self;
  go(turns);
  tTurns = nullptr, tStep = nullptr;
  return true;
}

Making::Making(const keys::Key& key) {
  if (!tStep) return;
  waitForMade({key});
  (void)begin(key);
}
Making::~Making() { end(); }
bool Making::begin(const keys::Key& key) {
  if (!tStep) return true;
  if (!tTurns->making.insert(key).second) return false;
  mine_.push_back(key);
  return true;
}
void Making::end() {
  if (tStep)
    for (const keys::Key& k : mine_) tTurns->making.erase(k);
  mine_.clear();
}
void waitForMade(const std::vector<keys::Key>& keys) {
  if (!tStep || keys.empty()) return;
  const Turns& turns = *tTurns;
  waitUntil([&] { return std::none_of(keys.begin(), keys.end(), [&](const keys::Key& k) { return turns.making.count(k) > 0; }); });
}

}  // namespace sbr::draw::detail
