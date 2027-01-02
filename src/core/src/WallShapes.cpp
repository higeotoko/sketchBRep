#include "WallShapes.h"

#include <BinTools.hxx>
#include <Standard_Failure.hxx>
#include <TopAbs_ShapeEnum.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS_TShape.hxx>

#include <Message_ProgressScope.hxx>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <map>
#include <mutex>
#include <numeric>
#include <sstream>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <variant>

#include "sbr/KeptThread.h"
#include "sbr/Probe.h"
#include "sbr/geom/Progress.h"

namespace sbr::doc::wallshapes {
namespace {

int threadsAtFirst() {
  if (const char* given = std::getenv("SBR_WALL_THREADS"))
    if (const int n = std::atoi(given); n > 0) return std::min(n, 64);
  return static_cast<int>(std::clamp(std::thread::hardware_concurrency(), 1u, 8u));
}
std::atomic<int>& threadCount() {
  static std::atomic<int> count{threadsAtFirst()};
  return count;
}

// On the other threads: stops the kernel when the flag is up.
class StopFlag : public geom::CancellableProgress {
 public:
  explicit StopFlag(const std::atomic<bool>& up) : up_(up) {}

 protected:
  Standard_Boolean UserBreak() override { return up_.load() ? Standard_True : Standard_False; }
  void Show(const Message_ProgressScope&, const Standard_Boolean) override {}

 private:
  const std::atomic<bool>& up_;
};

bool make(Object& wall, const RegenContext& context) {
  SBR_PROBE("a wall made");
  return rebuild(wall, context) && !wall.shape.IsNull() && TopExp_Explorer(wall.shape, TopAbs_SOLID).More();
}

// Whether the recipe is one a thread of its own may be given: rectangles, polygons, shapes and Booleans of them, extruded.
// (Anything else, e.g. a component, reads more than the recipe.) `held`: the operands and shapes it is made of.
bool standsAlone(const Recipe& recipe, std::vector<const void*>& held) {
  for (const Modifier& m : recipe.modifiers)
    if (std::holds_alternative<HoleOp>(m) || std::holds_alternative<ImprintOp>(m) || std::holds_alternative<SplitOp>(m)) return false;
  if (std::holds_alternative<RectangleProfile>(recipe.base) || std::holds_alternative<PolygonProfile>(recipe.base)) return true;
  if (const auto* shape = std::get_if<ImportedShape>(&recipe.base)) {
    if (!shape->shape.IsNull()) held.push_back(shape->shape.TShape().get());
    return true;
  }
  const auto* boolean = std::get_if<BooleanFeature>(&recipe.base);
  if (!boolean) return false;
  for (const BooleanOperand& operand : boolean->operands) {
    if (!operand.recipe) return false;
    held.push_back(operand.recipe.get());
    if (!standsAlone(*operand.recipe, held)) return false;
  }
  return true;
}

// The walls in groups that share nothing, the group with the most to do first (by its operands).
std::vector<std::vector<Object*>> apart(const std::vector<Object*>& walls, std::vector<Object*>& here) {
  std::vector<std::size_t> group(walls.size());
  std::iota(group.begin(), group.end(), std::size_t{0});
  const auto rootOf = [&](std::size_t i) {
    while (group[i] != i) i = group[i] = group[group[i]];
    return i;
  };
  std::unordered_map<const void*, std::size_t> holder;
  std::vector<std::size_t> work(walls.size(), 0);
  std::vector<bool> alone(walls.size(), true);
  for (std::size_t i = 0; i < walls.size(); ++i) {
    std::vector<const void*> held;
    alone[i] = standsAlone(walls[i]->recipe, held);
    work[i] = held.size() + 1;
    for (const void* p : held) {
      const auto [at, first] = holder.emplace(p, i);
      if (!first) group[rootOf(i)] = rootOf(at->second);
    }
  }
  std::unordered_map<std::size_t, std::size_t> place;
  std::vector<std::vector<Object*>> out;
  std::vector<std::size_t> total;
  std::unordered_map<std::size_t, bool> stays;  // a group with a wall that is not to leave this thread: none of it does
  for (std::size_t i = 0; i < walls.size(); ++i)
    if (!alone[i]) stays[rootOf(i)] = true;
  for (std::size_t i = 0; i < walls.size(); ++i) {
    const std::size_t root = rootOf(i);
    if (stays.count(root)) {
      here.push_back(walls[i]);
      continue;
    }
    const auto [at, first] = place.emplace(root, out.size());
    if (first) {
      out.emplace_back();
      total.push_back(0);
    }
    out[at->second].push_back(walls[i]);
    total[at->second] += work[i];
  }
  std::vector<std::size_t> order(out.size());
  std::iota(order.begin(), order.end(), std::size_t{0});
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return total[a] > total[b]; });
  std::vector<std::vector<Object*>> sorted;
  sorted.reserve(out.size());
  for (const std::size_t i : order) sorted.push_back(std::move(out[i]));
  return sorted;
}

