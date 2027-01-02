#pragma once
// A6-2 (docs/lanes/drawsmall.md): the project's drawing style: the pens the person sets for the drawings, kept with
// the project (DocumentSettings::drawingStyle, saved and undone with it). Now the 断熱ライン's colour and width.

#include <string>
#include <utility>
#include <vector>

#include "sbr/Types.h"

namespace sbr::doc {

class Document;

struct LinePen {
  int rgb = 0x0000FF;  // 0xRRGGBB
  double width = 1.0;  // mm on paper
};

// The 断熱ライン's pen: blue, 1.0 mm (熊本県's 記載例 draws the insulation in blue as a band about as wide as the wall's
// cut at 1:100) unless the person set another.
constexpr int kInsulationLineRgb = 0x0000FF;
constexpr double kInsulationLineWidth = 1.0;
LinePen insulationLinePen(const Document& document);
// Widths the person may give (mm on paper).
constexpr double kLinePenMinWidth = 0.13, kLinePenMaxWidth = 3.0;
// "#RRGGBB" for 0xRRGGBB, and back (nothing for anything else).
std::string rgbText(int rgb);
Result<int> rgbFromText(const std::string& text);

// Lane hdraw (docs/406 その 12 の 2): the words' heights on the drawings by kind (mm on paper), the person's choice kept in
// the drawing style ("text_heights"). The levels' names and heights smaller than before (3.5 / 2.5 mm: 「文字がでかすぎる」);
// the others as they were until they are looked at again (docs/lanes/hdraw.md 「次」).
// Lane draftfix2 (製図レビュー A-7, 製図の慣行): the words read on a printed A3 are 2.5 mm at least — notes, legends, marks,
// dimensions and levels' heights (they were 2.0–2.2: unreadable on a copy made smaller); a room's name 3 mm, a drawing's
// name 5 mm (the sheet's caption), a table's cells 3 mm (tableSheet). Smaller only the words inside a symbol (a detector's
// 煙・熱 in its 3.4 mm ring), drawn as the symbol, and the structural sheets' own numbers (the bracing plans' column numbers).
struct TextHeights {
  double room = 3.0;        // a room's name on a plan (its area and ceiling height under it: dimension's size)
  double level = 2.5;       // a level's name on an elevation or a section (▽1FL)
  double levelValue = 2.5;  // its height after the name (+630)
  double dimension = 2.5;   // a dimension's value
  double note = 2.5;        // the notes above a drawing (and the legends' words)
  double mark = 2.5;        // lane draftfix2: a mark's words on a drawing (an opening's 符号, a basin's name, a range's name)
};
// Lane draftfix2: the smallest height a word read on a sheet is written at by the rules (A-7).
constexpr double kReadableTextHeight = 2.5;
// key, label, for the screen and the AI: room, level, level_value, dimension, note, mark.
const std::vector<std::pair<std::string, std::string>>& textHeightKinds();
// Heights the person may give: from the sheet check's smallest (tiny_text, 1.8 mm) to 7 mm.
constexpr double kTextMinHeight = 1.8, kTextMaxHeight = 7.0;
TextHeights textHeights(const Document& document);
double textHeightOf(const TextHeights& heights, const std::string& key);  // NaN for an unknown key
// Lane hdraw (オーナー 2026-12-07「10度 15度みたいな感じでいくつかちょうどいいのが選べるように」): the slant of the leaders'
// bent lines (degrees from the horizontal), one of these, the person's choice kept in the drawing style ("leader_angle").
const std::vector<int>& leaderAngles();  // 15, 30, 45, 60, 75
constexpr int kDefaultLeaderAngle = 45;
int leaderAngle(const Document& document);

// Lane layout (docs/406 その 14 の 1・2, オーナー「その案で」): how the drawings are drawn where the person chooses, kept
// in the drawing style beside the words' heights.
// - "site_outline_dims": the building's outer sizes on the site plan. "chain" (default, 熊本の作成例 0-4): one line of
//   dimensions boundary – wall – (the outline's steps) – wall – boundary each way; "overall": the whole width and depth
//   only.
// - "level_datum": the ±0 of the elevations' and sections' levels. "site" (default, as before): the site plan's datum
//   (the site ground's datum, when its height in the model is given); "building_gl": the GL round the building.
// - "area_rounding" (lane hlast, docs/406 その 15 の 2): how the areas on the permit's papers are cut to two decimals.
//   "floor" (default: 小数第3位以下を切り捨て, as 熊本の作成例 0-1・0-5 write 69.14 for 69.146) or "round" (四捨五入, for a
//   審査機関 that asks for it). One rule for every paper (permitArea).
struct DrawingChoices {
  std::string siteOutlineDims = "chain";
  std::string levelDatum = "site";
  std::string areaRounding = "floor";
  // Lane ifix (例題I 誤-7): where the daylight's vertical distance (令20条2項1号「その部分から開口部の中心までの垂直距離」)
  // is measured to on the parts over the opening. The text names no face: "top" (default: each part's highest point, the
  // roof's upper face, the smallest ratio of all the parts' points: the safe side) or "underside" (the lowest face above
  // the opening of the parts other than its wall: the roof's, the eaves' and canopies' undersides, as many drawings measure).
  std::string daylightHeight = "top";
  // Lane nobori3 (docs/406 その 22, 西ノ島町 S-17・S-18): a frame with 登り梁: the 小屋伏図 as "one" sheet (default) or "split"
  // into the 桁の高さ's and the 登り梁's (with the roof plane's 棟木・母屋・隅木・谷木・垂木).
  std::string roofFramingSheets = "one";
  // Lane submitset (ペルソナ点検 F-20): which sheets the drawing set gives, kept with the project so the screen (図面一式の窓) and
  // the AI's commands (render / export / check_drawing_set, permit_intake_review) give the same set: "all" (default), "submit"
  // (the application's), "keep" (every sheet, marked). A command's own 'purpose' comes first.
  std::string drawingSetPurpose = "all";
  // Lane draw4 (製図レビュー 3 N-6, docs/406 その 12 の 2 ④): the levels an elevation writes: "standard" (default: the GL
  // (平均地盤面) and the floors' FL, with the 軒の高さ and 最高の高さ of its height dimensions; the 基礎天端・土台天端 and the
  // frame's other levels are the sections' and the 矩計図's) or "all" (every level of the model, as before).
  std::string elevationLevels = "standard";
  // Lane light1 (docs/lanes/light1.md): the 電灯・コンセント図 (construction drawings, not the permit's) in the drawing set:
  // "off" (default) or "on": after every other sheet of the whole set (purpose all) only; never in 提出用・保存用.
  std::string electricalPlans = "off";
};
// key, label, the values with their labels: for the screen and the AI.
struct DrawingChoiceKind {
  std::string key, label;
  std::vector<std::pair<std::string, std::string>> values;
};
const std::vector<DrawingChoiceKind>& drawingChoiceKinds();
DrawingChoices drawingChoices(const Document& document);
std::string drawingChoiceOf(const DrawingChoices& choices, const std::string& key);  // "" for an unknown key

}  // namespace sbr::doc
