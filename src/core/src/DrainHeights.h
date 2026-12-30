#pragma once
// Lane drawfix3: how high a drain is along its way. A line drawn level is only where the pipe goes in plan: with its slope given and
// the 管底 of the ます it comes to (given, or worked out down the site's pipes), its height is worked out; without them it is 未入力,
// and nothing is measured from the height the line happens to be drawn at. A line drawn with its fall is as it is drawn, and a
// pipe under pressure (給水・給湯・ガス) needs no fall.
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

namespace sbr::doc {
class Document;
struct PipeRun;

struct DrainHeights {
  std::vector<gp_Pnt> points;  // the run's, with its heights where they could be worked out
  bool worked = false;         // worked out from the slope and the 管底
  std::string open;            // 「勾配・ますの管底」: what is wanting for them; empty: the heights are known
};
DrainHeights drainHeights(const Document& document, const PipeRun& run);
}  // namespace sbr::doc
