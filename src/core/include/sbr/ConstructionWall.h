#pragma once
#include "sbr/doc/Document.h"
#include <map>
#include <vector>
#include <string>

namespace sbr::doc { class Modeler; }

namespace sbr::construction {
// Read-only geometric intervals remaining after rectangular openings.
// These candidates do not establish supports, specifications or wall quantity.
Result<std::string> wallBayCandidates(const doc::Modeler& modeler, const std::string& options = "{}");
// Data-only wall designations. Missing inputs stay unknown; reports never
// establish the adequacy of the building or gate a geometry edit.
std::string wallTables();
// Validates and pins the complete coefficient-table snapshot, including custom
// provenance, so a future embedded-table update cannot change saved projects.
std::string normalizeWallInputs(const std::string& inputs);
Result<std::string> checkWallQuantity(const doc::Document& document, const std::string& options = "{}");
std::string wallQuantityCsv(const std::string& report);
// docs/332: the wall symbols (壁記号 A, B, ...) of the specifications the report's walls use, as the MLIT manual's
// 耐力壁図 marks the walls and lists them in its 耐力壁仕様一覧: by wall ratio, lowest first (then the spec id).
std::map<std::string, std::string> wallSymbols(const std::string& report);
// docs/358: 柱頭・柱脚の接合方法の N 値計算法 (令47条1項, 平12建告1460号) for the frame's columns at the bearing walls of
// the wall calculation, the braces' correction (表3-14) from the frame's braces. JSON: status, columns [{floor, at,
// column, corner, second_floor_above, directions {X, Y: wall_left, wall_right, brace_left, brace_right, correction,
// A1, B1, H1/2.7, A2, B2, H2/2.7, L, N}, N, joint, joint_name, head, foot, status, reasons}], joints, notes, basis.
// Missing inputs are not evaluated with the reason; no product is chosen.
Result<std::string> columnNValues(const doc::Document& document);
// docs/382 (A1-2): 告示1460号 表三 (い)～(ぬ) by the N value, as the MLIT manual's sample 使用金物一覧 (確認申請・審査マニュアル
// 作成例 (10) 柱頭柱脚金物算定, 10-11) lists them: the N value up to which each holds, the mark, the method (金物名, written
// with 「又はこれらと同等以上の接合方法としたもの」) and the abbreviation the sample uses (CP-L, HD-B15 ...).
struct JointMethod {
  double upTo;
  std::string mark, name, abbreviation;
};
const std::vector<JointMethod>& jointMethods();
}  // namespace sbr::construction
