#pragma once
// Lane sheetnotes (docs/lanes/sheetnotes.md): the words the permit drawings and tables were missing when example H was
// compared sheet by sheet with 熊本県's 確認申請図書の作成例 (docs/lanes/exampleh.md §7: 14-25). Everything is drawn from
// what the model has; where a new value is needed, it has its place in the GUI and the AI (set_* tools) as well.
// 熊本's sheets are the form only: no value of theirs is used. The law's words were read on e-Gov (2026-12-06):
// 建築基準法 第40条, 同施行令 第22条・第39条・第47条・第129条の2の3・第129条の2の4; the 仕様基準 (告示第266号) from the
// notice's own text (国土交通省, 最終改正 令和6年告示第975号; the notice is not on e-Gov).

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "sbr/doc/Schedules.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;
struct Object;

// 18・19: the lines written under a storey's plan (its floor at `floorZ`): each stair starting on it (有効幅・蹴上・踏面・
// 回り段・段数・手すり, from the stair's own figures), and each 火気使用室 on it (V＝N·K·Q against the hoods and fans, as the
// room's check has it, and the 内装制限 of its walls and ceiling). Empty when there is none.
std::vector<std::string> planSheetNotes(const Document& document, double floorZ);

// 16: the 仕様表's rows for 令第22条 (床の高さ・防湿), 令第39条 (屋根ふき材等の固定), 令第129条の2の3 (建築設備の構造強度：
// 給湯設備の転倒防止), 令第129条の2の4 (給水・排水の配管設備) and 法第40条 (条例による制限の附加). Rows of 5 cells: 区分・事項・
// 内容・状態・詳しくは.
std::vector<std::vector<std::string>> specificationLawRows(const Document& document);
std::vector<std::string> specificationLawNotes();
// The rows as a sheet of their own, after the 仕様表 (熊本 0-3 仕様表２ 建築基準法関係).
draw::Table specificationLawTable(const Document& document);
// Lane permitreview2: a section's own line for 令第22条 (床の高さ・防湿方法・換気孔・ねずみよけ); "" without a foundation.
std::string underfloorSectionNote(const Document& document);

// 24: 接合金物の一覧's row for the rafters and the eave beams (垂木と軒桁：ひねり金物等), when the frame has both.
std::vector<std::vector<std::string>> rafterTieRows(const Document& document);

// Lane drawreview7: one balcony's 防水: its own words, else the 外部仕上げ's (計画概要 ext_balcony) when they name a 防水. "" when
// neither does. And the 外部仕上げ's word for the balconies: the outline's, else their own 防水 when every one has it.
std::string balconyWaterproof(const Document& document, const Object& balcony);
std::string balconyFinishWords(const Document& document);

// 15: the finish schedule's (仕上げ表) columns 床の下地・巾木・壁の下地・天井の下地・廻り縁 (each only when some room has one)
// and 内装制限 (準不燃, the rooms the stage 4 row 内装制限（火を使用する室）names), added to the table made from `rooms`.
void finishScheduleColumns(const Document& document, const RoomSchedule& rooms, draw::Table& table);
// Lane housefix2: the 仕上げ表's row of each earth floor that is a part of its room, after the room's (called after the columns).
void earthFloorFinishRows(const Document& document, const RoomSchedule& rooms, draw::Table& table);

