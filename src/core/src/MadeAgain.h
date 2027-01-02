// Lane fuzz1 (docs/lanes/fuzz1.md): an object its tool makes again with other sizes (a canopy, a balcony, a bay window, a
// porch) stays the same object. It was deleted and another one made: what named it by its id (a cantilever beam's own section
// in the frame's inputs, a saved selection, a slope going down from it) lost it without a word.
#pragma once

#include <optional>
#include <string>
#include <utility>

#include "sbr/doc/Modeler.h"

namespace sbr::doc {
// The object `make` (it returns the new one's id) makes while `was` is away, with was's id. The model is as before after this:
// the caller puts the object in place of `was` as its one change.
template <class Make>
Result<Object> madeAgain(Modeler& m, const Object& was, Make make) {
  using R = Result<Object>;
  m.history().beginGroup("Make Again");
  std::string why;
  std::optional<Object> out;
  if (const Status s = m.remove({was.id}); !s) {
    why = s.message();
  } else if (const auto made = make(); !made) {
    why = made.error();
  } else {
    out = *m.document().find(*made);
    out->id = was.id;
  }
  m.history().abortGroup();  // the old one back, in its place
  return out ? R(std::move(*out)) : R::failure(why);
}
}  // namespace sbr::doc
