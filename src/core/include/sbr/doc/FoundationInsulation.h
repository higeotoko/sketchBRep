#pragma once
// Lane energyfix (docs/lanes/energyfix.md, 2): the insulation of the foundation's stems (基礎断熱, set_insulation on a
// foundation_stem) read once, for every sheet that writes it: 断熱仕様表, the 仕様基準 checklist, 設計内容説明書, 仕様表,
// 断熱範囲図 and 矩計図. (Before, each read the stems its own way or not at all, and the sheets disagreed.)

#include <optional>
#include <string>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Object.h"

namespace sbr::doc {

class Document;

struct FoundationStemInsulation {
  ObjectId id;
  std::string name;
  std::string text;       // as Modeler::insulationText; empty: no insulation given
  std::string material, placement;
  double thickness = 0.0;    // mm
  double resistance = -1.0;  // m2K/W; below 0: neither R nor λ given
  std::string exposure;      // outside_air / other / "" (not given)
  // Against 告示第266号 1(2)ロ(イ) 基礎壁 for the site's region: need in the tables' words, verdict 満たす / 不足 / 要確認 /
  // 未評価 / 未入力 / 対象外. Not given which part it is: compared with both values. At or over the higher one it meets
  // either, under the lower one neither; between them which part it is decides (要確認).
  std::string need, verdict;
};

// The stems that have insulation, or are given as 外気に接する部分 / その他の部分 (a stem with neither is not part of the
// envelope as far as given: not here).
std::vector<FoundationStemInsulation> foundationStemInsulation(const Document& document);
// The different insulations of the stems, joined with 「、」 ("押出法ポリスチレンフォーム 50 mm（内張り）"); empty: none given.
std::string foundationInsulationText(const Document& document);
// Lane houses2: the insulated stems are given for the 土間床等 only (envelope_inputs' foundation: earth), so the insulation is
// round the earth floors, not at every outer stem; false with no insulation, no earth floor or another scope.
bool foundationInsulationForEarthOnly(const Document& document);
// foundationInsulationText, saying 「土間床等のまわりだけ」 where that is so.
std::string foundationInsulationWithScope(const Document& document);
// At a plan place on a stem: the unit direction from it into the earth floor whose outline runs there (within `within` mm).
std::optional<gp_Dir> intoEarthFloorAt(const Document& document, const gp_Pnt& at, double within);
// The rows of the 断熱仕様表 (its seven columns), one per part and insulation.
std::vector<std::vector<std::string>> foundationInsulationRows(const Document& document);

}  // namespace sbr::doc
