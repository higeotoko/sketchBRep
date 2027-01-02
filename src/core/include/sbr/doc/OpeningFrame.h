#pragma once
// Lane smallfix6 (docs/lanes/smallfix6.md, docs/434 の気づいた事): before an opening is placed in a wall, whether the
// frame's columns (柱・通し柱) or braces (筋かい) made by generate_frame run through it there, and the clear bays
// (between them, with no brace) it would fit in - told on the screen while the opening tool hovers (and snapped to),
// and in place_openings' answer (members_in_opening, clear_bay). Nothing is moved or refused: as the frame's
// opening_alignment (ConstructionFrame.cpp), which tells after the frame is made how far to move an opening to sit
// between two grid-line columns, it is said only.
//
// Read from the members as they stand (their solids), not the grid: a brace runs through an opening where its solid
// does within the opening's height, so a window under a brace's low end is clear.
//
// Lane gridframe (docs/lanes/gridframe.md, smallfix6 の問いへの答え): before any frame is made (the model has no
// column, through column or brace at all), the columns are foretold from the structural grid (通り芯): a wall standing
// on a grid line gets a column where the other family's lines cross it once the frame is made (generate_frame puts one
// on every grid point of the outline), so those crossings are told the same way - kind "grid_column", key the line's
// name, as wide as the frame's default column - and the bays between them are snapped to. It is a forecast, said as
// one: an inner wall's crossings get a column only where the designer asks for one.

#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>
#include "sbr/doc/Document.h"
#include "sbr/doc/RoughOpening.h"

namespace sbr::doc {

struct OpeningFrameMember {
  ObjectId id;
  std::string kind;  // column, through_column, brace; grid_column: foretold from the grid (no frame yet)
  std::string key;   // the frame's key (frame_key), e.g. column/3/2/1; a grid_column: the grid line's name, e.g. X3
  double from = 0.0, to = 0.0;  // along the face (u), within the opening's height
};

struct OpeningFrameCheck {
  bool frame = false;                        // any column or brace in this wall at that height
  std::vector<OpeningFrameMember> inOpening;  // running through the opening
  // The clear bays along the face (u from - to) as wide as the opening or wider, nearest first.
  std::vector<std::pair<double, double>> bays;
  std::optional<double> shift;               // the least move of the centre into a clear bay (0: already in one)
  std::string text;                          // what to tell (empty when nothing runs through it)
  // Lane persona1b (F-15): the grid's columns-to-be (before the frame is made) run through it and no bay of this wall is
  // wide enough (a 910 grid and a 1690 window): no place is better, so `text` is empty and this says it once, quietly.
  std::string narrowGridNote;
  // Lane roughopen1: nothing runs through the opening itself, but its frame (its outline and the gap round it) has less room
  // than it asks for between the columns beside it: how far to move it, or how wide it can be there.
  std::string roomNote;
  double between = 0.0;                      // from column to column there
};

class OpeningFrameProbe {
 public:
  // The wall's face facing `normal` (horizontal) and the opening's height from `bottom` to `top` (world Z).
  // `members` false: the face and its grid lines only (no member is read: quick, for the properties).
  OpeningFrameProbe(const Document& document, const ObjectId& wall, const gp_Dir& normal, double bottom, double top,
                    bool members = true);
  // u of a point along the face (left to right seen from outside: Z x normal).
  double along(const gp_Pnt& p) const;
  // An opening `width` wide centred at u = `centre`. `taken`: other openings along u (a bay over one is not clear).
  // `rough`: what its frame asks for round it (roughOpening).
  OpeningFrameCheck check(double centre, double width, const std::vector<std::pair<double, double>>& taken = {}, const RoughOpening& rough = {}) const;
  bool anyMembers() const { return !members_.empty(); }
  // Lane gridframe: the members are foretold from the grid (no frame in the model yet).
  bool foretold() const { return foretold_; }
  const std::vector<OpeningFrameMember>& members() const { return members_; }
  // Lane persona1b (F-16): the grid lines crossing the face (u along it, the line's name), sorted by u, whether or not
  // the wall stands on a grid line and whether or not a frame is made: the opening tool snaps to them.
  const std::vector<std::pair<double, std::string>>& gridLines() const { return gridLines_; }
  double faceFrom() const { return u0_; }
  double faceTo() const { return u1_; }
  // The direction along the face named for the text ("X 方向に", "Y 方向に", or "壁に沿って").
  std::string directionName() const;
  // +1 / -1: u runs along +world axis / against it (for the text's sign).
  double axisSign() const;

 private:
  void foretell(const Document& document, double middle, double half);
  void readGridLines(const Document& document);
  std::vector<std::pair<double, std::string>> gridLines_;
  gp_Dir normal_, u_;
  double u0_ = 0.0, u1_ = 0.0;
  std::vector<OpeningFrameMember> members_;
  bool foretold_ = false;
};

// Lane persona1b (G-12): an opening's centre measured from the grid lines crossing its wall's face, as a person sets it
// out from the drawings (「通り芯 Y4 から窓の中心まで」), not from the wall's end with its finish. `fromLine`: along the face,
// + to the right seen from the face the opening was cut from (the side its offset is measured from), from the line to the
// opening's centre. offsetFor: the offset (from the wall's left end, as Modeler::placeOpening takes it) that puts the
// centre `distance` from the line.
struct OpeningGridDistance {
  std::string line;
  double fromLine = 0.0;
  double lineAlong = 0.0, centreAlong = 0.0, offset = 0.0;
  double offsetFor(double distance) const { return offset + (lineAlong + distance - centreAlong); }
};
// `centre`, `normal`, `bottom`, `height`, `offset`: the opening's (Modeler::OpeningInfo). Nearest line first.
std::vector<OpeningGridDistance> openingGridDistances(const Document& document, const ObjectId& host, const gp_Pnt& centre,
                                                      const gp_Dir& normal, double bottom, double height, double offset);

// For place_openings' answer: a JSON array (text), one row per opening of `host` from index `first` (1-based) on -
// members_in_opening, clear_bay (shift_mm etc.), text - where the frame has something to say; "[]" otherwise.
std::string openingFrameNotes(const Document& document, const ObjectId& host, std::size_t first);

}  // namespace sbr::doc
