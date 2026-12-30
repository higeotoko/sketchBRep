#pragma once
// Lane rebarcorner1 (docs/lanes/rebarcorner1.md): the details of the foundation's bars beside its sections, for the construction set
// (実施図) alone: where two stems meet (隅・T字・十字) and the corners of the base, seen from above; round a 人通口 and a sleeve; the
// 土間 and the porch; the list of the bars. The joints drawn are those the plan's concrete has, each named by its grid lines. A
// length is written only when it is given: without it the shape alone is drawn and 「未入力」 said. No strength is judged.

#include <string>
#include <vector>

#include <gp_Dir2d.hxx>
#include <gp_Pnt2d.hxx>

#include "sbr/doc/FoundationSections.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// Where stems meet at right angles, read from the concrete as it is.
struct StemNode {
  enum class Kind { Corner, Tee, Cross };
  Kind kind = Kind::Corner;
  gp_Pnt2d at;                       // world, the crossing of the middles
  gp_Dir2d along{1, 0};              // one of the two runs
  double through = 150, other = 150; // the widths: of the run that goes on (a corner: the wider), and of the one across it
  std::string place;                 // 「X1・Y3」
};
std::vector<StemNode> stemNodes(const Document& document, const std::string& plan);

struct RebarSheet {
  draw::View view;                   // for its spec.paperScale (1:10 where it goes on A3, else 1:20)
  std::vector<BarDetail> parts;      // each drawing on it with the bars it is drawn from (for barFaults)
};
std::vector<RebarSheet> rebarDetailSheets(const Document& document);
// 「鉄筋の一覧」: each bar given, its size, where, its shape and its ends. The comparison with the notice is the 基礎の配筋表's.
draw::Table rebarListTable(const Document& document);
}  // namespace sbr::doc
