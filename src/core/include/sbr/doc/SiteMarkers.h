#pragma once
// Lane refcompare2 (docs/lanes/refcompare2.md): the site's boundary as the 敷地面積求積図 writes it: its points (K1, K2 ... in the
// outline's order) with the kind of the marker (境界標・杭) at each, and its sides with their name, length and what lies beyond.
// The points, sides and roads are the registered site boundary's and its roads' (the 配置図's source); only the marker is an
// input: the person's, from the survey. Without it: 未入力, never guessed.
//
// Kept as JSON in the settings (DocumentSettings::siteMarkers), one undo step per change:
//   {"points": [{"at": [x, y] mm, "marker": "concrete", "note": "..."}], "source": "..."}
#include <string>
#include <vector>

#include <gp_Pnt.hxx>

#include "sbr/Types.h"

namespace sbr::doc {

class Document;

// concrete コンクリート杭 / stone 石杭 / plastic プラスチック杭 / metal 金属標（プレート） / nail 金属鋲 / carved 刻印 / none 境界標なし /
// other (its words in the note).
const std::vector<std::pair<std::string, std::string>>& siteMarkerKinds();
std::string siteMarkerLabel(const std::string& kind);

struct SiteBoundaryRow {
  std::string name;               // K1 ...
  gp_Pnt at, next;                // the point and the following one (world)
  std::string marker, note;       // as given; empty marker: 未入力
  double lengthMm = 0.0;          // of the side from `at` to `next`, in plan
  bool road = false;
  std::string roadKind;           // of a road's side: as registered
  double roadWidthMm = 0.0;       // 0: not given
  std::string sideName() const { return road ? "道路境界線" : "隣地境界線"; }
  std::string beyond() const;     // 「隣地」, or 「法42条1項1号道路　幅員 4.00 m」
  std::string markerWords() const;  // its kind (and note), or 未入力
};
struct SiteBoundaryRows {
  std::vector<SiteBoundaryRow> rows;  // empty: no site boundary
  int unmatched = 0;                  // markers kept whose point is no longer on the outline
  std::string source;                 // of the markers
};
SiteBoundaryRows siteBoundaryRows(const Document& document);

// Checked against the document's boundary: a row gives its point as "at" (within 10 mm of a point of the outline) or as "point"
// (its number: 1 = K1).
Result<std::string> normalizeSiteMarkers(const Document& document, const std::string& json);
std::string siteMarkersJson(const Document& document);  // for the AI: the rows as they are on the sheet

}  // namespace sbr::doc
