// Lane grade1 (docs/lanes/grade1.md): a reference look (参考の確かめ) at 耐震等級（構造躯体の倒壊等防止）2・3 and 耐風等級 2 of a
// timber house of two storeys at most, by the 「壁量等による方法」 of 評価方法基準 (平成13年国土交通省告示第1347号, the text with
// 令和8年国土交通省告示第436号) 第5 の 1-1(3)ホ and 1-4(3)ホ. Never a grade given, never a conformity: each thing looked at answers
// 範囲内 / 超える / 未評価, and 未評価 names what is missing.
//
// The storeys, walls and Lw are checkWallQuantity's (nothing here changes its answers); Z and V0 the site's confirmed values.
// What the model does not hold (the floors' nails and supports, the joints) is given in `options` and is not kept.
//
// Where the text can be read two ways, no reading is chosen: a thing is 範囲内 only when it is so by every reading, 超える only
// when it is so by every reading, else 未評価 with the readings that part (`readings`), each with the one recommended.
#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>

#include "sbr/Types.h"

namespace sbr::doc {
class Document;
}

namespace sbr::construction {

// 1-1(2)ロ②: 1 → 1.00, 2 → 1.25, 3 → 1.50. Nothing for another number.
std::optional<double> seismicGradeFactor(int grade);
// 1-4(3)ホ①の表: what the 見付面積 is multiplied by (cm/m²) for V0 (m/s). The table's own speeds only, nothing between them.
std::optional<double> windGrade2Coefficient(double v0);
// 1-1(3)ホ③の表: the 存在床倍率 of a construction [{"row": "5"}] / [{"row": "4", "of": "2"}, {"row": "18", "of": "16"}]: one of
// (1)-(10), one of (11)-(14) and one of (15)-(19) at most, their sum (20). Throws std::invalid_argument in words.
double floorMultiplier(const nlohmann::json& construction);
// 1-1(3)ホ④bの表: the 存在接合部倍率 of a row "1".."11".
std::optional<double> jointMultiplier(const std::string& row);
// 1-1(3)ホ④b: T = 0.185 ΔQE l, 0.7 at least.
double neededJointMultiplier(double floorMultiplier, double spanM);

// options {"targets": ["quake2" | "quake3" | "wind2"], "inputs": {...}, "as_of"}; the inputs are in the command's words
// (seismic_grade, CommandApi.cpp). JSON {status, answer, targets, items: [{key, name, target?, floor?, direction?, status, answer, text,
// needed?, existing?, missing, readings?, basis}], inputs_used, screen, notice, basis}.
Result<std::string> seismicGradeReport(const doc::Document& document, const std::string& options = "{}");

}  // namespace sbr::construction
