#pragma once
// Lane sitefix3 (docs/lanes/sitefix3.md; review8 B-12): where a person can go under the lowest floor. The parts of the
// underfloor (床下の区画) are read from the foundation as it is built in the model: its stems' plan with the 人通口 open, less
// the earth floors (土間). A part is reached when a 床下点検口 is in it. Nothing is added here; the passages that join the
// parts are generate_foundation's (passages_auto).

#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include <gp_Pnt2d.hxx>

#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;

struct UnderfloorPart {
  double areaMm2 = 0;
  gp_Pnt at;                       // a point well inside it
  std::vector<std::string> rooms;  // the rooms over it, the largest share first
  std::vector<ObjectId> roomIds;
  int hatches = 0;                 // the 床下点検口 in it
  bool dug = false;                // under a floor let down with the foundation dug (lane refbuild6fix)
};
// Lane stepcrawl1: how a place dug down is gone into from what lies beside it.
struct UnderfloorWay {
  ObjectId plan;
  int zone = 0, other = 0;  // the place's number; the other one's (0: the usual underfloor)
  std::string by;           // "passage": a 人通口 in the wall of the step; "open": over the step, where no stem stands on it; "none"
  int passage = 0;          // the 人通口's number
  double clear = 0;         // mm: the height left
  bool passable = false;
  std::string words;        // one sentence without its 「。」
};
struct UnderfloorReach {
  std::vector<UnderfloorPart> parts;  // the largest first; empty without stems that close (piers, no foundation)
  int hatches = 0;                    // over all the parts
  // Lane refbuild6fix: would the foundation made again join all the parts that are not dug? Not where its passages could not the
  // last time (a place dug down in the way, no room on the stems), nor with passages_auto off.
  bool remakingJoins = true;
  // The 人通口 (their places given by a person) round a place dug down whose hole, at the usual height, comes out beside or over
  // the floor let down there, in whole or in part: not the height it was given, so shut here.
  int overLowered = 0;
  // Lane houses6fix: the 人通口 a 防湿コンクリート laid higher (damp_proof_top_z) leaves too low: shut here. Making the foundation again
  // as it is leaves them so.
  int overFill = 0;
  // Lane stepcrawl1: the ways into the places dug down. A way over a step with less than kCrawlHeightMm left is shut here.
  std::vector<UnderfloorWay> ways;
};
UnderfloorReach underfloorReach(const Document& document);
// Lane drawreview7: whether a part inside the stems (points of it, world) is a court's ground and no underfloor: the model has
// the 1st floor's timbers (大引・床束・根太・下地合板) at the height of the stems' top, none of them over this part, and no room
// is there. Without such timbers anywhere: false (not known).
bool courtGround(const Document& document, double stemTop, const std::vector<gp_Pnt2d>& points);
// The parts nobody gets into: those without a 床下点検口; with none in the house, all but the largest one not dug.
std::vector<UnderfloorPart> underfloorUnreached(const UnderfloorReach& under);
}  // namespace sbr::doc
