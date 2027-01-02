#pragma once

// Lane visual1 (docs/406 その 20、オーナー「直感的ってのは操作だけじゃなくて、見た目的にもわかりやすい事」): what the screen
// lays over the model in colour, from results the app already has. No new calculation: the wall quantity and the
// 四分割法 (check_wall_quantity, check_structure), the N values (column_n_values), the 柱の小径 (the column table) and the
// permit stages' rows (permit_checks), read and sorted into grades. A grade is a guide (余裕の目安), never a pass.
//
// Kinds:
// - "walls":   the bearing walls of each storey and direction by 必要壁量 ÷ 存在壁量, and the side parts (四分割) by
//              必要 ÷ 存在 of each part (the 壁率比 rule in the words).
// - "columns": each column by N ÷ the N its joint (告示1460号 表三) holds, and by 必要な小径 ÷ 今の小径 (令43条1項);
//              a column takes the worse of the two.
// - "rooms":   each 居室's region by 法28条's 必要 ÷ 有効 (daylight 1/7, ventilation 1/20, as roomDaylightCheck), the worse.
// - "height":  the combined height limits (道路斜線・隣地斜線・北側斜線・高度地区, the stored study) as half-transparent
//              surfaces, and each building part (walls, roofs, balconies, canopies, bay windows) by how near it comes to
//              them (compareCombinedHeight's signed excess: over → 赤, within nearMm under → 黄, further → 緑).
// - "fire":    the 延焼のおそれのある部分 (3 m / 5 m bands at each storey) as surfaces, and each opening by its distance
//              to the lines (fireSpreadStudy): in the band → 赤, within nearMm beyond → 黄, further → 緑.
// - "permit":  the targets of the permit stages' rows by their state: 未入力 / 要確認 / 規定外 (others are not shown).
//
// Grades of the margins (使用率 u = 必要 ÷ 今): "ample" (u ≤ lowFrom), "low" (lowFrom < u ≤ 1), "short" (u > 1),
// "unknown" (not worked out: what is missing in the words). Colours as the owner's example (黄・赤・灰), but 余裕あり in
// a pale green, not white: a white margin could not be told from the white model in 3D (lane perfoverlay, handson-pre).
//
// Lane perfoverlay (docs/lanes/perfoverlay.md): the bounds (lowFrom, nearMm) only sort the figures into grades, so each
// item keeps its figure (OverlayGrading) and regradeOverlay recolours it for new bounds without working anything out
// again (a new bound of the walls took 20 s on 例題H).

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <TopoDS_Shape.hxx>
#include <gp_Pnt.hxx>

#include "sbr/doc/Object.h"

namespace sbr::doc {

class Document;

inline constexpr const char* kOverlayGuide = "余裕の目安（基準を満たすという判定ではない）";

struct OverlayLegendRow {
  std::string grade;  // ample / low / short / unknown; permit: 未入力 / 要確認 / 規定外
  std::string words;  // 「余裕あり（必要÷存在 ≦ 0.90）」
  std::array<int, 3> rgb{};
};

// How an item's grade follows the bounds: the worst of `least` and the grade of `value` under the bounds, never worse
// than `most` when that is set.
struct OverlayGrading {
  enum class By { fixed, usage, gap };
  By by = By::fixed;
  std::optional<double> value;  // usage: 必要 ÷ 今 (the worst of the item's parts); gap: mm beyond the line (< 0: over)
  double overUpTo = 0;          // gap: at or under this the item is over the line (赤)
  std::string least = "ample";  // the grade whatever the bounds (未評価 parts, a rule's 不足, a permit row's state)
  std::string most;             // the grade it never goes beyond (四分割 within the 壁率比 rule: 少ない); empty: none
  bool review = false;          // gap: anything not over the line is 要確認 (unknown)
};

struct OverlayItem {
  std::string group;  // 壁量 / 四分割 / N値 / 柱の小径 / 工程 1 …
  std::string grade;
  std::string label;   // the row's short name (「1F X 方向」「柱 X 1,820 Y 3,640」「工程 3 開口」)
  std::string detail;  // the figures and the basis, or what is missing
  std::optional<double> usage;  // 必要 ÷ 今
  std::vector<ObjectId> targets;                 // the model's objects it colours
  std::vector<std::array<gp_Pnt, 2>> lines;      // drawn lines (walls of the wall calculation), world
  std::vector<std::vector<gp_Pnt>> areas;        // drawn bands (side parts), world, closed
  std::vector<TopoDS_Shape> shapes;              // drawn shapes of their own (an opening's marker), world
  OverlayGrading grading;                        // how `grade` follows the bounds
};

// A surface laid over the model half transparent (height limits, the 延焼 bands), with its name for the legend.
struct OverlaySurface {
  std::string name;
  TopoDS_Shape shape;
  std::array<int, 3> rgb{};
};

struct Overlay {
  std::string kind, title;
  std::string guide = kOverlayGuide;
  std::string thresholds;  // the grades' bounds in words, shown on the screen
  double lowFrom = 0.9;
  std::vector<OverlayLegendRow> legend;
  std::vector<OverlayItem> items;
  std::vector<OverlaySurface> surfaces;
  double nearMm = 1000;  // height / fire: how near counts as 「近い」
  std::vector<std::string> notes;  // what is not shown and why (no wall calculation, …)
};

// The kinds and their names for the screen (walls, columns, permit).
const std::vector<std::pair<std::string, std::string>>& overlayKinds();
// The colour of a grade (sRGB 0-255), the same in the legend and the 3D view.
std::array<int, 3> overlayColor(const std::string& grade);
// `lowFrom`: the usage above which a margin is 「少ない」 (0.5–1.0). An unknown kind gives an overlay with no items and
// a note.
// `nearMm` (height, fire): the distance within which a part is 「近い」 (100–5000 mm).
Overlay overlayOf(const Document& document, const std::string& kind, double lowFrom = 0.9, double nearMm = 1000);
// New bounds for an overlay already made: the grades, the legend and the thresholds in words follow, nothing is worked
// out again (the same as overlayOf with these bounds while the model is unchanged).
void regradeOverlay(Overlay& overlay, double lowFrom, double nearMm);
// How many times overlayOf has been asked for an overlay (for the tests: a new bound must not ask).
long long overlayRuns();
// Lane perfprobe (A-2): how many of those worked it out; the others took what was kept with the document for that kind
// while the model is the same (Document::kept).
long long overlayComputations();

}  // namespace sbr::doc