// --- a recipe as bytes ---------------------------------------------------------------------------------------------
class Bytes {
 public:
  template <class T>
  void raw(const T& value) {
    static_assert(std::is_arithmetic_v<T>);
    out_.append(reinterpret_cast<const char*>(&value), sizeof value);
  }
  void triple(const gp_XYZ& v) { raw(v.X()), raw(v.Y()), raw(v.Z()); }
  void text(const std::string& s) {
    raw(static_cast<std::uint64_t>(s.size()));
    out_ += s;
  }
  bool recipe(const Recipe& r) {
    raw(static_cast<std::uint32_t>(r.base.index()));
    if (const auto* rectangle = std::get_if<RectangleProfile>(&r.base)) {
      triple(rectangle->plane.origin.XYZ()), triple(rectangle->plane.normal.XYZ()), triple(rectangle->plane.xDir.XYZ());
      raw(rectangle->width), raw(rectangle->height);
      raw(rectangle->dropStart), raw(rectangle->dropEnd);  // lane slopewin1
    } else if (const auto* polygon = std::get_if<PolygonProfile>(&r.base)) {
      raw(static_cast<std::uint64_t>(polygon->points.size()));
      for (const gp_Pnt& p : polygon->points) triple(p.XYZ());
    } else if (const auto* shape = std::get_if<ImportedShape>(&r.base)) {
      if (shape->shape.IsNull()) return false;
      std::ostringstream written(std::ios::out | std::ios::binary);
      BinTools::Write(shape->shape, written, Standard_False, Standard_False, BinTools_FormatVersion_CURRENT);
      text(written.str());
    } else if (const auto* boolean = std::get_if<BooleanFeature>(&r.base)) {
      raw(static_cast<std::int32_t>(boolean->kind));
      raw(static_cast<std::uint64_t>(boolean->operands.size()));
      for (const BooleanOperand& operand : boolean->operands) {
        if (!operand.recipe) return false;
        raw(static_cast<std::int32_t>(operand.placement.Form()));
        raw(operand.placement.ScaleFactor());
        for (int row = 1; row <= 3; ++row)
          for (int column = 1; column <= 4; ++column) raw(operand.placement.Value(row, column));
        if (!recipe(*operand.recipe)) return false;
      }
    } else {
      return false;
    }
    raw(static_cast<std::uint64_t>(r.modifiers.size()));
    for (const Modifier& m : r.modifiers) {
      const auto* extrude = std::get_if<ExtrudeOp>(&m);
      if (!extrude) return false;
      raw(extrude->distance);
    }
    return true;
  }
  std::string take() { return std::move(out_); }

 private:
  std::string out_;
};

// --- the walls of the last trial -----------------------------------------------------------------------------------
struct Tried {
  std::mutex mutex;
  std::map<std::string, TopoDS_Shape> before, now;  // of the trial before and of this one
  std::map<std::string, ObjectId> takenBy;          // of `now`: the wall it was given to
  std::atomic<long long> taken{0};

  // (`mutex` held.) A wall of the last trial, given to `wall`: to one wall alone, however often its stages ask for it.
  bool give(const std::string& key, Object& wall) {
    const auto it = now.find(key);
    if (it == now.end() || takenBy.emplace(key, wall.id).first->second != wall.id) return false;
    wall.shape = it->second;
    ++taken;
    return true;
  }
};
Tried& tried() {
  static Tried t;
  return t;
}
thread_local int trialDepth = 0;

}  // namespace

std::string contentOf(const Recipe& recipe) {
  Bytes bytes;
  return bytes.recipe(recipe) ? bytes.take() : std::string();
}

Trial::Trial() {
  if (trialDepth++ > 0) return;
  Tried& t = tried();
  const std::lock_guard<std::mutex> lock(t.mutex);
  t.takenBy.clear();
  t.before = std::move(t.now);  // a wall the same in this trial as in the last one is not made again
  t.now.clear();
}
Trial::~Trial() {
  if (--trialDepth > 0) return;
  Tried& t = tried();
  const std::lock_guard<std::mutex> lock(t.mutex);
  t.before.clear();
}
long long taken() { return tried().taken.load(); }
void forgetTrial() {
  Tried& t = tried();
  const std::lock_guard<std::mutex> lock(t.mutex);
  t.before.clear();
  t.now.clear();
  t.takenBy.clear();
}

void setThreads(int threads) { threadCount().store(std::max(1, threads)); }
int threads() { return threadCount().load(); }

