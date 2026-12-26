#pragma once
#include <string>
#include <vector>

#include "sbr/doc/Object.h"

namespace sbr::doc {
class Document;

// docs/lanes/owner-small.md: 屋根ふき材の種別 (令第39条) on the drawings' tables, from the two places it can be given:
// the structure's specifications (構造の仕様, set_structural_specs roofing: free words) and the build-up chosen for a
// roof (屋根の構成, set_roof_type: its roofing). One given: that one, saying where it is from. Both given: the
// specifications' words, saying the build-up agrees, or 要確認 when they disagree (a different kind of roofing: metal /
// slate / tile, or 立平 against 横葺) or cannot be compared (the specifications' words name no kind it knows). None: 未入力.
struct RoofingText {
  std::string text;   // the table's words
  std::string state;  // 入力済み / 要確認 / 未入力
  std::string note;   // why 要確認 (empty otherwise)
};
// For these roofs (the build-ups of those that have one); none: every roof of the document.
RoofingText roofingText(const Document& document, const std::vector<const Object*>& roofs);
// The kind of a roofing's words: "金属板" / "化粧スレート" / "瓦" / "" (not known); and its way ("立平" / "横葺" / "").
std::string roofingKind(const std::string& words);
std::string roofingWay(const std::string& words);

// docs/lanes/smallrules.md (A8-6): the 平部 of a tiled roof (昭和46年建設省告示第109号 第1 第3号ニ, 令和2年告示第1435号の
// 改正後) against the region's 基準風速 V0 (RegionWind): V0 38 m/s or more, or 32 or more with F 形 桟瓦 not fixed with 2 or
// more くぎ等: the tiles are to be locked together with hooks (要確認: the product says). The roof's tiles: attributes
// `tile_shape` ("J" / "S" / "F"; empty: not given) and `tile_nails` (the くぎ等 per 平部 tile: "1" / "2" for 2 or more;
// empty: not given) (Modeler::setRoofTiles, set_roof_tiles, the roof's properties). V0 not in the region's data: 要確認.
struct TileFastening {
  bool tile = false;      // the roof's build-up (屋根の構成) is a tile one
  std::string state;      // 参考値内 / 要確認
  std::string text;       // the judgement, for a check's details
  std::string line;       // one line for a table's cell (the 平部 row)
  double v0 = 0;          // the region's V0 (0: not in the data)
};
TileFastening tileFastening(const Document& document, const Object& roof);
// "J" -> "J 形" etc. for the shapes; "" for none.
std::string tileShapeLabel(const std::string& code);
}  // namespace sbr::doc
