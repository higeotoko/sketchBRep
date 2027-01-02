#pragma once
// Lane drawfix3: a foundation's stems as they are in its concrete: which one a point is in, how high and how wide it is there, and
// whether it is on the house's outside. Never by its width: an outer and an interior stem may be as wide as each other.
#include <memory>
#include <optional>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>

#include "sbr/doc/Document.h"

namespace sbr::doc {

class FoundationStems {
 public:
  // `foundation`: the plan's root (it has the attribute foundation_plan).
  FoundationStems(const Document& document, const ObjectId& foundation);
  struct Here {
    double low = 0, top = 0, width = 0;  // world z; mm across it
    std::optional<bool> outer;           // none: the stems do not close round the house, it cannot be told
  };
  // The stem at `p`, or the one that stands over it (in the base under it), crossed by a line `way`. None: there is none.
  std::optional<Here> at(const gp_Pnt& p, const gp_Dir& way) const;
  // Whether a place in plan is within the outer faces of the stems (or on the mat). None: they do not close.
  std::optional<bool> within(double x, double y) const;

 private:
  struct Solids;
  std::shared_ptr<Solids> stems_, slabs_;
  std::vector<std::vector<gp_Pnt2d>> outlines_;
  bool closed_ = false;
};
// docs/lanes/codereview17.md: the corners of a mat's stems whose drawing of the slab's bars cannot be made since the slab's outline cannot be
// read (no slab's body, and the outer stems do not close); 0: it can. (RebarJoints.cpp)
int unreadMatCorners(const Document& document, const ObjectId& foundation);
}  // namespace sbr::doc