// 21: 必要換気量の計算（全体）: per room (the 居室 whose 必要有効換気量 is worked out, requiredAirflow) its floor area,
// ceiling height, 気積, 換気回数, 必要有効換気量 and the airflow of its fan unit; per storey and in all: 換気対象気積,
// 必要有効換気量, 設計換気量 and the 設計換気回数 against 0.5 回/h; the ventilation equipment's 品番 and the power's frequency
// (計画概要の項目 power_frequency). No rows when no room has a 必要有効換気量 or there is no airflow given.
draw::Table ventilationVolumeTable(const Document& document);
// Lane refcompare1: how the average height of a room's sloped ceiling was worked out (令第21条第2項: 容積÷床面積); empty: not sloped.
std::string averageCeilingWords(const Document& document, const ObjectId& room);
// The rooms that are not 居室 but on a 居室's way to its exhaust, read as 居室 by 令第20条の7 第1項第一号's 括弧書き (常時開放
// された開口部を通じて …, for that whole 節): the n of the 居室 whose way it is, and whether one of those is of a dwelling.
struct VentilationRoute {
  double rate = 0.0;
  bool dwelling = false;
  bool chosen = false;  // not on a way: put in by the person (RoomRow::wholeHouse "include"), at the highest n of the 居室
  std::vector<ObjectId> from;  // lane auditfix2: the 居室 whose way it is on (none when chosen)
  const char* mark() const { return chosen ? "（換気対象）" : "（経路）"; }
};
std::map<ObjectId, VentilationRoute> ventilationRoutes(const Document& document);

// 14: 外部仕上表 by part (屋根・外壁・基礎・軒天・破風・雨樋・開口部・玄関戸・雨戸・ポーチ・バルコニー), from the roofs' and
// walls' build-ups, the openings' fittings and products, and the words given (計画概要の項目 ext_*). No rows when the model
// has none of them.
// Lane refcompare4: a finish that is a unit (システムバス・ユニットバス): it has no 下地, 巾木 or 廻り縁 of its own.
bool finishIsUnit(const std::string& finish);
// Lane drawreview5: the 軒裏's fire construction chosen, as the 軒天's words (「… （軒裏の防火の仕様）」), and the finish the porches were
// made with (not one left as the program's own 「タイル」): what the sheets say when the outline has none. Empty: none.
std::string eaveFireWords(const Document& document);
std::string porchFinishWords(const Document& document);
draw::Table exteriorFinishTable(const Document& document);
// 14: one line for the elevations (仕上げ：屋根 …／外壁 …／軒天 …), empty when nothing is known.
std::string elevationFinishNote(const Document& document);
// Lane houses3 (家 A-7): 「南立面図」 is the drawing's lower side. Where 真北 is turned so far that the face looks to another of the
// 8 directions, which one ("" when the name is right, or 真北 is not given): the sheet said 南 of a face to the 南東, beside
// the 省エネ's and the 矩計図's 8 directions.
std::string elevationBearingNote(const Document& document, const gp_Dir& toViewer);
// Lane draftfix2 (製図レビュー A-13): an outside wall's finish (「窯業系サイディング t16」: its outermost layer) or a roof's
// roofing (「金属板（立平葺き）」), as the 外部仕上表 names them; empty for anything else or when not given.
std::string outsideFinish(const Object& object);
// 14: the 表紙's words (目的・凡例) for the sheet list, from the project outline and the model.
std::vector<std::string> coverNotes(const Document& document);

