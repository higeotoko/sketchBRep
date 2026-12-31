// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): what the drawings were made of, kept by what went in.
//
// A drawing set made again after a small change makes only what changed. Nothing here guesses what a drawing reads of
// the model: each thing kept is the result of a step that reads nothing but what is in its key, and the key is all of
// that, bit for bit:
//  - a view (makeView): the whole ViewSpec, of one model and its settings (the key the user of the store gives);
//  - the hidden lines of a view (the heavy part of makeView): the bodies put before the viewer, each by the shape it
//    is (the model's own shape and where it stands, or the part of it kept behind the cut), in their order, and the
//    way they are looked at;
//  - an object's cut by a view's plane, and the part of it kept: the shape and the plane / the box;
//  - a paper laid out (layoutSheetWithTables, and layoutSheet through it): the view, the tables and the SheetSpec,
//    every field (DrawKeys.h). (A table's own sheet and its pages are quick to lay out: made each time.)
// Everything else of makeView and of the drawing set (the words, the marks, the tables: all that reads the model
// through the schedules) is made again each time, so a change of the model is never missed: when it leads to the same
// bodies, the hidden lines are the ones kept; when it leads to the same view and tables, the paper is the one kept.
//
// A store is used by one thread at a time (the drawing set's cache locks its place while it makes the set).
#pragma once

#include <any>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>

#include "DrawKeys.h"
#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::draw::detail {
class WorkerPool;  // DrawHiddenJobs.h
}
namespace sbr::draw::memo {

// How much was made and how much was given again, since the store was made (tests, the lane's record).
struct Counts {
  int viewsMade = 0, viewsKept = 0;
  int hiddenLinesMade = 0, hiddenLinesKept = 0;
  int cutsMade = 0, cutsKept = 0;
  int papersMade = 0, papersKept = 0;
};

struct HiddenLines {
  std::vector<Item> visible, hidden;
};
struct KeptPart {  // an object's part behind the cut (BRepAlgoAPI_Common with the view's box)
  bool done = false;
  TopoDS_Shape shape;
};

template <class V>
class Kept {
 public:
  const V* find(const keys::Key& key, std::uint64_t run) {
    const auto it = map_.find(key);
    if (it == map_.end()) return nullptr;
    it->second.run = run;
    return &it->second.value;
  }
  // Lane drawspeed1: what is kept under the key already stays (the same: a key is all that went in): another step of the
  // set may be holding it.
  const V& put(const keys::Key& key, V value, std::uint64_t run) {
    const auto [it, first] = map_.try_emplace(key);
    if (first) it->second.value = std::move(value);
    it->second.run = run;
    return it->second.value;
  }
  // What was not asked for in this run or the one before goes.
  void sweep(std::uint64_t run) {
    for (auto it = map_.begin(); it != map_.end();) it = it->second.run + 1 < run ? map_.erase(it) : std::next(it);
  }
  std::size_t size() const { return map_.size(); }

 private:
  struct Entry {
    V value;
    std::uint64_t run = 0;
  };
  std::map<keys::Key, Entry> map_;
};

struct Store {
  keys::Key model;  // the model and settings the views are of
  const doc::Document* document = nullptr;  // the document they are made of in this use (none: no view is kept)
  std::uint64_t run = 1;
  // Whether this use asked for everything it keeps (the drawing set planned its drawings anew): only then does what was
  // not asked for age (a set made of the drawings planned before does not ask for the views they were made of).
  bool full = false;
  Counts counts;
  Kept<std::shared_ptr<const Result<View>>> views;
  Kept<HiddenLines> hiddenLines;
  Kept<std::pair<bool, std::vector<Item>>> sections;  // an object's cut by a plane: whether it was worked out, its lines
  Kept<KeptPart> parts;
  Kept<std::shared_ptr<const Result<Sheet>>> papers;
  Kept<std::array<double, 7>> bounds;  // a body's box before a viewer (void, x0..z1)
  Kept<std::any> others;               // what one place keeps for itself (the type is the place's own)
  // Lane perf5: the walls with the openings over and under a plan's cut opened through it (makeViewNow, openThrough), by the
  // wall and its openings: made anew for each plan they were another shape each time, and no hidden line of a second plan
  // of the storey was the one kept.
  Kept<TopoDS_Shape> opened;
  // Lane perf5: a body's own copy, by its key: read for its box, its cuts and its hidden lines, and never changed (nothing
  // of the model is shared with it). For the time of one use: gone with it.
  Kept<TopoDS_Shape> copies;
  // Lane drawspeed1: a body made ready for the rays of seenFromViewer (DrawingSeen.cpp), by the body: for this use alone too.
  Kept<std::any> rays;
  std::shared_ptr<detail::WorkerPool> workers;  // lane perf5: of this use (detail::workersOf)
  // The model's shapes named in a key, held so that the name (the shape's address) is not given to another shape.
  Kept<TopoDS_Shape> shapes;
};

// The store makeView and the layout use on this thread (none: everything is made).
Store* current();
// While alive: `store` is the thread's, its views those of `model` (views of another model are not given).
class Use {
 public:
  Use(std::shared_ptr<Store> store, const keys::Key& model, const doc::Document* document);
  ~Use();
  Use(const Use&) = delete;
  Use& operator=(const Use&) = delete;

 private:
  std::shared_ptr<Store> store_;
  Store* outer_ = nullptr;
};
// Lane perfdrawings3: `store` is this thread's while alive, as it is another's (a view made on a thread of its own for the
// thread that uses the store, while that one waits: prepareHiddenLines). Nothing else of the store is changed.
class Borrow {
 public:
  explicit Borrow(Store* store);
  ~Borrow();
  Borrow(const Borrow&) = delete;
  Borrow& operator=(const Borrow&) = delete;

 private:
  Store* outer_ = nullptr;
};
// No store on this thread while alive (a step that must not keep or be given anything).
class Pause {
 public:
  Pause();
  ~Pause();

 private:
  Store* outer_ = nullptr;
};

// A model's shape as a key: the shape it shares (its address, held by the store) and where it stands. The same key:
// the same geometry. Shapes are never changed once made (the document compares them the same way).
keys::Key shapeToken(Store& store, const TopoDS_Shape& shape);
// A shape made on the way (no address to know it by): by all it holds (the exact binary form).
keys::Key shapeContentKey(const TopoDS_Shape& shape);

}  // namespace sbr::draw::memo
