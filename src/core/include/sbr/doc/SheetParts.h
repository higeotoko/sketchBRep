#pragma once

// Lane hfinish (docs/406 その 11 の 2, docs/438): two parts of the drawing set.
// - The cover (表紙): a sheet of its own before the sheet list, as 熊本県's example 0-0: the project's name, its client,
//   place and designer, how many sheets, and the set's purpose and the legend of the tables' words (before: the list's
//   notes).
// - The member marks' table (部材符号表): on a framing plan or frame elevation whose member marks crowd (they were put
//   over the grid's marks and dimensions, docs/lanes/gridframe.md), the marks are written as their symbols only
//   (「B09」) and the symbols' sections and pitches are in a table beside the drawing.

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"

namespace sbr::doc {
class Document;

// The cover: `spec` gives the paper, the title block (its number and name are set by the set) and `sheets` how many
// sheets the set has after it; `listNumber` the sheet list's number.
Result<draw::Sheet> coverSheet(const Document& document, const draw::SheetSpec& spec, std::size_t sheets, const std::string& listNumber,
                               const std::string& heading = "図面一式");  // lane submitset: 提出用・保存用
// The words of the cover's table (項目, 内容) and its notes (目的・凡例), for the AI and the tests.
draw::Table coverTable(const Document& document, const std::string& project, const std::string& date, std::size_t sheets,
                       const std::string& listNumber);

// Lane drawmarks (§11, the owner's answer 2026-12-14「1:50 にそろえて」): a framing plan (伏図) is drawn at its scale (1:50,
// or the one the person chose) and never made smaller to fit. When it does not fit `paper` at that scale, it is cut into
// parts (区画) at grid lines, each a sheet of its own at that scale (`suffix` 「（1/2：X1〜X5）」), as large framing plans
// are drawn; when even four parts do not fit, the whole on the next larger paper (`paper`). `note` says which, for the
// sheet's notes. "auto" paper, or a plan that fits: the plan as it is (one part, no note).
struct FramingPart {
  draw::ViewSpec spec;
  std::string suffix;
  std::string note;
  std::string paper;  // empty: the set's paper
  std::vector<draw::Item> keyPlan;  // lane drawmarks §12: a part's key plan (view mm), added to its drawing
};
std::vector<FramingPart> framingParts(const Document& document, const draw::ViewSpec& spec, const draw::View& made, double scale,
                                      const std::string& paper);
// Lane refbuild1 (docs/406 その 31): the same plan whole on one sheet of `paper` at `scale` (within its own members' extent
// when that is what fits), with `note` on it (counted in what must fit); nothing when it does not fit whole.
std::optional<FramingPart> framingWhole(const Document& document, const draw::ViewSpec& spec, const draw::View& made, double scale,
                                        const std::string& paper, const std::string& note);

// When the drawing's member marks crowd at `scale` on `paper` (the layout's note), the marks as symbols and the table
// of the symbols put in `beside` (its lengths by the pieces between the joints: completeMemberMarks). Returns whether it did.
bool memberMarksAsTable(const Document& document, std::optional<draw::View>& made, std::vector<draw::Table>& beside, double scale, const std::string& paper);
// The same on a view: the symbols' table (empty when there are no marks); the marks are left as their symbols.
draw::Table memberMarkTable(draw::View& view);

// Lane ceiling1: those holes ({x0, y0, x1, y1}, world), and whether a stair is in each.
struct FloorHole {
  std::array<double, 4> at{};
  bool stair = false;
  bool given = false;  // lane housefix1: a hole of the frame's floor; else the stair's own extent (no hole is given)
};
std::vector<FloorHole> floorHoles(const Document& document, const std::string& preset);
// Lane stairfix1: the one opening over a stair is the frame's: its hole ({x0, y0, x1, y1}, world) that has all of `need` (the
// plan the stair wants open there) in it. The slab's opening and, with it, the ceiling's and the plans' go by it. None: no
// frame, no hole there, or one the stair is not in any more (the frame is still to be made again).
std::optional<std::array<double, 4>> frameHoleOver(const Document& document, const std::array<double, 4>& need);
// Lane houses7 (E-3): the rooms of the second storey that are a 吹抜け by their name or use (doc::namedAsVoid), closed by
// walls: the rectangles ({x0, y0, x1, y1}, world) their outline on the wall lines is made of. A frame has no floor there, the
// storey under it no ceiling. An outline not along the axes gives none (`parts` empty).
struct VoidRoom {
  std::string id, name;
  std::vector<std::array<double, 4>> parts;
};
std::vector<VoidRoom> voidRooms(const Document& document);
// floorHoles of the second floor, and the void rooms where no hole is: where the storey below has no ceiling.
std::vector<FloorHole> ceilingFloorHoles(const Document& document);
// Lane housefix1 (docs/lanes/houses2.md §6 11): of such a hole, the part with no ceiling under it, as rectangles in plan. A
// 吹抜: the whole hole. A stair's: over the treads with less than the headroom under a ceiling at `underside` (world), to the
// hole's edges and between the flights; the rest of the hole (the corner a stair that turns does not go through) has its
// ceiling where the storey above has a floor over it, or where no hole was given (its extent is only a box round the stair).
std::vector<std::array<double, 4>> holeWithoutCeiling(const Document& document, const FloorHole& hole, double underside);
// Lane drawlabels (docs/453 D-22): on a floor framing plan (first_floor / second_floor), each hole in the floor - the
// frame's floor_openings of that storey, else (the 2階床伏図) the stairs' extent - crossed (×) and named at its middle
// (「階段」 where a stair is in it, else 「吹抜」), as framing plans mark a hole; the crossing lines stop at the word.
// `toLocal` the view's transform (its u, v the local x, y).
void addFloorHoleMarks(const Document& document, const draw::ViewSpec& spec, const gp_Trsf& toLocal, draw::View& view);

}  // namespace sbr::doc
