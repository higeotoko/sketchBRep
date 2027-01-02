// Where walls meet in plan beyond a plain corner or a square T (roadmap C2-2,
// docs/lanes/corners.md): a wall that ends against another wall's face at an angle, or against
// the corner two other walls make (three or more walls at one point). The corner stays the
// corner it is; the wall that comes to it is cut by the faces it meets, as at a T.
#pragma once

#include <optional>
#include <utility>
#include <vector>

#include <gp_Dir.hxx>
#include <gp_Pnt.hxx>

namespace sbr::geom {

// A wall as drawn, in plan: its line from `start` along `dir` for `length`, its band from
// `right` to the right of the line to `leftExt` to its left (`left`: the unit direction).
struct WallPlanBand {
  gp_Pnt start;
  gp_Dir dir, left;
  double length = 0.0, right = 0.0, leftExt = 0.0;
};

// What makes a wall's square end fit the faces it butts against (plan polygons, world):
// `fills` are the wall's band from just inside its body on to those faces (none when nothing is
// missing; two beside a strip that is kept), `trims` what of it would lie beyond them.
struct WallEndPieces {
  std::vector<std::vector<gp_Pnt>> fills;
  std::vector<std::vector<gp_Pnt>> trims;
};

// Wall `s`'s end (0 its start, 1 its far end), which lies on a face of `host`.
//  - `corner` null: a T. The end is cut along that face of `host` (nothing when it is square to
//    the face already).
//  - `corner` given: `host` makes a corner with it at this place. The end is cut by both walls:
//    from inside the corner by their two inner faces, from outside by their two outer faces
//    (around the corner's point).
// `keep`: a strip of `s` (from..to across it, its left coordinate) that runs on `keepDepth`
// into the wall, square to its face (a partition's core up to the wall's core, docs/177): it is
// cut there and not at the face; only at a T.
std::optional<WallEndPieces> wallButtEnd(const WallPlanBand& s, int end, const WallPlanBand& host,
                                         const WallPlanBand* corner,
                                         const std::optional<std::pair<double, double>>& keep = std::nullopt,
                                         double keepDepth = 0.0);

// How far a ray from `at` along `into` runs inside the walls' rectangles it starts in (0 when
// it starts in none): where a wall drawn from a point where walls meet comes out of them.
double wallsExit(const std::vector<WallPlanBand>& walls, const gp_Pnt& at, const gp_Dir& into);

}  // namespace sbr::geom
