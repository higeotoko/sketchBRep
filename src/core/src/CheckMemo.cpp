#include "CheckMemo.h"

#include <BinTools.hxx>
#include <TopLoc_Location.hxx>
#include <TopoDS_TShape.hxx>
#include <gp_Trsf.hxx>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <sstream>
#include <unordered_map>

namespace sbr::construction::checkmemo {
namespace {
// Bounds on what is kept (a long session of edits): past them the table is emptied and filled again. The shapes' ids
// are never given out twice (a counter), so an answer kept under an id of a forgotten shape can never be taken for
// another shape's.
constexpr std::size_t kMaxShapes = 12000;           // shapes held by their TShape in one check (each one's id)
constexpr std::size_t kMaxContentBytes = 128u << 20;  // the interned bytes
constexpr std::size_t kMaxAnswers = 300000;          // answers in each store (a check of a house asks ~15,000)

struct State {
  std::mutex lock;
  std::atomic<int> on{-1};  // -1: not read from SBR_CHECK_MEMO yet
  std::uint64_t nextId = 1;
  // A shape's content (forward, at its own place) to its id; the TShape (held, so its address is not reused) to the id.
  std::unordered_map<std::string, std::uint64_t> content;
  std::size_t contentBytes = 0;
  struct Held {
    TopoDS_Shape shape;
    std::uint64_t id;
  };
  std::unordered_map<const TopoDS_TShape*, Held> byTShape;
  std::unordered_map<std::string, bool> yesNo;
  std::unordered_map<std::string, double> numbers;
  std::unordered_map<std::string, Shared> shared;
  std::unordered_map<std::string, Bnd_OBB> boxes;
  Counts counts;
};
State& state() {
  static State s;
  return s;
}

void append(std::string& out, const void* data, std::size_t size) { out.append(static_cast<const char*>(data), size); }

std::uint64_t contentId(State& s, const TopoDS_Shape& shape) {
  const TopoDS_TShape* key = shape.TShape().get();
  {
    std::lock_guard<std::mutex> guard(s.lock);
    if (const auto it = s.byTShape.find(key); it != s.byTShape.end()) return it->second.id;
  }
  // The TShape alone: forward, at no place (the shape's own placement and orientation go in the key beside the id).
  TopoDS_Shape bare = shape.Located(TopLoc_Location());
  bare.Orientation(TopAbs_FORWARD);
  const auto started = std::chrono::steady_clock::now();
  std::ostringstream o(std::ios::out | std::ios::binary);
  BinTools::Write(bare, o, false, false, BinTools_FormatVersion_CURRENT);
  std::string bytes = o.str();
  std::lock_guard<std::mutex> guard(s.lock);
  ++s.counts.shapesWritten;
  s.counts.writeMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
  if (const auto it = s.byTShape.find(key); it != s.byTShape.end()) return it->second.id;
  if (s.byTShape.size() >= kMaxShapes) s.byTShape.clear();
  if (s.contentBytes + bytes.size() > kMaxContentBytes) s.content.clear(), s.contentBytes = 0;
  auto [it, fresh] = s.content.try_emplace(std::move(bytes), 0);
  if (fresh) {
    it->second = s.nextId++;
    s.contentBytes += it->first.size();
  }
  s.byTShape.emplace(key, State::Held{bare, it->second});
  return it->second;
}

template <class T>
T rememberIn(std::unordered_map<std::string, T> State::*store, const char* table, const std::string& key,
             const std::function<T()>& make) {
  State& s = state();
  if (!enabled() || key.empty()) return make();
  std::string full = table;
  full.push_back('\0');
  full += key;
  {
    std::lock_guard<std::mutex> guard(s.lock);
    ++s.counts.asked;
    auto& map = s.*store;
    if (const auto it = map.find(full); it != map.end()) {
      ++s.counts.kept;
      return it->second;
    }
  }
  T value = make();
  std::lock_guard<std::mutex> guard(s.lock);
  auto& map = s.*store;
  if (map.size() >= kMaxAnswers) map.clear();
  map.emplace(std::move(full), value);
  return value;
}
}  // namespace

namespace {
thread_local int passDepth = 0;
}
Pass::Pass() {
  if (passDepth++ > 0) return;
  // A new check: the shapes are read again (their ids by their bytes; the answers stay, kept by those ids).
  State& s = state();
  std::lock_guard<std::mutex> guard(s.lock);
  s.byTShape.clear();
}
Pass::~Pass() { --passDepth; }

bool enabled() {
  State& s = state();
  int on = s.on.load();
  if (on < 0) {
    const char* env = std::getenv("SBR_CHECK_MEMO");
    on = env && std::strcmp(env, "0") == 0 ? 0 : 1;
    s.on.store(on);
  }
  return on == 1;
}

void setEnabled(bool on) { state().on.store(on ? 1 : 0); }

void clear() {
  State& s = state();
  std::lock_guard<std::mutex> guard(s.lock);
  s.content.clear();
  s.contentBytes = 0;
  s.byTShape.clear();
  s.yesNo.clear();
  s.numbers.clear();
  s.shared.clear();
  s.boxes.clear();
  s.counts = {};
}

Counts counts() {
  State& s = state();
  std::lock_guard<std::mutex> guard(s.lock);
  return s.counts;
}

std::string shapeKey(const TopoDS_Shape& shape) {
  if (shape.IsNull() || !enabled()) return {};
  State& s = state();
  std::string out;
  const std::uint64_t id = contentId(s, shape);
  append(out, &id, sizeof id);
  const char orientation = static_cast<char>(shape.Orientation());
  out.push_back(orientation);
  // The placement: the numbers of the whole transformation the shape's location makes (form, scale, matrix, translation).
  const gp_Trsf t = shape.Location().Transformation();
  const int form = static_cast<int>(t.Form());
  append(out, &form, sizeof form);
  const double scale = t.ScaleFactor();
  append(out, &scale, sizeof scale);
  for (int r = 1; r <= 3; ++r)
    for (int c = 1; c <= 4; ++c) {
      const double v = t.Value(r, c);
      append(out, &v, sizeof v);
    }
  return out;
}

std::string bits(std::initializer_list<double> values) {
  std::string out;
  for (const double v : values) append(out, &v, sizeof v);
  return out;
}

bool remember(const char* table, const std::string& key, const std::function<bool()>& make) {
  return rememberIn<bool>(&State::yesNo, table, key, make);
}
double remember(const char* table, const std::string& key, const std::function<double()>& make) {
  return rememberIn<double>(&State::numbers, table, key, make);
}
Shared remember(const char* table, const std::string& key, const std::function<Shared()>& make) {
  return rememberIn<Shared>(&State::shared, table, key, make);
}
Bnd_OBB remember(const char* table, const std::string& key, const std::function<Bnd_OBB()>& make) {
  return rememberIn<Bnd_OBB>(&State::boxes, table, key, make);
}
}  // namespace sbr::construction::checkmemo
