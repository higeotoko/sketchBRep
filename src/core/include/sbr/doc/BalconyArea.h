#pragma once
// Lane smallfix6 (docs/lanes/smallfix6.md): the part of a balcony (kind=balcony, docs/163・167・168) counted in the
// building area (令2条1項2号).
//
// The rule is the canopy's and the porch's (Porch.h, 神奈川県 建築基準法取扱基準 図2-8・2-9): a balcony standing out
// 1 m or more from the wall's centre line (はね出し縁の類) counts inside the lines 1 m back from "its ends" - the front
// and both sides (令2条1項2号「その端から」), not the front alone as docs/168 had it. A side against the building (the
// building's wall lines go on past it) is not an end. On posts (docs/167), what the posts' centre lines enclose counts:
// the posts stand at the far corners, so every end is cut at their centre lines (half a post in), the overhang past them
// being under 1 m (図2-9).
//
// It works on the floor's outline (straight, or an L round a corner, docs/168): the outline less a band along each end
// (1 m, or half a post), so a short leg's end band reaches round the corner as the rule says. For a straight balcony this
// is the same as eavesCountedCells (tested).

#include <optional>
#include <vector>
#include <gp_Pnt.hxx>
#include "sbr/doc/Document.h"
#include "sbr/doc/Porch.h"

namespace sbr::doc {

struct BalconyCounted {
  // The counted part's outline(s), in plan (z 0); empty when nothing lies inside the lines.
  std::vector<std::vector<gp_Pnt>> parts;
  double mm2 = 0.0;
  bool onPosts = false;
  int ends = 0, againstBuilding = 0;  // the edges away from the wall: ends, and those against the building
};

// `inBuilding` as for porchCounts (within some storey's wall lines). nullopt: not a balcony, or its sizes unreadable.
std::optional<BalconyCounted> balconyCounted(const Document& document, const Object& balcony, const PlanTest& inBuilding);

}  // namespace sbr::doc