// 22: 見付面積算定図: for each direction (X: the east elevation, Y: the south elevation) the elevation with the line 1,350
// above each storey's floor, the parts above it with their dimensions and areas, and each storey's 見付面積: the one the
// wall calculation uses (lane draw6, 区切りの点検 C-1: one value on paper; the model's rough estimate is not written);
// none without a wall calculation.
// Lane draw6 (C-2): the legend's words for the storeys' FL+1,350 lines (the sheet's dashed lines, from which up the
// 見付面積 is taken, as the words beside each line say; not a height limit). One line in the legend's column.
inline constexpr const char* kWindAreaLineLegend = "各階の FL+1,350 の線";
struct WindAreaStorey {
  std::string name;
  double partsM2 = 0.0;           // the sum of the parts drawn from this storey's line up (m²)
  std::optional<double> usedM2;   // the wall calculation's input (m²); none when not given
};
struct WindAreaDrawing {
  std::string name;
  draw::View view;
  std::vector<draw::Table> tables;  // lane draw4 (N-7): the 見付面積's parts and their formulas, beside the drawing
  std::string direction;            // lane draw6: "X" or "Y"
  std::vector<WindAreaStorey> storeys;  // lane draw6: from the lowest
};
// `scale`: the sheet's (the parts' dimensions and words are sized to it, as a 求積図's).
std::vector<WindAreaDrawing> windAreaDrawings(const Document& document, double scale = 100.0);
// Lane perf5: the elevations windAreaDrawings asks makeView for, in its order (empty when it draws none), so the drawing
// set can have their hidden lines worked out with the others' ahead of it.
std::vector<draw::ViewSpec> windAreaViews(const Document& document);
// Lane auditfix1 (審査 A-1; 令第46条第4項): the storeys and directions where the input 見付面積 is smaller than the 算定図's parts
// and the wall quantity, enough for the input, falls short for the parts' sum (the larger of the earthquake's and the wind's).
struct WindAreaShortfall {
  std::string floor, storey, direction;  // the calculation's floor id and name, "X" or "Y"
  double usedM2 = 0.0, partsM2 = 0.0;
  double requiredM = 0.0, existingM = 0.0;  // by the parts' sum (m)
  std::string text;                         // one sentence for the sheets, the stage and the check
  bool toConfirm = false;                   // lane wallpart1: a bearing wall is left out of existingM: 要確認, not told short
};
std::vector<WindAreaShortfall> windAreaShortfalls(const Document& document);

// 25: 省エネ基準適否チェックリスト (仕様基準), as 熊本 添付3 lays it out: 断熱材の熱抵抗 by part, 開口部の熱貫流率・日射遮蔽,
// 設備機器 (暖冷房・換気・給湯・照明), each 適 / 不適 / 該当なし / 要確認, from the insulation and opening tables' own
// comparisons and the equipment given. No rows unless the route is 仕様基準 and the region is given.
draw::Table energySpecChecklist(const Document& document);
// Lane energydoc (docs/lanes/energydoc.md): the 設計内容説明書 (規則第1条の3 第1項 表二（八十五の二）) of a house shown by the
// 仕様基準, laid out as 国土交通省's 仕様表作成ツール's 「C 仕様表（仕様基準）」 (基本情報・断熱仕様 7 部位・窓・ドア・設備仕様) with
// the explanation of the 基準 met. Columns: 区分・項目・この建物（設計値）・基準値・適否(参考)・記載のある図書. 「未入力」 where the
// model has no value. No rows unless the route is 仕様基準. Lane energyext: `date` the 記入日, the drawings' date (the title
// block's, DrawingSetSpec::title.date); empty: 未入力.
draw::Table energyDesignStatement(const Document& document, const std::string& date = {});
// Stage 9's last rows: the checklist's summary (when it has rows) and what is still not compared.
std::vector<PermitCheck> energyChecklistStageRows(const Document& document);

// Seen from Schedules.cpp (its own tables, for the checklist).
draw::Table insulationSpecificationTable(const Document& document);
// Lane blankwalk1: the parts of its first line whose R falls short (不足): one part of the house, one insulation. Empty with none.
std::vector<ObjectId> insulationShort(const Document& document);
draw::Table openingSpecificationTable(const Document& document);
// Lane blankwalk5: the R 告示第266号 1(2)ロ(イ) asks of a part ("roof", "ceiling", "wall", "slab"), put in so ("fill", "outside",
// "inside"); -1: none (or not known: a foundation stem's is told by its own rows).
double insulationNeeded(int region, const std::string& kind, const std::string& placement, bool outsideAir);
int energyRegion(const Document& document);

// Lane hdraw (例題H の最後の比べ #7, 熊本の作成例 0-1): the 計画概要's rows for the 住宅用防災機器 (the detectors placed, by kind,
// and the region's ordinance) and the 換気 (the ventilation equipment given and the whole house's 必要・設計換気量). Rows of 3
// cells: 項目・内容・根拠・注.
std::vector<std::vector<std::string>> outlineEquipmentRows(const Document& document);

}  // namespace sbr::doc
