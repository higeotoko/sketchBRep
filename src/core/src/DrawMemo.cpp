// Lane perfdrawings2 (docs/lanes/perfdrawings2.md): see DrawMemo.h.
#include "DrawMemo.h"

#include <sstream>

#include <BinTools_ShapeSet.hxx>
#include <TopLoc_Location.hxx>

namespace sbr::draw::memo {

namespace {
thread_local Store* tStore = nullptr;
}

Store* current() { return tStore; }

Use::Use(std::shared_ptr<Store> store, const keys::Key& model, const doc::Document* document) : store_(std::move(store)) {
  if (!store_) return;
  store_->model = model;
  store_->document = document;
  store_->full = false;
  outer_ = tStore;
  tStore = store_.get();
}
Use::~Use() {
  if (!store_) return;
  tStore = outer_;
  Store& s = *store_;
  s.document = nullptr;
  s.copies = {};  // lane perf5: for this use alone, as its workers
  s.rays = {};
  s.workers.reset();
  if (!s.full) return;
  s.views.sweep(s.run);
  s.hiddenLines.sweep(s.run);
  s.sections.sweep(s.run);
  s.parts.sweep(s.run);
  s.papers.sweep(s.run);
  s.bounds.sweep(s.run);
  s.others.sweep(s.run);
  s.opened.sweep(s.run);
  s.shapes.sweep(s.run);
  ++s.run;
}

Borrow::Borrow(Store* store) : outer_(tStore) { tStore = store; }
Borrow::~Borrow() { tStore = outer_; }
Pause::Pause() : outer_(tStore) { tStore = nullptr; }
Pause::~Pause() { tStore = outer_; }

keys::Key shapeToken(Store& store, const TopoDS_Shape& shape) {
  keys::Hasher h;
  keys::add(h, "shape");
  const void* address = shape.TShape().get();
  h.word(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(address)));
  keys::add(h, shape.Location().Transformation());
  keys::add(h, static_cast<int>(shape.Orientation()));
  // Held under its address: while the store names it, no other shape can be at that address.
  keys::Hasher pin;
  pin.word(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(address)));
  const keys::Key pinKey = pin.key();
  if (!store.shapes.find(pinKey, store.run)) store.shapes.put(pinKey, shape, store.run);
  return h.key();
}

keys::Key shapeContentKey(const TopoDS_Shape& shape) {
  keys::Hasher h;
  keys::add(h, "content");
  if (shape.IsNull()) return h.key();
  std::ostringstream out(std::ios::out | std::ios::binary);
  BinTools_ShapeSet set;
  set.SetWithTriangles(Standard_False);  // the geometry and topology only: a mesh made for the screen is not the shape
  set.Add(shape);
  set.Write(out);
  set.Write(shape, out);
  const std::string bytes = out.str();
  h.bytes(bytes.data(), bytes.size());
  return h.key();
}

}  // namespace sbr::draw::memo
