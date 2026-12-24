#pragma once
// Lane sitefix3 (docs/lanes/sitefix3.md; review8 B-12): where a person can go under the lowest floor. The parts of the
// underfloor (床下の区画) are read from the foundation as it is built in the model: its stems' plan with the 人通口 open, less
// the earth floors (土間). A part is reached when a 床下点検口 is in it. Nothing is added here; the passages that join the
// parts are generate_foundation's (passages_auto).

#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;

struct UnderfloorPart {
  double areaMm2 = 0;
  gp_Pnt at;                       // a point well inside it
  std::vector<std::string> rooms;  // the rooms over it, the largest share first
  std::vector<ObjectId> roomIds;
  int hatches = 0;                 // the 床下点検口 in it
};
struct UnderfloorReach {
  std::vector<UnderfloorPart> parts;  // the largest first; empty without stems that close (piers, no foundation)
  int hatches = 0;                    // over all the parts
};
UnderfloorReach underfloorReach(const Document& document);
}  // namespace sbr::doc
