#pragma once
#include "sbr/doc/Document.h"
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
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
// Lane wallpart1 (docs/406 その 33): a row with bearing walls that cannot be told to count or not (walls_left_out: [{id, place, spec,
// reasons, text}]) is worked out with them at 0. Enough without them: status "pass" with uncounted_walls {ids, reasons, text} (lane
// houses6a). Short without them: status "not_evaluated" with to_confirm true (要確認, never 不足), shortage_m and state_text, the first
// of its reasons. A 四分割 row only these walls keep open: to_confirm.
// wallRowState: 要確認 for a to_confirm row, else the word given for its status. carryLeftOut: the keys above from a row to a
// shorter copy of it. leftOutNote: the walls left out of a storey, for its sheet ("" without one).
// Lane oneanswer1 (docs/lanes/oneanswer1.md): checkWallQuantity is the one judgement every window, paper, stage and answer reads. A row
// (and a 四分割 row) enough with the values given and not with the model's (見付面積, 床面積, plan, height, weights, Lw) is
// "not_evaluated" with to_confirm true, model_short true, model_check {required_m, existing_m, shortage_m, differs: [{key, given, model,
// text}], text} and short_text; the values given and required_m stay. Enough with both: "pass", the difference in
// input_notes / input_differs. wallRowNeeded: the larger of required_m and the model's (nullopt: neither known).
bool wallRowModelShort(const nlohmann::json& row);
std::optional<double> wallRowNeeded(const nlohmann::json& row);
bool wallRowToConfirm(const nlohmann::json& row);
std::string wallRowState(const nlohmann::json& row, const char* pass, const char* fail, const char* open = "未評価");
void carryLeftOut(const nlohmann::json& from, nlohmann::json& to);
std::string leftOutWords(const nlohmann::json& row);  // the outcome and the walls left out, one text ("" without one)
std::string leftOutNote(const nlohmann::json& report, const std::string& floor);
// Lane gable1: the report's brace_notices [{status 要確認, scope storey | line, floor, direction, upper_end, walls, text, sheet_text
// (its first sentences, for the 耐力壁配置図), proposal {turn_walls, text}}]: single braces that all lean one way. The texts of a storey ("" floor: all), a line each; "" without one.
std::string braceNote(const nlohmann::json& report, const std::string& floor);
// Lane outerface1 (docs/lanes/outerface1.md): the report's panel_contact_notices [{status 要確認, floor, name, direction, walls, per_wall,
// max_gap_mm, members, counted_walls, text, sheet_text (without what to do), basis}]: 面材 that do not touch some of the columns, studs or
// 横架材 they are nailed to. Counted as before. The texts of a storey and direction ("": all), a line each; "" without one.
std::string panelContactNote(const nlohmann::json& report, const std::string& floor = "", const std::string& direction = "", bool sheet = false);
// Lane wallmove1: the report's walls_off (bearing walls the walls drawn no longer hold) in words, a line each; empty when none.
std::string wallsOffNote(const nlohmann::json& report);
// Lane lawsafe1: the wall calculation's floors are given from the lowest (the storey numbers of their names, else ids, going
// up; one with no number is not looked at). The storeys' weights are summed, and the N values and the Wd read, in this order.
bool wallFloorsInOrder(const nlohmann::json& floors);
// docs/332: the wall symbols (壁記号 A, B, ...) of the specifications the report's walls use, as the MLIT manual's
// 耐力壁図 marks the walls and lists them in its 耐力壁仕様一覧: by wall ratio, lowest first (then the spec id).
std::map<std::string, std::string> wallSymbols(const std::string& report);
// Lane hdraw: the key wallSymbols gives a letter to, for one of the report's walls: a 耐力壁's specification (its 'spec'),
// a 準耐力壁等's boards / laths and worked-out ratio ("semi:..."; its letter small: a, b ...).
std::string wallSymbolKey(const nlohmann::json& report, const nlohmann::json& wall);
// Lane refbuild4: how the 面材 of two bearing walls are stopped in the inside corners (入隅) of this model, for a sheet: where,
// the 受け材 and its nails, and that the walls are not counted. Empty without one.
std::string panelCornerNote(const doc::Document& document);
// docs/358: 柱頭・柱脚の接合方法の N 値計算法 (令47条1項, 平12建告1460号) for the frame's columns at the bearing walls of
// the wall calculation, the braces' correction (表3-14) from the frame's braces. JSON: status, columns [{floor, at,
// column, corner, second_floor_above, directions {X, Y: wall_left, wall_right, brace_left, brace_right, correction,
// A1, B1, H1/2.7, A2, B2, H2/2.7, L, N}, N, joint, joint_name, head, foot, status, reasons}], joints, notes, basis.
// Missing inputs are not evaluated with the reason; no product is chosen.
Result<std::string> columnNValues(const doc::Document& document);
// Lane joint1 (docs/lanes/structurecalc.md): what the N values are read from, for the pull by the walls' allowable shear
// (sbr/doc/JointCheck.h): {"status": ok | not_evaluated, "reasons", "floors": [{index, id, name}] bottom to top, "columns":
// every column of the frame [{floor_index, floor, floor_id, number, at, column, member, through, corner: bool | null,
// head_key?, foot_key?, head_mark?, foot_mark?, directions {X | Y: {height_mm, why, sides {left, right: {walls: [{id,
// brace_ratio, other_ratio (準耐力壁等 as they are), semi, height_mm, width_mm, through}], brace: none | head | foot |
// cross, brace_class}}}}}], "braces": [{id, floor_index, direction, class, low, high, wall?, wall_brace_ratio?}],
// "open_walls": the walls the calculation left out}.
Result<std::string> columnJointParts(const doc::Document& document);
// docs/382 (A1-2): 告示1460号 表三 (い)～(ぬ) by the N value, as the MLIT manual's sample 使用金物一覧 (確認申請・審査マニュアル
// 作成例 (10) 柱頭柱脚金物算定, 10-11) lists them: the N value up to which each holds, the mark, the method (金物名, written
// with 「又はこれらと同等以上の接合方法としたもの」) and the abbreviation the sample uses (CP-L, HD-B15 ...).
struct JointMethod {
  double upTo;
  std::string mark, name, abbreviation;
};
const std::vector<JointMethod>& jointMethods();
// docs/lanes/struct2 (A1-3): the 表一・表二 way of 告示1460号 第二号ただし書きイ (横架材の上端間 3.2 m 以下). One side of a
// column in one direction: its 軸組の種類 (木ずり等, 構造用合板等, a single brace or たすき掛け with the brace class of
// columnNValues: 0 15×90/鉄筋φ9, 1 30×90, 2 45×90, 3 90×90 (in the 45×90 以上 rows)) and, for a single brace, whether its
// lower end is on this column. jointTableIndex gives 表三 (い)=0 … (ぬ)=9 from 表一 (平家部分・最上階) or 表二 (その他),
// or nothing with why.
struct JointTableFrame {
  enum Kind { Lath, Board, Brace, Cross, Other } kind = Other;
  int braceClass = -1;
  bool footHere = false;
};
std::optional<int> jointTableIndex(const JointTableFrame& frame, bool table1, bool corner, bool upperCorner, std::string& why);
const char* jointTableMark(int index);
// The kind of a non-brace wall specification (docs/lanes/rules-struct): 表一・表二's 「構造用合板等」 row is the walls of
// 告示1100号 別表第二 (四)項・(五)項 (N50/NZ50, 15 cm 以下, 倍率 2.5; 告示1460号's words 「別表第一(四)項又は(五)項」 since
// 平30告示490号, the table renamed 別表第二 by 令6告示447号). Decided by the entry's `joint_table` ("lath", "board",
// "none": a person's choice, kept), else its `table2_item` (the 別表第二 item) with its ratio, else its name
// (構造用合板・パーティクルボード・構造用パネル・構造用MDF) with ratio 2.5, or 木ずり. `outside`: a 面材 the tables have no
// row for (another item, or a ratio other than 2.5): the table way cannot be used for it (N値計算による). Nothing and
// not outside: not evaluated, with why.
struct JointTableSpec {
  std::optional<JointTableFrame::Kind> kind;
  bool outside = false;
  std::string item;  // "4" / "5" when known
  std::string why;   // why not decided / outside; or a note beside a decided kind
};
JointTableSpec jointTableSpec(const std::string& name, const std::string& given, double ratio, const std::string& table2Item);
// A column row of columnNValues: its table_way as a short cell (表一(ろ), 使えない（3.2 m 超）, 未評価); and the whole report's
// table way in a sentence (the marks' counts, the columns it cannot be used for).
std::string jointTableCell(const std::string& columnJson);
std::string jointTableSummary(const std::string& reportJson);
}  // namespace sbr::construction
