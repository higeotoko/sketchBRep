// Lane sitefix2 (docs/lanes/sitefix2.md, review8 A-5〜A-9・B-8・B-14): what the site builds by, on the construction set's
// (実施図) drawings only (ViewSpec::workInFull, and the 平面詳細図・天井伏図 that only that set has).
#pragma once

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <gp_Pnt2d.hxx>

#include "MarkPlacing.h"
#include "sbr/draw/Drawing.h"

namespace sbr::draw {
// Lane houses2: the walls' insulation zigzag from a to b (Drawing.cpp), for the 矩計図's ceiling. Nothing when shorter than 1 mm.
std::optional<Item> insulationMark(const gp_Pnt2d& a, const gp_Pnt2d& b, double thickness, double scale, const std::string& text);
int insulationMarkPattern(const std::string& text);  // lane workset3: the legend's number of that mark (View::hatchPatterns); 0: not known
}  // namespace sbr::draw

namespace sbr::doc {
class Document;

// After a member's mark on a 床伏図 (「G03 120×240 続き9本」): so many of it end to end on the line (SheetParts.cpp keeps it).
inline const std::string kInARow = " 続き";

// The 伏図's and the 軸組図's marks, the drawing finished but for its words (makeView's end, before a split sheet is clipped).
// - 基礎・土台伏図: the M12 bolts and the 人通口 along each sill from the nearest grid line, the widths of the stem and the
//   footing, F1 on an inner stem too, what is not in the model (the porch's footing) said to be 未入力;
// - 床伏図: the tops of the beams from the FL, the columns off the grid lines from them, the beam that ends at another cut at
//   its side, a balcony with nothing under it;
// - 軸組図: the tops of the 胴差・床梁, the undersides of the まぐさ and the tops of the 窓台, in their openings.
void addWorkMarks(const Document& document, const draw::ViewSpec& spec, draw::View& view);
// Lane drawreview6: on the other sets' 2階床伏図, the beams whose tops are not where the others' are (a note).
void addFloorTopNote(const Document& document, const draw::ViewSpec& spec, draw::View& view);
// Before the 伏図's symbols are drawn (a column's square lies on the beams' sides): the lines of a beam that ends in the width
// of another running on past it, cut at that one's side.
void cutBeamsAtCrossings(const Document& document, const draw::ViewSpec& spec, draw::View& view);

// 「2FL−60」: a model height from the nearest floor level's FL; empty with no floor level.
std::string heightFromFloor(const Document& document, double z);
// Lane drawfix2: 「1FL+2,060」: a thing's height in the storey it is in, from that storey's FL (never 「2FL−840」); under every FL
// from the GL, and with no GL from the nearest FL.
std::string heightInStorey(const Document& document, double z);

// The fittings on the walls (給気口・換気扇・レンジフード…) of the storey `spec` cuts, each from the nearest grid line along its
// wall. `place`: puts a chain on the drawing, the sides to try given; false when it found no room. The names of those with
// none are returned.
std::set<std::string> addWallFittingPlaces(const Document& document, const draw::ViewSpec& spec, const draw::View& view,
                                           const std::function<bool(const draw::placing::Chain&, const std::vector<draw::placing::Side>&)>& place);

// The services plan (A-9): each pipe's size along its line, the fixtures' words by them.
struct PipeWords {
  std::string system, words;
  int rgb = -1;
  std::vector<std::pair<gp_Pnt2d, gp_Pnt2d>> segments;
};
void placeServiceWords(const std::vector<PipeWords>& pipes, const std::vector<draw::View::BracingMark>& fixtures, double height, double sp,
                       draw::View& view);
}  // namespace sbr::doc
