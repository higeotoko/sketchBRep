// Lane slopewin1 (docs/lanes/slopewin1.md): the slopes a window's top edge can follow: the roof's underside over it and the
// sloped ceilings (勾配天井) of the rooms at its wall. Read from the model as it stands; the top does not follow them later.
#pragma once
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sbr/doc/Document.h"
#include "sbr/doc/OpeningShape.h"

namespace sbr::doc {
struct OpeningSlope {
  std::string under;  // "roof" | "ceiling"
  std::string name;   // for people (the roof's, the room's)
  double left = 0.0, right = 0.0;  // world z of the slope over the opening's left and right end (seen from its cut side)
};
// Those over the opening `index` of `host` that are one plane over its whole width.
std::vector<OpeningSlope> openingSlopes(const Document& document, const ObjectId& host, std::size_t index);
// The heights (over the sill, left and right) of a top edge along the lowest such slope of `under` ("roof" / "ceiling"):
// `clearance` (mm, plumb) under it, or, when not given, parallel to it with the higher end where the opening's top is now.
Result<std::pair<double, double>> openingTopUnder(const Document& document, const ObjectId& host, std::size_t index,
                                                  const std::string& under, std::optional<double> clearance);
// Of a pair sliding past each other (引違い) at most one leaf's part opens: the smaller half's area between two heights over the
// sill (its halves differ under a top edge that is not level; never read on the larger side).
double smallerHalfBetween(const OpeningShape& shape, double from, double to);
}  // namespace sbr::doc