namespace {
bool makeAll(const std::vector<Object*>& walls, const RegenContext& context) {
  const auto oneByOne = [&](const std::vector<Object*>& list) {
    return std::all_of(list.begin(), list.end(), [&](Object* wall) { return make(*wall, context); });
  };
  if (walls.size() < 2 || threads() < 2) return oneByOne(walls);
  std::vector<Object*> here;
  const std::vector<std::vector<Object*>> groups = apart(walls, here);
  if (!oneByOne(here)) return false;
  if (groups.empty()) return true;
  std::atomic<std::size_t> next{1};  // the heaviest group is this thread's
  std::atomic<bool> stop{false};     // a wall that cannot be made, or stopped by the user
  std::exception_ptr thrown;
  std::mutex mutex;
  std::condition_variable finished;
  std::size_t running = 0;
  const auto run = [&](std::size_t first) {
    try {
      for (std::size_t i = first; i < groups.size() && !stop.load(); i = next++)
        if (!oneByOne(groups[i])) stop.store(true);
    } catch (...) {
      const std::lock_guard<std::mutex> lock(mutex);
      if (!thrown) thrown = std::current_exception();
      stop.store(true);
    }
  };
  const auto runBeside = [&] {
    geom::setProgressIndicator(new StopFlag(stop));
    run(next++);
    geom::setProgressIndicator(nullptr);
    const std::lock_guard<std::mutex> lock(mutex);
    --running;
    finished.notify_all();
  };
  std::vector<KeptThread> others;
  const std::size_t count = std::min(groups.size(), static_cast<std::size_t>(threads()));
  others.reserve(count);
  for (std::size_t i = 1; i < count; ++i) {
    {
      const std::lock_guard<std::mutex> lock(mutex);
      ++running;
    }
    try {
      others.emplace_back(runBeside);
    } catch (const std::exception&) {  // no more threads to be had: with those there are (some may have ended already)
      const std::lock_guard<std::mutex> lock(mutex);
      --running;
      break;
    }
  }
  run(0);
  {
    // Another thread still at a heavy wall: the indicator here goes on, so that it can be stopped.
    std::unique_lock<std::mutex> lock(mutex);
    const auto done = [&] { return running == 0; };
    if (!finished.wait_for(lock, std::chrono::milliseconds(300), done)) {
      lock.unlock();
      Message_ProgressScope scope(geom::progressRange(), "", 1000);
      for (int step = 0;; ++step) {
        if (step < 950) scope.Next();
        if (geom::cancelled()) stop.store(true);
        lock.lock();
        if (finished.wait_for(lock, std::chrono::milliseconds(50), done)) break;
        lock.unlock();
      }
    }
  }
  for (KeptThread& t : others) t.join();
  if (thrown) std::rethrow_exception(thrown);
  return !stop.load();
}
}  // namespace

bool rebuildAll(const std::vector<Object*>& walls, const RegenContext& context) {
  Tried& t = tried();
  const bool trial = trialDepth > 0;
  if (!trial) {
    const std::lock_guard<std::mutex> lock(t.mutex);
    if (t.now.empty()) return makeAll(walls, context);
  }
  std::vector<Object*> left;
  std::vector<std::string> keys;
  for (Object* wall : walls) {
    std::string key = contentOf(wall->recipe);
    if (!key.empty()) {
      const std::lock_guard<std::mutex> lock(t.mutex);
      if (!trial && t.give(key, *wall)) continue;
      if (trial) {
        if (const auto it = t.now.find(key); it != t.now.end()) {
          wall->shape = it->second;
          continue;
        }
        if (const auto it = t.before.find(key); it != t.before.end()) {
          wall->shape = it->second;
          t.now.emplace(std::move(key), it->second);
          continue;
        }
      }
    }
    left.push_back(wall);
    keys.push_back(std::move(key));
  }
  if (!makeAll(left, context)) return false;
  if (trial) {
    const std::lock_guard<std::mutex> lock(t.mutex);
    for (std::size_t i = 0; i < left.size(); ++i)
      if (!keys[i].empty()) t.now.emplace(std::move(keys[i]), left[i]->shape);
  }
  return true;
}

Status rebuildOne(Object& wall, const RegenContext& context) {
  Tried& t = tried();
  const bool trial = trialDepth > 0;
  std::string key;
  {
    std::unique_lock<std::mutex> lock(t.mutex);
    if (trial || !t.now.empty()) {
      lock.unlock();
      key = contentOf(wall.recipe);
      lock.lock();
    }
    if (!key.empty()) {
      if (!trial && t.give(key, wall)) return Status::success();
      if (const auto it = t.now.find(key); trial && it != t.now.end()) {
        wall.shape = it->second;
        return Status::success();
      }
      if (trial)
        if (const auto it = t.before.find(key); it != t.before.end()) {
          wall.shape = it->second;
          t.now.emplace(std::move(key), wall.shape);
          return Status::success();
        }
    }
  }
  const Status built = rebuild(wall, context);
  if (built && trial && !key.empty() && !wall.shape.IsNull()) {
    const std::lock_guard<std::mutex> lock(t.mutex);
    t.now.emplace(std::move(key), wall.shape);
  }
  return built;
}

}  // namespace sbr::doc::wallshapes
