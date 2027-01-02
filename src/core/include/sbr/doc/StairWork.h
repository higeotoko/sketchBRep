#pragma once
// Lane sitefix3 (docs/lanes/sitefix3.md; review8 B-13): a stair's sizes as the carpenter reads them, on the construction
// set's drawings: 踏面×段数＝長さ on each straight flight of the 平面詳細図, 蹴上×段数＝高さ beside the stair a 断面詳細図 cuts.

#include <string>
#include <vector>

#include <gp_Pnt2d.hxx>
#include <gp_Vec2d.hxx>

#include "sbr/Types.h"
#include "sbr/draw/Drawing.h"
#include "sbr/geom/Stair.h"

namespace sbr::doc {
class Document;

// Treads one after another on one straight part of the walking line.
struct StairFlight {
  gp_Pnt2d from;       // on the walking line, at the foot of its first tread (world plan)
  gp_Vec2d along;      // up the stair, unit
  double length = 0;   // of its treads together
  int treads = 0;
  double going = 0;    // of each; 0: they differ
};
std::vector<StairFlight> stairFlights(const geom::StairSpec& spec);

// A riser or a tread as every sheet writes it: to the tenth, without a 「.0」 (「181.2」).
std::string stairTenth(double mm);
// 「240×5段＝1,200」 / 「踏面が違う5段＝1,203」
std::string flightWords(const StairFlight& flight);
// 「蹴上 193.3×15段＝2,900」; empty for a stair that cannot be made.
std::string riserWords(const geom::StairSpec& spec);
// One line for a drawing's notes: the risers, the treads, the winders and landings, the width.
std::string stairWorkNote(const std::string& name, const geom::StairSpec& spec);

// Lane houses3 (家 D-5): a stair that starts on no storey's floor (the steps up to an entrance on a site out of level) and
// comes up to the storey at `floorZ` (the lowest floor its top is not above by more than 400): told on that storey's sheets.
bool outsideStairOf(const Document& document, const geom::StairSpec& stair, double floorZ);

// Lane detailrest2: whether an opening of a wall is there for a stair to go through it (the wall between two flights stopping
// under the landing): it starts 300 or more over the wall's foot, and along 9 tenths of its width a landing or treads go
// through the wall, their tops within 500 over its lowest edge.
bool openingOfStair(const Document& document, const gp_Pnt& centre, const gp_Dir& normal, double depth, double width, double height,
                    double bottom, double sill);

// Lane stairrail1: what holds the handrail of each side, tread by tread: a wall beside it at its height (asked as the 部分詳細図
// asks), or the stair's own balusters. The details, the check and the choice of the open sides are of this one reading.
struct StairRailSide {
  bool left = true, rail = false;
  struct Tread {
    int tread = 0;
    gp_Pnt at;
    double length = 0;
    bool wall = false, posts = false;
  };
  std::vector<Tread> treads;
};
std::vector<StairRailSide> stairRailSides(const Document& document, const geom::StairSpec& stair);  // left, right; empty: a spiral, or no stair
// Treads one after another where a side has no wall, longer together than `least`: {first tread, last tread, length}.
struct StairOpenRun {
  int from = 0, to = 0;
  double length = 0;
  gp_Pnt at;  // its middle
};
std::vector<StairOpenRun> stairOpenRuns(const StairRailSide& side, double least, bool notHeld = false);  // `notHeld`: nor balusters
inline constexpr double kRailHeldWithin = 900.0;  // the brackets' usual distance, as the 部分詳細図 draws them: a guide, no law's
// The stair with a handrail, newels and balusters on its sides without a wall (壁の無い所だけ), its other sides as they are. Refused
// when a wall goes all along both sides.
Result<geom::StairSpec> withOpenSidesRailed(const Document& document, geom::StairSpec stair);
// 「上がって左の 1〜11 段目」
std::string stairRunWords(bool left, const StairOpenRun& run);

// Beside each stair the section cuts, its risers as one dimension; the note with the rest.
void addSectionStairs(const Document& document, double scale, draw::View& view);
}  // namespace sbr::doc
