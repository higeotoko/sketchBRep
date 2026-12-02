#pragma once
// A6-2 (docs/lanes/drawsmall.md): the project's drawing style: the pens the person sets for the drawings, kept with
// the project (DocumentSettings::drawingStyle, saved and undone with it). Now the 断熱ライン's colour and width.

#include <string>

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

}  // namespace sbr::doc
